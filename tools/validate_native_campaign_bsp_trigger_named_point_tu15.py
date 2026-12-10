#!/usr/bin/env python3
"""Compare the named Sanctum lift trigger with original CPU-produced parent matrices."""

import argparse
import copy
import json
import math
import os
import struct
from pathlib import Path

from audit_rendering import Cache
import validate_native_campaign_bsp_trigger_point_tu15 as unparented
from validate_native_campaign_map_player_creation_tu15 import (
    NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, Xbe, _Code, abi, digest, physical, run, words,
)

base = unparented.base
MAP = ROOT / 'assets/disc/maps/07b_forerunnership.map'
MAP_PIN = '90453a9e631875d271c67b60f96bd02a96b5b0e80fa74f295fff35576ab7de8a'
DEFINITION, MODEL, RENDER_MODEL = 0xf4d1129e, 0xf4d2129f, 0xf4d312a0
NAME_ORDINAL, TRIGGER_ORDINAL, NODE_NAME = 158, 71, 0x070008c6
DEFAULT, HIERARCHY = 0x1707a0, 0x170820
PINS = {
    DEFAULT: '74779002b574468de312aef48d332cfa8a3bb7c6aecf09967efd5302c63a61ea',
    HIERARCHY: '1364b304ac4f08d5d02535c9bcf4b99fc1062d8e2a741aa8af8427151018653f',
    0x144cf0: '05ac94ef080825455865b6c533c25833412a185ffb6b6473b1a662b99da078fc',
    0x1708f0: '62dd953a5dd01313bcbdf72f321ad467c1b7c4f5e4311d8c2d60f5f4d1c81896',
    0x145560: '3f83cab8ed77025312ffbb1c425a0c5907affa8c5be1f7f771e594601e251686',
}
RENDER, RENDER_NODES, POSES, BODY, POINT, ROOT_FRAME, MACH, HLMT, HLMT_NODES, NAMES = (
    0x1010000 + n for n in (0, 0x300, 0x400, 0x800, 0x1100, 0x1300, 0x1400, 0x1800, 0x1a00, 0x2000))
NODE_OFFSET, TAGS, HANDLE = 0x180, 0x1018000, 0x92d80001
STOP = base.foundation.participants.STOP


def reference(image, scratch):
    base.foundation.PINS.update(PINS)
    unparented.reference(image, scratch)
    metadata = scratch / 'metadata.json'
    layout = json.loads(metadata.read_text())
    code = _Code(image, '.text')
    for site in layout['sites']:
        ins = code.at(site['instruction'])
        if ins.mnemonic in ('movhps', 'movlps') and ins.op_str.startswith('qword ptr'):
            assert site['operands'][0]['bytes'] == 8
            site['operands'][0].update(read=False, write=True)
    metadata.write_text(json.dumps(layout))
    sections = (('.named_storage', 0x1010000, 0x3000), ('.named_tags', TAGS, 0x14000),
        ('.quaternion_signs', 0x45f000, 0x1000), ('.pose_flags', 0x56e000, 0x1000),
        ('.basis_epsilon', 0x46a0ec, 4))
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


def original_lift():
    assert digest(MAP) == MAP_PIN
    image = Cache(MAP)
    try:
        _, scenario = image.tag(image.scenario, 'scnr')
        volumes = image.block(scenario + 0x108, 0x44)
        name = image.block(scenario + 0x48, 0x24)[NAME_ORDINAL]
        assert image.string(name, 32) == 'sanctum_lift'
        assert struct.unpack_from('<hh', image.data, name + 0x20) == (7, 58)
        placement = image.block(scenario + 0xa8, 0x48)[58]
        palette, name_index = struct.unpack_from('<hh', image.data, placement)
        assert name_index == NAME_ORDINAL
        assert image.u32(image.block(scenario + 0xb0, 0x28)[palette] + 4) == DEFINITION
        _, machine = image.tag(DEFINITION, 'mach')
        assert image.u32(machine + 0x38) == MODEL
        _, hlmt = image.tag(MODEL, 'hlmt')
        assert image.u32(hlmt + 4) == RENDER_MODEL
        hlmt_nodes = image.block(hlmt + 0x78, 0x5c)
        assert len(hlmt_nodes) == 1 and image.u32(hlmt_nodes[0]) == NODE_NAME
        _, render = image.tag(RENDER_MODEL, 'mode')
        render_nodes = image.block(render + 0x48, 0x60)
        assert len(render_nodes) == 1 and image.u32(render_nodes[0]) == NODE_NAME
        source = volumes[TRIGGER_ORDINAL]
        assert struct.unpack_from('<HxxI', image.data, source + 4) == (NAME_ORDINAL, NODE_NAME)
        assert image.u32(scenario + 0x380) == 0
        return dict(volumes=b''.join(image.data[q:q + 0x44] for q in volumes),
            count=len(volumes), trigger=image.data[source:source + 0x44],
            machine=image.data[machine:machine + 0x3c], hlmt=bytearray(image.data[hlmt:hlmt + 0x80]),
            hlmt_nodes=image.data[hlmt_nodes[0]:hlmt_nodes[0] + 0x5c],
            render=bytearray(image.data[render:render + 0x50]),
            render_nodes=image.data[render_nodes[0]:render_nodes[0] + 0x60],
            placement=image.data[placement:placement + 0x48], position=struct.unpack_from('<3f', image.data, placement + 8),
            rotation=struct.unpack_from('<3f', image.data, placement + 0x14))
    finally:
        image.close()


def stock_poses(image, lift, scratch):
    banks = {
        SP - 0x600: bytearray(0x650), RENDER: bytearray(lift['render']), RENDER_NODES: lift['render_nodes'],
        POSES: bytes(32), BODY + NODE_OFFSET: bytes(52), unparented.LITERAL: image.read(unparented.LITERAL, 4),
        0x46a0ec: image.read(0x46a0ec, 4), 0x45f490: image.read(0x45f490, 16), 0x56e680: bytes(8),
    }
    struct.pack_into('<I', banks[RENDER], 0x4c, RENDER_NODES)
    struct.pack_into('<III', banks[SP - 0x600], 0x600, STOP, RENDER, POSES)
    initial = dict(id=0, name='authored_render_node_default', entry=DEFAULT, gameplay_entry=DEFAULT, return_pc=STOP,
        gp=[1, 2, 3, 4, SP, 6, 7, 8], eflags=0x202, before_fp=[0x27f, 0, 0x1f80], live_x87=[],
        banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())])
    observed = physical(scratch, [initial], 'original-1707a0-authored-render-node')[0]
    default = next(bytes.fromhex(bank['after']) for bank in observed['banks'] if bank['address'] == POSES)
    assert observed['completed'] and default[:16] == lift['render_nodes'][0x18:0x28]
    assert default[16:28] == lift['render_nodes'][0xc:0x18] and default[28:] == words(0x3f800000)
    placements = []
    for serial, (label, height, angle, scale) in enumerate((
        ('authored_static_bind_pose', 0, lift['rotation'][0], 1.0),
        ('raised_live_lift', 5.0, lift['rotation'][0], 1.0),
        ('reoriented_live_lift', 2.0, 0.81, 1.0),
        ('scaled_live_pose', 0, lift['rotation'][0], 0.5),
        ('wide_live_pose', 3.0, -0.65, 2.0),
        ('zero_scale_reject', 0, lift['rotation'][0], 0.0),
    )):
        sample = dict(banks)
        sample[SP - 0x600] = bytearray(banks[SP - 0x600])
        struct.pack_into('<IIII', sample[SP - 0x600], 0x600, STOP, RENDER, BODY + NODE_OFFSET, POSES)
        sample[POSES] = default[:28] + struct.pack('<f', scale)
        x, y, z = lift['position']
        sample[ROOT_FRAME] = struct.pack('<9f', math.cos(angle), math.sin(angle), 0, 0, 0, 1, x, y, z + height)
        placements.append(dict(initial, id=serial, name=label, entry=HIERARCHY, gameplay_entry=HIERARCHY,
            gp=[ROOT_FRAME + 12, ROOT_FRAME, ROOT_FRAME + 24, 4, SP, 6, 7, 8],
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(sample.items())]))
    results = []
    for spec in physical(scratch, placements, 'original-170820-live-parent-matrices'):
        assert spec['completed'] and all(pc in spec['executed_sites'] for pc in (0x144bf0, 0x144cf0, 0x145560))
        matrix = next(bytes.fromhex(bank['after']) for bank in spec['banks'] if bank['address'] == BODY + NODE_OFFSET)
        results.append((spec['name'], matrix))
    assert len({matrix for _, matrix in results}) == len(results)
    return results


def world_point(matrix, local):
    scale, fx, fy, fz, lx, ly, lz, ux, uy, uz, px, py, pz = struct.unpack('<13f', matrix)
    x, y, z = local
    return (px + scale * (fx * x + lx * y + ux * z), py + scale * (fy * x + ly * y + uy * z),
        pz + scale * (fz * x + lz * y + uz * z))


def inputs(image, scratch):
    lift = original_lift()
    poses = stock_poses(image, lift, scratch)
    seed = next(unparented.inputs(image))
    caller = physical(scratch, [dict(seed, return_pc=unparented.CALL)], 'actual-d796b-incoming-frame')[0]
    assert caller['completed'] and 0xd7958 in caller['executed_sites']
    source = {bank['address']: bytearray.fromhex(bank['after']) for bank in caller['banks']}
    args = caller['boundary_gp']
    args[0], args[7] = TRIGGER_ORDINAL, POINT
    source[unparented.VOLUMES] = lift['volumes']
    struct.pack_into('<II', source[base.SCENARIO], 0x108, lift['count'], unparented.VOLUMES)
    struct.pack_into('<II', source[base.SCENARIO], 0x380, 0, 0)
    struct.pack_into('<I', source[base.POOL], 0x38, 2)
    pool_rows = bytearray(24)
    struct.pack_into('<HBBII', pool_rows, 12, HANDLE >> 16, 0, 7, 0, BODY)
    source[base.RECORDS] = pool_rows
    names = bytearray(words(*([0xffffffff] * 0x280)))
    struct.pack_into('<I', names, NAME_ORDINAL * 4, HANDLE)
    struct.pack_into('<I', lift['hlmt'], 0x7c, HLMT_NODES)
    source.update({0x4eaba0: words(NAMES), NAMES: names, 0x4f0414: words(TAGS),
        TAGS + (DEFINITION & 0xffff) * 16: words(0x6d616368, DEFINITION, MACH, 0x3c),
        TAGS + (MODEL & 0xffff) * 16: words(0x686c6d74, MODEL, HLMT, 0x80),
        MACH: lift['machine'], HLMT: lift['hlmt'], HLMT_NODES: lift['hlmt_nodes']})
    row = lift['trigger']
    points = (('interior', (0.5, 0.5, 0.5)), ('origin', (0, 0, 0)), ('behind_x', (-0.25, 0.5, 0.5)),
        ('upper_x', (1.25, 0.5, 0.5)), ('behind_y', (0.5, -0.25, 0.5)), ('upper_y', (0.5, 1.25, 0.5)),
        ('behind_z', (0.5, 0.5, -0.25)), ('upper_z', (0.5, 0.5, 1.25)))
    rows = []
    for name, matrix in poses:
        for range_case, coords in points:
            banks = copy.deepcopy(source)
            body = bytearray(NODE_OFFSET + 52)
            struct.pack_into('<I', body, 0, DEFINITION)
            struct.pack_into('<H', body, 0x116, NODE_OFFSET)
            body[NODE_OFFSET:] = matrix
            banks[BODY] = body
            banks[POINT] = struct.pack('<3f', *world_point(matrix, unparented.point_at(row, coords)))
            serial = len(rows)
            rows.append(dict(id=serial, name=f'{name}_{range_case}', entry=unparented.CALL,
                gameplay_entry=unparented.ENTRY, return_pc=unparented.RETURN, gp=args, eflags=caller['returned_eflags'],
                before_fp=[0x27f | ((serial % 4) << 10), serial % 64, 0x1f80 | ((serial % 4) << 13) | serial % 64],
                live_x87=[], expects_node=True, inside=range_case == 'interior' and name != 'zero_scale_reject',
                banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())]))
    for miss in ('missing_model', 'empty_nodes', 'different_node'):
        candidate = copy.deepcopy(rows[0])
        candidate.update(id=len(rows), name=miss, expects_node=False, inside=False)
        target, offset, value = {'missing_model': (MACH, 0x38, 0xffffffff),
            'empty_nodes': (HLMT, 0x78, 0), 'different_node': (HLMT_NODES, 0, 0x07001234)}[miss]
        bank = next(item for item in candidate['banks'] if item['address'] == target)
        data = bytearray.fromhex(bank['before'])
        struct.pack_into('<I', data, offset, value)
        bank['before'] = data.hex()
        rows.append(candidate)
    return rows


def comparisons(image, scratch):
    fixtures = inputs(image, scratch)
    entries = physical(scratch, [dict(row, return_pc=unparented.ENTRY)
        for row in copy.deepcopy(fixtures)], 'actual-named-trigger-call-entry')
    results = []
    for first, row in zip(entries, physical(scratch, fixtures, 'original-named-owner-through-return'), strict=True):
        assert first['completed'] and row['completed'] and unparented.CALL in first['executed_sites']
        visits = set(row['executed_sites'])
        assert 0x1708f0 in visits and 0x11ecdd in visits
        assert (0x11eb47 in visits) == (0x145560 in visits) == row['expects_node'], row['name']
        assert (row['boundary_gp'][0] & 0xff) == row['inside'], row['name']
        if row['name'].startswith('zero_scale'):
            assert 0x11ebeb not in visits
        old = {bank['address']: bank['after'] for bank in first['banks']}
        results.append(dict(name=row['name'], start=abi(first), end=abi(row), boundary=0,
            inside=row['inside'], node=row['expects_node'], stores=row['writes'][len(first['writes']):],
            banks=[dict(bank, before=old[bank['address']]) for bank in row['banks']]))
    return results


DRIVER = base.DRIVER.replace(
    'campaign/native_campaign_bsp_pre_switch_objects_tu15.hpp',
    'campaign/native_campaign_bsp_trigger_named_point_tu15.hpp',
).replace(
    'native_campaign_bsp_pre_switch_objects_tu15::run(memory, state, *state.floating_point, services, observe);',
    '''using namespace native_campaign_bsp_trigger_named_point_tu15;
            const SourcePhysicsContactRuntimeCall call{point::call_site, point::entry, false};
            if (row == rows.front()) {
                const auto original = memory.banks;
                w(memory, {}, 0, 0x100800cu, 2u, 0x9999u);
                const auto invalid = memory.banks;
                check(!try_run(memory, call, state, *state.floating_point, services, observe), "stale named handle admitted");
                check(memory.banks == invalid && stores.empty(), "stale parent decline mutated memory");
                compare(state, row.at("start"));
                memory.banks = original;
            }
            check(try_run(memory, call, state, *state.floating_point, services, observe), "named trigger declined");''',
).replace('BSP pre-switch object comparisons', 'named BSP trigger comparisons')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    proof = (Path(__file__).resolve(), OBSERVER, Path(unparented.__file__).resolve(),
        Path(unparented.continuation.__file__).resolve(), Path(unparented.continuation.queries.__file__).resolve(),
        Path(base.__file__).resolve(), Path(base.foundation.__file__).resolve(),
        Path(base.foundation.participants.__file__).resolve(), *(ROOT / source for source in (
            'src/campaign/native_campaign_bsp_trigger_named_point_tu15.hpp',
            'src/campaign/native_campaign_bsp_trigger_point_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
            'src/physics/runtime/native_tu15_basis_matrix.hpp',
            'src/physics/runtime/native_tu15_basis_matrix_systems.hpp',
            'src/physics/runtime/native_tu15_matrix_leaves.hpp',
            'src/physics/runtime/native_tu15_aim_clusters_systems.hpp',
            'tools/audit_rendering.py', 'tools/validate_native_campaign_ai_save_timer_tu15.py',
            'tools/validate_native_campaign_save_pending_tu15.py')))
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    reference(image, scratch)
    rows = comparisons(image, scratch)
    data, driver = scratch / 'named-trigger-point.json', scratch / 'named-trigger-point.cpp'
    data.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        executable = scratch / f'named-trigger-point-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, '-o', executable])
        results[label] = run([executable, data])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_caller=hex(unparented.CALL),
        original_return=hex(unparented.RETURN), original_owners={hex(k): v for k, v in (unparented.PINS | PINS).items()},
        authored_map=str(MAP.relative_to(ROOT)), authored_map_sha256=MAP_PIN, volume=TRIGGER_ORDINAL,
        object_name='sanctum_lift', name_ordinal=NAME_ORDINAL, placement_ordinal=58,
        definition=hex(DEFINITION), model=hex(MODEL), render_model=hex(RENDER_MODEL),
        node=hex(NODE_NAME), node_ordinal=0, original_produced_pose_matrices=6, complete_returns=len(rows),
        node_matches=sum(row['node'] for row in rows), inside=sum(row['inside'] for row in rows),
        ordered_stores=sum(len(row['stores']) for row in rows), source_hashes=pins, native_results=results,
        owned_scratch=str(scratch), retained_large_artifacts=[], world_source_edited=False, authored_inter_bsp_pair=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
