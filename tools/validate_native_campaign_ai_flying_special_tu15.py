#!/usr/bin/env python3
"""Observe original flying action selection and its animation-provider handoff."""

import argparse
import copy
import hashlib
import json
import os
from pathlib import Path
import struct

import validate_native_campaign_ai_flying_navigation_tu15 as navigation


route = navigation.route
flying = route.flying
publication = flying.publication
ANIMATION = 0x279FB0
MARKER_FRAME, SAMPLE_ANIMATION, CHOOSE_ANIMATION = 0x279F50, 0x112090, 0x1D46A0


def inputs(image, scan):
    p = publication
    seeds = [row for row in route.inputs(image, scan) if row['shape'] == 'clear']
    rows = []
    shapes = ((4, 'missing_property'), (4, 'forbidden_property'), (4, 'unflagged_goal'),
              (4, 'animation_request'), (6, 'vertical_goal'), (6, 'animation_request'),
              (6, 'framed_animation_request'))
    for seed in seeds:
        for action, label in shapes:
            row = copy.deepcopy(seed)
            publishing = row['entry'] == 0x26C3C0
            if publishing and label == 'unflagged_goal':
                continue
            request = label.endswith('animation_request')

            def put(address, fmt, *values):
                flying.write(row, address, struct.pack('<' + fmt, *values))

            actor = p.Scene.row(p.ACTOR)
            goal = p.GOAL4 if action == 4 else p.GOAL6
            definition = p.FIRING + goal * 0x20
            if publishing:
                row['source'] = goal
            put(actor + 0x229, 'B', 1)
            if not publishing:
                put(actor + 0x4AC, 'H', action)
                put(actor + 0x4B8, 'I', goal)
            put(actor + 0x4EC, '3fI', .25, .25, -1.5, 0xFFFF)
            put(definition, '3f', .25, .25, -1.5)
            if action == 4 and label != 'missing_property':
                put(p.CHAR + 0x34, 'II', 1, p.FLAGS + 4)
                put(p.FLAGS + 4, 'I', 2 if label == 'forbidden_property' else 0)
                if label == 'unflagged_goal':
                    put(definition + 0xE, 'B', 0)
            if label == 'vertical_goal':
                put(definition + 0xE, 'B', 0xA0)
            if label == 'framed_animation_request':
                put(definition + 0xC, 'H', 0)
                put(definition + 0x18, '2f', .7, -.2)
            row['stop_before_entries'] = [pc for pc in row['stop_before_entries'] if pc not in (0x26C7A0, 0x218880)]
            row['stop_before_entries'].append(ANIMATION)
            row['banks'] = [bank for bank in row['banks'] if bank['address'] != row['ray_result']]
            frame = row['origin'] - 0x154
            if action == 6:
                outputs = ((0x24, 12), (0x48, 12))
            elif request:
                outputs = ((0x30, 4), (0x38, 12), (0x48, 12))
            elif label == 'unflagged_goal':
                outputs = ((0x30, 4),)
            else:
                outputs = ()
            row['banks'].extend(dict(address=frame + offset, before=(bytes([0xA5])*size).hex())
                                for offset, size in outputs)
            row['banks'].sort(key=lambda bank: bank['address'])
            row.update(id=len(rows), name=f'{seed["name"]}_action{action}_{label}', action=action, shape=label,
                       max_steps=32000, terminal_stack_words=11 if request else 0,
                       animation_site=0x2A84FB if action == 6 else 0x2A86A0)
            rows.append(row)
    return rows


def empty_graph_cases(image, scan):
    p = publication
    rows = [row for row in inputs(image, scan) if row['shape'].endswith('animation_request')]
    for index, row in enumerate(rows):
        def put(address, fmt, *values):
            raw = struct.pack('<' + fmt, *values)
            try:
                flying.write(row, address, raw)
            except ValueError:
                row['banks'].append(dict(address=address, before=raw.hex()))

        body, graph = p.search.BODY, p.BASE + 0x5400
        manager = body + 0x700
        put(body + 0x12A, 'h', 0x700)
        put(manager + 0x68, 'I', 4)
        put(manager + 0x70, 'IIII', 0x06000086, 0x07000083, 0x030000D9, 0x0400000C)
        put(p.TAGS + 4*16 + 8, 'I', graph)
        put(graph + 0x34, 'II', 0, 0)
        put(graph + 0x4C, 'II', 0, 0)
        put(graph + 0x54, 'II', 0, 0)
        put(0x51DF20, 'H', 0)
        # Declare the actual 112090 handle and the two 1D46A0 output arrays.
        chooser_words = row['origin'] - 0x154 - 0x1EC
        put(chooser_words, '36s', bytes([0xA5])*36)
        row['banks'].sort(key=lambda bank: bank['address'])
        row['stop_before_entries'].remove(ANIMATION)
        row.update(id=index, name=row['name']+'_empty_graph', terminal_stack_words=0,
                   empty_graph=True, animation_manager=manager, chooser_words=chooser_words)
    return rows


def physical(scratch, image, scan, empty_graph=False):
    p, ref = publication, publication.reference
    code = ref._Code(image, '.text')
    for site, target in ((0x2A84BB, 0x26C7A0), (0x2A862C, 0x1ECC40), (0x2A8646, 0x26C850),
                         (0x2A8666, 0x26C800), (0x2A84FB, ANIMATION), (0x2A86A0, ANIMATION),
                         (0x27A001, MARKER_FRAME), (0x279F65, SAMPLE_ANIMATION), (0x1120F7, CHOOSE_ANIMATION)):
        assert code.at(site).operands[0].imm == target
    owners = tuple(dict.fromkeys((*p.ENTRIES, *route.floor.geometry.OWNERS, flying.ORIGIN, flying.MARKER_REQUEST,
                               0xBACD0, 0xFC510, 0x144910, 0x145560, 0x1E11B0, 0x1E1200,
                               route.physics_origin.PHYSICS_ORIGIN, route.physics_origin.WORLD_POINT, flying.ROUTE,
                               route.TRAVERSE, route.ROOT_OBJECT, 0x218780, 0x218880, 0x26C7A0, 0x26C800,
                               0x2A73D0, 0x30BD0, 0x1ECC40, ANIMATION)))
    if empty_graph:
        owners += (MARKER_FRAME, SAMPLE_ANIMATION, CHOOSE_ANIMATION, 0x1D45A0, 0x1E3150, 0x1E5810,
                   0x1E3420, 0x1E33D0, 0x2A0100, 0x1E5FB0, 0x1E5F20, 0x1E5E40)
    metadata = ref.metadata(image, owners)
    metadata['sites'] = list({row['instruction']: row for row in metadata['sites']}.values())
    for site in metadata['sites']:
        if site['bytes'].startswith('0f18'):
            site['operands'] = []
    metadata['trace_calls'] = [dict(entry=entry, arguments=count, gp=True) for entry, count in (
        (flying.ROUTE, 7), (0x1ECC40, 0), (0x26C7A0, 3), (0x26C800, 2), (ANIMATION, 10),
        (MARKER_FRAME, 3), (SAMPLE_ANIMATION, 4), (CHOOSE_ANIMATION, 6))]
    rows = empty_graph_cases(image, scan) if empty_graph else inputs(image, scan)
    return ref.physical(ref.prepare(image, metadata, scratch), rows, 'flying-special')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--scan', action='store_true')
    parser.add_argument('--empty-graph', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    p = publication
    image = p.Xbe(p.NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == p.NEW_PIN
    rows = physical(scratch, image, args.scan, args.empty_graph)
    for row in rows:
        reached = set(row['executed_sites'])
        request = row['shape'].endswith('animation_request')
        stopped = request and not args.empty_graph
        assert row['completed'] and row['stopped_at'] == (ANIMATION if stopped else p.reference.STOP), row['name']
        assert (row['animation_site'] in reached) == request, row['name']
        assert (0x2011E7 in reached) != stopped, row['name']
        assert ((0x26C7D4 if row['action'] == 6 else 0x2A862C) in reached), row['name']
        controls = (0x2A84BB, 0x26C7D4, 0x26C7E9, 0x2A84FB, 0x2A862C, 0x2A8646,
                    0x2A8666, 0x2A86A0, 0x2A86D0, 0x2A893C, 0x2011E7)
        if args.empty_graph:
            rejected = (0x27A001, 0x279F65, 0x1120F7, 0x112155, 0x279F9B, 0x27A0F7)
            assert set(rejected) <= reached and 0x112145 not in reached, row['name']
            choose, = [call for call in row['calls'] if call['entry'] == CHOOSE_ANIMATION]
            animation, = [call for call in row['calls'] if call['entry'] == ANIMATION]
            gp, words = choose['gp'], animation['arguments']
            assert gp[0] == row['animation_manager'] and choose['arguments'][:5] == [
                words[0], 0x07000101, 0x07000001, words[1], 3], row['name']
            chooser_words = row['chooser_words']
            assert (choose['arguments'][5], gp[1], gp[2]) == (chooser_words, chooser_words+4, chooser_words+20), row['name']
            controls += rejected
        if args.scan:
            print(row['name'], hex(row['stopped_at']), [hex(pc) for pc in controls if pc in reached])
    fixture = navigation.fixture_file(scratch/'flying-special.json', 'flying-special-v1', rows)
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output/'physical.json').write_text(json.dumps(dict(original_sha256=p.NEW_PIN, cases=len(rows),
        original_instructions=sum(row['original_instructions'] for row in rows),
        fixture_sha256=hashlib.sha256(fixture.read_bytes()).hexdigest(), scratch=str(scratch)), indent=2)+'\n')


if __name__ == '__main__':
    main()
