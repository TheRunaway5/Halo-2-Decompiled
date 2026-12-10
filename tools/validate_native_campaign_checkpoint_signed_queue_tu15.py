#!/usr/bin/env python3
"""Exercise the original signed read queue, its return, and the 2B74D0 worker handoff."""

import argparse
from collections import Counter
import ctypes
import hashlib
import json
import os
from pathlib import Path
import struct
import threading

from generate_physics_live_support_tu15 import complete_body
from validate_native_campaign_cache_blocking_read_tu15 import (
    IMPORTS, LOCKS, QUEUE, QUEUE_SIZE, WORKER_STACK, initialize_queue, put, step, word,
)
from validate_native_campaign_checkpoint_signed_read_tu15 import (
    ARENA_DEST, HEADER_DEST, SUFFIX, cases as profile_cases,
)
from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, ROOT, Xbe, _Code,
    destinations, frame,
)
from validate_native_campaign_ai_save_timer_tu15 import digest, run

ENTRY, CALL, RETURN = 0x2B7780, 0x21DF11, 0x21DF16
LOWER, LOWER_CALL, LOWER_RETURN = 0x1AB3E0, 0x2B7809, 0x2B780E
WORKER, WORKER_START, THUNK, SIGNED_FILE = 0x123600, 0x1235F0, 0x1AB3C0, 0x2B74D0
SUBMITTED, FREE, PENDING, SEQUENCE, SLOT, CURRENT = 0x4EF1C0, 0x4EF1B8, 0x4EF1BC, 0x4ECC34, 0x4ECC38, 0x51DB10
REPEAT_STORES = {0x1AB426: 4, 0x1AB42D: 1, 0x1AB44D: 4}
PROFILES = (
    ('empty_header', 'title_first', (), 23, True),
    ('empty_full_arena', 'fallback_full_read', (), 0, True),
    ('behind_higher_priority', 'fallback_first_match', (4,), 65535, False),
    ('new_queue_head', 'title_selected_group', (1,), 0xffffff, True),
    ('between_two_jobs', 'title_full_read', (4, 1), 64, False),
    ('behind_equal_priority', 'title_exact_last_row', (4, 2), 63, False),
)


def authenticate(image, code):
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    calls = ((CALL, ENTRY, RETURN), (LOWER_CALL, LOWER, LOWER_RETURN), (0x1AB43C, 0x123270, 0x1AB441),
        (0x1AB466, 0x123380, 0x1AB46B), (WORKER_START, WORKER, 0x1235F5))
    for site, target, resume in calls:
        operation = code.at(site)
        assert operation.mnemonic == 'call' and operation.operands[0].imm == target and site + operation.size == resume
    for ordinal in (0x800000ea, 0x800000dd, 0x800000de):
        site, cell, _, _ = IMPORTS[ordinal]
        operation = code.at(site)
        assert operation.mnemonic == 'call' and operation.operands[0].mem.disp == cell
        assert struct.unpack('<I', image.read(cell, 4))[0] == ordinal
    assert code.at(0x123639).bytes.hex() == 'ff5634' and code.at(0x1AB3CE).bytes.hex() == 'ff10'
    return {hex(owner): hashlib.sha256(b''.join(code.at(site).bytes
        for site in sorted(complete_body(code, owner).code))).hexdigest()
        for owner in (ENTRY, LOWER, 0x123270, 0x123380, 0x1232C0, 0x1AB330, WORKER, THUNK)}


class HostSynchronization:
    """The original executes SDK wrappers until the authenticated Xbox import call."""

    def __init__(self, pending):
        self.mutexes = {LOCKS[0x4ecc28]: threading.Lock(), LOCKS[0x4ecc2c]: threading.Lock()}
        self.semaphore = threading.BoundedSemaphore(150)
        for _ in range(150 - pending):
            assert self.semaphore.acquire(blocking=False)
        self.permits = pending
        self.counts = Counter()

    def invoke(self, cpu, code, regs):
        ordinal = regs.rip
        assert ordinal in (0x800000ea, 0x800000dd, 0x800000de)
        site, _, argc, name = IMPORTS[ordinal]
        ret, *args = struct.unpack(f'<{argc + 1}I', cpu.read(regs.rsp, 4 * (argc + 1)))
        assert ret == site + code.at(site).size
        handle = args[0]
        output = None
        if name == 'wait':
            assert args[1:] == [1, 0, 0]
            if handle == LOCKS[0x4ecc30]:
                assert self.semaphore.acquire(blocking=False)
                self.permits -= 1
            else:
                assert self.mutexes[handle].acquire(blocking=False)
        elif name == 'mutex_release':
            assert args[1] == 0
            self.mutexes[handle].release()
        else:
            count, previous = args[1:]
            assert handle == LOCKS[0x4ecc30] and count == 1
            self.semaphore.release()
            if previous:
                old = cpu.read(previous, 4)
                put(cpu, previous, self.permits)
                output = [ordinal, previous, old.hex(), cpu.read(previous, 4).hex()]
            self.permits += 1
        self.counts[name] += 1
        regs.rax, regs.rsp, regs.rip = 0, regs.rsp + 4 * (argc + 1), ret
        cpu.trace(13, 0, ctypes.addressof(regs))
        return regs, output


def trace_lane(cpu, code, regs, end, ranges, sync, limit=1500):
    before = frame(cpu, regs)
    initial = {address: cpu.read(address, size) for address, size in ranges.items()}
    stores, sites = [], []
    while regs.rip != end:
        assert len(sites) < limit, hex(regs.rip)
        pc = regs.rip
        sites.append(pc)
        if pc in IMPORTS:
            regs, output = sync.invoke(cpu, code, regs)
            if output:
                stores.append(output)
            continue
        if pc in REPEAT_STORES:
            writes = [(regs.rdi, REPEAT_STORES[pc])] if regs.rcx else []
        elif pc in (0x2B779A, 0x2B7BF4):
            # Capstone's MOVSS memory-destination access flag varies by version.
            writes = [(regs.rsi + 0x108, 4)]
        elif pc in (0x1AB433,):
            writes = [(SUBMITTED, 4)]
        else:
            writes = destinations(code.at(pc), regs)
        for at, width in writes:
            assert any(first <= at and at + width <= first + size for first, size in ranges.items()), (hex(pc), hex(at))
        pending = [(at, size, cpu.read(at, size)) for at, size in writes]
        regs = step(cpu, regs, code)
        stores.extend([pc, at, old.hex(), cpu.read(at, size).hex()] for at, size, old in pending)
    return regs, dict(before=before, after=frame(cpu, regs), stores=stores, sites=sites,
        banks=[[at, old.hex(), cpu.read(at, len(old)).hex()] for at, old in initial.items()])


def install_queue(cpu, queue, priorities, sequence):
    cpu.write(QUEUE, queue)
    put(cpu, CURRENT, 0)
    put(cpu, SEQUENCE, sequence)
    put(cpu, SUBMITTED, 0xffffffff if sequence == 0xffffff else 47)
    previous = [SLOT + index * 0x40 for index in range(len(priorities))]
    if previous:
        put(cpu, PENDING, previous[0])
        put(cpu, FREE, previous[-1] + 0x40)
        for index, (node, priority) in enumerate(zip(previous, priorities, strict=True)):
            put(cpu, node, priority)
            put(cpu, node + 4, 0x8710 + index)
            put(cpu, node + 0x34, 0x1AAA80)
            put(cpu, node + 0x3c, previous[index + 1] if index + 1 < len(previous) else 0)
    return previous


def capture(cpu, code, queue, name, profile, priorities, sequence, worker):
    previous = install_queue(cpu, queue, priorities, sequence)
    ranges = {QUEUE: QUEUE_SIZE, CURRENT: 4}
    for bank in profile['banks']:
        at, raw = bank['address'], bytes.fromhex(bank['before'])
        if at == SUFFIX:
            assert cpu.read(at, len(raw)) == raw
        else:
            cpu.write(at, raw)
        if at <= profile['gp'][4] < at + len(raw):
            ranges[at] = len(raw)
    cpu.control_word = profile['before_fp'][0]
    cpu.mxcsr = profile['before_fp'][2]
    cpu.prepare(profile['entry'], profile['gp'][4], dict(zip(REGS, profile['gp'], strict=True)))
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    regs = cpu.registers()
    parent_steps = 0
    while regs.rip != ENTRY:
        assert parent_steps < 1500
        pc = regs.rip
        regs = step(cpu, regs, code)
        parent_steps += 1
    assert pc == CALL and word(cpu, regs.rsp) == RETURN
    output_state = regs.rsi
    path = cpu.read(regs.rax, 0x100).split(b'\0', 1)[0]
    node = word(cpu, FREE)
    ticket = ((sequence << 8) & 0xffffffff) | ((node - SLOT) // 0x40)
    sync = HostSynchronization(len(priorities))
    regs, producer = trace_lane(cpu, code, regs, RETURN, ranges, sync)
    assert LOWER in producer['sites'] and LOWER_RETURN in producer['sites'] and (regs.rax & 255) == 1
    assert regs.rsp == producer['before']['gp'][4] + 24
    assert cpu.read(output_state, 3) == b'\0' * 3 and word(cpu, output_state + 4) == 4
    assert cpu.read(output_state + 8, 0x100).split(b'\0', 1)[0] == path
    request = struct.unpack('<16I', cpu.read(node, 0x40))
    args = (0, 0, ARENA_DEST, 0x3fe000) if profile['full'] else (HEADER_DEST, 0x1288, 0, 0x3fcd78)
    next_node = next((at for at, priority in zip(previous, priorities, strict=True) if priority < 2), 0)
    assert request == (2, ticket, SIGNED_FILE, *args, 0xffffffff, 0, 0xffffffff, output_state,
        0x22000000, 0, THUNK, output_state, next_node)
    assert word(cpu, SUBMITTED) == (0 if sequence == 0xffffff else 48)
    assert word(cpu, SEQUENCE) == sequence + 1 and word(cpu, FREE) == node + 0x40
    assert sync.permits == len(priorities) + 1 and sync.counts == {'wait': 2, 'mutex_release': 2, 'signal': 1}
    assert all(not mutex.locked() for mutex in sync.mutexes.values())
    order = [at for at, p in zip(previous, priorities, strict=True) if p >= 2] + [node] + ([next_node] if next_node else [])
    cursor = word(cpu, PENDING)
    for at in order:
        assert at == cursor
        cursor = word(cpu, cursor + 0x3c)
    assert cursor == 0

    handoff = None
    if worker:
        stack = bytes((i * 23 + 197) & 255 for i in range(512))
        cpu.write(WORKER_STACK - 384, stack)
        cpu.prepare(WORKER_START, WORKER_STACK, {name: (index + 3) * 0x171729 for index, name in enumerate(REGS) if name != 'rsp'})
        regs = step(cpu, cpu.registers(), code)
        assert regs.rip == WORKER and word(cpu, regs.rsp) == 0x1235F5
        worker_ranges = {**ranges, WORKER_STACK - 384: len(stack)}
        regs, handoff = trace_lane(cpu, code, regs, SIGNED_FILE, worker_ranges, sync)
        assert 0x123639 in handoff['sites'] and THUNK in handoff['sites'] and 0x1AB3CE in handoff['sites']
        assert word(cpu, CURRENT) == node and word(cpu, PENDING) == node and request == struct.unpack('<16I', cpu.read(node, 0x40))
        assert struct.unpack('<4I', cpu.read(regs.rsp, 16)) == (0x1AB3D0, node + 8, node + 12, 0x22)
        assert sync.permits == len(priorities) and sync.counts == {'wait': 4, 'mutex_release': 3, 'signal': 1}
    return dict(name=name, initial_pending=len(priorities), request_descriptor=request, source_ticket=ticket,
        producer=producer, worker=handoff, parent_instructions=parent_steps, imports=dict(sync.counts))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    source = ROOT / 'src/campaign/ai/native_campaign_checkpoint_signed_queue_tu15.cpp'
    controller = ROOT / 'src/campaign/ai/native_campaign_checkpoint_signed_read_tu15.cpp'
    comparator = ROOT / 'tools/compare_native_campaign_checkpoint_signed_queue_tu15.cpp'
    synchronization = ROOT / 'src/platform/native_synchronization.cpp'
    proof = (source, controller, comparator, synchronization, Path(__file__).resolve(),
        ROOT / 'include/halo2/native_campaign_checkpoint_signed_queue_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'src/campaign/native_campaign_cache_request_queue_tu15.hpp',
        ROOT / 'src/campaign/native_campaign_cache_read_progress_tu15.hpp',
        ROOT / 'src/platform/native_tu15_async_queue_abi.hpp', ROOT / 'include/halo2/native_tu15_async_queue_kernel.hpp',
        ROOT / 'src/physics/runtime/native_tu15_live_support_leaves.hpp', ROOT / 'tools/original_audio_cpu.py',
        ROOT / 'tools/validate_native_campaign_checkpoint_signed_read_tu15.py',
        ROOT / 'tools/validate_native_campaign_cache_blocking_read_tu15.py')
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    image = Xbe(NEW_DEFAULT)
    code = _Code(image, '.text')
    owner_hashes = authenticate(image, code)
    profiles = {row['name']: row for row in profile_cases(image.read(SUFFIX, 16))}
    with OriginalAudioCpu(image, scratch / 'original-signed-queue', 0x027f, 0x1f80, source_bank_bytes=0x1020000) as cpu:
        queue = initialize_queue(cpu, code)
        rows = [capture(cpu, code, queue, name, profiles[profile], priorities, sequence, worker)
            for name, profile, priorities, sequence, worker in PROFILES]
    fixture = scratch / 'signed-queue.json'
    fixture.write_text(json.dumps(rows))
    common = COMPARE_PREFIX.replace('#include "campaign/native_campaign_menu_local_users_tu15.hpp"\n', '').replace(
        'namespace menu = native_campaign_menu_local_users_tu15;\n', '')
    (scratch / 'checkpoint_signed_queue_comparison_memory.hpp').write_text(common)
    outputs = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math', '-pthread',
            '-I', scratch, '-I', ROOT / 'include', '-I', ROOT / 'src', comparator, source, controller, synchronization, '-o', binary])
        outputs[compiler] = run([binary, fixture])
        print(outputs[compiler], flush=True)
    assert hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    lanes = [row[k] for row in rows for k in ('producer', 'worker') if row[k]]
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_owner_sha256=owner_hashes,
        producer_returns=len(rows), worker_handoffs=sum(row['worker'] is not None for row in rows),
        original_instructions=sum(row['parent_instructions'] for row in rows) +
            sum(sum(pc not in IMPORTS for pc in lane['sites']) for lane in lanes),
        original_imports=dict(sum((Counter(row['imports']) for row in rows), Counter())),
        ordered_stores=sum(len(lane['stores']) for lane in lanes),
        profiles=[row['name'] for row in rows], source_tickets=[row['source_ticket'] for row in rows],
        instruction_patches=[], supplied_original_outcomes=False, native_results=outputs, source_hashes=hashes,
        owned_scratch=str(scratch), retained_large_artifacts=[], production_binding=False, live_file_io=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
