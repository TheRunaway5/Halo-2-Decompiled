#!/usr/bin/env python3
"""Compare original flying waypoint advancement through its actual aim origin."""

import argparse
import copy
import gzip
import hashlib
import json
import os
from pathlib import Path
import struct

import validate_native_campaign_ai_actor_loop_and_facing_tu15 as loop


MOVEMENT, ANIMATION, PLACEMENT = loop.MOVEMENT, loop.ANIMATION, loop.PLACEMENT
WAYPOINT = loop.waypoint
MARKER, MARKER_REQUEST = 0x040000BD, 0xBAD60


def flying_rows(placed):
    pub = MOVEMENT.publication
    actor, unit_body = pub.Scene.row(pub.ACTOR), pub.search.BODY
    unit_definition, vehicle_definition, model, render, group, marker = (
        pub.BASE+offset for offset in (0x5800, 0x5B00, 0x5B80, 0x5C00, 0x5D00, 0x5D20))
    vehicle, vehicle_body = 0x56780007, pub.WORLD+0x4000
    rows = []
    for seed in placed:
        if not seed.get('biped_transition') or 'own_world_point' not in seed['name'] or seed['expected_attempts'] != 1:
            continue
        controls = {row['provider_call']:row for row in WAYPOINT.idle_and_advance(seed) if row.get('waypoint_flying')}
        for name, has_vehicle, found, inherited, framed in (
                ('unit_marker', False, True, False, False), ('unit_fallback', False, False, False, True),
                ('vehicle_marker', True, True, False, False), ('vehicle_inherited_marker', True, True, True, True),
                ('vehicle_inherited_world_point', True, True, True, False),
                ('vehicle_fallback', True, False, False, False)):
            caller = 0x1FB2E5 if has_vehicle else 0x1FB2EF
            row = copy.deepcopy(controls[caller])
            row.update(name=seed['name']+'_'+name, stop_before_entries=[], terminal_stack_words=0,
                       waypoint_flying=False, waypoint_advanced=True, named_marker=found,
                       flying_completed=True, inherited_marker=inherited, framed=framed,
                       selected_subject=vehicle if has_vehicle else pub.UNIT)
            put = lambda address, value, width=4: WAYPOINT.put(row, address, value, width)
            put(actor+0x548+0x1C+0xC, 0 if framed else 0xFFFF, 2)
            put(pub.TAGS+29*16+8, vehicle_definition)
            put(pub.TAGS+30*16+8, model)
            put(pub.TAGS+31*16+8, render)
            put(model+4, 31)
            put(render+0x58, 1)
            put(render+0x5C, group)
            put(group, MARKER)
            put(group+4, 1)
            put(group+8, marker)
            put(marker, 0xFF, 1)  # Original region-independent node-zero marker.
            for axis, value in enumerate((1.5, -2., 3.25)):
                put(marker+4+axis*4, pub.f(value))
            put(marker+0x1C, pub.f(1.))
            put(marker+0x20, pub.f(.5))
            for kind, body, definition, position in (
                    (0, unit_body, unit_definition, (1., 2., 3.)),
                    (1, vehicle_body, vehicle_definition, (8.25, -7.5, 12.125))):
                put(body+4, 0)
                put(body+0x14, pub.UNIT if kind and inherited else 0xFFFFFFFF)
                put(body+0xAA, kind, 1)
                put(body+0xB4, 0xFFFFFFFF)
                put(body+0x114, 0x34, 2)
                put(body+0x116, 0x400, 2)
                put(body+0x11A, 0x500, 2)
                put(definition+2, 0x10 if kind and inherited else 0, 1)
                put(definition+0x38, 30 if found else 0xFFFFFFFF)
                words = (1., 1., 0., 0., 0., 1., 0., 0., 0., 1., *position)
                ANIMATION.rejected.start.mode6.replace(row, body+0x400, struct.pack('<13f', *words))
            put(vehicle_body, 29)
            put(pub.search.OBJROWS+7*12+3, 1, 1)
            put(pub.search.OBJROWS+7*12+8, vehicle_body)
            # The origin survives through 1FB2A0. On the framed path the
            # original projection reuses the dead 1D2CF0 marker stack area.
            entry = row['gp'][4]
            origin = entry-36
            row['marker_record'], row['origin'] = entry-0xA0, origin
            if not framed:
                row['banks'].append(dict(address=row['marker_record'], before=(bytes([0xA5])*0x70).hex()))
            row['banks'].append(dict(address=origin, before=(bytes([0xA5])*12).hex()))
            row['banks'].sort(key=lambda bank: bank['address'])
            base = (8.25, -7.5, 12.125) if has_vehicle and not inherited else (1., 2., 3.)
            row['expected_origin'] = list(a+b if found else a for a,b in zip(base, (1.5, -2., 3.25)))
            rows.append(row)
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--focused', action='store_true')
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = MOVEMENT.Xbe(MOVEMENT.NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == MOVEMENT.NEW_PIN
    code = MOVEMENT._Code(image, '.text')
    assert all(code.at(site).operands[0].imm == target for site, target in (
        (0x1FB40E, WAYPOINT.NEXT), (0x1FB2EF, WAYPOINT.FLYING_ORIGIN), (0x1FB2E5, WAYPOINT.FLYING_ORIGIN),
        (0x1D2D32, MARKER_REQUEST)))
    ref, biped = MOVEMENT.original, PLACEMENT.biped
    owners = tuple(dict.fromkeys((*ANIMATION.rejected.OWNERS, *ANIMATION.EFFECT_OWNERS,
        biped.frame.PLACEMENT, biped.frame.OBJECT_FRAME, biped.frame.BASIS, biped.BIPED_PLACEMENT,
        biped.PHYSICS, biped.ROOT_POINT, biped.INITIALIZE, biped.COMPONENT, *PLACEMENT.PLACEMENT_OWNERS,
        WAYPOINT.WAYPOINT, WAYPOINT.NEXT, WAYPOINT.FLYING_ORIGIN, 0x218B20, 0x218780, 0x145070, 0x145140, 0x219030,
        loop.ACTOR_LOOP, 0x2A0290, 0x1EA1D0, 0x1ECD00, 0x1FB900, 0x1ED370, 0x27C710, 0x144A60, 0x1201E0,
        MARKER_REQUEST, 0xBACD0, 0xFC510, 0x1E11B0, 0x1E1200, 0x144910)))
    metadata = ref.metadata(image, owners)
    PLACEMENT.matrix_store_metadata(code, metadata)
    for site in metadata['sites']:
        if site['bytes'].startswith('0f17'):
            assert len(site['operands']) == 1 and site['operands'][0]['bytes'] == 8
            site['operands'][0].update(read=False, write=True)
    metadata['trace_calls'] = [dict(entry=entry, arguments=args, gp=True) for entry, args in (
        (ANIMATION.rejected.ANIMATION_CHANGE, 7), (WAYPOINT.FLYING_ORIGIN, 0), (MARKER_REQUEST, 3))]
    baseline = ANIMATION.rejected.start.inputs(image)
    rejection = ANIMATION.rejected.rejections(baseline)
    acceptance = ANIMATION.acceptances(image, rejection)
    frames = biped.frame.object_frames(acceptance)
    transitions = biped.placements(frames)
    placed = PLACEMENT.placed_roots(frames, transitions)
    live = [WAYPOINT.wrap(row, 'request_one') for row in placed]
    controls = WAYPOINT.idle_and_advance(placed[0])
    facing = loop.facing_rows(placed)
    actors = loop.actor_rows(placed)
    transforms = loop.transformed_rows(facing)
    flying = flying_rows(placed)
    rows = flying[:6]+controls if args.focused else (
        baseline+rejection+acceptance+frames+transitions+placed+live+controls+facing+actors+transforms+flying)
    for i, row in enumerate(rows):
        row['id'] = i
    ref.physical(ref.prepare(image, metadata, scratch), rows, 'flying-waypoint')
    for row in rows:
        assert row['completed'], row['name']
        calls = [call for call in row['calls'] if call['entry'] != ANIMATION.rejected.ANIMATION_CHANGE]
        row['calls'] = [call for call in row['calls'] if call['entry'] == ANIMATION.rejected.ANIMATION_CHANGE]
        if not row.get('flying_completed'):
            continue
        assert row['stopped_at'] == ref.STOP and row['boundary_gp'][0] & 0xFF == 1, row['name']
        assert [call['entry'] for call in calls] == [WAYPOINT.FLYING_ORIGIN, MARKER_REQUEST], row['name']
        assert calls[0]['gp'][0] == row['selected_subject'] and calls[0]['gp'][6] == row['origin'], row['name']
        assert calls[1]['arguments'] == [row['selected_subject'], MARKER, 1], row['name']
        assert calls[1]['gp'][3] == row['marker_record'], row['name']
        # The native comparison below keeps the exact original zero sign,
        # including cancellation under downward rounding.
        actual_origin = struct.unpack('<3f', biped.retained(row, row['origin'], 12, 'after'))
        assert actual_origin == tuple(row['expected_origin']), row['name']
        sites = set(row['executed_sites'])
        assert (0x1E1200 in sites) == row['named_marker'], row['name']
        assert (0x1FB36E in sites) == row['framed'], row['name']

    frozen = MOVEMENT.ROOT / 'tests/fixtures/native_campaign_ai_movement_resume_tu15.json.gz'
    frozen_data = frozen.read_bytes()
    legacy = scratch / 'frozen-movement.json'
    legacy.write_bytes(gzip.decompress(frozen_data))
    original = scratch / 'flying-waypoint.json'
    original.write_text(json.dumps(dict(image_sha256=MOVEMENT.NEW_PIN, backend='physical-unchanged-i386-offline',
        instruction_patches=[], supplied_original_outcomes=False, bank_encoding='sparse-runs-v1', cases=ref.compact(rows))))
    sources = MOVEMENT.run_compilers(scratch, args.output, original, legacy, 'original_campaign_flying_waypoint')
    assert frozen.read_bytes() == frozen_data
    completed = [row for row in rows if row.get('flying_completed')]
    report = dict(passed=True, cases=len(rows), original_sha256=MOVEMENT.NEW_PIN, flying_waypoint_returns=len(completed),
                  named_markers=sum(row['named_marker'] for row in completed),
                  inherited_markers=sum(row['inherited_marker'] for row in completed),
                  fallback_markers=sum(not row['named_marker'] for row in completed),
                  full_returns=sum(row['stopped_at'] == ref.STOP for row in rows),
                  original_instructions=sum(row['original_instructions'] for row in rows),
                  ordered_stores=sum(len(row['writes']) for row in rows),
                  remaining_calls=['1D2D65 -> BBF20 parentless non-unit physics origin'],
                  scratch=str(scratch), retained_large_artifacts=[], frozen_fixture_sha256=hashlib.sha256(frozen_data).hexdigest(),
                  source_sha256={p: hashlib.sha256((MOVEMENT.ROOT/p).read_bytes()).hexdigest() for p in (
                      *sources, str(Path(__file__).relative_to(MOVEMENT.ROOT)))})
    (args.output / 'report.json').write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
