#!/usr/bin/env python3
"""Verify the actual seated-biped animation refusal and enclosing Cairo return."""

import argparse
import json
import os
import struct
from pathlib import Path

import validate_native_campaign_ai_seated_weapon_reset_abi_tu15 as seated
from validate_native_campaign_map_player_creation_tu15 import (
    NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, Xbe, abi, digest, run, words,
)

vehicle, tracking, actor, group, squad = seated.vehicle, seated.tracking, seated.actor, seated.group, seated.squad
ANIMATION, ANIMATION_JOIN, MANAGER, MANAGER_JOIN = 0x111b10, 0xed0d4, 0x1d5320, 0x111bce
MANAGER_OFFSET, GRAPH, GRAPH_ID = 0x580, 0x1051700, 0x9d240004
HEADER = 'src/campaign/ai/native_campaign_ai_seated_animation_abi_tu15.hpp'
PINS = {
    ANIMATION: '4dd61a417fe2669cc331a66b559ad4045ab0c7283567c2423dcfb17eff3ea03f',
    MANAGER: '84867ebbde5f9fea330822a4df54c2fb2d66d16c4c9cb1144c29a8c24ddb5c84',
    0x1d46a0: 'ad327d8e085b65873626c6200b48d163c4e7d4e229052ba095573a281388d715',
    0x1d45a0: '3c3e96f67000f2a80b1f0627bbf66ca114f2d98954b404e72b30b74f8a7b04c3',
    0x1e3420: '279a3be9f634e9b7caa2312ba20e3ffc4f12bd5ce89930467ba63722c357c842',
    0x1e33d0: '7aba570e8b8708bcabfa0b01370cae4bde1906e81e07501515f02c0c599172d5',
    0x2a0100: '811ba672e04b18c8a8856ae5f03d4a953750bf2bb1beae7fc4d73f12db6afc5a',
    0x1e5810: 'a4d4dea77362f06a9e401c06953ec0fd42b11e88dbef4b62c512d03ccf92ebe5',
    0x1e3150: '8e214e69474958f83bb59e71f7a763b48fb58b284351b03f75c8a03e7615bb22',
}


def inputs():
    bases = {row['name']: row for row in seated.inputs(Xbe(NEW_DEFAULT))}
    fixtures = (
        ('npc_empty_modes', 'unarmed_biped_animation', 0xffffffff, 0, 0xa5),
        ('npc_same_name_empty_modes', 'unarmed_biped_animation', 0x0400004a, 0, 0x7f),
        ('local_empty_modes', 'unarmed_local_type13_history', 0xffffffff, 0, 0x91),
        ('local_cutscene_empty_modes', 'unarmed_local_type13_history', 0x0400004a, 1, 0xfe),
    )
    for index, (name, profile, current, cutscene, flags) in enumerate(fixtures):
        row = bases[profile]
        banks = {bank['address']: bytearray.fromhex(bank['before']) for bank in row['banks']}
        obj = banks[actor.UNIT]
        obj.extend(bytes(0x640 - len(obj)))
        struct.pack_into('<h', obj, 0x12a, MANAGER_OFFSET)
        for offset in (0, 0x20, 0x40, 0x70, 0x74, 0x78, 0x7c):
            struct.pack_into('<I', obj, MANAGER_OFFSET + offset, 0xffffffff)
        struct.pack_into('<I', obj, MANAGER_OFFSET + 0x68, GRAPH_ID)
        struct.pack_into('<I', obj, MANAGER_OFFSET + 0x7c, current)
        obj[MANAGER_OFFSET + 0x6e] = flags
        banks.update({squad.TAGS + 4 * 16: words(0x6a6d6164, GRAPH_ID, GRAPH, 0xc0),
            GRAPH: bytes(0xc0), 0x51daf8: bytes([cutscene]),
            SP - 0x600: bytes((17 + lane * 43) & 255 for lane in range(0x400))})
        yield dict(row, id=index, name=name, manager_flags=flags, current=current, cutscene=cutscene,
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())])


def reference(image, scratch):
    group.foundation.PINS.update(PINS)
    group.foundation.PINS.update(seated.PINS)
    vehicle.reference(image, scratch)
    link, assembly = scratch / 'link.ld', scratch / 'original.s'
    script = link.read_text().rstrip()[:-1]
    if '0x51d000:' not in script:
        script += ' .animation_cutscene 0x51daf8:{*(.animation_cutscene)}'
        with assembly.open('a') as output:
            output.write('.section .animation_cutscene,"aw"\n.space 1\n')
    link.write_text(script + '}\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', link, scratch / 'original.o', '-o', scratch / 'reference'])


def original_comparisons(image, scratch):
    rows = list(inputs())
    starts = {
        'manager': tracking.capture(scratch, rows, 'original-animation-manager-request', lambda _: MANAGER),
        'animation': tracking.capture(scratch, rows, 'original-seated-animation-request', lambda _: ANIMATION),
        'action': tracking.capture(scratch, rows, 'original-actor-action-request', lambda _: vehicle.ENTRY),
        'caller': tracking.capture(scratch, rows, 'original-hs-order-request', lambda _: group.ENTRY),
    }
    ends = {
        'manager': tracking.capture(scratch, rows, 'original-animation-manager-refusal', lambda _: MANAGER_JOIN),
        'animation': tracking.capture(scratch, rows, 'original-seated-animation-refusal', lambda _: ANIMATION_JOIN),
        'action': tracking.capture(scratch, rows, 'original-actor-action-complete', lambda _: vehicle.JOIN),
        'caller': tracking.capture(scratch, rows, 'original-hs-order-complete', lambda _: group.RETURN),
    }
    outputs = []
    for i, row in enumerate(rows):
        actual = ends['caller'][i]
        sites = set(actual['executed_sites'])
        assert {seated.ENTRY, 0xed0cf, ANIMATION, 0x111bc9, MANAGER, 0x1d53ac, 0x1d46a0, 0x1e3420,
            0x111c94, 0xed0d6, 0xed100, 0xe8e4a} <= sites
        assert sites.isdisjoint((0xed0ac, 0xed0dc, 0xed0e3, 0xed0f4, 0xed1d3))
        assert ends['manager'][i]['boundary_gp'][0] & 255 == 0
        assert ends['animation'][i]['boundary_gp'][0] & 255 == 0
        manager = starts['manager'][i]
        assert manager['boundary_gp'][1] == actor.UNIT + MANAGER_OFFSET and manager['boundary_gp'][0] == 0x0400004a
        assert seated.stack_words(manager, 6) == (MANAGER_JOIN, 0x7000101, 0x7000101, 0x7000101,
            2 | (0x20 if row['current'] != 0xffffffff else 0) |
            (0x200 if row['local'] == 1 and not row['cutscene'] else 0), 0x3f)
        assert seated.stack_words(starts['animation'][i], 8) == (ANIMATION_JOIN, vehicle.UNIT,
            0x7000101, 0x7000101, 0x7000101, 0x0400004a, 0, 0)
        bank = next(item for item in actual['banks'] if item['address'] == actor.UNIT)
        assert bytes.fromhex(bank['after'])[MANAGER_OFFSET + 0x6e] == row['manager_flags'] & 0xfe
        for kind in starts:
            first, end = starts[kind][i], ends[kind][i]
            assert first['completed'] and end['completed']
            before = {bank['address']: bank['after'] for bank in first['banks']}
            outputs.append(dict(name=f"{row['name']}_{kind}", kind=kind, start=abi(first), end=abi(end), graph=GRAPH,
                stores=end['writes'][len(first['writes']):],
                banks=[dict(bank, before=before[bank['address']]) for bank in end['banks']]))
    return outputs


DRIVER = seated.DRIVER[:seated.DRIVER.index('int main(')].replace('"pending save extent"',
    '"seated animation bank at " + std::to_string(at) + " width " + std::to_string(count)') + r'''
#include "campaign/ai/native_campaign_ai_seated_animation_abi_tu15.hpp"
namespace animation = halo2::native_campaign_ai_seated_animation_abi_tu15;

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
        services.required_owner = [&](auto &owner, const auto &call, auto &abi, const auto &observer) {
            check(&owner == &memory && !call.tail, "seated animation provider frame");
            if (native_campaign_ai_squad_order_abi_tu15::try_run(
                    owner, call, abi, *abi.floating_point, services, observer) ||
                animation::try_run_actor_reset(owner, call, abi, *abi.floating_point, services, observer))
                return;
            throw std::runtime_error("unqualified required owner " + std::to_string(call.target));
        };
        const auto kind = row.at("kind").get<std::string>();
        if (kind == "caller") {
            native_campaign_ai_group_orders_abi_tu15::run(memory, state, *state.floating_point, services, observe);
        } else if (kind == "action") {
            const SourcePhysicsContactRuntimeCall call{exit_action::call_site, exit_action::entry, false};
            check(!exit_action::try_run(memory, call, state, *state.floating_point, services, observe),
                "legacy seated action admission");
            auto &modes = memory.banks.at(row.at("graph").get<unsigned>()).at(0x34);
            modes = std::byte{1};
            check(!animation::try_run_vehicle_exit(memory, call, state, *state.floating_point, services, observe),
                "populated mode guard");
            modes = std::byte{0};
            check(stores.empty(), "declined seated animation stores");
            compare(state, row.at("start"));
            for (const auto &bank : row.at("banks"))
                check(memory.banks.at(bank.at("address")) == bytes(bank.at("before")), "declined animation bank");
            check(animation::try_run_vehicle_exit(memory, call, state, *state.floating_point, services, observe),
                "qualified seated type-1D action declined");
        } else if (kind == "animation") {
            const SourcePhysicsContactRuntimeCall call{animation::call_site, animation::entry, false};
            check(animation::try_run(memory, call, state, *state.floating_point, services, observe),
                "qualified seated animation declined");
        } else {
            animation::FpScope controls(*state.floating_point);
            animation::Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
            frame.load(state);
            animation::manager_animation_request(frame);
            state = frame.save();
        }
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
    std::cout << rows.size() << " native Cairo seated animation return comparisons passed\n";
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
        ROOT / 'src/campaign/ai/native_campaign_unit_animation_reset_tu15.cpp',
        ROOT / 'src/gameplay/weapons/source_weapon_animation_query_symbols_tu15.cpp'))
    proof = (Path(__file__).resolve(), OBSERVER, Path(seated.__file__).resolve(), Path(vehicle.__file__).resolve(),
        Path(tracking.__file__).resolve(), Path(actor.__file__).resolve(), Path(squad.__file__).resolve(),
        Path(group.__file__).resolve(), Path(group.foundation.__file__).resolve(),
        Path(group.foundation.participants.__file__).resolve(), *child_sources,
        *(ROOT / f'include/halo2/{name}.hpp' for name in actor.SOURCES),
        *(ROOT / name for name in (HEADER, seated.HEADER, vehicle.HEADER, tracking.HEADER, actor.HEADER,
            'include/halo2/native_campaign_unit_action_support_tu15.hpp',
            'include/halo2/native_campaign_unit_animation_reset_tu15.hpp',
            'include/halo2/source_weapon_animation_query_symbols_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_squad_order_abi_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_group_orders_abi_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
            'src/gameplay/units/native_tu15_animation_change.hpp', 'src/gameplay/units/native_tu15_animation_change_systems.hpp',
            'src/gameplay/units/native_tu15_animation_wildcard.hpp', 'src/gameplay/units/native_tu15_animation_wildcard_systems.hpp',
            'src/gameplay/animation/native_tu15_animation_mode_resolve.hpp',
            'src/gameplay/animation/native_tu15_animation_mode_resolve_systems.hpp',
            'src/gameplay/animation/native_tu15_animation_names.hpp', 'src/gameplay/animation/native_tu15_animation_names_systems.hpp',
            'src/gameplay/weapons/native_tu15_weapon_animation_selection.hpp',
            'src/gameplay/weapons/native_tu15_weapon_animation_selection_sites.inc',
            'src/physics/runtime/native_tu15_record_search.hpp', 'src/physics/runtime/native_tu15_object_tick.hpp',
            'src/physics/runtime/physics_world_runtime_internal.hpp', 'src/physics/runtime/physics_contact_runtime_internal.hpp')))
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    reference(image, scratch)
    rows = original_comparisons(image, scratch)
    data, driver = scratch / 'seated-animation.json', scratch / 'seated-animation.cpp'
    data.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        exe = scratch / f'seated-animation-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, *child_sources, '-o', exe])
        results[label] = run([exe, data])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_owners={hex(key): value for key, value in PINS.items()},
        stock_cairo_sha256=group.MAPS['01b_spacestation'], controlled_order_flags='0x180',
        original_call='0xed0cf', original_owner=hex(ANIMATION), original_return=hex(ANIMATION_JOIN),
        animation_name='0x0400004a', manager_state='tag-backed empty-mode graph, no current channel',
        complete_returns=[row['name'] for row in rows],
        ordered_stores=sum(len(row['stores']) for row in rows), source_hashes=pins, native_results=results,
        owned_scratch=str(scratch), retained_large_artifacts=[], world_source_edited=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
