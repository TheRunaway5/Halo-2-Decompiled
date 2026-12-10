#!/usr/bin/env python3
"""Compare the TU1.5 D3D parked submission path with unchanged i386 code."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
for seed in sorted(ROOT.glob('.local/*/python')):
    if (seed / 'capstone').is_dir():
        sys.path.insert(0, str(seed))
        break

import validate_native_array_growth_tu15 as reference

PRELUDE, CALL, RETURN = 0x149a0e, 0x149a14, 0x149a19
ENTRY, FLUSH_CALL, FLUSH = 0x404d10, 0x404d27, 0x404ec0
DEVICE, LIMIT, REROUTED = 0x4001000, 0x4004000, 0x4004010
BINDING, CURSOR = 0x411568, 0x411560
SECTION_PIN = '5394eabc8802eb1848c6eef29ab793680d061bb5f5290d6d5f11b711e7be988f'
WAIT_PIN = '7a67dd776fbf564ef6258e918f056879c79312e724cbb2ac685187cf60a1584c'
FLUSH_PIN = '3e7c27c36f4fb49fb62d1d9fc86c010ff96c2af68230ad139bb8a2808a69bce4'
BOOT_CAPTURE_PIN = 'a2716cca6280369369938a0c05f9433ec2303fe2633cbada7fb27a128a4ebcba'
PFB_READ = 0x404ece


def source_metadata(image, banks, implicit_stack):
    section = image.section('D3D')
    assert (section.va, section.rsize) == (0x3ff320, 0xfb84)
    assert hashlib.sha256(image.section_bytes(section)).hexdigest() == SECTION_PIN
    for address, size, pin in ((ENTRY, 0xa2, WAIT_PIN), (FLUSH, 0x2d, FLUSH_PIN)):
        assert hashlib.sha256(image.read(address, size)).hexdigest() == pin

    text = reference._Code(image, '.text')
    assert image.read(PRELUDE, 6).hex() == '8b1568154100'
    caller = text.at(CALL)
    assert caller.bytes.hex() == 'e8f7b22b00' and caller.operands[0].imm == ENTRY
    assert CALL + caller.size == RETURN
    d3d = reference._Code(image, 'D3D')
    flush_call = d3d.at(FLUSH_CALL)
    assert flush_call.bytes.hex() == 'e894010000' and flush_call.operands[0].imm == FLUSH
    body = reference.complete_body(d3d, ENTRY)
    assert len(body.code) == 46
    return reference.metadata(image, banks, implicit_stack, owner_sites={
        PRELUDE: [text.at(PRELUDE), caller],
        ENTRY: [d3d.at(pc) for pc in sorted(body.code)],
    })


def live_source_metadata(image, banks, implicit_stack):
    metadata, authority = source_metadata(image, banks, implicit_stack)
    d3d = reference._Code(image, 'D3D')
    body = reference.complete_body(d3d, FLUSH)
    assert len(body.code) == 9
    extra, flush_authority = reference.metadata(image, banks, implicit_stack, owner_sites={
        FLUSH: [d3d.at(pc) for pc in sorted(body.code)],
    })
    metadata['sites'].extend(extra['sites'])
    authority['body_sites'].extend(flush_authority['body_sites'])
    authority['listing_sha256'].update(flush_authority['listing_sha256'])
    return metadata, authority


def live_fixtures(directory):
    description = directory / 'control.json'
    assert reference.sha(description) == BOOT_CAPTURE_PIN
    capture = json.loads(description.read_text())
    assert capture['entry'] == ENTRY and capture['hardware_breakpoints_only']
    assert not capture['guest_code_patches'] and not capture['guest_data_writes']
    assert {row['sha256'] for row in capture['original_gpu_code']} == {WAIT_PIN, FLUSH_PIN}
    banks = {}
    inputs = {}
    for name in ('device', 'global'):
        row = next(row for row in capture['regions'] if row['label'] == name)
        path = directory / f'control-{name}-before.bin'
        raw = path.read_bytes()
        assert len(raw) == row['size'] and hashlib.sha256(raw).hexdigest() == row['sha256']
        banks[row['address']] = raw
        inputs[name] = dict(path=str(path), address=hex(row['address']), sha256=row['sha256'])
    device, = struct.unpack('<I', banks[BINDING])
    assert device == capture['before_cpu']['gp'][2] == 0x40f0c0
    assert reference.word(banks[device], 8) == 0x202
    assert reference.word(banks[device], 0x1c28) == 0xfd000000

    rows = []
    for alignment in range(16):
        alternate = alignment >= 8
        rows.append(dict(
            name=f'live_flush_{alignment}', entry=PRELUDE, receiver=0xaba531ca,
            arguments=[], full_abi=True, first_mmio_boundary=PFB_READ,
            stop_before_sites=[PFB_READ], stack_pointer=reference.SP + alignment,
            direction_flag=bool(alignment % 2),
            input_registers=dict(eax=0x9032410a, edx=0x251759ac, ebx=0x1f72e28a,
                                 ebp=0x88352914, esi=0x661dd552, edi=0x19f76be2),
            input_words=[(device + 8, 0x206)] if alternate else [],
        ))
    return banks, rows, dict(manifest_sha256=BOOT_CAPTURE_PIN, banks=inputs,
                             declared_alternate_cursor_flag_cases=8,
                             captured_device_inputs_cases=8, replayed_mmio_reads=0)


def fixtures():
    rows = []

    def case(name, flags=0x2000, limit=0x10, target=LIMIT, **extra):
        index = len(rows)
        rows.append(dict(
            name=name, entry=PRELUDE, receiver=0xaba531ca, arguments=[], full_abi=True,
            stack_pointer=reference.SP + index % 16, direction_flag=bool(index % 2),
            input_registers=dict(eax=0x9032410a, edx=0x251759ac, ebx=0x1f72e28a,
                                 ebp=0x88352914, esi=0x661dd552, edi=0x19f76be2),
            input_words=[(BINDING, DEVICE), (DEVICE, 0xf9865461 ^ index),
                         (DEVICE + 8, flags), (DEVICE + 0x2c, limit),
                         (DEVICE + 0x30, target), (DEVICE + 0x770, 0x845321f0),
                         (DEVICE + 0x1c20, 0xf7555190), (DEVICE + 0x1de4, 0x0bc9ad82),
                         (DEVICE + 0x2478, 0xf41b860c ^ index)],
            stop_before_sites=[RETURN, FLUSH_CALL], **extra,
        ))

    for alt in (0, 4):
        for limit in (0, 1, 2, 0x10, 0x7fffffff, 0x80000000, 0x80000001, 0xffffffff):
            case(f'parked_{alt}_{limit:x}', flags=0x62400 | alt, limit=limit)
        case(f'renderer_boundary_{alt}', flags=0x60400 | alt)

    for target in (CURSOR, CURSOR + 4, DEVICE + 0x2478, DEVICE + 0x1de4, LIMIT + 1):
        case(f'alias_{target:x}', target=target)

    def mutation(instruction, address, value):
        return dict(instruction=instruction, address=address, written=struct.pack('<I', value).hex())

    case('selected_cursor_before_parked_reload', mutations=[
        mutation(0x404d15, DEVICE, 0x912358fc),
    ])
    case('parked_command_pointer_reload', mutations=[
        mutation(0x404d8d, DEVICE + 0x1c20, REROUTED - 0x44),
    ])
    case('parked_source_after_limit_store', mutations=[
        mutation(0x404da2, DEVICE + 0x2478, 0x8150abc8),
    ])

    for name, address, occurrence, write, alt in (
        ('binding', BINDING, 1, False, False),
        ('device_flags', DEVICE + 8, 1, False, False),
        ('saved_esi', None, 1, True, False),
        ('initial_cursor', DEVICE, 1, False, False),
        ('alternate_cursor', DEVICE + 0x770, 1, False, True),
        ('parked_cursor', DEVICE, 2, False, False),
        ('command_pointer_store', DEVICE + 0x1c20, 1, True, True),
        ('global_cursor_store', CURSOR, 1, True, False),
        ('command_pointer_reload', DEVICE + 0x1c20, 1, False, False),
        ('command_cursor_store', CURSOR + 4, 1, True, True),
        ('cached_limit', DEVICE + 0x2c, 1, False, False),
        ('limit_target', DEVICE + 0x30, 1, False, True),
        ('limit_store', LIMIT, 1, True, True),
        ('device_restore', DEVICE + 0x2478, 1, False, True),
        ('device_restore_store', DEVICE + 0x1de4, 1, True, False),
        ('saved_esi_restore', None, 1, False, True),
        ('return_address', None, 1, False, False),
    ):
        if address is None:
            address = reference.SP + len(rows) % 16 - (4 if name == 'return_address' else 8)
        case('fault_' + name, flags=0x2000 | (4 if alt else 0),
             fault=dict(address=address, bytes=4, occurrence=occurrence, write=write))
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--live-boot-capture', type=Path,
                        help='Use the pinned original before-banks and stop at the first inaccessible MMIO read')
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Run through tools/run_test.py')
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    report = dict(passed=False, scratch_directory=str(scratch), retained_large_artifacts=[])

    def save():
        args.report.write_text(json.dumps(report, indent=2) + '\n')

    save()
    try:
        assert reference.sha(reference.NEW_DEFAULT) == reference.NEW_PIN
        image = reference.Xbe(reference.NEW_DEFAULT)
        if args.live_boot_capture:
            banks, rows, provenance = live_fixtures(args.live_boot_capture.resolve())
            body_metadata = live_source_metadata
            original_call = '149A14 -> 404D10 -> 404D27 -> 404EC0 -> before 404ECE'
        else:
            rows = fixtures()
            banks = {CURSOR: image.read(CURSOR, 12)}
            provenance = dict(declared_device_inputs=True)
            body_metadata = source_metadata
            original_call = '149A14 -> 404D10 -> 149A19'
        directory, authority = reference.original(image, banks, rows, scratch,
                                                  source_metadata=body_metadata)
        cases = directory / 'submission.json'
        cases.write_text(json.dumps(dict(image_sha256=reference.NEW_PIN, cases=rows)))
        files = [ROOT / 'src/rendering/native_tu15_d3d_submission_wait.hpp',
                 ROOT / 'tests/native_tu15_d3d_submission_wait_tests.cpp', Path(__file__),
                 ROOT / 'src/rendering/native_tu15_d3d_live_submission.hpp',
                 Path(reference.__file__), ROOT / 'tools/observe_native_array_growth_tu15.cpp']
        report.update(source_sha256={str(p.relative_to(ROOT)): reference.sha(p) for p in files},
                      fixture_sha256=reference.sha(cases),
                      source_authority=dict(**authority, image_sha256=reference.NEW_PIN,
                                            d3d_section_sha256=SECTION_PIN, wait_sha256=WAIT_PIN,
                                            flush_sha256=FLUSH_PIN),
                      original_call=original_call, physical_cases=len(rows),
                      input_provenance=provenance,
                      executed_sites=[hex(pc) for pc in sorted({pc for row in rows for pc in row['executed_sites']})],
                      original_instructions=sum(row['original_instructions'] for row in rows),
                      native_inputs_used_by_original=False, mmio_values_supplied=False,
                      original_mmio_executed=False, live_renderer_bound=False,
                      remaining_boundaries=['PFB write-combining read/write/poll at 404ECE and later',
                                            'Live D3D push-cursor submission and status',
                                            'Cold-heap caller MMIO reads from 149A19'],
                      original_physical_sfence_cases=sum(0x404ecb in row['executed_sites'] for row in rows))
        save()

        modes = {}
        commands = []
        report['commands'] = commands
        for compiler in ('g++', 'clang++'):
            binary = scratch / ('native-' + compiler)
            command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off',
                       '-frounding-math', '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'),
                       str(files[1]), '-o', str(binary)]
            if args.sanitizers:
                command += ['-fsanitize=address,undefined', '-fno-omit-frame-pointer']
            commands.extend((command, [str(binary), str(cases)]))
            subprocess.run(command, check=True)
            result = subprocess.run([str(binary), str(cases)], text=True, capture_output=True)
            if result.returncode:
                sys.stderr.write(result.stderr)
                result.check_returncode()
            modes[compiler] = json.loads(result.stdout)
        assert modes['g++'] == modes['clang++']
        report.update(passed=True, modes=modes, address_undefined_sanitizers=args.sanitizers)
    finally:
        save()
    print(json.dumps(report['modes']))


if __name__ == '__main__':
    main()
