#!/usr/bin/env python3
"""Match complete original campaign roster activation with native owners."""

import argparse
import copy
import json
import os
import struct
from pathlib import Path

import validate_native_campaign_map_local_control_tu15 as local
import validate_native_campaign_map_player_cold_return_tu15 as player
import validate_native_campaign_map_participants_tu15 as participants
from validate_native_campaign_map_player_creation_tu15 import (
    BITMAP, GAME, NEW_DEFAULT, NEW_PIN, OBSERVER, PLAYERS, POOL, RECORDS, ROOT, STRIDE,
    Xbe, abi, digest, physical, run, words,
)


def inputs(scratch):
    templates = [item for item in player.inputs(scratch) if item['initial_count'] == 0 and
        item['condition'] in ('matched', 'inactive') and item['name'].startswith(('campaign_first', 'campaign_later'))]
    originals = {case['slots'][0]: case for case in participants.cases() if case['return_pc'] == participants.CREATE}
    rows = []
    for template in templates:
        candidate = originals[template['slot']]
        banks = {bank['address']: bytearray.fromhex(bank['before']) for bank in template['banks']}
        base = {bank['address']: bytearray.fromhex(bank['before']) for bank in candidate['banks']}
        banks[PLAYERS] = base[PLAYERS]
        struct.pack_into('<I', banks[PLAYERS], 0, 0)
        struct.pack_into('<IIII', banks[PLAYERS], 0xc, *(0xffffffff,) * 4)
        options = banks[GAME]
        start = 0x2dc + template['slot'] * 0xe4
        current = bytes(options[start:start + 0xe4])
        for slots in ((), (template['slot'],), (0, 9, 15)):
            for slot in range(16):
                at = 0x2dc + slot * 0xe4
                options[at:at + 0xe4] = current if slot in slots else bytes(0xe4)
            row = copy.deepcopy(candidate)
            rows.append(dict(row, id=len(rows), name=f'{template["name"]}_slots_{slots}',
                slots=slots, is_inactive=template['condition'] == 'inactive', initial_salt=template['salt'],
                return_pc=participants.RETURN, banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())]))
    return rows


def comparison_rows(scratch):
    cases = inputs(scratch)
    entries = {row['id']: row for row in physical(scratch, [dict(row, return_pc=participants.ENTRY)
        for row in copy.deepcopy(cases)], 'actual-191e10-roster-entry')}
    results = []
    for row in physical(scratch, cases, 'complete-191e10-roster-original'):
        initial = entries[row['id']]
        assert initial['completed'] and row['completed'] and local.TAIL_SITE in row['executed_sites'] and 0x1ef87b in row['executed_sites']
        thunks = [item for item in row['writes'] if item['instruction'] == 0x13a975]
        assert len(thunks) == len(row['slots'])
        banks = {bank['address']: bytes.fromhex(bank['after']) for bank in row['banks']}
        assert banks[BITMAP] == words(sum(1 << index for index in row['slots']))
        assert struct.unpack_from('<I', banks[PLAYERS])[0] == (0 if row['is_inactive'] else len(row['slots']))
        salt = row['initial_salt']
        for slot in row['slots']:
            assert struct.unpack_from('<H', banks[RECORDS], slot * STRIDE)[0] == salt
            salt = 0x8000 if salt == 0xfffe else salt + 1
        assert struct.unpack_from('<H', banks[POOL], 0x40)[0] == salt
        assert banks[GAME][0x1120] == 0
        starts = {bank['address']: bank['after'] for bank in initial['banks']}
        results.append(dict(name=row['name'], start=abi(initial), end=abi(row), slots=row['slots'],
            stores=row['writes'][len(initial['writes']):],
            banks=[dict(bank, before=starts[bank['address']]) for bank in row['banks']]))
    return results


DRIVER = player.DRIVER.replace(
    '#include "campaign/native_campaign_map_player_cold_roster_tu15.hpp"',
    '#include "campaign/native_campaign_map_player_cold_roster_tu15.hpp"\n'
    '#include "campaign/native_campaign_map_participants_tu15.hpp"\n'
    '#include "campaign/native_campaign_map_local_control_tu15.hpp"',
)
DRIVER = DRIVER[:DRIVER.index('        services.required_owner =')] + r'''
        int players_created = 0;
        int control_returns = 0;
        services.required_owner = [&](auto &bank, const auto &call, auto &abi, const auto &observer) {
            if (native_campaign_map_player_cold_roster_tu15::try_run(
                    bank, call, abi, *abi.floating_point, services, observer)) {
                ++players_created;
                return;
            }
            if (native_campaign_map_local_control_tu15::try_run(
                    bank, call, abi, *abi.floating_point, services, observer)) {
                ++control_returns;
                return;
            }
            throw std::runtime_error("Cold roster attempted an unqualified provider");
        };
        native_campaign_map_participants_tu15::run(memory, state, *state.floating_point, services, observe);
        check(std::size_t(players_created) == row.at("slots").size() && control_returns == 1,
            "composed native roster calls");
''' + DRIVER[DRIVER.index('        compare(state, row.at("end"));'):]
DRIVER = DRIVER.replace('complete player creation comparisons', 'complete composed roster comparisons')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    headers = sorted((ROOT / 'src/campaign').glob('native_campaign_map_player_*.hpp'))
    scripts = sorted((ROOT / 'tools').glob('validate_native_campaign_map_player_*_tu15.py'))
    proof = (*headers, *scripts, Path(__file__).resolve(), OBSERVER, Path(local.__file__).resolve(),
        Path(participants.__file__).resolve(), *(ROOT / path for path in (
            'src/campaign/native_campaign_map_participants_tu15.hpp',
            'src/campaign/native_campaign_map_participant_identities_tu15.hpp',
            'src/campaign/native_campaign_map_local_control_tu15.hpp',
            'src/campaign/native_campaign_map_local_control_profile_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
            'src/gameplay/native_tu15_datum_claim.hpp',
            'src/gameplay/native_tu15_datum_claim_systems.hpp',
            'src/physics/runtime/native_tu15_object_tick.hpp',
            'src/physics/runtime/native_tu15_datum_specific.hpp',
            'include/halo2/native_tu15_datum_initialize_kernel.hpp',
            'tools/validate_native_campaign_ai_save_timer_tu15.py',
            'tools/validate_native_campaign_save_pending_tu15.py')))
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    local.creation.PINS[local.TAIL] = local.PIN
    player.reference(Xbe(NEW_DEFAULT), scratch)
    rows = comparison_rows(scratch)
    data, driver = scratch / 'complete-roster.json', scratch / 'complete-roster.cpp'
    data.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        executable = scratch / f'complete-roster-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, '-o', executable])
        results[label] = run([executable, data])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN,
        original_owners={hex(k): v for k, v in (participants.PINS | local.creation.PINS).items()},
        original_caller=hex(participants.CALLER), original_return=hex(participants.RETURN),
        complete_roster_returns=len(rows), positive_created_slots=sum(len(row['slots']) for row in rows),
        ordered_stores=sum(len(row['stores']) for row in rows), source_hashes=pins, native_results=results,
        owned_scratch=str(scratch), retained_large_artifacts=[], production_binding=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
