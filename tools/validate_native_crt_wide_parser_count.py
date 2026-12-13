#!/usr/bin/env python3
"""Compare the wide CRT count conversion's resumes and faults with original i386."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import re

from native_frame_misc_replacements import body, digest
from oracle_smg_firing_1_1 import Xbe, _Code
from validate_native_crt_bounded_utf16 import hardware_with_input_controls, replace_once
from validate_native_crt_bounded_wide_formatter import PROVIDER, SOURCE_PINS
from validate_native_crt_parser_count import ENTRY as NARROW_ENTRY, fixtures as narrow_fixtures
from validate_native_crt_parser_emission import DRIVER
from validate_native_crt_parser_emission_binding import run, sha
from validate_native_crt_parser_frame import word
from validate_native_tu15_crt_divide import ABI_KEYS, PROFILES


HEADER = 'src/physics/runtime/native_tu15_crt_parser_count.hpp'
ENTRY, END, RESUME = 0x32e09f, 0x32e0c9, 0x32e29f
SITE_OFFSET = ENTRY - NARROW_ENTRY
LISTING = {
    'tu15': '1adcb3d1ec6ca72af2b7186157ae743e9b43419760d98335a188724103636588',
    'mappack11': 'ff6c47841100c9d7c12dc4d88ff47355d6184893e4d4a02f658d65fe4e6601be',
}


def fixtures(delta):
    normal, faults, directed = narrow_fixtures(delta)
    for row in [*normal, *faults, directed]:
        row['entry'] = ENTRY - delta
        gp = row['entry_abi']['gp']
        gp[4] = gp[5] - 0x460
        stack = row['initial_banks'][0]
        # Keep the narrow suppression slot distinct from the wide one.
        # The count phase uses no stack instructions, but both pages are live.
        frame = bytes.fromhex(stack['hex'])
        frame = frame[:0x3cc]+word(7)+frame[0x3d0:]
        stack.update(address=stack['address']-0x100, hex=(bytes(0x100)+frame).hex())
        if 'fault' in row:
            row['exit_entry'] += SITE_OFFSET
            row['fault']['instruction'] += SITE_OFFSET
        else:
            row['exit_entry'] = RESUME - delta
        if 'mutation' in row:
            row['mutation']['site'] += SITE_OFFSET
        if 'fault' in row and row['fault']['instruction'] == 0x32e0bd - delta:
            row['mutation']['gp'][0][1] += 4

    wrap = dict(normal[0], id=120, initial_banks=[dict(bank) for bank in normal[0]['initial_banks']])
    frame = bytearray.fromhex(wrap['initial_banks'][0]['hex'])
    frame[0x510:0x514] = word(0xfffffffc)
    wrap['initial_banks'][0]['hex'] = frame.hex()
    # Interrupt after the cursor ADD to compare 32-bit wrap and its flags
    # without requiring a non-user-space argument slot.
    wrap['exit_entry'] = 0x32e0a3 - delta
    return normal, faults, directed, wrap


def verify(label, binary, scratch, sites, execute, tracer_pin):
    scratch.mkdir()
    path, pin, delta, _ = PROFILES[label]
    assert sha(path) == pin
    code = _Code(Xbe(path), '.text')
    own = {pc-delta for pc in sites}
    listing = ''.join(f'{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n'
                      for pc in sorted(own))
    assert sha256(listing.encode()).hexdigest() == LISTING[label]
    assert code.at(0x32dff1-delta).operands[0].imm == ENTRY-delta
    assert code.at(0x32e0c4-delta).operands[0].imm == RESUME-delta
    selected = dict(address_map={}, entries={f'{ENTRY-delta:x}': ENTRY-delta},
                    instruction_map={f'{pc:x}': pc for pc in own})

    def capture(rows, purpose):
        return execute(dict(image='1.1' if delta else '1.5', cases=rows), selected, scratch/purpose)

    normal, faults, directed, wrap = fixtures(delta)
    requests = [*normal,directed,wrap,*faults]
    complete = capture(requests, 'resumes-and-faults')
    prefixes = {}
    for row, result in zip(normal,complete['cases'][:len(normal)],strict=True):
        for pc in result['instructions']:
            prefixes.setdefault(pc,dict(row,id=200+len(prefixes),exit_entry=pc))
    assert set(prefixes) == own
    interrupted = capture(list(prefixes.values()), 'prefixes')
    inputs = scratch/'inputs.json'
    inputs.write_text(json.dumps([*requests,*prefixes.values()],separators=(',',':')))
    actual = json.loads(run([binary,label,inputs]))
    for original, (raw, literal) in zip([*complete['cases'],*interrupted['cases']],actual,strict=True):
        tag = label, original['id'], hex(original['exit_entry'])
        assert raw == literal, tag
        for key in ABI_KEYS:
            assert raw[key] == original['exit'][key], (tag,key,raw[key],original['exit'][key])
        for key in ('instructions','writes','final_banks'):
            assert raw[key] == original[key], (tag,key)
        assert raw['access_fault'] == original.get('observed_read_fault'), tag
    return dict(image_sha256=pin, listing_sha256=LISTING[label], qualified_sites=len(own),
                entry=hex(ENTRY-delta), cleanup_resume=hex(RESUME-delta),
                normal_resumes=len(normal), prefixes=len(prefixes), comparisons=len(actual)*2,
                observer_mutations=1, cursor_wrap_prefixes=1, physical_unmapped_faults=len(faults),
                original_steps=sum(value['single_stepped_original_instructions'] for value in (complete,interrupted)),
                original_instruction_patches=complete['original_instruction_patches'],tracer_sha256=tracer_pin)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    parser.add_argument('--compiler',default='clang++')
    parser.add_argument('--sanitize',action='store_true')
    args = parser.parse_args()
    if 'HALO2_TEST_SCRATCH' not in os.environ:
        parser.error('Run through tools/run_test.py')
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    outcome = dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[])
    sources = (HEADER,DRIVER,__file__,PROVIDER,'tools/validate_native_crt_parser_count.py',
               'tools/validate_native_crt_bounded_utf16.py','tools/oracle_sandbox_first_person_hardware_tu15.py')
    outcome['source_sha256'] = {str(path):sha(path) for path in sources}
    args.report.parent.mkdir(parents=True,exist_ok=True)
    try:
        original = body(PROVIDER.read_text(),'32db25',complete_cfg=True)
        assert digest(original) == SOURCE_PINS['32db25']
        sites = {int(pc,16) for pc in re.findall(r'instruction\(0x([0-9a-f]+)u\)',original[0])}
        sites = {pc for pc in sites if ENTRY <= pc < END}
        assert len(sites) == 12
        # Instantiate the same fixture ABI without editing the shared driver.
        driver = Path(DRIVER).read_text()
        driver = replace_once(driver,'else if (entry == pc(0x32d7a6u)) {','else if (entry == pc(0x32e09fu)) {')
        driver = replace_once(driver,'if (write_parser_count<Literal, Image>(state) != stop)',
                              'if (write_wide_parser_count<Literal, Image>(state) != stop)')
        generated = scratch/'wide-count-driver.cpp'
        generated.write_text(driver)
        binary = scratch/'wide-count'
        command = [args.compiler,'-std=c++20','-O2','-fno-fast-math','-Isrc','-Iinclude','-Itests',
                   '-DHALO2_TEST_CRT_PARSER_COUNT','-DHALO2_TEST_NATIVE_FORMATTER_FLUSH',generated,'-o',binary]
        if args.sanitize:
            command.extend(('-fsanitize=address,undefined','-fno-omit-frame-pointer','-fno-sanitize-recover=all'))
        outcome['compile_command'] = list(map(str,command))
        run(command,timeout=420)
        execute,tracer_pin = hardware_with_input_controls(scratch)
        with ThreadPoolExecutor(2) as pool:
            jobs = {label:pool.submit(verify,label,binary,scratch/label,sites,execute,tracer_pin) for label in PROFILES}
            outcome['profiles'] = {label:job.result() for label,job in jobs.items()}
        assert all(sha(path)==expected for path,expected in outcome['source_sha256'].items()),'Source cohort changed during verification'
        outcome['passed'] = True
    except BaseException as error:
        outcome['error'] = repr(error)
        raise
    finally:
        args.report.write_text(json.dumps(outcome,indent=2,sort_keys=True)+'\n')


if __name__ == '__main__':
    main()
