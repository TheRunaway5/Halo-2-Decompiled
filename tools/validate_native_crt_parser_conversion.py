#!/usr/bin/env python3
"""Compare CRT conversion dispatch and text collection with unchanged i386."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path

from oracle_smg_firing_1_1 import Xbe, _Code, _trace
from validate_native_crt_bounded_utf16 import hardware_with_input_controls
from validate_native_crt_descriptor_mode import PROFILES, fixture
from validate_native_crt_parser_emission import DRIVER
from validate_native_crt_parser_emission_binding import cfg, run, sha
from validate_native_crt_parser_frame import word
from validate_native_tu15_crt_divide import ABI_KEYS


HEADER = 'src/physics/runtime/native_tu15_crt_parser_conversion.hpp'
ENTRY = 0x32d483
SAVE_LENGTH = 0x32d8a5
RANGES = ((ENTRY, 0x32d509), (0x32d536, 0x32d585), (0x32d6e0, 0x32d760))
CHILDREN = (0x3305b9, 0x32f1e5, 0x330179)
PINS = {
    'tu15': '7d1d56d6b71839484c13c98d8a302b87463c35aeaeaffa3dd3ee352d7f1e4c15',
    'mappack11': 'bcdb410250d3817ed0f7119c018c93afc146c1fd57a52aa33a568a32320d2101',
}


def fixtures(profile, image):
    delta = profile[2]
    frame, arguments, strings = 0x61218000, 0x61310000, 0x61320000
    narrow_null, wide_null = ((0x41bdb4, 0x41bdbc) if delta else (0x41f824, 0x41f82c))
    rows = []

    def make(letter, resume, *, flags=0, precision=-1, argument=0x41):
        row = fixture(profile, len(rows), 0, 0, True)
        row.update(entry=ENTRY-delta, exit_entry=resume-delta)
        gp = row['entry_abi']['gp']
        gp[3] = (gp[3] & ~0xff) | ord(letter)
        gp[4:6] = [frame-0x25c, frame]
        stack = bytearray(0x500)
        for offset, value in ((0x10, arguments), (-4, flags), (-8, precision), (-0x10, -33)):
            stack[0x400+offset:0x404+offset] = word(value)
        for address, data in ((frame-0x400, stack), (arguments, word(argument)+bytes(32)),
                (strings, b'alpha\x00\x00\x00'), (strings+0x100, 'b\u1234a\x00'.encode('utf-16le')),
                (strings+0x200, bytes(8)), (narrow_null, image.read(narrow_null, 8)),
                (wide_null, image.read(wide_null, 14))):
            row['initial_banks'].append(dict(address=address, hex=data.hex()))
        rows.append(row)
        return row

    for letter, resume in zip('EGefgXZdinopuxF?\xe1qY', (
            0x32d509, 0x32d509, 0x32d513, 0x32d513, 0x32d513, 0x32d760, 0x32d5d1,
            0x32d585, 0x32d585, 0x32d7a6, 0x32d78c, 0x32d760, 0x32d589, 0x32d763,
            0x32d8a8, 0x32d8a8, 0x32d8a8, 0x32d8a8, 0x32d8a8), strict=True):
        make(letter, resume)
    for letter, flags, resume in (('C', 0, 0x32d5c3), ('C', 0x20, 0x32d5b3),
                                 ('c', 0, 0x32d5b3), ('c', 0x10, 0x32d5c3)):
        for argument in (0, 0xff, 0x100, 0xffff):
            make(letter, resume, flags=flags, argument=argument)
    for letter, flags, address in (('S', 0, strings+0x100), ('S', 0x20, strings),
                                   ('s', 0, strings), ('s', 0x10, strings+0x100)):
        for argument in (address, strings+0x200, 0):
            for precision in (-1, 0, 2, 12):
                make(letter, SAVE_LENGTH, flags=flags, precision=precision, argument=argument)
    normal = rows[:]
    directed = make('S', SAVE_LENGTH, argument=strings+0x100)
    directed['mutation'] = dict(site=0x32d4da-delta, gp=[[1, 3]], words=[[frame-4, 0], [arguments, strings]])

    unmapped = 0x61501000
    faults = []
    for letter, site, reg, value, width, write in (
            ('C', 0x32d551, 0, unmapped+4, 2, False),
            ('C', 0x32d555, 4, unmapped+4, 4, True),
            ('S', 0x32d4e3, 0, unmapped+4, 4, False),
            ('S', 0x32d4e6, 5, unmapped+0xc, 4, True),
            ('S', 0x32d720, 0, unmapped, 2, False),
            ('s', 0x32d747, 0, unmapped, 1, False)):
        row = make(letter, site, argument=strings if letter == 's' else strings+0x100)
        row['mutation'] = dict(site=site-delta, gp=[[reg, value]])
        row['fault'] = dict(instruction=site-delta, address=unmapped, width=width, write=write)
        faults.append(row)
    return normal, directed, faults


def verify(label, binary, directory, sites, execute, tracer_pin):
    directory.mkdir()
    profile = PROFILES[label]
    path, pin, delta = profile[:3]
    assert sha(path) == pin
    image = Xbe(path)
    code = _Code(image, '.text')
    own = {pc-delta for pc in sites}
    listing = ''.join(f'{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n'
                      for pc in sorted(own))
    assert sha256(listing.encode()).hexdigest() == PINS[label]
    children = {pc-delta for pc in CHILDREN}
    child_sites = {pc for entry in children for pc in _trace(code, entry, children).code}
    physical_sites = own | child_sites
    selected = dict(address_map={}, entries={f'{ENTRY-delta:x}': ENTRY-delta},
                    instruction_map={f'{pc:x}': pc for pc in physical_sites})

    def capture(rows, name):
        return execute(dict(image='1.1' if delta else '1.5', cases=rows), selected, directory/name)

    normal, directed, faults = fixtures(profile, image)
    full = capture([*normal, directed, *faults], 'resumes-and-faults')
    prefixes = {}
    for row, result in zip(normal, full['cases'][:len(normal)], strict=True):
        for pc in result['instructions']:
            if pc in own:
                prefixes.setdefault(pc, dict(row, id=200+len(prefixes), exit_entry=pc))
    assert set(prefixes) == own, (label, list(map(hex, sorted(own-set(prefixes)))))
    halted = capture(list(prefixes.values()), 'prefixes')
    assert len({row['exit_entry'] for row in normal}) == 13
    assert any(CHILDREN[2]-delta in case['instructions'] for case in full['cases'])
    inputs = directory/'inputs.json'
    inputs.write_text(json.dumps([*normal, directed, *faults, *prefixes.values()], separators=(',', ':')))
    actual = json.loads(run([binary, label, inputs]))
    for expected, (raw, literal) in zip([*full['cases'], *halted['cases']], actual, strict=True):
        tag = label, expected['id'], hex(expected['exit_entry'])
        assert raw == literal, tag
        for key in ABI_KEYS:
            assert raw[key] == expected['exit'][key], (tag, key, raw[key], expected['exit'][key])
        for key in ('instructions', 'writes', 'final_banks'):
            assert raw[key] == expected[key], (tag, key, raw[key], expected[key])
        assert raw['access_fault'] == expected.get('observed_read_fault'), tag
    return dict(image_sha256=pin, listing_sha256=PINS[label], qualified_sites=len(own),
                continuations=13, normal_resumes=len(normal), prefixes=len(prefixes), comparisons=len(actual)*2,
                original_steps=sum(result['single_stepped_original_instructions'] for result in (full, halted)),
                observer_changes=1, physical_unmapped_faults=len(faults),
                original_instruction_patches=full['original_instruction_patches'], tracer_sha256=tracer_pin)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--compiler', default='clang++')
    parser.add_argument('--sanitize', action='store_true')
    args = parser.parse_args()
    if 'HALO2_TEST_SCRATCH' not in os.environ:
        parser.error('Run through tools/run_test.py')
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    outcome = dict(passed=False, owned_scratch=str(scratch), retained_large_artifacts=[])
    sources = (HEADER, DRIVER, __file__, 'tools/validate_native_crt_bounded_utf16.py',
               'tools/oracle_sandbox_first_person_hardware_tu15.py')
    outcome['source_sha256'] = {str(path): sha(path) for path in sources}
    args.report.parent.mkdir(parents=True, exist_ok=True)
    try:
        _, _, all_sites, _ = cfg()
        sites = {pc for pc in all_sites if any(start <= pc < end for start, end in RANGES)}
        assert len(sites) == 103
        binary = scratch/'parser-conversion'
        command = [args.compiler, '-std=c++20', '-O2', '-fno-fast-math', '-Isrc', '-Iinclude', '-Itests',
                   '-DHALO2_TEST_CRT_PARSER_CONVERSION', '-DHALO2_TEST_NATIVE_FORMATTER_FLUSH', DRIVER, '-o', binary]
        if args.sanitize:
            command.extend(('-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-fno-sanitize-recover=all'))
        outcome['compile_command'] = list(map(str, command))
        run(command, timeout=420)
        execute, tracer_pin = hardware_with_input_controls(scratch)
        with ThreadPoolExecutor(2) as pool:
            work = {label: pool.submit(verify, label, binary, scratch/label, sites, execute, tracer_pin)
                    for label in PROFILES}
            outcome['profiles'] = {label: job.result() for label, job in work.items()}
        assert all(sha(path) == expected for path, expected in outcome['source_sha256'].items())
        outcome['passed'] = True
    except BaseException as error:
        outcome['error'] = repr(error)
        raise
    finally:
        args.report.write_text(json.dumps(outcome, indent=2, sort_keys=True)+'\n')


if __name__ == '__main__':
    main()
