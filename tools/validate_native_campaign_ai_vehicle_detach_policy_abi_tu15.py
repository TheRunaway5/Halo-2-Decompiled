#!/usr/bin/env python3
"""Verify the native ECE70 prefix and actual authored vehicle-seat policy."""

import argparse
import hashlib
import json
import os
import struct
from pathlib import Path

from audit_rendering import Cache
from mcc_content import MccCache
import validate_native_campaign_ai_seated_weapon_reset_abi_tu15 as seated
from validate_native_campaign_map_player_creation_tu15 import (
    NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, Xbe, abi, digest, run, words,
)

vehicle, tracking, actor, group, squad = seated.vehicle, seated.tracking, seated.actor, seated.group, seated.squad
ENTRY, POLICY, POLICY_JOIN, UNLINK, TYPE17 = 0xece70, 0xd37f0, 0xecf0e, 0xbbac0, 0xeb8f0
DEFINITION, SEATS = 0x1051400, 0x1051650
HEADER = 'src/campaign/ai/native_campaign_ai_vehicle_detach_policy_abi_tu15.hpp'
SOURCE_MAP = ROOT / 'assets/disc/maps/01b_spacestation.map'
PREPARED_MAP = (ROOT / 'assets/imported/mcc-7fde0eefc11d4530beed3cb109781361'
    / 'halo2/h2_maps_win64_dx11/01b_spacestation.map')
PREPARED_PIN = 'e2140fd3d5e27e46d693f82824e1d1e881f7bec30e1b76f7a17fceb2b130c8c2'
VEHICLE_TAGS = {
    'banshee': (0xfd3a1b02, r'objects\vehicles\banshee\banshee'),
    'warthog': (0xfdc91b91, r'objects\vehicles\warthog\warthog'),
}
PINS = {
    ENTRY: '962aee7c0aba8e5bb6306a8e230e214ef1851c74199200120d7cfe00f0ac9427',
    POLICY: 'ad523d1a0d698e4c1203e2e02b642d403ed93fe7c3e13bfbd82c87bfeb28f756',
}


def authored_inputs():
    assert digest(SOURCE_MAP) == group.MAPS['01b_spacestation']
    assert digest(PREPARED_MAP) == PREPARED_PIN
    source, prepared = Cache(SOURCE_MAP), MccCache(PREPARED_MAP)
    try:
        prepared_scenario, = [tag for tag in prepared.tags.values()
            if tag['group'] == 'scnr' and tag['offset'] is not None]
        _, scenario = source.tag(source.scenario, 'scnr')
        source_orders = source.block(scenario + 0x240, 0x7c)
        prepared_orders = prepared.block(prepared_scenario['offset'] + 0x240, 0x7c)
        assert len(source_orders) == len(prepared_orders) == 103
        assert source.string(source_orders[0], 32) == prepared.string(prepared_orders[0], 32) == '1st_hum_halla'
        assert not any(source.u32(at + 0x24) & 0x100 for at in source_orders)
        assert not any(prepared.u32(at + 0x24) & 0x100 for at in prepared_orders)
        result = {}
        for name, (datum, path) in VEHICLE_TAGS.items():
            original, at = source.tag(datum, 'vehi')
            current, = [tag for tag in prepared.tags.values()
                if tag['group'] == 'vehi' and tag['name'] == path and tag['offset'] is not None]
            assert original['name'] == path
            src_rows = source.block(at + 0x1c8, 0xb0)
            current_rows = prepared.block(current['offset'] + 0x1c8, 0xb0)
            flags = [source.u32(row) for row in src_rows]
            assert flags == [prepared.u32(row) for row in current_rows]
            result[name] = dict(datum=datum, prepared_datum=current['datum'], flags=flags, name=path,
                tag=source.data[at:at + 0x1d0], rows=b''.join(source.data[row:row + 0xb0] for row in src_rows))
        return result
    finally:
        source.close()
        prepared.close()


def reference(image, scratch):
    group.foundation.PINS.update(PINS)
    group.foundation.PINS.update(seated.PINS)
    vehicle.reference(image, scratch)
    link, assembly = scratch / 'link.ld', scratch / 'original.s'
    script = link.read_text().rstrip()[:-1]
    assert '0x105b000:' not in script
    script += ' .seat_tag_records 0x105b000:{*(.seat_tag_records)}'
    with assembly.open('a') as output:
        output.write('.section .seat_tag_records,"aw"\n.space 0x1000\n')
    link.write_text(script + '}\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', link, scratch / 'original.o', '-o', scratch / 'reference'])


def inputs(image, authored):
    base = next(row for row in seated.inputs(image) if row['name'] == 'unarmed_vehicle_detach')
    for index, (name, model, seat) in enumerate((
            ('warthog_passenger_policy', 'warthog', 1),
            ('banshee_second_seat_policy', 'banshee', 1),
            ('banshee_driver_required_action', 'banshee', 0),
            ('warthog_driver_required_action', 'warthog', 0))):
        profile = authored[model]
        banks = {bank['address']: bytearray.fromhex(bank['before']) for bank in base['banks']}
        body = banks[actor.UNIT]
        struct.pack_into('<H', body, 0x1fc, seat)
        struct.pack_into('<II', body, 0x250, 0x91820001, 0x01999999)
        struct.pack_into('<I', banks[vehicle.PARENT], 0, profile['datum'])
        tag = bytearray(profile['tag'])
        struct.pack_into('<I', tag, 0x1cc, SEATS)
        banks.update({DEFINITION: tag, SEATS: profile['rows'],
            squad.TAGS + (profile['datum'] & 0xffff) * 16: words(0x76656869, profile['datum'], DEFINITION, len(tag))})
        pointer = image.read(0x473d28 + 0x17 * 4, 4)
        assert pointer == words(0x473b34)
        methods = image.read(0x473b34, 16)
        assert methods == words(0xeb8f0, 0, 0, 0)
        banks.update({0x473d28 + 0x17 * 4: pointer, 0x473b34: methods})
        boundary = TYPE17 if profile['flags'][seat] & 0x8000 else UNLINK
        yield dict(base, id=index, name=name, model=model, seat=seat, seat_flags=profile['flags'][seat],
            boundary=boundary, banks=[dict(address=at, before=data.hex()) for at, data in sorted(banks.items())])


def comparisons(image, scratch, authored):
    rows = list(inputs(image, authored))
    starts = {
        'caller': tracking.capture(scratch, rows, 'original-vehicle-detach-hs-entry', lambda _: group.ENTRY),
        'detach': tracking.capture(scratch, rows, 'original-ece70-call', lambda _: ENTRY),
        'policy': tracking.capture(scratch, rows, 'original-d37f0-call', lambda _: POLICY),
    }
    ends = tracking.capture(scratch, rows, 'original-vehicle-policy-providers', lambda row: row['boundary'])
    returns = tracking.capture(scratch, [row for row in rows if row['boundary'] == UNLINK],
        'original-complete-authored-seat-policy', lambda _: POLICY_JOIN)
    output = []
    for row in rows:
        idx, boundary = row['id'], row['boundary']
        end = ends[idx]
        assert end['completed']
        detach = starts['detach'][idx]
        policy = starts['policy'][idx]
        assert seated.stack_words(detach, 2) == (0xed0b1, 0) and detach['boundary_gp'][0] == vehicle.UNIT
        assert seated.stack_words(policy, 3) == (POLICY_JOIN, 0, 0)
        assert policy['boundary_gp'][2] == row['seat'] and policy['boundary_gp'][0] == vehicle.PARENT_UNIT
        sites = set(end['executed_sites'])
        assert 0xecee0 not in sites and 0xd383f in sites
        body_bank = next(item for item in end['banks'] if item['address'] == actor.UNIT)
        body = bytes.fromhex(body_bank['after'])
        if boundary == UNLINK:
            assert {0xd3892, 0xecf14, 0xecf1f, 0xecf25, 0xecf2e} <= sites
            assert 0xd3889 not in sites and returns[idx]['completed']
            assert seated.stack_words(end, 1) == (0xecf33,) and end['boundary_gp'][3] == vehicle.UNIT
            assert struct.unpack_from('<II', body, 0x250) == (vehicle.PARENT_UNIT, row['tick'])
            assert struct.unpack_from('<H', body, 0x1fc)[0] == 0xffff
        else:
            assert {0xd3889, 0xe8e67} <= sites and 0xecf14 not in sites
            ret, parent, request = seated.stack_words(end, 3)
            assert (ret, parent) == (0xe8e69, vehicle.PARENT_UNIT)
            stack = next(bank for bank in end['banks'] if bank['address'] <= request <
                bank['address'] + len(bank['after']) // 2)
            assert struct.unpack_from('<8I', bytes.fromhex(stack['after']), request - stack['address']) == (0x17,) + (0,) * 7
            assert struct.unpack_from('<II', body, 0x250) == (0x91820001, 0x01999999)
            assert struct.unpack_from('<H', body, 0x1fc)[0] == row['seat']
        for scope in starts:
            first = starts[scope][idx]
            assert first['completed']
            stop = returns[idx] if boundary == UNLINK and scope == 'policy' else end
            before = {bank['address']: bank['after'] for bank in first['banks']}
            output.append(dict(name=f"{row['name']}_{scope}", scope=scope, start=abi(first), end=abi(stop),
                boundary=0 if stop is not end else boundary, stores=stop['writes'][len(first['writes']):],
                banks=[dict(bank, before=before[bank['address']]) for bank in stop['banks']]))
    return output


DRIVER = seated.DRIVER[:seated.DRIVER.index('int main(')] + r'''
#include "campaign/ai/native_campaign_ai_vehicle_detach_policy_abi_tu15.hpp"
namespace detach = halo2::native_campaign_ai_vehicle_detach_policy_abi_tu15;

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
        const auto expected = row.at("boundary").get<unsigned>();
        SourcePhysicsWorldRuntimeServices services;
        services.required_owner = [&](auto &owner, const auto &call, auto &abi, const auto &observer) {
            check(&owner == &memory && !call.tail, "actual vehicle policy provider frame");
            if (native_campaign_ai_squad_order_abi_tu15::try_run(owner, call, abi, *abi.floating_point, services, observer) ||
                actor_reset::try_run(owner, call, abi, *abi.floating_point, services, observer,
                    actor_reset::Scope::RequiredOwners) ||
                exit_action::try_run(owner, call, abi, *abi.floating_point, services, observer,
                    exit_action::Scope::RequiredSeatedOwner) ||
                seated::try_run(owner, call, abi, *abi.floating_point, services, observer, seated::Scope::ObserveNextOwner) ||
                detach::try_run_to_required_owner(owner, call, abi, *abi.floating_point, services, observer) ||
                detach::try_run_type17_prefix(owner, call, abi, *abi.floating_point, services, observer))
                return;
            check((call.target == 0xbbac0u && call.instruction == 0xecf2eu) ||
                (call.target == 0xeb8f0u && call.instruction == 0xe8e67u), "actual detach or type-17 boundary");
            throw Child{call.target};
        };
        try {
            if (row.at("scope") == "caller") {
                native_campaign_ai_group_orders_abi_tu15::run(memory, state, *state.floating_point, services, observe);
            } else if (row.at("scope") == "detach") {
                const SourcePhysicsContactRuntimeCall call{detach::call_site, detach::entry, false};
                check(detach::try_run_to_required_owner(memory, call, state, *state.floating_point, services, observe),
                    "qualified vehicle detach prefix declined");
            } else {
                const SourcePhysicsContactRuntimeCall call{detach::policy_site, detach::policy_entry, false};
                if (expected) {
                    check(!detach::try_run_policy(memory, call, state, *state.floating_point, services, observe),
                        "unqualified type-17 complete policy admission");
                    check(stores.empty(), "declined seat policy stores");
                    compare(state, row.at("start"));
                    for (const auto &bank : row.at("banks"))
                        check(memory.banks.at(bank.at("address")) == bytes(bank.at("before")), "declined seat policy bank");
                }
                const auto scope = expected ? detach::PolicyScope::SubmitRequiredAction : detach::PolicyScope::CompleteOnly;
                check(detach::try_run_policy(memory, call, state, *state.floating_point, services, observe, scope),
                    "qualified seat policy declined");
            }
        } catch (const Child &child) { boundary = child.target; }
        check(boundary == expected, "vehicle detach or seat policy boundary");
        compare(state, row.at("end"));
        const auto &want = row.at("stores");
        check(stores.size() == want.size(), "store count " + std::to_string(stores.size()) +
            " expected " + std::to_string(want.size()));
        for (std::size_t i = 0; i < stores.size(); ++i)
            check(equal(stores[i], decode(want[i])), "ordered store " + std::to_string(i) +
                " wanted " + want[i].dump() + " got PC " + std::to_string(stores[i].instruction));
        for (const auto &bank : row.at("banks"))
            check(memory.banks.at(bank.at("address")) == bytes(bank.at("after")), "retained bank");
    } catch (const std::exception &error) {
        throw std::runtime_error(row.at("name").get<std::string>() + ": " + error.what());
    }
    std::cout << rows.size() << " native Cairo vehicle detach policy comparisons passed\n";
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
    proof = (Path(__file__).resolve(), OBSERVER, Path(seated.__file__).resolve(), Path(vehicle.__file__).resolve(),
        Path(tracking.__file__).resolve(), Path(actor.__file__).resolve(), Path(squad.__file__).resolve(),
        Path(group.__file__).resolve(), Path(group.foundation.__file__).resolve(),
        Path(group.foundation.participants.__file__).resolve(), *child_sources,
        *(ROOT / f'include/halo2/{name}.hpp' for name in actor.SOURCES),
        *(ROOT / name for name in (HEADER, seated.HEADER, vehicle.HEADER, tracking.HEADER, actor.HEADER,
            'include/halo2/native_campaign_unit_action_support_tu15.hpp',
            'include/halo2/native_campaign_unit_animation_reset_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_squad_order_abi_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_group_orders_abi_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
            'src/gameplay/objects/native_tu15_wake_chain.hpp', 'src/gameplay/objects/native_tu15_wake_chain_systems.hpp',
            'src/physics/runtime/native_tu15_object_tick.hpp', 'src/physics/runtime/native_tu15_datum_delete_abi.hpp',
            'src/physics/runtime/physics_world_runtime_internal.hpp',
            'src/physics/runtime/physics_contact_runtime_internal.hpp', 'tools/audit_rendering.py',
            'tools/mcc_content.py', 'tools/validate_native_campaign_ai_save_timer_tu15.py',
            'tools/validate_native_campaign_save_pending_tu15.py')))
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    authored = authored_inputs()
    reference(image, scratch)
    rows = comparisons(image, scratch, authored)
    data, driver = scratch / 'vehicle-detach.json', scratch / 'vehicle-detach.cpp'
    data.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        exe = scratch / f'vehicle-detach-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, *child_sources, '-o', exe])
        results[label] = run([exe, data])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_owners={hex(key): value for key, value in PINS.items()},
        stock_cairo_sha256=group.MAPS['01b_spacestation'], prepared_cairo_sha256=PREPARED_PIN,
        stock_and_prepared_order_count=103, authored_order_exit_bit_count=0, controlled_order_flags='0x180',
        authenticated_seats={key: {field: value for field, value in model.items() if field not in ('tag', 'rows')}
            for key, model in authored.items()},
        original_call='0xed0ac -> 0xece70', complete_seat_policy_site='0xecf09 -> 0xd37f0 -> 0xecf0e',
        complete_returns=[row['name'] for row in rows if not row['boundary']],
        actual_handoffs={row['name']: ('0xecf2e -> 0xbbac0' if row['boundary'] == UNLINK else '0xe8e67 -> 0xeb8f0')
            for row in rows if row['boundary']}, ordered_stores=sum(len(row['stores']) for row in rows),
        source_hashes=pins, native_results=results, owned_scratch=str(scratch), retained_large_artifacts=[],
        world_source_edited=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
