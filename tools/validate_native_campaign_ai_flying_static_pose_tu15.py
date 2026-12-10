#!/usr/bin/env python3
"""Observe the original flight animation sample from a populated pose graph."""

import argparse
import copy
import hashlib
import json
import os
from pathlib import Path
import struct

import validate_native_campaign_ai_flying_special_tu15 as special


ROOT_SAMPLE = 0x1D4200
BASIS = 0x144BF0


def inputs(image, scan, sample_entry, registered_frame=False):
    p = special.publication
    shape = 'framed_animation_request' if registered_frame else 'animation_request'
    rows = [row for row in special.empty_graph_cases(image, scan) if row['shape'] == shape]
    for index, row in enumerate(rows):
        def put(address, fmt, *values):
            special.flying.write(row, address, struct.pack('<' + fmt, *values))

        graph = p.BASE + 0x5400
        modes, classes, types, actions, animation, pose = (
            graph + offset for offset in (0xC0, 0x100, 0x120, 0x160, 0x180, 0x200))
        put(graph + 0x34, 'II', 2, modes)
        put(graph + 0x30, 'I', animation)
        put(graph + 0xB8, 'I', pose)
        for slot, key in enumerate((0x06000542, 0x0F000545)):
            put(modes + slot*0x14, 'III', key, 1, classes)
        put(classes, 'III', 0x07000083, 1, types)
        put(types, 'III', 0x030000D9, 1, actions)
        put(actions, 'II', 0x0400000C, 0x0000FFFF)
        put(animation + 0x14, 'H', 30)
        put(animation + 0x18, 'B', 1)
        put(animation + 0x2C, 'H', 0)
        put(animation + 0x30, 'I', 0xFFFFFFFF)
        put(pose, '4h4f', 0, 0, 0, 32767, .25, -.5, .75, 1.)
        # The root request resolves a real render definition. Keep the
        # camera origin on its existing no-named-marker path.
        put(p.BASE + 0x5800 + 0x38, 'I', 30)
        put(p.BASE + 0x5C00 + 0x58, 'I', 0)
        row['empty_graph'] = False
        row['stop_before_entries'] = sorted(set(row['stop_before_entries']) | ({ROOT_SAMPLE} if sample_entry else set()))
        row.update(id=index, name=row['name'].replace('empty_graph', 'populated_static_pose'),
                   terminal_stack_words=5 if sample_entry else 0, max_steps=32000)
    return rows


def sample_banks(row, image, stack, output):
    identity_word = image.read(0x474D38, 4)
    identity = int.from_bytes(identity_word, 'little')
    orientation = ((stack - 4) & ~15) - 0x20
    row['banks'].extend(dict(address=address, before=data.hex()) for address, data in (
        (0x474D38, identity_word), (identity, image.read(identity, 32)),
        (output, bytes([0xA5])*0x34), (orientation, bytes([0xA5])*0x20)))
    row['banks'].sort(key=lambda bank: bank['address'])
    row.update(static_root_output=output, static_root_orientation=orientation)


def root_sample_cases(entering, image):
    rows = []
    for observed in entering:
        arguments = struct.unpack('<5I', bytes.fromhex(observed['terminal_stack']))
        for label, quaternion in (('axial', (0, 0, 0, 32767)), ('mixed', (-2997, 3971, -517, 20890))):
            row = copy.deepcopy(observed)
            row['banks'] = [dict(address=bank['address'], before=bank['after']) for bank in observed['banks']]
            special.flying.write(row, special.publication.BASE + 0x5600, struct.pack('<4h', *quaternion))
            sample_banks(row, image, observed['boundary_gp'][4], observed['boundary_gp'][3])
            row.update(id=len(rows), name=observed['name']+'_'+label, entry=ROOT_SAMPLE,
                       gp=observed['boundary_gp'], xmm=observed['boundary_xmm'], before_fp=observed['after_fp'],
                       matrix=arguments[1], source=arguments[2], stack_arguments=list(arguments[3:]),
                       stop_before_entries=[], terminal_stack_words=0, max_steps=500,
                       observe_static_pose_top_reset=True)
            rows.append(row)
    return rows


def observe_animation_outputs(row, image):
    frame = row['origin'] - 0x154
    # The later 112090/1D4200 frame reuses the first chooser's local bank.
    # Only the sampled handle crosses that call's return.
    chooser = row.pop('chooser_words')
    row['banks'] = [bank for bank in row['banks'] if bank['address'] != chooser]
    live_banks = {bank['address']: bank for bank in row['banks']}

    def stack(offset, size):
        address = frame + offset
        if address in live_banks:
            assert len(bytes.fromhex(live_banks[address]['before'])) == size
        else:
            row['banks'].append(dict(address=address, before=(bytes([0xA5])*size).hex()))

    for offset, size in ((0x13, 1), (0x14, 0x10), (0x24, 12), (0x30, 4), (0x54, 12)):
        stack(offset, size)
    stack(0x38, 16 if row['action'] == 6 else 12)
    identity = int.from_bytes(image.read(0x474D38, 4), 'little')
    up = int.from_bytes(image.read(0x474D10, 4), 'little')
    for address, size in ((0x474D38, 4), (identity, 32), (0x474D10, 4), (up, 12), (0x449FD4, 4)):
        row['banks'].append(dict(address=address, before=image.read(address, size).hex()))
    row['banks'].sort(key=lambda bank: bank['address'])
    row.update(observe_static_pose_top_reset=True, animated_return=True)


def distinct_pose_inputs(row):
    graph = special.publication.BASE + 0x5400
    actions, animations, poses = graph + 0x160, graph + 0x220, graph + 0x300

    def put(address, fmt, *values):
        special.flying.write(row, address, struct.pack('<' + fmt, *values))

    put(graph+0x2C, 'II', 2, animations)
    put(graph+0xB8, 'I', poses)
    put(graph+0x124, 'I', 3)
    put(actions, '6I', 0x0400000C, 0x0000FFFF, 0x0400069D, 0x0001FFFF, 0x05000049, 0x0001FFFF)
    for index in (0, 1):
        animation = animations + index*0x6C
        put(animation+0x14, 'H', 30)
        put(animation+0x18, 'B', 1)
        put(animation+0x2C, 'H', index)
        put(animation+0x30, 'I', 0xFFFFFFFF)
    put(poses, '4h4f', 0, 0, 0, 32767, .25, -.5, .75, 1.)
    put(poses+24, '4h4f', -2997, 3971, -517, 20890, .375, -.25, .625, 1.)
    row['name'] += '_distinct_roots'


def registered_frame_inputs(rows):
    p = special.publication
    varied = []
    for row in rows:
        alternative = copy.deepcopy(row)

        def put(address, fmt, *words):
            special.flying.write(alternative, address, struct.pack('<' + fmt, *words))

        put(p.FIRING + p.GOAL6*0x20 + 0xC, 'H', 3)
        put(p.search.FRAMES + 3*16, 'I', p.UNIT)
        put(p.search.FRAMES + 3*16 + 6, 'h', 1)
        put(p.search.FRAMES + 3*16 + 0xA, 'bB', 1, 1)
        put(p.search.BODY + 0x114, 'HH', 0x68, 0x400)
        put(p.search.BODY + 0x434, '13f', 1.75, 0., 1., 0., -1., 0., 0., 0., 0., 1., .125, -.25, .375)
        distinct_pose_inputs(alternative)
        alternative.update(name=alternative['name']+'_registered_frame_3', frame_variant=3)
        row['frame_variant'] = 0
        varied.extend((row, alternative))
    return [dict(row, id=index) for index, row in enumerate(varied)]


def reference_metadata(image, extra_owners=(), extra_calls=()):
    f, p, route = special.flying, special.publication, special.route
    ref = p.reference
    owners = tuple(dict.fromkeys((*p.ENTRIES, *route.floor.geometry.OWNERS, f.ORIGIN, f.MARKER_REQUEST,
                               0xBACD0, 0xFC510, 0x144910, 0x145560, 0x1E11B0, 0x1E1200,
                               route.physics_origin.PHYSICS_ORIGIN, route.physics_origin.WORLD_POINT, f.ROUTE,
                               route.TRAVERSE, route.ROOT_OBJECT, 0x218780, 0x218880, 0x26C7A0, 0x26C800,
                               0x2A73D0, 0x30BD0, 0x1ECC40, special.ANIMATION, special.MARKER_FRAME,
                               special.SAMPLE_ANIMATION, special.CHOOSE_ANIMATION, 0x1D45A0, 0x1E3150,
                               0x1E5810, 0x1E3420, 0x1E33D0, 0x2A0100, 0x1E5FB0, 0x1E5F20, 0x1E5E40,
                               ROOT_SAMPLE, 0x1D4170, 0x1E5BA0, 0x1E5B30, 0x1E5C80, 0x144BF0, 0x144090,
                               0x218960, 0x218A40, 0x145140, 0x145200, 0x1452F0, 0x218FE0, *extra_owners)))
    meta = ref.metadata(image, owners)
    meta['sites'] = list({row['instruction']: row for row in meta['sites']}.values())
    for site in meta['sites']:
        if site['bytes'].startswith('0f18'):
            site['operands'] = []
    meta['trace_calls'] = [dict(entry=entry, arguments=count, gp=True) for entry, count in (
        (special.ANIMATION, 10), (special.MARKER_FRAME, 3), (special.SAMPLE_ANIMATION, 4),
        (special.CHOOSE_ANIMATION, 6), (ROOT_SAMPLE, 4), (0x1D4170, 3),
        (0x144BF0, 0), (0x144090, 0), (0x145560, 1), (0x218A40, 0), *extra_calls)]
    return meta


def physical(scratch, image, scan, sample_entry, root_direct=False, basis_entry=False,
             animated_return=False, distinct_roots=False, registered_frame=False):
    p = special.publication
    ref = p.reference
    code = ref._Code(image, '.text')
    assert code.at(0x112145).operands[0].imm == ROOT_SAMPLE
    assert code.at(0x1D422C).operands[0].imm == 0x1D4170
    assert code.at(0x279F7B).operands[0].imm == BASIS
    meta = reference_metadata(image)
    cases = inputs(image, scan, sample_entry or root_direct, registered_frame)
    if registered_frame:
        cases = registered_frame_inputs(cases)
        for source, target in ((0x2A8521, 0x218A40), (0x218AB5, 0x1452F0), (0x218AC7, 0x218FE0)):
            assert code.at(source).operands[0].imm == target
    if basis_entry:
        for row in cases:
            frame = row['origin'] - 0x154
            sample_banks(row, image, frame-0x20C, frame-0x1B0)
            row['banks'].append(dict(address=0x474D10, before=image.read(0x474D10, 4).hex()))
            row['banks'].sort(key=lambda bank: bank['address'])
            row['stop_before_entries'].append(BASIS)
            row.update(terminal_stack_words=1, observe_static_pose_top_reset=True)
    if distinct_roots:
        for row in cases:
            distinct_pose_inputs(row)
    animated_return = animated_return or distinct_roots or registered_frame
    if animated_return:
        for row in cases:
            observe_animation_outputs(row, image)
    if scan and root_direct:
        cases = [dict(row, id=index, before_fp=list(fp), name=f'{row["name"]}_profile{index%7}')
                 for index, (row, fp) in enumerate((row, fp) for row in cases for fp in p.FP_PROFILES)]
    owned = ref.prepare(image, meta, scratch)
    rows = ref.physical(owned, cases, 'static-animation')
    for row in rows:
        sites = set(row['executed_sites'])
        terminal = ROOT_SAMPLE if sample_entry or root_direct else BASIS if basis_entry else ref.STOP
        assert row['completed'] and row['stopped_at'] == terminal, row['name']
        assert {0x27A001, 0x279F65, 0x1120F7, 0x112145} <= sites, row['name']
        if sample_entry or root_direct:
            words = struct.unpack('<5I', bytes.fromhex(row['terminal_stack']))
            assert words == (0x11214A, row['animation_manager'], 0x0000FFFF, 0, p.BASE+0x5C00), row['name']
        elif basis_entry:
            assert {0x1D422C, 0x1E5C06, 0x1E5C0E, 0x1D4238, 0x1D4276, 0x279F7B} <= sites, row['name']
            assert row['after_fp'][1] & 0x3800 == 0 and row['static_pose_x87_tags'] == 0, row['name']
            assert row['terminal_stack'] == struct.pack('<I', 0x279F80).hex(), row['name']
            sample, = (call for call in row['calls'] if call['entry'] == ROOT_SAMPLE)
            assert sample['gp'][3:5] == [row['static_root_output'], row['origin']-0x154-0x20C], row['name']
        else:
            assert {0x1D4238, 0x279F8D, 0x27A02A, 0x27A0F4, 0x2011E7} <= sites, row['name']
            assert sum(call['entry'] == ROOT_SAMPLE for call in row['calls']) == 2, row['name']
            if animated_return:
                assert {0x279F7B, 0x27A03F, 0x27A054, 0x27A069, 0x27A085} <= sites, row['name']
                assert {0x27A0DD, 0x2A86D0}.isdisjoint(sites), row['name']
                mode_sites = {0x2A86B9, 0x2A86C6} if row['action'] == 4 else {0x2A8521, 0x2A853E, 0x2A860A, 0x2A8618}
                assert mode_sites <= sites, row['name']
                assert (0x2A88D5 in sites) == (row['action'] == 6), row['name']
                assert any(w['instruction'] == 0x2A88FE and w['written'] == '01' for w in row['writes']), row['name']
                handles = [call['arguments'][1] for call in row['calls'] if call['entry'] == ROOT_SAMPLE]
                varied = row.get('frame_variant') == 3
                assert handles == [0x0001FFFF if distinct_roots or varied else 0x0000FFFF, 0x0000FFFF], row['name']
                assert row['static_pose_x87_tags'] == 0 and row['after_fp'][1] & 0x3800 == 0, row['name']
                if registered_frame:
                    assert {0x218AB5, 0x145355, 0x14537C, 0x1453A4, 0x218AC7, 0x219013, 0x2A85E0} <= sites, row['name']
                    assert (0x145313 in sites) == varied, row['name']
                    frame_call, = [call for call in row['calls'] if call['entry'] == 0x218A40]
                    frame = row['origin'] - 0x154
                    assert frame_call['gp'][0] & 0xFFFF == row['frame_variant'], row['name']
                    assert frame_call['gp'][3:5] == [frame+0x38, frame-4] and frame_call['gp'][7] == frame+0x48, row['name']
    if root_direct:
        rows = ref.physical(owned, root_sample_cases(rows, image), 'direct-static-root')
        for row in rows:
            sites = set(row['executed_sites'])
            assert row['completed'] and row['stopped_at'] == ref.STOP, row['name']
            assert {0x1D422C, 0x1E5C06, 0x1E5C0E, 0x1D4238, 0x1D4276} <= sites and 0x1D41E8 not in sites, row['name']
            assert row['after_fp'][1] & 0x3800 == 0 and row['static_pose_x87_tags'] == 0, row['name']
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--scan', action='store_true')
    boundary = parser.add_mutually_exclusive_group()
    boundary.add_argument('--sample-entry', action='store_true')
    boundary.add_argument('--root-direct', action='store_true')
    boundary.add_argument('--basis-entry', action='store_true')
    boundary.add_argument('--animated-return', action='store_true')
    boundary.add_argument('--distinct-roots', action='store_true')
    boundary.add_argument('--registered-frame', action='store_true')
    args = parser.parse_args()
    p = special.publication
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = p.Xbe(p.NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == p.NEW_PIN
    rows = physical(scratch, image, args.scan, args.sample_entry, args.root_direct, args.basis_entry,
                    args.animated_return, args.distinct_roots, args.registered_frame)
    fixture = special.navigation.fixture_file(scratch/'static-flight.json', 'flying-special-v1', rows)
    args.output.mkdir(parents=True, exist_ok=True)
    report = dict(original_sha256=p.NEW_PIN, cases=len(rows), sample_entry=args.sample_entry, root_direct=args.root_direct,
                  basis_entry=args.basis_entry, animated_return=args.animated_return or args.distinct_roots or args.registered_frame,
                  distinct_roots=args.distinct_roots, registered_frame=args.registered_frame,
                  original_instructions=sum(row['original_instructions'] for row in rows),
                  fixture_sha256=hashlib.sha256(fixture.read_bytes()).hexdigest(), scratch=str(scratch))
    (args.output/'physical.json').write_text(json.dumps(report, indent=2)+'\n')


if __name__ == '__main__':
    main()
