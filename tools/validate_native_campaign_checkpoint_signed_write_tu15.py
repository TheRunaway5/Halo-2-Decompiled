#!/usr/bin/env python3
"""Compare the durable signed write controller and actual worker dispatch."""

import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import struct

from validate_native_campaign_checkpoint_signed_queue_tu15 import (
    COMPARE_PREFIX, CURRENT, FREE, HostSynchronization, IMPORTS, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu,
    PENDING, QUEUE, QUEUE_SIZE, REGS, ROOT, SEQUENCE, SLOT, SUBMITTED, THUNK, WORKER, WORKER_STACK, WORKER_START,
    Xbe, _Code, authenticate as authenticate_queue, complete_body, digest, install_queue, initialize_queue,
    profile_cases, put, run, step, trace_lane, word,
)
from validate_native_campaign_checkpoint_signed_read_tu15 import ARENA_DEST, SAVED_FILENAME, SUFFIX

ENTRY, QUEUE_ENTRY, WORKER_ENTRY = 0x21DF30, 0x2B7BD0, 0x2B7820
PARENTS = ((0x126DE8, 0x126DFF, 0x126E04), (0x127364, 0x127377, 0x12737C))
CASES = (
    ('release_slot_title', 'title_first', False, (), 23, True, True),
    ('release_slot_fallback', 'fallback_first_match', False, (1,), 0xffffff, True, True),
    ('release_slot_behind_equal_priority', 'title_selected_group', False, (4, 2), 63, True, False),
    ('native_profile_header_owner', 'title_exact_last_row', True, (), 64, True, True),
    ('native_profile_complete_payload', 'fallback_full_read', True, (), 0, False, True),
    ('release_slot_selector_refused', 'selector_bit21', False, (), 41, True, False),
    ('native_profile_missing_group', 'title_selected_group_empty', True, (), 42, True, False),
)


def authenticate(image, code):
    owners = authenticate_queue(image, code)
    for site, target, resume in [*((site, ENTRY, after) for _, site, after in PARENTS),
                                (0x21DF42, 0x21CAC0, 0x21DF47), (0x21DF50, 0x125200, 0x21DF55),
                                (0x21DF81, QUEUE_ENTRY, 0x21DF86), (0x2B7C64, 0x1AB3E0, 0x2B7C69)]:
        operation = code.at(site)
        assert operation.mnemonic == 'call' and operation.operands[0].imm == target and site + operation.size == resume
    assert image.read(SUFFIX, len(SAVED_FILENAME) + 1) == SAVED_FILENAME + b'\0'
    assert code.at(0x2B7C4B).operands[1].imm == WORKER_ENTRY
    for address in (ENTRY, QUEUE_ENTRY, 0x21CAC0, 0x21D210, 0x125200, 0x32A4E0):
        owners[hex(address)] = hashlib.sha256(b''.join(code.at(site).bytes
            for site in sorted(complete_body(code, address).code))).hexdigest()
    return owners


def capture(cpu, code, queue, profile, case, arena_destination=ARENA_DEST, arena_extent=0x3fe000):
    name, _, later, priorities, sequence, with_header, run_worker = case
    parent, site, continuation = PARENTS[later]
    no_header_parent = later and not with_header
    if no_header_parent:
        parent = 0x127350
    previous = install_queue(cpu, queue, priorities, sequence)
    ranges = {QUEUE: QUEUE_SIZE, CURRENT: 4, 0x46a0dc: 4}
    gp = list(profile['gp'])
    sp, selector = gp[4], gp[7]
    state = sp - 0x10c if no_header_parent else sp + 4 if later else 0x1005000
    accepted = profile['expected_path'] is not None
    for bank in profile['banks']:
        at, raw = bank['address'], bytes.fromhex(bank['before'])
        if at == SUFFIX:
            assert cpu.read(at, len(raw)) == raw
            ranges[at] = len(raw)
        elif at <= sp < at + len(raw):
            initial = bytearray(raw.ljust(2200, b'\x5a'))
            parent_selector = 4 if no_header_parent else 0x114 if later else 0x18
            struct.pack_into('<I', initial, sp - at + parent_selector, selector)
            cpu.write(at, initial)
            ranges[at] = len(initial)
        else:
            cpu.write(at, raw)
            ranges[at] = len(raw)
    if not later:
        cpu.write(state, b'\x68' * 0x10c)
        ranges[state] = 0x10c
        gp[1], gp[5] = state, arena_destination
        request_arguments = (arena_destination, 0x1288, arena_destination + 0x1288, 0x3fcd78)
    else:
        header, header_length = (arena_destination, 0x1288) if with_header else (0, 0)
        gp[0], gp[1], gp[2], gp[6] = header, arena_extent, arena_destination + header_length, header_length
        body = 0 if no_header_parent else arena_destination + header_length
        request_arguments = (header, header_length, body, arena_extent - header_length)
    cpu.control_word, _, cpu.mxcsr = profile['before_fp']
    cpu.prepare(parent, sp, dict(zip(REGS, gp, strict=True)))
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    regs = cpu.registers()
    parent_trace = []
    while regs.rip != ENTRY:
        parent_trace.append(regs.rip)
        assert len(parent_trace) < 20
        regs = step(cpu, regs, code)
    assert parent_trace[-1] == site and regs.rdi == selector
    assert struct.unpack('<6I', cpu.read(regs.rsp, 24)) == (continuation, *request_arguments, state)

    node = word(cpu, FREE)
    ticket = ((sequence << 8) & 0xffffffff) | ((node - SLOT) // 0x40)
    sync = HostSynchronization(len(priorities))
    regs, producer = trace_lane(cpu, code, regs, continuation, ranges, sync, limit=5000)
    assert regs.rsp == producer['before']['gp'][4] + 24 and bool(regs.rax & 255) == accepted
    handoff = None
    if accepted:
        assert QUEUE_ENTRY in producer['sites'] and 0x2B7C69 in producer['sites'] and 0x21DF86 in producer['sites']
        assert cpu.read(state + 1, 2) == b'\0\0' and word(cpu, state + 4) == 4
        path = bytes.fromhex(profile['expected_path']) + SAVED_FILENAME
        assert cpu.read(state + 8, 0x100).split(b'\0', 1)[0] == path
        assert word(cpu, state + 0x108) == word(cpu, 0x46a0dc)
        next_node = next((at for at, priority in zip(previous, priorities, strict=True) if priority < 2), 0)
        record = struct.unpack('<16I', cpu.read(node, 0x40))
        assert record == (2, ticket, WORKER_ENTRY, 0, *request_arguments, 0xffffffff, 0xffffffff, state,
                          0x22000000 | (0x100 if not with_header else 0), 0, THUNK, state, next_node), record
        assert word(cpu, SUBMITTED) == (0 if sequence == 0xffffff else 48)
        assert word(cpu, SEQUENCE) == sequence + 1 and word(cpu, FREE) == node + 0x40
        assert sync.permits == len(priorities) + 1 and sync.counts == {'wait': 2, 'mutex_release': 2, 'signal': 1}
        if run_worker:
            stack = bytes((i * 23 + 197) & 255 for i in range(512))
            cpu.write(WORKER_STACK - 384, stack)
            cpu.prepare(WORKER_START, WORKER_STACK,
                {name: (index + 3) * 0x171729 for index, name in enumerate(REGS) if name != 'rsp'})
            regs = step(cpu, cpu.registers(), code)
            assert regs.rip == WORKER
            regs, handoff = trace_lane(cpu, code, regs, WORKER_ENTRY,
                {**ranges, WORKER_STACK - 384: len(stack)}, sync)
            assert 0x123639 in handoff['sites'] and THUNK in handoff['sites'] and 0x1AB3CE in handoff['sites']
            assert word(cpu, CURRENT) == node and word(cpu, PENDING) == node
            assert struct.unpack('<4I', cpu.read(regs.rsp, 16)) == (0x1AB3D0, node + 8, node + 12, 0x22)
            assert sync.permits == len(priorities) and sync.counts == {'wait': 4, 'mutex_release': 3, 'signal': 1}
    else:
        assert QUEUE_ENTRY not in producer['sites'] and not sync.counts and word(cpu, FREE) == node
    assert all(not mutex.locked() for mutex in sync.mutexes.values())
    return dict(name=name, writer=True, accepted=accepted, initial_pending=len(priorities),
        producer=producer, worker=handoff, parent_instructions=len(parent_trace), imports=dict(sync.counts))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    sources = tuple(ROOT / path for path in (
        'tools/compare_native_campaign_checkpoint_signed_queue_tu15.cpp',
        'src/campaign/ai/native_campaign_checkpoint_signed_read_tu15.cpp',
        'src/campaign/ai/native_campaign_checkpoint_signed_queue_tu15.cpp',
        'src/platform/native_synchronization.cpp',
    ))
    proof = sources + (Path(__file__).resolve(),) + tuple(ROOT / path for path in (
        'include/halo2/native_campaign_checkpoint_signed_read_tu15.hpp',
        'include/halo2/native_campaign_checkpoint_signed_queue_tu15.hpp',
        'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        'src/campaign/native_campaign_cache_request_queue_tu15.hpp',
        'src/campaign/native_campaign_cache_read_progress_tu15.hpp',
        'src/platform/native_tu15_async_queue_abi.hpp', 'include/halo2/native_tu15_async_queue_kernel.hpp',
        'src/physics/runtime/native_tu15_live_support_leaves.hpp', 'tools/original_audio_cpu.py',
        'tools/validate_native_campaign_checkpoint_signed_queue_tu15.py',
        'tools/validate_native_campaign_checkpoint_signed_read_tu15.py',
        'tools/validate_native_campaign_cache_blocking_read_tu15.py',
    ))
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    image = Xbe(NEW_DEFAULT)
    code = _Code(image, '.text')
    owners = authenticate(image, code)
    profiles = {row['name']: row for row in profile_cases(image.read(SUFFIX, 16))}
    with OriginalAudioCpu(image, scratch / 'original-signed-write', 0x027f, 0x1f80, source_bank_bytes=0x1020000) as cpu:
        queue = initialize_queue(cpu, code)
        rows = [capture(cpu, code, queue, profiles[case[1]], case) for case in CASES]
    fixture = scratch / 'signed-write.json'
    fixture.write_text(json.dumps(rows))
    common = COMPARE_PREFIX.replace('#include "campaign/native_campaign_menu_local_users_tu15.hpp"\n', '').replace(
        'namespace menu = native_campaign_menu_local_users_tu15;\n', '')
    (scratch / 'checkpoint_signed_queue_comparison_memory.hpp').write_text(common)
    outputs = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math', '-pthread',
            '-I', scratch, '-I', ROOT / 'include', '-I', ROOT / 'src', *sources, '-o', binary])
        outputs[compiler] = run([binary, fixture])
        print(outputs[compiler], flush=True)
    assert hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    lanes = [row[k] for row in rows for k in ('producer', 'worker') if row[k]]
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_owner_sha256=owners,
        actual_callers=[hex(site) for _, site, _ in PARENTS], producer_returns=sum(row['accepted'] for row in rows),
        profile_refusals=sum(not row['accepted'] for row in rows), worker_handoffs=sum(bool(row['worker']) for row in rows),
        original_instructions=sum(row['parent_instructions'] for row in rows) +
            sum(sum(pc not in IMPORTS for pc in lane['sites']) for lane in lanes),
        original_imports=dict(sum((Counter(row['imports']) for row in rows), Counter())),
        ordered_stores=sum(len(lane['stores']) for lane in lanes), profiles=[row['name'] for row in rows],
        instruction_patches=[], supplied_original_outcomes=False, native_results=outputs, source_hashes=hashes,
        owned_scratch=str(scratch), retained_large_artifacts=[], production_binding=False, live_file_io=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
