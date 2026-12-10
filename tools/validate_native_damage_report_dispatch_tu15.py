#!/usr/bin/env python3
"""Compare paired report construction and the actual unit response chain."""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess

import native_damage_report_dispatch_reference as reference
import validate_native_damage_aftermath_tu15 as aftermath


binding, amount, contact, impact = aftermath.binding, aftermath.amount, aftermath.contact, aftermath.impact
engine, attribution = aftermath.engine, aftermath.attribution
reporting = aftermath.reporting
SOURCES = (binding.REPORT_DISPATCH_HEADER, 'tools/native_damage_report_dispatch_reference.py',
           'tools/validate_native_damage_report_dispatch_tu15.py', *aftermath.SOURCES)
PROVIDERS = ('caa10', 'caad0', 'cb1d0', 'daa90')
COMPARE_PREFIX = reporting.COMPARE_PREFIX.replace(binding.REPORTING_SETUP_HEADER.removeprefix('src/'),
                                                 binding.REPORT_DISPATCH_HEADER.removeprefix('src/'))
COMPARE_TAIL = reporting.COMPARE_TAIL.replace('run_reporting_setup', 'run_report_dispatch').replace(
    'damage reporting setup', 'damage report dispatch').replace('Damage reporting setup', 'Damage report dispatch').replace(
    'the actual B9390 marking provider', 'the actual DB9E0 and unit response owners').replace(
    '    if (entry_index != entries.size())',
    '    restore_hardware_reads(memory.reads, expected_stores, update && selected);\n'
    '    if (entry_index != entries.size())')


def provider_sections(source):
    providers = {key: engine.function(source, f'static void run_{key}(ObservedDamageState &s) {{')
                 for key in PROVIDERS}
    nested = {key for code in providers.values() for key in re.findall(r'\brun_([0-9a-f]+)\(s\)', code)}
    guards = [f'void run_{key}(ObservedDamageState &) {{ throw std::runtime_error("Unqualified provider {key}"); }}'
              for key in sorted(nested - providers.keys())]
    guards.append('void dispatch(ObservedDamageState &, std::uint32_t, std::uint32_t, bool) '
                  '{ throw std::runtime_error("Unqualified type-specific report callback"); }')
    helpers = (engine.source_line(source, 'std::uint32_t selected('),
               engine.function(source, 'std::uint32_t sign_extend('),
               engine.function(source, '__m128 damage_mulss('),
               engine.function(source, '__m128 damage_addss('))
    return '\n\n'.join((*helpers, *guards, *providers.values())), {
        key: contact.sha(body.encode()) for key, body in providers.items()}


def driver_source(source):
    observed = source.split(attribution.OBSERVER[0], 1)[1].split(attribution.OBSERVER[1], 1)[0]
    assert binding.owner(source)[0].count(binding.REPORT_DISPATCH) == 1
    active = binding.REPORT_DISPATCH.split('#if 0', 1)[0].removeprefix('Ld985b:\n')
    run = '''
std::uint32_t run_report_dispatch(ObservedDamageState &s) {
    const bool update = s.image == SourcePhysicsContactImage::TitleUpdate15;
''' + active + '''    return update ? 0xda7c6u : 0xd9876u;
}

std::uint32_t canonical_site(std::uint32_t actual) {
'''
    for start, end, shift, *_ in reference.RANGES:
        run += (f'    if (actual >= 0x{start:x}u && actual < 0x{end:x}u) '
                f'return actual - 0x{shift:x}u;\n')
    run += '    throw std::runtime_error("Unmapped original report dispatch instruction");\n}\n\n'
    rmw_sites = ', '.join(f'0x{site:x}u' for site in reference.READ_MODIFY_WRITE)
    run += r'''
// Each original OR reads once before writing. The generated store observer
// reads the same preimage a second time so it can publish the ordered write.
void restore_hardware_reads(json &reads, const json &stores, bool selected) {
    constexpr std::uint32_t updates[] = {@RMW_SITES@};
    for (const auto actual : updates) {
        const auto site = selected ? actual : actual - 0xf50u;
        const auto write = std::ranges::find_if(stores, [&](const auto &row) { return row.at(0) == site; });
        if (write == stores.end()) continue;
        const auto read = std::ranges::find_if(reads, [&](const auto &row) { return row.at(0) == site; });
        const auto expected = json::array({site, write->at(1), 4, write->at(2)});
        if (read == reads.end() || *read != expected)
            throw std::runtime_error("Missing original report flag operand " + std::to_string(site));
        const auto preimage = std::next(read);
        if (preimage == reads.end() || *preimage != expected)
            throw std::runtime_error("Unexpected report flag observer preimage " + std::to_string(site));
        reads.erase(preimage);
    }
}
'''.replace('@RMW_SITES@', rmw_sites)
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
    candidate = binding.install_report_dispatch(checked)
    assert (candidate == checked) == args.production
    assert binding.strip(candidate) == binding.strip(checked) and binding.install_report_dispatch(candidate) == candidate
    preimage = amount.canonical(candidate)
    assert preimage == amount.canonical(checked) and contact.sha(preimage.encode()) in amount.QUALIFIED_BASELINES
    cases = reference.capture_all(scratch)
    fixture = scratch / 'damage-report-dispatch.json'
    fixture.write_text(json.dumps(cases))
    compared, production = amount.selected_source(candidate, scratch) if args.production else (candidate, None)
    driver = scratch / 'compare-damage-report-dispatch.cpp'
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
    prefix, remainder = owner.split(binding.REPORT_DISPATCH, 1)
    archive, downstream = remainder.split(binding.REFERENCE_END, 1)
    downstream = binding.original_report_delivery(downstream)
    digest = lambda value: contact.sha(value.encode())
    report = dict(passed=True, original_ranges=reference.RANGES, compilers=compilers, commands=commands, source_pins=pins,
                  candidate_sha256=digest(candidate), canonical_baseline_sha256=digest(preimage),
                  amount_owner_sha256=digest(amount.binding.owner(compared)[0]),
                  active_prefix_sha256=digest(prefix), archived_report_dispatch_sha256=digest(archive),
                  downstream_sha256=digest(downstream), provider_sha256=provider_sections(compared)[1],
                  production=production, reference_cpu='hardware Linux IA-32', retained_large_artifacts=[],
                  normalized_existing_report_flag_preimages=[hex(site) for site in reference.READ_MODIFY_WRITE],
                  scratch=str(scratch), cases=[{key: value for key, value in row.items() if key != 'banks'} for row in cases])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
