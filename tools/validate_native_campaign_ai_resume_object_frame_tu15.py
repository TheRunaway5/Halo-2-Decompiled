#!/usr/bin/env python3
"""Compare the accepted movement action's attachment dispatch and native object frame."""

import argparse
import copy
import gzip
import hashlib
import json
import os
from pathlib import Path
import struct

import validate_native_campaign_ai_resume_animation_acceptance_tu15 as animation


MOVEMENT = animation.MOVEMENT
PLACEMENT = animation.PLACEMENT
OBJECT_FRAME, BASIS = 0xBC190, 0x144BF0
EFFECTS = (
    ('unattached_biped_frame', False, 0, 0, 0xE7BE0, 0xF0705, 2),
    ('unattached_object_place', False, 3, 0x80, 0xB95D0, 0xF06C1, 4),
    ('unattached_object_activation', False, 3, 0xC0, 0xBA870, 0xF0698, 1),
    ('attached_unit_exit', True, 0, 0, 0xCEA70, 0xBBAB0, 1),
    ('attached_object_detach', True, 3, 0, 0xBBAC0, 0xBBAB8, 1),
)


def object_frames(seeds):
    pub = MOVEMENT.publication
    body = pub.search.BODY
    rows = []
    for seed in seeds:
        for label, attached, kind, flags, target, call, stack_words in EFFECTS:
            row = copy.deepcopy(seed)
            row.update(name=f'{seed["name"]}_{label}', stop_before_entries=[target],
                       expected_provider=target, provider_call=call, terminal_stack_words=stack_words)

            def put(address, value, width=4):
                animation.rejected.start.mode6.replace(row, address, value.to_bytes(width, 'little'))

            put(body+0xAA, kind, 1)
            put(body+0xC0, flags, 1)
            put(body+0x14, 0x56780007 if attached else 0xFFFFFFFF)
            if attached:
                # A real header and parent allow the upstream B9390 walk to
                # exercise attachment before the selected provider is reached.
                parent_body = pub.WORLD+0x4000
                parent_header = pub.search.OBJROWS+7*12
                put(parent_header+8, parent_body)
                put(parent_body+0x14, 0xFFFFFFFF)
            if target == 0xE7BE0:
                basis = (13.25, -5.5, 0.5, 0.70710678, 0.70710678, 0.0, -0.5, 0.5, 0.70710678)
                animation.rejected.start.mode6.replace(row, body+0x64, struct.pack('<9f', *basis))
                frame = row['gp'][4]-0x124
                for offset, size in ((0x14, 12), (0x34, 52)):
                    row['banks'].append(dict(address=frame+offset, before=(bytes([0xA5])*size).hex()))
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
    assert all(code.at(site).operands[0].imm == target for site, target in (
        (0xF0679, PLACEMENT), (0xF06F8, OBJECT_FRAME), (0xBC1B8, BASIS), *((e[5], e[4]) for e in EFFECTS)))
    ref = MOVEMENT.original
    owners = tuple(dict.fromkeys((*animation.rejected.OWNERS, *animation.EFFECT_OWNERS, PLACEMENT, OBJECT_FRAME, BASIS)))
    metadata = ref.metadata(image, owners)
    metadata['trace_calls'] = [dict(entry=animation.rejected.ANIMATION_CHANGE, arguments=7, gp=True)]
    baseline = animation.rejected.start.inputs(image)
    rejection = animation.rejected.rejections(baseline)
    acceptance = animation.acceptances(image, rejection)
    frames = object_frames(acceptance)
    assert len(frames) == 70
    for index, row in enumerate(acceptance + frames, len(baseline) + len(rejection)):
        row['id'] = index
    owned = ref.prepare(image, metadata, scratch)
    rows = ref.physical(owned, baseline + rejection + acceptance + frames, 'mode6-object-frame')
    for row in rows:
        assert row['completed'], row['name']
        if not row.get('accepted_animation'):
            assert row['stopped_at'] == (animation.rejected.start.ANIMATION if row['expected_start'] else ref.STOP), row['name']
            continue
        target = row.get('expected_provider', PLACEMENT)
        assert row['stopped_at'] == target and len(row['calls']) == row['expected_attempts'], row['name']
        if target == PLACEMENT:
            continue
        sites = set(row['executed_sites'])
        assert {0xF0679, PLACEMENT, row['provider_call']}.issubset(sites), row['name']
        if target == 0xE7BE0:
            assert {0xBBABE, 0xF06F8, 0xBC1B8, 0xBC1F4}.issubset(sites), row['name']
            frame = row['gp'][4]-0x124
            packet = row['gp'][4]-0x20
            assert row['terminal_stack'] == struct.pack('<II', 0xF070A, packet+8).hex(), row['name']
            vector = next(bank for bank in row['banks'] if bank['address'] == frame+0x14)
            basis = next(bank for bank in row['banks'] if bank['address'] == frame+0x34)
            assert bytes.fromhex(vector['after'])[-4:] == bytes(4) and bytes.fromhex(basis['after'])[-12:] == struct.pack('<3f', 13.25, -5.5, 0.5)
        elif target in (0xCEA70, 0xBBAC0):
            assert 0xBBABE not in sites, row['name']
        else:
            assert 0xBBABE in sites and OBJECT_FRAME not in sites, row['name']

    frozen = MOVEMENT.ROOT / 'tests/fixtures/native_campaign_ai_movement_resume_tu15.json.gz'
    frozen_data = frozen.read_bytes()
    legacy = scratch / 'frozen-movement.json'
    legacy.write_bytes(gzip.decompress(frozen_data))
    original = scratch / 'mode6-object-frame.json'
    original.write_text(json.dumps(dict(image_sha256=MOVEMENT.NEW_PIN, backend='physical-unchanged-i386-offline',
        instruction_patches=[], supplied_original_outcomes=False, bank_encoding='sparse-runs-v1', cases=ref.compact(rows))))
    sources = MOVEMENT.run_compilers(scratch, args.output, original, legacy, 'original_movement_object_frame')
    assert frozen.read_bytes() == frozen_data
    report = dict(passed=True, cases=len(rows), original_sha256=MOVEMENT.NEW_PIN,
                  branch_cases={label:sum(row.get('expected_provider') == target for row in frames)
                                for label, _, _, _, target, _, _ in EFFECTS},
                  no_parent_returns=sum(row['expected_provider'] not in (0xCEA70, 0xBBAC0) for row in frames),
                  full_returns=sum(row['stopped_at'] == ref.STOP for row in rows),
                  original_instructions=sum(row['original_instructions'] for row in rows),
                  ordered_stores=sum(len(row['writes']) for row in rows),
                  remaining_calls=['F0705 -> E7BE0 biped placement and physics', 'F06C1 -> B95D0 object placement',
                                   'F0698 -> BA870 object activation', 'BBAB0 -> CEA70 seat exit', 'BBAB8 -> BBAC0 detach'],
                  retained_large_artifacts=[], scratch=str(scratch), frozen_fixture_sha256=hashlib.sha256(frozen_data).hexdigest(),
                  source_sha256={p: hashlib.sha256((MOVEMENT.ROOT / p).read_bytes()).hexdigest() for p in (
                      *sources, 'src/physics/runtime/native_tu15_basis_matrix_systems.hpp',
                      'tools/observe_native_campaign_ai_vector_math_tu15.cpp', str(Path(__file__).relative_to(MOVEMENT.ROOT)))})
    (args.output / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
