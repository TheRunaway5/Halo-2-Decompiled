#!/usr/bin/env python3
"""Compare durable checkpoint payload reads and signature publication on original i386."""

import argparse
import ctypes
import hashlib
import hmac
import json
import os
from pathlib import Path
import struct

from validate_native_campaign_ai_save_timer_tu15 import digest, run
from validate_native_campaign_cache_blocking_read_tu15 import initialize_queue, put, step, word
from validate_native_campaign_cache_header_validation_tu15 import run_until
from validate_native_campaign_cache_signature_lifecycle_tu15 import (
    CODE_PIN, DATA_PIN, DIRECTORY, FS, HEAP, HEAP_BYTES, KERNEL_BASE, KERNEL_EDGES, KEYS,
    bootstrap_heap, kernel_bytes, set_fs, words,
)
from validate_native_campaign_checkpoint_signed_file_tu15 import (
    CLOSE, HANDLE, IMPORTS, JOIN, OPEN, READ, TestProfile, TLS, TLS_TABLE, authenticate,
)
from validate_native_campaign_checkpoint_signed_queue_tu15 import SIGNED_FILE, capture as capture_queue
from validate_native_campaign_checkpoint_signed_read_tu15 import HEADER_DEST, SUFFIX, cases as profile_cases
from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, ROOT, Xbe, _Code, destinations, frame,
)

PAYLOAD = 0x4000000
SCRATCH = 0x506BA0
ALT_SCRATCH = 0x4000800
CONTEXT = 0xA000000
SEEK = 0x2DC378
PROFILE_KEY = bytes([0x21, 0x0b, 0x89, 0xb7, 0xe3, 0x41, 0x4d, 0x72, 0x55, 0x02, 0xda, 0x17, 0x44, 0xaf, 0x08, 0x13])
SIGNATURE = {0x2E07E5: 0x2B772D, 0x2E07F9: None, 0x2E0847: None}
FILE_RETURNS = {OPEN: (0x2B76E8,), READ: (0x2B7708, 0x2B7650, 0x2B7559), CLOSE: (0x2B75B8,), SEEK: (0x2B7636, 0x2B753E)}
KEY_HANDLES = {0x2b7730, 0x2b7744, 0x2b7669, 0x2b756c, 0x2b75c2}
PROFILES = (
    ('scratch_multichunk_match', 'title_first', 137, ALT_SCRATCH, 49, 'match', True),
    ('default_scratch_match', 'fallback_first_match', 286, SCRATCH, 0x8000, 'match', True),
    ('direct_full_arena', 'fallback_full_read', 0x3fe000, SCRATCH, 0x8000, 'match', True),
    ('mismatch_first_word', 'title_selected_group', 147, SCRATCH, 76, 'first', False),
    ('mismatch_last_word', 'title_exact_last_row', 190, ALT_SCRATCH, 65, 'last', False),
    ('short_trailer', 'title_selected_group', 180, SCRATCH, 96, 'trailer_short', False),
    ('short_payload', 'title_first', 190, ALT_SCRATCH, 64, 'payload_short', False),
    ('zero_payload_match', 'title_first', 0, SCRATCH, 0x8000, 'match', True),
)


class SignedProfile(TestProfile):
    def invoke(self, cpu, code, regs):
        if regs.rip != 0x800000e2:
            return super().invoke(cpu, code, regs)
        ret, alias, status, position, width, information_class = struct.unpack('<6I', cpu.read(regs.rsp, 24))
        assert (ret, alias, width, information_class) == (0x2dc43d, HANDLE, 8, 0xe)
        offset, = struct.unpack('<Q', cpu.read(position, 8))
        assert os.lseek(self.descriptor, offset, os.SEEK_SET) == offset
        cpu.write(status, words(0, 8))
        self.calls.append(['seek', offset])
        regs.rax, regs.rsp, regs.rip = 0, regs.rsp + 24, ret
        cpu.trace(13, 0, ctypes.addressof(regs))
        return regs


def profile_bytes(header_size, payload_size, variation):
    cleartext = (bytes((index * 29 + 37) & 255 for index in range(256)) *
        ((header_size + payload_size + 255) // 256))[:header_size + payload_size]
    signature = bytearray(hmac.digest(PROFILE_KEY, cleartext, 'sha1'))
    if variation == 'first':
        signature[0] ^= 0x80
    if variation == 'last':
        signature[-1] ^= 0x80
    if variation == 'payload_short':
        return cleartext[:-11], cleartext
    if variation == 'trailer_short':
        signature.pop()
    return cleartext + signature, cleartext


def boot_signature(cpu, code):
    bootstrap_heap(cpu, code)
    certificate = bytearray(0x9c)
    struct.pack_into('<I', certificate, 8, 0x4d530064)
    cpu.write(DIRECTORY, certificate)
    cpu.write(KEYS, PROFILE_KEY)
    cpu.write(0x10118, words(DIRECTORY))
    cpu.write(0x41b744, words(KEYS))


def capture(cpu, code, queue, scratch, profile, case):
    name, _, size, buffer, capacity, variation, accepted = case
    header_size = 0 if profile['full'] else 0x1288
    image_bytes, cleartext = profile_bytes(header_size, size, variation)
    paths = []
    for kind in ('reference', 'native'):
        parent = scratch / 'profiles' / name / kind
        parent.mkdir(parents=True)
        target = parent / 'auxilary.bin'
        target.write_bytes(image_bytes)
        paths.append(target)

    boot_signature(cpu, code)
    queue_run = capture_queue(cpu, code, queue, name, profile, (), 17, True)
    regs = cpu.registers()
    assert regs.rip == SIGNED_FILE
    packet = word(cpu, regs.rsp + 4)
    args = packet + 4
    state = word(cpu, args + 0x1c)
    source_name = cpu.read(state + 8, 0x100).split(b'\0', 1)[0]
    if profile['full']:
        put(cpu, args + 8, PAYLOAD)
    else:
        put(cpu, args + 0xc, size)
    cpu.write(0x50eba0, words(0xa49a6d72, buffer, capacity, 0x61524357))
    cpu.write(HEADER_DEST, b'\xa5' * 0x1288)
    output, output_bytes = (PAYLOAD, size) if profile['full'] else (buffer, capacity)
    cpu.write(output, b'\x89' * output_bytes)
    ranges = {HEADER_DEST: 0x1288, output: output_bytes, 0x46a0c8: 12, 0x50eba0: 16,
        0x10118: 4, 0x41b744: 4, DIRECTORY: 0x9c, KEYS: 16, FS: 0x30, TLS_TABLE: 4, TLS: 12, 0x56ee28: 4}
    ranges.update({address: len(raw) // 2 for address, raw, _ in queue_run['worker']['banks']})
    ranges[CONTEXT] = 0x7c
    original = {at: (b'\0' * n if at == CONTEXT else cpu.read(at, n)) for at, n in ranges.items()}
    signed_sp = regs.rsp
    caller_sp = signed_sp + 24
    rows = []
    signature_calls = []
    visits = 0
    with SignedProfile(paths[0], source_name) as platform:
        while True:
            assert regs.rip == SIGNED_FILE and regs.rsp == signed_sp
            before = frame(cpu, regs) | {'fs_base': FS}
            call_args = cpu.read(signed_sp, 16).hex()
            before_phase = cpu.read(args + 0x21, 1)[0]
            ordered_stores = []
            while regs.rip != JOIN:
                pc = regs.rip
                assert SIGNED_FILE <= pc < 0x2b777f and visits < 8500, (name, hex(pc))
                visits += 1
                if pc in (0x2b74fa, 0x2b776c, 0x2b76b2, 0x2b75a2):
                    output_at = regs.rsp + 0x10 if pc == 0x2b74fa else regs.rax + 0x108
                    writes = [(output_at, 4)]
                else:
                    writes = destinations(code.at(pc), regs)
                regs = step(cpu, regs, code)
                for at, width in writes:
                    value = cpu.read(at, width).hex()
                    ordered_stores.append([pc, at, 'signed-context' if pc in KEY_HANDLES else value])
                if regs.rip in FILE_RETURNS:
                    stop = word(cpu, regs.rsp)
                    assert stop in FILE_RETURNS[regs.rip]
                    while regs.rip != stop:
                        if regs.rip in IMPORTS or regs.rip == 0x800000e2:
                            regs = platform.invoke(cpu, code, regs)
                        else:
                            regs = step(cpu, regs, code)
                elif regs.rip in SIGNATURE:
                    stop = word(cpu, regs.rsp)
                    assert stop in (0x2b772d, 0x2b774a, 0x2b766f, 0x2b7572, 0x2b75c8)
                    signature_calls.append([regs.rip, stop])
                    regs = run_until(cpu, stop)
            response = int(regs.rax)
            assert response in (0, 1)
            rows.append(dict(before=before, call_args=call_args, after=frame(cpu, regs), stores=ordered_stores,
                phase_before=before_phase, phase_after=cpu.read(args + 0x21, 1)[0], transferred=word(cpu, args + 0x14),
                progress=word(cpu, state + 0x108)))
            if response == 1:
                break
            assert len(rows) < 12
            cpu.prepare(0x12362f, caller_sp, dict(zip(REGS, frame(cpu, regs)['gp'], strict=True)) | {'rsi': packet - 8, 'rsp': caller_sp})
            regs = cpu.registers()
            while regs.rip != SIGNED_FILE:
                regs = step(cpu, regs, code)
        assert platform.descriptor is None
    assert cpu.read(state + 2, 1)[0] == accepted and signature_calls[-1][0] == 0x2e0847
    assert (signature_calls[-1][1] == 0x2b7572) == (variation not in ('trailer_short', 'payload_short'))
    assert rows[0]['phase_before'] == 0 and rows[0]['phase_after'] == 1
    assert rows[-1]['phase_before'] == (1 if variation == 'payload_short' else 2)
    if profile['full']:
        assert cpu.read(PAYLOAD, size) == cleartext
    if header_size:
        assert cpu.read(HEADER_DEST, header_size) == cleartext[:header_size]

    # Only mutable source-owned state survives between native worker passes.
    # Scratch payload bytes are summarized by hash, and handles are compared by
    # lifetime because the two allocators own different address spaces.
    request = bytearray(cpu.read(args, 0x22))
    request[0x18:0x1c] = b'\0' * 4
    initial = [[address, None if address == output else data.hex(), len(data)] for address, data in original.items()]
    return dict(name=name, initial=initial, phases=rows, profile_path=str(paths[1]), source_name=source_name.hex(),
        signature_calls=signature_calls, worker_instructions=visits, accepted=accepted,
        file_calls=platform.calls, request_at=args, request=bytes(request).hex(), output_state=state,
        result_state=cpu.read(state, 0x10c).hex(), header=cpu.read(HEADER_DEST, 0x1288).hex(),
        buffer_at=output, buffer_bytes=output_bytes, heap_slot=CONTEXT,
        buffer_expected=str(scratch / f'{name}-buffer.bin'), shared_descriptor=cpu.read(0x50eba0, 16).hex(),
        expected_buffer=cpu.read(output, output_bytes))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    worker = ROOT / 'src/campaign/ai/native_campaign_checkpoint_signed_file_tu15.cpp'
    signer = ROOT / 'src/campaign/ai/native_campaign_checkpoint_signed_signature_tu15.cpp'
    comparator = ROOT / 'tools/compare_native_campaign_checkpoint_signed_payload_tu15.cpp'
    proof = (worker, signer, comparator, Path(__file__).resolve(),
        ROOT / 'include/halo2/native_campaign_checkpoint_signed_file_tu15.hpp',
        ROOT / 'include/halo2/native_campaign_checkpoint_signed_signature_tu15.hpp',
        ROOT / 'src/campaign/native_campaign_cache_signature_sdk_tu15.hpp',
        ROOT / 'src/campaign/native_campaign_cache_signature_lifecycle_tu15.hpp',
        ROOT / 'src/campaign/native_campaign_cache_sha1_tu15.hpp', ROOT / 'tools/original_audio_cpu.py',
        ROOT / 'tools/validate_native_campaign_cache_signature_lifecycle_tu15.py',
        ROOT / 'tools/validate_native_campaign_checkpoint_signed_file_tu15.py',
        ROOT / 'tools/validate_native_campaign_checkpoint_signed_queue_tu15.py',
        ROOT / 'tools/validate_native_campaign_checkpoint_signed_read_tu15.py')
    source_hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    image = Xbe(NEW_DEFAULT)
    code = _Code(image, '.text')
    body = authenticate(image, code)
    assert code.at(0x2dc437).operands[0].mem.disp == 0x41b664 and image.read(0x41b664, 4) == words(0x800000e2)
    profiles = {row['name']: row for row in profile_cases(image.read(SUFFIX, 16))}
    with OriginalAudioCpu(image, scratch / 'original-durable-signed-payload', 0x027f, 0x1f80,
        [(PAYLOAD, 0x400000), (HEAP, HEAP_BYTES), (KERNEL_BASE, 0x2c000)], source_bank_bytes=0x1020000) as cpu:
        set_fs(cpu)
        cpu.write(KERNEL_BASE, kernel_bytes(image))
        for _, cell, export, *_ in KERNEL_EDGES.values():
            cpu.write(cell, words(export))
        queue = initialize_queue(cpu, code)
        rows = [capture(cpu, code, queue, scratch, profiles[case[1]], case) for case in PROFILES]
    payload_digests = {}
    for row in rows:
        buffer = row.pop('expected_buffer')
        payload_digests[row['name']] = hashlib.sha256(buffer).hexdigest()
        Path(row['buffer_expected']).write_bytes(buffer)
    fixture = scratch / 'signed-payload.json'
    fixture.write_text(json.dumps(rows))
    common = COMPARE_PREFIX.replace('#include "campaign/native_campaign_menu_local_users_tu15.hpp"\n', '').replace(
        'namespace menu = native_campaign_menu_local_users_tu15;\n', '')
    (scratch / 'checkpoint_signed_payload_comparison_memory.hpp').write_text(common)
    outputs = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', scratch, '-I', ROOT / 'include', '-I', ROOT / 'src', comparator, worker, signer, '-o', binary])
        outputs[compiler] = run([binary, fixture])
        print(outputs[compiler], flush=True)
    assert source_hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_worker_sha256=body,
        original_kernel_sha256=[CODE_PIN, DATA_PIN], original_worker_instructions=sum(row['worker_instructions'] for row in rows),
        physical_worker_passes=sum(len(row['phases']) for row in rows),
        worker_ordered_stores=sum(len(phase['stores']) for row in rows for phase in row['phases']),
        cases=[dict(name=row['name'], result=row['accepted'], passes=len(row['phases']), signed_calls=row['signature_calls'],
                    real_file_calls=row['file_calls'], payload_sha256=payload_digests[row['name']]) for row in rows],
        original_instruction_patches=[], supplied_worker_or_signature_outcomes=False, native_results=outputs,
        source_hashes=source_hashes, owned_scratch=str(scratch), retained_large_artifacts=[], production_binding=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
