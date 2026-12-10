#!/usr/bin/env python3
"""Compare the report mode filter and bounded delivery against original IA-32."""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess

import native_damage_impulse_delivery_replacements as continuation
import native_damage_report_impulse_replacements as impulse
import native_damage_report_delivery_reference as reference
import validate_native_damage_report_dispatch_tu15 as report


binding, amount, contact, impact = report.binding, report.amount, report.contact, report.impact
engine, attribution = report.engine, report.attribution
reporting = report.reporting
SOURCES = (binding.REPORT_DELIVERY_HEADER, impulse.HEADER, 'tools/native_damage_report_impulse_replacements.py',
           continuation.HEADER, 'tools/native_damage_impulse_delivery_replacements.py',
           'tools/native_damage_report_delivery_reference.py',
           'tools/validate_native_damage_report_delivery_tu15.py', *report.SOURCES)
COMPARE_PREFIX = reporting.COMPARE_PREFIX.replace(binding.REPORTING_SETUP_HEADER.removeprefix('src/'),
                                                 binding.REPORT_DELIVERY_HEADER.removeprefix('src/')).replace(
    '#include "physics/runtime/physics_world_runtime_internal.hpp"',
    '#include "' + impulse.HEADER.removeprefix('src/') + '"\n'
    '#include "' + continuation.HEADER.removeprefix('src/') + '"\n'
    '#include "physics/runtime/physics_world_runtime_internal.hpp"')
COMPARE_TAIL = reporting.COMPARE_TAIL.replace('run_reporting_setup', 'run_report_delivery').replace(
    'damage reporting setup', 'damage report delivery').replace('Damage reporting setup', 'Damage report delivery').replace(
    'the actual B9390 marking provider', 'the actual DBB90 returns and impulse entry').replace(
    '    if (entry_index != entries.size())',
    '    restore_hardware_reads(memory.reads, expected_stores, update && selected);\n'
    '    if (entry_index != entries.size())')


def provider_sections(source):
    providers = {key: engine.function(source, f'static void run_{key}(ObservedDamageState &s) {{')
                 for key in ('a8ed0', 'dac40')}
    nested = {key for code in providers.values() for key in re.findall(r'\brun_([0-9a-f]+)\(s\)', code)}
    guards = [f'void run_{key}(ObservedDamageState &) {{ throw std::runtime_error("Unqualified provider {key}"); }}'
              for key in sorted(nested - providers.keys())]
    route = r'''
struct ImpulseBoundary { std::uint32_t target; };

void dispatch(ObservedDamageState &, std::uint32_t target, std::uint32_t site, bool tail) {
    if (!tail && target == 0x30bd0u && site == 0xdaf4cu) throw ImpulseBoundary{target};
    throw std::runtime_error("Unqualified subsequent report-delivery provider");
}
'''
    helpers = (engine.source_line(source, 'std::uint32_t selected('),
               engine.source_line(source, 'std::uint32_t canonical_branch('),
               engine.function(source, 'std::uint32_t sign_extend('),
               engine.function(source, '__m128 damage_mulss('),
               engine.function(source, '__m128 damage_addss('))
    return '\n\n'.join((*helpers, *guards, route, *providers.values())), {
        key: contact.sha(body.encode()) for key, body in providers.items()}


def driver_source(source):
    observed = source.split(attribution.OBSERVER[0], 1)[1].split(attribution.OBSERVER[1], 1)[0]
    assert binding.owner(source)[0].count(binding.REPORT_DELIVERY) == 1
    active = binding.REPORT_DELIVERY.split('#if 0', 1)[0]
    run = '''
std::uint32_t run_report_delivery(ObservedDamageState &s) {
    const bool update = s.image == SourcePhysicsContactImage::TitleUpdate15;
    try {
''' + active + '''    } catch (const ImpulseBoundary &boundary) {
        return boundary.target;
    }
    return update ? 0xda7e7u : 0xd9897u;
}

std::uint32_t canonical_site(std::uint32_t actual) {
'''
    for start, end, shift, *_ in reference.RANGES:
        run += (f'    if (actual >= 0x{start:x}u && actual < 0x{end:x}u) '
                f'return actual - 0x{shift:x}u;\n')
    run += '    throw std::runtime_error("Unmapped original report delivery instruction");\n}\n\n'
    run += r'''
// Remove the verified duplicate preimage fetched by the mode-filter store
// observer. The physical AND reads this operand once and writes it once.
void restore_hardware_reads(json &reads, const json &stores, bool selected) {
    const auto site = selected ? 0xda7d2u : 0xd9882u;
    const auto write = std::ranges::find_if(stores, [&](const auto &row) { return row.at(0) == site; });
    if (write == stores.end()) return;
    const auto read = std::ranges::find_if(reads, [&](const auto &row) { return row.at(0) == site; });
    const auto expected = json::array({site, write->at(1), 4, write->at(2)});
    if (read == reads.end() || *read != expected)
        throw std::runtime_error("Missing original report mode filter operand");
    const auto preimage = std::next(read);
    if (preimage == reads.end() || *preimage != expected)
        throw std::runtime_error("Unexpected mode filter observer preimage");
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
    candidate = binding.install_report_delivery(checked)
    assert (candidate == checked) == args.production
    assert binding.strip(candidate) == binding.strip(checked) and binding.install_report_delivery(candidate) == candidate
    preimage = amount.canonical(candidate)
    assert preimage == amount.canonical(checked) and contact.sha(preimage.encode()) in amount.QUALIFIED_BASELINES
    cases = reference.capture_all(scratch)
    fixture = scratch / 'damage-report-delivery.json'
    fixture.write_text(json.dumps(cases))
    compared, production = amount.selected_source(candidate, scratch) if args.production else (candidate, None)
    driver = scratch / 'compare-damage-report-delivery.cpp'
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
    prefix, remainder = owner.split(binding.REPORT_DELIVERY, 1)
    archive, downstream = remainder.split(binding.REFERENCE_END, 1)
    downstream = binding.original_iteration_finish(downstream)
    digest = lambda value: contact.sha(value.encode())
    report = dict(passed=True, original_ranges=reference.RANGES, compilers=compilers, commands=commands, source_pins=pins,
                  candidate_sha256=digest(candidate), canonical_baseline_sha256=digest(preimage),
                  amount_owner_sha256=digest(amount.binding.owner(compared)[0]),
                  active_prefix_sha256=digest(prefix), archived_report_delivery_sha256=digest(archive),
                  downstream_sha256=digest(downstream), provider_sha256=provider_sections(compared)[1],
                  production=production, reference_cpu='hardware Linux IA-32', retained_large_artifacts=[],
                  normalized_existing_mode_filter_preimage='0xDA7D2', scratch=str(scratch),
                  cases=[{key: value for key, value in row.items() if key != 'banks'} for row in cases])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
