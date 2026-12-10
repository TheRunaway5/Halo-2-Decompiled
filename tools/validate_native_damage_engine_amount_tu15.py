#!/usr/bin/env python3
"""Compare the paired engine and campaign amount remainder on original IA-32."""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess

import native_damage_engine_amount_reference as reference
import validate_native_damage_attacker_amount_tu15 as attacker


binding, attribution = attacker.binding, attacker.attribution
amount, contact, impact = attacker.amount, attacker.contact, attacker.impact
DIFFICULTY = 'gameplay/objects/source_difficulty_parameter_native_tu15_internal.hpp'
PROVIDERS = ('bbcb0', 'd90e0', '253f10', '253f40', '15f680', '1615f0',
             '15f520', '12c740', '1ed030', '1ed090')
VIRTUAL = ('253f10', '253f40')
SOURCES = (binding.ENGINE_HEADER, f'src/{DIFFICULTY}', 'include/halo2/source_difficulty_parameter_native_tu15.hpp',
           'tools/native_damage_engine_amount_reference.py', 'tools/validate_native_damage_engine_amount_tu15.py',
           *attacker.SOURCES)
COMPARE_PREFIX, COMPARE_TAIL = attacker.COMPARE.split('void verify_trace(', 1)
COMPARE_PREFIX = COMPARE_PREFIX[:COMPARE_PREFIX.index('std::uint32_t canonical_site(')].replace(
    binding.ATTACKER_HEADER.removeprefix('src/'), binding.ENGINE_HEADER.removeprefix('src/')).replace(
    '#include "physics/runtime/physics_world_runtime_internal.hpp"',
    '#include "physics/runtime/physics_world_runtime_internal.hpp"\n#include "' + DIFFICULTY + '"')
COMPARE_TAIL = ('void verify_trace(' + COMPARE_TAIL).replace(
    'original attacker provider', 'original amount provider').replace(
    'Attacker memory', 'Amount memory').replace('attacker instructions', 'amount instructions').replace(
    'attacker writes', 'amount writes').replace('attacker reads', 'amount reads').replace(
    'physical attacker modifier cases', 'physical engine and campaign amount cases').replace(
    'both provider bodies', 'actual provider bodies')


def function(source, declaration):
    match = re.search('^' + re.escape(declaration), source, re.M)
    assert match, declaration
    start = match.start()
    opening = source.index('{', start)
    depth = 0
    for brace in re.finditer(r'[{}]', source[opening:]):
        depth += 1 if brace[0] == '{' else -1
        if depth == 0:
            return source[start:opening + brace.end()]
    raise ValueError(f'Incomplete production provider {declaration}')


def source_line(source, declaration):
    match = re.search('^' + re.escape(declaration) + r'[^\n]+$', source, re.M)
    assert match, declaration
    return match[0]


def provider_sections(source):
    providers = {name: function(source, f'static void run_{name}(ObservedDamageState &s) {{')
                 for name in PROVIDERS}
    production_dispatch = source_line(source, 'static void dispatch(ObservedDamageState &s,')
    routes = []
    for name in VIRTUAL:
        match = re.search(r'if\(target==[^\{]+\)\{run_' + name + r'\(s\);return;\}', production_dispatch)
        assert match, name
        routes.append(match[0])
    dispatch = ('void dispatch(ObservedDamageState &s, std::uint32_t target, std::uint32_t, bool tail) {\n'
                '    if (!tail) throw std::runtime_error("Unexpected non-tail game-engine edge");\n'
                + '\n'.join('    ' + route for route in routes)
                + '\n    throw std::runtime_error("Unqualified game-engine virtual owner");\n}')
    helpers = (source_line(source, 'std::uint32_t selected('), source_line(source, 'std::uint32_t canonical_branch('),
               function(source, 'std::uint32_t sign_extend('), function(source, '__m128 damage_mulss('))
    body = '\n\n'.join((*helpers, providers.pop('bbcb0'), providers.pop('d90e0'),
                       providers.pop('253f10'), providers.pop('253f40'), dispatch, *providers.values()))
    return body, {name: contact.sha(function(
        source, f'static void run_{name}(ObservedDamageState &s) {{').encode()) for name in PROVIDERS}


def canonical_sites():
    lines = ['std::uint32_t canonical_site(std::uint32_t actual) {']
    for start, end, shift, *_ in reference.RANGES:
        operator = '-' if shift >= 0 else '+'
        lines.append(f'    if (actual >= 0x{start:x}u && actual < 0x{end:x}u) '
                     f'return actual {operator} 0x{abs(shift):x}u;')
    lines.append('    throw std::runtime_error("Unmapped original amount instruction");')
    lines.append('}')
    return '\n'.join(lines)


def driver_source(source):
    observed = source.split(attribution.OBSERVER[0], 1)[1].split(attribution.OBSERVER[1], 1)[0]
    owner = binding.owner(source)[0]
    assert owner.count(binding.ENGINE) == 1
    active = binding.ENGINE.split('#if 0', 1)[0].removeprefix('Ldb297:\n')
    return (COMPARE_PREFIX.replace('@OBSERVATIONS@', observed).replace('@ATTACKER@', active)
            .replace('@PROVIDERS@', provider_sections(source)[0]) + canonical_sites() + '\n\n' + COMPARE_TAIL)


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
    cases = reference.capture_all(scratch, reference.CASES + reference.TRAIT_CASES)
    fixture = scratch / 'engine-amount.json'
    fixture.write_text(json.dumps(cases))
    compared, production = amount.selected_source(candidate, scratch) if args.production else (candidate, None)
    driver = scratch / 'compare-engine-amount.cpp'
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
    prefix, archived = owner.split(binding.ENGINE, 1)
    retained = archived.split(binding.REFERENCE_END, 1)[0] + '}'
    report = dict(passed=True, compiled_providers=provider_sections(compared)[1],
                  original_ranges=reference.RANGES, compilers=compilers, commands=commands, source_pins=pins,
                  candidate_sha256=contact.sha(candidate.encode()), canonical_baseline_sha256=contact.sha(preimage.encode()),
                  active_prefix_sha256=contact.sha(prefix.encode()),
                  retained_engine_reference_sha256=contact.sha(retained.encode()), production=production,
                  reference_cpu='hardware Linux IA-32', retained_large_artifacts=[], scratch=str(scratch),
                  cases=[{key:value for key,value in row.items() if key != 'banks'} for row in cases])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
