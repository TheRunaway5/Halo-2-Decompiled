#!/usr/bin/env python3
"""Compare the accepted biped action's physics representation and placement input."""

import argparse
import copy
import gzip
import hashlib
import json
import os
from pathlib import Path
import struct

import validate_native_campaign_ai_resume_object_frame_tu15 as frame


MOVEMENT = frame.MOVEMENT
ANIMATION = frame.animation
BIPED_PLACEMENT, PHYSICS, ROOT_POINT, INITIALIZE, COMPONENT, PLACE = (
    0xE7BE0, 0x1ED780, 0xBBE00, 0x2045B0, 0x1CC310, 0xB95D0)


def retained(row, address, size, which):
    for bank in row['banks']:
        offset = address-bank['address']
        if 0 <= offset <= len(bank[which])//2-size:
            return bytes.fromhex(bank[which][2*offset:2*(offset+size)])
    raise ValueError(hex(address))


def placements(frames):
    pub = MOVEMENT.publication
    body = pub.search.BODY
    rows = []
    for seed in frames:
        if seed['expected_provider'] != BIPED_PLACEMENT:
            continue
        for name, alternate, component in (('own_world_point', False, False), ('separate_world_point', True, False),
                                            ('active_component', False, True)):
            row = copy.deepcopy(seed)
            target, site, words = (COMPONENT, 0x1ED83E, 3) if component else (PLACE, 0xE7C29, 4)
            row.update(name=f'{seed["name"]}_{name}', stop_before_entries=[target], expected_provider=target,
                       provider_call=site, terminal_stack_words=words, biped_transition=True)

            def put(address, data):
                ANIMATION.rejected.start.mode6.replace(row, address, data)

            def word(address, value, width=4):
                put(address, value.to_bytes(width, 'little'))

            # Keep the animation manager and the physics representation in
            # separate blocks while the caller switches the unit's state.
            put(body+0x700, retained(row, body+0x400, 0x84, 'before'))
            word(body+0x12A, 0x700, 2)
            word(body+0x33E, 0x8C0, 2)
            put(body+0x34C, bytes([0xA5])*4)
            put(body+0x3EC, bytes([0xA5])*0x2A)
            owner_body = body
            owner = pub.UNIT
            if alternate:
                owner_body, owner = pub.WORLD+0x4000, 0x56780007
                word(pub.search.OBJROWS+7*12+8, owner_body)
                word(owner_body+0x14, 0xFFFFFFFF)
                put(owner_body+0x64, struct.pack('<3f', -2.25, 19.125, -3.25))
            word(body+0x3E0, owner)
            word(owner_body+0xB4, 0x00AA0001 if component else 0xFFFFFFFF)
            row['projected_xyz'] = retained(row, owner_body+0x64, 12, 'before').hex()
            row['physics_owner'] = owner
            rows.append(row)
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = MOVEMENT.Xbe(MOVEMENT.NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == MOVEMENT.NEW_PIN
    code = MOVEMENT._Code(image, '.text')
    assert all(code.at(site).operands[0].imm == target for site, target in (
        (0xF0705, BIPED_PLACEMENT), (0xE7C17, PHYSICS), (0x1ED7FD, ROOT_POINT),
        (0x1ED80E, INITIALIZE), (0x1ED83E, COMPONENT), (0xE7C29, PLACE)))
    ref = MOVEMENT.original
    owners = tuple(dict.fromkeys((*ANIMATION.rejected.OWNERS, *ANIMATION.EFFECT_OWNERS, frame.PLACEMENT,
                                 frame.OBJECT_FRAME, frame.BASIS, BIPED_PLACEMENT, PHYSICS, ROOT_POINT, INITIALIZE, COMPONENT)))
    metadata = ref.metadata(image, owners)
    metadata['trace_calls'] = [dict(entry=ANIMATION.rejected.ANIMATION_CHANGE, arguments=7, gp=True)]
    baseline = ANIMATION.rejected.start.inputs(image)
    rejection = ANIMATION.rejected.rejections(baseline)
    acceptance = ANIMATION.acceptances(image, rejection)
    frames = frame.object_frames(acceptance)
    transitions = placements(frames)
    assert len(transitions) == 42
    for index, row in enumerate(acceptance + frames + transitions, len(baseline) + len(rejection)):
        row['id'] = index
    owned = ref.prepare(image, metadata, scratch)
    rows = ref.physical(owned, baseline + rejection + acceptance + frames + transitions, 'mode6-biped-placement')
    body = MOVEMENT.publication.search.BODY
    for row in rows:
        assert row['completed'], row['name']
        if not row.get('accepted_animation'):
            assert row['stopped_at'] == (ANIMATION.rejected.start.ANIMATION if row['expected_start'] else ref.STOP), row['name']
            continue
        target = row.get('expected_provider', frame.PLACEMENT)
        assert row['stopped_at'] == target and len(row['calls']) == row['expected_attempts'], row['name']
        if not row.get('biped_transition'):
            continue
        sites = set(row['executed_sites'])
        assert {BIPED_PLACEMENT, PHYSICS, ROOT_POINT, INITIALIZE, row['provider_call']}.issubset(sites), row['name']
        assert retained(row, body+0x34C, 4, 'after') == b'\xff\xff\x00\x00', row['name']
        assert retained(row, body+0x3DC, 1, 'after') == b'\x04', row['name']
        state = retained(row, body+0x3EC, 0x2A, 'after')
        assert state == bytes.fromhex(row['projected_xyz']) + bytes(24) + b'\xff'*4 + bytes(2), row['name']
        if target == PLACE:
            assert {COMPONENT, 0x1CC384}.issubset(sites), row['name']
            assert row['terminal_stack'] == struct.pack('<4I', 0xE7C2E, MOVEMENT.publication.UNIT, 0, 0).hex(), row['name']
        else:
            assert 0x1CC384 not in sites and COMPONENT not in sites, row['name']
            assert row['terminal_stack'] == struct.pack('<3I', 0x1ED843, row['physics_owner'], 0).hex(), row['name']

    frozen = MOVEMENT.ROOT / 'tests/fixtures/native_campaign_ai_movement_resume_tu15.json.gz'
    frozen_data = frozen.read_bytes()
    legacy = scratch / 'frozen-movement.json'
    legacy.write_bytes(gzip.decompress(frozen_data))
    original = scratch / 'mode6-biped-placement.json'
    original.write_text(json.dumps(dict(image_sha256=MOVEMENT.NEW_PIN, backend='physical-unchanged-i386-offline',
        instruction_patches=[], supplied_original_outcomes=False, bank_encoding='sparse-runs-v1', cases=ref.compact(rows))))
    sources = MOVEMENT.run_compilers(scratch, args.output, original, legacy, 'original_movement_biped_placement')
    assert frozen.read_bytes() == frozen_data
    report = dict(passed=True, cases=len(rows), original_sha256=MOVEMENT.NEW_PIN,
                  biped_transitions=len(transitions), no_component_placement_calls=sum(row['stopped_at'] == PLACE for row in transitions),
                  active_component_calls=sum(row['stopped_at'] == COMPONENT for row in transitions),
                  full_returns=sum(row['stopped_at'] == ref.STOP for row in rows),
                  original_instructions=sum(row['original_instructions'] for row in rows),
                  ordered_stores=sum(len(row['writes']) for row in rows),
                  remaining_calls=['E7C29 -> B95D0 placement', '1ED83E -> 1CC310 active component'],
                  retained_large_artifacts=[], scratch=str(scratch), frozen_fixture_sha256=hashlib.sha256(frozen_data).hexdigest(),
                  source_sha256={p: hashlib.sha256((MOVEMENT.ROOT / p).read_bytes()).hexdigest() for p in (
                      *sources, str(Path(__file__).relative_to(MOVEMENT.ROOT)))})
    (args.output / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
