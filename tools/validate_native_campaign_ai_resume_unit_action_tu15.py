#!/usr/bin/env python3
"""Compare both accepted movement action starts through the actual F05F0 call."""

import argparse
import gzip
import hashlib
import json
import os
from pathlib import Path
import struct

import validate_native_campaign_ai_mode4_action_tu15 as mode4
import validate_native_campaign_ai_mode6_action_tu15 as mode6
import validate_native_campaign_ai_moving_frame_resume_tu15 as movement


ANIMATION, WAKE, START4, START6 = 0xF05F0, 0xB9390, 0xEF130, 0xEF270
ACTION_DEFINITIONS = 0x473D28
OWNERS = tuple(dict.fromkeys((*mode4.OWNERS, *mode6.OWNERS, mode6.ACTION, WAKE, START4, START6)))


def inputs(image):
    pub = movement.publication
    objects = pub.search.OBJROWS
    body = pub.search.BODY
    parents = ((0x56780007, pub.WORLD + 0x4000), (0x123F0008, pub.WORLD + 0x5000))
    rows = mode4.inputs(image) + mode6.inputs(image)
    accepted = 0
    for index, row in enumerate(rows):
        prepared = row.get('expected_effect') == 'request' or row.get('expected_launch', False)
        row.update(id=index, stop_before_entries=[ANIMATION], expected_start=prepared, expected_wakes=0)
        if not prepared:
            continue
        mode = row['mode']
        action = 0x2F if mode == 4 else 0x2D
        descriptor_slot = ACTION_DEFINITIONS + action * 4
        descriptor = int.from_bytes(image.read(descriptor_slot, 4), 'little')
        row['banks'].extend(dict(address=a, before=image.read(a, 4).hex()) for a in (descriptor_slot, descriptor))
        row['banks'].sort(key=lambda bank: bank['address'])
        row['terminal_stack_words'] = 5
        wake = accepted % 3
        accepted += 1
        row['name'] = f'mode{mode}_{row["name"]}_wake_{wake}'
        row['expected_wakes'] = (0, 1, 3)[wake]
        mode6.replace(row, objects + 2, bytes([0x32 if wake == 0 else 0x30]))
        mode6.replace(row, body + 0x14, struct.pack('<I', parents[0][0] if wake == 2 else 0xFFFFFFFF))
        if wake == 2:
            for ((datum, parent_body), next_parent) in zip(parents, (parents[1][0], 0xFFFFFFFF)):
                header = objects + 12 * (datum & 0xFFFF)
                mode6.replace(row, header + 2, bytes([0x48]))
                mode6.replace(row, header + 8, struct.pack('<I', parent_body))
                mode6.replace(row, parent_body + 0x14, struct.pack('<I', next_parent))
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
        (0x200BE3, mode6.ACTION), (0xE8E60, WAKE), (0xEF151, ANIMATION), (0xEF2E4, ANIMATION)))
    ref = movement.original
    owned = ref.prepare(image, ref.metadata(image, OWNERS), scratch)
    rows = ref.physical(owned, inputs(image), 'movement-action-start')
    for row in rows:
        sites = set(row['executed_sites'])
        assert row['completed'] and row['stopped_at'] == (ANIMATION if row['expected_start'] else ref.STOP), row['name']
        wakes = [event for event in row['writes'] if event['instruction'] == 0xB93C8]
        assert len(wakes) == row['expected_wakes'], row['name']
        if row['expected_start']:
            request = row['gp'][4] - 0x20
            start, call, point, direction = (START4, 0xEF151, 4, 16) if row['mode'] == 4 else (START6, 0xEF2E4, 8, 20)
            action, stance_key = (4, 0x0400069D) if row['mode'] == 4 else (5, 0x05000049)
            assert {mode6.ACTION, WAKE, 0xE8E67, start, call}.issubset(sites), row['name']
            assert row['terminal_stack'] == struct.pack('<5I', call + 5, action, stance_key,
                                                       request + point, request + direction).hex(), row['name']
    frozen = movement.ROOT / 'tests/fixtures/native_campaign_ai_movement_resume_tu15.json.gz'
    frozen_data = frozen.read_bytes()
    legacy = scratch / 'frozen-movement.json'
    legacy.write_bytes(gzip.decompress(frozen_data))
    original = scratch / 'movement-action-start.json'
    original.write_text(json.dumps(dict(image_sha256=movement.NEW_PIN, backend='physical-unchanged-i386-offline',
        instruction_patches=[], supplied_original_outcomes=False, bank_encoding='sparse-runs-v1',
        cases=ref.compact(rows))))
    sources = movement.run_compilers(scratch, args.output, original, legacy, 'original_movement_action_start')
    assert frozen.read_bytes() == frozen_data
    sources = (*sources, 'cmake/CampaignNativeAiPublication.cmake', 'tools/observe_native_campaign_ai_vector_math_tu15.cpp',
               str(Path(__file__).relative_to(movement.ROOT)))
    report = dict(passed=True, cases=len(rows), original_sha256=movement.NEW_PIN,
                  complete_returns=sum(row['stopped_at'] == ref.STOP for row in rows),
                  mode4_animation_calls=sum(row['stopped_at'] == ANIMATION and row['mode'] == 4 for row in rows),
                  mode6_animation_calls=sum(row['stopped_at'] == ANIMATION and row['mode'] == 6 for row in rows),
                  wake_header_stores=sum(row['expected_wakes'] for row in rows), terminal_stack_bytes=20,
                  original_instructions=sum(row['original_instructions'] for row in rows),
                  ordered_stores=sum(len(row['writes']) for row in rows),
                  frozen_fixture_sha256=hashlib.sha256(frozen_data).hexdigest(),
                  remaining_calls=['EF151 -> F05F0 (mode 4)', 'EF2E4 -> F05F0 (mode 6)'],
                  scratch=str(scratch), retained_large_artifacts=[],
                  source_sha256={p: hashlib.sha256((movement.ROOT / p).read_bytes()).hexdigest() for p in sources})
    (args.output / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
