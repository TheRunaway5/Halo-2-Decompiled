#!/usr/bin/env python3
"""Qualify original signed write-open and initial header signing on owned files."""

import argparse
import ctypes
import errno
import hashlib
import json
import os
from pathlib import Path
import struct

from validate_native_campaign_checkpoint_signed_payload_tu15 import (
    CODE_PIN, DATA_PIN, FS, HEAP, HEAP_BYTES, KERNEL_BASE, KERNEL_EDGES, boot_signature, kernel_bytes, set_fs,
)
from validate_native_campaign_checkpoint_signed_file_tu15 import IMPORTS, TLS
from validate_native_campaign_cache_header_validation_tu15 import run_until
from validate_native_campaign_checkpoint_signed_write_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, ROOT, SUFFIX, WORKER_ENTRY, Xbe, _Code,
    capture as capture_queue, digest, initialize_queue, profile_cases, put, run, step, word,
)
from validate_native_campaign_menu_local_users_tu15 import destinations, frame

FILE_ALIAS = 0xF4000100
CALLS = {0x2dc640: (0x2b785c, 0x2b7861), 0x2e07e5: (0x2b789f, 0x2b78a4), 0x2e07f9: (0x2b78b5, 0x2b78ba)}
STOP = {0x2b7b8f: 0, 0x2b7874: 1, 0x2b78c4: 2}
CASES = (
    ('existing_signed_header', 'title_first', False, (), 72, True, True),
    ('new_signed_header', 'fallback_first_match', False, (), 73, True, True),
    ('existing_size_branch', 'fallback_full_read', True, (), 74, False, True),
    ('linked_file_refusal', 'title_first', False, (), 75, True, True),
)


def original_open(cpu, code, regs, path, source_name, retain=None):
    status, alias = None, 0xffffffff
    while regs.rip != 0x2b7861:
        if regs.rip not in IMPORTS:
            regs = step(cpu, regs, code)
            continue
        site, _, argc, role = IMPORTS[regs.rip]
        resume, *args = struct.unpack(f'<{argc + 1}I', cpu.read(regs.rsp, 4 * (argc + 1)))
        assert resume == site + code.at(site).size
        value = 0
        if role == 'string':
            dest, src = args
            assert cpu.read(src, len(source_name) + 1) == source_name + b'\0'
            cpu.write(dest, struct.pack('<HHI', len(source_name), len(source_name) + 1, src))
        elif role == 'open':
            handle, access, attributes, iosb, allocation, flags, share, disposition, options = args
            assert (access, allocation, flags, share, disposition, options) == (0x40100080, 0, 0, 0, 3, 0x60)
            root, name, attribute_flags = struct.unpack('<III', cpu.read(attributes, 12))
            assert (root, attribute_flags) == (0xfffffffd, 0x40)
            length, _, src = struct.unpack('<HHI', cpu.read(name, 8))
            assert cpu.read(src, length) == source_name
            existed = path.is_file()
            try:
                fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_CLOEXEC | os.O_NOFOLLOW, 0o600)
            except OSError as error:
                assert error.errno == errno.ELOOP
                value = status = 0xc0000022
            else:
                if retain is None:
                    os.close(fd)
                else:
                    retain(fd)
                status, alias = 0, FILE_ALIAS
                put(cpu, handle, alias)
                cpu.write(iosb, struct.pack('<II', 0, 1 if existed else 2))
        else:
            assert role == 'error' and args == [0xc0000022]
            value = 5
        regs.rax, regs.rsp, regs.rip = value, regs.rsp + 4 * (argc + 1), resume
        cpu.trace(13, 0, ctypes.addressof(regs))
    assert status is not None and regs.rax == alias
    return regs, alias


def capture(cpu, code, queue, scratch, profile, case):
    name = case[0]
    boot_signature(cpu, code)
    queue_result = capture_queue(cpu, code, queue, profile, case)
    assert queue_result['worker'] is not None
    regs = cpu.registers()
    assert regs.rip == WORKER_ENTRY and regs.fs_base == FS
    request = word(cpu, regs.rsp + 8)
    state = word(cpu, request + 0x1c)
    header, header_length = word(cpu, request + 4), word(cpu, request + 8)
    if header_length:
        cpu.write(header, bytes((n * 43 + 79) & 255 for n in range(header_length)))
    source_name = cpu.read(state + 8, 0x100).split(b'\0', 1)[0]
    assert source_name.endswith(b'auxilary.bin')

    fixture = scratch / name
    dirs = {lane: fixture / lane for lane in ('original', 'native')}
    file_bytes = b'' if name == 'new_signed_header' else bytes((n * 17 + 7) & 255 for n in range(5011))
    for directory in dirs.values():
        directory.mkdir(parents=True)
        path = directory / 'auxilary.bin'
        if name == 'linked_file_refusal':
            target = directory / 'owned-test-target'
            target.write_bytes(file_bytes)
            path.symlink_to(target)
        elif file_bytes:
            path.write_bytes(file_bytes)

    ranges = {0x1000000: 0x20000, 0x10118: 4, 0x41b744: 4, 0x48c920: 4, 0x56ee28: 4, 0x2b7bbc: 4}
    if header_length:
        assert 0x1000000 <= header < header + header_length <= 0x1020000
    for at, old, _ in queue_result['worker']['banks']:
        size = len(old) // 2
        if not any(base <= at and at + size <= base + width for base, width in ranges.items()):
            ranges[at] = size
    before = frame(cpu, regs)
    banks = [[at, cpu.read(at, size).hex()] for at, size in sorted(ranges.items())]
    calls, stores = [], []
    alias, context, instructions = None, 0, 0
    while regs.rip not in STOP:
        pc = regs.rip
        if pc in CALLS:
            site, resume = CALLS[pc]
            assert pc == code.at(site).operands[0].imm and word(cpu, regs.rsp) == resume
            calls.append([site, pc])
            if pc == 0x2dc640:
                regs, alias = original_open(cpu, code, regs, dirs['original'] / 'auxilary.bin', source_name)
            else:
                args = struct.unpack('<2I' if pc == 0x2e07e5 else '<4I',
                    cpu.read(regs.rsp, 8 if pc == 0x2e07e5 else 16))
                assert args == ((resume, 0) if pc == 0x2e07e5 else (resume, context, header, header_length))
                regs = run_until(cpu, resume)
                if pc == 0x2e07e5:
                    context = regs.rax
                    assert HEAP < context < HEAP + HEAP_BYTES
                else:
                    assert not regs.rax
            continue
        assert WORKER_ENTRY <= pc < 0x2b78c4 and instructions < 120, hex(pc)
        writes = destinations(code.at(pc), regs)
        regs = step(cpu, regs, code)
        stores.extend([pc, address, cpu.read(address, size).hex()] for address, size in writes)
        instructions += 1
    assert alias is not None
    next_phase = STOP[regs.rip]
    assert next_phase == (0 if name == 'linked_file_refusal' else 2 if header_length else 1)
    assert word(cpu, request) == bool(context)
    retained = [(request, 0x22), (state, 0x10c), (TLS + 8, 4)]
    if context:
        retained.append((context, 0x7c))
    path = dirs['original'] / 'auxilary.bin'
    assert path.read_bytes() == file_bytes
    return dict(name=name, before=before, after=frame(cpu, regs), banks=banks, fs=FS,
        file_alias=alias, context_address=context, next=next_phase, calls=calls, stores=stores,
        retained=[[at, cpu.read(at, size).hex()] for at, size in retained],
        host_directory=str(dirs['native']), source_directory=source_name[:-12].decode('ascii'),
        profile_sha256=hashlib.sha256(file_bytes).hexdigest(), native_leaf_type='symlink' if path.is_symlink() else 'regular',
        native_created=not bool(file_bytes), original_worker_instructions=instructions)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    paths = ('tools/compare_native_campaign_checkpoint_signed_write_prefix_tu15.cpp',
        'src/campaign/ai/native_campaign_checkpoint_signed_write_prefix_tu15.cpp',
        'src/campaign/ai/native_campaign_checkpoint_signed_signature_tu15.cpp',
        'src/campaign/ai/native_campaign_checkpoint_profile_file_tu15.cpp',
        'src/runtime/source_runtime_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
        'src/assets/cache_file_snapshot.cpp')
    sources = tuple(ROOT / path for path in paths)
    proof = sources + (Path(__file__).resolve(),) + tuple(ROOT / path for path in (
        'include/halo2/native_campaign_checkpoint_signed_write_prefix_tu15.hpp',
        'include/halo2/native_campaign_checkpoint_profile_file_tu15.hpp',
        'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        'src/campaign/native_campaign_cache_signature_lifecycle_tu15.hpp',
        'src/campaign/native_campaign_cache_signature_sdk_tu15.hpp', 'src/campaign/native_campaign_cache_sha1_tu15.hpp',
        'tools/validate_native_campaign_checkpoint_signed_write_tu15.py',
        'tools/validate_native_campaign_checkpoint_signed_payload_tu15.py',
        'tools/validate_native_campaign_cache_signature_lifecycle_tu15.py', 'tools/original_audio_cpu.py'))
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    image = Xbe(NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    code = _Code(image, '.text')
    assert image.read(0x2b7bbc, 4) == struct.pack('<I', 0x2b7846)
    for target, (site, resume) in CALLS.items():
        instruction = code.at(site)
        assert instruction.mnemonic == 'call' and instruction.operands[0].imm == target and site + instruction.size == resume
    profiles = {row['name']: row for row in profile_cases(image.read(SUFFIX, 16))}
    with OriginalAudioCpu(image, scratch / 'original-write-prefix', 0x027f, 0x1f80,
        [(HEAP, HEAP_BYTES), (KERNEL_BASE, 0x2c000)], source_bank_bytes=0x1020000) as cpu:
        set_fs(cpu)
        cpu.write(KERNEL_BASE, kernel_bytes(image))
        for _, cell, export, *_ in KERNEL_EDGES.values():
            put(cpu, cell, export)
        queue = initialize_queue(cpu, code)
        rows = [capture(cpu, code, queue, scratch, profiles[case[1]], case) for case in CASES]
    fixture = scratch / 'write-prefix.json'
    fixture.write_text(json.dumps(rows))
    common = COMPARE_PREFIX.replace('#include "campaign/native_campaign_menu_local_users_tu15.hpp"\n', '').replace(
        'namespace menu = native_campaign_menu_local_users_tu15;\n', '')
    (scratch / 'checkpoint_signed_write_prefix_comparison_memory.hpp').write_text(common)
    outputs = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        for row in rows:
            if row['native_created']:
                (Path(row['host_directory']) / 'auxilary.bin').unlink(missing_ok=True)
        run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math', '-pthread',
             '-I', scratch, '-I', ROOT / 'include', '-I', ROOT / 'src', *sources, '-o', binary])
        outputs[compiler] = run([binary, fixture])
        print(outputs[compiler], flush=True)
        for row in rows:
            path = Path(row['host_directory']) / 'auxilary.bin'
            assert digest(path) == row['profile_sha256'] and path.is_symlink() == (row['native_leaf_type'] == 'symlink')
    assert hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_xbe_sha256=NEW_PIN, original_kernel_sha256=[CODE_PIN, DATA_PIN],
        original_prefix_sha256=hashlib.sha256(image.read(WORKER_ENTRY, 0x2b78c4 - WORKER_ENTRY)).hexdigest(),
        cases=[dict(name=row['name'], original_instructions=row['original_worker_instructions'],
                    ordered_stores=len(row['stores']), actual_calls=row['calls'], continuation=list(STOP)[row['next']]) for row in rows],
        native_results=outputs, real_profile_open=True, existing_file_bytes_preserved=True,
        test_key_and_native_test_heap=True, signed_publication_complete=False, production_binding=False,
        original_instruction_patches=[], supplied_signer_outcomes=False, source_hashes=hashes,
        owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
