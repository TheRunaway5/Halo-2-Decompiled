#!/usr/bin/env python3
"""Compare mode-4 movement-resume action preparation with unchanged TU1.5."""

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
from validate_native_campaign_ai_mode6_action_tu15 import ACTION, UP, replace


MODE4 = 0x26C800
OWNERS = (*authored.OWNERS, MODE4, 0x277D40)
ACTOR_DIRECTION = (0xBE800000, 0x80000000, 0x7FC12345)


def inputs(image):
    pub = movement.publication
    actor = pub.Scene.row(pub.ACTOR)
    seeds = [row for row in authored.inputs(image) if row['name'].startswith('mode4_post_action_')]
    variants = (
        dict(name='no_post_action', post=False, effect='skip'),
        dict(name='inactive_object_header', header=1, effect='skip'),
        dict(name='other_unit_stance', stance=5, effect='skip'),
        dict(name='no_character_vision', no_property=True, effect='skip'),
        dict(name='character_vision_excludes', property_bits=2, effect='skip'),
        dict(name='definition_flag_clear', flags=0, effect='skip'),
        dict(name='other_definition_flags', flags=0xBF, effect='skip'),
        dict(name='static_world', effect='request'),
        dict(name='static_scaled_frame', frame=0, effect='request'),
        dict(name='static_missing_frame', frame=1, effect='request'),
        dict(name='static_invalid_node', frame=2, effect='request'),
        dict(name='static_rotated_frame', flags=0xC0, frame=3, effect='request'),
        dict(name='dynamic_frame', dynamic=True, frame=0, effect='request'),
        dict(name='area_fallback_then_action', inactive=True, effect='request'),
        dict(name='second_lookup_loses_entry', alias=True, effect='reject'),
    )
    rows = []
    for seed in seeds:
        for variant in variants:
            row = copy.deepcopy(seed)
            row.update(id=len(rows), name=f'{variant["name"]}_{seed["before_fp"][2]:x}',
                       stop_before_entries=[ACTION], expected_effect=variant['effect'],
                       matrix=int(variant.get('post', True)))
            replace(row, actor + 0x227, bytes([0 if variant.get('inactive') else 1]))
            replace(row, actor + 0x290, struct.pack('<III', *ACTOR_DIRECTION))
            replace(row, pub.search.OBJROWS + 3, bytes([variant.get('header', 0)]))
            replace(row, pub.search.BODY + 0x3DC, bytes([variant.get('stance', 2)]))
            replace(row, pub.FLAGS + 4, struct.pack('<I', variant.get('property_bits', 0)))
            if variant.get('no_property'):
                replace(row, pub.CHAR + 0x34, struct.pack('<I', 0))
            definition = pub.FIRING + 0x20
            if variant.get('dynamic'):
                replace(row, actor + 0x4B8, struct.pack('<I', 0x80000000))
                replace(row, pub.DYN_ROWS + 8, struct.pack('<H', 1))
                replace(row, pub.DYN_ROWS + 0x40, struct.pack('<I', 1))
                definition = pub.DYN_ROWS + 0x44
            replace(row, definition, struct.pack('<3fHB', 3.25, -2.75, 5.5,
                                                variant.get('frame', 0xFFFF), variant.get('flags', 0x40)))
            replace(row, 0x474D10, struct.pack('<I', UP))
            replace(row, UP, struct.pack('<3f', 1.25, 2.5, -3.75))
            request = row['gp'][4] - 0x20
            data = bytearray([0xA5] * 32)
            if variant.get('alias'):
                # The request kind replaces a retained signed zone count.
                # Index 48 succeeds with 64 entries, then fails with 0x2F.
                # No observer mutation or supplied callee result is needed.
                replace(row, actor + 0x4B8, struct.pack('<I', 48))
                replace(row, pub.SCEN + 0x16C, struct.pack('<I', request - 0x28))
                struct.pack_into('<II', data, 0, 64, definition - 48 * 32)
            row['banks'].append(dict(address=request, before=data.hex()))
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
    assert all(code.at(site).operands[0].imm == target for site, target in (
        (0x200B96, 0x26C850), (0x200BB9, MODE4), (0x26C809, 0x26C850),
        (0x26C818, 0x218B20), (0x200BE3, ACTION)))
    dword = lambda address: int.from_bytes(image.read(address, 4), 'little')
    descriptor = dword(0x473D28 + 0x2F * 4)
    assert (descriptor, dword(descriptor)) == (0x473CB4, 0xEF130)
    assert code.at(0xEF151).operands[0].imm == 0xF05F0
    ref = movement.original
    owned = ref.prepare(image, ref.metadata(image, OWNERS), scratch)
    rows = ref.physical(owned, inputs(image), 'mode4-action')
    for row in rows:
        sites = set(row['executed_sites'])
        effect = row['expected_effect']
        assert row['completed'] and row['stopped_at'] == (ACTION if effect == 'request' else ref.STOP), row['name']
        assert (0x200BB9 in sites) == (effect != 'skip'), row['name']
        assert (0x200B5F in sites) == (effect == 'reject'), row['name']
        if effect == 'request':
            address = row['gp'][4] - 0x20
            assert row['boundary_gp'][7] == address
            packet = bytes.fromhex(next(bank['after'] for bank in row['banks'] if bank['address'] == address))
            assert len(packet) == 32 and struct.unpack_from('<I', packet)[0] == 0x2F
            assert struct.unpack_from('<III', packet, 16) == ACTOR_DIRECTION and packet[28:] == bytes([0xA5]) * 4
            assert {0x26C829, 0x26C82E, 0x26C834, 0x200BD0, 0x200BD4, 0x200BD8}.issubset(sites), row['name']
        elif effect == 'reject':
            assert {0x26C83F, 0x200B66}.issubset(sites), row['name']
    frozen = movement.ROOT / 'tests/fixtures/native_campaign_ai_movement_resume_tu15.json.gz'
    frozen_data = frozen.read_bytes()
    legacy = scratch / 'frozen-movement.json'
    legacy.write_bytes(gzip.decompress(frozen_data))
    complete = scratch / 'mode4-action.json'
    complete.write_text(json.dumps(dict(image_sha256=movement.NEW_PIN, backend='physical-unchanged-i386-offline',
        instruction_patches=[], supplied_original_outcomes=False, bank_encoding='sparse-runs-v1',
        cases=ref.compact(rows))))
    sources = movement.run_compilers(scratch, args.output, complete, legacy, 'original_mode4_action')
    assert frozen.read_bytes() == frozen_data
    report = dict(passed=True, cases=len(rows), original_sha256=movement.NEW_PIN,
                  complete_returns=sum(row['stopped_at'] == ref.STOP for row in rows),
                  complete_rejections=sum(row['expected_effect'] == 'reject' for row in rows),
                  original_action_packets=sum(row['stopped_at'] == ACTION for row in rows),
                  request_bytes=32, original_instructions=sum(row['original_instructions'] for row in rows),
                  ordered_stores=sum(len(row['writes']) for row in rows),
                  frozen_fixture_sha256=hashlib.sha256(frozen_data).hexdigest(),
                  remaining_call='200BE3 -> E8E50 (0x2F: EF130 -> F05F0)',
                  scratch=str(scratch), retained_large_artifacts=[],
                  source_sha256={p: hashlib.sha256((movement.ROOT / p).read_bytes()).hexdigest()
                                 for p in (*sources, str(Path(__file__).relative_to(movement.ROOT)))})
    (args.output / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
