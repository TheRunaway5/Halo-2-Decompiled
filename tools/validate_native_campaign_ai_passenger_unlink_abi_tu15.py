#!/usr/bin/env python3
"""Compare Cairo passenger unlink and detached transforms at the original calls."""

import argparse
import json
import os
import struct
from pathlib import Path

import validate_native_campaign_ai_vehicle_detach_policy_abi_tu15 as policy
from validate_native_campaign_map_player_creation_tu15 import (
    NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, Xbe, abi, digest, run, words,
)

seated, tracking, group, actor, vehicle = policy.seated, policy.tracking, policy.group, policy.actor, policy.vehicle
ENTRY, ROOT_FLAG, LIST, TRANSFORM, PLACE, REQUIRED = 0xbbac0, 0xbbd50, 0xbb8c0, 0xbb910, 0xb95d0, 0xb9460
SIBLING, SIBLING_BODY, NODE_OFFSET = 0xa2030003, 0x1051c00, 0x170
HEADER = 'src/campaign/ai/native_campaign_ai_passenger_unlink_abi_tu15.hpp'
PINS = {
    ENTRY: 'fb349725dc00832d0ef8481a5e2cf3b51206e1221b8d09a675f19dd6dd19bec7',
    ROOT_FLAG: '2fb9b8daaa31e32c4d50fb6bc9bb639093026648e5cdbf47f3cced0c8092ee6f',
    LIST: '9e892f0e12da22dde2e0d03d1abc929064f7336f6773fc74b54c96df4035808d',
    0xc0680: 'e8542f335db5c1654823c0e497cd2144ae2978e2f5e9f322c7bd880515b86775',
    TRANSFORM: '19e149dd919fe807cb420c378bdbab4506e004964cf48fce3e4d212708a7f5e2',
    0x145560: '3f83cab8ed77025312ffbb1c425a0c5907affa8c5be1f7f771e594601e251686',
    PLACE: '16666e3cd4ff4186ca454d1a6af8d718957432d935a9c45deada9d27638db544',
    0x10e340: '1e0bdbfaabde17e747a9b23a0b7baf35dd33b2d46485abec930f15b40aa5c486',
}


def reference(image, scratch):
    group.foundation.PINS.update(PINS)
    policy.reference(image, scratch)
    metadata = scratch / 'metadata.json'
    layout = json.loads(metadata.read_text())
    wide_stores = {0x1455d2, 0x145605, 0x145638, 0x145666}
    seen = set()
    for site in layout['sites']:
        if site['instruction'] not in wide_stores:
            continue
        # The original 0F 17 form stores XMM's high half to the memory operand.
        # Capstone reports the operand as a read in this encoding.
        assert bytes.fromhex(site['bytes']).startswith(b'\x0f\x17')
        operand, = site['operands']
        assert operand['bytes'] == 8
        operand.update(read=False, write=True)
        seen.add(site['instruction'])
    assert seen == wide_stores
    metadata.write_text(json.dumps(layout))
    link, assembly = scratch / 'link.ld', scratch / 'original.s'
    script = link.read_text().rstrip()[:-1]
    assert '0x474000:' not in script
    script += ' .object_type_descriptors 0x474000:{*(.object_type_descriptors)}'
    with assembly.open('a') as output:
        output.write('.section .object_type_descriptors,"aw"\n.space 0x1000\n')
    link.write_text(script + '}\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', link, scratch / 'original.o', '-o', scratch / 'reference'])


def inputs(image, authored):
    rows = [row for row in policy.inputs(image, authored) if not row['seat_flags'] & 0x8000]
    assert len(rows) == 2
    for idx, row in enumerate(rows):
        banks = {bank['address']: bytearray.fromhex(bank['before']) for bank in row['banks']}
        parent, unit = banks[vehicle.PARENT], banks[actor.UNIT]
        parent.extend(bytes(NODE_OFFSET + 0x34 - len(parent)))
        struct.pack_into('<H', parent, 0x116, NODE_OFFSET)
        struct.pack_into('<I', parent, 0x10, vehicle.UNIT if idx == 0 else SIBLING)
        sibling = bytearray(0x40)
        struct.pack_into('<II', sibling, 0xc, 0xffffffff if idx == 0 else vehicle.UNIT, 0xffffffff)
        struct.pack_into('<I', sibling, 0x14, vehicle.PARENT_UNIT)
        header = banks[actor.UNIT_HANDLES]
        header[26] |= 0x80
        header.extend(struct.pack('<HBBII', SIBLING >> 16, 0, 0, 0, SIBLING_BODY))
        struct.pack_into('<II', unit, 0xc, SIBLING if idx == 0 else 0xffffffff, 0xffffffff)
        unit[0x18] = 0
        struct.pack_into('<9f', unit, 0x64, -0.125, 0.75, 2.875, 1, 0, 0, 0, 0, 1)
        node = (1, 1, 0, 0, 0, 1, 0, 0, 0, 1, 12.625, 7.25, -6.75) if idx == 0 else (
            1, 0, 1, 0, -1, 0, 0, 0, 0, 1, -1.375, 10.5, 0.625)
        struct.pack_into('<13f', parent, NODE_OFFSET, *node)
        banks[SIBLING_BODY] = sibling
        banks[0x474b94] = image.read(0x474b94, 4)
        banks[0x474124] = image.read(0x474124, 16)
        assert banks[0x474b94] == words(0x4740a0)
        assert banks[0x474124] == words(0x473e48, 0x473f10, 0x4740a0, 0)
        for descriptor in (0x473e48, 0x473f10, 0x4740a0):
            banks[descriptor + 0x68] = image.read(descriptor + 0x68, 4)
            assert banks[descriptor + 0x68] == words(0)
        banks[SP - 0x600] = bytes((63 + byte * 41 + idx) & 255 for byte in range(0x400)) + banks.pop(SP - 0x200)
        yield dict(row, id=idx, nonhead=bool(idx),
            before_fp=[0x027f | (idx << 10), 0x20, 0x1f80 | (idx << 13) | 0x20],
            banks=[dict(address=at, before=data.hex()) for at, data in sorted(banks.items())])


def payload(case, address, size, phase='after'):
    bank = next(item for item in case['banks'] if item['address'] <= address and
        address + size <= item['address'] + len(item[phase]) // 2)
    start = address - bank['address']
    return bytes.fromhex(bank[phase])[start:start + size]


def stack_words(case, count):
    return struct.unpack('<' + 'I' * count, payload(case, case['boundary_gp'][4], count * 4))


def comparisons(image, scratch, authored):
    rows = list(inputs(image, authored))
    capture = lambda name, owner: tracking.capture(scratch, rows, name, lambda _: owner)
    starts = {
        'caller': capture('original-hs-order-entry', group.ENTRY),
        'unlink': capture('original-passenger-bbac0-call', ENTRY),
        'root': capture('original-root-flag-call', ROOT_FLAG),
        'list': capture('original-child-list-call', LIST),
        'transform': capture('original-detached-transform-call', TRANSFORM),
        'place': capture('original-object-placement-call', PLACE),
    }
    required = capture('original-b9460-required-frame', REQUIRED)
    root_returns = capture('original-root-flag-complete', 0xbbafb)
    list_returns = capture('original-child-list-complete', 0xbbb3e)
    results = []
    for row in rows:
        idx = row['id']
        end = required[idx]
        assert end['completed']
        sites = set(end['executed_sites'])
        assert {0xbbaf6, 0xbbb39, 0xbb8f0, 0xc06b1, 0xbb900, 0xbbb41, 0xbba3a, 0xbba4c, 0xbba68,
            0xb9637, 0x10e3a1, 0xb9650} <= sites
        assert sites.isdisjoint((0xbbb32, 0xbbb51, 0x10e391))
        assert stack_words(starts['unlink'][idx], 1) == (0xecf33,)
        assert stack_words(starts['list'][idx], 1) == (0xbbb3e,)
        assert stack_words(starts['transform'][idx], 2) == (0xbbb46, vehicle.PARENT + NODE_OFFSET)
        assert stack_words(root_returns[idx], 1)[0] != 0xbbafb
        assert root_returns[idx]['boundary_gp'][0] == 0
        place = starts['place'][idx]
        assert stack_words(place, 4) == (0xbba6d, vehicle.UNIT, 0, 0)
        expected_position = (12.5, 8.0, -3.875) if not row['nonhead'] else (-2.125, 10.375, 3.5)
        position = struct.unpack('<3f', payload(place, place['boundary_gp'][0], 12))
        assert position == expected_position, (row['name'], position)
        ret, unit, point, forward, up, a, b, c, d, e = stack_words(end, 10)
        assert (ret, unit, a, b, c, d, e) == (0xb9655, vehicle.UNIT, 0, 1, 1, 0, 0)
        for address, lane in zip((point, forward, up), (0, 1, 2)):
            assert payload(end, address, 12) == payload(place, place['boundary_gp'][lane], 12)
        assert struct.unpack('<I', payload(end, actor.UNIT + 0x14, 4))[0] == 0xffffffff
        assert payload(end, actor.UNIT + 0x18, 1) == b'\xff'
        assert not payload(end, actor.UNIT_HANDLES + 26, 1)[0] & 0x80
        assert struct.unpack('<I', payload(end, vehicle.PARENT + 0x10, 4))[0] == SIBLING
        assert struct.unpack('<I', payload(end, SIBLING_BODY + 0xc, 4))[0] == 0xffffffff
        for kind in starts:
            first = starts[kind][idx]
            stop = root_returns[idx] if kind == 'root' else list_returns[idx] if kind == 'list' else end
            assert first['completed'] and stop['completed']
            before = {bank['address']: bank['after'] for bank in first['banks']}
            results.append(dict(name=f"{row['name']}_{kind}", kind=kind, start=abi(first), end=abi(stop),
                boundary=REQUIRED if stop is end else 0, stores=stop['writes'][len(first['writes']):],
                banks=[dict(bank, before=before[bank['address']]) for bank in stop['banks']]))
    return results


DRIVER = policy.DRIVER[:policy.DRIVER.index('int main(')] + r'''
#include "campaign/ai/native_campaign_ai_passenger_unlink_abi_tu15.hpp"
namespace passenger = halo2::native_campaign_ai_passenger_unlink_abi_tu15;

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
        SourcePhysicsWorldRuntimeServices services;
        services.required_owner = [&](auto &owner, const auto &call, auto &abi, const auto &observer) {
            check(&owner == &memory && !call.tail, "actual passenger unlink provider frame");
            if (native_campaign_ai_squad_order_abi_tu15::try_run(owner, call, abi, *abi.floating_point, services, observer) ||
                actor_reset::try_run(owner, call, abi, *abi.floating_point, services, observer,
                    actor_reset::Scope::RequiredOwners) ||
                exit_action::try_run(owner, call, abi, *abi.floating_point, services, observer,
                    exit_action::Scope::RequiredSeatedOwner) ||
                seated::try_run(owner, call, abi, *abi.floating_point, services, observer, seated::Scope::ObserveNextOwner) ||
                detach::try_run_to_required_owner(owner, call, abi, *abi.floating_point, services, observer) ||
                passenger::try_run_to_placement(owner, call, abi, *abi.floating_point, services, observer))
                return;
            check(call.target == 0xb9460u && call.instruction == 0xb9650u, "actual passenger placement boundary");
            throw Child{call.target};
        };
        const auto kind = row.at("kind").get<std::string>();
        try {
            if (kind == "caller") {
                native_campaign_ai_group_orders_abi_tu15::run(memory, state, *state.floating_point, services, observe);
            } else if (kind == "unlink") {
                const SourcePhysicsContactRuntimeCall call{passenger::call_site, passenger::entry, false};
                check(passenger::try_run_to_placement(memory, call, state, *state.floating_point, services, observe),
                    "qualified passenger unlink declined");
            } else {
                auto native = kind == "root" ? passenger::root_flag : kind == "list" ? passenger::unlink_child :
                    kind == "transform" ? passenger::rebuild_detached_transform : passenger::place_child;
                detach::run_original_frame(memory, state, *state.floating_point, services, observe, native);
            }
        } catch (const Child &child) { boundary = child.target; }
        check(boundary == row.at("boundary"), "passenger placement boundary");
        compare(state, row.at("end"));
        const auto &want = row.at("stores");
        for (std::size_t i = 0; i < std::min(stores.size(), want.size()); ++i)
            check(equal(stores[i], decode(want[i])), "ordered store " + std::to_string(i) +
                " wanted " + want[i].dump() + " got PC " + std::to_string(stores[i].instruction));
        check(stores.size() == want.size(), "store count " + std::to_string(stores.size()) +
            " expected " + std::to_string(want.size()));
        for (const auto &bank : row.at("banks"))
            check(memory.banks.at(bank.at("address")) == bytes(bank.at("after")), "retained bank");
    } catch (const std::exception &error) {
        throw std::runtime_error(row.at("name").get<std::string>() + ": " + error.what());
    }
    std::cout << rows.size() << " native Cairo passenger unlink comparisons passed\n";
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
    proof = (Path(__file__).resolve(), OBSERVER, Path(policy.__file__).resolve(), Path(seated.__file__).resolve(),
        Path(vehicle.__file__).resolve(), Path(tracking.__file__).resolve(), Path(actor.__file__).resolve(),
        Path(group.__file__).resolve(), Path(group.foundation.__file__).resolve(),
        Path(group.foundation.participants.__file__).resolve(), *child_sources,
        *(ROOT / f'include/halo2/{name}.hpp' for name in actor.SOURCES),
        *(ROOT / name for name in (HEADER, policy.HEADER, seated.HEADER, vehicle.HEADER, tracking.HEADER, actor.HEADER,
            'src/campaign/native_campaign_bsp_trigger_named_point_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_squad_order_abi_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_group_orders_abi_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
            'src/gameplay/objects/native_tu15_wake_chain.hpp',
            'src/gameplay/objects/native_tu15_object_placement.hpp',
            'src/gameplay/objects/native_tu15_object_placement_systems.hpp',
            'src/physics/runtime/native_tu15_root_flag.hpp', 'src/physics/runtime/native_tu15_object_root_systems.hpp',
            'src/physics/runtime/native_tu15_object_type_events.hpp',
            'src/physics/runtime/native_tu15_object_type_events_systems.hpp',
            'src/physics/runtime/native_tu15_matrix_leaves.hpp', 'src/physics/runtime/native_tu15_object_tick.hpp',
            'src/physics/runtime/physics_world_runtime_internal.hpp', 'src/physics/runtime/physics_contact_runtime_internal.hpp')))
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    image, authored = Xbe(NEW_DEFAULT), policy.authored_inputs()
    reference(image, scratch)
    rows = comparisons(image, scratch, authored)
    data, driver = scratch / 'passenger-unlink.json', scratch / 'passenger-unlink.cpp'
    data.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        exe = scratch / f'passenger-unlink-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, *child_sources, '-o', exe])
        results[label] = run([exe, data])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_owners={hex(key): value for key, value in PINS.items()},
        stock_cairo_sha256=group.MAPS['01b_spacestation'], prepared_cairo_sha256=policy.PREPARED_PIN,
        controlled_order_flags='0x180', original_call='0xecf2e -> 0xbbac0', graph='head and non-head active child',
        complete_returns=[row['name'] for row in rows if not row['boundary']],
        actual_handoffs={row['name']: '0xb9650 -> 0xb9460' for row in rows if row['boundary']},
        ordered_stores=sum(len(row['stores']) for row in rows), source_hashes=pins, native_results=results,
        owned_scratch=str(scratch), retained_large_artifacts=[], world_source_edited=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
