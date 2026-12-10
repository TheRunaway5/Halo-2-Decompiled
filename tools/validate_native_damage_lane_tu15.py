#!/usr/bin/env python3
"""Compare the paired authored-model lane and damage amount gates on IA-32."""

import argparse
import json
import os
from pathlib import Path
import subprocess

import native_damage_lane_reference as reference
import validate_native_damage_vitality_setup_tu15 as vitality
import validate_native_damage_engine_amount_tu15 as engine


binding, amount, contact, impact = vitality.binding, vitality.amount, vitality.contact, vitality.impact
attribution, attacker = vitality.attribution, vitality.attacker
SOURCES = (binding.LANE_HEADER, 'tools/native_damage_lane_reference.py',
           'tools/validate_native_damage_lane_tu15.py', *vitality.SOURCES)
COMPARE_PREFIX, COMPARE_TAIL = attacker.COMPARE.split('void verify_trace(', 1)
COMPARE_PREFIX = COMPARE_PREFIX.split('void run_amount(', 1)[0].replace(
    attacker.binding.ATTACKER_HEADER.removeprefix('src/'), binding.LANE_HEADER.removeprefix('src/'))
COMPARE_TAIL = ('void verify_trace(' + COMPARE_TAIL).replace(
    'original attacker provider', 'original player counter provider').replace(
    'Attacker memory', 'Damage lane memory').replace('attacker instructions', 'damage lane instructions').replace(
    'attacker writes', 'damage lane writes').replace('attacker reads', 'damage lane reads').replace(
    'physical attacker modifier cases', 'physical authored-model and amount cases').replace(
    'both provider bodies', 'the actual counter provider').replace(
    '    run_amount(state);', '''    const auto continuation = run_lane(state);
    if (continuation != row.at("exit")) throw std::runtime_error("Damage lane continuation differs");''')


def provider(source):
    return engine.function(source, 'static void run_15e3f0(ObservedDamageState &s) {')


def driver_source(source):
    observed = source.split(attribution.OBSERVER[0], 1)[1].split(attribution.OBSERVER[1], 1)[0]
    owner = vitality.installed_owner(source)
    assert owner.count(binding.LANE) == 1
    helpers = (engine.source_line(source, 'std::uint32_t selected('),
               engine.function(source, 'std::uint32_t sign_extend('))
    external = r'''
void dispatch(ObservedDamageState &, std::uint32_t, std::uint32_t, bool) {
    throw std::runtime_error("Unqualified live engine player-counter provider");
}
'''
    active = binding.LANE.split('#if 0', 1)[0].removeprefix('Ld9321:\n')
    run = (r'''
std::uint32_t run_lane(ObservedDamageState &s) {
    const bool update = s.image == SourcePhysicsContactImage::TitleUpdate15;
'''+active+'''    return update ? 0xda427u : 0xd94d7u;
Ld9827:
    return update ? 0xda777u : 0xd9827u;
}

std::uint32_t canonical_site(std::uint32_t actual) {
''')
    for start, end, shift, *_ in reference.RANGES:
        run += f'    if (actual >= 0x{start:x}u && actual < 0x{end:x}u) return actual - 0x{shift:x}u;\n'
    run += '    throw std::runtime_error("Unmapped original damage lane instruction");\n}\n\n'
    return (COMPARE_PREFIX.replace('@OBSERVATIONS@', observed)
            .replace('@PROVIDERS@', '\n\n'.join((*helpers, external, provider(source)))) + run + COMPARE_TAIL)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = SOURCES + ((impact.SPECIALIZER, 'tools/native_frame_misc_replacements.py') if args.production else ())
    pins = {path: contact.sha((contact.ROOT / path).read_bytes()) for path in sources}
    checked = (contact.ROOT / binding.UNIT).read_text()
    candidate = binding.install_lane(checked)
    assert (candidate == checked) == args.production
    assert binding.strip(candidate) == binding.strip(checked) and binding.install_lane(candidate) == candidate
    preimage = amount.canonical(candidate)
    assert preimage == amount.canonical(checked) and contact.sha(preimage.encode()) in amount.QUALIFIED_BASELINES
    cases = reference.capture_all(scratch)
    fixture = scratch / 'damage-lane.json'
    fixture.write_text(json.dumps(cases))
    compared, production = amount.selected_source(candidate, scratch) if args.production else (candidate, None)
    driver = scratch / 'compare-damage-lane.cpp'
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
    owner = vitality.installed_owner(compared)
    prefix, rest = owner.split(binding.LANE, 1)
    archive, downstream = rest.split(binding.REFERENCE_END, 1)
    digest = lambda value: contact.sha(value.encode())
    report = dict(passed=True, original_ranges=reference.RANGES, compilers=compilers, commands=commands, source_pins=pins,
                  candidate_sha256=digest(candidate), canonical_baseline_sha256=digest(preimage),
                  amount_owner_sha256=digest(amount.binding.owner(compared)[0]),
                  active_prefix_sha256=digest(prefix), archived_lane_sha256=digest(archive),
                  downstream_sha256=digest(downstream),
                  report_continuation_sha256=digest(binding.LANE_REPORT + rest.split(binding.LANE_REPORT, 1)[1]),
                  counter_provider_sha256=digest(provider(compared)), production=production,
                  reference_cpu='hardware Linux IA-32', retained_large_artifacts=[], scratch=str(scratch),
                  cases=[{key:value for key,value in row.items() if key != 'banks'} for row in cases])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
