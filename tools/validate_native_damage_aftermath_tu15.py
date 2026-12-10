#!/usr/bin/env python3
"""Compare the paired damage aftermath gate and real no-model call chain."""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess

import native_damage_aftermath_reference as reference
import native_stack_probe_replacements as stack_probe
import validate_native_damage_reporting_setup_tu15 as reporting


binding, amount, contact, impact = reporting.binding, reporting.amount, reporting.contact, reporting.impact
engine, attribution = reporting.engine, reporting.attribution
SUPPORT = 'src/physics/physics_live_support_tu15_generated.cpp'
VEHICLE = 'src/physics/vehicles/physics_vehicle_runtime_generated.cpp'
SOURCES = (binding.REPORTING_AFTERMATH_HEADER, SUPPORT, VEHICLE, 'tools/native_stack_probe_replacements.py',
           'src/physics/runtime/native_tu15_stack_probe_abi.hpp', 'include/halo2/native_tu15_stack_probe_kernel.hpp',
           'tools/native_damage_aftermath_reference.py', 'tools/validate_native_damage_aftermath_tu15.py',
           *reporting.SOURCES)
COMPARE_PREFIX = reporting.COMPARE_PREFIX.replace(binding.REPORTING_SETUP_HEADER.removeprefix('src/'),
                                                  binding.REPORTING_AFTERMATH_HEADER.removeprefix('src/')).replace(
    '#include "physics/runtime/physics_world_runtime_internal.hpp"',
    '#include "physics/runtime/physics_world_runtime_internal.hpp"\n#include "physics/runtime/native_tu15_stack_probe_abi.hpp"')
COMPARE_TAIL = reporting.COMPARE_TAIL.replace('run_reporting_setup', 'run_aftermath').replace(
    'damage reporting setup', 'damage aftermath').replace('Damage reporting setup', 'Damage aftermath').replace(
    'the actual B9390 marking provider', 'the actual DE1D0 no-model provider chain').replace(
    'void compare(const json &row, bool selected)', 'void compare(const json &row, bool selected, bool trace = true)').replace(
    '    services.instruction = [&](auto site) {', '    if (trace) services.instruction = [&](auto site) {').replace(
    '    if (entry_index != entries.size())', '    if (trace && entry_index != entries.size())').replace(
    '    verify_trace(sites,', '    if (trace) verify_trace(sites,').replace(
    '    verify_trace(memory.reads,', '    if (trace) verify_trace(memory.reads,').replace(
    '        compare(row, true);', '        compare(row, true);\n        compare(row, true, false);')
EXTERNAL = (reference.MODEL_LIMIT, reference.REGION_BITS, reference.STACK_PROBE)


def paired_word(disc, update):
    return f'(s.image == SourcePhysicsContactImage::TitleUpdate15 ? 0x{update:x}u : 0x{disc:x}u)'


def paired_provider(function, lo, hi, shift, selected):
    def pair(match):
        value = int(match[1], 16)
        if lo <= value < hi:
            disc = value - shift if selected else value
            return paired_word(disc, disc + shift)
        return match[0]

    return re.sub(r'\b0x([0-9a-f]+)u\b', pair, function)


def provider_sections(source, support, vehicle):
    damage = {key: engine.function(source, f'static void run_{key}(ObservedDamageState &s) {{')
              for key in ('d7160', 'dd280')}
    literals = {key: engine.function(support, f'static void run_{key}(WorldState &s) {{')
                for key in ('de090', 'ddd60')}
    regions = []
    for key, start, end in (('de090', reference.MODEL_LIMIT, 0xde1c1),
                            ('ddd60', reference.REGION_BITS, 0xde083)):
        body = paired_provider(literals[key].replace('WorldState &s', 'ObservedDamageState &s', 1),
                               start, end, 0xf50, True)
        for disc, update in ((0x4e78d0, 0x4ecbd0), (0x4eb114, 0x4f0414), (0x326af0, 0x32a660)):
            body = body.replace(f'0x{update:x}u', paired_word(disc, update))
        regions.append(body)
    raw_stack = engine.function(vehicle, 'static void run_326af0(VehicleState &s) {')
    stack = stack_probe.canonical_body(raw_stack, vehicle=True)
    stack_probe.authenticate(vehicle, stack, vehicle=True)
    literals['326af0'] = stack
    stack = paired_provider(stack.replace('VehicleState &s', 'ObservedDamageState &s', 1),
                            0x326af0, 0x326b31, 0x3b70, False)

    assert all(source.count(f'case 0x{disc:x}u:return 0x{actual:x}u;') == 1 for disc, actual in
               ((0xdd140, reference.MODEL_LIMIT), (0xdce10, reference.REGION_BITS), (0x326af0, reference.STACK_PROBE)))
    route = r'''
static void run_de090(ObservedDamageState &s);
static void run_ddd60(ObservedDamageState &s);

void dispatch(ObservedDamageState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (!tail && (site == 0xdd285u || site == 0xddd65u || site == 0xdce15u) &&
        target == selected(0x326af0u, s.image)) {
        if (s.services.instruction) run_326af0(s);
        else native_stack_probe_detail::run_admitted(s, native_page_window_detail::Noop{},
            s.image == SourcePhysicsContactImage::TitleUpdate15 ? 0u : 0x3b70u);
        return;
    }
    if (!tail && site == 0xdd32au && target == selected(0xdd140u, s.image)) { run_de090(s); return; }
    if (!tail && site == 0xdd331u && target == selected(0xdce10u, s.image)) { run_ddd60(s); return; }
    throw std::runtime_error("Unqualified active region or physics aftermath provider");
}
'''
    guards = [f'void run_{key}(ObservedDamageState &) {{ throw std::runtime_error("Unqualified provider {key}"); }}'
              for key in ('184920', '1f33c0', '1f3410', 'dda10', 'bacc0')]
    helpers = (engine.source_line(source, 'std::uint32_t selected('), engine.function(source, 'std::uint32_t sign_extend('))
    result = '\n\n'.join((*helpers, *guards, stack, route, *regions, *damage.values()))
    return result, {key: contact.sha(body.encode()) for key, body in (literals | damage).items()}


def driver_source(source, support, vehicle):
    observed = source.split(attribution.OBSERVER[0], 1)[1].split(attribution.OBSERVER[1], 1)[0]
    assert binding.owner(source)[0].count(binding.REPORTING_AFTERMATH) == 1
    active = binding.REPORTING_AFTERMATH.split('#if 0', 1)[0].removeprefix('Ld9827:\n')
    run = '''
std::uint32_t run_aftermath(ObservedDamageState &s) {
    const bool update = s.image == SourcePhysicsContactImage::TitleUpdate15;
''' + active + '''    return update ? 0xda7abu : 0xd985bu;
}

std::uint32_t canonical_site(std::uint32_t actual) {
'''
    for start, end, shift, *_ in reference.RANGES:
        shift = 0 if start in EXTERNAL else shift
        run += (f'    if (actual >= 0x{start:x}u && actual < 0x{end:x}u) '
                f'return actual - 0x{shift:x}u;\n')
    run += '    throw std::runtime_error("Unmapped original damage aftermath instruction");\n}\n\n'
    providers, _ = provider_sections(source, support, vehicle)
    return COMPARE_PREFIX.replace('@OBSERVATIONS@', observed).replace('@PROVIDERS@', providers) + run + COMPARE_TAIL


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = SOURCES + ((impact.SPECIALIZER, 'tools/native_frame_misc_replacements.py') if args.production else ())
    pins = {path: contact.sha((contact.ROOT / path).read_bytes()) for path in sources}
    checked = (contact.ROOT / binding.UNIT).read_text()
    candidate = binding.install_reporting_aftermath(checked)
    assert (candidate == checked) == args.production
    assert binding.strip(candidate) == binding.strip(checked) and binding.install_reporting_aftermath(candidate) == candidate
    preimage = amount.canonical(candidate)
    assert preimage == amount.canonical(checked) and contact.sha(preimage.encode()) in amount.QUALIFIED_BASELINES
    cases = reference.capture_all(scratch)
    fixture = scratch / 'damage-aftermath.json'
    fixture.write_text(json.dumps(cases))
    compared, production = amount.selected_source(candidate, scratch) if args.production else (candidate, None)
    support, vehicle = ((contact.ROOT / path).read_text() for path in (SUPPORT, VEHICLE))
    driver = scratch / 'compare-damage-aftermath.cpp'
    driver.write_text(driver_source(compared, support, vehicle))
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
    prefix, remainder = owner.split(binding.REPORTING_AFTERMATH, 1)
    archive, downstream = remainder.split(binding.REFERENCE_END, 1)
    downstream = binding.original_report_dispatch(downstream)
    digest = lambda value: contact.sha(value.encode())
    report = dict(passed=True, original_ranges=reference.RANGES, compilers=compilers, commands=commands, source_pins=pins,
                  candidate_sha256=digest(candidate), canonical_baseline_sha256=digest(preimage),
                  amount_owner_sha256=digest(amount.binding.owner(compared)[0]),
                  active_prefix_sha256=digest(prefix), archived_aftermath_sha256=digest(archive),
                  downstream_sha256=digest(downstream), provider_sha256=provider_sections(compared, support, vehicle)[1],
                  production=production, reference_cpu='hardware Linux IA-32', retained_large_artifacts=[],
                  native_stack_probe_without_instruction_observer=True, scratch=str(scratch),
                  cases=[{key: value for key, value in row.items() if key != 'banks'} for row in cases])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
