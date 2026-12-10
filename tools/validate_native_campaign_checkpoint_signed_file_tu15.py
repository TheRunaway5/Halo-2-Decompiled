#!/usr/bin/env python3
"""Compare the initial signed-file worker against an owned TU1.5 profile."""

import argparse
import ctypes
import hashlib
import json
import os
from pathlib import Path
import struct

from generate_physics_live_support_tu15 import complete_body
from validate_native_campaign_ai_save_timer_tu15 import digest, run
from validate_native_campaign_cache_blocking_read_tu15 import initialize_queue, put, step, word
from validate_native_campaign_cache_signature_lifecycle_tu15 import FS, set_fs
from validate_native_campaign_checkpoint_signed_queue_tu15 import SIGNED_FILE, capture as capture_queue
from validate_native_campaign_checkpoint_signed_read_tu15 import HEADER_DEST, SUFFIX, cases as profile_cases
from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, ROOT, Xbe, _Code, destinations, frame,
)

JOIN, OPEN, READ, CLOSE, SIGNATURE = 0x1AB3D0, 0x2DC640, 0x2DC131, 0x2DBE2A, 0x2E07E5
RETURNS = {OPEN: (0x2B76E8, 1), READ: (0x2B7708, 2), CLOSE: (0x2B75B8, 3)}
IMPORTS = {
    0x80000121: (0x2DC6A5, 0x41B620, 2, 'string'),
    0x800000BE: (0x2DC762, 0x41B660, 9, 'open'),
    0x800000DB: (0x2DC1C5, 0x41B6AC, 8, 'read'),
    0x800000BB: (0x2DBE2E, 0x41B624, 1, 'close'),
    0x8000012D: (0x2DBC88, 0x41B610, 1, 'error'),
}
HANDLE, TLS_TABLE, TLS = 0x70, 0x1007200, 0x1007300
PROFILES = (
    ('complete_header', 'title_first', 0x1290, True, False),
    ('complete_zero_header', 'fallback_full_read', 41, True, False),
    ('short_header', 'fallback_first_match', 157, False, False),
    ('empty_header', 'title_first', 0, False, False),
    ('file_created_by_open', 'title_exact_last_row', None, False, False),
    ('profile_directory_absent', 'title_selected_group', None, False, False),
    ('canceled_before_open', 'title_first', 53, False, True),
    ('unsigned_total_on_canceled_job', 'title_first', 53, False, True),
)


class TestProfile:
    def __init__(self, path, original_name):
        self.path, self.original_name = path, original_name
        self.descriptor = None
        self.calls = []

    def __enter__(self):
        return self

    def __exit__(self, *_):
        if self.descriptor is not None:
            os.close(self.descriptor)

    def invoke(self, cpu, code, regs):
        site, _, argc, role = IMPORTS[regs.rip]
        ret, *args = struct.unpack(f'<{argc + 1}I', cpu.read(regs.rsp, (argc + 1) * 4))
        assert ret == site + code.at(site).size
        result = 0
        if role == 'string':
            descriptor, source = args
            assert cpu.read(source, len(self.original_name) + 1) == self.original_name + b'\0'
            cpu.write(descriptor, struct.pack('<HHI', len(self.original_name), len(self.original_name) + 1, source))
        elif role == 'open':
            handle, access, attributes, status, allocation, flags, share, disposition, options = args
            assert (access, allocation, flags, share, disposition, options) == (0x80100080, 0, 0, 0, 3, 0x60)
            root, name, attributes_flags = struct.unpack('<III', cpu.read(attributes, 12))
            assert (root, attributes_flags) == (0xfffffffd, 0x40)
            length, _, source = struct.unpack('<HHI', cpu.read(name, 8))
            assert cpu.read(source, length) == self.original_name and self.descriptor is None
            existed = self.path.is_file()
            try:
                self.descriptor = os.open(self.path, os.O_CREAT | os.O_RDONLY | os.O_CLOEXEC | os.O_NOFOLLOW, 0o600)
            except FileNotFoundError:
                result = 0xc000003a
            else:
                put(cpu, handle, HANDLE)
                cpu.write(status, struct.pack('<II', 0, 1 if existed else 2))
            self.calls.append(['open', result, existed])
        elif role == 'read':
            alias, event, notification, context, status, destination, count, position = args
            assert (alias, event, notification, context, position) == (HANDLE, 0, 0, 0, 0)
            payload = os.read(self.descriptor, count)
            if payload:
                cpu.write(destination, payload)
            elif count:
                result = 0xc0000011
            cpu.write(status, struct.pack('<II', result, len(payload)))
            self.calls.append(['read', count, len(payload)])
        elif role == 'close':
            assert args == [HANDLE] and self.descriptor is not None
            os.close(self.descriptor)
            self.descriptor = None
            self.calls.append(['close'])
        else:
            assert args == [0xc000003a]
            result = 3
        regs.rax, regs.rsp, regs.rip = result, regs.rsp + 4 * (argc + 1), ret
        cpu.trace(13, 0, ctypes.addressof(regs))
        return regs


def authenticate(image, code):
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    for ordinal, (site, cell, _, _) in IMPORTS.items():
        ins = code.at(site)
        assert ins.mnemonic == 'call' and ins.operands[0].mem.disp == cell
        assert struct.unpack('<I', image.read(cell, 4))[0] == ordinal
    for site, target in ((0x2B76E3, OPEN), (0x2B7703, READ), (0x2B75B3, CLOSE), (0x2B7728, SIGNATURE)):
        ins = code.at(site)
        assert ins.mnemonic == 'call' and ins.operands[0].imm == target
    assert image.read(0x46a0c8, 4) == struct.pack('<f', 2**32)
    return hashlib.sha256(b''.join(code.at(site).bytes for site in sorted(complete_body(code, SIGNED_FILE).code))).hexdigest()


def create_profiles(scratch, name, length):
    directories = {}
    for lane in ('original', 'native'):
        directory = scratch / 'profiles' / name / lane
        directory.mkdir(parents=True)
        if name == 'profile_directory_absent':
            directory = directory / 'absent'
        path = directory / 'auxilary.bin'
        if length is not None:
            path.write_bytes(bytes((index * 71 + 17) & 255 for index in range(length)))
        directories[lane] = path
    return directories


def capture(cpu, code, queue, scratch, name, profile, length, signed, canceled):
    files = create_profiles(scratch, name, length)
    queue_run = capture_queue(cpu, code, queue, name, profile, (), 5, True)
    regs = cpu.registers()
    assert regs.rip == SIGNED_FILE
    request = word(cpu, regs.rsp + 8)
    state = word(cpu, request + 0x1c)
    source_name = cpu.read(state + 8, 0x100).split(b'\0', 1)[0]
    cpu.write(HEADER_DEST, b'\xa5' * 0x1288)
    if canceled:
        cpu.write(state + 1, b'\x80')
    if name == 'unsigned_total_on_canceled_job':
        put(cpu, request + 0x0c, 0xff432121)
    ranges = {HEADER_DEST: 0x1288, 0x46a0c8: 4, FS: 0x30, TLS_TABLE: 4, TLS: 12}
    ranges.update({address: len(raw) // 2 for address, raw, _ in queue_run['worker']['banks']})
    snapshots = lambda: {address: cpu.read(address, size) for address, size in ranges.items()}
    segments, child_steps, phase, timeline, stores, sites = [], 0, 0, [], [], []
    before, banks = frame(cpu, regs), snapshots()
    first_memory = banks
    with TestProfile(files['original'], source_name) as platform:
        for _ in range(600):
            at = regs.rip
            if at in (*RETURNS, SIGNATURE, JOIN):
                if at == SIGNATURE:
                    assert struct.unpack('<2I', cpu.read(regs.rsp, 8)) == (0x2B772D, 0)
                segments.append(dict(phase=phase, target=at, before=before, after=frame(cpu, regs),
                    stores=stores, sites=sites,
                    banks=[[address, old.hex(), cpu.read(address, len(old)).hex()] for address, old in banks.items()]))
                timeline.extend(stores)
                if at in (SIGNATURE, JOIN):
                    break
                resume, phase = RETURNS[at]
                while regs.rip != resume:
                    child_steps += 1
                    assert child_steps < 500
                    if regs.rip in IMPORTS:
                        regs = platform.invoke(cpu, code, regs)
                    else:
                        regs = step(cpu, regs, code)
                before, banks = frame(cpu, regs), snapshots()
                stores, sites = [], []
                continue
            assert SIGNED_FILE <= at < 0x2b777f, hex(at)
            sites.append(at)
            writes = [(regs.rsp + 0x10, 4)] if at == 0x2b74fa else destinations(code.at(at), regs)
            pending = [(where, n, cpu.read(where, n).hex()) for where, n in writes]
            regs = step(cpu, regs, code)
            stores.extend([at, where, old, cpu.read(where, n).hex()] for where, n, old in pending)
        else:
            raise AssertionError('Original file worker did not reach its admitted boundary')
        assert (regs.rip == SIGNATURE) == signed
        assert any(0x2b74f1 in segment['sites'] for segment in segments) == (name == 'unsigned_total_on_canceled_job')
        assert (platform.descriptor is not None) == signed
        if not signed:
            assert regs.rip == JOIN and regs.rax == 1
        if canceled:
            assert not platform.calls
        elif name == 'profile_directory_absent':
            assert platform.calls == [['open', 0xc000003a, False]] and word(cpu, TLS + 8) == 3
        else:
            count = 0 if profile['full'] else 0x1288
            assert platform.calls[:2] == [['open', 0, length is not None], ['read', count, min(count, length or 0)]]
            if not signed:
                assert platform.calls[-1] == ['close']
    return dict(name=name, phases=segments, initial=[(at, data.hex()) for at, data in first_memory.items()],
        calls=platform.calls, child_steps=child_steps, native_path=str(files['native']), source_name=source_name.hex(),
        created=files['original'].is_file(), signed=signed, stores=timeline, request=request, request_bytes=cpu.read(request, 0x22).hex(),
        output_state=state, state_bytes=cpu.read(state, 0x10c).hex(), header=cpu.read(HEADER_DEST, 0x1288).hex())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    source = ROOT / 'src/campaign/ai/native_campaign_checkpoint_signed_file_tu15.cpp'
    comparator = ROOT / 'tools/compare_native_campaign_checkpoint_signed_file_tu15.cpp'
    proof = (source, comparator, Path(__file__).resolve(), ROOT / 'include/halo2/native_campaign_checkpoint_signed_file_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp', ROOT / 'src/audio/native_tu15_sound_x87_primitives.hpp',
        ROOT / 'tools/original_audio_cpu.py', ROOT / 'tools/validate_native_campaign_cache_signature_lifecycle_tu15.py',
        ROOT / 'tools/validate_native_campaign_checkpoint_signed_queue_tu15.py',
        ROOT / 'tools/validate_native_campaign_checkpoint_signed_read_tu15.py',
        ROOT / 'tools/validate_native_campaign_menu_local_users_tu15.py', ROOT / 'tools/validate_native_campaign_game_exit_tu15.py')
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    image = Xbe(NEW_DEFAULT)
    code = _Code(image, '.text')
    body = authenticate(image, code)
    profiles = {row['name']: row for row in profile_cases(image.read(SUFFIX, 16))}
    with OriginalAudioCpu(image, scratch / 'original-signed-worker', 0x027f, 0x1f80, source_bank_bytes=0x1020000) as cpu:
        set_fs(cpu)
        cpu.write(FS, struct.pack('<II', 0xffffffff, TLS_TABLE) + bytes(0x1c) + b'\x02' + bytes(0xb))
        put(cpu, TLS_TABLE, TLS)
        put(cpu, 0x48c920, 0)
        queue = initialize_queue(cpu, code)
        rows = []
        for name, profile, length, signed, canceled in PROFILES:
            cpu.write(TLS, struct.pack('<III', 0, 0, 0xd1a5e999))
            rows.append(capture(cpu, code, queue, scratch, name, profiles[profile], length, signed, canceled))
    fixture = scratch / 'signed-worker.json'
    fixture.write_text(json.dumps(rows))
    common = COMPARE_PREFIX.replace('#include "campaign/native_campaign_menu_local_users_tu15.hpp"\n', '').replace(
        'namespace menu = native_campaign_menu_local_users_tu15;\n', '')
    (scratch / 'checkpoint_signed_file_comparison_memory.hpp').write_text(common)
    outputs = {}
    for compiler in ('g++', 'clang++'):
        for row, (_, _, length, _, _) in zip(rows, PROFILES, strict=True):
            if length is None:
                Path(row['native_path']).unlink(missing_ok=True)
        binary = scratch / compiler
        run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', scratch, '-I', ROOT / 'include', '-I', ROOT / 'src', comparator, source, '-o', binary])
        outputs[compiler] = run([binary, fixture])
        print(outputs[compiler], flush=True)
    assert hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_body_sha256=body,
        original_worker_frames=len(rows), original_signed_handoffs=sum(row['signed'] for row in rows),
        original_completed_negatives=sum(not row['signed'] for row in rows),
        compared_worker_phases=sum(len(row['phases']) for row in rows), worker_ordered_stores=sum(len(row['stores']) for row in rows),
        original_worker_instructions=sum(len(lane['sites']) for row in rows for lane in row['phases']),
        original_file_service_steps=sum(row['child_steps'] for row in rows),
        profile_operations={row['name']: row['calls'] for row in rows}, original_instruction_patches=[],
        supplied_worker_outcomes=False, native_results=outputs, source_hashes=hashes, owned_scratch=str(scratch),
        retained_large_artifacts=[], production_binding=False, signed_payload_verified=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
