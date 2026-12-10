#!/usr/bin/env python3
"""Compare the paired melee model flags and target setup on original IA-32."""

import argparse
import json
import os
from pathlib import Path
import subprocess

import native_damage_vitality_setup_reference as reference
import native_damage_vitality_setup_replacements as binding
import validate_native_damage_engine_amount_tu15 as engine
import validate_native_damage_attacker_amount_tu15 as attacker


attribution, amount, contact, impact = attacker.attribution, attacker.amount, attacker.contact, attacker.impact
LOOKUP = 'gameplay/objects/source_damage_model_native_tu15_internal.hpp'
ACTIVITY = 'include/halo2/source_damage_model_native_tu15.hpp'
SOURCE_TOOLS = ('tools/fix_damage_delivery_observation_tu15.py', 'tools/native_damage_vitality_setup_replacements.py',
                'tools/native_damage_vitality_setup_reference.py', 'tools/validate_native_damage_vitality_setup_tu15.py')
SOURCES = (binding.HEADER, f'src/{LOOKUP}', ACTIVITY, *SOURCE_TOOLS, *attacker.SOURCES)
EMPTY_EXIT = 'Ld98cc: '
COMPARE_PREFIX, COMPARE_TAIL = attacker.COMPARE.split('void verify_trace(', 1)
COMPARE_PREFIX = COMPARE_PREFIX.split('void run_amount(', 1)[0].replace(
    attacker.binding.ATTACKER_HEADER.removeprefix('src/'), binding.HEADER.removeprefix('src/')).replace(
    '#include "physics/runtime/physics_world_runtime_internal.hpp"',
    '#include "physics/runtime/physics_world_runtime_internal.hpp"\n#include "' + LOOKUP + '"')
COMPARE_TAIL = ('void verify_trace(' + COMPARE_TAIL).replace(
    'original attacker provider', 'original model lookup').replace(
    'Attacker memory', 'Vitality setup memory').replace('attacker instructions', 'vitality setup instructions').replace(
    'attacker writes', 'vitality setup writes').replace('attacker reads', 'vitality setup reads').replace(
    'physical attacker modifier cases', 'physical model and target setup cases').replace(
    'both provider bodies', 'the actual model lookup').replace(
    '    run_amount(state);', '''    const auto continuation = run_setup(state, row.at("entry"));
    if (continuation != row.at("exit")) throw std::runtime_error("Vitality continuation differs");''')


def installed_owner(source):
    owner = binding.owner(source)[0]
    assert owner.count(binding.POLICY) == owner.count(binding.TARGET) == 1
    return owner


def backedge(owner):
    after = owner.split(binding.BACKEDGE, 1)[1]
    active_target_label = binding.TARGET if binding.TARGET in after else binding.TARGET_START
    return binding.BACKEDGE + after.split(active_target_label, 1)[0]


def driver_source(source):
    observed = source.split(attribution.OBSERVER[0], 1)[1].split(attribution.OBSERVER[1], 1)[0]
    owner = installed_owner(source)
    helpers = engine.source_line(source, 'std::uint32_t selected(')
    lookup = engine.function(source, 'static void run_d7160(ObservedDamageState &s) {')
    policy, target = (hook.split('#if 0', 1)[0] for hook in (binding.POLICY, binding.TARGET))
    run = (r'''
std::uint32_t run_setup(ObservedDamageState &s, std::uint32_t entry) {
    const bool update = s.image == SourcePhysicsContactImage::TitleUpdate15;
    if (entry == (update ? 0xda1b2u : 0xd9262u)) goto Ld9262;
    if (entry != (update ? 0xda179u : 0xd9229u)) throw std::runtime_error("Unexpected original entry");
'''+policy+backedge(owner)+target+'''    return update ? 0xda271u : 0xd9321u;
Ld98cc:
    return update ? 0xda81cu : 0xd98ccu;
}

std::uint32_t canonical_site(std::uint32_t actual) {
''')
    for start, end, shift, *_ in reference.RANGES:
        assert shift >= 0
        run += f'    if (actual >= 0x{start:x}u && actual < 0x{end:x}u) return actual - 0x{shift:x}u;\n'
    run += '    throw std::runtime_error("Unmapped original vitality setup instruction");\n}\n\n'
    return (COMPARE_PREFIX.replace('@OBSERVATIONS@', observed)
            .replace('@PROVIDERS@', '\n\n'.join((helpers, lookup))) + run + COMPARE_TAIL)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = SOURCES + ((impact.SPECIALIZER, 'tools/native_frame_misc_replacements.py') if args.production else ())
    pins = {path: contact.sha((contact.ROOT / path).read_bytes()) for path in sources}
    checked = (contact.ROOT / binding.UNIT).read_text()
    candidate = binding.install(checked)
    assert (candidate == checked) == args.production
    assert binding.strip(candidate) == binding.strip(checked) and binding.install(candidate) == candidate
    preimage = amount.canonical(candidate)
    assert preimage == amount.canonical(checked) and contact.sha(preimage.encode()) in amount.QUALIFIED_BASELINES
    cases = reference.capture_all(scratch)
    fixture = scratch / 'vitality-setup.json'
    fixture.write_text(json.dumps(cases))
    compared, production = amount.selected_source(candidate, scratch) if args.production else (candidate, None)
    driver = scratch / 'compare-vitality-setup.cpp'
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
    owner = installed_owner(compared)
    entry, rest = owner.split(binding.POLICY, 1)
    lookup = engine.function(compared, 'static void run_d7160(ObservedDamageState &s) {')
    digest = lambda value: contact.sha(value.encode())
    report = dict(passed=True, original_ranges=reference.RANGES, compilers=compilers, commands=commands, source_pins=pins,
                  candidate_sha256=digest(candidate), canonical_baseline_sha256=digest(preimage),
                  amount_owner_sha256=digest(amount.binding.owner(compared)[0]),
                  entry_prefix_sha256=digest(entry), backedge_sha256=digest(backedge(owner)),
                  downstream_sha256=digest(binding.TARGET_END + rest.split(binding.TARGET_END, 1)[1]),
                  empty_exit_sha256=digest(EMPTY_EXIT + rest.split(EMPTY_EXIT, 1)[1]),
                  model_lookup_sha256=digest(lookup), production=production,
                  reference_cpu='hardware Linux IA-32', retained_large_artifacts=[], scratch=str(scratch),
                  cases=[{key:value for key,value in row.items() if key != 'banks'} for row in cases])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
