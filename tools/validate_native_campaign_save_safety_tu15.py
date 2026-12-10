#!/usr/bin/env python3
"""Compare the composed 22CB90 predicate from original entry to return."""

import argparse
import copy
import json
import os
import re
import struct
from pathlib import Path

from validate_native_campaign_ai_save_actor_tu15 import (
    DIAGNOSTIC, NEW_DEFAULT, NEW_PIN, OBSERVER, PARENT, ROOT, TIMER_DATA, Xbe,
    cases as actor_cases, digest, physical, run,
)
from validate_native_campaign_save_biped_motion_tu15 import cases as motion_cases
from validate_native_campaign_save_biped_records_tu15 import cases as record_cases, reference as record_reference
from validate_native_campaign_save_effect_tu15 import BANK, authored_radii, cases as effect_cases, reference as effect_reference
from validate_native_campaign_save_item_tu15 import item_cases
from validate_native_campaign_save_player_ready_tu15 import inputs as ready_cases, reference as ready_reference
from validate_native_campaign_save_projectile_tu15 import cases as projectile_cases
from validate_native_campaign_save_state_flags_tu15 import inputs as flag_cases
from validate_native_campaign_save_unit_state_tu15 import cases as unit_cases


def reference(image, scratch):
    record_reference(image, scratch)
    metadata = scratch / 'metadata.json'
    layout = json.loads(metadata.read_text())
    sites = {row['instruction']: row for row in layout['sites']}
    for name, build in (('effects', effect_reference), ('ready', ready_reference)):
        directory = scratch / name
        directory.mkdir()
        build(image, directory)
        for row in json.loads((directory / metadata.name).read_text())['sites']:
            sites.setdefault(row['instruction'], row)
    layout['sites'] = list(sites.values())
    layout['required_owners'] = {}
    metadata.write_text(json.dumps(layout))

    link, assembly = scratch / 'link.ld', scratch / 'original.s'
    section = '.save_effect_inputs'
    source = link.read_text()
    assert f'0x{BANK:x}:' not in source
    link.write_text(source.rstrip()[:-1] + f' {section} 0x{BANK:x}:{{*({section})}} }}\n')
    with assembly.open('a') as output:
        output.write(f'.section {section},"aw"\n.space 65536\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', link, scratch / 'original.o', '-o', scratch / 'reference'])


def cases():
    result = []

    def add(rows, category, keep):
        for row in rows:
            if row['entry'] != PARENT or not keep(row):
                continue
            case = copy.deepcopy(row)
            case.update(id=len(result), name=f'{category}_{case["name"]}')
            result.append(case)

    timer = copy.deepcopy(next(row for row in actor_cases() if row['name'] == '22cb90_empty'))
    next(bank for bank in timer['banks'] if bank['address'] == TIMER_DATA)['before'] = struct.pack('<I', 100).hex()
    add([timer], 'timer', lambda row: True)
    add(actor_cases(), 'actor', lambda row: row['expected_actor'] != 0xffffffff)
    add(projectile_cases(), 'projectile', lambda row: row['expected_projectile'] is not None)
    add(item_cases(), 'item', lambda row: row['expected'] is not None)
    add(effect_cases(authored_radii()['effects'], deep_stack=True), 'effect', lambda row: row['expected'])
    add(unit_cases(), 'unit', lambda row: row['expected'] is not None)
    add(ready_cases(), 'ready', lambda row: row['expected'] is not None)
    add(flag_cases(), 'flags', lambda row: row['veto'])
    add(motion_cases(), 'motion', lambda row: row['expected'] is not None or row['prefix_veto'] == 'player_unit')
    add(record_cases(), 'records', lambda row: not row['prefix_veto'])
    return result


def comparisons(rows, image):
    def bank(address):
        contents = image.read(address, 4096).hex()
        return dict(address=address, before=contents, after=contents)

    checks = []
    for row in rows:
        assert row['completed'], (row['name'], row['boundary'])
        safe = row['boundary_gp'][0] & 255
        assert safe in (0, 1), row['name']
        diagnostic = [store for store in row['writes'] if store['address'] == DIAGNOSTIC]
        assert diagnostic[0]['instruction'] == 0x22cb93 and diagnostic[0]['written'] == 'ffffffff'
        assert (safe == 0 or len(diagnostic) == 1), row['name']
        checks.append(dict(name=row['name'], veto=not safe, stores=row['writes'],
            calls=[store['instruction'] for store in row['writes'] if store['instruction'] in (0x1d2744, 0x17a8ba)],
            before=dict(gp=row['gp'], fp=row['before_fp'], eflags=row['eflags'], live_x87=row['live_x87'],
                xmm=[[0x6b000000 + row['id'] * 37 + lane * 4 + word for word in range(4)] for lane in range(8)]),
            expected_gp=row['boundary_gp'], expected_fp=row['after_fp'], expected_eflags=row['returned_eflags'],
            expected_xmm=row['returned_xmm'],
            banks=row['banks'] + [bank(0x450000), bank(0x46a000)]))
    assert all(row['veto'] for row in checks if not row['name'].startswith('records_'))
    assert any(not row['veto'] for row in checks)
    return checks


def comparator(checker, scratch):
    text = checker.read_text().replace('native_campaign_save_projectile_tu15.hpp',
        'native_campaign_ai_save_safety_tu15.hpp"\n#include "halo2/native_weapon_effect_dispatch_tu15.hpp')
    start = text.index('        const bool direct =')
    end = text.index('        check(abi.gp', start)
    text = text[:start] + '''        SourcePhysicsWorldRuntimeServices services;
        std::vector<std::uint32_t> calls;
        services.required_owner = [&](auto &retained, const auto &call, auto &child, const auto &record) {
            calls.push_back(call.instruction);
            check(!call.tail, "ordinary child call");
            if (call.instruction == 0x1d2744u && call.target == 0xbbe00u) {
                check(native_weapon_effect_origin_tu15_bridge(retained, child, services, record, false),
                    "native actor world-point owner");
            } else {
                check(call.instruction == 0x17a8bau && call.target == 0x17dce0u, "native location iterator owner");
                native_weapon_effect_iterator_tu15_run(retained, child.gp, child.eflags, services, record);
            }
        };
        const bool safe = native_campaign_ai_save_safety_tu15(memory, abi, controls, services, observe);
        check(safe == !row.at("veto").get<bool>() && unsigned(safe) == (abi.gp[0] & 255u), "safe result");
        check(calls == row.at("calls").get<decltype(calls)>(), "native required-owner order");
''' + text[end:]
    text = text.replace('const auto flags = direct ? ~0u : ~0x10u;', 'const auto flags = ~0x10u;')
    text = text.replace('projectile provider/parent comparisons', 'complete campaign save-safety comparisons')
    output = scratch / 'save-safety-comparator.cpp'
    output.write_text(text)
    return output


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--reference-only', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    cmake = ROOT / 'cmake/CampaignNativeAiSaveSafety.cmake'
    target_sources = cmake.read_text().split('add_library(halo2_native_campaign_save_safety_tu15', 1)[0]
    sources = [ROOT / path for path in re.findall(r'src/campaign/ai/\S+\.cpp', target_sources)]
    sources += [ROOT / path for path in (
        'src/core/native_tu15_data_array_iteration.cpp',
        'src/gameplay/weapons/native_weapon_effect_dispatch_tu15.cpp',
    )]
    checker = ROOT / 'tests/native_campaign_save_projectile_tu15_tests.cpp'
    headers = {path.stem for path in sources if path.parent.name == 'ai'}
    headers.remove('native_campaign_ai_save_actor_frame_tu15')
    headers.add('native_campaign_ai_save_actor_tu15')
    fixture_sources = ('ai_save_timer', 'ai_save_actor', 'save_biped_motion', 'save_biped_records',
        'save_effect', 'save_item', 'save_player_ready', 'save_player_unit', 'save_projectile',
        'save_state_flags', 'save_unit_state')
    proof = sources + [cmake, checker, OBSERVER, Path(__file__).resolve(),
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'src/gameplay/weapons/native_weapon_effect_origin_tu15_internal.hpp',
        ROOT / 'src/gameplay/weapons/native_weapon_effect_location_iterator_kernel_tu15_internal.hpp',
        *[ROOT / 'include/halo2' / (name + '.hpp') for name in sorted(headers)],
        *[ROOT / 'tools' / f'validate_native_campaign_{name}_tu15.py' for name in fixture_sources]]
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    reference(image, scratch)
    rows = physical(scratch, cases(), 'full-original-save-safety')
    checks = comparisons(rows, image)
    fixture = scratch / 'complete-save-safety.json'
    fixture.write_text(json.dumps(checks))
    driver = comparator(checker, scratch)
    results = {}
    if not args.reference_only:
        for compiler in ('g++', 'clang++'):
            binary = scratch / compiler
            run([compiler, '-std=c++20', '-O2', '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
                '-fno-fast-math', '-ffp-contract=off', '-frounding-math', '-I', ROOT / 'include', '-I', ROOT / 'src',
                driver, *sources, '-o', binary])
            results[compiler] = run([binary, fixture])
            print(results[compiler], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(original_image_sha256=NEW_PIN, original_returns=len(checks), passed=bool(results),
        safe_returns=sum(not row['veto'] for row in checks), ordered_stores=sum(len(row['stores']) for row in checks),
        guard_counts={str(hex(pc)): sum(pc in row['executed_sites'] for row in rows) for pc in (
            0x22cc70, 0x1d2580, 0xff9a0, 0xfbfc0, 0x17a760, 0xce650, 0x150a60, 0x1509d0,
            0x22cc28, 0xf9fc0, 0xfa200)}, native_results=results, source_hashes=pins,
        production_binding=False, owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
