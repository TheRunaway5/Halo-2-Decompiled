#!/usr/bin/env python3
"""Compare the native player configuration copy at its real preparation call."""

import argparse
import copy
import json
import os
import struct
from pathlib import Path

import validate_native_campaign_map_player_record_tu15 as record
from validate_native_campaign_map_player_creation_tu15 import (
    CALL, CREATE, GAME, NEW_DEFAULT, NEW_PIN, OBSERVER, RECORDS, ROOT, SP, STRIDE,
    Xbe, abi, digest, physical, run,
)

PREPARE, PREPARE_CALL = 0x14e7b0, 0x14ea3c
CONFIGURATION_PIN = '4ef981375d5e7635289d1dfedfcf2ce7997a53a053aa6a6702bc7ef735848891'


def inputs(scratch):
    rows = []
    for row in record.inputs(scratch):
        if row['condition'] not in ('matched', 'absent', 'inactive'):
            continue
        row.update(id=len(rows), return_pc=PREPARE)
        game = next(bank for bank in row['banks'] if bank['address'] == GAME)
        data = bytearray.fromhex(game['before'])
        start = 0x2dc + row['slot'] * 0xe4 + 0x1c
        data[start:start + 0x90] = bytes((0x37 + 13 * i + row['id'] * 9) & 0xff for i in range(0x90))
        game['before'] = data.hex()
        rows.append(row)
    return rows


def comparison_rows(scratch):
    fixtures = inputs(scratch)
    starts = {row['id']: row for row in physical(scratch, [dict(row, return_pc=CREATE)
        for row in copy.deepcopy(fixtures)], 'actual-slot-entry')}
    results = []
    for row in physical(scratch, fixtures, 'authentic-configuration-preparation-entry'):
        initial = starts[row['id']]
        assert initial['completed'] and row['completed'] and PREPARE_CALL in row['executed_sites']
        assert all(pc in row['executed_sites'] for pc in (record.CONFIGURE, 0x14ea1a, 0x14ea29, 0x14ea3a))
        bank = {b['address']: bytes.fromhex(b['after']) for b in row['banks']}
        slot, gp = row['slot'], row['boundary_gp']
        start = 0x2dc + slot * 0xe4 + 0x1c
        config = bank[GAME][start:start + 0x90]
        assert gp[0] == GAME + start
        assert gp[3] == RECORDS + slot * STRIDE
        assert gp[1] == 0
        stack = bank[SP - 0x420]
        at = gp[4] - (SP - 0x420)
        payload = gp[2] - (SP - 0x420)
        assert struct.unpack_from('<I', stack, at)[0] == 0x14ea41
        assert stack[payload:payload + 0x90] == config
        assert bank[RECORDS][slot * STRIDE + 0xd4:slot * STRIDE + 0x164] == config
        starts_by_address = {item['address']: item['after'] for item in initial['banks']}
        results.append(dict(name=row['name'], start=abi(initial), end=abi(row), boundary=PREPARE,
            stores=row['writes'][len(initial['writes']):],
            banks=[dict(item, before=starts_by_address[item['address']]) for item in row['banks']]))
    return results


DRIVER = record.DRIVER.replace(
    '#include "campaign/native_campaign_map_player_record_tu15.hpp"',
    '#include "campaign/native_campaign_map_player_configuration_tu15.hpp"',
).replace(
    '{0x14e9e0u,0x14edc9u}};',
    '{0x14e9e0u,0x14edc9u},{0x14e7b0u,0x14ea3cu}};',
).replace(
    '            throw Child{call.target};',
    '''            if (call.target == 0x14e9e0u) {
                native_campaign_map_player_configuration_tu15::run(owner, child, *child.floating_point, services, observer);
                return;
            }
            throw Child{call.target};''',
).replace('player record initialization comparisons', 'player configuration comparisons')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    preceding = ROOT / 'build/test-results/native-campaign-map-player-creation-20261202/record-physical-i386.json'
    proof = (Path(__file__).resolve(), ROOT / 'src/campaign/native_campaign_map_player_configuration_tu15.hpp',
        *(ROOT / path for path in json.loads(preceding.read_text())['source_hashes']))
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    record.creation.PINS[record.CONFIGURE] = CONFIGURATION_PIN
    record.reference(Xbe(NEW_DEFAULT), scratch)
    rows = comparison_rows(scratch)
    data, driver = scratch / 'player-configuration.json', scratch / 'player-configuration.cpp'
    data.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        executable = scratch / f'player-configuration-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, '-o', executable])
        results[label] = run([executable, data])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN,
        original_owners={hex(k): v for k, v in record.creation.PINS.items()}, original_caller=hex(CALL),
        real_preparation_call={'site': hex(PREPARE_CALL), 'target': hex(PREPARE), 'cases': len(rows)},
        ordered_stores=sum(len(row['stores']) for row in rows), source_hashes=pins, native_results=results,
        owned_scratch=str(scratch), retained_large_artifacts=[], production_binding=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
