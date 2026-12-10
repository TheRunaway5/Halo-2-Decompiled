#!/usr/bin/env python3
"""Compare Cairo's original type-1D unit action and its seated provider frame."""

import argparse
import json
import os
import struct
from pathlib import Path

import validate_native_campaign_ai_actor_tracking_cleanup_abi_tu15 as tracking
from validate_native_campaign_map_player_creation_tu15 import (
    NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, Xbe, abi, digest, run, words,
)

actor, group, squad = tracking.actor, tracking.group, tracking.squad
ENTRY, JOIN, SEATED, NONE = 0xe8e10, 0x1ec8e0, 0xd0520, 0xffffffff
PARENT, PLAYERS, PLAYER_ROWS, VIEWS = 0x1050100, 0x1050c00, 0x1050d00, 0x1051100
UNIT, PARENT_UNIT, PLAYER = 0xa2010002, 0xa2020001, 0x97010000
BLOCK = 0x358
HEADER = 'src/campaign/ai/native_campaign_ai_vehicle_exit_action_abi_tu15.hpp'
PINS = {
    ENTRY: '990d125654cbff5bde28be04ffd846fd3150f9558fcb03c89f811867dff36d1b',
    0xe8e50: 'f5160fd737b76ff8d241d4c8b4d1050972ab8f1f919fc847dcb2f5d2ed4d1e69',
    0xb9390: 'd7a6abe1e18377db886f7f01f66e828c751bbced0d37d55e3286d70daf0a00ca',
    0xed110: 'd74ec84ee22ae5503ce345402f81479d76ef0b8325c95b1a168ccc6bfecbea19',
    0xe8f10: '208d18a7ee0d9509551ffff77ad98ce665f761b82d0493819cdc21068fddf811',
    0x8fdb0: '1d10894625976bca9d8906f3ecf1e766b94e9219ec3bf1c30e02feea5e18e45a',
    0xed060: '63e25dfbcc90248574c4146893e1c3684a6fad7f56a2a17a28c99f19a02de5e2',
    0x1efa70: 'b5f573993e739fb2fb510a8205e6a21c3cf819d5fe33b7f7673ebcabcc39d46a',
    0x1eec30: '8c14e5887f7220223a7bc5244ef5375b88d0412ec028323e36c8ae312a2bde9c',
}


def reference(image, scratch):
    group.foundation.PINS.update(PINS)
    tracking.reference(image, scratch)
    link, assembly = scratch / 'link.ld', scratch / 'original.s'
    script = link.read_text().rstrip()[:-1]
    with assembly.open('a') as output:
        for section, address in (('.action_descriptors', 0x473000), ('.action_player_binding', 0x4f5000)):
            if f'0x{address:x}:' not in script:
                script += f' {section} 0x{address:x}:{{*({section})}}'
                output.write(f'.section {section},"aw"\n.space 0x1000\n')
    link.write_text(script + '}\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', link, scratch / 'original.o', '-o', scratch / 'reference'])


def inputs(image):
    base = next(row for row in actor.inputs(image) if row['name'] == 'animation_packet_owner')
    fixtures = (
        ('already_releasing_awake', 0x20000000, 0, True, False, 0xffff, None),
        ('blocked_bit31_marked', 0x80000000, 0, False, False, 0xffff, None),
        ('blocked_bit32_parent_marked', 0, 1, False, True, 0, None),
        ('interrupts_then_unseated', 0x10001234, 0, False, False, 0xffff, None),
        ('parent_without_seat_and_local_history', 0x10000024, 0, False, True, 0xffff, 1),
        ('repeat_block_remote_player', 0x20000000, 0, True, False, 0xffff, -1),
        ('seated_provider', 0x10000000, 0, False, True, 1, None),
    )
    for serial, (name, flags, bank2, awake, parent, seat, local) in enumerate(fixtures):
        row = dict(base, id=serial, name=name)
        banks = {item['address']: bytearray.fromhex(item['before']) for item in row['banks']}
        unit = banks[actor.UNIT]
        struct.pack_into('<I', unit, 0x14, PARENT_UNIT if parent else NONE)
        struct.pack_into('<I', unit, 0x12c, NONE)
        struct.pack_into('<I', unit, 0x13c, PLAYER if local is not None else NONE)
        struct.pack_into('<H', unit, 0x1fc, seat)
        unit[0x258] = 0x67
        struct.pack_into('<h', unit, 0x346, BLOCK)
        struct.pack_into('<III', unit, BLOCK, 0x56324101, flags, bank2)
        headers = banks[actor.UNIT_HANDLES]
        struct.pack_into('<HBBII', headers, 24, UNIT >> 16, 2 if awake else 0, 0, 0, actor.UNIT)
        if parent:
            struct.pack_into('<HBBII', headers, 12, PARENT_UNIT >> 16, 0, 1, 0, PARENT)
            parent_body = bytearray(0x150)
            struct.pack_into('<I', parent_body, 0x14, NONE)
            banks[PARENT] = parent_body
        for action, methods in ((0x1c, (0xecdc0, 0xecd50, 0xecc40, 0)),
                (0x1d, (0xed110, 0xed440, 0xed3f0, 0)), (0x1f, (0xed640, 0xed8f0, 0xed820, 0)),
                (0x20, (0xed970, 0xedb50, 0xedad0, 0x8fdb0))):
            cell = 0x473d28 + action * 4
            pointer = image.read(cell, 4)
            descriptor, = struct.unpack('<I', pointer)
            assert image.read(descriptor, 16) == words(*methods)
            banks[cell] = pointer
            banks[descriptor] = image.read(descriptor, 16)
        if local is not None:
            players = bytearray(0x21c)
            struct.pack_into('<H', players, 0, PLAYER >> 16)
            struct.pack_into('<h', players, 0x28, local)
            banks.update({0x4f54f4: words(PLAYERS), PLAYERS: bytes(0x44) + words(PLAYER_ROWS),
                PLAYER_ROWS: players})
            if local >= 0:
                history = bytearray(0x1b0 * 2)
                for index, tick in enumerate((300, 180, 180, 220)):
                    struct.pack_into('<iHH', history, local * 0x1b0 + 0x150 + index * 8, tick, 0xff02, 0x80b1)
                banks.update({0x52be64: words(VIEWS), VIEWS: history})
        boundary = SEATED if name == 'seated_provider' else 0
        yield dict(row, flags=flags, bank2=bank2, local=local, awake=awake, parent=parent, boundary=boundary,
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())])


def comparisons(image, scratch):
    rows = list(inputs(image))
    starts = tracking.capture(scratch, rows, 'original-actor-unit-action-frames', lambda _: ENTRY)
    script_starts = tracking.capture(scratch, rows, 'original-hs-order-action-frames', lambda _: group.ENTRY)
    returns = tracking.capture(scratch, rows, 'original-unit-action-returns', lambda row: row['boundary'] or JOIN)
    script_returns = tracking.capture(scratch, rows, 'original-hs-order-action-returns',
        lambda row: row['boundary'] or group.RETURN)
    output = []
    for row in rows:
        direct, returned = starts[row['id']], returns[row['id']]
        assert direct['completed'] and returned['completed']
        stack = next(bank for bank in direct['banks'] if bank['address'] == SP - 0x200)
        offset = direct['boundary_gp'][4] - stack['address']
        assert struct.unpack_from('<II', bytes.fromhex(stack['after']), offset) == (JOIN, UNIT)
        assert direct['boundary_gp'][1] == 0x1d
        sites = set(returned['executed_sites'])
        assert {0xe8e60, 0xe8e67, 0xed110} <= sites
        assert (0xb93c8 in sites) == (not row['awake'])
        interrupted = not (row['flags'] & 0xa0000000 or row['bank2'] & 1)
        assert (0xed1b6 in sites) == interrupted
        assert (0x8fdb0 in sites) == interrupted
        assert (0x1efa70 in sites) == (row['local'] is not None)
        assert (0x1eec78 in sites) == (row['local'] == 1)
        if row['boundary']:
            assert 0xed09a in sites and 0xe8e4a not in sites
        else:
            assert 0xe8e4a in sites and returned['boundary_gp'][0] & 255 == 0
        bank = next(b for b in returned['banks'] if b['address'] == actor.UNIT)
        unit = bytes.fromhex(bank['after'])
        assert unit[0x258] == (0 if interrupted else 0x67)
        assert struct.unpack_from('<I', unit, BLOCK + 4)[0] == (
            row['flags'] & ~0x10000000 if interrupted else row['flags'])
        for kind, first, end in (('direct', direct, returned),
                ('caller', script_starts[row['id']], script_returns[row['id']])):
            assert first['completed'] and end['completed']
            before = {bank['address']: bank['after'] for bank in first['banks']}
            output.append(dict(name=row['name'] + '_' + kind, kind=kind, start=abi(first), end=abi(end),
                boundary=row['boundary'], stores=end['writes'][len(first['writes']):],
                banks=[dict(bank, before=before[bank['address']]) for bank in end['banks']]))
    return output


DRIVER = tracking.DRIVER[:tracking.DRIVER.index('int main(')] + r'''
#include "campaign/ai/native_campaign_ai_vehicle_exit_action_abi_tu15.hpp"
namespace exit_action = halo2::native_campaign_ai_vehicle_exit_action_abi_tu15;
namespace actor_reset = halo2::native_campaign_ai_actor_order_reset_abi_tu15;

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
        std::uint32_t boundary = 0;
        const bool has_boundary = row.at("boundary").get<unsigned>() != 0;
        const auto scope = has_boundary ? exit_action::Scope::RequiredSeatedOwner : exit_action::Scope::CompleteOnly;
        SourcePhysicsWorldRuntimeServices services;
        services.required_owner = [&](auto &owner, const auto &call, auto &abi, const auto &observer) {
            check(&owner == &memory && !call.tail, "unit action provider frame");
            if (native_campaign_ai_squad_order_abi_tu15::try_run(owner, call, abi, *abi.floating_point, services, observer) ||
                exit_action::try_run_actor_reset(owner, call, abi, *abi.floating_point, services, observer))
                return;
            if (has_boundary && (actor_reset::try_run(owner, call, abi, *abi.floating_point, services, observer,
                    actor_reset::Scope::RequiredOwners) ||
                exit_action::try_run(owner, call, abi, *abi.floating_point, services, observer, scope)))
                return;
            check(call.instruction == 0xed09au && call.target == 0xd0520u, "actual seated animation call");
            throw Child{call.target};
        };
        try {
            if (row.at("kind") == "caller") {
                native_campaign_ai_group_orders_abi_tu15::run(memory, state, *state.floating_point, services, observe);
            } else {
                const SourcePhysicsContactRuntimeCall call{exit_action::call_site, exit_action::entry, false};
                if (has_boundary) {
                    check(!exit_action::try_run(memory, call, state, *state.floating_point, services, observe),
                        "unqualified seated action admission");
                    check(stores.empty(), "declined seated action writes");
                    compare(state, row.at("start"));
                    for (const auto &bank : row.at("banks"))
                        check(memory.banks.at(bank.at("address")) == bytes(bank.at("before")), "declined action bank");
                }
                check(exit_action::try_run(memory, call, state, *state.floating_point, services, observe, scope),
                    "qualified unit action declined");
            }
        } catch (const Child &child) { boundary = child.target; }
        check(boundary == row.at("boundary"), "unit action boundary");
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
    std::cout << rows.size() << " native Cairo type-1D action comparisons passed\n";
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
        ROOT / 'src/campaign/ai/native_campaign_unit_action_support_tu15.cpp'))
    proof = (Path(__file__).resolve(), OBSERVER, Path(tracking.__file__).resolve(),
        Path(actor.__file__).resolve(), Path(squad.__file__).resolve(), Path(group.__file__).resolve(),
        Path(group.foundation.__file__).resolve(), Path(group.foundation.participants.__file__).resolve(),
        *child_sources, *(ROOT / f'include/halo2/{name}.hpp' for name in actor.SOURCES),
        *(ROOT / name for name in (HEADER, tracking.HEADER, actor.HEADER,
            'include/halo2/native_campaign_unit_action_support_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_squad_order_abi_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_group_orders_abi_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
            'src/campaign/ai/native_tu15_ai_prop_actor_iter_init.hpp',
            'src/campaign/ai/native_tu15_ai_prop_actor_iter_init_systems.hpp',
            'src/gameplay/objects/native_tu15_wake_chain.hpp', 'src/gameplay/objects/native_tu15_wake_chain_systems.hpp',
            'src/physics/runtime/native_tu15_object_tick.hpp', 'src/physics/runtime/native_tu15_datum_delete_abi.hpp',
            'src/physics/runtime/physics_world_runtime_internal.hpp',
            'src/physics/runtime/physics_contact_runtime_internal.hpp', 'tools/audit_rendering.py',
            'tools/validate_native_campaign_ai_save_timer_tu15.py', 'tools/validate_native_campaign_save_pending_tu15.py')))
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    reference(image, scratch)
    rows = comparisons(image, scratch)
    data, driver = scratch / 'vehicle-exit.json', scratch / 'vehicle-exit.cpp'
    data.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        exe = scratch / f'vehicle-exit-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, *child_sources, '-o', exe])
        results[label] = run([exe, data])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_owners={hex(key): value for key, value in PINS.items()},
        stock_cairo_sha256=group.MAPS['01b_spacestation'], controlled_order_flags='0x180',
        original_call='0x1ec8db', original_owner=hex(ENTRY), original_return=hex(JOIN),
        action_type='0x1d', action_descriptor='0x473b94', original_begin='0xed110',
        complete_returns=[row['name'] for row in rows if not row['boundary']],
        actual_handoffs={row['name']: '0xed09a -> 0xd0520' for row in rows if row['boundary']},
        ordered_stores=sum(len(row['stores']) for row in rows), source_hashes=pins, native_results=results,
        owned_scratch=str(scratch), retained_large_artifacts=[], world_source_edited=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
