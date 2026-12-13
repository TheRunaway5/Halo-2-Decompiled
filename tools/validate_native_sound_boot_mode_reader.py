#!/usr/bin/env python3
"""Check the two live Sound SDK boot-mode reader entry paths against TU1.5."""

import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess

from generate_source_sound_sdk_tu15 import install_boot_mode_reader
from instrument_native_execution import instrument
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code
from validate_native_crt_bounded_string import DATA, DRIVER, GUARD, make_row
from validate_native_crt_bounded_utf16 import compare, hardware_with_input_controls, word
from validate_native_crt_descriptor_mode import PROFILES, sha


ENTRY, IMPORT = 0x33C29D, 0x41B784
LOAD, RET = 0x33C2A2, 0x33C2A4
PROVIDER = ROOT / 'src/audio/source_sound_sdk_tu15_generated.cpp'
HEADER = ROOT / 'src/audio/native_tu15_sound_sdk_get_speaker_config.hpp'


def physical(scratch, execute):
    profile = PROFILES['tu15']
    path, pin = profile[:2]
    assert sha(path) == pin
    image = Xbe(path)
    assert sha256(image.read(ENTRY, 8)).hexdigest() == '999ebb1b894aab96c10511c80e4462a01b671d2e105c9e2454c04c77076ada27'
    assert image.read(IMPORT, 4) == word(0x80000164)
    old_path, old_pin = PROFILES['mappack11'][:2]
    assert sha(old_path) == old_pin
    old = Xbe(old_path)
    assert sha256(old.read(0x33874D, 8)).hexdigest() == 'dfa664e59818ef8a0f854334c1c5db0d5d8ca774107227c3144434815688e479'
    assert old.read(0x417CE4, 4) == word(0x80000164)
    caller_code = _Code(image, '.text')
    call = caller_code.at(0x37DABA)
    assert call.mnemonic == 'call' and call.operands[0].imm == ENTRY and call.address + call.size == 0x37DABF
    route = dict(address_map={}, entries={f'{ENTRY:x}': ENTRY},
                 instruction_map={f'{pc:x}': pc for pc in (ENTRY, LOAD, RET)})
    rows = []

    def add(pointer, value, *, boundary=None, mutation=None, fault=False):
        row = make_row(profile, len(rows), DATA, 0, 0, word(value))
        row.update(entry=ENTRY)
        row['initial_banks'].append(dict(address=IMPORT, hex=word(pointer).hex()))
        if boundary is not None:
            row['exit_entry'] = boundary
        if mutation:
            pc, address, replacement = mutation
            row['mutation'] = dict(site=pc, gp=[], words=[[address, replacement]])
        if fault:
            row.update(exit_entry=LOAD, fault=dict(instruction=LOAD, address=pointer, width=4, write=False))
        rows.append(row)

    for skew in (0, 1, 2, 3):
        for mode in (0, 1, 3, 6, 0x80000000, 0xffffffff):
            row = make_row(profile, len(rows), DATA + skew, 0, 0, word(mode))
            row.update(entry=ENTRY)
            row['initial_banks'].append(dict(address=IMPORT, hex=word(DATA + skew).hex()))
            rows.append(row)
    for boundary in (ENTRY, LOAD, RET):
        add(DATA, 6, boundary=boundary)
    add(GUARD, 6, mutation=(ENTRY, IMPORT, DATA))
    add(DATA, 3, mutation=(LOAD, DATA, 6))
    add(0, 0, fault=True)
    add(GUARD, 0, fault=True)
    reference = execute(dict(image='1.5', cases=rows), route, scratch / 'hardware')
    request = scratch / 'requests.json'
    request.write_text(json.dumps(rows, separators=(',', ':')))
    return request, reference['cases'], dict(tu15_image=pin, mappack11_image=old_pin,
        original_bytes=image.read(ENTRY, 8).hex(), original_data_import=hex(IMPORT),
        original_caller=hex(call.address), original_caller_return=hex(call.address+call.size),
        mappack11_reference_only=dict(entry='0x33874d', data_import='0x417ce4'),
        cases=len(rows), hardware_steps=reference['single_stepped_original_instructions'],
        original_instruction_patches=reference['original_instruction_patches'])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--compiler', action='append')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve(strict=True)
    sources = (HEADER, PROVIDER, DRIVER, Path(__file__).resolve(), ROOT / 'tools/generate_source_sound_sdk_tu15.py')
    report = dict(passed=False, owned_scratch=str(scratch), retained_large_artifacts=[],
                  source_hashes={str(path.relative_to(ROOT)): sha(path) for path in sources}, results=[])
    try:
        text = PROVIDER.read_text()
        assert 'native_sound_sdk_get_speaker_config_detail::read_boot_mode(s);' in text
        _, accounting = instrument(text, text, str(PROVIDER.relative_to(ROOT)))
        owner, = [entry for entry in accounting['functions'] if entry['symbol'] == '33c29d']
        assert owner['literal_sites'] == 0 and not owner['dynamic_instruction_forwarders']
        report['accounting'] = owner
        try:
            install_boot_mode_reader(text)
        except ValueError:
            report['already_bound_generator_input_rejected'] = True
        else:
            raise AssertionError('The rebinder accepted an already replaced source')
        execute, report['tracer_sha256'] = hardware_with_input_controls(scratch)
        request, original, report['physical'] = physical(scratch, execute)
        for compiler in args.compiler or ('g++', 'clang++'):
            binary = scratch / Path(compiler).name
            command = [compiler, '-std=c++20', '-O1', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                       '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer', '-no-pie',
                       '-DHALO2_TEST_SOUND_BOOT_MODE_PUBLIC', '-Isrc', '-Iinclude', '-Itests',
                       str(DRIVER), str(PROVIDER), '-o', str(binary)]
            subprocess.run(command, cwd=ROOT, check=True, timeout=240)
            report['results'].append(dict(compiler=compiler, command=command,
                                          verification=compare(binary, 'tu15', request, original)))
        assert all(sha(ROOT / name) == pin for name, pin in report['source_hashes'].items())
        report['passed'] = True
    except BaseException as error:
        report['error'] = repr(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
