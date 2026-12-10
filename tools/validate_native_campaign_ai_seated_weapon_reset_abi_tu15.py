#!/usr/bin/env python3
"""Compare Cairo's actual unarmed seated weapon reset and its next calls."""

import argparse
import json
import os
import struct
from pathlib import Path

import validate_native_campaign_ai_vehicle_exit_action_abi_tu15 as vehicle
from validate_native_campaign_map_player_creation_tu15 import (
    NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, Xbe, abi, digest, run, words,
)

tracking, actor, group, squad = vehicle.tracking, vehicle.actor, vehicle.group, vehicle.squad
ENTRY, JOIN, CHANNELS, CHANNELS_JOIN = 0xd0520, 0xed09f, 0x116920, 0xd0599
DETACH, ANIMATION = 0xece70, 0x111b10
CHANNEL_BLOCK = 0x420
HEADER = 'src/campaign/ai/native_campaign_ai_seated_weapon_reset_abi_tu15.hpp'
PINS = {
    ENTRY: '70c18ce05658dd1ffd3c4e58d6eff759c9b0ea71217386c07b04dc9811874fbf',
    0xeb190: 'e74167031b29bba44d29f19e8c4eb818b6868874ca3e6ebbadb3455a43c24dab',
    0xe9910: '80ce9dd6ef262995a3c17500b5e7ca4a8d98d2fb55aae3352dbb57747b56d772',
    0xec750: 'd4dff8b901254e72ad63767f528273241b01b9ab885f39e2446e4a59c4bcfc63',
    0xeb360: '9247e230ba439fe748344c4896aab92a2050a79b847b03d0139bae8c3e803f49',
    CHANNELS: 'fa9ffb08b341d1a497590c57b8f8cd3a282e93298283947a88ba220419501164',
}


def inputs(image):
    bases = {row['name']: row for row in vehicle.inputs(image)}
    fixtures = (
        ('unarmed_biped_animation', 'seated_provider', False, 0x08000401, 1),
        ('unarmed_vehicle_detach', 'seated_provider', True, 0x00002004, 0),
        ('unarmed_local_type13_history', 'parent_without_seat_and_local_history', False, 0x08000001, 2),
    )
    for index, (name, profile, is_vehicle, active, seat) in enumerate(fixtures):
        row = bases[profile]
        banks = {bank['address']: bytearray.fromhex(bank['before']) for bank in row['banks']}
        body = banks[actor.UNIT]
        body.extend((17 * index + byte * 37) & 255 for byte in range(0x520 - len(body)))
        body[0xaa] = int(is_vehicle)
        struct.pack_into('<H', body, 0x1fc, seat)
        struct.pack_into('<H', body, 0x212, 0xffff)
        struct.pack_into('<h', body, 0x33e, CHANNEL_BLOCK)
        struct.pack_into('<I', body, vehicle.BLOCK + 4, active | 0x10000000)
        struct.pack_into('<I', body, vehicle.BLOCK + 0x2c, 0x903b001d)
        if is_vehicle:
            banks[actor.UNIT_HANDLES][27] = 1
        for action, address, callback in ((8, 0x473ae4, 0xeb190), (0x12, 0x473ae4, 0xeb190),
                (0, 0x473ac4, 0xe9910), (0xa, 0x473ac4, 0xe9910), (0x1b, 0x473b74, 0xec750),
                (0x13, 0x473af4, 0)):
            cell = 0x473d28 + action * 4
            pointer = image.read(cell, 4)
            assert pointer == words(address)
            descriptor = image.read(address, 16)
            assert struct.unpack_from('<I', descriptor, 12)[0] == callback
            banks[cell] = pointer
            banks[address] = descriptor
        assert banks[0x473af4] == words(0xeb360, 0, 0, 0)
        yield dict(row, id=index, name=name, vehicle=is_vehicle, active=active, next=DETACH if is_vehicle else ANIMATION,
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())])


def stack_words(case, count):
    stack = next(bank for bank in case['banks'] if bank['address'] == SP - 0x200)
    offset = case['boundary_gp'][4] - stack['address']
    return struct.unpack_from('<' + 'I' * count, bytes.fromhex(stack['after']), offset)


def comparisons(image, scratch):
    rows = list(inputs(image))
    starts = {
        'reset': tracking.capture(scratch, rows, 'original-ed060-d0520-call', lambda _: ENTRY),
        'channels': tracking.capture(scratch, rows, 'original-d0594-channel-call', lambda _: CHANNELS),
        'caller': tracking.capture(scratch, rows, 'original-cairo-hs-order-entry', lambda _: group.ENTRY),
    }
    completed = tracking.capture(scratch, rows, 'original-d0520-complete-returns', lambda _: JOIN)
    channels = tracking.capture(scratch, rows, 'original-116920-complete-returns', lambda _: CHANNELS_JOIN)
    next_frames = tracking.capture(scratch, rows, 'original-ed060-actual-seat-continuations', lambda row: row['next'])
    output = []
    for row in rows:
        idx = row['id']
        start, end, nested = starts['reset'][idx], completed[idx], next_frames[idx]
        assert start['completed'] and end['completed'] and nested['completed']
        assert start['boundary_gp'][6] == vehicle.UNIT and start['boundary_gp'][7] == actor.UNIT
        assert stack_words(start, 1) == (JOIN,)
        sites = set(end['executed_sites'])
        assert {0xd052b, 0xd0537, 0xd0540, 0xd054c, 0xd0558, 0xeb286, 0xe9988, 0xec770,
            0xd058d, 0xeb577, 0xd0594, 0x116a0a, 0xd059d} <= sites
        assert (0x1eec78 in sites) == (row['local'] == 1)
        assert stack_words(starts['channels'][idx], 1) == (CHANNELS_JOIN,)
        assert starts['channels'][idx]['boundary_gp'][0] == vehicle.UNIT
        if row['vehicle']:
            assert 0xed0ac in nested['executed_sites'] and nested['boundary_gp'][0] == vehicle.UNIT
            assert stack_words(nested, 2) == (0xed0b1, 0)
        else:
            assert 0xed0cf in nested['executed_sites'] and nested['boundary_gp'][0] == 2
            assert stack_words(nested, 8) == (0xed0d4, vehicle.UNIT, 0x7000101, 0x7000101, 0x7000101,
                0x400004a, 0, 0)
        bank = next(item for item in end['banks'] if item['address'] == actor.UNIT)
        body = bytes.fromhex(bank['after'])
        assert struct.unpack_from('<I', body, vehicle.BLOCK + 4)[0] == row['active'] & ~0x08000401
        assert struct.unpack_from('<I', body, vehicle.BLOCK + 0x2c)[0] == 0xffffffff
        for begin, finish, label, boundary in (
                ('reset', end, 'direct_return', 0),
                ('caller', end, 'caller_return', 0),
                ('channels', channels[idx], 'channels_return', 0),
                ('reset', nested, 'direct_next_owner', row['next']),
                ('caller', nested, 'caller_next_owner', row['next'])):
            first = starts[begin][idx]
            assert first['completed'] and finish['completed']
            before = {bank['address']: bank['after'] for bank in first['banks']}
            output.append(dict(name=f"{row['name']}_{label}", scope=begin, start=abi(first), end=abi(finish),
                boundary=boundary, stores=finish['writes'][len(first['writes']):],
                banks=[dict(bank, before=before[bank['address']]) for bank in finish['banks']]))
    return output


DRIVER = vehicle.DRIVER[:vehicle.DRIVER.index('int main(')] + r'''
#include "campaign/ai/native_campaign_ai_seated_weapon_reset_abi_tu15.hpp"
namespace seated = halo2::native_campaign_ai_seated_weapon_reset_abi_tu15;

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
        struct Child { std::uint32_t target; };
        struct AtReturn {};
        std::uint32_t boundary = 0;
        const auto expected_boundary = row.at("boundary").get<unsigned>();
        const auto scope = expected_boundary ? seated::Scope::ObserveNextOwner : seated::Scope::CompleteOnly;
        SourcePhysicsWorldRuntimeServices services;
        services.required_owner = [&](auto &owner, const auto &call, auto &abi, const auto &observer) {
            check(&owner == &memory && !call.tail, "seated weapon owner frame");
            if (native_campaign_ai_squad_order_abi_tu15::try_run(owner, call, abi, *abi.floating_point, services, observer) ||
                actor_reset::try_run(owner, call, abi, *abi.floating_point, services, observer,
                    actor_reset::Scope::RequiredOwners) ||
                exit_action::try_run(owner, call, abi, *abi.floating_point, services, observer,
                    exit_action::Scope::RequiredSeatedOwner))
                return;
            if (seated::try_run(owner, call, abi, *abi.floating_point, services, observer, scope))
                throw AtReturn{};
            check((call.instruction == 0xed0acu && call.target == 0xece70u) ||
                (call.instruction == 0xed0cfu && call.target == 0x111b10u), "actual seated owner");
            throw Child{call.target};
        };
        try {
            if (row.at("scope") == "caller") {
                native_campaign_ai_group_orders_abi_tu15::run(memory, state, *state.floating_point, services, observe);
            } else if (row.at("scope") == "reset") {
                const SourcePhysicsContactRuntimeCall call{seated::call_site, seated::entry, false};
                check(seated::try_run(memory, call, state, *state.floating_point, services, observe, scope),
                    "qualified seated weapon reset declined");
            } else {
                seated::FpScope controls(*state.floating_point);
                seated::Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
                frame.load(state);
                seated::clear_weapon_channels(frame);
                state = frame.save();
            }
        } catch (const Child &child) { boundary = child.target; }
          catch (const AtReturn &) { check(row.at("scope") == "caller" && !expected_boundary, "seated join phase"); }
        check(boundary == expected_boundary, "seated weapon reset boundary");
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
    std::cout << rows.size() << " native Cairo seated weapon reset comparisons passed\n";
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
    child_sources = [ROOT / 'src/campaign/ai' / f'{name}.cpp' for name in actor.SOURCES]
    child_sources.extend((ROOT / 'src/core/native_tu15_data_array_delete.cpp',
        ROOT / 'src/campaign/ai/native_campaign_unit_action_support_tu15.cpp',
        ROOT / 'src/campaign/ai/native_campaign_unit_animation_reset_tu15.cpp'))
    proof = (Path(__file__).resolve(), OBSERVER, Path(vehicle.__file__).resolve(), Path(tracking.__file__).resolve(),
        Path(actor.__file__).resolve(), Path(squad.__file__).resolve(), Path(group.__file__).resolve(),
        Path(group.foundation.__file__).resolve(), Path(group.foundation.participants.__file__).resolve(),
        *child_sources, *(ROOT / f'include/halo2/{name}.hpp' for name in actor.SOURCES),
        *(ROOT / name for name in (HEADER, vehicle.HEADER, tracking.HEADER, actor.HEADER,
            'include/halo2/native_campaign_unit_action_support_tu15.hpp',
            'include/halo2/native_campaign_unit_animation_reset_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_squad_order_abi_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_group_orders_abi_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
            'src/gameplay/objects/native_tu15_wake_chain.hpp', 'src/gameplay/objects/native_tu15_wake_chain_systems.hpp',
            'src/physics/runtime/native_tu15_object_tick.hpp', 'src/physics/runtime/native_tu15_datum_delete_abi.hpp',
            'src/physics/runtime/physics_world_runtime_internal.hpp',
            'src/physics/runtime/physics_contact_runtime_internal.hpp', 'tools/audit_rendering.py',
            'tools/validate_native_campaign_ai_save_timer_tu15.py', 'tools/validate_native_campaign_save_pending_tu15.py')))
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    group.foundation.PINS.update(PINS)
    vehicle.reference(image, scratch)
    rows = comparisons(image, scratch)
    data, driver = scratch / 'seated-reset.json', scratch / 'seated-reset.cpp'
    data.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        exe = scratch / f'seated-reset-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, *child_sources, '-o', exe])
        results[label] = run([exe, data])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_owners={hex(key): value for key, value in PINS.items()},
        stock_cairo_sha256=group.MAPS['01b_spacestation'], controlled_order_flags='0x180',
        original_call='0xed09a', original_owner=hex(ENTRY), original_return=hex(JOIN),
        complete_returns=[row['name'] for row in rows if not row['boundary']],
        actual_handoffs={row['name']: ('0xed0ac -> 0xece70' if row['boundary'] == DETACH else '0xed0cf -> 0x111b10')
            for row in rows if row['boundary']},
        ordered_stores=sum(len(row['stores']) for row in rows), source_hashes=pins, native_results=results,
        owned_scratch=str(scratch), retained_large_artifacts=[], world_source_edited=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
