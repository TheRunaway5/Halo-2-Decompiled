#!/usr/bin/env python3
"""Verify complete native cold roster creation at the original active slot."""

import argparse
import copy
import json
import os
import struct
from pathlib import Path

import validate_native_campaign_map_player_profile_tu15 as profile
from validate_native_campaign_map_player_creation_tu15 import (
    CREATE, GAME, NEW_DEFAULT, NEW_PIN, OBSERVER, PLAYERS, RECORDS, RETURN, ROOT, STRIDE,
    Xbe, abi, digest, physical, run, words,
)

TARGETS, CLOCK = RECORDS + 0x2b00, profile.MODE + 0xd00
PINS = {
    0x15ab10: '4cc7e81b6b3dc4412f3dcfc33615120a71f7dace99094d8eded1ed3065d9d14c',
    0x15ad50: 'a5bc1f10e651cfccb3fd364cae762c6e64eb18cd3b749fae735f5c6c7a93bbfe',
    0x15ae50: '4f47040f684a25563831b080fac44037b3780b16387b3b372dd2450b95584def',
    0x15a660: '7cbd2e9cac25edcd26bb93970b49755addd985e4fd969e21651cbed285d5482a',
    0x1d03a0: 'c19133504c6424ba2a853aba228344e477839adfdfbb1f3ffba2ff7394b8a906',
    0x32bde4: 'ededa41b5aab23d5f0e6d5418bde779046e5ea1aeab8ed69b2a9f91793113b9a',
    0x151c90: 'f114f3ea60a5f0f618b9c8e527e653e951b71c9a082a066cd4ca75f434e06a5b',
}


def reference(image, scratch):
    profile.configuration.record.creation.PINS.update(PINS)
    profile.reference(image, scratch)
    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    link = linker.read_text().rstrip()[:-1]
    assert '0x502000:' not in link
    linker.write_text(link + ' .roster_targets 0x502000:{*(.roster_targets)}}\n')
    with assembly.open('a') as output:
        output.write('.section .roster_targets,"aw"\n.space 0x1000\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])


def inputs(scratch):
    rows = []
    for seed in profile.inputs(scratch):
        if seed['rules'] or not seed['name'].startswith(('campaign_first', 'campaign_later', 'mode_two_team', 'campaign_empty')):
            continue
        for flags, condition in (
            ((False, False), 'matched'),
            ((True, False), 'matched'),
            ((True, True), 'absent'),
            ((False, True), 'inactive'),
        ):
            row = copy.deepcopy(seed)
            banks = {bank['address']: bytearray.fromhex(bank['before']) for bank in row['banks']}
            at = 0x2dc + row['slot'] * 0xe4
            game = banks[GAME]
            game[at + 1] = int(condition == 'inactive')
            struct.pack_into('<hI', game, at + 2, -1, 0xffffffff)
            game[at + 8:at + 14] = bytes(6)
            if condition == 'matched':
                players = banks[PLAYERS]
                machine = struct.unpack_from('<I', players, 0x2c)[0].bit_length() - 1
                start = 0x30 + machine * 6
                game[at + 8:at + 14] = players[start:start + 6]
            candidate = bytearray([0xa9]) * 0x38
            for n, occupied in enumerate(flags):
                struct.pack_into('<I', candidate, n * 0x1c, 0x80030008 + n if occupied else 0xffffffff)
            banks.update({0x5020a4: words(TARGETS), TARGETS: candidate,
                0x51df54: words(CLOCK), CLOCK: words(0, 0, 0x1b47ae18)})
            rows.append(dict(row, id=len(rows), name=f'{seed["name"]}_{condition}_{int(flags[0])}{int(flags[1])}',
                return_pc=RETURN, condition=condition, occupied=flags, initial_count=struct.unpack_from('<I', banks[PLAYERS])[0],
                banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())]))
    return rows


def comparison_rows(scratch):
    fixtures = inputs(scratch)
    starts = {row['id']: row for row in physical(scratch, [dict(row, return_pc=CREATE)
        for row in copy.deepcopy(fixtures)], 'actual-slot-entry')}
    results = []
    for row in physical(scratch, fixtures, 'complete-original-roster-creation'):
        initial = starts[row['id']]
        assert initial['completed'] and row['completed'] and 0x14e7a7 in row['executed_sites']
        visits = set(row['executed_sites'])
        assert all(pc in visits for pc in (0x14e7b0, 0x14e9d5, 0x14eacd, 0x14ee67, 0x14e762, 0x15abad, 0x32be18))
        active = row['condition'] != 'inactive'
        assert active == (0x14e778 in visits) == (0x1d03f8 in visits) == (0x15a859 in visits)
        assert (0x14ee5d in visits) == (not active)
        bank = {b['address']: bytes.fromhex(b['after']) for b in row['banks']}
        handle = row['salt'] << 16 | row['slot']
        assert row['boundary_gp'][0] == handle
        assert struct.unpack_from('<I', bank[PLAYERS])[0] == row['initial_count'] + int(active)
        at = row['slot'] * STRIDE
        assert struct.unpack_from('<HH', bank[RECORDS], at) == (row['salt'], 8 if active else 10)
        assert struct.unpack_from('<H', bank[RECORDS], at + 0x218)[0] == 0
        if not active:
            assert struct.unpack_from('<I', bank[RECORDS], at + 0x10)[0] == 0x1b47ae18
        if active and struct.unpack_from('<I', bank[GAME], 8)[0] == 1:
            published = 0 if all(row['occupied']) else handle
            assert (handle in struct.unpack_from('<I', bank[TARGETS])) == (published != 0 and not row['occupied'][0])
            assert (handle in struct.unpack_from('<I', bank[TARGETS], 0x1c)) == (published != 0 and row['occupied'][0])
        starts_by_address = {item['address']: item['after'] for item in initial['banks']}
        results.append(dict(name=row['name'], start=abi(initial), end=abi(row), boundary=0,
            stores=row['writes'][len(initial['writes']):], gates=sorted(visits & PINS.keys()),
            banks=[dict(item, before=starts_by_address[item['address']]) for item in row['banks']]))
    return results


DRIVER = profile.DRIVER[:profile.DRIVER.index('int main(')].replace(
    '#include "campaign/native_campaign_map_player_profile_tu15.hpp"',
    '#include "campaign/native_campaign_map_player_cold_roster_tu15.hpp"',
) + r'''
int main(int argc, char **argv) try {
    if (argc != 2) return 2;
    std::ifstream stream(argv[1]);
    const auto rows = Json::parse(stream);
    for (const auto &row : rows) try {
        Memory memory;
        for (const auto &bank : row.at("banks"))
            memory.banks.emplace(bank.at("address"), bytes(bank.at("before")));
        SourcePhysicsWorldRuntimeAbi state{};
        load(state, row.at("start"));
        std::vector<SourcePhysicsContactRecordStore> stores;
        const SourcePhysicsContactRecordObserver observe = [&](const auto &store) { stores.push_back(store); };
        SourcePhysicsWorldRuntimeServices services;
        std::uint32_t cursor{};
        const bool trace = false;
        const std::array<std::uint32_t,3> service_sites{0x38846eu,0x21f590u,0x33b595u};
        const auto instruction = [&](auto pc) { cursor = pc; };
        services.instruction = instruction;
        services.instruction_cursor = {&cursor, &trace, &trace, service_sites,
            std::this_thread::get_id(), &typeid(instruction), true, true};
        services.required_owner = [](auto &, const auto &, auto &, const auto &) {
            throw std::runtime_error("Cold roster attempted to use an external provider");
        };
        using namespace native_campaign_map_player_cold_roster_tu15;
        const SourcePhysicsContactRuntimeCall call{creation::call_site, creation::entry, false};
        if (row == rows.front()) {
            const auto original = memory.banks;
            auto decline = [&](const SourcePhysicsContactRuntimeCall &candidate) {
                const auto before = memory.banks;
                check(!try_run(memory, candidate, state, *state.floating_point, services, observe),
                    "unsupported cold roster was admitted");
                check(before == memory.banks && stores.empty() && cursor == 0, "decline mutated retained state");
                compare(state, row.at("start"));
                memory.banks = original;
            };
            decline({0x13a974u, creation::entry, false});
            const std::array active{std::byte{1}};
            memory.write(0x4dc040u, active);
            decline(call);
            memory.write(state.gp[3] + 2u, active);
            decline(call);
            memory.write(state.gp[3] + 4u, active);
            decline(call);
            const auto engine = r(memory, 0x4f63b8u, 4u);
            memory.write(engine + 0xc14u, active);
            decline(call);
        }
        check(try_run(memory, call, state, *state.floating_point, services, observe), "cold roster declined");
        compare(state, row.at("end"));
        const auto &expected = row.at("stores");
        check(stores.size() == expected.size(), "store count " + std::to_string(stores.size()) +
            " expected " + std::to_string(expected.size()));
        for (std::size_t i = 0; i < stores.size(); ++i)
            check(equal(stores[i], decode(expected[i])), "ordered store " + std::to_string(i) +
                " wanted " + expected[i].dump() + " got PC " + std::to_string(stores[i].instruction));
        for (const auto &bank : row.at("banks"))
            check(memory.banks.at(bank.at("address")) == bytes(bank.at("after")), "retained bank");
    } catch (const std::exception &error) {
        throw std::runtime_error(row.at("name").get<std::string>() + ": " + error.what());
    }
    std::cout << rows.size() << " complete player creation comparisons passed\n";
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
    preceding = ROOT / 'build/test-results/native-campaign-map-player-creation-20261202/profile-physical-i386.json'
    proof = (Path(__file__).resolve(), ROOT / 'src/campaign/native_campaign_map_player_cold_services_tu15.hpp',
        ROOT / 'src/campaign/native_campaign_map_player_cold_roster_tu15.hpp',
        *(ROOT / path for path in json.loads(preceding.read_text())['source_hashes']))
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    reference(Xbe(NEW_DEFAULT), scratch)
    rows = comparison_rows(scratch)
    assert set().union(*(set(row['gates']) for row in rows)) == PINS.keys()
    data, driver = scratch / 'cold-roster.json', scratch / 'cold-roster.cpp'
    data.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        executable = scratch / f'cold-roster-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, '-o', executable])
        results[label] = run([executable, data])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_caller='0x13a975', original_return=hex(RETURN),
        original_owners={hex(k): v for k, v in profile.configuration.record.creation.PINS.items()},
        complete_cold_roster_returns=len(rows), declined_no_mutation_cases=5,
        ordered_stores=sum(len(row['stores']) for row in rows),
        observed_service_calls={hex(k): sum(k in row['gates'] for row in rows) for k in PINS},
        source_hashes=pins, native_results=results, owned_scratch=str(scratch), retained_large_artifacts=[],
        production_binding=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
