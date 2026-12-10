#!/usr/bin/env python3
"""Compare TU1.5 waypoint completion through the actor loop and biped facing."""

import argparse
import copy
import gzip
import hashlib
import json
import os
from pathlib import Path
import struct

import validate_native_campaign_ai_waypoint_completion_tu15 as waypoint


MOVEMENT, ANIMATION, PLACEMENT = waypoint.MOVEMENT, waypoint.ANIMATION, waypoint.placement
ACTOR_LOOP, ACTOR_LOOP_CALL, FACING_CALL, TRANSFORM_CALL = 0x1FBB80, 0x1EB86C, 0xF072C, 0xF074F


def facing_rows(placed):
    body = MOVEMENT.publication.search.BODY
    rows = []
    for seed in placed:
        if not seed.get('biped_transition'):
            continue
        row = waypoint.wrap(seed, 'normalize_and_face')
        row.update(stop_before_entries=[TRANSFORM_CALL], terminal_stack_words=4, biped_facing=True)
        waypoint.put(row, body+0x10E, 0x9B0 if row['expected_attempts'] == 1 else 0x960, 2)
        rows.append(row)
    return rows


def transformed_rows(facing):
    body = MOVEMENT.publication.search.BODY
    rows = []
    for i, seed in enumerate(facing):
        row = copy.deepcopy(seed)
        row.update(name=seed['name']+'_transform', stop_before_entries=[], terminal_stack_words=0,
                   biped_facing=False, biped_transform=True, max_steps=30000)
        offset = int.from_bytes(PLACEMENT.biped.retained(row, body+0x10E, 2, 'before'), 'little', signed=True)
        orientation = body+offset
        quaternion = (0., 0., 0., 1.) if i%2 == 0 else (0., .6, 0., .8)
        ANIMATION.rejected.start.mode6.replace(row, orientation,
            struct.pack('<8f', *quaternion, .25, -.5, 1.125, 1.))
        row['orientation'] = orientation
        rows.append(row)
    return rows


def actor_rows(placed):
    pub = MOVEMENT.publication
    actor, body = pub.Scene.row(pub.ACTOR), pub.search.BODY
    rows = []
    objects = [row for row in placed if not row.get('biped_transition')]
    for seed in objects:
        for profile, character, timer, suppressed in (
                ('without_character', 0xFFFFFFFF, 0, 0), ('character', 2, 0, 0),
                ('delay', 2, 2, 0), ('locomotion_suppressed', 2, 0, 1)):
            row = waypoint.wrap(seed, 'ground_vehicle_'+profile)
            row.update(entry=ACTOR_LOOP, stop_before_entries=[], terminal_stack_words=0,
                       observe_animation_attempts=False, actor_loop=True)
            row['gp'][4] += 44
            for offset, value, width in (
                    (0x270, 0, 2), (0x54, character, 4), (0x5D2, 1, 1), (0x5D1, 7, 1),
                    (0x605, 0, 1), (0x456, 0, 1), (0x61E, timer, 2), (0x480, 0, 1),
                    (0x41C, 2, 2), (0x420, 0, 2), (0x268, 0, 1), (0x5E8, 0, 2),
                    (0x6C0, 8, 1), (0x449, 5, 1), (7, suppressed, 1)):
                waypoint.put(row, actor+offset, value, width)
            waypoint.put(row, body+0x212, 0xFF, 1)
            waypoint.put(row, body+0xAA, 1, 1)
            waypoint.put(row, pub.search.OBJROWS+(pub.UNIT & 0xFFFF)*12+3, 1, 1)
            # A typed vehicle matches both the datum header and the object's
            # own definition. 200A40 takes its original header-type stop.
            definition = int.from_bytes(PLACEMENT.biped.retained(row, pub.TAGS+8, 4, 'before'), 'little')
            waypoint.put(row, definition, 1, 1)
            row['banks'] = [bank for bank in row['banks'] if bank['address'] < MOVEMENT.original.STACK]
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
        (ACTOR_LOOP_CALL, ACTOR_LOOP), (0x1FBED6, waypoint.WAYPOINT), (waypoint.LAUNCH, waypoint.RESUME),
        (0xF070E, 0x30BD0), (FACING_CALL, PLACEMENT.PLACE), (TRANSFORM_CALL, 0x144BF0)))
    ref, biped = MOVEMENT.original, PLACEMENT.biped
    owners = tuple(dict.fromkeys((*ANIMATION.rejected.OWNERS, *ANIMATION.EFFECT_OWNERS,
        biped.frame.PLACEMENT, biped.frame.OBJECT_FRAME, biped.frame.BASIS, biped.BIPED_PLACEMENT,
        biped.PHYSICS, biped.ROOT_POINT, biped.INITIALIZE, biped.COMPONENT, *PLACEMENT.PLACEMENT_OWNERS,
        waypoint.WAYPOINT, waypoint.NEXT, 0x218B20, 0x218780, 0x145070, 0x145140, 0x219030,
        ACTOR_LOOP, 0x2A0290, 0x1EA1D0, 0x1ECD00, 0x1FB900, 0x1ED370, 0x27C710, 0x144A60, 0x1201E0)))
    metadata = ref.metadata(image, owners)
    PLACEMENT.matrix_store_metadata(code, metadata)
    metadata['trace_calls'] = [dict(entry=entry, arguments=arguments, gp=True) for entry, arguments in (
        (ANIMATION.rejected.ANIMATION_CHANGE, 7), (PLACEMENT.PLACE, 3), (waypoint.RESUME, 1),
        (waypoint.WAYPOINT, 0), (0x144A60, 0), (0x1201E0, 0))]
    baseline = ANIMATION.rejected.start.inputs(image)
    rejection = ANIMATION.rejected.rejections(baseline)
    acceptance = ANIMATION.acceptances(image, rejection)
    frames = biped.frame.object_frames(acceptance)
    transitions = biped.placements(frames)
    placed = PLACEMENT.placed_roots(frames, transitions)
    live = [waypoint.wrap(row, 'request_one') for row in placed]
    controls = waypoint.idle_and_advance(placed[0])
    facing = facing_rows(placed)
    actors = actor_rows(placed)
    transforms = transformed_rows(facing)
    rows = facing[:4]+actors[:4]+transforms[:4] if args.focused else (
        baseline+rejection+acceptance+frames+transitions+placed+live+controls+facing+actors+transforms)
    for i, row in enumerate(rows):
        row['id'] = i
    ref.physical(ref.prepare(image, metadata, scratch), rows, 'actor-loop-and-facing')
    actual_actor_cases = actual_facing_cases = actual_transform_cases = 0
    body = MOVEMENT.publication.search.BODY
    pub = MOVEMENT.publication
    for row in rows:
        assert row['completed'], row['name']
        placements = [call for call in row['calls'] if call['entry'] == PLACEMENT.PLACE]
        resumes = [call for call in row['calls'] if call['entry'] == waypoint.RESUME]
        quaternions = [call for call in row['calls'] if call['entry'] in (0x144A60, 0x1201E0)]
        row['calls'] = [call for call in row['calls'] if call['entry'] == ANIMATION.rejected.ANIMATION_CHANGE]
        sites = set(row['executed_sites'])
        if row.get('biped_facing'):
            assert row['stopped_at'] == TRANSFORM_CALL and len(placements) == 2, row['name']
            assert {0xF070E, 0x30C1B, FACING_CALL, 0xF0731, 0xF0734} <= sites, row['name']
            assert placements[1]['gp'][0] == 0 and placements[1]['gp'][1] == row['boundary_gp'][4]+0x14, row['name']
            assert placements[1]['arguments'] == [pub.UNIT, 0, 0], row['name']
            assert all(address in {store['address'] for store in row['writes']}
                       for address in range(body+0x70, body+0x88, 4)), row['name']
            actual_facing_cases += 1
        if row.get('actor_loop'):
            assert row['stopped_at'] == ref.STOP and len(resumes) == 1 and resumes[0]['arguments'] == [1], row['name']
            assert {ACTOR_LOOP, 0x1FBED6, waypoint.WAYPOINT, waypoint.LAUNCH, 0x1FC0DB, 0x1FC0E7} <= sites, row['name']
            assert not placements and not row['calls'] and 0x200BF1 not in sites, row['name']
            actual_actor_cases += 1
        if row.get('biped_transform'):
            assert row['stopped_at'] == ref.STOP and len(placements) == 2, row['name']
            assert [call['entry'] for call in quaternions] == [0x144A60, 0x144A60, 0x1201E0, 0x1201E0], row['name']
            assert {TRANSFORM_CALL, 0xF095D, 0xF0966, 0xF09A8, 0x200BF1, 0x1FB431} <= sites, row['name']
            assert quaternions[2]['gp'][0] == row['orientation'], row['name']
            assert quaternions[3]['gp'][0] == quaternions[3]['gp'][2] == quaternions[2]['gp'][2], row['name']
            assert biped.retained(row, row['orientation'], 0x1C, 'before') != biped.retained(row, row['orientation'], 0x1C, 'after')
            actual_transform_cases += 1

    frozen = MOVEMENT.ROOT / 'tests/fixtures/native_campaign_ai_movement_resume_tu15.json.gz'
    frozen_data = frozen.read_bytes()
    legacy = scratch / 'frozen-movement.json'
    legacy.write_bytes(gzip.decompress(frozen_data))
    original = scratch / 'actor-loop-and-facing.json'
    original.write_text(json.dumps(dict(image_sha256=MOVEMENT.NEW_PIN, backend='physical-unchanged-i386-offline',
        instruction_patches=[], supplied_original_outcomes=False, bank_encoding='sparse-runs-v1', cases=ref.compact(rows))))
    sources = MOVEMENT.run_compilers(scratch, args.output, original, legacy, 'original_campaign_actor_loop_and_facing')
    assert frozen.read_bytes() == frozen_data
    report = dict(passed=True, cases=len(rows), original_sha256=MOVEMENT.NEW_PIN,
                  complete_ground_vehicle_actor_loops=actual_actor_cases, normalized_biped_facing_updates=actual_facing_cases,
                  complete_biped_transform_actions=actual_transform_cases,
                  full_returns=sum(row['stopped_at'] == ref.STOP for row in rows),
                  original_instructions=sum(row['original_instructions'] for row in rows),
                  ordered_stores=sum(len(row['writes']) for row in rows),
                  remaining_calls=['unqualified 1FBB80 actor-loop branches',
                                   '1FB2EF or 1FB2E5 -> 1D2CF0 flying origin', '1ED83E -> 1CC310 active component'],
                  scratch=str(scratch), retained_large_artifacts=[], frozen_fixture_sha256=hashlib.sha256(frozen_data).hexdigest(),
                  source_sha256={p: hashlib.sha256((MOVEMENT.ROOT/p).read_bytes()).hexdigest() for p in (
                      *sources, 'include/halo2/native_campaign_ai_movement_resume_tu15.hpp',
                      str(Path(__file__).relative_to(MOVEMENT.ROOT)))})
    (args.output / 'report.json').write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
