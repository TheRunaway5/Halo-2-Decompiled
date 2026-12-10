#!/usr/bin/env python3
"""Compare native actor reset in the original Cairo squad and HS callers."""

import argparse
import copy
import json
import os
import struct
from pathlib import Path

import validate_native_campaign_ai_squad_order_abi_tu15 as squad
from validate_native_campaign_map_player_creation_tu15 import (
    NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, Xbe, abi, digest, physical, run, words,
)

group = squad.group
ENTRY, JOIN = 0x1ec820, 0x20b257
UNIT_POOL, UNIT_HANDLES, UNIT = 0x1044500, 0x1044700, 0x1044900
PINS = {
    ENTRY: '8c5635807fbd1feaa1490f59a55b715c7ec784304cee18bc644556fb7de54198',
    0x26c600: 'a3b9b1879f1e810326c589cf87d661d87c5444d0dde811da7627bf0a95579258',
    0x1ec7b0: '4e6ee8caebffc98dfa57f86534d5bea51d8c8a3a0db3883dee697bfae05130d2',
    0x1eb590: 'd58bab7f3bcce0b4f04002f326d90e4e24665eb68f0e6b6e51c743d489e21e4a',
    0xd3340: '58dd53f5fc7a14e94ce2bf725a8e9894ea07fc455a3d67b49e91b2a46fdb528b',
    0x277c00: '50ffa2d60d15f79a4245aa7f5ded84d14b8290c69f57a4481d20c24c0c6b4e6c',
}
HEADER = 'src/campaign/ai/native_campaign_ai_actor_order_reset_abi_tu15.hpp'
SOURCES = ('native_campaign_ai_orders_tu15', 'native_campaign_ai_orders_camouflage_tu15',
    'native_campaign_ai_combat_reset_tu15')


def reference(image, scratch):
    group.foundation.PINS.update(PINS)
    squad.reference(image, scratch)
    link, assembly = scratch / 'link.ld', scratch / 'original.s'
    script = link.read_text().rstrip()[:-1]
    with assembly.open('a') as output:
        for section, address in (('.assignment_none', 0x47d6c0),
                ('.camouflage_disabled', 0x46a0d0), ('.camouflage_speed', 0x46a130)):
            if f'0x{address:x}:' not in script:
                script += f' {section} 0x{address:x}:{{*({section})}}'
                output.write(f'.section {section},"aw"\n.space 4\n')
    link.write_text(script + '}\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', link, scratch / 'original.o', '-o', scratch / 'reference'])


def inputs(image):
    stock = {row['name']: row for row in squad.inputs() if row['needs_actor']}
    none = 0xffffffff
    fixtures = (
        ('ordinary_linked_johnson', 'group_johnson_actor_reset', False, 0, none, none, 0),
        ('forced_johnson_live_unit', 'direct_johnson_actor_reset', True, 0, none, none, 0),
        ('second_squad_live_unit', 'group_second_squad_linked_actor_reset', True, 0, none, none, 0),
        ('unattached_unit_camouflage_on', 'group_johnson_actor_reset', True, 0xc0, none, none, 0),
        ('same_tracking_target', 'group_johnson_actor_reset', True, 0, 0x91a10002, none, 0),
        ('tracked_actor_retirement', 'group_johnson_actor_reset', True, 0, 0x91a10002, 0x91a20002, 0x277930),
        ('animation_packet_owner', 'direct_johnson_actor_reset', True, 0x180, none, none, 0xe8e10),
    )
    assert image.read(0x47d6c0, 4) == words(none)
    for index, (name, template, has_unit, flags, tracking, target, boundary) in enumerate(fixtures):
        row = copy.deepcopy(stock[template])
        banks = {item['address']: bytearray.fromhex(item['before']) for item in row['banks']}
        order = banks[group.ORDERS]
        assert struct.unpack_from('<IH', order, 0x24) == (0, 4)
        if flags:
            struct.pack_into('<I', order, 0x24, flags)
        actors = banks[squad.ACTORS]
        for lane in range(2):
            at = lane * 0x888
            struct.pack_into('<H', actors, at, 0x9181 + lane)
            struct.pack_into('<I', actors, at + 0x18, none)
            struct.pack_into('<I', actors, at + 0x7c, none)
            struct.pack_into('<HI', actors, at + 0x86, 1, 0x0a450111)
            actors[at + 0x223:at + 0x228] = bytes((0x33, 0x42, 0x23, 0x44, 0x85))
            for offset in (0x26c, 0x3f4, 0x3f8, 0x418, 0x858):
                struct.pack_into('<I', actors, at + offset, none)
        selected = (row['head'] & 0xffff) * 0x888
        struct.pack_into('<IIH', actors, selected + 0x3f4, tracking, target, 0x98f2)
        if flags & 0x100:
            struct.pack_into('<I', actors, selected + 0x26c, 0x92110000)
        banks[0x47d6c0] = image.read(0x47d6c0, 4)
        if has_unit:
            units = bytearray(0x370)
            struct.pack_into('<I', units, 0xd4, none)
            struct.pack_into('<I', units, 0x134, 0x4000083c)
            struct.pack_into('<I', units, 0x2b8, 0x408f0000)
            struct.pack_into('<I', actors, selected + 0x18, 0xa2010002)
            banks.update({0x4ecbd0: words(UNIT_POOL), UNIT_POOL: bytes(0x44) + words(UNIT_HANDLES),
                UNIT_HANDLES: bytes(12 * 2) + words(0xa2010002, 0, UNIT), UNIT: units,
                0x46a130: image.read(0x46a130, 4), 0x46a0d0: image.read(0x46a0d0, 4)})
        yield dict(row, id=index, name=name, boundary=boundary, return_pc=boundary or group.RETURN,
            selected=selected, flags=flags, has_unit=has_unit, tracking=tracking, target=target,
            banks=[dict(address=at, before=data.hex()) for at, data in sorted(banks.items())])


def comparisons(image, scratch):
    rows = list(inputs(image))
    boundaries = {row['id']: row['boundary'] for row in rows}
    starts = {row['id']: row for row in physical(scratch,
        [dict(row, return_pc=group.ENTRY) for row in copy.deepcopy(rows)], 'original-hs-order-call')}
    entries = {row['id']: row for row in physical(scratch,
        [dict(row, return_pc=ENTRY) for row in copy.deepcopy(rows)], 'original-cairo-actor-reset-call')}
    leaf = []
    for row in rows:
        frame = entries[row['id']]
        assert frame['completed'] and frame['boundary_gp'][0] == group.ORDERS
        assert frame['boundary_gp'][1] == row['head']
        banks = {item['address']: bytes.fromhex(item['after']) for item in frame['banks']}
        offset = frame['boundary_gp'][4] - (SP - 0x200)
        assert struct.unpack_from('<II', banks[SP - 0x200], offset) == (JOIN, row['head'])
        leaf.append(dict(row, entry=ENTRY, gameplay_entry=ENTRY, return_pc=row['boundary'] or JOIN,
            gp=frame['boundary_gp'], eflags=frame['returned_eflags'], before_fp=frame['after_fp'],
            xmm=frame['returned_xmm'], banks=[dict(item, before=item['after']) for item in frame['banks']]))
    results = []
    axes = (('caller', starts, physical(scratch, rows, 'original-composed-cairo-order')),
        ('actor', entries, physical(scratch, leaf, 'original-actor-return')))
    for scope, frames, outcomes in axes:
        for row in outcomes:
            first = frames[row['id']]
            boundary = boundaries[row['id']]
            assert first['completed'] and row['completed'], (row['name'], row.get('error'))
            original_sites = set(row['executed_sites'])
            assert {0x26c71c, 0x1ec7ff, 0x1ec806} <= original_sites
            assert (0xd3379 in original_sites) == bool(row['has_unit'] and not row['flags'] & 0x40)
            assert (0x1eb5df in original_sites) == bool(row['has_unit'] and row['flags'] & 0x40)
            if boundary:
                assert ({0x277930: 0x277c2e, 0xe8e10: 0x1ec8db}[boundary]) in original_sites
            else:
                assert 0x1ec8f4 in original_sites, (scope, row['name'],
                    [hex(pc) for pc in row['executed_sites'] if ENTRY <= pc < 0x1ec900],
                    [hex(pc) for pc in row['executed_sites'][-10:]])
            before = {bank['address']: bank['after'] for bank in first['banks']}
            skip = len(first['writes']) if scope == 'caller' else 0
            results.append(dict(name=row['name'] + '_' + scope, actor=scope == 'actor', start=abi(first),
                end=abi(row), boundary=boundary, stores=row['writes'][skip:],
                banks=[dict(bank, before=before[bank['address']]) for bank in row['banks']]))
    return results


DRIVER = squad.DRIVER.replace(
    '#include "campaign/ai/native_campaign_ai_squad_order_abi_tu15.hpp"',
    '#include "campaign/ai/native_campaign_ai_squad_order_abi_tu15.hpp"\n'
    '#include "campaign/ai/native_campaign_ai_actor_order_reset_abi_tu15.hpp"',
).replace(
    '            check(call.target == 0x1ec820u && call.instruction == 0x20b252u, "original actor reset");',
    '''            if (native_campaign_ai_actor_order_reset_abi_tu15::try_run(
                    owner, call, abi, *abi.floating_point, services, observer,
                    native_campaign_ai_actor_order_reset_abi_tu15::Scope::RequiredOwners))
                return;
            check((call.target == 0x277930u && call.instruction == 0x277c2eu) ||
                (call.target == 0xe8e10u && call.instruction == 0x1ec8dbu), "original actor child call");''',
).replace(
    '            if (row.contains("squad_call")) {\n'
    '                const SourcePhysicsContactRuntimeCall call{row.at("squad_call"), 0x20b150u, false};\n'
    '                check(native_campaign_ai_squad_order_abi_tu15::try_run(\n'
    '                    memory, call, state, *state.floating_point, services, observe), "qualified squad call declined");',
    '''            if (row.at("actor").get<bool>()) {
                const SourcePhysicsContactRuntimeCall call{0x20b252u, 0x1ec820u, false};
                const bool boundary = row.at("boundary").get<unsigned>() != 0;
                if (boundary) {
                    check(!native_campaign_ai_actor_order_reset_abi_tu15::try_run(
                        memory, call, state, *state.floating_point, services, observe), "bounded production admission");
                    check(stores.empty(), "declined actor reset stores");
                    compare(state, row.at("start"));
                    for (const auto &bank : row.at("banks"))
                        check(memory.banks.at(bank.at("address")) == bytes(bank.at("before")), "declined actor reset bank");
                }
                check(native_campaign_ai_actor_order_reset_abi_tu15::try_run(
                    memory, call, state, *state.floating_point, services, observe,
                    boundary ? native_campaign_ai_actor_order_reset_abi_tu15::Scope::RequiredOwners
                             : native_campaign_ai_actor_order_reset_abi_tu15::Scope::CompleteOnly),
                    "qualified actor reset declined");''',
).replace('campaign squad-order ABI comparisons', 'campaign actor order reset ABI comparisons')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    child_sources = [ROOT / 'src/campaign/ai' / f'{name}.cpp' for name in SOURCES]
    child_sources.append(ROOT / 'src/core/native_tu15_data_array_delete.cpp')
    proof = (Path(__file__).resolve(), OBSERVER, Path(squad.__file__).resolve(),
        Path(group.__file__).resolve(), Path(group.foundation.__file__).resolve(),
        Path(group.foundation.participants.__file__).resolve(), *child_sources,
        *(ROOT / f'include/halo2/{name}.hpp' for name in SOURCES),
        *(ROOT / name for name in (HEADER, 'src/campaign/ai/native_campaign_ai_squad_order_abi_tu15.hpp',
            'include/halo2/native_tu15_data_array_delete.hpp', 'include/halo2/native_tu15_datum_delete_kernel.hpp',
            'src/campaign/ai/native_campaign_ai_group_orders_abi_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
            'src/campaign/ai/native_tu15_ai_prop_actor_iter_init.hpp',
            'src/campaign/ai/native_tu15_ai_prop_actor_iter_init_systems.hpp',
            'src/physics/runtime/physics_world_runtime_internal.hpp',
            'src/physics/runtime/physics_contact_runtime_internal.hpp',
            'tools/audit_rendering.py', 'tools/validate_native_campaign_ai_save_timer_tu15.py',
            'tools/validate_native_campaign_save_pending_tu15.py')))
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    reference(image, scratch)
    rows = comparisons(image, scratch)
    data, driver = scratch / 'actor-order-reset.json', scratch / 'actor-order-reset.cpp'
    data.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        exe = scratch / f'actor-order-reset-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, *child_sources, '-o', exe])
        results[label] = run([exe, data])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_owners={hex(key): value for key, value in PINS.items()},
        stock_cairo_sha256=group.MAPS['01b_spacestation'], order_ordinal=0, order_name='1st_hum_halla',
        original_call=hex(0x20b252), original_owner=hex(ENTRY), original_return=hex(JOIN),
        complete_returns=[row['name'] for row in rows if not row['boundary']],
        actual_handoffs={row['name']: hex(row['boundary']) for row in rows if row['boundary']},
        ordered_stores=sum(len(row['stores']) for row in rows), source_hashes=pins, native_results=results,
        owned_scratch=str(scratch), retained_large_artifacts=[], world_source_edited=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
