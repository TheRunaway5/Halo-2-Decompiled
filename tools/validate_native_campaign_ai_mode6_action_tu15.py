#!/usr/bin/env python3
"""Compare mode-6 action preparation and returned rejections with TU1.5."""

import argparse
import copy
import gzip
import hashlib
import json
import os
from pathlib import Path
import struct

import validate_native_campaign_ai_authored_resume_tu15 as authored
import validate_native_campaign_ai_moving_frame_resume_tu15 as movement


MODE6, ORIENTATION, ACTION = 0x26C7A0, 0x2A73D0, 0xE8E50
UP = 0x1041FE0
OWNERS = tuple(dict.fromkeys((*authored.OWNERS, MODE6, ORIENTATION, 0x218880, 0x145140, 0x30BD0)))


def replace(row, address, data):
    for bank in row['banks']:
        offset = address - bank['address']
        raw = bytearray.fromhex(bank['before'])
        if 0 <= offset <= len(raw) - len(data):
            raw[offset:offset + len(data)] = data
            bank['before'] = raw.hex()
            return
    raise ValueError(hex(address))


def inputs(image):
    pub = movement.publication
    actor = pub.Scene.row(pub.ACTOR)
    seeds = [row for row in authored.inputs(image) if row['name'].startswith('mode6_post_action_')]
    variants = (
        dict(name='missing_definition', key=0xFFFFFFFF, launched=False),
        dict(name='invalid_goal_index', key=0xFFFF, launched=False),
        dict(name='world_forward', launched=True),
        dict(name='world_yaw_and_pitch', yaw=1.05, pitch=0.28, launched=True),
        dict(name='world_vertical', pitch=1.5707963267948966, launched=False),
        dict(name='authored_up_vertical', up=(0., 0., 1.), launched=False),
        dict(name='authored_up_tilted', up=(1., 2., 3.), launched=True),
        dict(name='moving_scaled', frame=0, yaw=0.3, pitch=-0.4, launched=True),
        dict(name='moving_rotated', frame=3, yaw=-0.7, pitch=0.4, launched=True),
        dict(name='missing_frame_object', frame=1, launched=False),
        dict(name='invalid_frame_node', frame=2, launched=False),
        dict(name='small_horizontal', pitch=1.57074, launched=False),
        dict(name='long_enough_horizontal', pitch=1.57064, launched=True),
        dict(name='yaw_positive_infinity', yaw_bits=0x7F800000, launched=False),
        dict(name='pitch_signaling_nan', pitch_bits=0x7F812345, launched=False),
        dict(name='authored_area_then_action', inactive=True, launched=True),
    )
    rows = []
    for seed in seeds:
        for variant in variants:
            row = copy.deepcopy(seed)
            row.update(id=len(rows), name=f'{variant["name"]}_{seed["before_fp"][2]:x}',
                       stop_before_entries=[ACTION], expected_launch=variant['launched'])
            replace(row, actor + 0x227, bytes([0 if variant.get('inactive') else 1]))
            replace(row, actor + 0x4b8, struct.pack('<I', variant.get('key', 0)))
            replace(row, pub.FIRING + 0xC, struct.pack('<H', variant.get('frame', 0xFFFF)))
            replace(row, pub.FIRING + 0xE, bytes([0x80 if 'up' in variant else 0]))
            replace(row, pub.FIRING + 0x18, struct.pack('<II',
                variant.get('yaw_bits', pub.f(variant.get('yaw', 0.))),
                variant.get('pitch_bits', pub.f(variant.get('pitch', 0.)))))
            replace(row, 0x474D10, struct.pack('<I', UP))
            replace(row, UP, struct.pack('<3f', *variant.get('up', (0., 0., 1.))))
            request = row['gp'][4] - 0x20
            row['banks'].append(dict(address=request, before=(bytes([0xA5]) * 32).hex()))
            row['banks'].sort(key=lambda bank: bank['address'])
            rows.append(row)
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
    assert all(code.at(pc).operands[0].imm == target for pc, target in (
        (0x200B56, MODE6), (0x26C7C6, ORIENTATION), (0x2A7435, 0x218880),
        (0x26C7D9, 0x30BD0), (0x200BE3, ACTION)))
    dword = lambda address: int.from_bytes(image.read(address, 4), 'little')
    descriptor = dword(0x473D28 + 0x2D * 4)
    assert (descriptor, dword(descriptor)) == (0x473C94, 0xEF270)
    assert code.at(0xEF2E4).operands[0].imm == 0xF05F0
    ref = movement.original
    owned = ref.prepare(image, ref.metadata(image, OWNERS), scratch)
    rows = ref.physical(owned, inputs(image), 'mode6-action')
    for row in rows:
        sites = row['executed_sites']
        assert row['completed'] and 0x200B56 in sites, row['name']
        target = ACTION if row['expected_launch'] else ref.STOP
        assert row['stopped_at'] == target, row['name']
        if target == ACTION:
            assert 0x200BE3 in sites and row['boundary_gp'][7] == row['gp'][4] - 0x20
        else:
            assert {0x200B5F, 0x200B66}.issubset(sites), row['name']
    frozen = movement.ROOT / 'tests/fixtures/native_campaign_ai_movement_resume_tu15.json.gz'
    frozen_data = frozen.read_bytes()
    legacy = scratch / 'frozen-movement.json'
    legacy.write_bytes(gzip.decompress(frozen_data))
    complete = scratch / 'mode6-action.json'
    complete.write_text(json.dumps(dict(image_sha256=movement.NEW_PIN, backend='physical-unchanged-i386-offline',
        instruction_patches=[], supplied_original_outcomes=False, bank_encoding='sparse-runs-v1',
        cases=ref.compact(rows))))
    sources = movement.run_compilers(scratch, args.output, complete, legacy, 'original_mode6_action')
    assert frozen.read_bytes() == frozen_data
    report = dict(passed=True, cases=len(rows), original_sha256=movement.NEW_PIN,
                  complete_returns=sum(row['stopped_at'] == ref.STOP for row in rows),
                  original_action_packets=sum(row['stopped_at'] == ACTION for row in rows),
                  request_bytes=32, original_instructions=sum(row['original_instructions'] for row in rows),
                  ordered_stores=sum(len(row['writes']) for row in rows),
                  frozen_fixture_sha256=hashlib.sha256(frozen_data).hexdigest(),
                  remaining_call='200BE3 -> E8E50 (0x2D: EF270 -> F05F0)',
                  scratch=str(scratch), retained_large_artifacts=[],
                  source_sha256={p: hashlib.sha256((movement.ROOT / p).read_bytes()).hexdigest()
                                 for p in (*sources, str(Path(__file__).relative_to(movement.ROOT)))})
    (args.output / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
