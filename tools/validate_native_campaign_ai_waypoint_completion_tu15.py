#!/usr/bin/env python3
"""Compare the actor waypoint's original request-one movement resume route."""

import argparse
import copy
import gzip
import hashlib
import json
import os
from pathlib import Path
import struct

import validate_native_campaign_ai_resume_root_placement_tu15 as placement


MOVEMENT, ANIMATION = placement.MOVEMENT, placement.ANIMATION
WAYPOINT, NEXT, LAUNCH, RESUME, FLYING_ORIGIN = 0x1FB3C0, 0x1FB2A0, 0x1FB422, 0x200A40, 0x1D2CF0


def wrap(seed, label, state=1, active=1, count=2, index=1, launch=1):
    pub = MOVEMENT.publication
    row = copy.deepcopy(seed)
    row.update(name=label+'_'+seed['name'], entry=WAYPOINT, waypoint_launch=bool(launch),
               waypoint_advanced=False, max_steps=25000)
    row['gp'][4] += 16  # The original caller saves EBX/ESI and pushes request one.
    actor = pub.Scene.row(pub.ACTOR)
    put(row, actor+0x504, state, 2)
    put(row, actor+0x50C, active, 1)
    put(row, actor+0x538, launch, 1)
    put(row, actor+0x539, count, 1)
    put(row, actor+0x53A, index, 1)
    put(row, actor+0x5D0, 7, 1)
    return row


def put(row, address, value, width=4):
    ANIMATION.rejected.start.mode6.replace(row, address, (value & ((1 << (width*8))-1)).to_bytes(width, 'little'))


def idle_and_advance(seed):
    pub = MOVEMENT.publication
    actor = pub.Scene.row(pub.ACTOR)
    rows = []
    for name, state, active, count, index, frame, flying, vehicle in (
        ('blocked_state', 2, 1, 2, 1, None, False, 0xFFFFFFFF),
        ('blocked_path', 1, 0, 2, 1, None, False, 0xFFFFFFFF),
        ('finish_without_request', 1, 1, 2, 1, None, False, 0xFFFFFFFF),
        ('signed_count_finishes', 1, 1, -128, 0, None, False, 0xFFFFFFFF),
        ('world_waypoint', 1, 1, 2, 0, 0xFFFF, False, 0xFFFFFFFF),
        ('framed_waypoint', 1, 1, 2, 0, 0, False, 0xFFFFFFFF),
        ('signed_waypoint_index', 1, 1, 2, -1, 0xFFFF, False, 0xFFFFFFFF),
        ('flight_with_unit', 1, 1, 2, 0, 0xFFFF, True, 0xFFFFFFFF),
        ('flight_with_vehicle', 1, 1, 2, 0, 0xFFFF, True, 0x56780007)):
        row = wrap(seed, name, state, active, count, index, 0)
        row['banks'] = [bank for bank in row['banks'] if bank['address'] < MOVEMENT.original.STACK]
        row.update(stop_before_entries=[FLYING_ORIGIN] if flying else [], terminal_stack_words=4 if flying else 0,
                   observe_animation_attempts=False, waypoint_advanced=frame is not None and not flying,
                   waypoint_flying=flying, waypoint_finishes=frame is None and state == 1 and active)
        if frame is not None:
            point = actor+0x548+(index+1)*0x1C
            for axis, value in enumerate((3.75, 7.125, -5.5)):
                put(row, point+4*axis, pub.f(value))
            put(row, point+0xC, frame, 2)
            put(row, actor+0x5D2, 5, 1)
        if flying:
            put(row, actor+0x229, 1, 1)
            put(row, actor+0x26C, vehicle)
            row['provider_call'] = 0x1FB2EF if vehicle == 0xFFFFFFFF else 0x1FB2E5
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
    assert all(code.at(pc).operands[0].imm == target for pc, target in (
        (0x1FBED6, WAYPOINT), (0x1FB40E, NEXT), (LAUNCH, RESUME),
        (0x1FB2EF, FLYING_ORIGIN), (0x1FB2E5, FLYING_ORIGIN)))
    assert code.at(0x1FB420).mnemonic == 'push' and code.at(0x1FB420).operands[0].imm == 1
    ref, biped = MOVEMENT.original, placement.biped
    owners = tuple(dict.fromkeys((*ANIMATION.rejected.OWNERS, *ANIMATION.EFFECT_OWNERS,
        biped.frame.PLACEMENT, biped.frame.OBJECT_FRAME, biped.frame.BASIS, biped.BIPED_PLACEMENT,
        biped.PHYSICS, biped.ROOT_POINT, biped.INITIALIZE, biped.COMPONENT, *placement.PLACEMENT_OWNERS,
        WAYPOINT, NEXT, 0x218B20, 0x218780, 0x145070, 0x145140, 0x219030)))
    metadata = ref.metadata(image, owners)
    placement.matrix_store_metadata(code, metadata)
    metadata['trace_calls'] = [dict(entry=ANIMATION.rejected.ANIMATION_CHANGE, arguments=7, gp=True),
                               dict(entry=RESUME, arguments=1, gp=True)]
    baseline = ANIMATION.rejected.start.inputs(image)
    rejection = ANIMATION.rejected.rejections(baseline)
    acceptance = ANIMATION.acceptances(image, rejection)
    frames = biped.frame.object_frames(acceptance)
    transitions = biped.placements(frames)
    placed = placement.placed_roots(frames, transitions)
    live = [wrap(row, 'request_one') for row in placed]
    controls = idle_and_advance(placed[0])
    rows = (live[:4]+live[28:30] if args.focused else baseline+rejection+acceptance+frames+transitions+placed+live)+controls
    actor = MOVEMENT.publication.Scene.row(MOVEMENT.publication.ACTOR)
    for i, row in enumerate(rows):
        row['id'] = i
    ref.physical(ref.prepare(image, metadata, scratch), rows, 'campaign-waypoint-completion')
    launches = actor_returns = biped_placement_calls = advances = flying_boundaries = 0
    for row in rows:
        assert row['completed'], row['name']
        dispatched = [call for call in row['calls'] if call['entry'] == RESUME]
        row['calls'] = [call for call in row['calls'] if call['entry'] != RESUME]
        if row['entry'] != WAYPOINT:
            continue
        sites = set(row['executed_sites'])
        if row['waypoint_launch']:
            assert len(dispatched) == 1 and dispatched[0]['arguments'] == [1], row['name']
            assert LAUNCH in sites and len(row['calls']) == row['expected_attempts'], row['name']
            launches += 1
            if row.get('biped_transition'):
                assert row['stopped_at'] == placement.NORMALIZE_CALL and 0xE7C2F in sites, row['name']
                biped_placement_calls += 1
            else:
                assert row['stopped_at'] == ref.STOP and {0x200BF1, 0x1FB427, 0x1FB431} <= sites, row['name']
                assert biped.retained(row, actor+0x5D0, 1, 'after') == b'\x00', row['name']
                actor_returns += 1
        else:
            assert not dispatched, row['name']
            if row['waypoint_advanced']:
                assert row['stopped_at'] == ref.STOP and row['boundary_gp'][0] & 0xFF == 1, row['name']
                assert {NEXT, 0x1FB408, 0x1FB2CD} <= sites, row['name']
                advances += 1
            elif row['waypoint_flying']:
                assert row['stopped_at'] == FLYING_ORIGIN and row['provider_call'] in sites, row['name']
                assert row['terminal_stack'].startswith(struct.pack('<I', row['provider_call']+5).hex()), row['name']
                flying_boundaries += 1
            else:
                assert row['stopped_at'] == ref.STOP and row['boundary_gp'][0] & 0xFF == 0, row['name']
                assert (0x1FB432 in sites) == bool(row['waypoint_finishes']), row['name']

    frozen = MOVEMENT.ROOT / 'tests/fixtures/native_campaign_ai_movement_resume_tu15.json.gz'
    frozen_data = frozen.read_bytes()
    legacy = scratch / 'frozen-movement.json'
    legacy.write_bytes(gzip.decompress(frozen_data))
    original = scratch / 'campaign-waypoint-completion.json'
    original.write_text(json.dumps(dict(image_sha256=MOVEMENT.NEW_PIN, backend='physical-unchanged-i386-offline',
        instruction_patches=[], supplied_original_outcomes=False, bank_encoding='sparse-runs-v1', cases=ref.compact(rows))))
    sources = MOVEMENT.run_compilers(scratch, args.output, original, legacy, 'original_campaign_waypoint_completion')
    assert frozen.read_bytes() == frozen_data
    report = dict(passed=True, cases=len(rows), original_sha256=MOVEMENT.NEW_PIN, request_one_calls=launches,
                  successful_object_action_caller_returns=actor_returns, biped_placements_returned=biped_placement_calls,
                  waypoint_advances=advances, flying_origin_boundaries=flying_boundaries,
                  full_returns=sum(row['stopped_at'] == ref.STOP for row in rows),
                  original_instructions=sum(row['original_instructions'] for row in rows),
                  ordered_stores=sum(len(row['writes']) for row in rows),
                  production_site='1FBED6 -> 1FB3C0', remaining_calls=[
                      '1FB2EF or 1FB2E5 -> 1D2CF0 flying origin',
                      'F070E -> 30BD0 post-placement direction', '1ED83E -> 1CC310 active component'],
                  retained_large_artifacts=[], scratch=str(scratch), frozen_fixture_sha256=hashlib.sha256(frozen_data).hexdigest(),
                  source_sha256={p: hashlib.sha256((MOVEMENT.ROOT / p).read_bytes()).hexdigest() for p in (
                      *sources, 'include/halo2/native_campaign_ai_movement_resume_tu15.hpp',
                      str(Path(__file__).relative_to(MOVEMENT.ROOT)))})
    (args.output / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
