#!/usr/bin/env python3
"""Compare whole script-less Cairo squad returns and genuine actor call frames."""

import argparse
import copy
import json
import os
import struct
from pathlib import Path

from audit_rendering import Cache
import validate_native_campaign_ai_group_orders_abi_tu15 as group
from validate_native_campaign_map_player_creation_tu15 import (
    NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, Xbe, abi, digest, physical, run, words,
)

ENTRY, RESET, STYLE = 0x20b150, 0x1ec820, 0xe36b01f6
PIN = '2882396717c47ee949a58cac2fe49c7935c5c2a7bce8b757f41413d9b3d6293c'
ACTOR_ITER_PIN = '4c10a71eb0db93379740a6cae35299189463d2db05a8913441968b401d255ebc'
TAGS, STYLE_PALETTE, STYLE_DATA, ACTOR_STATE, ACTOR_POOL, ACTORS = (
    0x1040000 + x for x in (0, 0x2100, 0x2300, 0x2400, 0x2500, 0x3000))


def reference(image, scratch):
    group.foundation.PINS.update({ENTRY: PIN, 0x20cff0: ACTOR_ITER_PIN})
    group.reference(image, scratch)
    sections = (('.ai_actor_globals', 0x502000, 0x1000), ('.ai_tag_globals', 0x4f0000, 0x1000),
        ('.live_squad_providers', TAGS, 0x5000))
    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    link = linker.read_text().rstrip()[:-1]
    with assembly.open('a') as output:
        for section, address, size in sections:
            assert f'0x{address:x}:' not in link
            link += f' {section} 0x{address:x}:{{*({section})}}'
            output.write(f'.section {section},"aw"\n.space 0x{size:x}\n')
    linker.write_text(link + '}\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])


def style_provider():
    path = ROOT / 'assets/disc/maps/01b_spacestation.map'
    assert digest(path) == group.MAPS['01b_spacestation']
    cache = Cache(path)
    try:
        _, scenario = cache.tag(cache.scenario, 'scnr')
        order = cache.block(scenario + 0x240, 0x7c)[0]
        assert cache.string(order, 32) == '1st_hum_halla'
        assert struct.unpack_from('<h', cache.data, order + 0x20)[0] == 1
        assert struct.unpack_from('<h', cache.data, order + 0x28)[0] == 4
        assert struct.unpack_from('<h', cache.data, order + 0x4c)[0] == -1
        entries = cache.block(scenario + 0x150, 8)
        assert cache.u32(entries[1] + 4) == STYLE
        profile, at = cache.tag(STYLE, 'styl')
        assert profile['name'] == 'ai\\bunkering'
        return b''.join(cache.data[p:p + 8] for p in entries), cache.data[at:at + 0x4c]
    finally:
        cache.close()


def inputs():
    fixtures = {row['name']: row for row in group.inputs()}
    styles, style = style_provider()
    cases = (
        ('group_johnson_actors_disabled', 'cairo_active_johnson', 0, 0, 0xffffffff, -1, 0, 'authored'),
        ('group_johnson_enabled_empty', 'cairo_active_johnson', 1, 0, 0xffffffff, -1, 0, 'authored'),
        ('direct_johnson_inactive_squad', 'cairo_direct_johnson', 0, 1, 0xffffffff, -1, 0, 'authored'),
        ('direct_johnson_enabled_empty', 'cairo_direct_johnson', 1, 1, 0xffffffff, -1, 0, 'authored'),
        ('group_order_already_current', 'cairo_active_johnson', 1, 0, 0x91810000, 0, 0, 'authored'),
        ('force_order_already_current', 'cairo_direct_johnson', 1, 1, 0x91810000, 0, 0x40, 'authored'),
        ('same_order_force_removed', 'cairo_active_johnson', 1, 0, 0xffffffff, 0, 0x40, 'authored'),
        ('same_order_force_added', 'cairo_direct_johnson', 1, 1, 0xffffffff, 0, 0, 'authored'),
        ('second_group_squad_order', 'cairo_reaches_second_balcony_squad', 1, 0, 0xffffffff, -1, 0, 'authored'),
        ('group_valid_order_without_style', 'cairo_active_johnson', 0, 0, 0xffffffff, -1, 0, 'none'),
        ('group_valid_order_with_missing_style_tag', 'cairo_active_johnson', 0, 0, 0xffffffff, -1, 0, 'missing'),
        ('group_johnson_actor_reset', 'cairo_active_johnson', 1, 0, 0x91810000, -1, 0, 'authored'),
        ('direct_johnson_actor_reset', 'cairo_direct_johnson', 1, 1, 0x91810000, 0, 0, 'authored'),
        ('group_second_squad_linked_actor_reset', 'cairo_reaches_second_balcony_squad', 1, 0, 0x91820001, -1, 0, 'authored'),
    )
    for serial, (name, fixture, actors_enabled, force, head, old_order, old_force, mode) in enumerate(cases):
        row = copy.deepcopy(fixtures[fixture])
        squad = row['squad']
        states = {bank['address']: bytearray.fromhex(bank['before']) for bank in row['banks']}
        banks = states[group.SQUADS]
        squad_row = squad * 0x98
        banks[squad_row + 2] |= old_force
        struct.pack_into('<hI', banks, squad_row + 0x2a, old_order, 0x456789ab)
        struct.pack_into('<HH', banks, squad_row + 0x62, 0x3567, 0x9798)
        banks[squad_row + 0x60] = 0x81
        struct.pack_into('<I', banks, squad_row + 0x68, head)
        struct.pack_into('<I', banks, squad_row + 0x80, 0x32f07089)
        banks[squad_row + 0x84:squad_row + 0x98] = bytes([0xa5] * 20)
        same = old_order == 0 and (old_force >> 6) == force
        needs_actor = actors_enabled and head != 0xffffffff and not same
        style_palette = bytearray(styles)
        if mode == 'none':
            struct.pack_into('<H', states[group.ORDERS], 0x20, 0xffff)
        if mode == 'missing':
            struct.pack_into('<I', style_palette, 12, 0xffffffff)
        struct.pack_into('<II', states[group.SCENARIO], 0x150, len(style_palette) // 8, STYLE_PALETTE)
        actors = bytearray(0x888 * 2)
        struct.pack_into('<I', actors, 0x20, 0x91820001)
        struct.pack_into('<I', actors, 0x888 + 0x20, 0xffffffff)
        states.update({0x5020a8: words(ACTOR_STATE), 0x5020c8: words(ACTOR_POOL),
            ACTOR_STATE: bytes([0, actors_enabled]) + bytes(0x16),
            ACTOR_POOL: bytes(0x44) + words(ACTORS), ACTORS: actors, 0x4f0414: words(TAGS),
            TAGS + (STYLE & 0xffff) * 16: words(0x7374796c, STYLE, STYLE_DATA, len(style)),
            STYLE_PALETTE: style_palette, STYLE_DATA: style})
        yield dict(row, id=serial, name=name, force=force, head=head, mode=mode, same=same, needs_actor=bool(needs_actor),
            upper_join=0x27fa09 if force else 0x20b4e1, return_pc=RESET if needs_actor else group.RETURN,
            before_fp=[0x27f | ((serial % 4) << 10), serial % 64, 0x1f80 | serial % 64],
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(states.items())])


def comparisons(scratch):
    rows = list(inputs())
    group_entry = {row['id']: row for row in physical(scratch, [dict(row, return_pc=group.ENTRY)
        for row in copy.deepcopy(rows)], 'genuine-hs-dispatch-entry')}
    squad_entry = {row['id']: row for row in physical(scratch, [dict(row, return_pc=ENTRY)
        for row in copy.deepcopy(rows)], 'genuine-group-direct-squad-frames')}
    # An earlier inactive member can visit 20B4E1 before the selected squad.
    # Restart the unchanged leaf from its already observed caller registers
    # and stack to isolate the return belonging to this particular call.
    starts = []
    for row in rows:
        frame = squad_entry[row['id']]
        starts.append(dict(row, entry=ENTRY, gameplay_entry=ENTRY,
            return_pc=RESET if row['needs_actor'] else row['upper_join'],
            gp=frame['boundary_gp'], eflags=frame['returned_eflags'], before_fp=frame['after_fp'],
            banks=[dict(item, before=item['after']) for item in frame['banks']]))
    squad_ends = {row['id']: row for row in physical(scratch, starts, 'complete-original-squad-returns')}
    outputs = []
    for row in physical(scratch, rows, 'composed-original-squad-order-caller'):
        first, mid, end = group_entry[row['id']], squad_entry[row['id']], squad_ends[row['id']]
        assert all(result['completed'] for result in (first, mid, end, row))
        assert set(mid['executed_sites']) & {0x20b4dc, 0x27fa04} == {row['upper_join'] - 5}
        prev = {item['address']: item['after'] for item in first['banks']}
        incoming = {item['address']: item['after'] for item in mid['banks']}
        squad_banks = {item['address']: bytes.fromhex(item['after']) for item in end['banks']}
        idx = row['squad'] * 0x98
        record = squad_banks[group.SQUADS][idx:idx + 0x98]
        assert struct.unpack_from('<I', record, 0x2c)[0] == row['tick'], row['name']
        assert record[0x60] == 0 and struct.unpack_from('<HH', record, 0x62) == (0xffff, 0xffff)
        assert bool(record[2] & 0x40) == bool(row['force'])
        if row['needs_actor']:
            at = end['boundary_gp'][4] - (SP - 0x200)
            assert struct.unpack_from('<II', squad_banks[SP - 0x200], at) == (0x20b257, row['head'])
            assert end['boundary_gp'][0] == group.ORDERS and end['boundary_gp'][1] == row['head']
            assert 0x20b285 not in end['executed_sites']
        else:
            assert 0x20b3d6 in end['executed_sites']
            assert (0x20b285 not in end['executed_sites']) == row['same']
            assert (0x20cff0 not in end['executed_sites']) == row['same']
            expected = (bytes([0xa5] * 20) if row['same'] or row['mode'] == 'missing'
                else words(*([0xffffffff] * 5)) if row['mode'] == 'none' else squad_banks[STYLE_DATA][0x38:0x4c])
            assert record[0x84:0x98] == expected
        boundary = RESET if row['needs_actor'] else 0
        outputs.extend([
            dict(name=row['name'] + '_from_group', start=abi(first), end=abi(row), boundary=boundary,
                stores=row['writes'][len(first['writes']):],
                banks=[dict(item, before=prev[item['address']]) for item in row['banks']]),
            dict(name=row['name'] + '_from_squad', start=abi(mid), end=abi(end), boundary=boundary,
                squad_call=row['upper_join'] - 5, stores=end['writes'],
                banks=[dict(item, before=incoming[item['address']]) for item in end['banks']]),
        ])
    return outputs


DRIVER = group.DRIVER.replace(
    '#include "campaign/ai/native_campaign_ai_group_orders_abi_tu15.hpp"',
    '#include "campaign/ai/native_campaign_ai_squad_order_abi_tu15.hpp"',
).replace(
    'auto call, auto &, const auto &)',
    'auto call, auto &abi, const auto &observer)',
).replace(
    'check(&owner == &memory && !call.tail && ((call.target == 0x20b150u &&\n'
    '                (call.instruction == 0x20b4dcu || call.instruction == 0x27fa04u)) ||\n'
    '                (call.target == 0x211690u && call.instruction == 0x29b489u)), "original group-order child call");',
    '''check(&owner == &memory && !call.tail, "squad provider frame");
            if (native_campaign_ai_squad_order_abi_tu15::try_run(owner, call, abi, *abi.floating_point, services, observer))
                return;
            check(call.target == 0x1ec820u && call.instruction == 0x20b252u, "original actor reset");''',
).replace(
    'try { native_campaign_ai_group_orders_abi_tu15::run(memory, state, *state.floating_point, services, observe); }',
    '''try {
            if (row.contains("squad_call")) {
                const SourcePhysicsContactRuntimeCall call{row.at("squad_call"), 0x20b150u, false};
                check(native_campaign_ai_squad_order_abi_tu15::try_run(
                    memory, call, state, *state.floating_point, services, observe), "qualified squad call declined");
            } else {
                native_campaign_ai_group_orders_abi_tu15::run(memory, state, *state.floating_point, services, observe);
            }
        }''',
).replace('campaign group-order ABI comparisons', 'campaign squad-order ABI comparisons')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    proof = (Path(__file__).resolve(), OBSERVER, Path(group.__file__).resolve(),
        Path(group.foundation.__file__).resolve(), Path(group.foundation.participants.__file__).resolve(),
        *(ROOT / name for name in ('src/campaign/ai/native_campaign_ai_squad_order_abi_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_group_orders_abi_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
            'src/campaign/ai/native_tu15_ai_prop_actor_iter_init.hpp',
            'src/campaign/ai/native_tu15_ai_prop_actor_iter_init_systems.hpp',
            'tools/audit_rendering.py', 'tools/validate_native_campaign_ai_save_timer_tu15.py',
            'tools/validate_native_campaign_save_pending_tu15.py')))
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    reference(Xbe(NEW_DEFAULT), scratch)
    rows = comparisons(scratch)
    data, driver = scratch / 'squad-orders.json', scratch / 'squad-orders.cpp'
    data.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        executable = scratch / f'squad-orders-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, '-o', executable])
        results[label] = run([executable, data])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_squad_owner_sha256=PIN,
        original_actor_iterator_sha256=ACTOR_ITER_PIN,
        stock_cairo_sha256=group.MAPS['01b_spacestation'], order_ordinal=0, order_name='1st_hum_halla',
        style=hex(STYLE), style_name='ai/bunkering', original_squad_callers=['0x20b4dc', '0x27fa04'],
        complete_returns=[row['name'] for row in rows if not row['boundary']],
        actor_reset_frames=[row['name'] for row in rows if row['boundary']],
        ordered_stores=sum(len(row['stores']) for row in rows), source_hashes=pins, native_results=results,
        owned_scratch=str(scratch), retained_large_artifacts=[], world_source_edited=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
