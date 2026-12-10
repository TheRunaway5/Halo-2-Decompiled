#!/usr/bin/env python3
"""Compare paired damage reporting setup and marking with original IA-32."""

import argparse
import json
import os
from pathlib import Path
import subprocess

import native_damage_reporting_reference as reference
import validate_native_damage_body_dispatch_tu15 as body


binding, amount, contact, impact = body.binding, body.amount, body.contact, body.impact
engine, attribution = body.engine, body.attribution
SOURCES = (binding.REPORTING_SETUP_HEADER, 'tools/native_damage_reporting_reference.py',
           'tools/validate_native_damage_reporting_setup_tu15.py', *body.SOURCES)
COMPARE_PREFIX = body.COMPARE_PREFIX.replace(binding.BODY_DISPATCH_HEADER.removeprefix('src/'),
                                              binding.REPORTING_SETUP_HEADER.removeprefix('src/'))
COMPARE_TAIL = body.COMPARE_TAIL.replace('run_body_dispatch', 'run_reporting_setup').replace(
    'damage body dispatch', 'damage reporting setup').replace('Damage body dispatch', 'Damage reporting setup').replace(
    'the actual DA830 and DB200 providers', 'the actual B9390 marking provider')


def provider(source):
    assert source.count('case 0xb8250u:return 0xb9390u;') == 1
    return engine.function(source, 'static void run_b8250(ObservedDamageState &s) {')


def driver_source(source):
    observed = source.split(attribution.OBSERVER[0], 1)[1].split(attribution.OBSERVER[1], 1)[0]
    assert binding.owner(source)[0].count(binding.REPORTING_SETUP) == 1
    active = binding.REPORTING_SETUP.split('#if 0', 1)[0].removeprefix('Ld978d:\n')
    run = '''
std::uint32_t run_reporting_setup(ObservedDamageState &s) {
    const bool update = s.image == SourcePhysicsContactImage::TitleUpdate15;
''' + active + '''    return update ? 0xda777u : 0xd9827u;
}

std::uint32_t canonical_site(std::uint32_t actual) {
'''
    for start, end, shift, *_ in reference.RANGES:
        run += (f'    if (actual >= 0x{start:x}u && actual < 0x{end:x}u) '
                f'return actual - 0x{shift:x}u;\n')
    run += '    throw std::runtime_error("Unmapped original reporting setup instruction");\n}\n\n'
    providers = engine.source_line(source, 'std::uint32_t selected(') + '\n\n' + provider(source)
    return COMPARE_PREFIX.replace('@OBSERVATIONS@', observed).replace('@PROVIDERS@', providers) + run + COMPARE_TAIL


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = SOURCES + ((impact.SPECIALIZER, 'tools/native_frame_misc_replacements.py') if args.production else ())
    pins = {path: contact.sha((contact.ROOT / path).read_bytes()) for path in sources}
    checked = (contact.ROOT / binding.UNIT).read_text()
    candidate = binding.install_reporting_setup(checked)
    assert (candidate == checked) == args.production
    assert binding.strip(candidate) == binding.strip(checked) and binding.install_reporting_setup(candidate) == candidate
    preimage = amount.canonical(candidate)
    assert preimage == amount.canonical(checked) and contact.sha(preimage.encode()) in amount.QUALIFIED_BASELINES
    cases = reference.capture_all(scratch)
    fixture = scratch / 'damage-reporting-setup.json'
    fixture.write_text(json.dumps(cases))
    compared, production = amount.selected_source(candidate, scratch) if args.production else (candidate, None)
    driver = scratch / 'compare-damage-reporting-setup.cpp'
    driver.write_text(driver_source(compared))
    compilers, commands = {}, []
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-Iinclude', '-Isrc', str(driver), '-o', str(binary)]
        subprocess.run(command, cwd=contact.ROOT, check=True)
        compilers[compiler] = subprocess.check_output([binary, fixture], text=True).strip()
        commands.append(command)
        print(compilers[compiler], flush=True)

    assert all(contact.sha((contact.ROOT / path).read_bytes()) == pin for path, pin in pins.items())
    owner = binding.owner(compared)[0]
    prefix, remainder = owner.split(binding.REPORTING_SETUP, 1)
    archive, downstream = remainder.split(binding.REFERENCE_END, 1)
    digest = lambda value: contact.sha(value.encode())
    if downstream.startswith(binding.REPORTING_AFTERMATH):
        archived_aftermath, remainder = downstream[len(binding.REPORTING_AFTERMATH):].split(binding.REFERENCE_END, 1)
        downstream = archived_aftermath + remainder
    downstream = binding.original_report_dispatch(downstream)
    assert downstream.startswith(binding.LANE_REPORT)
    report = dict(passed=True, original_ranges=reference.RANGES, compilers=compilers, commands=commands, source_pins=pins,
                  candidate_sha256=digest(candidate), canonical_baseline_sha256=digest(preimage),
                  amount_owner_sha256=digest(amount.binding.owner(compared)[0]),
                  active_prefix_sha256=digest(prefix), archived_reporting_setup_sha256=digest(archive),
                  report_continuation_sha256=digest(downstream), provider_sha256=digest(provider(compared)),
                  production=production, reference_cpu='hardware Linux IA-32', retained_large_artifacts=[],
                  scratch=str(scratch), fixture_controls='genuine upstream body stage plus declared case inputs',
                  cases=[{key: value for key, value in row.items() if key != 'banks'} for row in cases])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
