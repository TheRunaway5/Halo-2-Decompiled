#!/usr/bin/env python3
"""Compare original local player profile preparation and its next real call."""

import argparse
import copy
import json
import os
import struct
from pathlib import Path

import validate_native_campaign_map_player_configuration_tu15 as configuration
from validate_native_campaign_map_player_creation_tu15 import (
    CREATE, GAME, NEW_DEFAULT, NEW_PIN, OBSERVER, RECORDS, ROOT, SP, Xbe, abi, digest, physical, run, words,
)

NEXT, NEXT_SITE = 0x15ab10, 0x14ea4f
PROFILE_PIN = '1216da8fb1b4581ca5935808a19bb13cde37d4957623849979843275b714f9d8'
MODE, MODE_TABLE = RECORDS + 0x4400, 0x56dfa0


def reference(image, scratch):
    assert image.read(MODE_TABLE, 4) == words(0)
    configuration.record.creation.PINS.update({
        configuration.record.CONFIGURE: configuration.CONFIGURATION_PIN, configuration.PREPARE: PROFILE_PIN,
    })
    configuration.record.reference(image, scratch)
    sections = {'.profile_cells': (0x4ec000, 0x1000), '.rules_cells': (0x4f6000, 0x1000),
        '.rules_table': (0x56d000, 0x1000), '.rules_globals': (MODE & ~0xfff, 0x2000)}
    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    link = linker.read_text().rstrip()[:-1]
    with assembly.open('a') as output:
        for section, (address, length) in sections.items():
            assert f'0x{address:x}:' not in link
            link += f' {section} 0x{address:x}:{{*({section})}}'
            output.write(f'.section {section},"aw"\n.space {length}\n')
    linker.write_text(link + '}\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])


def inputs(scratch):
    rows = []
    cases = (
        ('campaign_empty_teams', 1, (), 3, (0xff, 0x80), -1, -1, -1, -1, 0xff, 0xff, 0),
        ('campaign_first_team', 1, (2, 0), 3, (0x7f, 0xff), 2, -1, 300, -1, 3, 6, 0),
        ('campaign_later_team', 1, (-1, 6), 4, (0x3e, 0x40), 15, 0x7fffffff, 120, 127, 4, 7, 0),
        ('campaign_unassigned_teams', 1, (-1, -1), 4, (0, 0x81), 16, 0, 0, 0, 1, 8, 0),
        ('mode_two_team_map', 2, (), 5, (0x80, 0x7f), 0, 1, 2, 140, 8, 3, 0),
        ('alternate_mode_disabled_team', 0, (), 0, (0xff, 0xff), -3, 1, -1, 0, 0, 0, 0),
        ('rules_reject_team', 1, (1,), 3, (0, 1), 1, 0, 1, 2, 2, 2, 1),
        ('rules_accept_team', 1, (-1, 1), 3, (0, 1), 1, 0, 1, 2, 2, 2, 2),
    )
    for index, seed in enumerate(configuration.inputs(scratch)[::6]):
        for settings in cases:
            name, campaign, teams, limit, colors, profile, value, low, high, mode, edit, rules = settings
            row = copy.deepcopy(seed)
            banks = {bank['address']: bytearray.fromhex(bank['before']) for bank in row['banks']}
            start = 0x2dc + row['slot'] * 0xe4 + 0x1c
            game = banks[GAME]
            struct.pack_into('<I', game, 8, campaign)
            game[0x184] |= 1
            user = memoryview(game)[start:start + 0x90]
            user[0x44] = 1 if campaign == 2 else 0xff
            user[0x7c:0x80] = bytes((3, mode, *colors))
            user[0x81] = edit
            struct.pack_into('<ihhi', user, 0x84, profile, low, high, value)
            # These read-only profile objects occupy spare mapped fixture bytes
            # after the roster and model the declared scenario inputs.
            moved_globals, moved_scenario, moved_teams = RECORDS + 0x2400, RECORDS + 0x2600, RECORDS + 0x2800
            globals_data = bytearray(0x13c)
            struct.pack_into('<I', globals_data, 0x138, limit)
            scnr = bytearray(0x108)
            struct.pack_into('<II', scnr, 0x100, len(teams), moved_teams)
            list_data = bytearray(0x34 * len(teams))
            for i, team in enumerate(teams):
                struct.pack_into('<h', list_data, i * 0x34 + 0x2c, team)
            modes_data = bytearray(0xc18)
            struct.pack_into('<H', modes_data, 0xa, 2 if rules == 2 else 0)
            struct.pack_into('<I', modes_data, 0xc14, int(bool(rules)))
            banks.update({0x4ecc1c: words(moved_globals, moved_scenario), 0x4f63b8: words(MODE),
                MODE_TABLE: words(0, moved_scenario), MODE: modes_data, moved_globals: globals_data, moved_scenario: scnr})
            if list_data:
                banks[moved_teams] = list_data
            rows.append(dict(row, id=len(rows), name=f'{name}_{index}', return_pc=NEXT, rules=rules,
                banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())]))
    return rows


def comparison_rows(scratch):
    fixtures = inputs(scratch)
    starts = {row['id']: row for row in physical(scratch, [dict(row, return_pc=CREATE)
        for row in copy.deepcopy(fixtures)], 'actual-slot-entry')}
    results = []
    for row in physical(scratch, fixtures, 'native-profile-and-first-prepared-profile-child'):
        initial = starts[row['id']]
        assert initial['completed'] and row['completed'] and NEXT_SITE in row['executed_sites']
        assert all(pc in row['executed_sites'] for pc in (configuration.PREPARE, 0x14e9d5))
        assert (0x14e9ce in row['executed_sites']) == (row['rules'] == 1)
        bank = {b['address']: bytes.fromhex(b['after']) for b in row['banks']}
        gp, stack = row['boundary_gp'], bank[SP - 0x420]
        at = gp[4] - (SP - 0x420)
        assert struct.unpack_from('<III', stack, at) == (0x14ea54, row['salt'] << 16 | row['slot'], gp[2])
        starts_by_address = {item['address']: item['after'] for item in initial['banks']}
        results.append(dict(name=row['name'], start=abi(initial), end=abi(row), boundary=NEXT,
            stores=row['writes'][len(initial['writes']):],
            banks=[dict(item, before=starts_by_address[item['address']]) for item in row['banks']]))
    return results


DRIVER = configuration.DRIVER.replace(
    '#include "campaign/native_campaign_map_player_configuration_tu15.hpp"',
    '#include "campaign/native_campaign_map_player_profile_tu15.hpp"',
).replace(
    '{0x14e7b0u,0x14ea3cu}};',
    '{0x14e7b0u,0x14ea3cu},{0x15ab10u,0x14ea4fu}};',
).replace(
    '            throw Child{call.target};',
    '''            if (call.target == 0x14e7b0u) {
                native_campaign_map_player_profile_tu15::run(owner, child, *child.floating_point, services, observer);
                return;
            }
            throw Child{call.target};''',
).replace('player configuration comparisons', 'player profile comparisons')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    paths = (
        'src/campaign/native_campaign_map_player_configuration_tu15.hpp',
        'src/campaign/native_campaign_map_player_profile_tu15.hpp',
        'src/campaign/native_campaign_map_player_record_tu15.hpp',
        'src/campaign/native_campaign_map_player_creation_tu15.hpp',
        'src/campaign/native_campaign_map_participant_identities_tu15.hpp',
        'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        'src/gameplay/native_tu15_datum_claim.hpp', 'src/gameplay/native_tu15_datum_claim_systems.hpp',
        'src/physics/runtime/native_tu15_object_tick.hpp', 'src/physics/runtime/native_tu15_datum_specific.hpp',
        'include/halo2/native_tu15_datum_initialize_kernel.hpp',
        'tools/validate_native_campaign_map_player_configuration_tu15.py',
        'tools/validate_native_campaign_map_player_record_tu15.py',
        'tools/validate_native_campaign_map_player_creation_tu15.py',
        'tools/validate_native_campaign_map_participants_tu15.py',
        'tools/validate_native_campaign_ai_save_timer_tu15.py',
        'tools/validate_native_campaign_save_pending_tu15.py',
    )
    proof = (Path(__file__).resolve(), OBSERVER, *(ROOT / path for path in paths))
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    reference(Xbe(NEW_DEFAULT), scratch)
    rows = comparison_rows(scratch)
    data, driver = scratch / 'player-profile.json', scratch / 'player-profile.cpp'
    data.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        executable = scratch / f'player-profile-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, '-o', executable])
        results[label] = run([executable, data])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN,
        original_owners={hex(k): v for k, v in configuration.record.creation.PINS.items()}, original_caller='0x13a975',
        complete_profile_returns=len(rows), next_owner=hex(NEXT), ordered_stores=sum(len(row['stores']) for row in rows),
        source_hashes=pins, native_results=results, owned_scratch=str(scratch), retained_large_artifacts=[], production_binding=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
