#!/usr/bin/env python3
"""Compare the campaign AI-order dispatcher and real child ABI on unchanged i386."""

import argparse
import copy
import json
import os
import struct
from pathlib import Path

from audit_rendering import Cache
import validate_native_campaign_map_player_creation_tu15 as foundation
from validate_native_campaign_map_player_creation_tu15 import (
    INPUTS, NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, Xbe, abi, digest, physical, run, words,
)

CALLER, CALL, ENTRY, RETURN = 0x2af999, 0x2af99f, 0x27f9c0, 0x2af9a4
GROUPS, SQUADS, ORDERS, SCRIPTS = 0x1010000, 0x1012000, 0x1018000, 0x1026000
GROUP_POOL, SQUAD_POOL, CLOCK, EVALUATED, SCENARIO = (
    INPUTS + offset for offset in (0x80, 0x180, 0x300, 0x380, 0x600))
PINS = {
    CALLER: '1872de4bdba3cf77fc3c84e6bb368adec62311141f359c3fd5aebde7c16fffd6',
    ENTRY: 'fe7386de4ea5f5a431678cb74a8d020c7eb1246e8a05436d8e9ff333e467d094',
    0x20b3e0: '2ee518ca00911ad07b81448b0d2e67f457bbe9da1c15ca9d8af20c9fdd5ee4d3',
    0x20b0f0: '5490e67993ccbf90bf6ba3c0bc70bdf91d7af05e9866592f85979b9c933458ac',
    0x29b450: 'd26f676fb509fda4929f28d7c2c336687ab3d58fb514896090a699939678edab',
}
MAPS = {
    '01b_spacestation': '5f79832ce3ae8035e547c5c673008802a4971fbf60551755fcc0553482843ae0',
    '03a_oldmombasa': '7ea355ef79f13be83fe78546c0fd3b1009ef71c0dd2257b24996420d856f78f4',
    '03b_newmombasa': 'd04e3445bafffd621b279482c23d21d91b37db098af0e1b977a04ce0f65ecfa7',
}


def reference(image, scratch):
    foundation.PINS.update(PINS)
    foundation.reference(image, scratch)
    sections = (('.ai_order_globals', 0x52b000, 0x1000), ('.script_order_globals', 0x50e000, 0x1000),
        ('.scenario_pointer', 0x4ec000, 0x1000), ('.ai_order_inputs', GROUPS, 0x21000))
    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    link = linker.read_text().rstrip()[:-1]
    with assembly.open('a') as output:
        for segment, address, size in sections:
            assert f'0x{address:x}:' not in link
            link += f' {segment} 0x{address:x}:{{*({segment})}}'
            output.write(f'.section {segment},"aw"\n.space 0x{size:x}\n')
    linker.write_text(link + '}\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])


def map_rows(name):
    path = ROOT / f'assets/disc/maps/{name}.map'
    assert digest(path) == MAPS[name]
    cache = Cache(path)
    try:
        _, scnr = cache.tag(cache.scenario, 'scnr')
        order_ptrs = cache.block(scnr + 0x240, 0x7c)
        script_ptrs = cache.block(scnr + 0x1b8, 0x28)
        group_ptrs = cache.block(scnr + 0x158, 0x24)
        squad_ptrs = cache.block(scnr + 0x160, 0x74)
        authored = dict(
            groups=[(cache.string(p, 32), struct.unpack_from('<h', cache.data, p + 0x20)[0]) for p in group_ptrs],
            squads=[(cache.string(p, 32), struct.unpack_from('<h', cache.data, p + 0x26)[0]) for p in squad_ptrs],
            orders=[cache.string(p, 32) for p in order_ptrs],
            order_bytes=b''.join(cache.data[p:p + 0x7c] for p in order_ptrs),
            scripts=b''.join(cache.data[p:p + 0x28] for p in script_ptrs),
        )
        if name == '01b_spacestation':
            assert authored['groups'][:3] == [('1st_hum', -1), ('1st_hum_floor', 0), ('1st_hum_balcony', 0)]
            assert authored['orders'][0] == '1st_hum_halla'
            assert authored['squads'][0] == ('1st_hum_johnson', 2)
            assert struct.unpack_from('<h', authored['order_bytes'], 0x4c)[0] == -1
        return authored
    finally:
        cache.close()


def group_graph(authored):
    groups, squads = authored['groups'], authored['squads']
    raw_groups, raw_squads = bytearray(0x38 * len(groups)), bytearray(0x98 * len(squads))
    for index in range(len(groups)):
        struct.pack_into('<III', raw_groups, index * 0x38 + 4, 0xffffffff, 0xffffffff, 0xffffffff)
        struct.pack_into('<H', raw_groups, index * 0x38 + 0x14, 0xffff)
        raw_groups[index * 0x38 + 0x16] = 1
        struct.pack_into('<IHH', raw_groups, index * 0x38 + 0x18, 0x12345678, 0x7799, 0x86af)
        raw_groups[index * 0x38 + 0x23] = 1
    for index in range(len(squads)):
        struct.pack_into('<H', raw_squads, index * 0x98 + 0x2a, 0xffff)
        struct.pack_into('<H', raw_squads, index * 0x98 + 0x74, 0xffff)
    for index in range(len(groups)):
        children = [child for child, (_, parent) in enumerate(groups) if parent == index]
        members = [squad for squad, (_, parent) in enumerate(squads) if parent == index]
        if children:
            struct.pack_into('<I', raw_groups, index * 0x38 + 4, children[0])
            for first, next_group in zip(children, children[1:]):
                struct.pack_into('<I', raw_groups, first * 0x38 + 0xc, next_group)
        if members:
            struct.pack_into('<I', raw_groups, index * 0x38 + 8, members[0])
            for first, next_squad in zip(members, members[1:]):
                struct.pack_into('<H', raw_squads, first * 0x98 + 0x74, next_squad)
    return raw_groups, raw_squads


def inputs():
    sources = {name: map_rows(name) for name in MAPS}
    cases = (
        dict(name='cairo_first_hall', publications=[0, 1, 2]),
        dict(name='cairo_skips_inactive_balcony', dormant_group=2, active_squad=0, publications=[0, 1]),
        dict(name='cairo_active_johnson', active_squad=0, target=0x20b150, squad=0, publications=[0, 1, 2]),
        dict(name='cairo_reaches_second_balcony_squad', active_squad=2, target=0x20b150, squad=2, publications=[0, 1, 2]),
        dict(name='cairo_protected_squad', active_squad=0, protect_squad=0, publications=[0, 1, 2]),
        dict(name='cairo_protected_floor_group', protect_group=1, publications=[0, 2]),
        dict(name='cairo_unprotected_existing_floor_order', current_group=1, publications=[0, 1, 2]),
        dict(name='forced_root_overrides_protection', protect_group=0, publications=[0, 1, 2]),
        dict(name='group_flag_80000000', reference=0x95550000, publications=[0, 1, 2], tick=0xffffffff),
        dict(name='group_flag_c0000000', reference=0xdfff0000, publications=[0, 1, 2], tick=0),
        dict(name='negative_order_before_scenario', order=-1),
        dict(name='minimum_signed_order_before_scenario', order=-32768),
        dict(name='invalid_scenario_order', order=103),
        dict(name='negative_scenario_count', count=-1),
        dict(name='cairo_direct_johnson', reference=0x21230000, target=0x20b150, squad=0, force=1),
        dict(name='cairo_direct_floor_marine', reference=1, order=4, target=0x20b150, squad=1, force=1),
        dict(name='outskirts_scripted_order', map='03a_oldmombasa', order=181, target=0x211690, script=174, expression=0xfa5a16e7, publications=[0]),
        dict(name='metropolis_script_blind', map='03b_newmombasa', order=20, target=0x211690, script=404, expression=0x9c4038cc, publications=[0]),
        dict(name='metropolis_script_unblind', map='03b_newmombasa', order=21, target=0x211690, script=405, expression=0x9c4f38db, publications=[0]),
    )
    for serial, case in enumerate(cases):
        asset = sources[case.get('map', '01b_spacestation')]
        groups, squads = group_graph(asset)
        orders = bytearray(asset['order_bytes'])
        count = case.get('count', len(asset['orders']))
        reference, order = case.get('reference', 0x40000000), case.get('order', 0)
        tick = case.get('tick', 335 + serial)
        if 'dormant_group' in case:
            groups[case['dormant_group'] * 0x38 + 0x23] = 0
        if 'active_squad' in case:
            squads[case['active_squad'] * 0x98 + 2] = 4
        if 'protect_group' in case:
            struct.pack_into('<H', groups, case['protect_group'] * 0x38 + 0x14, 1)
            orders[0x7c + 0x24] |= 1
        if 'current_group' in case:
            struct.pack_into('<H', groups, case['current_group'] * 0x38 + 0x14, 1)
        if 'protect_squad' in case:
            struct.pack_into('<H', squads, case['protect_squad'] * 0x98 + 0x2a, 1)
            orders[0x7c + 0x24] |= 1
        if 'script' in case:
            assert struct.unpack_from('<h', orders, order * 0x7c + 0x4c)[0] == case['script']
            assert struct.unpack_from('<I', asset['scripts'], case['script'] * 0x28 + 0x24)[0] == case['expression']
        scenario = bytearray(0x248)
        struct.pack_into('<I', scenario, 0x1bc, SCRIPTS)
        struct.pack_into('<iI', scenario, 0x240, count, ORDERS)
        stack = bytes((lane * 17 + serial * 41) & 255 for lane in range(0x250))
        banks = {SP - 0x200: stack, 0x4ecc20: words(SCENARIO), 0x52be7c: words(SQUAD_POOL, GROUP_POOL),
            0x51df54: words(CLOCK), 0x50ef04: words(0x12345678),
            EVALUATED: words(reference, order & 0xffff), SCENARIO: scenario, CLOCK: words(0, 0, tick),
            GROUP_POOL: bytes(0x44) + words(GROUPS), SQUAD_POOL: bytes(0x44) + words(SQUADS),
            GROUPS: groups, SQUADS: squads, ORDERS: orders, SCRIPTS: asset['scripts']}
        assert len(squads) <= ORDERS - SQUADS and len(orders) <= SCRIPTS - ORDERS
        yield dict(case, id=serial, order=order, tick=tick, entry=CALLER, gameplay_entry=ENTRY,
            return_pc=case.get('target', RETURN),
            gp=[EVALUATED, 0x8717001e, 0x75ac1832, 0x03a4198b, SP, 0x135b44a4, 0x55c770b4, 0xfd323384],
            eflags=0x202, before_fp=[0x27f | ((serial % 4) << 10), serial % 64, 0x1f80 | serial % 64], live_x87=[],
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())])


def comparisons(scratch):
    rows = list(inputs())
    initial = {row['id']: row for row in physical(scratch, [dict(row, return_pc=ENTRY)
        for row in copy.deepcopy(rows)], 'original-evaluated-ai-order-argument')}
    outputs = []
    for row in physical(scratch, rows, 'original-cairo-order-returns-and-script-children'):
        first = initial[row['id']]
        assert first['completed'] and row['completed'] and all(pc in first['executed_sites'] for pc in (CALLER, CALL))
        if row['order'] < 0:
            assert 0x27f9e6 not in row['executed_sites']
        assert sum(store['instruction'] == 0x20b119 for store in row['writes']) == len(row.get('publications', []))
        bank = {item['address']: bytes.fromhex(item['after']) for item in row['banks']}
        for group in row.get('publications', []):
            stride = 0x38 * group
            assert struct.unpack_from('<H', bank[GROUPS], stride + 0x14)[0] == row['order']
            assert bank[GROUPS][stride + 0x16] == int(group == 0)
            assert struct.unpack_from('<IHH', bank[GROUPS], stride + 0x18) == (row['tick'], 0xffff, 0xffff)
        at = row['boundary_gp'][4] - (SP - 0x200)
        if row['return_pc'] == 0x20b150:
            force = row.get('force', 0)
            assert struct.unpack_from('<III', bank[SP - 0x200], at) == (
                0x27fa09 if force else 0x20b4e1, row['squad'], force)
            assert row['boundary_gp'][3] & 0xffff == row['order']
        if row['return_pc'] == 0x211690:
            assert struct.unpack_from('<III', bank[SP - 0x200], at) == (0x29b48e, row['expression'], 0)
            assert row['boundary_gp'][:3] == [row['script'] * 5, SCRIPTS, row['expression']]
            assert bank[0x50ef04] == words(0x40000000)
        else:
            assert bank[0x50ef04] == words(0x12345678)
        old = {item['address']: item['after'] for item in first['banks']}
        outputs.append(dict(name=row['name'], start=abi(first), end=abi(row), publication_count=len(row.get('publications', [])),
            boundary=0 if row['return_pc'] == RETURN else row['return_pc'], stores=row['writes'][len(first['writes']):],
            banks=[dict(item, before=old[item['address']]) for item in row['banks']]))
    return outputs


DRIVER = foundation.DRIVER.replace(
    'campaign/native_campaign_map_player_creation_tu15.hpp',
    'campaign/ai/native_campaign_ai_group_orders_abi_tu15.hpp',
).replace(
    'native_campaign_map_player_creation_tu15::run',
    'native_campaign_ai_group_orders_abi_tu15::run',
).replace(
    '        const std::map<std::uint32_t,std::uint32_t> sites{{0x14ebe0u,0x14e747u}};\n', '',
).replace(
    'check(&owner == &memory && call.instruction == sites.at(call.target) &&\n'
    '                call.tail == (call.target == 0x1ef660u), "original participant child call");',
    '''check(&owner == &memory && !call.tail && ((call.target == 0x20b150u &&
                (call.instruction == 0x20b4dcu || call.instruction == 0x27fa04u)) ||
                (call.target == 0x211690u && call.instruction == 0x29b489u)), "original group-order child call");''',
).replace('player creation comparisons', 'campaign group-order ABI comparisons')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    proof = (Path(__file__).resolve(), OBSERVER, Path(foundation.__file__).resolve(),
        Path(foundation.participants.__file__).resolve(), *(ROOT / name for name in (
            'src/campaign/ai/native_campaign_ai_group_orders_abi_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
            'tools/audit_rendering.py', 'tools/validate_native_campaign_ai_save_timer_tu15.py',
            'tools/validate_native_campaign_save_pending_tu15.py')))
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    reference(Xbe(NEW_DEFAULT), scratch)
    rows = comparisons(scratch)
    data, driver = scratch / 'group-orders.json', scratch / 'group-orders.cpp'
    data.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        executable = scratch / f'group-orders-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, '-o', executable])
        results[label] = run([executable, data])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_caller=hex(CALL), original_return=hex(RETURN),
        original_owners={hex(k): v for k, v in PINS.items()}, authored_maps=MAPS,
        original_bridge_start=hex(CALLER), complete_dispatcher_returns=[row['name'] for row in rows if not row['boundary']],
        required_child_frames=[dict(case=row['name'], target=hex(row['boundary'])) for row in rows if row['boundary']],
        group_publications=sum(row['publication_count'] for row in rows), ordered_stores=sum(len(row['stores']) for row in rows),
        source_hashes=pins, native_results=results, owned_scratch=str(scratch), retained_large_artifacts=[], world_source_edited=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
