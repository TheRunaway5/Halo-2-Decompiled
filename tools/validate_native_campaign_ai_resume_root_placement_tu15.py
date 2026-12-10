#!/usr/bin/env python3
"""Compare movement resume through TU1.5 root placement and its caller."""

import argparse
import copy
import gzip
import hashlib
import json
import os
from pathlib import Path
import struct

import validate_native_campaign_ai_resume_biped_placement_tu15 as biped


MOVEMENT, ANIMATION = biped.MOVEMENT, biped.ANIMATION
PLACE, RELOCATE, NODES, BOUNDS, WAKE = 0xB95D0, 0xB9460, 0xBF050, 0xBFF20, 0xB9390
NORMALIZE_CALL, NORMALIZE = 0xF070E, 0x30BD0
PLACEMENT_OWNERS = (PLACE, 0x10E340, 0xE24F0, RELOCATE, 0x1CD620, NODES, 0xBF0C0, BOUNDS,
                    0xBFC70, 0x144BF0, 0x145560, 0x144CA0, 0x144D00, WAKE)


def matrix_store_metadata(code, metadata):
    # Some callable matrix entry points share the same original instructions.
    metadata['sites'] = list({site['instruction']: site for site in metadata['sites']}.values())
    # Capstone marks the four 145560 MOVHPS memory destinations as reads.
    pair_stores = {0x1455D2, 0x145605, 0x145638, 0x145666}
    for site in metadata['sites']:
        if site['instruction'] in pair_stores:
            assert code.at(site['instruction']).mnemonic == 'movhps'
            assert len(site['operands']) == 1 and site['operands'][0]['bytes'] == 8
            site['operands'][0].update(read=False, write=True)


def placed_roots(frames, biped_rows):
    pub = MOVEMENT.publication
    body = pub.search.BODY
    rows = []
    for seed in biped_rows + frames:
        if seed['expected_provider'] != PLACE:
            continue
        row = copy.deepcopy(seed)
        is_biped = row.get('biped_transition', False)
        row.update(name=seed['name']+'_placed', stop_before_entries=[NORMALIZE_CALL] if is_biped else [],
                   terminal_stack_words=4 if is_biped else 0, root_placed=True,
                   max_steps=20000)
        definition = pub.BASE+0x5800
        tags = int.from_bytes(biped.retained(row, 0x4F0414, 4, 'before'), 'little')

        def put(address, word, width=4):
            ANIMATION.rejected.start.mode6.replace(row, address, word.to_bytes(width, 'little'))

        # BF0C0 and BFF20 consume a real definition and root matrix.
        # The placement branch is detached from BSP and simulation state.
        put(tags+8, definition)
        for offset in (0x10, 0xB4, 0xD4):
            put(body+offset, 0xFFFFFFFF)
        put(body+0xA0, 0x3F800000)
        put(body+0x112, 0xFFFF, 2)
        put(body+0x114, 0x34, 2)
        put(body+0x116, 0x900, 2)
        put(definition, 0 if is_biped else 3, 1)
        put(definition+0x38, 0xFFFFFFFF)
        for offset, value in ((4, .75), (8, .25), (0xC, -.5), (0x10, 1.5), (0x20, 2.), (0x24, .125)):
            put(definition+offset, pub.f(value))
        if not is_biped:
            put(body+0x84, 0x3F800000)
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
        (0xE7C29, PLACE), (0xF06C1, PLACE), (0xB9637, 0x10E340), (0xB9650, RELOCATE),
        (0xB959C, NODES), (0xBF074, BOUNDS), (0xB9692, WAKE), (NORMALIZE_CALL, NORMALIZE)))
    ref = MOVEMENT.original
    owners = tuple(dict.fromkeys((*ANIMATION.rejected.OWNERS, *ANIMATION.EFFECT_OWNERS,
        biped.frame.PLACEMENT, biped.frame.OBJECT_FRAME, biped.frame.BASIS, biped.BIPED_PLACEMENT,
        biped.PHYSICS, biped.ROOT_POINT, biped.INITIALIZE, biped.COMPONENT, *PLACEMENT_OWNERS)))
    metadata = ref.metadata(image, owners)
    matrix_store_metadata(code, metadata)
    metadata['trace_calls'] = [dict(entry=ANIMATION.rejected.ANIMATION_CHANGE, arguments=7, gp=True)]
    baseline = ANIMATION.rejected.start.inputs(image)
    rejection = ANIMATION.rejected.rejections(baseline)
    acceptance = ANIMATION.acceptances(image, rejection)
    frames = biped.frame.object_frames(acceptance)
    transitions = biped.placements(frames)
    placed = placed_roots(frames, transitions)
    rows = baseline + rejection + acceptance + frames + transitions + placed
    if args.focused:
        rows = placed[:4]+placed[28:30]
    for index, row in enumerate(rows):
        row['id'] = index
    ref.physical(ref.prepare(image, metadata, scratch), rows, 'mode6-root-placement')
    pub = MOVEMENT.publication
    body = pub.search.BODY
    placed_bipeds = placed_objects = 0
    for row in rows:
        assert row['completed'], row['name']
        if not row.get('root_placed'):
            if row.get('accepted_animation'):
                assert row['stopped_at'] == row.get('expected_provider', biped.frame.PLACEMENT), row['name']
            else:
                assert row['stopped_at'] == (ANIMATION.rejected.start.ANIMATION if row['expected_start'] else ref.STOP), row['name']
            continue
        is_biped = row.get('biped_transition', False)
        sites = set(row['executed_sites'])
        assert {row['provider_call'], PLACE, RELOCATE, 0x1CD620, NODES, BOUNDS, WAKE, 0xB969E} <= sites, row['name']
        assert not {0xBA570, 0xBA7E0, 0xBA630, 0x1DC270}.intersection(sites), row['name']
        assert len(row['calls']) == row['expected_attempts'], row['name']
        wanted = {body+0x64, body+0x68, body+0x6C, body+0x40, body+0x44, body+0x48, body+0x4C, body+0x900}
        assert wanted <= {store['address'] for store in row['writes']}, row['name']
        if is_biped:
            assert row['stopped_at'] == NORMALIZE_CALL and {0xE7C2F, 0xF070A, 0xE24F0} <= sites, row['name']
            assert row['boundary_gp'][0] == row['boundary_gp'][4]+0x14, row['name']
            assert biped.retained(row, body+0x3DC, 1, 'after') == b'\x04', row['name']
            placed_bipeds += 1
        else:
            assert row['stopped_at'] == ref.STOP and {0xF06C6, 0xF09A8, 0x200BF1} <= sites, row['name']
            assert 0x200B5F not in sites, row['name']
            placed_objects += 1

    frozen = MOVEMENT.ROOT / 'tests/fixtures/native_campaign_ai_movement_resume_tu15.json.gz'
    frozen_data = frozen.read_bytes()
    legacy = scratch / 'frozen-movement.json'
    legacy.write_bytes(gzip.decompress(frozen_data))
    original = scratch / 'mode6-root-placement.json'
    original.write_text(json.dumps(dict(image_sha256=MOVEMENT.NEW_PIN, backend='physical-unchanged-i386-offline',
        instruction_patches=[], supplied_original_outcomes=False, bank_encoding='sparse-runs-v1', cases=ref.compact(rows))))
    sources = MOVEMENT.run_compilers(scratch, args.output, original, legacy, 'original_movement_root_placement')
    assert frozen.read_bytes() == frozen_data
    report = dict(passed=True, cases=len(rows), original_sha256=MOVEMENT.NEW_PIN,
                  biped_placements_returned=placed_bipeds, object_actions_returned=placed_objects,
                  full_returns=sum(row['stopped_at'] == ref.STOP for row in rows),
                  original_instructions=sum(row['original_instructions'] for row in rows),
                  ordered_stores=sum(len(row['writes']) for row in rows),
                  remaining_calls=['F070E -> 30BD0 post-placement planar direction',
                                   '1ED83E -> 1CC310 active component', 'other B95D0 relocation states'],
                  retained_large_artifacts=[], scratch=str(scratch), frozen_fixture_sha256=hashlib.sha256(frozen_data).hexdigest(),
                  source_sha256={p: hashlib.sha256((MOVEMENT.ROOT / p).read_bytes()).hexdigest() for p in (
                      *sources, str(Path(__file__).relative_to(MOVEMENT.ROOT)))})
    (args.output / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
