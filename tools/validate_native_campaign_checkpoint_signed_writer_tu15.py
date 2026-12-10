#!/usr/bin/env python3
"""Compare a complete current-title checkpoint writer against the physical TU1.5 original."""

import argparse
import ctypes
import hashlib
import hmac
import json
import os
from pathlib import Path
import resource
import struct
import threading

from validate_native_campaign_cache_header_validation_tu15 import run_until
from validate_native_campaign_checkpoint_signed_payload_tu15 import (
    CODE_PIN, DATA_PIN, FS, HEAP, HEAP_BYTES, KERNEL_BASE, KERNEL_EDGES, PROFILE_KEY, boot_signature, kernel_bytes, set_fs,
)
from validate_native_campaign_checkpoint_signed_file_tu15 import TLS, TLS_TABLE
from validate_native_campaign_checkpoint_signed_write_prefix_tu15 import FILE_ALIAS, original_open
from validate_native_campaign_checkpoint_signed_write_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, ROOT, SUFFIX, THUNK, WORKER_ENTRY, Xbe, _Code,
    capture as capture_queue, digest, profile_cases, put, run, step, word,
)
from validate_native_campaign_cache_blocking_read_tu15 import QUEUE, QUEUE_SIZE, STACK
from validate_native_campaign_menu_local_users_tu15 import REGS, destinations, frame

INPUT, EXTENT, HEADER = 0x4000000, 0x3fe000, 0x1288
SCRATCH_GLOBAL, SCRATCH, SCRATCH_SIZE = 0x50eba0, 0x506ba0, 0x8000
WORKER_JOIN = 0x1ab3d0
CASE_ROWS = (
    ('new_full_checkpoint', 'title_first', False, (), 82, True, True),
    ('overwrite_full_checkpoint_with_existing_tail', 'title_selected_group', True, (), 83, True, True),
    ('real_short_blank_header_write', 'fallback_first_match', False, (), 84, True, True),
)
UNSIGNED_ROWS = (
    ('new_unsigned_full_extent', 'title_first', EXTENT, None),
    ('unsigned_existing_short_prefix', 'title_selected_group', EXTENT, b'owned original short prefix'),
    ('unsigned_existing_exact_extent', 'title_first', 173, bytes(range(193))),
    ('unsigned_existing_longer_file', 'fallback_first_match', 173, bytes(range(219))),
    ('unsigned_small_new_file', 'fallback_first_match', 173, None),
)
CALLS = {
    0x2b785c: 0x2dc640, 0x2b7877: 0x2dc605, 0x2b789f: 0x2e07e5, 0x2b78b5: 0x2e07f9,
    0x2b79f9: 0x2dc378, 0x2b7a17: 0x2dc21e,
    0x2b7931: 0x2dc378, 0x2b794b: 0x2dc21e, 0x2b7a3c: 0x2dc378, 0x2b7a56: 0x2dc21e,
    0x2b7a75: 0x2e07f9, 0x2b7aaf: 0x2dc378, 0x2b7ace: 0x2dc21e, 0x2b7b2e: 0x2e0847,
    0x2b7b53: 0x2dc378, 0x2b7b6e: 0x2dc21e, 0x2b7b98: 0x2dbe2a, 0x2b7ba8: 0x2e0847,
}
FILE_IMPORTS = {0x800000e2: (0x2dc437, 5, 'seek'), 0x800000ec: (0x2dc2a6, 8, 'write'),
                0x800000bb: (0x2dbe2e, 1, 'close'), 0x800000d3: (0x2dc5dc, 5, 'size')}


def return_to(cpu, regs, destination, byte_count, value=0):
    regs.rax, regs.rsp, regs.rip = value, regs.rsp + byte_count, destination
    cpu.trace(13, 0, ctypes.addressof(regs))
    return regs


def start_scratch(cpu, code):
    cpu.prepare(0x123450, STACK, {})
    regs = cpu.registers()
    objects = {}
    while regs.rip != 0x1234fd:
        if regs.rip == 0x2e02ea:
            resume, first, second, third = struct.unpack('<4I', cpu.read(regs.rsp, 16))
            assert (resume, first, second, third) in ((0x1234a3, 0, 0, 0), (0x1234b3, 0, 0, 0))
            handle = 0x31 + len(objects)
            objects[handle] = threading.Lock()
            regs = return_to(cpu, regs, resume, 16, handle)
        elif regs.rip == 0x2e0269:
            resume, first, initial, maximum, last = struct.unpack('<5I', cpu.read(regs.rsp, 20))
            assert (resume, first, initial, maximum, last) == (0x1234c8, 0, 0, 150, 0)
            objects[0x33] = threading.BoundedSemaphore(150)
            for _ in range(150):
                assert objects[0x33].acquire(blocking=False)
            regs = return_to(cpu, regs, resume, 20, 0x33)
        else:
            regs = step(cpu, regs, code)
    assert struct.unpack('<3I', cpu.read(SCRATCH_GLOBAL, 12)) == (0, SCRATCH, SCRATCH_SIZE)
    assert cpu.read(SCRATCH, SCRATCH_SIZE) == bytes(SCRATCH_SIZE)
    return cpu.read(QUEUE, QUEUE_SIZE)


class File:
    def __init__(self, limit):
        self.fd = None
        self.limit = limit
        self.events = []

    def retain(self, fd):
        assert self.fd is None
        self.fd = fd

    def invoke(self, cpu, code, regs):
        site, argc, role = FILE_IMPORTS[regs.rip]
        ret, *args = struct.unpack(f'<{argc + 1}I', cpu.read(regs.rsp, 4 * (argc + 1)))
        assert ret == site + code.at(site).size and args[0] == FILE_ALIAS and self.fd is not None
        if role == 'seek':
            _, iosb, buffer, size, kind = args
            assert (size, kind) == (8, 0xe)
            position, = struct.unpack('<Q', cpu.read(buffer, 8))
            assert os.lseek(self.fd, position, os.SEEK_SET) == position
            cpu.write(iosb, struct.pack('<II', 0, 8))
            self.events.append(['seek', position])
        elif role == 'write':
            _, event, routine, context, iosb, buffer, size, position = args
            assert not (event or routine or context or position)
            data = cpu.read(buffer, size)
            old = resource.getrlimit(resource.RLIMIT_FSIZE)
            try:
                if self.limit:
                    resource.setrlimit(resource.RLIMIT_FSIZE, (self.limit, old[1]))
                wrote = os.write(self.fd, data)
            finally:
                if self.limit:
                    resource.setrlimit(resource.RLIMIT_FSIZE, old)
            cpu.write(iosb, struct.pack('<II', 0, wrote))
            self.events.append(['write', size, wrote])
        elif role == 'size':
            _, iosb, buffer, size, kind = args
            assert (size, kind) == (0x38, 0x22)
            info = os.fstat(self.fd)
            cpu.write(buffer + 0x28, struct.pack('<Q', info.st_size))
            cpu.write(iosb, struct.pack('<II', 0, size))
            self.events.append(['size', info.st_size])
        else:
            os.close(self.fd)
            self.fd = None
            self.events.append(['close'])
        return return_to(cpu, regs, ret, 4 * (argc + 1))


def step_phase(cpu, code, regs, file, path, source_name, unsigned=False):
    before = frame(cpu, regs)
    initial_args = cpu.read(regs.rsp, 16).hex()
    stores, calls, steps, slot = [], [], 0, 0
    while regs.rip != WORKER_JOIN:
        pc = regs.rip
        assert WORKER_ENTRY <= pc < 0x2b7bbc and steps < (9000 if unsigned else 3000), hex(pc)
        if pc in (0x2b78fc, 0x2b7903, 0x2b79dc, 0x2b79e3):
            writes = [(regs.rdi, 4 if pc in (0x2b78fc, 0x2b79dc) else 1)] if regs.rcx else []
        else:
            writes = destinations(code.at(pc), regs)
        regs = step(cpu, regs, code)
        steps += 1
        stores.extend([pc, address, cpu.read(address, size).hex()] for address, size in writes)
        if pc not in CALLS:
            continue
        target = CALLS[pc]
        resume = pc + 5
        assert regs.rip == target and word(cpu, regs.rsp) == resume
        call = [pc, target]
        if target == 0x2dc378:
            call.append(word(cpu, regs.rsp + 8))
        if target == 0x2dc21e:
            call.append(word(cpu, regs.rsp + 12))
        calls.append(call)
        if target == 0x2dc640:
            regs, alias = original_open(cpu, code, regs, path, source_name, file.retain)
            assert alias == FILE_ALIAS
        elif target in (0x2e07e5, 0x2e07f9, 0x2e0847):
            assert not unsigned, 'unsigned request reached a signature operation'
            regs = run_until(cpu, resume)
            if target == 0x2e07e5:
                slot = regs.rax
                assert HEAP < slot < HEAP + HEAP_BYTES
            else:
                assert not regs.rax
        else:
            while regs.rip != resume:
                regs = file.invoke(cpu, code, regs) if regs.rip in FILE_IMPORTS else step(cpu, regs, code)
    assert regs.rsp == before['gp'][4] + 16 and regs.rax in (0, 1)
    return regs, slot, dict(before=before, initial_args=initial_args, after=frame(cpu, regs), stores=stores,
                            calls=calls, instructions=steps)


def resume_worker(cpu, code, sp, packet, request, phase):
    cpu.write(sp + 16, struct.pack('<2I', 0x12363c, packet))
    cpu.prepare(THUNK, sp + 16, {
        register: (n + phase + 11) * 0x12844b for n, register in enumerate(REGS) if register != 'rsp'})
    regs = cpu.registers()
    while regs.rip != WORKER_ENTRY:
        regs = step(cpu, regs, code)
    assert regs.rsp == sp and cpu.read(sp, 16) == struct.pack('<4I', WORKER_JOIN, packet, request, 0x22)
    return regs


def capture(cpu, code, queue, scratch, profile, case, data, data_path):
    name = case[0]
    tail = b'owned longer file tail' if 'existing_tail' in name else b''
    limit = 1400 if name.startswith('real_short') else 0
    old_content = bytes([0xbc]) * (EXTENT + 20) + tail if tail else b''
    boot_signature(cpu, code)
    queued = capture_queue(cpu, code, queue, profile, case, arena_destination=INPUT)
    assert queued['worker']
    regs = cpu.registers()
    sp = regs.rsp
    packet, request = struct.unpack('<2I', cpu.read(sp + 4, 8))
    state = word(cpu, request + 0x1c)
    assert struct.unpack('<5I', cpu.read(request, 20)) == (0, INPUT, HEADER, INPUT + HEADER, EXTENT - HEADER)
    source_path = cpu.read(state + 8, 0x100).split(b'\0', 1)[0]
    assert source_path.endswith(b'auxilary.bin')
    cpu.write(INPUT, data)
    dirty = bytes((n * 19 + 1) & 255 for n in range(SCRATCH_SIZE))
    cpu.write(SCRATCH, dirty)
    assert struct.unpack('<3I', cpu.read(SCRATCH_GLOBAL, 12)) == (0, SCRATCH, SCRATCH_SIZE)
    put(cpu, SCRATCH_GLOBAL + 12, 0x96)

    directories = {lane: scratch / name / lane for lane in ('reference', 'native')}
    for root in directories.values():
        root.mkdir(parents=True)
        if old_content:
            (root / 'auxilary.bin').write_bytes(old_content)
    path = directories['reference'] / 'auxilary.bin'
    ranges = {0x1000000: 0x20000, QUEUE: QUEUE_SIZE, 0x10118: 4, 0x41b744: 4, 0x48c920: 4,
              0x56ee28: 4, 0x2b7bbc: 16, SCRATCH_GLOBAL + 12: 4}
    if not any(base <= state and state + 0x10c <= base + size for base, size in ranges.items()):
        ranges[state] = 0x10c
    banks = [[address, cpu.read(address, size).hex()] for address, size in sorted(ranges.items())]
    context, phases = 0, []
    file = File(limit)
    stage_hashes = []
    try:
        for phase in range(1 if limit else 4):
            assert regs.rip == WORKER_ENTRY and word(cpu, request) == phase
            regs, allocated, passed = step_phase(cpu, code, regs, file, path, source_path)
            context = allocated or context
            assert (regs.rax == 1) == (phase == 3 or bool(limit))
            retained = [(request, 0x22), (state, 0x10c), (TLS + 8, 4), (SCRATCH_GLOBAL, 12),
                        (SCRATCH_GLOBAL + 12, 4), (SCRATCH, SCRATCH_SIZE)]
            if not regs.rax:
                retained.append((context, 0x7c))
            passed['retained'] = [[address, cpu.read(address, size).hex()] for address, size in retained]
            with path.open('rb') as stream:
                passed['file_header'] = stream.read(HEADER).hex()
            phases.append(passed)
            stage_hashes.append(digest(path))
            if regs.rax:
                break
            regs = resume_worker(cpu, code, sp, packet, request, phase)
    finally:
        if file.fd is not None:
            os.close(file.fd)
    assert file.fd is None and context
    expected = bytes(limit) if limit else data + hmac.digest(PROFILE_KEY, data, 'sha1') + tail
    assert path.read_bytes() == expected
    assert file.events == ([['seek', 0], ['write', HEADER, limit], ['close']] if limit else [
        ['seek', 0], ['write', HEADER, HEADER], ['seek', HEADER], ['write', EXTENT - HEADER, EXTENT - HEADER],
        ['seek', 0], ['write', HEADER, HEADER], ['seek', EXTENT], ['write', 20, 20], ['close']])
    assert cpu.read(state + 2, 1) == (b'\0' if limit else b'\1')
    return dict(name=name, host_directory=str(directories['native']), source_directory=source_path[:-12].decode('ascii'),
        payload_path=str(data_path), payload_size=len(data), payload_at=INPUT, short_limit=limit, dirty_scratch=dirty.hex(),
        banks=banks, fs=FS, context_address=context, phases=phases, file_sha256=digest(path), file_size=len(expected),
        profile_initial_tail=tail.hex(), actual_file_operations=file.events,
        original_stage_sha256=stage_hashes)


def capture_unsigned(cpu, code, queue, scratch, profile, row):
    name, profile_name, extent, existing = row
    case = (name, profile_name, True, (), 91, False, True)
    queued = capture_queue(cpu, code, queue, profile, case, arena_extent=extent)
    assert queued['worker']
    regs = cpu.registers()
    sp = regs.rsp
    packet, request = struct.unpack('<2I', cpu.read(sp + 4, 8))
    state = word(cpu, request + 0x1c)
    assert struct.unpack('<5I', cpu.read(request, 20)) == (0, 0, 0, 0, extent)
    source_path = cpu.read(state + 8, 0x100).split(b'\0', 1)[0]
    assert source_path.endswith(b'auxilary.bin')
    dirty = bytes((n * 43 + 19) & 255 for n in range(SCRATCH_SIZE))
    cpu.write(SCRATCH, dirty)
    put(cpu, SCRATCH_GLOBAL + 12, 0x97)

    directories = {lane: scratch / name / lane for lane in ('reference', 'native')}
    for root in directories.values():
        root.mkdir(parents=True)
        if existing is not None:
            (root / 'auxilary.bin').write_bytes(existing)
    path = directories['reference'] / 'auxilary.bin'
    ranges = {0x1000000: 0x20000, QUEUE: QUEUE_SIZE, 0x48c920: 4, 0x2b7bbc: 16, SCRATCH_GLOBAL + 12: 4}
    if not any(base <= state and state + 0x10c <= base + size for base, size in ranges.items()):
        ranges[state] = 0x10c
    banks = [[address, cpu.read(address, size).hex()] for address, size in sorted(ranges.items())]
    phases, stage_hashes = [], []
    file = File(0)
    sufficient = existing is not None and len(existing) >= extent + 20
    try:
        for phase in range(1 if sufficient else 4):
            assert regs.rip == WORKER_ENTRY and word(cpu, request) == phase
            regs, context, passed = step_phase(cpu, code, regs, file, path, source_path, unsigned=True)
            assert not context and (regs.rax == 1) == (phase == 3 or sufficient)
            retained = [(request, 0x22), (state, 0x10c), (TLS + 8, 4), (SCRATCH_GLOBAL, 12),
                        (SCRATCH_GLOBAL + 12, 4), (SCRATCH, SCRATCH_SIZE)]
            passed['retained'] = [[address, cpu.read(address, size).hex()] for address, size in retained]
            with path.open('rb') as stream:
                passed['file_header'] = stream.read(HEADER).hex()
            phases.append(passed)
            stage_hashes.append(digest(path))
            if regs.rax:
                break
            regs = resume_worker(cpu, code, sp, packet, request, phase)
    finally:
        if file.fd is not None:
            os.close(file.fd)
    assert file.fd is None and cpu.read(state + 2, 1) == b'\1' and word(cpu, state + 4) == 0
    offset, count = max(0, extent - SCRATCH_SIZE), min(extent, SCRATCH_SIZE)
    prefix = (existing or b'')[:offset]
    expected = existing if sufficient else prefix + bytes(extent + 20 - len(prefix))
    assert path.read_bytes() == expected
    assert file.events == [['size', len(existing or b'')]] + ([['close']] if sufficient else [
        ['seek', offset], ['write', count, count], ['seek', extent], ['write', 20, 20], ['close']])
    return dict(name=name, unsigned=True, host_directory=str(directories['native']),
        source_directory=source_path[:-12].decode('ascii'), short_limit=0, dirty_scratch=dirty.hex(),
        banks=banks, fs=FS, context_address=0, phases=phases, file_sha256=digest(path), file_size=len(expected),
        profile_initial_bytes=None if existing is None else existing.hex(), actual_file_operations=file.events,
        original_stage_sha256=stage_hashes)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--unsigned', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    names = ('tools/compare_native_campaign_checkpoint_signed_writer_tu15.cpp',
        'src/campaign/ai/native_campaign_checkpoint_signed_write_prefix_tu15.cpp',
        'src/campaign/ai/native_campaign_checkpoint_signed_signature_tu15.cpp',
        'src/campaign/ai/native_campaign_checkpoint_profile_file_tu15.cpp',
        'src/physics/native_tu15_arena_data.cpp', 'src/platform/native_synchronization.cpp',
        'src/runtime/source_runtime_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
        'src/assets/cache_file_snapshot.cpp')
    sources = tuple(ROOT / path for path in names)
    proof = sources + (Path(__file__).resolve(),) + tuple(ROOT / path for path in (
        'include/halo2/native_campaign_checkpoint_signed_write_prefix_tu15.hpp',
        'include/halo2/native_campaign_checkpoint_profile_file_tu15.hpp',
        'src/campaign/native_campaign_cache_queue_startup_tu15.hpp',
        'src/campaign/native_campaign_cache_signature_lifecycle_tu15.hpp',
        'src/campaign/native_campaign_cache_signature_sdk_tu15.hpp', 'src/campaign/native_campaign_cache_sha1_tu15.hpp',
        'tools/validate_native_campaign_checkpoint_signed_write_prefix_tu15.py',
        'tools/validate_native_campaign_checkpoint_signed_write_tu15.py',
        'tools/validate_native_campaign_checkpoint_signed_payload_tu15.py', 'tools/original_audio_cpu.py'))
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    image = Xbe(NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    code = _Code(image, '.text')
    for site, target in CALLS.items():
        instruction = code.at(site)
        assert instruction.mnemonic == 'call' and instruction.operands[0].imm == target and instruction.size == 5
    for ordinal, (site, _, _) in FILE_IMPORTS.items():
        instruction = code.at(site)
        assert instruction.mnemonic == 'call' and int.from_bytes(image.read(instruction.operands[0].mem.disp, 4), 'little') == ordinal
    assert image.read(0x2b7bbc, 16) == struct.pack('<4I', 0x2b7846, 0x2b7987, 0x2b7a9e, 0x2b7b04)
    profiles = {row['name']: row for row in profile_cases(image.read(SUFFIX, 16))}
    data = (bytes((n * 43 + 79) & 255 for n in range(256)) * ((EXTENT + 255) // 256))[:EXTENT]
    data_path = scratch / 'owned-writer-input'
    if not args.unsigned:
        data_path.write_bytes(data)
    mappings = [] if args.unsigned else [(INPUT, 0x400000), (HEAP, HEAP_BYTES), (KERNEL_BASE, 0x2c000)]
    with OriginalAudioCpu(image, scratch / 'original-complete-writer', 0x027f, 0x1f80,
        mappings, source_bank_bytes=0x1020000) as cpu:
        set_fs(cpu)
        if args.unsigned:
            cpu.write(FS, struct.pack('<II', 0xffffffff, TLS_TABLE) + bytes(0x1c) + b'\x02' + bytes(0xb))
            put(cpu, TLS_TABLE, TLS)
        else:
            cpu.write(KERNEL_BASE, kernel_bytes(image))
            for _, cell, export, *_ in KERNEL_EDGES.values():
                put(cpu, cell, export)
        rows = []
        for case in UNSIGNED_ROWS if args.unsigned else CASE_ROWS:
            cpu.write(SCRATCH, bytes(SCRATCH_SIZE))
            queue = start_scratch(cpu, code)
            profile = profiles[case[1]]
            rows.append(capture_unsigned(cpu, code, queue, scratch, profile, case) if args.unsigned else
                capture(cpu, code, queue, scratch, profile, case, data, data_path))
    fixture = scratch / 'signed-writer.json'
    fixture.write_text(json.dumps(rows))
    common = COMPARE_PREFIX.replace('#include "campaign/native_campaign_menu_local_users_tu15.hpp"\n', '').replace(
        'namespace menu = native_campaign_menu_local_users_tu15;\n', '')
    (scratch / 'checkpoint_signed_writer_comparison_memory.hpp').write_text(common)
    outputs = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        for row in rows:
            path = Path(row['host_directory']) / 'auxilary.bin'
            if row.get('profile_initial_bytes') is not None:
                path.write_bytes(bytes.fromhex(row['profile_initial_bytes']))
            elif row.get('profile_initial_tail'):
                path.write_bytes(bytes([0xbc]) * (EXTENT + 20) + bytes.fromhex(row['profile_initial_tail']))
            else:
                path.unlink(missing_ok=True)
        run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math', '-pthread',
            '-I', scratch, '-I', ROOT / 'include', '-I', ROOT / 'src', *sources, '-o', binary])
        outputs[compiler] = run([binary, fixture])
        print(outputs[compiler], flush=True)
        for row in rows:
            path = Path(row['host_directory']) / 'auxilary.bin'
            assert path.stat().st_size == row['file_size'] and digest(path) == row['file_sha256']
    assert hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_xbe_sha256=NEW_PIN, original_kernel_sha256=[] if args.unsigned else [CODE_PIN, DATA_PIN],
        original_writer_sha256=hashlib.sha256(image.read(WORKER_ENTRY, 0x2b7bcc - WORKER_ENTRY)).hexdigest(),
        cases=[dict(name=row['name'], callbacks=len(row['phases']), instructions=sum(p['instructions'] for p in row['phases']),
                    stores=sum(len(p['stores']) for p in row['phases']), file_operations=row['actual_file_operations'],
                    file_bytes=row['file_size'], sha256=row['file_sha256'], reference_callback_sha256=row['original_stage_sha256'])
               for row in rows], native_results=outputs, real_file_bytes_and_cleanup=True,
        source_startup_published_scratch=True, original_instruction_patches=[], test_key_and_native_test_heap=not args.unsigned,
        unsigned_no_header=args.unsigned, original_no_header_parent=hex(0x127350) if args.unsigned else None,
        production_binding=False, production_key_authenticated=False, power_loss_durability_tested=False,
        source_hashes=hashes, owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
