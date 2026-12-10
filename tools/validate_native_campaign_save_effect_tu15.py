#!/usr/bin/env python3
"""Compare live effect radius safety and real item-miss caller against physical TU1.5."""
import argparse
import copy
import hashlib
import json
import os
import struct
from pathlib import Path

from capstone import CS_AC_READ, CS_AC_WRITE
from capstone.x86_const import X86_OP_MEM

from generate_physics_live_support_tu15 import complete_body
from inspect_multiplayer import Cache
from validate_native_campaign_ai_save_actor_tu15 import (
    ROOT, Xbe, _Code, NEW_DEFAULT, NEW_PIN, PARENT, STOP, DIAGNOSTIC, NONE, OBSERVER, INPUTS,
    OBJECT_POOL, PLAYER_BODY, ACTOR_UNIT_BODY, ATTACHMENT_BODY, TAG_ROWS, cases as actor_cases,
)
from validate_native_campaign_save_projectile_tu15 import topology, build_reference, physical, run, digest
from validate_native_campaign_save_item_tu15 import add_item_owner

CHECK, RETURN, JOIN, NEXT = 0x17A760, 0x22CBFA, 0x22CBF5, 0x22CBFE
OWNERS = {
    CHECK: '9d6e2130a179585c9ddbfc7a921f9bce5b9970bf537fae7cea49da7d4d017263',
    0x16EA60: '1853d7c6f39e4d5567be1e7e4fbb5f40728ad85c4b4aada10a5c91c6be6015c0',
    0x17DCE0: 'c31c4db8c5d3b3d4c463d18399409382f2d770aafc35e28ccbc2396ea45e4e75',
    0x17DD50: 'ef8bdf5725bc0751a2990e3480890caabbcc1b37a7125e63df724c25082446da',
}
EFFECTS, LOCATIONS, PLAYERS = 0x4F720C, 0x4F7208, 0x4F54F4
BANK = INPUTS + 0x20000
EFFECT_POOL, EFFECT_BITS, EFFECT_ROWS = BANK, BANK + 0x100, BANK + 0x1000
LOCATION_POOL, LOCATION_ROWS = BANK + 0x5000, BANK + 0x5100
PLAYER_POOL, PLAYER_BITS, PLAYER_ROWS = BANK + 0x6000, BANK + 0x6100, BANK + 0x6200
DEFINITION_ROWS = BANK + 0xC000
EFFECT_STRIDE, LOCATION_STRIDE, PLAYER_STRIDE = 0x190, 0x3C, 0x21C


def authored_radii():
    path = ROOT / 'assets/disc/maps/01b_spacestation.map'
    cache_sha = '5f79832ce3ae8035e547c5c673008802a4971fbf60551755fcc0553482843ae0'
    assert digest(path) == cache_sha
    cache = Cache(path)
    samples = {}
    for key, ident, suffix, expected in (
        ('hammer_impact', 0xFBBB1983, 'tartarus_hammer_impact', 'cdcc4c3f'),
        ('exterior_hammer', 0x80371DFE, 'ss_exterior_hammer', '0000af43'),
    ):
        tag = cache.tags[ident]
        assert tag['group'] == 'effe' and tag['name'].endswith(suffix)
        offset = tag['offset'] + 8
        bits = cache.data[offset:offset + 4].hex()
        assert bits == expected
        samples[key] = dict(tag=tag['name'], datum=hex(ident), radius_bits=bits,
            radius=cache.f(offset), radius_file_offset=hex(offset))
    return dict(cache=str(path.relative_to(ROOT)), sha256=cache_sha, effects=samples)


def reference(image, scratch):
    layout, _ = topology(image)
    add_item_owner(image, layout)
    layout['required_owners'] = {str(NEXT): 'next safety provider'}
    code = _Code(image, '.text')
    registers = {name: n for n, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    admitted = {}
    for entry, pin in OWNERS.items():
        sites = admitted[entry] = sorted(complete_body(code, entry).code)
        assert hashlib.sha256(b''.join(bytes(code.at(site).bytes) for site in sites)).hexdigest() == pin
        for site in sites:
            ins = code.at(site)
            operands = []
            for op in ins.operands:
                if op.type != X86_OP_MEM or ins.mnemonic == 'lea':
                    continue
                reads = bool(op.access & CS_AC_READ) or ins.mnemonic in ('cmp', 'test', 'ucomiss', 'comiss')
                writes = bool(op.access & CS_AC_WRITE) and ins.mnemonic not in ('cmp', 'test', 'ucomiss', 'comiss')
                operands.append(dict(base=registers.get(ins.reg_name(op.mem.base), -1),
                    index=registers.get(ins.reg_name(op.mem.index), -1), scale=op.mem.scale,
                    displacement=op.mem.disp & NONE, bytes=op.size, read=reads, write=writes))
            if ins.mnemonic in ('push', 'call', 'pop', 'ret'):
                pushes = ins.mnemonic in ('push', 'call')
                operands.append(dict(base=4, index=-1, scale=1, displacement=0xfffffffc if pushes else 0,
                    bytes=4, read=not pushes, write=pushes))
            layout['sites'].append(dict(instruction=site, bytes=ins.bytes.hex(), operands=operands))
    constants = build_reference(image, layout, scratch)
    link, assembly = scratch / 'link.ld', scratch / 'original.s'
    sections = (('.save_players', PLAYERS & ~4095, 4096), ('.save_effects', EFFECTS & ~4095, 4096),
        ('.save_effect_inputs', BANK, 65536))
    for name, address, size in sections:
        source = link.read_text()
        assert f'0x{address:x}:' not in source
        link.write_text(source.rstrip()[:-1] + f' {name} 0x{address:x}:{{*({name})}} }}\n')
        with assembly.open('a') as output:
            output.write(f'.section {name},"aw"\n.space {size}\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', link, scratch / 'original.o', '-o', scratch / 'reference'])
    return constants, admitted


def cases(radii, *, deep_stack=False):
    seed = next(row for row in actor_cases() if row['name'] == '22cb90_empty')
    result = []
    unbound = 0xFFFF
    direct_close = ((unbound, (2.0, 0.0, 0.0)),)
    default = ((0, 2.0, 0, 0),)

    def add(label, direct, want_veto, *, effects=default, locations=direct_close, players=((0, 0xAB680001),),
        high_water=None, matrix_scale=1.0, player_radius=1.0, translation=(0.0, 0.0, 0.0),
        first_position=(0.0, 0.0, 0.0), second_position=(30.0, 0.0, 0.0)):
        row = copy.deepcopy(seed)
        case_id = len(result)
        blobs = {bank['address']: bytearray.fromhex(bank['before']) for bank in row['banks']}
        blobs.update({EFFECTS: bytearray(4), LOCATIONS: bytearray(4), PLAYERS: bytearray(4),
            EFFECT_POOL: bytearray(0x4c), EFFECT_BITS: bytearray(8), EFFECT_ROWS: bytearray(36 * EFFECT_STRIDE),
            LOCATION_POOL: bytearray(0x4c), LOCATION_ROWS: bytearray(12 * LOCATION_STRIDE),
            PLAYER_POOL: bytearray(0x4c), PLAYER_BITS: bytearray(8), PLAYER_ROWS: bytearray(36 * PLAYER_STRIDE),
            DEFINITION_ROWS: bytearray(0x100)})
        blobs[TAG_ROWS].extend(bytes(0x80))

        def word(base, offset, value):
            struct.pack_into('<I', blobs[base], offset, value & NONE)

        for pointer, pool, rows, stride in ((EFFECTS, EFFECT_POOL, EFFECT_ROWS, EFFECT_STRIDE),
            (LOCATIONS, LOCATION_POOL, LOCATION_ROWS, LOCATION_STRIDE), (PLAYERS, PLAYER_POOL, PLAYER_ROWS, PLAYER_STRIDE)):
            word(pointer, 0, pool)
            word(pool, 0x24, stride)
            word(pool, 0x44, rows)
        word(EFFECT_POOL, 0x48, EFFECT_BITS)
        word(PLAYER_POOL, 0x48, PLAYER_BITS)
        extent = max((effect[0] for effect in effects), default=-1) + 1
        word(EFFECT_POOL, 0x38, extent if high_water is None else high_water)
        word(PLAYER_POOL, 0x38, max((player[0] for player in players), default=-1) + 1)
        struct.pack_into('<Q', blobs[EFFECT_BITS], 0, sum(1 << effect[0] for effect in effects))
        struct.pack_into('<Q', blobs[PLAYER_BITS], 0, sum(1 << player[0] for player in players))
        for mode, (index, radius, flags, first) in enumerate(effects):
            offset = index * EFFECT_STRIDE
            struct.pack_into('<HB', blobs[EFFECT_ROWS], offset, 0xdd25 + index, flags)
            word(EFFECT_ROWS, offset + 4, 0xE4500006 + mode)
            word(EFFECT_ROWS, offset + 0x48, 0xAFD50004)
            word(EFFECT_ROWS, offset + 0x58, NONE)
            word(EFFECT_ROWS, offset + 0x7c, NONE if first is None else 0xA6320000 | first)
            word(TAG_ROWS, 16 * (6 + mode) + 8, DEFINITION_ROWS + 0x20 * mode)
            struct.pack_into('<f', blobs[DEFINITION_ROWS], 0x20 * mode + 8, radius)
        for idx, (node, position) in enumerate(locations):
            offset = idx * LOCATION_STRIDE
            struct.pack_into('<HH', blobs[LOCATION_ROWS], offset, 0xa632, node)
            word(LOCATION_ROWS, offset + 4, NONE if idx + 1 == len(locations) else 0xA6320000 | (idx + 1))
            struct.pack_into('<fff', blobs[LOCATION_ROWS], offset + 0x30, *position)
        for idx, unit in players:
            word(PLAYER_ROWS, idx * PLAYER_STRIDE + 0x2c, unit)
        for body, position in ((PLAYER_BODY, first_position), (ACTOR_UNIT_BODY, second_position)):
            struct.pack_into('<ffff', blobs[body], 0x30, *position, player_radius)
        struct.pack_into('<h', blobs[ATTACHMENT_BODY], 0x116, 0x150)
        struct.pack_into('<13f', blobs[ATTACHMENT_BODY], 0x150,
            matrix_scale, 0, 1, 0, -1, 0, 0, 0, 0, 1, *translation)
        word(OBJECT_POOL, 0x38, 0)
        top = row['gp'][4]
        stack = top - 128
        if deep_stack:
            private = blobs.pop(stack)
            stack = top - 256
            blobs[stack] = bytearray((case_id * 7 + n * 17) & 255 for n in range(128)) + private
        if direct:
            word(stack, top - stack, RETURN)
        rounding = case_id % 4
        row.update(id=case_id, name=('direct_' if direct else 'parent_') + label, expected=want_veto,
            gameplay_entry=CHECK, entry=CHECK if direct else PARENT, return_pc=RETURN if direct else STOP,
            stack_address=stack,
            before_fp=[0x027f | (rounding << 10), (case_id % 8) << 11, 0x1f80 | (rounding << 13) | (case_id * 3 % 64)],
            live_x87=[struct.pack('<QH', 0x8000000000000000 + (i << 58), 0x3fff + i).hex() for i in range(case_id % 4)],
            banks=[dict(address=address, before=contents.hex()) for address, contents in sorted(blobs.items())])
        result.append(row)

    for direct in (True, False):
        for label, expected, values in (
            ('empty', False, dict(effects=())), ('negative_horizon', False, dict(effects=(), high_water=-1)),
            ('empty_positive_horizon', False, dict(effects=(), high_water=33)),
            ('masked_effect', False, dict(effects=((0, 2.0, 0x84, 0),))),
            ('zero_radius', False, dict(effects=((0, 0.0, 0, 0),))),
            ('negative_zero_radius', False, dict(effects=((0, -0.0, 0, 0),))),
            ('no_players', False, dict(players=())), ('no_unit', False, dict(players=((1, NONE),))),
            ('direct_world_location', True, dict()),
            ('range_inclusive', True, dict(locations=((unbound, (3.0, 0.0, 0.0)),))),
            ('beyond_range', False, dict(locations=((unbound, (3.001, 0.0, 0.0)),))),
            ('squared_bounds_xyz', True, dict(locations=((unbound, (2.0, 2.0, 1.0)),))),
            ('negative_radius_magnitude', True, dict(effects=((0, -4.0, 0, 0),))),
            ('unordered_radius', False, dict(effects=((0, float('nan'), 0, 0),))),
            ('unordered_location', False, dict(locations=((unbound, (float('nan'), 0.0, 0.0)),))),
            ('location_missing', False, dict(effects=((0, 2.0, 0, None),))),
            ('first_person_only', False, dict(locations=((0x8001, (0.0, 0.0, 0.0)),))),
            ('encoded_then_valid_world', True, dict(locations=((0x8001, (100.0, 0.0, 0.0)), (unbound, (1.0, 0.0, 0.0))))),
            ('two_encoded_then_world', True, dict(locations=((0x8001, (100.0, 0.0, 0.0)), (0xA005, (99.0, 0.0, 0.0)),
                (unbound, (1.0, 0.0, 0.0))))),
            ('first_world_misses_then_second_hits', True, dict(locations=((unbound, (100.0, 0.0, 0.0)), (unbound, (1.0, 0.0, 0.0))))),
            ('attached_rotated_world', True, dict(locations=((0, (1.0, 0.0, 0.0)),), translation=(2.0, 0.0, 0.0))),
            ('attached_scale_and_translation', False, dict(locations=((0, (1.0, 0.0, 0.0)),), matrix_scale=3.0, translation=(2.0, 0.0, 0.0))),
            ('world_transform_from_encoded_successor', True, dict(locations=((0x8001, (10.0, 0.0, 0.0)), (0, (0.5, 0.0, 0.0))), matrix_scale=2.0)),
            ('second_player_after_first_misses', True, dict(first_position=(30.0, 0.0, 0.0), second_position=(0.0, 0.0, 0.0),
                players=((0, 0xAB680001), (33, 0xE5450002)))),
            ('second_player_after_none', True, dict(second_position=(0.0, 0.0, 0.0), players=((0, NONE), (33, 0xE5450002)))),
            ('later_effect_after_masked_or_zero', True, dict(effects=((0, 0.0, 0, 0), (1, 2.0, 4, 0), (33, 2.0, 0, 0)))),
            ('later_effect_after_spatial_miss', True, dict(effects=((0, 2.0, 0, 0), (33, 2.0, 0, 1)),
                locations=((unbound, (20.0, 0.0, 0.0)), (unbound, (1.0, 0.0, 0.0))))),
            ('authored_hammer_impact_inside', True, dict(effects=((0, radii['hammer_impact']['radius'], 0, 0),),
                locations=((unbound, (1.75, 0.0, 0.0)),))),
            ('authored_hammer_impact_outside', False, dict(effects=((0, radii['hammer_impact']['radius'], 0, 0),),
                locations=((unbound, (1.81, 0.0, 0.0)),))),
            ('authored_exterior_hammer_boundary', True, dict(effects=((0, radii['exterior_hammer']['radius'], 0, 0),),
                locations=((unbound, (351.0, 0.0, 0.0)),))),
        ):
            add(label, direct, expected, **values)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    assert digest(NEW_DEFAULT) == NEW_PIN
    constants, owners = reference(Xbe(NEW_DEFAULT), scratch)
    radii = authored_radii()
    inputs = cases(radii['effects'], deep_stack=True)
    prefixes = [copy.deepcopy(row) for row in inputs if row['entry'] == PARENT]
    for row in prefixes:
        row['return_pc'] = JOIN
    observed = physical(scratch, inputs, 'complete')
    handoffs = {row['id']: row for row in physical(scratch, prefixes, 'actual-item-miss')}
    empty_profiles = {'parent_empty', 'parent_negative_horizon', 'parent_empty_positive_horizon'}
    populated_profiles = {'parent_direct_world_location', 'parent_masked_effect', 'parent_later_effect_after_masked_or_zero'}
    raw_inputs = [copy.deepcopy(row) for row in observed if row['name'] in empty_profiles | populated_profiles]
    for row in raw_inputs:
        if row['name'] in populated_profiles:
            row['return_pc'] = 0x17A79D
    raw_records = physical(scratch, raw_inputs, 'actual-effect-entry')
    raw_comparisons = []
    for row in raw_records:
        prefix = handoffs[row['id']]
        preimages = {bank['address']: bank['after'] for bank in prefix['banks']}
        populated = row['name'] in populated_profiles
        assert row['completed'] == populated and (populated or row['boundary']['instruction'] == NEXT)
        raw_comparisons.append(dict(name=row['name'], populated=populated,
            before_gp=prefix['boundary_gp'], before_fp=prefix['after_fp'], before_xmm=prefix['returned_xmm'],
            before_eflags=prefix['returned_eflags'], after_gp=row['boundary_gp'], after_fp=row['after_fp'],
            after_xmm=row['returned_xmm'], after_eflags=row['returned_eflags'], live_x87=row['live_x87'],
            stores=row['writes'][len(prefix['writes']):],
            banks=[dict(address=bank['address'], before=preimages[bank['address']], after=bank['after']) for bank in row['banks']]))
    whole_raw = []
    visited = set()
    comparisons = []
    for row in observed:
        visited.update(row['executed_sites'])
        is_parent = row['entry'] == PARENT
        assert row['callee_entry']
        if is_parent:
            prefix = handoffs[row['id']]
            assert prefix['completed'] and prefix['callee_entry'] is None
            assert (prefix['boundary_gp'][0] & 255) == 0
            assert row['completed'] == row['expected'], row['name']
            assert row['completed'] or row['boundary']['instruction'] == NEXT
            assert (row['boundary_gp'][0] & 255) == 0
            assert [store['instruction'] for store in row['writes'] if store['address'] == DIAGNOSTIC] == [0x22CB93]
        else:
            prefix = None
            assert row['completed'] and (row['boundary_gp'][0] & 255) == row['expected'], row['name']
            assert not any(store['address'] == DIAGNOSTIC for store in row['writes'])
        preimages = {bank['address']: bank['after'] for bank in prefix['banks']} if prefix else {}
        stack = row['stack_address']
        if is_parent:
            stores = row['writes'][len(prefix['writes']):]
            whole_raw.append(dict(name=row['name'], expected=row['expected'],
                before_gp=prefix['boundary_gp'], before_fp=prefix['after_fp'], before_xmm=prefix['returned_xmm'],
                before_eflags=prefix['returned_eflags'], after_gp=row['boundary_gp'], after_fp=row['after_fp'],
                after_xmm=row['returned_xmm'], after_eflags=row['returned_eflags'], live_x87=row['live_x87'],
                stores=stores, location_calls=sum(event['instruction'] == 0x17A8BA for event in stores),
                banks=[dict(address=bank['address'], before=preimages[bank['address']], after=bank['after']) for bank in row['banks']]))
        comparisons.append(dict(name=row['name'], expected=row['expected'],
            before_fp=prefix['after_fp'] if prefix else row['before_fp'], after_fp=row['after_fp'],
            banks=[dict(address=bank['address'], before=preimages.get(bank['address'], bank['before']), after=bank['after'])
                for bank in row['banks'] if bank['address'] != stack]))
    source = ROOT / 'src/campaign/ai/native_campaign_save_effect_tu15.cpp'
    entry_source = ROOT / 'src/campaign/ai/native_campaign_save_effect_entry_tu15.cpp'
    loop_source = ROOT / 'src/campaign/ai/native_campaign_save_effect_loop_tu15.cpp'
    location_iterator = ROOT / 'src/gameplay/weapons/native_weapon_effect_dispatch_tu15.cpp'
    checker = ROOT / 'tests/native_campaign_save_effect_tu15_tests.cpp'
    iterator = ROOT / 'src/core/native_tu15_data_array_iteration.cpp'
    proofs = [source, entry_source, loop_source, location_iterator, checker, iterator, Path(__file__).resolve(), OBSERVER,
        ROOT / 'include/halo2/native_campaign_save_effect_tu15.hpp', ROOT / 'include/halo2/native_tu15_data_array_iteration.hpp',
        ROOT / 'include/halo2/native_campaign_save_effect_entry_tu15.hpp',
        ROOT / 'include/halo2/native_campaign_save_effect_loop_tu15.hpp',
        ROOT / 'src/gameplay/weapons/native_weapon_effect_location_iterator_kernel_tu15_internal.hpp',
        ROOT / 'src/gameplay/weapons/native_tu15_effect_slot_scan.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'include/halo2/source_effect_location_admission.hpp', ROOT / 'include/halo2/detail/physics_scalar_memory.hpp',
        ROOT / 'tools/validate_native_campaign_save_item_tu15.py', ROOT / 'tools/validate_native_campaign_save_projectile_tu15.py']
    source_hashes = {str(path.relative_to(ROOT)): digest(path) for path in proofs}
    fixture = scratch / 'effect-comparisons.json'
    fixture.write_text(json.dumps(dict(cases=comparisons, constants=constants.hex(), raw_cases=raw_comparisons,
        whole_raw_cases=whole_raw)))
    native_results = {}
    for label, options in (('optimized', ['-O2']), ('sanitizers', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer'])):
        executable = scratch / f'native-{label}'
        run(['c++', '-std=c++20', *options, '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
            '-fno-fast-math', '-ffp-contract=off', '-frounding-math', '-I', ROOT / 'include', '-I', ROOT / 'src',
            checker, source, entry_source, loop_source, location_iterator, iterator, '-o', executable])
        native_results[label] = run([executable, fixture])
        print(native_results[label], flush=True)
    assert source_hashes == {str(path.relative_to(ROOT)): digest(path) for path in proofs}
    report = dict(passed=True, reference='offline physical unchanged i386', original_image_sha256=NEW_PIN,
        owner_pins=OWNERS, direct_cases=len(inputs) - len(prefixes), item_miss_handoffs=len(prefixes),
        original_effect_vetoes=sum(row['entry'] == PARENT and row['expected'] for row in observed),
        original_next_provider_handoffs=sum(row['entry'] == PARENT and not row['expected'] for row in observed),
        original_sites={hex(entry): [len(visited.intersection(sites)), len(sites)] for entry, sites in owners.items()},
        authored_radius_inputs=radii, native_results=native_results, source_hashes=source_hashes,
        native_raw_entry_comparisons=len(raw_comparisons), native_raw_empty_returns=len(empty_profiles),
        native_raw_populated_loop_handoffs=len(populated_profiles),
        owned_scratch=str(scratch), retained_large_artifacts=[],
        typed_world_effect_profile=True, mounted_raw_caller_cases=sum(not row['location_calls'] for row in whole_raw),
        encoded_raw_caller_cases=sum(bool(row['location_calls']) for row in whole_raw),
        full_safety_predicate=False, production_binding=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
