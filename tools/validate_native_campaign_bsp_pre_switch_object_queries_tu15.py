#!/usr/bin/env python3
"""Compare BSP pre-switch object queries and the resulting original writes."""

import argparse
import copy
import json
import os
import struct
from pathlib import Path

import validate_native_campaign_bsp_pre_switch_objects_tu15 as parent
from validate_native_campaign_map_player_creation_tu15 import (
    NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, Xbe, abi, digest, physical, run, words,
)

PLACEMENTS = parent.RECORDS + 0x2600
DESCRIPTORS = 0x474b90
PINS = {
    0xd77a0: '876084c3728e1dda9e5914368afd7e5d84f82735cfbb4be53a35807d51d11024',
    0xd7a20: '1d5461b54ae6ed06aba9d020020b7d50fcefa9289f9ced0cda42538ce041f89b',
    0xc0b60: '9a1fc3e9ff6ab1e82014f7622a81d71e2cc5a7d024ac161a889a9a8b7f8d6159',
    0xbcdf0: 'dc05250f949e327711a43c5ceb1588e14451b4ade6b8c87a582575e7d1447b05',
}


def reference(image, scratch):
    parent.foundation.PINS.update(PINS)
    parent.reference(image, scratch)
    assert struct.unpack('<IIII', image.read(0xd7a8c, 16)) == (0xd7a84, 0xd7a52, 0xd7a63, 0xd7a6f)
    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    link = linker.read_text().rstrip()[:-1]
    linker.write_text(link + ' .reconnect_owner 0x4ea000:{*(.reconnect_owner)}}\n')
    with assembly.open('a') as output:
        output.write('.section .reconnect_owner,"aw"\n.space 0x1000\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])


def inputs(image):
    seed = next(row for row in parent.inputs(image) if row['name'] == 'admitted_attachment_provider')
    types = image.read(DESCRIPTORS, 20)
    scenarios = (
        ('registered_vehicle_controlled', 1, -1, 4, 5, 0x91820000, 0x00000080, True, parent.RET, False, True),
        ('registered_vehicle_already_reassociated', 1, -1, 4, 5, 0x91820000, 0x08000180, True, parent.RET, True, True),
        ('forced_school_vehicle_reconnected', 1, -1, 4, 5, 0x91820000, 0x08000080, True, parent.RET, True, True),
        ('placement_ordinal_member', 1, 1, 4, 5, -1, 0x00000000, True, parent.RET, False, True),
        ('placement_ordinal_miss_stays_unmodified', 1, 1, 4, 5, -1, 0x00000080, False, parent.RET, False, False),
        ('placement_mask_member', 1, 2, 4, 5, -1, 0x08000180, True, parent.RET, True, True),
        ('placement_mask_miss_retires', 1, 2, 4, 5, -1, 0x00000000, False, 0xd77f0, False, False),
        ('vehicle_placement_index_outside_count', 1, -1, 6, 5, 0x91820000, 0x00000080, False, parent.RET, False, True),
        ('vehicle_negative_placement_index', 1, -1, -1, 5, 0x91820000, 0x00000080, False, parent.RET, False, True),
        ('weapon_controlling_flag', 2, -1, 4, 5, -1, 0x00000080, True, parent.RET, False, True),
        ('weapon_unset_controlling_flag', 2, -1, 4, 5, -1, 0x00000080, False, parent.RET, False, False),
        ('native_kind_without_placement', 4, -1, 0, 0, -1, 0x00000080, True, parent.RET, False, True),
        ('default_membership_outside_switch', 1, 0x7f, 1, 5, 0x91820000, 0x00000080, True, parent.RET, False, True),
        ('spherical_membership_requires_real_provider', 1, 0, 4, 5, -1, 0x00000080, True, 0xd79a0, False, False),
    )
    member = reconnect = None
    for idx, (name, kind, mode, index, count, controller, flags, membership, terminal, disconnect, recalc) in enumerate(scenarios):
        row = copy.deepcopy(seed)
        banks = {bank['address']: bytearray.fromhex(bank['before']) for bank in row['banks']}
        descriptor = struct.unpack_from('<I', types, kind * 4)[0]
        data = image.read(descriptor, 16)
        offset, _, stride = struct.unpack_from('<hhh', data, 10)
        banks[DESCRIPTORS], banks[descriptor] = types, data
        if offset >= 0:
            struct.pack_into('<II', banks[parent.SCENARIO], offset, count, PLACEMENTS)
        placement = bytearray(count * stride if count else 4)
        if 0 <= index < count:
            struct.pack_into('<H', placement, index * stride + 0x2c, 0 if membership else 3)
            struct.pack_into('<H', placement, index * stride + 0x26, int(membership))
        body = banks[parent.BODIES]
        banks[parent.RECORDS][3] = kind
        struct.pack_into('<III', body, 4, flags, 0xffffffff, 0xffffffff)
        struct.pack_into('<IIh', body, 0x10, 0xffffffff, 0xffffffff, -1)
        struct.pack_into('<h', body, 0x1a, index)
        body[0xaa:0xac] = bytes((kind, 1))
        body[0xb0] = mode & 0xff
        body[0x12c] = 8 if membership else 0
        struct.pack_into('<I', body, 0x13c, controller & 0xffffffff)
        banks[PLACEMENTS] = placement
        banks[0x4eabc4] = words(0)
        row = dict(row, id=idx, name=name, return_pc=terminal, disconnect=disconnect, recalc=recalc,
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())])
        if name == 'placement_ordinal_member':
            member = row
        if name == 'forced_school_vehicle_reconnected':
            reconnect = row
        yield row
    assert member is not None and reconnect is not None
    # Extra rows are declared live object links. The root still uses the same
    # authenticated vehicle placement descriptor and original pre-switch call.
    # Each tuple gives kind, parent, first child, next sibling, and player id.
    graphs = (
        ('controlled_child', ((0, 0, None, None, 0x91630000),), 2, 0),
        ('uncontrolled_child_with_parent', ((0, 0, None, None, -1),), 2, 1),
        ('controlled_following_sibling', ((0, 0, None, 2, -1), (1, 0, None, None, 0x91630000)), 3, 1),
        ('controlled_grandchild', ((2, 0, 2, None, -1), (1, 1, None, None, 0x91630000)), 3, 0),
        ('control_in_linked_parent_chain', ((2, 2, None, None, -1), (4, 3, None, None, -1),
            (1, None, None, None, 0x91630000)), 2, 2),
    )
    def datum(index):
        return 0xffffffff if index is None else ((0x9181 + index) << 16) | index

    for idx, (name, records, control_calls, parent_checks) in enumerate(graphs, start=len(scenarios)):
        banks = {bank['address']: bytearray.fromhex(bank['before']) for bank in member['banks']}
        bodies = banks[parent.BODIES]
        rows = banks[parent.RECORDS]
        struct.pack_into('<I', bodies, 0x10, datum(1))
        for n, (kind, ancestor, child, sibling, player) in enumerate(records, start=1):
            body = bytearray(0x1a0)
            struct.pack_into('<III', body, 0xc, datum(sibling), datum(child), datum(ancestor))
            body[0xaa:0xac] = bytes((kind, 0xff))
            struct.pack_into('<I', body, 0x13c, player & 0xffffffff)
            bodies.extend(body)
            rows.extend(struct.pack('<HBBII', 0x9181+n, 0, kind, 0, parent.BODIES+n*0x1a0))
        struct.pack_into('<I', banks[parent.POOL], 0x38, 1 + len(records))
        yield dict(member, id=idx, name=name, expected_control_calls=control_calls,
            expected_parent_checks=parent_checks,
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())])

    banks = {bank['address']: bytearray.fromhex(bank['before']) for bank in reconnect['banks']}
    owner = PLACEMENTS + 0x600
    banks[0x4eabc4] = words(owner)
    banks[owner] = b'\x01'
    yield dict(reconnect, id=len(scenarios)+len(graphs), name='live_scope_reconnect_call',
        return_pc=0xba630, recalc=False,
        banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())])


def comparisons(image, scratch):
    rows = list(inputs(image))
    starts = {row['id']: row for row in physical(scratch, [dict(row, return_pc=parent.ENTRY)
        for row in copy.deepcopy(rows)], 'genuine-pre-switch-entry')}
    results = []
    for row in physical(scratch, rows, 'full-active-object-pre-switch-results'):
        first = starts[row['id']]
        terminal = row['return_pc']
        visits = set(row['executed_sites'])
        assert first['completed'] and row['completed'] and 0xd77a0 in visits and 0xd7a20 in visits
        if terminal != 0xd79a0:
            assert 0xc0b60 in visits and 0xbcdf0 in visits
        if 'expected_control_calls' in row:
            calls = sum(store['instruction'] == 0xc0b60 for store in row['writes'])
            assert calls == row['expected_control_calls'], (row['name'], calls)
            assert (0xc0bf0 in visits) == bool(row['expected_parent_checks']), row['name']
            if row['expected_parent_checks'] > 1:
                assert 0xc0c4a in visits, row['name']
        assert (0xd7498 in visits) == row['disconnect']
        assert (0xd74cb in visits) == row['recalc']
        starts_by_address = {bank['address']: bank['after'] for bank in first['banks']}
        banks = {bank['address']: bytes.fromhex(bank['after']) for bank in row['banks']}
        assert struct.unpack('<hH', banks[parent.STATE]) == (0 if terminal == parent.RET else -1, 0x7ace)
        results.append(dict(name=row['name'], start=abi(first), end=abi(row),
            boundary=0 if terminal == parent.RET else terminal,
            stores=row['writes'][len(first['writes']):],
            banks=[dict(bank, before=starts_by_address[bank['address']]) for bank in row['banks']]))
    return results


DRIVER = parent.DRIVER.replace(
    'campaign/native_campaign_bsp_pre_switch_objects_tu15.hpp',
    'campaign/native_campaign_bsp_pre_switch_object_queries_tu15.hpp',
).replace(
    '{0xd77a0u,0xd7424u},{0xd7a20u,0xd744bu}};',
    '{0xd77a0u,0xd7424u},{0xd7a20u,0xd744bu},{0xc0b60u,0xd7455u},{0xd79a0u,0xd7a59u},{0xba630u,0xd74b5u},{0xd77f0u,0xd7506u}};',
).replace(
    'auto call, auto &, const auto &)',
    'auto call, auto &abi, const auto &observer)',
).replace(
    '            throw Child{call.target};',
    '''            if (native_campaign_bsp_pre_switch_object_queries_tu15::try_run(
                    owner, call, abi, *abi.floating_point, services, observer))
                return;
            throw Child{call.target};''',
).replace('BSP pre-switch object comparisons', 'active BSP pre-switch object comparisons')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    proof = (Path(__file__).resolve(), OBSERVER, Path(parent.__file__).resolve(),
        Path(parent.foundation.__file__).resolve(), Path(parent.foundation.participants.__file__).resolve(), *(ROOT / path for path in (
            'src/campaign/native_campaign_bsp_pre_switch_objects_tu15.hpp',
            'src/campaign/native_campaign_bsp_pre_switch_object_queries_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
            'src/physics/runtime/native_tu15_object_scan.hpp',
            'src/gameplay/objects/native_tu15_object_body_raw_frame.hpp',
            'include/halo2/native_tu15_object_scan_kernel.hpp',
            'include/halo2/native_tu15_object_body_kernel.hpp',
            'tools/validate_native_campaign_ai_save_timer_tu15.py',
            'tools/validate_native_campaign_save_pending_tu15.py')))
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    reference(image, scratch)
    rows = comparisons(image, scratch)
    data, driver = scratch / 'active-pre-bsp.json', scratch / 'active-pre-bsp.cpp'
    data.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        executable = scratch / f'active-pre-bsp-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, '-o', executable])
        results[label] = run([executable, data])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_caller='0x11e94b',
        original_owners={hex(k): v for k, v in (parent.PINS | PINS).items()},
        complete_active_returns=[row['name'] for row in rows if not row['boundary']],
        retained_child_boundaries=[dict(case=row['name'], target=hex(row['boundary'])) for row in rows if row['boundary']],
        ordered_stores=sum(len(row['stores']) for row in rows), source_hashes=pins, native_results=results,
        owned_scratch=str(scratch), retained_large_artifacts=[], world_source_edited=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
