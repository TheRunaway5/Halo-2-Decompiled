#!/usr/bin/env python3
"""Check authored-area movement resume decisions against unchanged TU1.5."""

import argparse
import gzip
import hashlib
import json
import os
from pathlib import Path

import validate_native_campaign_ai_moving_frame_resume_tu15 as movement


RESUME, AREA_QUERY, AREA_MATCH = 0x200A40, 0x26C2A0, 0x26C350
SQUAD_POOL, SQUAD, DEFINITION, ORDER, PRIMARY, SECONDARY, AREAS = (
    0x1040000 + offset for offset in (0x100, 0x200, 0x500, 0x600, 0x800, 0x900, 0x1000))
OWNERS = (RESUME, AREA_QUERY, AREA_MATCH, 0x20D180, 0x20D2D0, 0x1EBBD0,
          0x26C850, 0x218D90, 0x1ECC40, *movement.ENTRIES[4:])


def inputs(image):
    pub = movement.publication
    actor = pub.Scene.row(pub.ACTOR)
    rows = []

    def make(name, mode, fp, *, path='default', squad=0, target=0, fallback=0, area_hit=True,
             active=True, far=False, frame=0xFFFF, kinds=5, kind=0, secondary=False,
             vehicle=False, ranges=((0, 1), (0, 0)), post_action=False, position=None):
        scene = pub.Scene()
        if position is None:
            position = (8., 8., 8.) if far else (3., -2., 0.5) if frame == 0 else (0., 0., 0.)
        scene.actor(pub.ACTOR, action=mode, position=position,
                    raw={0x227: (0, 1), 0x30: squad, 0x4e8: (fallback, 1),
                         0x3f2: (kinds == 7, 1), 0x4b8: target, 0x4cc: pub.f(1.)})
        if vehicle:
            scene.put(actor + 0x26C, pub.UNIT)
        if post_action:
            scene.world.put(pub.search.BODY + 0x3DC, 2, 1)
            if mode == 4:
                scene.character(vision=0)
        scene.zone(0, [((0., 0., 0.), frame, 0, 0), ((0., 0., 0.), frame, 0, 0)])
        scene.put(pub.SCEN + 0x164, DEFINITION)
        scene.put(pub.SCEN + 0x168, 1)
        scene.put(pub.SCEN + 0x244, ORDER)
        scene.put(pub.ZONES + 0x30, len(ranges))
        scene.put(pub.ZONES + 0x34, AREAS)
        data = bytearray(0x2000)
        arena = 0x1040000

        def put(address, value, width=4):
            offset = address - arena
            data[offset:offset + width] = (value & ((1 << (width * 8)) - 1)).to_bytes(width, 'little')

        put(SQUAD_POOL + 0x44, SQUAD)
        put(SQUAD + 0x2A, 0 if path == 'order' else 0xFFFF, 2)
        put(SQUAD + 0x60, secondary, 1)
        put(SQUAD + 0x80, 0 if path == 'pairs' else 0xFFFFFFFF)
        put(SQUAD + 0x30, 2, 1)
        put(SQUAD + 0x34, 0, 2)
        put(SQUAD + 0x38, 1, 2)
        put(ORDER + 0x54, 2)
        put(ORDER + 0x58, PRIMARY)
        put(ORDER + 0x5C, 2)
        put(ORDER + 0x60, SECONDARY)
        for entries in (PRIMARY, SECONDARY):
            put(entries, kind, 1)
            put(entries + 8, kind, 1)
            put(entries + 14, 1, 2)
        for index, (first, count) in enumerate(ranges):
            area = AREAS + index * 0x88
            put(area + 0x20, vehicle)
            put(area + 0x38, first, 2)
            put(area + 0x3A, count, 2)
        row = pub.make(image, rows, name, RESUME, scene, (int(post_action), 0), fp=fp, max_steps=4000)
        row['gp'][0] = pub.ACTOR
        row['banks'] += [dict(address=arena, before=data.hex()),
                         dict(address=0x52BE7C, before=SQUAD_POOL.to_bytes(4, 'little').hex())]
        row['banks'].sort(key=lambda bank: bank['address'])
        row['stop_before_entries'] = [0x26C850 if mode == 4 else 0x26C7A0] if post_action else []
        row.update(mode=mode, expected_area=area_hit, expected_active=active)

    for index, fp in enumerate(pub.FP_PROFILES):
        for mode in (4, 5, 6):
            make(f'mode{mode}_near_{index}', mode, fp)
            make(f'mode{mode}_far_{index}', mode, fp, far=True, fallback=1, active=False)
            make(f'mode{mode}_area_empty_fallback_{index}', mode, fp,
                 target=1, fallback=1, area_hit=False)
            make(f'mode{mode}_framed_{index}', mode, fp, frame=0)
        for name, kwargs in (
                ('without_squad', dict(squad=0xFFFFFFFF, area_hit=False, active=False)),
                ('sentinel_low_squad', dict(squad=0x0000FFFF, area_hit=False, active=False)),
                ('negative_interval_start', dict(ranges=((-1, 2), (0, 0)))),
                ('isolated_zone', dict(target=0x10000, area_hit=False, active=False)),
                ('dynamic_goal', dict(target=0x80000000, area_hit=False, active=False)),
                ('second_area', dict(target=1, ranges=((0, 1), (1, 1)))),
                ('vehicle_pairs', dict(path='pairs', target=1, vehicle=True, ranges=((0, 1), (1, 1)))),
                ('order_kind1_mask5', dict(path='order', kind=1, area_hit=False, active=False)),
                ('order_kind1_mask7', dict(path='order', kind=1, kinds=7)),
                ('order_secondary_wrapped_kind', dict(path='order', kind=33, kinds=7, secondary=True))):
            make(f'{name}_{index}', 4, fp, **kwargs)
        make(f'mode6_post_action_{index}', 6, fp, post_action=True)
        make(f'mode4_post_action_{index}', 4, fp, target=1, fallback=1, area_hit=False, post_action=True)
        for distance in (0x3F999999, 0x3F99999A):
            make(f'near_padded_threshold_{distance:x}_{index}', 5, fp,
                 position=(distance, 0., 0.), active=None)
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = movement.Xbe(movement.NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == movement.NEW_PIN
    code = movement._Code(image, '.text')
    assert code.at(0x200AA1).operands[0].imm == AREA_QUERY
    assert code.at(0x26C31C).operands[0].imm == AREA_MATCH
    assert code.at(0x200AC9).operands[0].imm == 0x218D90
    ref = movement.original
    owned = ref.prepare(image, ref.metadata(image, OWNERS), scratch)
    rows = ref.physical(owned, inputs(image), 'authored-resume')
    for row in rows:
        sites = row['executed_sites']
        assert row['completed'] and 0x200AA1 in sites
        assert (0x200AB8 in sites) == row['expected_area'], row['name']
        row['activated'] = 0x200AEA in sites
        if row['expected_active'] is not None:
            assert row['activated'] == row['expected_active'], row['name']
        assert row['stopped_at'] == (row['stop_before_entries'] or [ref.STOP])[0]
    near_threshold = [row for row in rows if row['expected_active'] is None]
    assert {row['activated'] for row in near_threshold} == {False, True}
    frozen = movement.ROOT / 'tests/fixtures/native_campaign_ai_movement_resume_tu15.json.gz'
    original_frozen = frozen.read_bytes()
    legacy = scratch / 'frozen-movement.json'
    legacy.write_bytes(gzip.decompress(original_frozen))
    fresh = scratch / 'authored-resume.json'
    fresh.write_text(json.dumps(dict(image_sha256=movement.NEW_PIN, backend='physical-unchanged-i386-offline',
        instruction_patches=[], supplied_original_outcomes=False, bank_encoding='sparse-runs-v1',
        cases=ref.compact(rows))))
    files = movement.run_compilers(scratch, args.output, fresh, legacy, 'original_authored_resume_returns')
    assert frozen.read_bytes() == original_frozen
    files = (*files, 'src/campaign/ai/native_campaign_authored_area_iterator_tu15.hpp',
             str(Path(__file__).relative_to(movement.ROOT)))
    report = dict(passed=True, cases=len(rows), original_sha256=movement.NEW_PIN,
                  complete_returns=sum(row['stopped_at'] == ref.STOP for row in rows),
                  deeper_mode4_boundaries=sum(row['stopped_at'] == 0x26C850 for row in rows),
                  deeper_mode6_boundaries=sum(row['stopped_at'] == 0x26C7A0 for row in rows),
                  accepted_area_cases=sum(row['expected_area'] for row in rows),
                  activated_cases=sum(row['activated'] for row in rows),
                  padded_threshold_cases=len(near_threshold),
                  original_instructions=sum(row['original_instructions'] for row in rows),
                  ordered_stores=sum(len(row['writes']) for row in rows),
                  fixture_unchanged_sha256=hashlib.sha256(original_frozen).hexdigest(),
                  scratch=str(scratch), retained_large_artifacts=[],
                  source_sha256={p: hashlib.sha256((movement.ROOT / p).read_bytes()).hexdigest() for p in files})
    (args.output / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
