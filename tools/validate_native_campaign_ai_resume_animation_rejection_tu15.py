#!/usr/bin/env python3
"""Compare mode-6 animation rejection and player history with unchanged TU1.5."""

import argparse
import copy
import gzip
import hashlib
import json
import os
from pathlib import Path
import struct

import validate_native_campaign_ai_resume_unit_action_tu15 as start


MOVEMENT = start.movement
ANIMATION_CHANGE = 0x111B10
MANAGER = 0x1D5320
MANAGER_FLAG_STORE = 0x1D53AC
HISTORY = 0x1EFA70
HISTORY_STORES = (0x1EEC65, 0x1EEC6D, 0x1EEC78)
OWNERS = (*start.OWNERS, start.ANIMATION, ANIMATION_CHANGE, MANAGER, 0x1D4E50, 0x1D46A0,
          0x1D45A0, 0x1E3150, 0x1E5810, 0x1E3420, 0x1E33D0, 0x2A0100, HISTORY, 0x1EEC30)


def rejections(seeds):
    pub = MOVEMENT.publication
    body = pub.search.BODY
    graph = pub.BASE + 0x5400
    players, player_rows, views, game_time = (0x1040000 + offset for offset in (0x1400, 0x1500, 0x1800, 0x1C00))
    result = []
    for seed in seeds:
        if seed['mode'] != 6 or not seed['name'].startswith('mode6_world_forward'):
            continue
        for client, local, cutscene in (('npc', None, False), ('remote', -1, False),
                                        ('local', 1, False), ('cutscene_local', 1, True)):
            row = copy.deepcopy(seed)
            row.update(id=len(seeds) + len(result), name=f'{seed["name"]}_{client}_animation_rejection',
                       stop_before_entries=[], observe_animation_attempts=True,
                       expected_start=False, expected_history=local == 1, expected_player=local is not None)
            row.pop('terminal_stack_words')

            def put(address, value, width=4):
                data = (value & ((1 << (width * 8)) - 1)).to_bytes(width, 'little')
                try:
                    start.mode6.replace(row, address, data)
                except ValueError:
                    row['banks'].append(dict(address=address, before=data.hex()))

            put(body + 0x12A, 0x400, 2)
            put(body + 0x33E, 0x600, 2)
            put(body + 0x13C, 0xFFFFFFFF if local is None else 0xB5430000)
            manager = body + 0x400
            for offset in (0, 0x70, 0x74, 0x78, 0x7C):
                put(manager + offset, 0xFFFFFFFF)
            put(manager + 0x68, 4)
            put(manager + 0x6E, 0xA5, 1)
            put(pub.TAGS + 4 * 16 + 8, graph)
            put(graph + 0x34, 0)
            put(graph + 0x54, 0)
            if local is not None:
                put(0x51DAF8, int(cutscene), 1)
                put(0x4F54F4, players)
                put(players + 0x44, player_rows)
                put(player_rows + 0x28, local, 2)
            if local == 1:
                put(0x52BE64, views)
                put(0x51DF54, game_time)
                put(game_time + 8, 250)
                history = views + 0x1B0 + 0x150
                oldest = (len(result) // 4) % 4
                for entry in range(4):
                    put(history + entry * 8, -5 if entry == oldest else 120 + entry)
                    put(history + entry * 8 + 4, 0xABAB5353)
                row['history_result'] = history + oldest * 8
            row['banks'].sort(key=lambda bank: bank['address'])
            result.append(row)
    return result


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
        (0xF063F, ANIMATION_CHANGE), (0xF0666, ANIMATION_CHANGE), (0x111BC9, MANAGER),
        (0xE8E9D, HISTORY), (0x1EFAA5, 0x1EEC30)))
    ref = MOVEMENT.original
    metadata = ref.metadata(image, OWNERS)
    metadata['trace_calls'] = [dict(entry=ANIMATION_CHANGE, arguments=7, gp=True)]
    baseline = start.inputs(image)
    rejection = rejections(baseline)
    assert len(rejection) == 28
    owned = ref.prepare(image, metadata, scratch)
    rows = ref.physical(owned, baseline + rejection, 'mode6-animation-rejection')
    for row in rows:
        sites = set(row['executed_sites'])
        expected_end = start.ANIMATION if row['expected_start'] else ref.STOP
        assert row['completed'] and row['stopped_at'] == expected_end, row['name']
        if not row.get('observe_animation_attempts'):
            continue
        assert {0xF063F, 0xF0666, 0xF09AC, 0x200B5F, 0x200B66}.issubset(sites), row['name']
        assert 0xF0679 not in sites and (HISTORY in sites) == row['expected_player'], row['name']
        calls = row['calls']
        assert len(calls) == 2 and all(call['gp'][0] == 0 for call in calls), row['name']
        for call, anim_name in zip(calls, (0x05000049, 0x0400000C)):
            assert call['arguments'] == [MOVEMENT.publication.UNIT, 0x0F000545, 0x07000101,
                                         0x07000101, anim_name, 0x3DCCCCCD, 0], row['name']
        flag_stores = [event for event in row['writes'] if event['instruction'] == MANAGER_FLAG_STORE]
        assert [(event['before'], event['written']) for event in flag_stores] == [('a5', 'a4'), ('a4', 'a4')], row['name']
        history = [event for event in row['writes'] if event['instruction'] in HISTORY_STORES]
        if row['expected_history']:
            assert [(event['address'] - row['history_result'], event['written']) for event in history] == [
                (0, 'fa000000'), (4, '2d00'), (6, '0000')], row['name']
        else:
            assert not history, row['name']

    frozen = MOVEMENT.ROOT / 'tests/fixtures/native_campaign_ai_movement_resume_tu15.json.gz'
    frozen_data = frozen.read_bytes()
    legacy = scratch / 'frozen-movement.json'
    legacy.write_bytes(gzip.decompress(frozen_data))
    observed = scratch / 'movement-animation-rejection.json'
    observed.write_text(json.dumps(dict(image_sha256=MOVEMENT.NEW_PIN, backend='physical-unchanged-i386-offline',
        instruction_patches=[], supplied_original_outcomes=False, bank_encoding='sparse-runs-v1',
        cases=ref.compact(rows))))
    sources = MOVEMENT.run_compilers(scratch, args.output, observed, legacy, 'original_movement_animation_rejection')
    assert frozen.read_bytes() == frozen_data
    report = dict(passed=True, cases=len(rows), original_sha256=MOVEMENT.NEW_PIN,
                  animation_rejections=len(rejection), animation_attempts=sum(len(row['calls']) for row in rejection),
                  manager_flag_writes=2 * len(rejection), complete_returns=sum(row['stopped_at'] == ref.STOP for row in rows),
                  player_calls=sum(row['expected_player'] for row in rejection),
                  local_player_history_writes=3 * sum(row['expected_history'] for row in rejection),
                  original_instructions=sum(row['original_instructions'] for row in rows),
                  ordered_stores=sum(len(row['writes']) for row in rows),
                  remaining_calls=['F05F0 animated graph or live animation channel', 'F0679 -> BBA80 after animation succeeds',
                                   'EF151 -> F05F0 (mode 4)'],
                  frozen_fixture_sha256=hashlib.sha256(frozen_data).hexdigest(),
                  scratch=str(scratch), retained_large_artifacts=[],
                  source_sha256={p: hashlib.sha256((MOVEMENT.ROOT / p).read_bytes()).hexdigest() for p in (
                      *sources, 'tools/observe_native_campaign_ai_vector_math_tu15.cpp',
                      str(Path(__file__).relative_to(MOVEMENT.ROOT)))})
    (args.output / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
