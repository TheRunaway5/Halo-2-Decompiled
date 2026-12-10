#!/usr/bin/env python3
"""Compare populated movement animation lookups and the accepted placement call."""

import argparse
import copy
import gzip
import hashlib
import json
import os
from pathlib import Path
import struct

import validate_native_campaign_ai_resume_animation_rejection_tu15 as rejected


MOVEMENT = rejected.MOVEMENT
PLACEMENT = 0xBBA80
EFFECT_OWNERS = (0x1E5C80, 0x1D5050, 0x1E4B70, 0x1E3320, 0x1D4F80, 0x1D36C0, 0x1D3660, 0x1CE720,
                 0x1CE810, 0x1CEC60, 0x1CF5B0, 0x1E58E0, 0xB8760, 0xB8780)


def acceptances(image, seeds):
    pub = MOVEMENT.publication
    body = pub.search.BODY
    manager, graph = body + 0x400, pub.BASE + 0x5400
    animation, mode, weapon_class, weapon_type, action = (graph + offset for offset in (0x280, 0x180, 0x1A0, 0x1C0, 0x200))
    time = 0x1041C00
    rows = []
    for seed in seeds:
        if seed['expected_player']:
            continue
        for key, calls in ((0x05000049, 1), (0x0400000C, 2)):
            row = copy.deepcopy(seed)
            row.update(name=f'{seed["name"].split("_npc_")[0]}_accepted_{key:08x}', stop_before_entries=[PLACEMENT],
                       terminal_stack_words=1, expected_attempts=calls, accepted_animation=True, max_steps=12000)

            def put(address, value, width=4):
                data = value.to_bytes(width, 'little')
                try:
                    rejected.start.mode6.replace(row, address, data)
                except ValueError:
                    row['banks'].append(dict(address=address, before=data.hex()))

            for address, pointer in ((graph+0x34, mode), (mode+4, weapon_class),
                                     (weapon_class+4, weapon_type), (weapon_type+4, action)):
                put(address, 1)
                put(address+4, pointer)
            put(mode, 0x0F000545)
            put(weapon_class, 0x07000083)
            put(weapon_type, 0x030000D9)
            put(action, key)
            put(action+4, 0x0000FFFF)  # Graph-local animation index zero.
            put(graph+0x30, animation)
            put(graph+0x50, graph+0x120)
            put(graph+0x104, 0xFFFFFFFF)  # The graph-local child sentinel.
            put(animation+0x14, 30, 2)
            put(animation+0x18, 1, 1)
            put(animation+0x30, 0xFFFFFFFF)
            for channel in (0, 0x20, 0x40):
                put(manager+channel, 0xFFFFFFFF)
                put(manager+channel+4, 0xFFFFFFFF)
            put(manager+0x70, 0x0F000545)
            put(manager+0x74, 0x07000083)
            put(manager+0x78, 0x030000D9)
            put(manager+0x7C, key)
            put(0x51DF20, 0, 2)
            put(0x51DF54, time)
            put(time+4, 0x3D088889)  # 30 Hz gameplay seconds per tick.
            row['banks'].append(dict(address=0x47C1B4, before=image.read(0x47C1B4, 0x24).hex()))
            row['banks'].sort(key=lambda bank: bank['address'])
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
    assert code.at(0xF0679).operands[0].imm == PLACEMENT
    ref = MOVEMENT.original
    metadata = ref.metadata(image, tuple(dict.fromkeys((*rejected.OWNERS, *EFFECT_OWNERS))))
    metadata['trace_calls'] = [dict(entry=rejected.ANIMATION_CHANGE, arguments=7, gp=True)]
    baseline = rejected.start.inputs(image)
    rejection = rejected.rejections(baseline)
    acceptance = acceptances(image, rejection)
    assert len(acceptance) == 14
    for index, row in enumerate(acceptance, len(baseline) + len(rejection)):
        row['id'] = index
    owned = ref.prepare(image, metadata, scratch)
    rows = ref.physical(owned, baseline + rejection + acceptance, 'mode6-accepted-animation')
    for row in rows:
        assert row['completed'], row['name']
        if row.get('accepted_animation'):
            assert row['stopped_at'] == PLACEMENT and row['terminal_stack'] == struct.pack('<I', 0xF067E).hex(), row['name']
            assert 0xF0679 in row['executed_sites'] and len(row['calls']) == row['expected_attempts'], row['name']
            assert (0xF0666 in row['executed_sites']) == (row['expected_attempts'] == 2), row['name']
        else:
            assert row['stopped_at'] == (rejected.start.ANIMATION if row['expected_start'] else ref.STOP), row['name']

    frozen = MOVEMENT.ROOT / 'tests/fixtures/native_campaign_ai_movement_resume_tu15.json.gz'
    frozen_data = frozen.read_bytes()
    legacy = scratch / 'frozen-movement.json'
    legacy.write_bytes(gzip.decompress(frozen_data))
    original = scratch / 'mode6-accepted-animation.json'
    original.write_text(json.dumps(dict(image_sha256=MOVEMENT.NEW_PIN, backend='physical-unchanged-i386-offline',
        instruction_patches=[], supplied_original_outcomes=False, bank_encoding='sparse-runs-v1', cases=ref.compact(rows))))
    sources = MOVEMENT.run_compilers(scratch, args.output, original, legacy, 'original_movement_animation_acceptance')
    assert frozen.read_bytes() == frozen_data
    report = dict(passed=True, cases=len(rows), original_sha256=MOVEMENT.NEW_PIN,
                  accepted=len(acceptance), first_attempt=sum(row['expected_attempts'] == 1 for row in acceptance),
                  second_attempt=sum(row['expected_attempts'] == 2 for row in acceptance),
                  accepted_animation_attempts=sum(len(row['calls']) for row in acceptance),
                  full_returns=sum(row['stopped_at'] == ref.STOP for row in rows),
                  original_instructions=sum(row['original_instructions'] for row in rows),
                  ordered_stores=sum(len(row['writes']) for row in rows),
                  remaining_call='F0679 -> BBA80', retained_large_artifacts=[], scratch=str(scratch),
                  frozen_fixture_sha256=hashlib.sha256(frozen_data).hexdigest(),
                  source_sha256={p: hashlib.sha256((MOVEMENT.ROOT / p).read_bytes()).hexdigest() for p in (
                      *sources, 'tools/observe_native_campaign_ai_vector_math_tu15.cpp',
                      str(Path(__file__).relative_to(MOVEMENT.ROOT)))})
    (args.output / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
