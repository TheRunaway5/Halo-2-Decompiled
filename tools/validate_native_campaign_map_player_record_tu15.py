#!/usr/bin/env python3
"""Compare the composed native roster claim and player record initializer."""

import argparse
import copy
import json
import os
import struct
from pathlib import Path

import validate_native_campaign_map_player_creation_tu15 as creation
from validate_native_campaign_map_player_creation_tu15 import (
    BITMAP, CALL, CREATE, GAME, INITIALIZE, NEW_DEFAULT, NEW_PIN, OBSERVER, PLAYERS,
    RECORDS, ROOT, SP, STRIDE, Xbe, abi, digest, physical, run,
)

CONFIGURE, CONFIGURE_CALL, ONE = 0x14e9e0, 0x14edc9, 0x46a0d0
INITIALIZER_PIN = '8284e79d521ea42054bc6d31c9cf6822863ab6de84cbf827e2fd93fd6aa08cc3'


def reference(image, scratch):
    assert image.read(ONE, 4) == bytes.fromhex('0000803f')
    creation.PINS[INITIALIZE] = INITIALIZER_PIN
    creation.reference(image, scratch)
    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    link = linker.read_text().rstrip()[:-1]
    linker.write_text(link + f' .roster_one 0x{ONE:x}:{{*(.roster_one)}}' + '}\n')
    with assembly.open('a') as output:
        output.write('.section .roster_one,"aw"\n.byte 0x00,0x00,0x80,0x3f\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])


def inputs(scratch):
    rows = []
    for seed in creation.inputs(scratch):
        if seed['return_pc'] != INITIALIZE:
            continue
        for condition in ('matched', 'first_word_only', 'second_word_only', 'absent', 'inactive'):
            slot = seed['slot']
            row = copy.deepcopy(seed)
            banks = {bank['address']: bytearray.fromhex(bank['before']) for bank in row['banks']}
            options = 0x2dc + slot * 0xe4
            match = 0
            if condition in ('matched', 'first_word_only', 'second_word_only'):
                match = struct.unpack_from('<I', banks[PLAYERS], 0x2c)[0].bit_length() - 1
                start = 0x30 + 6 * match
                key = bytes(banks[PLAYERS][start:start + 6])
                key_width = {'matched': 6, 'first_word_only': 2, 'second_word_only': 4}[condition]
                near = bytearray(key)
                if key_width != 6:
                    near[key_width] ^= 0xff
                banks[GAME][options + 8:options + 14] = near
            banks[GAME][options + 1] = condition == 'inactive'
            struct.pack_into('<H', banks[GAME], options + 2, slot & 3)
            struct.pack_into('<I', banks[GAME], options + 4, slot % 4)
            banks[GAME][options + 14:options + 26] = bytes((slot * 7 + n * 13) & 255 for n in range(12))
            banks[ONE] = bytearray.fromhex('0000803f')
            rows.append(dict(row, id=len(rows), name=f'{seed["name"]}_{condition}',
                condition=condition, machine_slot=match if condition == 'matched' else 0xffff,
                return_pc=CONFIGURE, banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())]))
    return rows


def comparison_rows(scratch):
    fixtures = inputs(scratch)
    starts = {row['id']: row for row in physical(scratch, [dict(row, return_pc=CREATE)
        for row in copy.deepcopy(fixtures)], 'actual-slot-entry')}
    results = []
    for row in physical(scratch, fixtures, 'authentic-player-defaults-and-configure'):
        initial = starts[row['id']]
        assert initial['completed'] and row['completed'] and CONFIGURE_CALL in row['executed_sites']
        has_machine_scan = row['condition'] != 'inactive'
        assert (0x14ec21 in row['executed_sites']) == has_machine_scan
        assert (0x14ec63 in row['executed_sites']) == (row['condition'] == 'matched')
        slot, salt = row['slot'], row['salt']
        assert row['boundary_gp'][0] == GAME + 0x2dc + slot * 0xe4 + 0x1c
        banks = {bank['address']: bytes.fromhex(bank['after']) for bank in row['banks']}
        body = banks[RECORDS][slot * STRIDE:(slot + 1) * STRIDE]
        assert struct.unpack_from('<HH', body, 0) == (salt, 8)
        assert struct.unpack_from('<H', body, 0x1a)[0] == row['machine_slot']
        assert struct.unpack_from('<I', body, 0x19c)[0] == 0x3f800000
        assert struct.unpack_from('<H', body, 0x1d8)[0] == 0xffff
        assert banks[BITMAP] == creation.words(row['initial'] | (1 << slot))
        stack = banks[SP - 0x420]
        at = row['boundary_gp'][4] - (SP - 0x420)
        assert struct.unpack_from('<II', stack, at) == (0x14edce, (salt << 16) | slot)
        starts_by_address = {bank['address']: bank['after'] for bank in initial['banks']}
        results.append(dict(name=row['name'], start=abi(initial), end=abi(row), boundary=CONFIGURE,
            stores=row['writes'][len(initial['writes']):],
            banks=[dict(bank, before=starts_by_address[bank['address']]) for bank in row['banks']]))
    return results


DRIVER = creation.DRIVER.replace(
    '#include "campaign/native_campaign_map_player_creation_tu15.hpp"',
    '#include "campaign/native_campaign_map_player_creation_tu15.hpp"\n'
    '#include "campaign/native_campaign_map_player_record_tu15.hpp"',
).replace(
    '{0x14ebe0u,0x14e747u}};',
    '{0x14ebe0u,0x14e747u},{0x14e9e0u,0x14edc9u}};',
).replace(
    'auto call, auto &, const auto &)',
    'auto call, auto &child, const auto &observer)',
).replace(
    'throw Child{call.target};',
    '''if (call.target == 0x14ebe0u) {
                native_campaign_map_player_record_tu15::run(owner, child, *child.floating_point, services, observer);
                return;
            }
            throw Child{call.target};''',
).replace('player creation comparisons', 'player record initialization comparisons')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    proof = (Path(__file__).resolve(), Path(creation.__file__).resolve(), OBSERVER, *(
        ROOT / path for path in (
            'src/campaign/native_campaign_map_player_record_tu15.hpp',
            'src/campaign/native_campaign_map_player_creation_tu15.hpp',
            'src/campaign/native_campaign_map_participant_identities_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
            'src/gameplay/native_tu15_datum_claim.hpp', 'src/gameplay/native_tu15_datum_claim_systems.hpp',
            'src/physics/runtime/native_tu15_object_tick.hpp', 'src/physics/runtime/native_tu15_datum_specific.hpp',
            'include/halo2/native_tu15_datum_initialize_kernel.hpp',
            'tools/validate_native_campaign_map_participants_tu15.py',
            'tools/validate_native_campaign_ai_save_timer_tu15.py',
            'tools/validate_native_campaign_save_pending_tu15.py')))
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    reference(Xbe(NEW_DEFAULT), scratch)
    rows = comparison_rows(scratch)
    data, driver = scratch / 'player-record.json', scratch / 'player-record.cpp'
    data.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        executable = scratch / f'player-record-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, '-o', executable])
        results[label] = run([executable, data])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN,
        original_owners={hex(k): v for k, v in creation.PINS.items()}, original_caller=hex(CALL),
        real_configuration_call={'site': hex(CONFIGURE_CALL), 'target': hex(CONFIGURE), 'cases': len(rows)},
        ordered_stores=sum(len(row['stores']) for row in rows), source_hashes=pins, native_results=results,
        owned_scratch=str(scratch), retained_large_artifacts=[], production_binding=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
