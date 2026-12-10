#!/usr/bin/env python3
"""Compare paired melee direction and repeated team policy with original IA-32."""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess

import native_damage_expansion_reference as reference
import validate_native_damage_attribution_publish_tu15 as publication
import validate_native_damage_engine_amount_tu15 as engine


binding, amount, contact, impact = publication.binding, publication.amount, publication.contact, publication.impact
attribution, attacker = publication.attribution, publication.attacker
SUPPORT = 'src/physics/physics_live_support_tu15_generated.cpp'
WEAPON = 'src/gameplay/weapons/unit_weapon_routing.cpp'
ANIMATION = 'gameplay/units/native_tu15_animation_words.hpp'
ANIMATION_SYSTEMS = 'src/gameplay/units/native_tu15_animation_words_systems.hpp'
SOURCES = (binding.EXPANSION_HEADER, SUPPORT, WEAPON, f'src/{ANIMATION}', ANIMATION_SYSTEMS,
           'src/physics/runtime/native_tu15_object_tick.hpp', 'tools/native_damage_expansion_reference.py',
           'tools/validate_native_damage_expansion_tu15.py', *publication.SOURCES)
PROVIDERS = ('bbcb0', '12c740', '253f10', '15f680', '1e2f50', 'cd460')
COMPARE_PREFIX, COMPARE_TAIL = attacker.COMPARE.split('void verify_trace(', 1)
COMPARE_PREFIX = COMPARE_PREFIX.split('void run_amount(', 1)[0].replace(
    attacker.binding.ATTACKER_HEADER.removeprefix('src/'), binding.EXPANSION_HEADER.removeprefix('src/')).replace(
    '#include "physics/runtime/physics_world_runtime_internal.hpp"',
    '#include "physics/runtime/physics_world_runtime_internal.hpp"\n#include "' + ANIMATION + '"')
COMPARE_TAIL = ('void verify_trace(' + COMPARE_TAIL).replace(
    'original attacker provider', 'original damage expansion provider').replace(
    'Attacker memory', 'Damage expansion memory').replace('attacker instructions', 'damage expansion instructions').replace(
    'attacker writes', 'damage expansion writes').replace('attacker reads', 'damage expansion reads').replace(
    'physical attacker modifier cases', 'physical damage expansion cases').replace(
    'both provider bodies', 'the actual direction and team providers').replace(
    'void compare(const json &row, bool selected)', 'void compare(const json &row, bool selected, bool trace = true)'
    ).replace('    services.instruction = [&](auto site) {', '    if (trace) services.instruction = [&](auto site) {').replace(
    '    run_amount(state);', '''    const auto continuation = run_expansion(state);
    if (continuation != row.at("exit")) throw std::runtime_error("Damage expansion continuation differs");''').replace(
    '    if (entry_index != entries.size())', '    if (trace && entry_index != entries.size())').replace(
    '    verify_trace(sites,', '    if (trace) verify_trace(sites,').replace(
    '    verify_trace(memory.reads,', '    if (trace) verify_trace(memory.reads,').replace(
    '        compare(row, true);', '''        compare(row, true);
        if (row.at("profile") == "tu15") compare(row, true, false);''')


def provider_sections(source, support, weapon):
    providers = {key: engine.function(source, f'static void run_{key}(ObservedDamageState &s) {{')
                 for key in PROVIDERS}
    update_animation = engine.function(support, 'static void run_111d10(WorldState &s) {')
    disc_animation = engine.function(weapon, '[[gnu::noinline]] static void run_110df0(State &s) {')
    providers['111d10'] = update_animation.replace('WorldState &s', 'ObservedDamageState &s', 1)
    providers['110df0'] = disc_animation.replace('State &s', 'ObservedDamageState &s', 1)
    assert source.count('case 0x110df0u:return 0x111d10u;') == 1
    production = engine.source_line(source, 'static void dispatch(ObservedDamageState &s,')
    slayer = re.search(r'if\(target==[^\{]+\)\{run_253f10\(s\);return;\}', production)
    assert slayer
    dispatch = '''void dispatch(ObservedDamageState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    ''' + slayer[0] + '''
    if (!tail && site == 0xcd49au && target == selected(0x110df0u, s.image)) {
        if (s.image == SourcePhysicsContactImage::MapPack11) {
            run_110df0(s);
        } else if (s.services.instruction) {
            run_111d10(s);
        } else if (!native_animation_words_detail::bridge(s, [](auto &) {
            throw std::runtime_error("Unexpected animation reference replay");
        })) {
            throw std::runtime_error("Native animation words declined the admitted runtime frame");
        }
        return;
    }
    throw std::runtime_error("Unqualified original direction or game-engine team edge");
}
'''
    helpers = (engine.source_line(source, 'std::uint32_t selected('),
               engine.function(source, 'std::uint32_t sign_extend('),
               engine.function(source, '__m128 damage_mulss('),
               engine.function(source, '__m128 damage_addss('))
    result = '\n\n'.join((*helpers, *(providers[key] for key in ('bbcb0', '12c740', '253f10', '111d10', '110df0')),
                         dispatch, *(providers[key] for key in ('15f680', '1e2f50', 'cd460'))))
    pins = {key: contact.sha(providers[key].encode()) for key in PROVIDERS}
    pins.update(update_animation=contact.sha(update_animation.encode()), disc_animation=contact.sha(disc_animation.encode()))
    return result, pins


def driver_source(source, support, weapon):
    observed = source.split(attribution.OBSERVER[0], 1)[1].split(attribution.OBSERVER[1], 1)[0]
    owner = publication.lane.vitality.installed_owner(source)
    assert owner.count(binding.EXPANSION) == 1
    active = binding.EXPANSION.split('#if 0', 1)[0].removeprefix('Ld9552:\n')
    run = (r'''
std::uint32_t run_expansion(ObservedDamageState &s) {
    const bool update = s.image == SourcePhysicsContactImage::TitleUpdate15;
'''+active+'''    return update ? 0xda538u : 0xd95e8u;
}

std::uint32_t canonical_site(std::uint32_t actual) {
''')
    for start, end, shift, *_ in reference.RANGES:
        # The TU1.5 external Support owner always uses selected literal sites.
        if start == 0x111d10:
            shift = 0
        operator = '-' if shift >= 0 else '+'
        run += (f'    if (actual >= 0x{start:x}u && actual < 0x{end:x}u) '
                f'return actual {operator} 0x{abs(shift):x}u;\n')
    run += '    throw std::runtime_error("Unmapped original expansion instruction");\n}\n\n'
    return (COMPARE_PREFIX.replace('@OBSERVATIONS@', observed)
            .replace('@PROVIDERS@', provider_sections(source, support, weapon)[0]) + run + COMPARE_TAIL)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = SOURCES + ((impact.SPECIALIZER, 'tools/native_frame_misc_replacements.py') if args.production else ())
    pins = {path: contact.sha((contact.ROOT / path).read_bytes()) for path in sources}
    checked = (contact.ROOT / binding.UNIT).read_text()
    candidate = binding.install_expansion(checked)
    assert (candidate == checked) == args.production
    assert binding.strip(candidate) == binding.strip(checked) and binding.install_expansion(candidate) == candidate
    preimage = amount.canonical(candidate)
    assert preimage == amount.canonical(checked) and contact.sha(preimage.encode()) in amount.QUALIFIED_BASELINES
    support, weapon = ((contact.ROOT / path).read_text() for path in (SUPPORT, WEAPON))
    cases = reference.capture_all(scratch)
    fixture = scratch / 'damage-expansion.json'
    fixture.write_text(json.dumps(cases))
    compared, production = amount.selected_source(candidate, scratch) if args.production else (candidate, None)
    driver = scratch / 'compare-damage-expansion.cpp'
    driver.write_text(driver_source(compared, support, weapon))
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
    owner = publication.lane.vitality.installed_owner(compared)
    prefix, rest = owner.split(binding.EXPANSION, 1)
    archive, downstream = rest.split(binding.REFERENCE_END, 1)
    digest = lambda value: contact.sha(value.encode())
    report = dict(passed=True, original_ranges=reference.RANGES, compilers=compilers, commands=commands, source_pins=pins,
                  candidate_sha256=digest(candidate), canonical_baseline_sha256=digest(preimage),
                  amount_owner_sha256=digest(amount.binding.owner(compared)[0]),
                  active_prefix_sha256=digest(prefix), archived_expansion_sha256=digest(archive),
                  downstream_sha256=digest(downstream),
                  report_continuation_sha256=digest(binding.LANE_REPORT + rest.split(binding.LANE_REPORT, 1)[1]),
                  provider_sha256=provider_sections(compared, support, weapon)[1], production=production,
                  reference_cpu='hardware Linux IA-32', retained_large_artifacts=[], scratch=str(scratch),
                  selected_native_animation_frame_and_store_comparison=True,
                  cases=[{key:value for key,value in row.items() if key != 'banks'} for row in cases])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
