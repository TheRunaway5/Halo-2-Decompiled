#!/usr/bin/env python3
"""Compare Cairo tracking cleanup and datum release against unchanged TU1.5."""

import argparse
import copy
import json
import os
import struct
from pathlib import Path

import validate_native_campaign_ai_actor_order_reset_abi_tu15 as actor
from validate_native_campaign_map_player_creation_tu15 import (
    NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, Xbe, abi, digest, physical, run, words,
)

group, squad = actor.group, actor.squad
ENTRY, JOIN, DATUM, BEHAVIOR, KIND_58 = 0x277930, 0x277c33, 0x16e8a0, 0x278310, 0x1b92b0
TABLE, POOL_GLOBAL, POOL, ROWS, BITMAP = 0x47b478, 0x52d87c, 0x1050000, 0x1050100, 0x1051400
PINS = {
    ENTRY: '198c802f14678ba46850d8f3a354fb2a565f3b4aaf6b1da48a7e3f36856491ad',
    0x1ea580: '566098cefb1ada989496f09e42e5700ef2f425d8d3e549a3eb8c68cdfa1bbdb0',
    0x200960: '0f6d4a7ff5d1f67b5cb1e8d413da49f0b93dfa85f108a58bf01997bcea62be8a',
    0x1bae40: 'dd7b478c1844fc26acb19f8b1b26349b2acf91ac005c21711d57cb79d0f8f36a',
    0x1c7fd0: '8448e01f3832db129437b736425b22630a23c37eb85f5e646a9958726657b05a',
    KIND_58: 'fa3ff2d0f2e828feb2575272bca1e53a6b937233fda0584b6a06ab91e580b532',
    DATUM: '23b798b8683109fa7356d9ad3286103f8a10c6b359d4913263b3565af7392996',
}
HEADER = 'src/campaign/ai/native_campaign_ai_actor_tracking_cleanup_abi_tu15.hpp'


def reference(image, scratch):
    group.foundation.PINS.update(PINS)
    actor.reference(image, scratch)
    link, assembly = scratch / 'link.ld', scratch / 'original.s'
    script = link.read_text().rstrip()[:-1]
    segments = (('.behavior_reset_table', 0x47b000, 0x1000), ('.behavior_descriptors_a', 0x48a000, 0x1000),
        ('.behavior_descriptors_b', 0x48b000, 0x1000), ('.tracking_storage', POOL, 0x2000))
    with assembly.open('a') as output:
        for section, address, size in segments:
            assert f'0x{address:x}:' not in script
            script += f' {section} 0x{address:x}:{{*({section})}}'
            output.write(f'.section {section},"aw"\n.space 0x{size:x}\n')
    link.write_text(script + '}\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', link, scratch / 'original.o', '-o', scratch / 'reference'])


def inputs(image):
    base = next(row for row in actor.inputs(image) if row['name'] == 'tracked_actor_retirement')
    fixtures = (
        ('retain_shared_datum', 2, False, 0, False, (), 2),
        ('retain_mode_four_unprotected', 3, False, 4, False, ((1, 0),), 2),
        ('retire_last_nonextending', 1, False, 4, True, ((5, 0), (10, 0x80000000)), 3),
        ('retire_last_and_shrink', 1, False, 5, True, ((5, 0x80000000), (10, 0), (1, 0)), 2),
        ('retire_last_debug_clear', 1, True, 6, True, ((10, 0x80000000), (5, 0x80000000)), 2),
        ('descriptor_callback_handoff', 1, False, 0, False, ((5, 0x80000000), (31, 0)), 2),
        ('kind_58_unprotected_retain', 2, False, 0, False, ((58, 0),), 2),
        ('kind_58_protected_final_release', 1, False, 4, True, ((58, 0x80000000),), 2),
        ('kind_58_mixed_callbacks', 2, False, 0, False, ((5, 0x80000000), (10, 0), (58, 0x80000000)), 2),
    )
    for serial, (name, refs, debug, mode, protected, behaviors, extent) in enumerate(fixtures):
        row = copy.deepcopy(base)
        banks = {item['address']: bytearray.fromhex(item['before']) for item in row['banks']}
        controlled = banks[squad.ACTORS]
        at = row['selected']
        tracking = 0x91a10001
        struct.pack_into('<I', controlled, at + 0x3f4, tracking)
        struct.pack_into('<h', controlled, at + 0x190, len(behaviors) - 1)
        struct.pack_into('<H', controlled, at + 0x4ac, mode)
        struct.pack_into('<H', controlled, at + 0x4ba, 0xa112 if protected else 0x2112)
        struct.pack_into('<H', controlled, at + 0x504, 0x4234)
        controlled[at + 0x50c] = 0x95
        struct.pack_into('<5H', controlled, at + 0x5ac, 0x3011, 0x1021, 0x9456, 0x0678, 0x9926)
        for key, flags in enumerate((0x80000000, 0, 0x80000000, 0)):
            struct.pack_into('<I', controlled, at + 0x402 + key * 6, 0x31715000 + key | flags)
        for position, (kind, flags) in enumerate(behaviors):
            slot = at + 0x90 + position * 0x40
            struct.pack_into('<H', controlled, slot, kind)
            key_offset = {5: 0x14, 10: 0xc, 58: 0x10}.get(kind, 0xc)
            struct.pack_into('<I', controlled, slot + key_offset, 0x37108004 | flags)
            descriptor_data = image.read(TABLE + kind * 4, 4)
            descriptor, = struct.unpack('<I', descriptor_data)
            assert descriptor
            callback = image.read(descriptor + 0x34, 4)
            assert struct.unpack('<I', callback)[0] == {1: 0, 5: 0x1bae40, 10: 0x1c7fd0, 31: BEHAVIOR, 58: KIND_58}[kind]
            banks[TABLE + kind * 4] = descriptor_data
            banks[descriptor] = image.read(descriptor, 4)
            banks[descriptor + 0x34] = callback
            if kind in (5, 10, 58):
                assert banks[descriptor] == struct.pack('<HH', kind, 2)
        pool = bytearray(0x4c)
        struct.pack_into('<II', pool, 0x20, 4, 0x484)
        pool[0x2a] = 8 if debug else 0
        struct.pack_into('<III', pool, 0x34, extent, extent, extent)
        struct.pack_into('<II', pool, 0x44, ROWS, BITMAP)
        records = bytearray((14 + lane) & 255 for lane in range(0x484 * 4))
        for index, salt in enumerate((0x9374, tracking >> 16, 0x92b4 if extent == 3 else 0, 0)):
            struct.pack_into('<H', records, index * 0x484, salt)
        struct.pack_into('<H', records, 0x484 + 0xa, refs)
        banks.update({POOL_GLOBAL: words(POOL), POOL: pool, ROWS: records, BITMAP: words((1 << extent) - 1)})
        boundary = BEHAVIOR if name == 'descriptor_callback_handoff' else 0
        yield dict(row, id=serial, name=name, refs=refs, debug=debug, mode=mode, protected=protected,
            kind_58=next(((index, bits) for index, (kind, bits) in enumerate(behaviors) if kind == 58), None),
            boundary=boundary, release=refs == 1 and not boundary, return_pc=boundary or group.RETURN,
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())])


def capture(scratch, rows, name, stop):
    return {row['id']: row for row in physical(scratch,
        [dict(row, return_pc=stop(row)) for row in copy.deepcopy(rows)], name)}


def comparisons(image, scratch):
    rows = list(inputs(image))
    release = [row for row in rows if row['release']]
    captured = {
        'caller': capture(scratch, rows, 'original-cairo-order', lambda _: group.ENTRY),
        'tracking': capture(scratch, rows, 'original-tracking-caller', lambda _: ENTRY),
        'datum': capture(scratch, release, 'original-tracking-final-release-tail', lambda _: DATUM),
    }
    group_ends = capture(scratch, rows, 'original-cairo-order-returns', lambda row: row['boundary'] or group.RETURN)
    tails = capture(scratch, rows, 'original-tracking-returns', lambda row: row['boundary'] or JOIN)
    kind_58_solo = [row for row in rows if row['kind_58'] is not None and row['kind_58'][0] == 0]
    kind_58_starts = capture(scratch, kind_58_solo, 'original-kind-58-callback-frames', lambda _: KIND_58)
    kind_58_ends = capture(scratch, kind_58_solo, 'original-kind-58-callback-returns', lambda _: 0x1ea654)
    results = []
    for row in rows:
        scope = ('caller', 'tracking', 'datum') if row['release'] else ('caller', 'tracking')
        full, tail = group_ends[row['id']], tails[row['id']]
        assert full['completed'] and tail['completed']
        sites = set(tail['executed_sites'])
        assert {0x277953, 0x1ea5a7, 0x1ea600} <= sites
        assert (0x20097b in sites) == (row['mode'] in (4, 5, 6) and row['protected'])
        assert (0x16e92d in sites) == row['release']
        assert (0x16e8d1 in sites) == row['debug']
        key = row['kind_58']
        assert (KIND_58 in sites) == (key is not None)
        assert (0x1b92c8 in sites) == (key is not None and key[1] != 0)
        if key is not None:
            original_actors = next(bank for bank in tail['banks'] if bank['address'] == squad.ACTORS)
            key_offset = row['selected'] + 0xa0 + key[0] * 0x40
            assert struct.unpack_from('<I', bytes.fromhex(original_actors['after']), key_offset)[0] == (
                0xffffffff if key[1] else 0x37108004)
        if row['boundary']:
            assert 0x1ea652 in sites and 0x27796b not in sites
            stack = next(bank for bank in tail['banks'] if bank['address'] == SP - 0x200)
            frame = tail['boundary_gp'][4] - stack['address']
            assert struct.unpack_from('<III', bytes.fromhex(stack['after']), frame) == (
                0x1ea654, row['head'], squad.ACTORS + row['selected'] + 0xd0)
        elif row['release']:
            source = captured['datum'][row['id']]
            assert source['completed'] and source['boundary_gp'][0] == 0x91a10001 and source['boundary_gp'][2] == POOL
            assert 0x277988 in set(source['executed_sites'])
        else:
            assert {0x277978, 0x277990} <= sites
        for kind in scope:
            start = captured[kind][row['id']]
            end = full if kind == 'caller' else tail
            assert start['completed']
            before = {bank['address']: bank['after'] for bank in start['banks']}
            results.append(dict(name=row['name'] + '_' + kind, kind=kind, start=abi(start), end=abi(end),
                boundary=row['boundary'], stores=end['writes'][len(start['writes']):],
                banks=[dict(bank, before=before[bank['address']]) for bank in end['banks']]))
        if row['id'] in kind_58_starts:
            start, end = kind_58_starts[row['id']], kind_58_ends[row['id']]
            assert start['completed'] and end['completed'] and 0x1ea652 in start['executed_sites']
            assert 0x1b92cb in end['executed_sites']
            assert end['boundary_gp'][4] == start['boundary_gp'][4] + 16
            before = {bank['address']: bank['after'] for bank in start['banks']}
            frame = start['boundary_gp'][4] - (SP - 0x200)
            callback_words = struct.unpack_from('<IIII', bytes.fromhex(before[SP - 0x200]), frame)
            assert callback_words[:3] == (0x1ea654, row['head'], squad.ACTORS + row['selected'] + 0x90)
            assert callback_words[3] & 0xff == 1
            results.append(dict(name=row['name'] + '_callback', kind='key', start=abi(start), end=abi(end),
                boundary=0, stores=end['writes'][len(start['writes']):],
                banks=[dict(bank, before=before[bank['address']]) for bank in end['banks']]))
    return results


DRIVER = actor.DRIVER[:actor.DRIVER.index('int main(')] + r'''
#include "campaign/ai/native_campaign_ai_actor_tracking_cleanup_abi_tu15.hpp"
namespace cleanup = halo2::native_campaign_ai_actor_tracking_cleanup_abi_tu15;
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
        const auto scope = has_boundary ? cleanup::Scope::RequiredBehaviorOwner : cleanup::Scope::CompleteOnly;
        SourcePhysicsWorldRuntimeServices services;
        services.required_owner = [&](auto &owner, const auto &call, auto &abi, const auto &observer) {
            check(&owner == &memory && !call.tail, "tracking provider frame");
            if (native_campaign_ai_squad_order_abi_tu15::try_run(owner, call, abi, *abi.floating_point, services, observer) ||
                cleanup::try_run_actor_reset(owner, call, abi, *abi.floating_point, services, observer))
                return;
            if (has_boundary && (actor_reset::try_run(owner, call, abi, *abi.floating_point, services, observer,
                    actor_reset::Scope::RequiredOwners) ||
                cleanup::try_run(owner, call, abi, *abi.floating_point, services, observer, scope)))
                return;
            check(call.instruction == 0x1ea652u && call.target == 0x278310u, "stock behavior reset call");
            throw Child{call.target};
        };
        const auto kind = row.at("kind").get<std::string>();
        try {
            if (kind == "caller") {
                native_campaign_ai_group_orders_abi_tu15::run(memory, state, *state.floating_point, services, observe);
            } else if (kind == "tracking") {
                const SourcePhysicsContactRuntimeCall call{cleanup::call_site, cleanup::entry, false};
                if (has_boundary) {
                    check(!cleanup::try_run(memory, call, state, *state.floating_point, services, observe),
                        "unverified callback production admission");
                    check(stores.empty(), "declined tracking writes");
                    compare(state, row.at("start"));
                    for (const auto &bank : row.at("banks"))
                        check(memory.banks.at(bank.at("address")) == bytes(bank.at("before")), "declined tracking bank");
                }
                check(cleanup::try_run(memory, call, state, *state.floating_point, services, observe, scope),
                    "qualified tracking owner declined");
            } else {
                cleanup::FpScope fp(*state.floating_point);
                cleanup::Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
                frame.load(state);
                if (kind == "key")
                    cleanup::reset_behavior_key(frame, 0x1b92b0u, 0x10u);
                else
                    native_datum_delete_detail::run_source_abi(frame);
                state = frame.save();
            }
        } catch (const Child &child) { boundary = child.target; }
        check(boundary == row.at("boundary"), "tracking boundary");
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
    std::cout << rows.size() << " native Cairo actor tracking comparisons passed\n";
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
    child_sources.append(ROOT / 'src/core/native_tu15_data_array_delete.cpp')
    proof = (Path(__file__).resolve(), OBSERVER, Path(actor.__file__).resolve(), Path(squad.__file__).resolve(),
        Path(group.__file__).resolve(), Path(group.foundation.__file__).resolve(),
        Path(group.foundation.participants.__file__).resolve(), *child_sources,
        *(ROOT / f'include/halo2/{name}.hpp' for name in actor.SOURCES),
        *(ROOT / name for name in (HEADER, actor.HEADER, 'src/campaign/ai/native_campaign_ai_squad_order_abi_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_group_orders_abi_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
            'src/campaign/ai/native_tu15_ai_prop_actor_iter_init.hpp',
            'src/campaign/ai/native_tu15_ai_prop_actor_iter_init_systems.hpp',
            'src/physics/runtime/physics_world_runtime_internal.hpp',
            'src/physics/runtime/physics_contact_runtime_internal.hpp',
            'src/physics/runtime/native_tu15_datum_delete_abi.hpp',
            'include/halo2/native_tu15_datum_delete_kernel.hpp',
            'tools/audit_rendering.py', 'tools/validate_native_campaign_ai_save_timer_tu15.py',
            'tools/validate_native_campaign_save_pending_tu15.py')))
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    reference(image, scratch)
    rows = comparisons(image, scratch)
    data, driver = scratch / 'tracking-cleanup.json', scratch / 'tracking-cleanup.cpp'
    data.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        exe = scratch / f'tracking-cleanup-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, *child_sources, '-o', exe])
        results[label] = run([exe, data])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_owners={hex(key): value for key, value in PINS.items()},
        stock_cairo_sha256=group.MAPS['01b_spacestation'], original_order=0, order_name='1st_hum_halla',
        original_call=hex(0x277c2e), original_owner=hex(ENTRY), original_return=hex(JOIN),
        original_final_release_tail='0x277988 -> 0x16e8a0',
        verified_kind_58={'descriptor': '0x48a6d8', 'descriptor_type': 2, 'key_offset': '0x10',
            'call': '0x1ea652 -> 0x1b92b0', 'return': '0x1ea654',
            'cases': [row['name'] for row in rows if row['name'].startswith('kind_58_')]},
        complete_returns=[row['name'] for row in rows if not row['boundary']],
        actual_handoffs={row['name']: hex(row['boundary']) for row in rows if row['boundary']},
        ordered_stores=sum(len(row['stores']) for row in rows), source_hashes=pins, native_results=results,
        owned_scratch=str(scratch), retained_large_artifacts=[], world_source_edited=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
