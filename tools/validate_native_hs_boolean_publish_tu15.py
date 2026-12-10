#!/usr/bin/env python3
"""Qualify the native Boolean 211DA0 sink and the wholly native save evaluator."""

import argparse
import copy
import json
import os
import re
from pathlib import Path

from validate_native_hs_save_evaluator_tu15 import (
    BANK, CONTINUATION, DESCRIPTOR, EVALUATOR, NEW_DEFAULT, NEW_PIN, OBSERVER, PREDICATE_RETURN,
    PREVIOUS, ROOT, SINK, SYNTAX, THREAD_BINDING, THREAD_POOL, Xbe, capture, cases, comparisons,
    digest, packet, physical, prepare, run,
)

SOURCE = ROOT / 'src/campaign/scripting/native_campaign_hs_boolean_publish_tu15.cpp'
CHECKER = ROOT / 'tests/native_campaign_hs_save_evaluator_tu15_tests.cpp'


def put(row, bank_address, address, value, width=4):
    bank = next(bank for bank in row['banks'] if bank['address'] == bank_address)
    data = bytearray.fromhex(bank['before'])
    offset = address - bank_address
    assert 0 <= offset <= len(data) - width
    data[offset:offset + width] = value.to_bytes(width, 'little')
    bank['before'] = data.hex()


def alias_inputs(inputs):
    for serial, seed_name in enumerate(('timer_22cb90_empty', 'records_parent_no_players'), start=len(inputs)):
        row = copy.deepcopy(next(row for row in inputs if row['name'] == seed_name))
        put(row, BANK, PREVIOUS + 8, THREAD_BINDING)
        row.update(id=serial, name=f'{seed_name}_output_aliases_thread_binding', output=THREAD_BINDING)
        inputs.append(row)


def boundaries(joined):
    rows = []
    start = next(row for row in joined if row['name'] == 'records_parent_no_players')
    node = SYNTAX + (start['id'] % 5) * 20
    for name, stop, last_site, source, destination, is_script in (
            ('boolean_to_void', 0x211e0c, 0x211e0a, 5, 4, False),
            ('void_to_boolean', 0x211e0c, 0x211e0a, 4, 5, False),
            ('same_type_void', 0x211e50, 0x211e0a, 4, 4, False),
            ('scenario_definition', 0x211ded, 0x211ddf, 5, 5, True),
            ('row_pointer_alias_fault', 0x2b392c, 0x211e63, 5, 5, False)):
        row = copy.deepcopy(start)
        for bank in row['banks']:
            bank['before'] = bank.pop('after')
        row.update(id=len(rows), name=name, entry=SINK, gameplay_entry=SINK, return_pc=stop,
            gp=start['boundary_gp'], before_fp=start['after_fp'], initial_xmm=start['returned_xmm'],
            eflags=start['returned_eflags'], last_site=last_site)
        if name == 'row_pointer_alias_fault':
            put(row, BANK, PREVIOUS + 8, THREAD_POOL + 0x44)
            row['actual_read_fault'] = True
        else:
            put(row, DESCRIPTOR, DESCRIPTOR, source, 2)
            put(row, BANK, node + 4, destination, 2)
            put(row, BANK, node + 6, 10 if is_script else 8, 2)
        rows.append(row)
    return rows


def compare_boundaries(rows):
    result = []
    for row in rows:
        fault = row.get('actual_read_fault', False)
        assert row['completed'] != fault, row['name']
        sites = [store['instruction'] for store in row['writes']]
        assert sites == [0x211da6, 0x211db5] + ([0x211e5e] if fault else []), row['name']
        if fault:
            assert row['boundary']['instruction'] == row['last_site']
            assert row['boundary']['address'] == (row['thread_datum'] & 0xffff) * 0x418 + 0x11
        mask = 0xfffeffff if fault else 0xffffffef if row['name'] == 'scenario_definition' else 0xffffffff
        result.append(dict(name=row['name'], stores=row['writes'], before=dict(gp=row['gp'], fp=row['before_fp'],
            eflags=row['eflags'], xmm=row['initial_xmm'], live_x87=row['live_x87']), after=packet(row),
            banks=row['banks'], last_site=row['last_site'], flags_mask=mask))
    return result


def comparator(scratch):
    source = CHECKER.read_text().replace('#include "halo2/native_campaign_hs_save_evaluator_tu15.hpp"',
        '#include "halo2/native_campaign_hs_save_evaluator_tu15.hpp"\n'
        '#include "halo2/native_campaign_hs_boolean_publish_tu15.hpp"')
    start = source.index('// Run the unmodified original 211DA0')
    end = source.index('} // namespace', start)
    source = source[:start] + '''void compare_boundary(const Json &row) {
    const auto check = [&](bool condition, std::string_view aspect) {
        expect(condition, row.at("name").get<std::string>() + " differs in " + std::string(aspect));
    };
    Memory memory;
    for (const auto &bank : row.at("banks"))
        memory.banks.emplace(bank.at("address"), decode(bank.at("before")));
    const auto &before = row.at("before");
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = before.at("gp");
    abi.xmm = before.at("xmm");
    abi.eflags = before.at("eflags");
    load_control_state(abi, before.at("fp"));
    for (const auto &live : before.at("live_x87")) {
        const auto value = decode(live);
        std::memcpy(&abi.x87.at(abi.x87_depth++), value.data(), value.size());
    }
    std::uint32_t last_site{};
    SourcePhysicsWorldRuntimeServices services;
    services.instruction = [&](std::uint32_t pc) { last_site = pc; };
    std::vector<SourcePhysicsContactRecordStore> stores;
    const auto observe = [&](const auto &store) { stores.push_back(store); };
    bool stopped{};
    try {
        native_campaign_hs_boolean_publish_tu15(memory, abi, services, observe);
    } catch (const std::runtime_error &) {
        stopped = true;
    }
    check(stopped && last_site == row.at("last_site"), "refusal or fault boundary");
    check(same_packet(abi, row.at("after"), row.at("flags_mask")), "boundary ABI");
    for (const auto &bank : row.at("banks"))
        check(memory.banks.at(bank.at("address")) == decode(bank.at("after")), "boundary banks");
    const auto &expected = row.at("stores");
    check(stores.size() == expected.size(), "boundary store count");
    for (std::size_t n = 0; n < stores.size(); ++n)
        check(stores[n] == report_store(expected[n]), "ordered boundary store");
}
''' + source[end:]
    source = source.replace('const auto rows = Json::parse(input);',
        'const auto fixture = Json::parse(input);\n    const auto &rows = fixture.at("composed");')
    source = source.replace('original_sink(memory, child, record, scratch, row.at("id"));',
        'native_campaign_hs_boolean_publish_tu15(retained, child, services, record);')
    source = source.replace('    std::cout << rows.size()',
        '    for (const auto &row : fixture.at("boundaries"))\n        compare_boundary(row);\n    std::cout << rows.size()')
    source = source.replace('native evaluator returns matched with the composed native predicate and physical HS sink',
        'fully native evaluator returns and 5 raw sink boundary comparisons passed')
    assert 'original_sink(' not in source
    path = scratch / 'boolean-publish-comparator.cpp'
    path.write_text(source)
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    owners = prepare(image, scratch)
    inputs = cases(image)
    alias_inputs(inputs)
    rows = capture(scratch, inputs, CONTINUATION, 'whole-evaluator')
    starts = capture(scratch, inputs, EVALUATOR, 'dispatch-call')
    predicate = capture(scratch, inputs, PREDICATE_RETURN, 'predicate-return')
    sink = capture(scratch, inputs, SINK, 'sink-call')
    refused = physical(scratch, boundaries(sink), 'sink-boundaries')
    fixture = scratch / 'native-boolean-publish.json'
    fixture.write_text(json.dumps(dict(composed=comparisons(image, rows, starts, predicate, sink),
        boundaries=compare_boundaries(refused))))

    cmake = ROOT / 'cmake/CampaignNativeAiSaveSafety.cmake'
    sources = [ROOT / path for path in re.findall(r'src/campaign/ai/\S+\.cpp', cmake.read_text())]
    sources += [SOURCE, *(ROOT / path for path in (
        'src/campaign/scripting/native_campaign_hs_save_evaluator_tu15.cpp',
        'src/core/native_tu15_data_array_iteration.cpp',
        'src/gameplay/weapons/native_weapon_effect_dispatch_tu15.cpp',
        'src/campaign/ai/native_campaign_object_world_point_tu15.cpp',
        'src/campaign/ai/native_campaign_ai_perception_policy_tu15.cpp',
        'src/campaign/ai/native_campaign_ai_perception_refs_tu15.cpp',
    ))]
    checker = comparator(scratch)
    proof = [*sources, cmake, CHECKER, OBSERVER, Path(__file__).resolve(),
        ROOT / 'tools/validate_native_hs_save_evaluator_tu15.py',
        ROOT / 'include/halo2/native_campaign_hs_boolean_publish_tu15.hpp',
        ROOT / 'include/halo2/native_campaign_hs_save_evaluator_tu15.hpp',
        ROOT / 'src/physics/runtime/physics_contact_runtime_internal.hpp']
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    results = {}
    for profile, options in (('optimized', ['-O2']),
            ('sanitizers', ['-O1', '-fsanitize=address,undefined', '-fno-sanitize=vptr', '-fno-omit-frame-pointer'])):
        executable = scratch / f'native-{profile}'
        run(['c++', '-std=c++20', *options, '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
            '-fno-fast-math', '-ffp-contract=off', '-frounding-math', '-I', ROOT / 'include', '-I', ROOT / 'src',
            checker, *sources, '-o', executable])
        results[profile] = run([executable, fixture, scratch])
        print(results[profile], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    visited = set().union(*(set(row['executed_sites']) for row in rows))
    report = dict(passed=True, original_image_sha256=NEW_PIN, physical_complete_returns=len(rows),
        true_returns=sum(row['expected'] for row in rows), false_returns=sum(not row['expected'] for row in rows),
        raw_admission_or_fault_boundaries=len(refused),
        original_complete_sink_sites=[len(visited.intersection(owners[SINK])), len(owners[SINK])],
        match='raw GP, defined flags, FP/SIMD, retained and stack bytes, ordered stores',
        native_predicate=True, native_evaluator=True, native_boolean_sink=True, native_coercion=False,
        original_execution_only_in_offline_reference=True, production_binding=False,
        sanitizer_vptr_instrumented=False, source_hashes=pins, native_results=results,
        owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
