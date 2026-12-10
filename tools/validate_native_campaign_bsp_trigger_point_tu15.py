#!/usr/bin/env python3
"""Compare exact BSP trigger-point owners using stock campaign volumes."""

import argparse
import copy
import json
import os
import struct
from pathlib import Path

from audit_rendering import Cache
import validate_native_campaign_bsp_object_continuations_tu15 as continuation
from validate_native_campaign_map_player_creation_tu15 import (
    GAME, NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, Xbe, abi, digest, physical, run, words,
)

base = continuation.base
ENTRY, CALL, RETURN = 0x11eba0, 0xd796b, 0xd7970
VOLUMES, LITERAL = base.RECORDS + 0x4000, 0x46a0d0
MAPS = (
    ('01b_spacestation', '5f79832ce3ae8035e547c5c673008802a4971fbf60551755fcc0553482843ae0',
        ((0x20000, 3, 0), (0x20000, 1, 0), (0x30000, 5, 0)), ((2, 3), (2, 1), (2, 5))),
    ('04a_gasgiant', '9cb7a3da993bf1314dd9b61874ea2c18636b8114f56253263d35e729a170118e',
        ((0x30000, 102, 0), (0x30000, 103, 0), (0x30000, 101, 0)), ((3, 102), (3, 103), (3, 101))),
)
PINS = {
    ENTRY: '50b736f92254bcd0a3cb1af4ce4c4aad14a0b3978658090a3891cce5a5391f12',
    0x11eab0: '42bb28419bba7a577b27494f6c51472be69756fdcfdd79dac7bfddd1a6e7187f',
    0x144bf0: '70cf324ebfbc402707aea406b727572e20f05ce229f897701a817af46691878a',
}


def reference(image, scratch):
    assert image.read(LITERAL, 4) == words(0x3f800000)
    base.foundation.PINS.update(PINS)
    continuation.reference(image, scratch)
    sections = (('.trigger_rows', VOLUMES, 0x3000), ('.basis_scale', LITERAL, 4))
    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    link = linker.read_text().rstrip()[:-1]
    with assembly.open('a') as output:
        for section, address, length in sections:
            assert f'0x{address:x}:' not in link
            link += f' {section} 0x{address:x}:{{*({section})}}'
            output.write(f'.section {section},"aw"\n.space 0x{length:x}\n')
    linker.write_text(link + '}\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])


def authored_rows(name, pin, expected_pairs):
    path = ROOT / f'assets/disc/maps/{name}.map'
    assert digest(path) == pin
    mapfile = Cache(path)
    try:
        _, scenario = mapfile.tag(mapfile.scenario, 'scnr')

        def block(field, stride):
            count, pointer = struct.unpack_from('<II', mapfile.data, scenario + field)
            first = mapfile.pointer(pointer, mapfile.magic, count * stride)
            return count, mapfile.data[first:first + count * stride]

        count, rows = block(0x108, 0x44)
        pair_count, pairs = block(0x380, 8)
        assert tuple(struct.iter_unpack('<IhH', pairs)) == expected_pairs
        assert all(struct.unpack_from('<H', rows, 4 + 0x44 * row)[0] == 0xffff for _, row, _ in expected_pairs)
        return count, rows, pair_count, pairs, mapfile.u32(scenario + 0x210)
    finally:
        mapfile.close()


def point_at(row, local):
    fx, fy, fz, ux, uy, uz, px, py, pz, ex, ey, ez = struct.unpack_from('<12f', row, 0xc)
    left = (uy * fz - uz * fy, uz * fx - ux * fz, ux * fy - uy * fx)
    a, b, c = (local[n] * (ex, ey, ez)[n] for n in range(3))
    return (px + fx * a + left[0] * b + ux * c, py + fy * a + left[1] * b + uy * c,
        pz + fz * a + left[2] * b + uz * c)


def inputs(image):
    seed = next(row for row in continuation.inputs(image) if row['name'] == 'resident_bsp_matches')
    cases = (
        ('interior', (0.5, 0.5, 0.5), None),
        ('origin_open', (0, 0, 0), None),
        ('behind_first_axis', (-0.25, 0.5, 0.5), None),
        ('behind_second_axis', (0.5, -0.25, 0.5), None),
        ('behind_third_axis', (0.5, 0.5, -0.25), None),
        ('beyond_first_axis', (1.25, 0.5, 0.5), None),
        ('beyond_second_axis', (0.5, 1.25, 0.5), None),
        ('beyond_third_axis', (0.5, 0.5, 1.25), None),
        ('near_open_first_face', (1e-4, 0.5, 0.5), None),
        ('near_closed_first_face', (1.01, 0.5, 0.5), None),
        ('unordered_point', (0.5, 0.5, 0.5), 0x7fc0a327),
        ('signaling_point', (0.5, 0.5, 0.5), 0x7f801d21),
        ('infinite_point', (0.5, 0.5, 0.5), 0x7f800000),
    )
    serial = 0
    for map_name, pin, expected_pairs, triggers in MAPS:
        count, rows, pair_count, pairs, bsp_count = authored_rows(map_name, pin, expected_pairs)
        for old, volume in triggers:
            geometry = rows[volume * 0x44:(volume + 1) * 0x44]
            for name, local, extra in cases:
                template = copy.deepcopy(seed)
                banks = {entry['address']: bytearray.fromhex(entry['before']) for entry in template['banks']}
                scenario = banks[base.SCENARIO]
                struct.pack_into('<II', scenario, 0x108, count, VOLUMES)
                struct.pack_into('<I', scenario, 0x210, bsp_count)
                struct.pack_into('<II', scenario, 0x380, pair_count, continuation.PAIRS)
                banks[base.BODIES][0xae] = old
                struct.pack_into('<h', banks[GAME], 2, old)
                struct.pack_into('<h', banks[base.STATE], 0, old)
                struct.pack_into('<h', banks[0x474c24], 0, old)
                struct.pack_into('<3f', banks[base.BODIES], 0x30, *point_at(geometry, local))
                if extra is not None:
                    struct.pack_into('<I', banks[base.BODIES], 0x30, extra)
                banks.update({continuation.PAIRS: pairs, VOLUMES: rows, LITERAL: words(0x3f800000)})
                fp = [0x027f | ((serial % 4) << 10), serial % 64, 0x1f80 | ((serial % 4) << 13) | serial % 64]
                yield dict(template, id=serial, name=f'{map_name}_trigger_{volume}_{name}', volume=volume, return_pc=base.RET,
                    before_fp=fp, banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())])
                serial += 1


def comparisons(image, scratch):
    fixtures = list(inputs(image))
    entries = physical(scratch, [dict(row, return_pc=ENTRY) for row in copy.deepcopy(fixtures)], 'real-authored-d796b-entry')
    ends = physical(scratch, [dict(row, return_pc=RETURN) for row in copy.deepcopy(fixtures)], 'complete-original-trigger-owner')
    rows = []
    for first, end in zip(entries, ends):
        assert first['completed'] and end['completed'] and CALL in first['executed_sites']
        assert all(pc in end['executed_sites'] for pc in (0x11ebb0, 0x11eb83, 0x144bf0, 0x11ecdd))
        begins = {bank['address']: bank['after'] for bank in first['banks']}
        rows.append(dict(name=end['name'], source_volume=first['boundary_gp'][0],
            start=abi(first), end=abi(end), inside=bool(end['boundary_gp'][0] & 0xff),
            stores=end['writes'][len(first['writes']):],
            banks=[dict(bank, before=begins[bank['address']]) for bank in end['banks']]))
    assert {row['inside'] for row in rows} == {True, False}
    whole_initial = {row['id']: row for row in physical(scratch, [dict(row, return_pc=base.ENTRY)
        for row in copy.deepcopy(fixtures)], 'genuine-composed-bsp-entry')}
    whole = []
    visited_triggers = set()
    for row in physical(scratch, fixtures, 'complete-original-bsp-with-stock-triggers'):
        first = whole_initial[row['id']]
        assert first['completed'] and row['completed'] and CALL in row['executed_sites']
        begins = {bank['address']: bank['after'] for bank in first['banks']}
        end_state = next(bytes.fromhex(bank['after']) for bank in row['banks'] if bank['address'] == base.STATE)
        assert end_state[:2] == b'\x00\x00'
        stores = row['writes'][len(first['writes']):]
        visited_triggers.update((event['address'] - VOLUMES - 4) // 0x44 for event in row['reads']
            if event['instruction'] == 0x11eac2)
        whole.append(dict(name=row['name'], start=abi(first), end=abi(row), boundary=0,
            trigger_calls=sum(store['instruction'] == CALL for store in stores), stores=stores,
            banks=[dict(bank, before=begins[bank['address']]) for bank in row['banks']]))
    assert {row['source_volume'] for row in rows} == {3, 102}
    assert visited_triggers == {1, 3, 5, 101, 102, 103}, sorted(visited_triggers)
    assert any(row['trigger_calls'] > 1 for row in whole)
    return rows, whole


DRIVER = continuation.DRIVER.replace(
    '#include "campaign/native_campaign_bsp_object_retirement_tu15.hpp"',
    '#include "campaign/native_campaign_bsp_object_retirement_tu15.hpp"\n'
    '#include "campaign/native_campaign_bsp_trigger_point_tu15.hpp"',
).replace(
    '            throw Child{call.target};',
    '''            if (native_campaign_bsp_trigger_point_tu15::try_run(owner, call, abi, *abi.floating_point, services, observer))
                return;
            throw Child{call.target};''',
).replace(
    'try { native_campaign_bsp_pre_switch_objects_tu15::run(memory, state, *state.floating_point, services, observe); }',
    '''try {
            if (row.contains("source_volume")) {
                using namespace native_campaign_bsp_trigger_point_tu15;
                const SourcePhysicsContactRuntimeCall call{call_site, entry, false};
                if (row == rows.front()) {
                    const auto original = memory.banks;
                    const auto row_address = 0x100c000u + state.gp[0] * trigger_stride;
                    w(memory, {}, 0, row_address + 4u, 2u, 158u);
                    memory.banks.emplace(names, std::vector<std::byte>(4));
                    memory.banks.emplace(0x100f000u, std::vector<std::byte>(0x280 * 4));
                    w(memory, {}, 0, names, 4u, 0x100f000u);
                    w(memory, {}, 0, 0x100f000u + 158u * 4u, 4u, 0x91810000u);
                    const auto named = memory.banks;
                    check(!try_run(memory, call, state, *state.floating_point, services, observe), "named trigger admitted");
                    check(memory.banks == named && stores.empty(), "declined trigger wrote memory");
                    compare(state, row.at("start"));
                    memory.banks = original;
                }
                check(try_run(memory, call, state, *state.floating_point, services, observe), "stock point declined");
            } else {
                native_campaign_bsp_pre_switch_objects_tu15::run(memory, state, *state.floating_point, services, observe);
            }
        }''',
).replace(
    'boundary == row.at("boundary")',
    'boundary == row.value("boundary", 0u)',
).replace('row.at("boundary").dump()', 'std::to_string(row.value("boundary", 0u))').replace(
    'BSP membership and retirement comparisons', 'BSP trigger-point comparisons')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    proof = (Path(__file__).resolve(), OBSERVER, continuation.REUSE, Path(continuation.__file__).resolve(),
        Path(continuation.queries.__file__).resolve(), Path(base.__file__).resolve(),
        Path(base.foundation.__file__).resolve(), Path(base.foundation.participants.__file__).resolve(), *(ROOT / source for source in (
            'src/campaign/native_campaign_bsp_trigger_point_tu15.hpp',
            'src/campaign/native_campaign_bsp_object_membership_tu15.hpp',
            'src/campaign/native_campaign_bsp_object_retirement_tu15.hpp',
            'src/campaign/native_campaign_bsp_pre_switch_object_queries_tu15.hpp',
            'src/campaign/native_campaign_bsp_pre_switch_objects_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
            'src/physics/runtime/native_tu15_basis_matrix.hpp',
            'src/physics/runtime/native_tu15_basis_matrix_systems.hpp',
            'src/physics/runtime/native_tu15_aim_clusters_systems.hpp',
            'src/physics/runtime/native_tu15_object_scan.hpp',
            'src/gameplay/objects/native_tu15_object_body_raw_frame.hpp',
            'include/halo2/native_tu15_object_scan_kernel.hpp',
            'include/halo2/native_tu15_object_body_kernel.hpp', 'tools/audit_rendering.py',
            'tools/validate_native_campaign_ai_save_timer_tu15.py', 'tools/validate_native_campaign_save_pending_tu15.py')))
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    reference(image, scratch)
    rows, whole = comparisons(image, scratch)
    data, driver = scratch / 'bsp-trigger-point.json', scratch / 'bsp-trigger-point.cpp'
    data.write_text(json.dumps(rows + whole))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        executable = scratch / f'bsp-trigger-point-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, continuation.REUSE, '-o', executable])
        results[label] = run([executable, data])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_caller=hex(CALL), original_return=hex(RETURN),
        original_owners={hex(k): v for k, v in (base.PINS | continuation.queries.PINS | continuation.PINS | PINS).items()},
        stock_maps=[dict(path=f'assets/disc/maps/{name}.map', sha256=pin, visited_trigger_ordinals=[volume for _, volume in triggers])
            for name, pin, _, triggers in MAPS],
        complete_point_returns=len(rows), inside=sum(row['inside'] for row in rows), complete_bsp_callback_returns=len(whole),
        bsp_trigger_calls=sum(row['trigger_calls'] for row in whole),
        ordered_stores=sum(len(row['stores']) for row in rows + whole), source_hashes=pins, native_results=results,
        owned_scratch=str(scratch), retained_large_artifacts=[], world_source_edited=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
