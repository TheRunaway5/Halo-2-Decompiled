#!/usr/bin/env python3
"""Compare the paired ancestor amount transform with original physical IA-32."""

import argparse
import json
import os
from pathlib import Path
import subprocess

import native_damage_ancestor_amount_reference as reference
import validate_native_damage_expansion_tu15 as expansion
import validate_native_damage_engine_amount_tu15 as engine


binding, amount, contact, impact = expansion.binding, expansion.amount, expansion.contact, expansion.impact
attribution, attacker = expansion.attribution, expansion.attacker
LOOKUP = 'gameplay/objects/source_damage_model_native_tu15_internal.hpp'
SOURCES = (binding.ANCESTOR_HEADER, 'tools/native_damage_ancestor_amount_reference.py',
           'tools/validate_native_damage_ancestor_amount_tu15.py', *expansion.SOURCES)
COMPARE_PREFIX, COMPARE_TAIL = attacker.COMPARE.split('void verify_trace(', 1)
COMPARE_PREFIX = COMPARE_PREFIX.split('void run_amount(', 1)[0].replace(
    attacker.binding.ATTACKER_HEADER.removeprefix('src/'), binding.ANCESTOR_HEADER.removeprefix('src/')).replace(
    '#include "physics/runtime/physics_world_runtime_internal.hpp"',
    '#include "physics/runtime/physics_world_runtime_internal.hpp"\n#include "' + LOOKUP + '"')
COMPARE_TAIL = ('void verify_trace(' + COMPARE_TAIL).replace(
    'original attacker provider', 'original ancestor multiplier provider').replace(
    'Attacker memory', 'Ancestor amount memory').replace('attacker instructions', 'ancestor amount instructions').replace(
    'attacker writes', 'ancestor amount writes').replace('attacker reads', 'ancestor amount reads').replace(
    'physical attacker modifier cases', 'physical ancestor amount cases').replace(
    'both provider bodies', 'the actual ancestor and damage-model providers').replace(
    '    run_amount(state);', '''    const auto continuation = run_ancestor_amount(state);
    if (continuation != row.at("exit")) throw std::runtime_error("Ancestor amount continuation differs");''')


def provider_sections(source):
    providers = {key: engine.function(source, f'static void run_{key}(ObservedDamageState &s) {{')
                 for key in ('d7160', 'dd830')}
    helpers = (engine.source_line(source, 'std::uint32_t selected('),
               engine.function(source, 'std::uint32_t sign_extend('),
               engine.function(source, '__m128 damage_mulss('))
    return '\n\n'.join((*helpers, *providers.values())), {
        key: contact.sha(body.encode()) for key, body in providers.items()}


def driver_source(source):
    observed = source.split(attribution.OBSERVER[0], 1)[1].split(attribution.OBSERVER[1], 1)[0]
    owner = expansion.publication.lane.vitality.installed_owner(source)
    assert owner.count(binding.ANCESTOR) == 1
    active = binding.ANCESTOR.split('#if 0', 1)[0].removeprefix('Ld95e8:\n')
    run = (r'''
std::uint32_t run_ancestor_amount(ObservedDamageState &s) {
    const bool update = s.image == SourcePhysicsContactImage::TitleUpdate15;
'''+active+'''    return update ? 0xda55eu : 0xd960eu;
}

std::uint32_t canonical_site(std::uint32_t actual) {
''')
    for start, end, shift, *_ in reference.RANGES:
        operator = '-' if shift >= 0 else '+'
        run += (f'    if (actual >= 0x{start:x}u && actual < 0x{end:x}u) '
                f'return actual {operator} 0x{abs(shift):x}u;\n')
    run += '    throw std::runtime_error("Unmapped original ancestor amount instruction");\n}\n\n'
    return (COMPARE_PREFIX.replace('@OBSERVATIONS@', observed)
            .replace('@PROVIDERS@', provider_sections(source)[0]) + run + COMPARE_TAIL)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = SOURCES + ((impact.SPECIALIZER, 'tools/native_frame_misc_replacements.py') if args.production else ())
    pins = {path: contact.sha((contact.ROOT / path).read_bytes()) for path in sources}
    checked = (contact.ROOT / binding.UNIT).read_text()
    candidate = binding.install_ancestor_amount(checked)
    assert (candidate == checked) == args.production
    assert binding.strip(candidate) == binding.strip(checked) and binding.install_ancestor_amount(candidate) == candidate
    preimage = amount.canonical(candidate)
    assert preimage == amount.canonical(checked) and contact.sha(preimage.encode()) in amount.QUALIFIED_BASELINES
    cases = reference.capture_all(scratch)
    fixture = scratch / 'ancestor-amount.json'
    fixture.write_text(json.dumps(cases))
    compared, production = amount.selected_source(candidate, scratch) if args.production else (candidate, None)
    driver = scratch / 'compare-ancestor-amount.cpp'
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
    owner = expansion.publication.lane.vitality.installed_owner(compared)
    prefix, rest = owner.split(binding.ANCESTOR, 1)
    archive, downstream = rest.split(binding.REFERENCE_END, 1)
    digest = lambda value: contact.sha(value.encode())
    report = dict(passed=True, original_ranges=reference.RANGES, compilers=compilers, commands=commands, source_pins=pins,
                  candidate_sha256=digest(candidate), canonical_baseline_sha256=digest(preimage),
                  amount_owner_sha256=digest(amount.binding.owner(compared)[0]),
                  active_prefix_sha256=digest(prefix), archived_ancestor_sha256=digest(archive),
                  downstream_sha256=digest(downstream),
                  report_continuation_sha256=digest(binding.LANE_REPORT + rest.split(binding.LANE_REPORT, 1)[1]),
                  provider_sha256=provider_sections(compared)[1], production=production,
                  reference_cpu='hardware Linux IA-32', retained_large_artifacts=[], scratch=str(scratch),
                  cases=[{key:value for key,value in row.items() if key != 'banks'} for row in cases])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
