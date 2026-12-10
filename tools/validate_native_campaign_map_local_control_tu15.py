#!/usr/bin/env python3
"""Compare the roster tail with empty or unassigned local player controls."""

import argparse
import copy
import json
import os
import struct
from pathlib import Path

import validate_native_campaign_map_participants_tu15 as participants
import validate_native_campaign_map_player_creation_tu15 as creation
from validate_native_campaign_map_player_creation_tu15 import (
    NEW_DEFAULT, NEW_PIN, OBSERVER, PLAYERS, POOL, RECORDS, ROOT, STRIDE, Xbe, abi, digest, physical, run, words,
)

TAIL = participants.TAIL
TAIL_SITE, RETURN = 0x13a9a5, participants.RETURN
PIN = '5305ffa1e9f8a20bfa075c8257a2c4125249fe653a4b836ce487ccc8270f3240'


def comparison_rows(scratch):
    empty = []
    for frame in participants.cases():
        if frame['return_pc'] != TAIL:
            continue
        player = next(bank for bank in frame['banks'] if bank['address'] == PLAYERS)
        data = bytearray.fromhex(player['before'])
        struct.pack_into('<IIII', data, 0xc, *(0xffffffff,) * 4)
        player['before'] = data.hex()
        empty.append(frame)
    entries = {row['id']: row for row in physical(scratch, copy.deepcopy(empty), 'unchanged-roster-tail-entry')}
    originals = physical(scratch, [dict(row, return_pc=RETURN)
        for row in copy.deepcopy(empty)], 'unchanged-full-empty-local-roster')
    results = []

    def compare(end, start):
        assert start['completed'] and end['completed'] and TAIL in end['executed_sites'] and 0x1ef87b in end['executed_sites']
        assert TAIL_SITE in end['executed_sites']
        after = {bank['address']: bank['after'] for bank in start['banks']}
        results.append(dict(name=end['name'], start=abi(start), end=abi(end),
            stores=end['writes'][len(start['writes']):],
            banks=[dict(bank, before=after[bank['address']]) for bank in end['banks']]))

    for row in originals:
        assert 0x1ef6ae not in row['executed_sites']
        compare(row, entries[row['id']])

    seeds = physical(scratch, [dict(row, return_pc=TAIL_SITE)
        for row in copy.deepcopy(empty)], 'actual-unassigned-pre-tail-frame')
    occupied = []
    patterns = ((0,), (1,), (3,), (0, 1), (0, 3), (1, 2, 3), (0, 1, 2, 3))
    for seed in seeds:
        for pattern in patterns:
            banks = {bank['address']: bytearray.fromhex(bank['after']) for bank in seed['banks']}
            roster = bytearray(16 * STRIDE)
            pool = banks[POOL]
            struct.pack_into('<II', pool, 0x20, 16, STRIDE)
            struct.pack_into('<I', pool, 0x44, RECORDS)
            for index, local in enumerate(pattern):
                slot, salt = ((7 + index * 3) % 16), 0x92a1 + index
                struct.pack_into('<H', roster, slot * STRIDE, salt)
                struct.pack_into('<I', roster, slot * STRIDE + 0x24, 0xffffffff)
                struct.pack_into('<I', banks[PLAYERS], 0xc + local * 4, salt << 16 | slot)
            banks[RECORDS] = roster
            occupied.append(dict(id=len(occupied), name=f'{seed["name"]}_unassigned_{pattern}', pattern=pattern,
                entry=TAIL_SITE, gameplay_entry=TAIL, return_pc=RETURN, gp=seed['boundary_gp'],
                eflags=seed['returned_eflags'], before_fp=seed['after_fp'], live_x87=[],
                banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())]))
    entries = {row['id']: row for row in physical(scratch, [dict(row, return_pc=TAIL)
        for row in copy.deepcopy(occupied)], 'unchanged-unassigned-local-tail-entry')}
    for row in physical(scratch, occupied, 'unchanged-unassigned-local-tail-return'):
        assert sum(item['instruction'] == 0x1ef6d1 for item in row['reads']) == len(row['pattern'])
        assert 0x1ef6dd not in row['executed_sites']
        compare(row, entries[row['id']])
    return results, len(empty), len(occupied)


DRIVER = creation.DRIVER[:creation.DRIVER.index('int main(')].replace(
    '#include "campaign/native_campaign_map_player_creation_tu15.hpp"',
    '#include "campaign/native_campaign_map_local_control_tu15.hpp"',
) + r'''
int main(int argc, char **argv) try {
    if (argc != 2) return 2;
    std::ifstream stream(argv[1]);
    const auto rows = Json::parse(stream);
    using namespace native_campaign_map_local_control_tu15;
    const SourcePhysicsContactRuntimeCall call{call_site, entry, true};
    for (const auto &row : rows) try {
        Memory memory;
        for (const auto &bank : row.at("banks"))
            memory.banks.emplace(bank.at("address"), bytes(bank.at("before")));
        SourcePhysicsWorldRuntimeAbi state{};
        load(state, row.at("start"));
        std::vector<SourcePhysicsContactRecordStore> stores;
        const SourcePhysicsContactRecordObserver observe = [&](const auto &store) { stores.push_back(store); };
        SourcePhysicsWorldRuntimeServices services;
        services.required_owner = [](auto &, const auto &, auto &, const auto &) {
            throw std::runtime_error("Unexpected external local control provider");
        };
        if (memory.banks.contains(0x1008000u)) {
            const auto players = r(memory, identity::players, 4);
            for (unsigned i = 0; i < local_slots; ++i) {
                const auto player = r(memory, players + 0xcu + i * 4u, 4);
                if (player == identity::none)
                    continue;
                const auto at = 0x1008000u + (player & 0xffffu) * 0x21cu + 0x24u;
                w(memory, {}, 0, at, 4u, 0u);
                const auto expected = memory.banks;
                check(!try_run(memory, call, state, *state.floating_point, services, observe), "Assigned controller was admitted");
                check(expected == memory.banks && stores.empty(), "Declined assigned controller mutated memory");
                compare(state, row.at("start"));
                w(memory, {}, 0, at, 4u, identity::none);
                break;
            }
        }
        check(try_run(memory, call, state, *state.floating_point, services, observe), "unassigned local control declined");
        compare(state, row.at("end"));
        const auto &expected = row.at("stores");
        check(stores.size() == expected.size(), "store count");
        for (std::size_t i = 0; i < stores.size(); ++i)
            check(equal(stores[i], decode(expected[i])), "ordered store " + std::to_string(i));
        for (const auto &bank : row.at("banks"))
            check(memory.banks.at(bank.at("address")) == bytes(bank.at("after")), "retained bank");
    } catch (const std::exception &error) {
        throw std::runtime_error(row.at("name").get<std::string>() + ": " + error.what());
    }
    std::cout << rows.size() << " complete local control comparisons passed\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    proof = (Path(__file__).resolve(), OBSERVER, Path(creation.__file__).resolve(), Path(participants.__file__).resolve(), *(
        ROOT / path for path in ('src/campaign/native_campaign_map_local_control_tu15.hpp',
            'src/campaign/native_campaign_map_participant_identities_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
            'tools/validate_native_campaign_ai_save_timer_tu15.py',
            'tools/validate_native_campaign_save_pending_tu15.py')))
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    creation.PINS[TAIL] = PIN
    creation.reference(Xbe(NEW_DEFAULT), scratch)
    rows, empty, occupied = comparison_rows(scratch)
    data, driver = scratch / 'local-controls.json', scratch / 'local-controls.cpp'
    data.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        executable = scratch / f'local-controls-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, '-o', executable])
        results[label] = run([executable, data])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_owner_sha256=PIN,
        original_caller=hex(TAIL_SITE), original_return=hex(RETURN), no_locals=empty,
        unassigned_local_returns=occupied, declined_assigned_locals=occupied,
        ordered_stores=sum(len(row['stores']) for row in rows), source_hashes=pins, native_results=results,
        owned_scratch=str(scratch), retained_large_artifacts=[], production_binding=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
