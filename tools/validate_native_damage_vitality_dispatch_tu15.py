#!/usr/bin/env python3
"""Compare the paired vitality and passenger dispatch against original IA-32."""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess

import native_damage_force_reference as reference
import validate_native_damage_shield_tu15 as shield


binding, amount, contact, impact = shield.binding, shield.amount, shield.contact, shield.impact
engine, attribution = shield.engine, shield.attribution
support_path = shield.ancestor.expansion.SUPPORT
SOURCES = (binding.VITALITY_DISPATCH_HEADER, support_path, f'src/{engine.DIFFICULTY}',
           'tools/native_damage_force_reference.py', 'tools/validate_native_damage_vitality_dispatch_tu15.py',
           *shield.SOURCES)
PROVIDERS = ('12c740', 'd7160', '1ed030', '1ed0b0', 'd7380', '18a0c0', 'da710', 'dc810')
COMPARE_PREFIX = shield.COMPARE_PREFIX.replace(binding.SHIELD_HEADER.removeprefix('src/'),
                                               binding.VITALITY_DISPATCH_HEADER.removeprefix('src/')).replace(
    '#include "physics/runtime/physics_world_runtime_internal.hpp"',
    '#include "physics/runtime/physics_world_runtime_internal.hpp"\n#include "' + engine.DIFFICULTY + '"').replace(
    'throw std::runtime_error("Native recovery GP/flags differ " + json(state.gp).dump());',
    'throw std::runtime_error("Native recovery GP/flags differ " + '
    'json::array({state.gp, state.eflags, expected.at("gp"), expected.at("flags"), flags}).dump());')
COMPARE_TAIL = shield.COMPARE_TAIL.replace('run_shield', 'run_vitality_dispatch').replace(
    'damage shield', 'damage vitality dispatch').replace('Damage shield', 'Damage vitality dispatch').replace(
    'the actual shield, vitality, and notification providers', 'the actual DB660 and selected DD760 providers'
    ).replace('restore_hardware_trace(sites, memory.reads, update && selected);',
              'restore_hardware_trace(sites, memory.reads, expected_stores, update && selected);').replace(
    'check_frame(state.save(), entries[entry_index][1], 0xed5u);',
    '''try {
                check_frame(state.save(), entries[entry_index][1], row.at("entry_flags_masks")[entry_index]);
            } catch (const std::exception &error) {
                throw std::runtime_error("Provider " + std::to_string(site) + ": " + error.what());
            }''').replace('check_frame(state.save(), row.at("after"), 0xed5u);',
                          'check_frame(state.save(), row.at("after"), row.at("flags_mask"));')


def provider_sections(source, support):
    providers = {key: engine.function(source, f'static void run_{key}(ObservedDamageState &s) {{')
                 for key in PROVIDERS}
    next_passenger = engine.function(support, 'static void run_d2b00(WorldState &s) {')
    assert source.count('case 0xd1a70u:return 0xd2b00u;') == 1
    assert support.count('case 0xd2b00u:run_d2b00(s);break;') == 1
    folded = '(s.image==SourcePhysicsContactImage::MapPack11?0xd1a70u:0xd2b00u)'
    selected = 'selected(0xd1a70u,s.image)'
    for site in ('dc8c5', 'dca16'):
        edge = rf'const auto target=(?:{re.escape(selected)}|{re.escape(folded)});[^\n]*dispatch\(s,target,0x{site}u,false\);'
        assert len(re.findall(edge, providers['dc810'])) == 1, site
    paired_passenger = next_passenger.replace('WorldState &s', 'ObservedDamageState &s', 1)

    # External Support emits its own selected-image addresses. For the disc
    # comparison, the authenticated sibling has the same instructions at a
    # constant offset and resolves the paired object table global.
    paired_passenger = re.sub(
        r'0xd2b[0-9a-f]{2}u',
        lambda match: f'(s.image == SourcePhysicsContactImage::TitleUpdate15 ? {match[0]} : '
                      f'0x{int(match[0][:-1], 16) - 0x1090:x}u)', paired_passenger)
    assert paired_passenger.count('0x4ecbd0u') == 1
    paired_passenger = paired_passenger.replace('0x4ecbd0u',
        '(s.image == SourcePhysicsContactImage::TitleUpdate15 ? 0x4ecbd0u : 0x4e78d0u)')
    dispatch = r'''
void dispatch(ObservedDamageState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (!tail && (site == 0xdc8c5u || site == 0xdca16u) && target == selected(0xd1a70u, s.image)) {
        run_d2b00(s);
        return;
    }
    throw std::runtime_error("Unqualified original passenger dispatch");
}
'''
    nested = {key for code in providers.values() for key in re.findall(r'\brun_([0-9a-f]+)\(s\)', code)}
    guards = [f'void run_{key}(ObservedDamageState &) {{ throw std::runtime_error("Unqualified provider {key}"); }}'
              for key in sorted(nested - providers.keys())]
    helpers = (engine.source_line(source, 'std::uint32_t selected('),
               engine.function(source, 'std::uint32_t sign_extend('),
               engine.function(source, '__m128 damage_mulss('),
               engine.function(source, '__m128 damage_addss('))
    bodies = '\n\n'.join((*helpers, *guards, paired_passenger, dispatch, *providers.values()))
    pins = {key: contact.sha(body.encode()) for key, body in providers.items()}
    pins['d2b00_support'] = contact.sha(next_passenger.encode())
    return bodies, pins


def driver_source(source, support):
    observed = source.split(attribution.OBSERVER[0], 1)[1].split(attribution.OBSERVER[1], 1)[0]
    owner = shield.ancestor.expansion.publication.lane.vitality.installed_owner(source)
    assert owner.count(binding.VITALITY_DISPATCH) == 1
    active = binding.VITALITY_DISPATCH.split('#if 0', 1)[0].removeprefix('Ld9687:\n')
    run = '''
std::uint32_t run_vitality_dispatch(ObservedDamageState &s) {
    const bool update = s.image == SourcePhysicsContactImage::TitleUpdate15;
''' + active + '''    return update ? 0xda681u : 0xd9731u;
}

std::uint32_t canonical_site(std::uint32_t actual) {
'''
    for start, end, shift, *_ in reference.RANGES:
        if start == reference.NEXT_PASSENGER:
            shift = 0
        operator = '-' if shift >= 0 else '+'
        run += (f'    if (actual >= 0x{start:x}u && actual < 0x{end:x}u) '
                f'return actual {operator} 0x{abs(shift):x}u;\n')
    run += '    throw std::runtime_error("Unmapped original vitality dispatch instruction");\n}\n\n'
    run += r'''
// The inherited REP MOVSD observer adds a terminal loop site and a write
// preimage fetch after each real source read. Verify each synthetic event
// against the real ordered stores before removing it from the trace.
void restore_hardware_trace(json &sites, json &reads, const json &stores, bool selected) {
    const auto repeat = selected ? 0xdd7d9u : 0xdc889u;
    auto last = sites.end();
    unsigned repeats = 0;
    for (auto it = sites.begin(); it != sites.end(); ++it)
        if (*it == repeat) {
            last = it;
            ++repeats;
        }
    if (!repeats) return;
    if (repeats != 35) throw std::runtime_error("Unexpected existing passenger REP observer count");
    sites.erase(last);

    auto read = std::ranges::find_if(reads, [&](const auto &row) { return row.at(0) == repeat; });
    unsigned copies = 0;
    for (const auto &store : stores) {
        if (store.at(0) != repeat) continue;
        if (read == reads.end() || read->at(0) != repeat || read->at(3) != store.at(3))
            throw std::runtime_error("Missing existing passenger REP source read");
        const auto preimage = std::next(read);
        if (preimage == reads.end() || *preimage != json::array({repeat, store.at(1), 4, store.at(2)}))
            throw std::runtime_error("Unexpected existing passenger REP write preimage");
        read = reads.erase(preimage);
        ++copies;
    }
    if (copies != 34 || (read != reads.end() && read->at(0) == repeat))
        throw std::runtime_error("Unexpected existing passenger REP operand count");
}
'''
    return (COMPARE_PREFIX.replace('@OBSERVATIONS@', observed)
            .replace('@PROVIDERS@', provider_sections(source, support)[0]) + run + COMPARE_TAIL)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = SOURCES + ((impact.SPECIALIZER, 'tools/native_frame_misc_replacements.py') if args.production else ())
    pins = {path: contact.sha((contact.ROOT / path).read_bytes()) for path in sources}
    checked = (contact.ROOT / binding.UNIT).read_text()
    candidate = binding.install_vitality_dispatch(checked)
    assert (candidate == checked) == args.production
    assert binding.strip(candidate) == binding.strip(checked) and binding.install_vitality_dispatch(candidate) == candidate
    preimage = amount.canonical(candidate)
    assert preimage == amount.canonical(checked) and contact.sha(preimage.encode()) in amount.QUALIFIED_BASELINES
    support = (contact.ROOT / support_path).read_text()
    cases = reference.capture_all(scratch)
    fixture = scratch / 'damage-vitality-dispatch.json'
    fixture.write_text(json.dumps(cases))
    compared, production = amount.selected_source(candidate, scratch) if args.production else (candidate, None)
    driver = scratch / 'compare-damage-vitality-dispatch.cpp'
    driver.write_text(driver_source(compared, support))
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
    owner = shield.ancestor.expansion.publication.lane.vitality.installed_owner(compared)
    prefix, remainder = owner.split(binding.VITALITY_DISPATCH, 1)
    archive, downstream = remainder.split(binding.REFERENCE_END, 1)
    digest = lambda value: contact.sha(value.encode())
    report = dict(passed=True, original_ranges=reference.RANGES, compilers=compilers, commands=commands, source_pins=pins,
                  candidate_sha256=digest(candidate), canonical_baseline_sha256=digest(preimage),
                  amount_owner_sha256=digest(amount.binding.owner(compared)[0]),
                  active_prefix_sha256=digest(prefix), archived_dispatch_sha256=digest(archive),
                  downstream_sha256=digest(downstream),
                  report_continuation_sha256=digest(binding.LANE_REPORT + downstream.split(binding.LANE_REPORT, 1)[1]),
                  provider_sha256=provider_sections(compared, support)[1], production=production,
                  normalized_existing_observer_artifacts=['DD7D9 trailing REP site',
                                                         'DD7D9 observer-only destination preimages'],
                  reference_cpu='hardware Linux IA-32', retained_large_artifacts=[], scratch=str(scratch),
                  cases=[{key: value for key, value in row.items() if key != 'banks'} for row in cases])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
