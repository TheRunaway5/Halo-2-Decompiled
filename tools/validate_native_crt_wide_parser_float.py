#!/usr/bin/env python3
"""Compare wide floating format preparation and each real CRT method boundary."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import struct

from native_frame_misc_replacements import body, digest
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code
from validate_native_crt_bounded_utf16 import hardware_with_input_controls, replace_once
from validate_native_crt_bounded_wide_formatter import PROVIDER, SOURCE_PINS
from validate_native_crt_formatter_output import DRIVER
from validate_native_crt_parser_emission_binding import run, sha
from validate_native_crt_parser_float import (ALLOCATOR, ALTERNATE, COLD, DEFAULT, FLOAT_OWNER, HEAP_FIXTURE, TRIM,
    child_instructions, heap_driver, report_original_boundary, rows)
from validate_native_tu15_crt_divide import ABI_KEYS, PROFILES


HEADER = ROOT / 'src/physics/runtime/native_tu15_crt_wide_parser_float.hpp'
UPPER, BASIC, RESUME = 0x32DE03, 0x32DE0C, 0x32DFDE
PINS = {
    'tu15': '1269a2b5132eb1c7a6e5480672a257dd119c947fb6a510af9b30ad2108b5f698',
    'mappack11': '39a98be8c981019187bf34eb99eed2e4d5377ba89fc15baccf5cbef3a7f80c93',
}


def wide_cases(profile, image):
    delta = profile[2]
    data = rows(profile, image)
    for row in data:
        registers = row['entry_abi']['gp']
        entry = UPPER if row['entry'] == 0x32D509 - delta else BASIC
        registers[3] &= 0xff
        registers[4] = registers[5] - 0x460
        registers[6] = 0x20
        row.update(entry=entry-delta, exit_entry=(COLD if row['exit_entry'] == COLD-delta else RESUME)-delta)
        stack = bytearray.fromhex(row['initial_banks'][0]['hex'])
        # Reuse the original allocator, numeric banks and method cells.
        # Only the frame layout belongs to this separate wide entry.
        for index in (0x1000-0x40, 0x1000-0x2c):
            struct.pack_into('<I', stack, index, 0)
        row['initial_banks'][0]['hex'] = stack.hex()
    return data


def verify(label, binary, folder, canonical_sites, hardware):
    profile = PROFILES[label]
    path, pinned, delta, _ = profile
    assert sha(path) == pinned
    image = Xbe(path)
    code = _Code(image, '.text')
    own = {pc-delta for pc in canonical_sites}
    listing = ''.join(f'{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n'
                      for pc in sorted(own))
    assert sha256(listing.encode()).hexdigest() == PINS[label]
    children, copies = child_instructions(label, image, code, delta)
    selected = dict(address_map={}, entries={f'{entry-delta:x}':entry-delta for entry in (UPPER, BASIC)},
                    instruction_map={f'{pc:x}':pc for pc in own | children})
    data = wide_cases(profile, image)
    image_name = '1.1' if delta else '1.5'
    reference = hardware(dict(image=image_name, cases=data), selected, folder/'returns')
    prefixes = {}
    observed = set()
    for row, result in zip(data, reference['cases'], strict=True):
        observed.update(result['instructions'])
        for pc in result['instructions']:
            if pc in own:
                prefixes.setdefault(pc, dict(row, id=200+len(prefixes), exit_entry=pc))
        if 'expected_allocation' in row:
            frame = bytes.fromhex(result['final_banks'][0]['hex'])
            assert ALLOCATOR-delta in result['instructions']
            assert struct.unpack_from('<I', frame, 0x1000-0x2c)[0] == row['expected_allocation']
            assert struct.unpack_from('<I', frame, 0x1000-8)[0] == (512 if row['expected_allocation'] else 163)
    if not delta:
        assert set(prefixes) == own, sorted(own-set(prefixes))
        assert {DEFAULT, ALTERNATE, TRIM} <= observed
    halted = hardware(dict(image=image_name, cases=list(prefixes.values())), selected, folder/'prefixes')
    requests = folder/'requests.json'
    requests.write_text(json.dumps([*data,*prefixes.values()], separators=(',', ':')))
    raw_output = run([binary, label, requests])
    actual = json.loads(raw_output)
    for result, (raw, literal) in zip([*reference['cases'], *halted['cases']], actual, strict=True):
        tag = label, result['id'], hex(result['exit_entry'])
        assert raw == literal, tag
        for key in ABI_KEYS:
            assert raw[key] == result['exit'][key], (tag, key, raw[key], result['exit'][key])
        original_stream = [pc-0x3b70 if pc in copies else pc for pc in result['instructions']]
        assert raw['instructions'] == original_stream, (tag, 'instructions')
        for store in result['writes']:
            if store['instruction'] in copies:
                store['instruction'] -= 0x3b70
        assert raw['writes'] == result['writes'], (tag, 'writes')
        assert raw['final_banks'] == result['final_banks'], (tag, 'banks')
    return dict(image_sha256=pinned, listing_sha256=PINS[label], native_stage_sites=len(own),
                prefixes=len(prefixes), comparisons=len(actual)*2,
                live_method_returns=sum(row['exit_entry']==RESUME-delta for row in data),
                cold_method_entries=sum(row['exit_entry']==COLD-delta for row in data),
                genuine_allocator_paths=sum('expected_allocation' in row for row in data),
                original_steps=sum(run['single_stepped_original_instructions'] for run in (reference,halted)),
                original_instruction_patches=reference['original_instruction_patches'])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--compiler', default='g++')
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve(strict=True)
    paths = (Path(__file__).resolve(), HEADER, PROVIDER, DRIVER, ROOT/FLOAT_OWNER, ROOT/HEAP_FIXTURE)
    report = dict(passed=False, owned_scratch=str(scratch), retained_large_artifacts=[],
                  inputs={str(path.relative_to(ROOT)): sha(path) for path in paths})
    args.report.parent.mkdir(parents=True, exist_ok=True)
    try:
        parser_body = body(PROVIDER.read_text(), '32db25', complete_cfg=True)
        assert digest(parser_body) == SOURCE_PINS['32db25']
        sites = {int(pc,16) for pc in re.findall(r'instruction\(0x([0-9a-f]+)u\)', parser_body[0])}
        sites = {pc for pc in sites if UPPER <= pc < 0x32DE2F or 0x32DF26 <= pc < RESUME}
        assert len(sites) == 75
        (scratch/'crt_parser_float_heap.inc').write_text(heap_driver())
        native = DRIVER.read_text()
        native = replace_once(native, 'native_tu15_crt_parser_float.hpp', 'native_tu15_crt_wide_parser_float.hpp')
        native = replace_once(native, 'stage_parser_float<Literal, Image>(state, entry, route)',
                              'stage_wide_parser_float<Literal, Image>(state, entry, route)')
        driver = scratch/'wide-float-driver.cpp'
        driver.write_text(native)
        binary = scratch/'wide-float'
        command = [args.compiler,'-std=c++20','-O2','-fno-fast-math','-Isrc','-Iinclude','-Itests',f'-I{scratch}',
                   '-DHALO2_TEST_CRT_PARSER_FLOAT','-DHALO2_TEST_NATIVE_FORMATTER_FLUSH',str(driver), FLOAT_OWNER,'-o',str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined','-fno-omit-frame-pointer','-fno-sanitize-recover=all'))
        report['compile_command'] = command
        run(command, timeout=230)
        original, tracer_sha = hardware_with_input_controls(scratch, customize=report_original_boundary)
        report['tracer_sha256'] = tracer_sha
        with ThreadPoolExecutor(2) as workers:
            futures = {label:workers.submit(verify, label, binary, scratch/label, sites, original) for label in PROFILES}
            report['profiles'] = {label:future.result() for label,future in futures.items()}
        assert all(sha(ROOT/name) == expected for name, expected in report['inputs'].items())
        report['passed'] = True
    except BaseException as error:
        report['error'] = repr(error)
        raise
    finally:
        args.report.write_text(json.dumps(report,indent=2,sort_keys=True)+'\n')


if __name__ == '__main__':
    main()
