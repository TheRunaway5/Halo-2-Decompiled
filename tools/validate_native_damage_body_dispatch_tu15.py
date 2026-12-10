#!/usr/bin/env python3
"""Compare the paired region and body-damage dispatch against original IA-32."""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess

import native_damage_body_reference as reference
import validate_native_damage_vitality_dispatch_tu15 as vitality


binding, amount, contact, impact = vitality.binding, vitality.amount, vitality.contact, vitality.impact
engine, attribution = vitality.engine, vitality.attribution
BODY_HEALTH_HEADER = 'src/gameplay/units/native_tu15_damage_body_health.hpp'
SOURCES = (binding.BODY_DISPATCH_HEADER, BODY_HEALTH_HEADER,
           'src/gameplay/units/native_tu15_damage_tail_observation.hpp', 'tools/native_damage_body_reference.py',
           'tools/validate_native_damage_body_dispatch_tu15.py', *vitality.SOURCES)
PROVIDERS = ('12c740', 'd7160', '1ed030', '1ed0b0', 'da620', 'd98e0', 'da2b0')
COMPARE_PREFIX = (
    f'#include "{BODY_HEALTH_HEADER.removeprefix("src/")}"\n'
    + vitality.COMPARE_PREFIX.replace(binding.VITALITY_DISPATCH_HEADER.removeprefix('src/'),
                                      binding.BODY_DISPATCH_HEADER.removeprefix('src/'))
)
COMPARE_TAIL = vitality.COMPARE_TAIL.replace('run_vitality_dispatch', 'run_body_dispatch').replace(
    'damage vitality dispatch', 'damage body dispatch').replace('Damage vitality dispatch', 'Damage body dispatch').replace(
    'the actual DB660 and selected DD760 providers', 'the actual DA830 and DB200 providers').replace(
    '    restore_hardware_trace(sites, memory.reads, expected_stores, update && selected);\n', '')


def provider_sections(source):
    providers = {key: engine.function(source, f'static void run_{key}(ObservedDamageState &s) {{')
                 for key in PROVIDERS}
    nested = {key for code in providers.values() for key in re.findall(r'\brun_([0-9a-f]+)\(s\)', code)}
    guards = [f'void run_{key}(ObservedDamageState &) {{ throw std::runtime_error("Unqualified provider {key}"); }}'
              for key in sorted(nested - providers.keys())]
    guards.append('void dispatch(ObservedDamageState &, std::uint32_t, std::uint32_t, bool) '
                  '{ throw std::runtime_error("Unqualified original region dispatch"); }')
    helpers = (engine.source_line(source, 'std::uint32_t selected('),
               engine.function(source, 'std::uint32_t sign_extend('),
               engine.function(source, '__m128 damage_mulss('),
               engine.function(source, '__m128 damage_addss('))
    return '\n\n'.join((*helpers, *guards, *providers.values())), {
        key: contact.sha(body.encode()) for key, body in providers.items()}


def driver_source(source):
    observed = source.split(attribution.OBSERVER[0], 1)[1].split(attribution.OBSERVER[1], 1)[0]
    owner = vitality.shield.ancestor.expansion.publication.lane.vitality.installed_owner(source)
    assert owner.count(binding.BODY_DISPATCH) == 1
    active = binding.BODY_DISPATCH.split('#if 0', 1)[0].removeprefix('Ld9731:\n')
    run = '''
std::uint32_t run_body_dispatch(ObservedDamageState &s) {
    const bool update = s.image == SourcePhysicsContactImage::TitleUpdate15;
''' + active + '''    return update ? 0xda6ddu : 0xd978du;
}

std::uint32_t canonical_site(std::uint32_t actual) {
'''
    for start, end, shift, *_ in reference.RANGES:
        operator = '-' if shift >= 0 else '+'
        run += (f'    if (actual >= 0x{start:x}u && actual < 0x{end:x}u) '
                f'return actual {operator} 0x{abs(shift):x}u;\n')
    run += '    throw std::runtime_error("Unmapped original body dispatch instruction");\n}\n\n'
    return (COMPARE_PREFIX.replace('@OBSERVATIONS@', observed)
            .replace('@PROVIDERS@', provider_sections(source)[0]) + run + COMPARE_TAIL)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = SOURCES + (('tools/native_frame_misc_replacements.py',) if args.production else ())
    pins = {path: contact.sha((contact.ROOT / path).read_bytes()) for path in sources}
    if args.production:
        specializer = scratch / 'specializer.py'
        specializer.write_bytes((contact.ROOT / impact.SPECIALIZER).read_bytes())
    checked = (contact.ROOT / binding.UNIT).read_text()
    candidate = binding.install_body_dispatch(checked)
    assert (candidate == checked) == args.production
    assert binding.strip(candidate) == binding.strip(checked) and binding.install_body_dispatch(candidate) == candidate
    preimage = amount.canonical(candidate)
    assert preimage == amount.canonical(checked) and contact.sha(preimage.encode()) in amount.QUALIFIED_BASELINES
    cases = reference.capture_all(scratch)
    fixture = scratch / 'damage-body-dispatch.json'
    fixture.write_text(json.dumps(cases))
    compared, production = amount.selected_source(candidate, scratch, specializer) if args.production else (candidate, None)
    driver = scratch / 'compare-damage-body-dispatch.cpp'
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
    if production:
        pins[impact.SPECIALIZER] = contact.sha(specializer.read_bytes())
        production['specializer_matches_workspace'] = (
            pins[impact.SPECIALIZER] == contact.sha((contact.ROOT / impact.SPECIALIZER).read_bytes()))
    owner = binding.owner(compared)[0]
    prefix, remainder = owner.split(binding.BODY_DISPATCH, 1)
    archive, downstream = remainder.split(binding.REFERENCE_END, 1)
    digest = lambda value: contact.sha(value.encode())
    report = dict(passed=True, original_ranges=reference.RANGES, compilers=compilers, commands=commands, source_pins=pins,
                  candidate_sha256=digest(candidate), canonical_baseline_sha256=digest(preimage),
                  amount_owner_sha256=digest(amount.binding.owner(compared)[0]),
                  active_prefix_sha256=digest(prefix), archived_body_dispatch_sha256=digest(archive),
                  downstream_sha256=digest(downstream),
                  report_continuation_sha256=digest(binding.LANE_REPORT + downstream.split(binding.LANE_REPORT, 1)[1]),
                  provider_sha256=provider_sections(compared)[1], production=production,
                  reference_cpu='hardware Linux IA-32', retained_large_artifacts=[], scratch=str(scratch),
                  cases=[{key: value for key, value in row.items() if key != 'banks'} for row in cases])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
