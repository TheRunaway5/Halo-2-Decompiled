#!/usr/bin/env python3
"""Compare paired shield and vitality writes through the original mode-4 path."""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess

import native_damage_shield_reference as reference
import validate_native_damage_ancestor_amount_tu15 as ancestor
import validate_native_damage_engine_amount_tu15 as engine


binding, amount, contact, impact = ancestor.binding, ancestor.amount, ancestor.contact, ancestor.impact
attribution, attacker = ancestor.attribution, ancestor.attacker
SOURCES = (binding.SHIELD_HEADER, 'tools/native_damage_shield_reference.py',
           'tools/validate_native_damage_shield_tu15.py', *ancestor.SOURCES)
PROVIDERS = ('d7160', 'b9a60', 'd8070', 'd7e00')
COMPARE_PREFIX, COMPARE_TAIL = attacker.COMPARE.split('void verify_trace(', 1)
COMPARE_PREFIX = COMPARE_PREFIX.split('void run_amount(', 1)[0].replace(
    attacker.binding.ATTACKER_HEADER.removeprefix('src/'), binding.SHIELD_HEADER.removeprefix('src/')).replace(
    '#include "physics/runtime/physics_world_runtime_internal.hpp"',
    '#include "physics/runtime/physics_world_runtime_internal.hpp"\n#include "' + ancestor.LOOKUP + '"')
COMPARE_TAIL = ('void verify_trace(' + COMPARE_TAIL).replace(
    'original attacker provider', 'original damage shield provider').replace(
    'Attacker memory', 'Damage shield memory').replace('attacker instructions', 'damage shield instructions').replace(
    'attacker writes', 'damage shield writes').replace('attacker reads', 'damage shield reads').replace(
    'physical attacker modifier cases', 'physical damage shield cases').replace(
    'both provider bodies', 'the actual shield, vitality, and notification providers').replace(
    '    run_amount(state);', '''    const auto continuation = run_shield(state);
    if (continuation != row.at("exit")) throw std::runtime_error("Damage shield continuation differs");
    restore_hardware_trace(sites, memory.reads, update && selected);''')


def provider_sections(source):
    providers = {key: engine.function(source, f'static void run_{key}(ObservedDamageState &s) {{')
                 for key in PROVIDERS}
    nested = {entry for code in providers.values() for entry in re.findall(r'\brun_([0-9a-f]+)\(s\)', code)}
    guards = [f'void run_{name}(ObservedDamageState &) {{ throw std::runtime_error("Unqualified provider {name}"); }}'
              for name in sorted(nested - providers.keys())]
    if any('dispatch(s,' in code for code in providers.values()):
        guards.append('void dispatch(ObservedDamageState &, std::uint32_t, std::uint32_t, bool) '
                      '{ throw std::runtime_error("Unqualified damage notification dispatch"); }')
    helpers = (engine.source_line(source, 'std::uint32_t selected('),
               engine.function(source, 'std::uint32_t sign_extend('))
    return '\n\n'.join((*helpers, *guards, *providers.values())), {
        key: contact.sha(body.encode()) for key, body in providers.items()}


def driver_source(source):
    observed = source.split(attribution.OBSERVER[0], 1)[1].split(attribution.OBSERVER[1], 1)[0]
    owner = ancestor.expansion.publication.lane.vitality.installed_owner(source)
    assert owner.count(binding.SHIELD) == 1
    active = binding.SHIELD.split('#if 0', 1)[0].removeprefix('Ld960e:\n')
    run = (r'''
std::uint32_t run_shield(ObservedDamageState &s) {
    const bool update = s.image == SourcePhysicsContactImage::TitleUpdate15;
'''+active+'''    return update ? 0xda5d7u : 0xd9687u;
}

std::uint32_t canonical_site(std::uint32_t actual) {
''')
    for start, end, shift, *_ in reference.RANGES:
        operator = '-' if shift >= 0 else '+'
        run += (f'    if (actual >= 0x{start:x}u && actual < 0x{end:x}u) '
                f'return actual {operator} 0x{abs(shift):x}u;\n')
    run += '    throw std::runtime_error("Unmapped original damage shield instruction");\n}\n\n'
    run += r'''
// Existing D8D50 reports one trailing REP site and fetches an observer-only
// store preimage after the real read-modify-write operand read.
void restore_hardware_trace(json &sites, json &reads, bool selected) {
    const auto repeat = selected ? 0xd8da2u : 0xd7e52u;
    const auto rmw = selected ? 0xd8d8au : 0xd7e3au;
    auto last = sites.end();
    unsigned repeats = 0;
    for (auto it = sites.begin(); it != sites.end(); ++it)
        if (*it == repeat) {
            ++repeats;
            last = it;
        }
    if (!repeats) return;
    if (repeats != 14) throw std::runtime_error("Unexpected existing death REP observer count");
    sites.erase(last);

    auto first_read = reads.end();
    for (auto it = reads.begin(); it != reads.end(); ++it)
        if (it->at(0) == rmw) {
            first_read = it;
            break;
        }
    if (first_read == reads.end()) throw std::runtime_error("Missing death flag operand read");
    const auto preimage = std::next(first_read);
    if (preimage == reads.end() || *preimage != *first_read)
        throw std::runtime_error("Death flag observer reads differ");
    reads.erase(preimage);
}
'''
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
    candidate = binding.install_shield(checked)
    assert (candidate == checked) == args.production
    assert binding.strip(candidate) == binding.strip(checked) and binding.install_shield(candidate) == candidate
    preimage = amount.canonical(candidate)
    assert preimage == amount.canonical(checked) and contact.sha(preimage.encode()) in amount.QUALIFIED_BASELINES
    cases = reference.capture_all(scratch)
    fixture = scratch / 'damage-shield.json'
    fixture.write_text(json.dumps(cases))
    compared, production = amount.selected_source(candidate, scratch) if args.production else (candidate, None)
    driver = scratch / 'compare-damage-shield.cpp'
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
    owner = ancestor.expansion.publication.lane.vitality.installed_owner(compared)
    prefix, rest = owner.split(binding.SHIELD, 1)
    archive, downstream = rest.split(binding.REFERENCE_END, 1)
    digest = lambda value: contact.sha(value.encode())
    report = dict(passed=True, original_ranges=reference.RANGES, compilers=compilers, commands=commands, source_pins=pins,
                  candidate_sha256=digest(candidate), canonical_baseline_sha256=digest(preimage),
                  amount_owner_sha256=digest(amount.binding.owner(compared)[0]),
                  active_prefix_sha256=digest(prefix), archived_shield_sha256=digest(archive),
                  downstream_sha256=digest(downstream),
                  report_continuation_sha256=digest(binding.LANE_REPORT + rest.split(binding.LANE_REPORT, 1)[1]),
                  provider_sha256=provider_sections(compared)[1], production=production,
                  normalized_existing_observer_artifacts=['D8DA2 trailing REP site', 'D8D8A duplicated store preimage'],
                  reference_cpu='hardware Linux IA-32', retained_large_artifacts=[], scratch=str(scratch),
                  cases=[{key:value for key,value in row.items() if key != 'banks'} for row in cases])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
