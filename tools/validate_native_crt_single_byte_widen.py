#!/usr/bin/env python3
"""Compare the single-byte CRT widening conversion with the two original images."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess

from generate_physics_live_support_tu15 import complete_body
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code
from validate_native_crt_bounded_string import DATA, DRIVER, GUARD, make_row
from validate_native_crt_bounded_utf16 import compare, hardware_with_input_controls, replace_once
from validate_native_crt_descriptor_mode import PROFILES, sha


ENTRY = 0x330389
HEADER = ROOT / 'src/physics/runtime/native_crt_single_byte_widen.hpp'
LISTINGS = {
    'tu15': 'e87e71421ad989743b7647e6e32a4356d55afb84983156d6d78f99c07edd17cb',
    'mappack11': 'ba19760d9b753ae43ea1cda733740594f823fa867b33abf2274ef501034fce24',
}


def protected_destination(tracer, script):
    # Only this two-case bridge maps the isolated destination page. Restore
    # its write access after capturing the first case, before loading the next.
    def protect(protection):
        return f''' mov $125,%eax
 mov ${GUARD},%ebx
 mov $4096,%ecx
 mov ${protection},%edx
 int $0x80
 test %eax,%eax
 js failure
'''

    script = replace_once(script, "    (directory/'bridge.s').write_text(bridge)",
        "    bridge = bridge.replace(' mov $0x63000000,done_entry\\n', " + repr(protect(1)) +
        " + ' mov $0x63000000,done_entry\\n', 1)\n"
        "    bridge = bridge.replace('emit:\\n mov $output,%ecx\\n', 'emit:\\n' + " + repr(protect(3)) +
        " + ' mov $output,%ecx\\n', 1)\n"
        "    (directory/'bridge.s').write_text(bridge)")
    tracer = replace_once(tracer, 'info.si_code==SEGV_MAPERR', 'info.si_code==SEGV_ACCERR')
    return tracer, script


def original(label, work, execute, execute_protected):
    profile = PROFILES[label]
    image, pin, delta = profile[:3]
    assert sha(image) == pin
    code = _Code(Xbe(image), '.text')
    entry = ENTRY - delta
    sites = set(complete_body(code, entry).code)
    listing = ''.join(f'{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n'
                      for pc in sorted(sites))
    assert len(sites) == 22 and sha256(listing.encode()).hexdigest() == LISTINGS[label]
    route = dict(address_map={}, entries={f'{entry:x}': entry}, instruction_map={f'{pc:x}': pc for pc in sites})
    image_mode = '1.5' if label == 'tu15' else '1.1'
    rows = []

    def add(source, dest, limit, value, *, mutation=None, fault=None):
        row = make_row(profile, len(rows), source, dest, limit, bytes((value,)))
        row['entry'] = entry
        if mutation:
            site, state = mutation
            row['mutation'] = dict(site=site - delta, gp=state)
        if fault:
            site, address, width, write = fault
            pc = site - delta
            row.update(exit_entry=pc, fault=dict(instruction=pc, address=address, width=width, write=write))
        rows.append(row)

    for value in range(256):
        for source, destination, limit in ((DATA, DATA + 9, 1), (DATA + 5, 0, 1), (DATA + 7, DATA + 7, 0xffffffff)):
            add(source, destination, limit, value)
    add(0, GUARD, 1, 0)
    add(GUARD, GUARD, 0, 0)
    add(DATA, DATA + 10, 1, 0, mutation=(0x33039c, [[0, 0xff]]))
    add(DATA, DATA + 10, 1, 1, mutation=(0x3303b5, [[0, 0xabcd0080]]))
    add(DATA, DATA + 10, 1, 1, mutation=(0x3303b9, [[1, DATA + 21]]))
    add(GUARD, DATA + 10, 1, 0, fault=(0x330398, GUARD, 1, False))
    add(DATA, GUARD - 1, 1, 0xff, fault=(0x3303b9, GUARD, 2, True))
    add(DATA, DATA + 10, 1, 0, mutation=(0x330391, [[4, GUARD - 12]]), fault=(0x330391, GUARD, 4, False))
    result = execute(dict(image=image_mode, cases=rows), route, work / 'returns')
    prefixes = {}
    for case, observed in zip(rows[:768], result['cases'][:768], strict=True):
        for pc in observed['instructions']:
            if pc not in prefixes:
                prefixes[pc] = dict(case, id=len(rows) + len(prefixes), exit_entry=pc)
    assert set(prefixes) == sites
    stopped = execute(dict(image=image_mode, cases=list(prefixes.values())), route, work / 'prefixes')
    faults = []
    for value, site in ((0, 0x3303a6), (0xff, 0x3303b9)):
        row = make_row(profile, len(rows) + len(prefixes) + len(faults), DATA, GUARD, 1, bytes((value,)))
        pc = site - delta
        row.update(entry=entry, exit_entry=pc, write_only_fault=True,
                   fault=dict(instruction=pc, address=GUARD, width=2, write=True))
        row['initial_banks'].append(dict(address=GUARD, hex='a5795634'))
        faults.append(row)
    protected = execute_protected(dict(image=image_mode, cases=faults), route, work / 'readonly-destination')
    request = work / 'requests.json'
    request.write_text(json.dumps([*rows, *prefixes.values(), *faults], separators=(',', ':')))
    return request, [*result['cases'], *stopped['cases'], *protected['cases']], dict(
        entry=hex(entry), image_sha256=pin, listing_sha256=LISTINGS[label], sites=len(sites), returns=770,
        live_observer_mutations=3, physical_faults=5, write_protected_faults=len(faults), interrupted_prefixes=len(prefixes),
        hardware_steps=sum(run['single_stepped_original_instructions'] for run in (result, stopped, protected)),
        original_instruction_patches=result['original_instruction_patches'])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--compiler', action='append')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve(strict=True)
    sources = (HEADER, DRIVER, Path(__file__).resolve(), Path(__file__).with_name('validate_native_crt_bounded_utf16.py').resolve())
    report = dict(passed=False, owned_scratch=str(scratch), retained_large_artifacts=[],
                  inputs={str(source.relative_to(ROOT)): sha(source) for source in sources}, results=[])
    try:
        execute, report['generated_tracer_sha256'] = hardware_with_input_controls(scratch)
        protected = scratch / 'protected'
        protected.mkdir()
        execute_protected, report['write_protection_tracer_sha256'] = hardware_with_input_controls(
            protected, customize=protected_destination)
        with ThreadPoolExecutor(2) as pool:
            pending = {label: pool.submit(original, label, scratch / label, execute, execute_protected) for label in PROFILES}
            cohorts = {label: task.result() for label, task in pending.items()}
        report['original'] = {label: cases[2] for label, cases in cohorts.items()}
        for compiler in args.compiler or ('g++', 'clang++'):
            binary = scratch / Path(compiler).name
            command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-fno-omit-frame-pointer',
                       '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-no-pie',
                       '-DHALO2_TEST_CRT_SINGLE_BYTE_WIDEN', '-Isrc', '-Iinclude', '-Itests', str(DRIVER), '-o', str(binary)]
            subprocess.run(command, cwd=ROOT, check=True, timeout=180)
            report['results'].append(dict(compiler=compiler, command=command,
                images={label: compare(binary, label, *cases[:2]) for label, cases in cohorts.items()}))
        assert all(sha(ROOT / name) == pin for name, pin in report['inputs'].items())
        report['passed'] = True
    except BaseException as error:
        report['error'] = repr(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
