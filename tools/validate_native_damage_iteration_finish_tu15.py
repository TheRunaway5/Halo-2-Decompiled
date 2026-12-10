#!/usr/bin/env python3
"""Compare paired damage-iteration exits and the genuine death prefix."""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess

import native_damage_iteration_finish_reference as reference
import validate_native_damage_report_delivery_tu15 as delivery


binding, amount, contact, impact = delivery.binding, delivery.amount, delivery.contact, delivery.impact
engine, attribution, reporting = delivery.engine, delivery.attribution, delivery.reporting
aftermath = delivery.report.aftermath
SUPPORT = aftermath.SUPPORT
SOURCES = (binding.ITERATION_FINISH_HEADER, 'tools/native_damage_iteration_finish_reference.py',
           'tools/validate_native_damage_iteration_finish_tu15.py', *delivery.SOURCES)
COMPARE_PREFIX = reporting.COMPARE_PREFIX.replace(binding.REPORTING_SETUP_HEADER.removeprefix('src/'),
                                                 binding.ITERATION_FINISH_HEADER.removeprefix('src/'))
COMPARE_TAIL = reporting.COMPARE_TAIL.replace('run_reporting_setup', 'run_iteration_finish').replace(
    'damage reporting setup', 'damage iteration finish').replace('Damage reporting setup', 'Damage iteration finish').replace(
    'the actual B9390 marking provider', 'original exits and the real BA570 prefix').replace(
    '    if (entry_index != entries.size())',
    '    restore_hardware_reads(memory.reads, expected_stores, update && selected);\n'
    '    if (entry_index != entries.size())')
EXTERNAL = (reference.ACTIVE_PARENT, reference.CONNECTED_PARENT)


def provider_sections(source, support):
    damage = {key: engine.function(source, f'static void run_{key}(ObservedDamageState &s) {{')
              for key in ('b9a60', 'b9430')}
    support_bodies = {key: engine.function(support, f'static void run_{key}(WorldState &s) {{')
                      for key in ('bbd10', 'bbd50')}
    parents = []
    for key, start, end in (('bbd10', reference.ACTIVE_PARENT, 0xbbd48),
                            ('bbd50', reference.CONNECTED_PARENT, 0xbbd92)):
        body = aftermath.paired_provider(support_bodies[key].replace('WorldState &s', 'ObservedDamageState &s', 1),
                                         start, end, 0x1140, True)
        parents.append(body.replace('0x4ecbd0u', aftermath.paired_word(0x4e78d0, 0x4ecbd0)))
    nested = {key for code in damage.values() for key in re.findall(r'\brun_([0-9a-f]+)\(s\)', code)}
    guards = [f'void run_{key}(ObservedDamageState &) {{ throw std::runtime_error("Unqualified provider {key}"); }}'
              for key in sorted(nested - damage.keys())]
    route = r'''
struct DisconnectBoundary { std::uint32_t target; };

void dispatch(ObservedDamageState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (!tail && site == 0xb9453u && target == selected(0xbabd0u, s.image)) { run_bbd10(s); return; }
    if (!tail && site == 0xb945eu && target == selected(0xbac10u, s.image)) { run_bbd50(s); return; }
    if (!tail && site == 0xb9494u && target == selected(0xbff80u, s.image)) throw DisconnectBoundary{target};
    throw std::runtime_error("Unqualified later death callback");
}
'''
    helpers = (engine.source_line(source, 'std::uint32_t selected('),
               engine.function(source, 'std::uint32_t sign_extend('))
    return '\n\n'.join((*helpers, *guards, *parents, route, *damage.values())), {
        key: contact.sha(body.encode()) for key, body in (support_bodies | damage).items()}


def driver_source(source, support):
    observed = source.split(attribution.OBSERVER[0], 1)[1].split(attribution.OBSERVER[1], 1)[0]
    assert binding.owner(source)[0].count(binding.ITERATION_FINISH) == 1
    active = binding.ITERATION_FINISH.split('#if 0', 1)[0]
    run = '''
std::uint32_t run_iteration_finish(ObservedDamageState &s) {
    const bool update = s.image == SourcePhysicsContactImage::TitleUpdate15;
    try {
''' + active + '''    } catch (const DisconnectBoundary &boundary) {
        return boundary.target;
    }
    return update ? 0xda81cu : 0xd98ccu;
Ld9262:
    return update ? 0xda1b2u : 0xd9262u;
}

std::uint32_t canonical_site(std::uint32_t actual) {
'''
    for start, end, shift, *_ in reference.RANGES:
        shift = 0 if start in EXTERNAL else shift
        run += (f'    if (actual >= 0x{start:x}u && actual < 0x{end:x}u) '
                f'return actual - 0x{shift:x}u;\n')
    run += '    throw std::runtime_error("Unmapped original damage iteration instruction");\n}\n\n'
    run += r'''
// The inherited observer fetches the original header-byte preimage again
// immediately after the OR reads it. The physical instruction reads once.
void restore_hardware_reads(json &reads, const json &stores, bool selected) {
    const auto site = selected ? 0xba5b5u : 0xb9475u;
    const auto write = std::ranges::find_if(stores, [&](const auto &row) { return row.at(0) == site; });
    if (write == stores.end()) return;
    const auto read = std::ranges::find_if(reads, [&](const auto &row) { return row.at(0) == site; });
    const auto expected = json::array({site, write->at(1), 1, write->at(2)});
    if (read == reads.end() || *read != expected)
        throw std::runtime_error("Missing original death header operand");
    const auto preimage = std::next(read);
    if (preimage == reads.end() || *preimage != expected)
        throw std::runtime_error("Unexpected death header observer preimage");
    reads.erase(preimage);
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
    candidate = binding.install_iteration_finish(checked)
    assert (candidate == checked) == args.production
    assert binding.strip(candidate) == binding.strip(checked) and binding.install_iteration_finish(candidate) == candidate
    preimage = amount.canonical(candidate)
    assert preimage == amount.canonical(checked) and contact.sha(preimage.encode()) in amount.QUALIFIED_BASELINES
    cases = reference.capture_all(scratch)
    fixture = scratch / 'damage-iteration-finish.json'
    fixture.write_text(json.dumps(cases))
    compared, production = amount.selected_source(candidate, scratch) if args.production else (candidate, None)
    support = (contact.ROOT / SUPPORT).read_text()
    driver = scratch / 'compare-damage-iteration-finish.cpp'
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
    owner = binding.owner(compared)[0]
    prefix, remainder = owner.split(binding.ITERATION_FINISH, 1)
    archive, downstream = remainder.split(binding.REFERENCE_END, 1)
    downstream = binding.original_damage_epilogue(downstream)
    digest = lambda value: contact.sha(value.encode())
    report = dict(passed=True, original_ranges=reference.RANGES, compilers=compilers, commands=commands, source_pins=pins,
                  candidate_sha256=digest(candidate), canonical_baseline_sha256=digest(preimage),
                  amount_owner_sha256=digest(amount.binding.owner(compared)[0]),
                  active_prefix_sha256=digest(prefix), archived_iteration_finish_sha256=digest(archive),
                  downstream_sha256=digest(downstream), provider_sha256=provider_sections(compared, support)[1],
                  production=production, reference_cpu='hardware Linux IA-32', retained_large_artifacts=[],
                  normalized_existing_header_write_preimage='0xBA5B5', scratch=str(scratch),
                  cases=[{key: value for key, value in row.items() if key != 'banks'} for row in cases])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
