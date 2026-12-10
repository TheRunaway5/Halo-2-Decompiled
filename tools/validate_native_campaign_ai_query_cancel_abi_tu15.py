#!/usr/bin/env python3
"""Verify query cancellation at both the guarded reset and balanced caller."""

import argparse
import json
import os
import struct
from pathlib import Path

import validate_native_campaign_ai_actor_tracking_cleanup_abi_tu15 as tracking
from validate_native_campaign_map_player_creation_tu15 import (
    NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, Xbe, abi, digest, run, words,
)

ENTRY, GUARDED, BALANCED, ALTERNATE = 0x278310, 0x1ea652, 0x2782fc, 0x27859c
CANCELLATION = {27: 0x1bd8f0, 76: 0x1c2fd0}
QUERY_GLOBAL, POOL, ROWS, BITMAP = 0x50eefc, 0x1051800, 0x1051900, 0x1051d00
HEADER = 'src/campaign/ai/native_campaign_ai_query_cancel_abi_tu15.hpp'
PINS = {
    ENTRY: '87f827f7076d700f458c6b529dde26b852eaef162a2aea05430d07cdf56e3ee4',
    0x278b50: 'dce8414135d9836159d26a2655ce405ecef5e6f9a0c3cef129e8e97f7d74ff4c',
    0x2786d0: 'bf3adc1f328b1a6f41a68a96d63ba5a58be65ab4384d93796777518b92f29d0a',
    0x2781c0: '81ff0c91cd05e4f0911d02669448aea04602f8aeca59dc6470e7cdb2d6d1ef91',
    0x278460: '042ef82f22c0311ee739a7cc13a726a22e755457a1f46a3a6fc953a519367856',
}


def inputs(image):
    base = next(row for row in tracking.inputs(image) if row['name'] == 'descriptor_callback_handoff')
    fixtures = (
        ('guarded_retain_query_31', GUARDED, 31, 2, False, 'none'),
        ('guarded_free_query_73', GUARDED, 73, 1, False, 'match'),
        ('guarded_free_query_79', GUARDED, 79, 1, True, 'salt_miss'),
        ('balanced_retain_query_71', BALANCED, 71, 3, False, 'none'),
        ('balanced_free_query_71', BALANCED, 71, 1, False, 'slot_miss'),
        ('balanced_cancellation_provider_27', ALTERNATE, 27, 1, False, 'none'),
        ('balanced_cancellation_provider_76', BALANCED, 76, 1, False, 'none'),
    )
    for serial, (name, site, kind, count, debug, member_state) in enumerate(fixtures):
        row = dict(base, id=serial, name=name, gp=base['gp'].copy())
        banks = {item['address']: bytearray.fromhex(item['before']) for item in row['banks']}
        actors = banks[tracking.squad.ACTORS]
        actor_pool = banks[tracking.squad.ACTOR_POOL]
        struct.pack_into('<I', actor_pool, 0x24, 0x888)
        struct.pack_into('<I', actor_pool, 0x38, 2)
        if site == GUARDED:
            # 1EA654 is also the no-callback loop join. Make the queried
            # behavior the sole slot so the captured join is its own return.
            struct.pack_into('<h', actors, row['selected'] + 0x190, 0)
        behavior = tracking.squad.ACTORS + row['selected'] + (0x90 if site == GUARDED else 0xd0)
        slot = behavior - tracking.squad.ACTORS
        query = 0x91c10001
        struct.pack_into('<H', actors, slot, kind)
        struct.pack_into('<I', actors, slot + 0x10, query)
        struct.pack_into('<H', actors, slot + 0x18, 2)
        actor_slot = 0x888 + 0x194
        for index in range(4):
            struct.pack_into('<HHI', actors, actor_slot + index * 12, 0xffff, 0xffff, 0xffffffff)
        if member_state == 'match':
            struct.pack_into('<HHI', actors, actor_slot + 36, 2, 3, query)
        elif member_state == 'slot_miss':
            struct.pack_into('<HHI', actors, actor_slot + 36, 2, 3, 0x911a0000)
        descriptor_data = image.read(tracking.TABLE + kind * 4, 4)
        descriptor, = struct.unpack('<I', descriptor_data)
        descriptor_kind = {GUARDED: 0, BALANCED: 2, ALTERNATE: 1}[site]
        assert struct.unpack('<HH', image.read(descriptor, 4)) == (kind, descriptor_kind)
        callback = image.read(descriptor + 0x50, 4)
        assert callback == words(CANCELLATION.get(kind, 0))
        banks.update({tracking.TABLE + kind * 4: descriptor_data,
            descriptor + 0x34: image.read(descriptor + 0x34, 4), descriptor + 0x50: callback})
        if site == GUARDED:
            assert image.read(descriptor + 0x34, 4) == words(ENTRY)
        else:
            update = 0x2781c0 if site == BALANCED else 0x278460
            assert image.read(descriptor + 0x18, 8) == words(update, ENTRY)
            banks[descriptor + 2] = image.read(descriptor + 2, 2)
            banks[descriptor + 0x18] = image.read(descriptor + 0x18, 8)

        pool = bytearray(0x4c)
        struct.pack_into('<II', pool, 0x20, 3, 0xbc)
        pool[0x2a] = 8 if debug else 0
        struct.pack_into('<III', pool, 0x34, 2, 2, 2)
        struct.pack_into('<II', pool, 0x44, ROWS, BITMAP)
        records = bytearray((0x42 + lane) & 255 for lane in range(3 * 0xbc))
        struct.pack_into('<H', records, 0, 0x9274)
        struct.pack_into('<H', records, 0xbc, query >> 16)
        for member in range(10):
            struct.pack_into('<IH', records, 0xbc + member * 12 + 4, 0xffffffff, 0)
        struct.pack_into('<IH', records, 0xbc + 2 * 12 + 4, row['head'], 3)
        if member_state != 'none':
            other = 0x81820001 if member_state == 'salt_miss' else 0x91820001
            struct.pack_into('<IH', records, 0xbc + 3 * 12 + 4, other, 0)
        struct.pack_into('<H', records, 0xbc + 0x7c, count)
        banks.update({QUERY_GLOBAL: words(POOL), POOL: pool, ROWS: records, BITMAP: words(3)})
        join = 0x1ea654 if site == GUARDED else site + 5
        if site != GUARDED:
            row['entry'] = site - 6
            row['gameplay_entry'] = ENTRY
            row['gp'][7] = behavior
            at = row['gp'][4] + 0x30 - (SP - 0x200)
            struct.pack_into('<I', banks[SP - 0x200], at, row['head'])
        yield dict(row, site=site, join=join, count=count, debug=debug, kind=kind, member_state=member_state,
            boundary=CANCELLATION.get(kind, 0), behavior=behavior, query=query,
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())])


def stack_words(case, count):
    stack = next(bank for bank in case['banks'] if bank['address'] == SP - 0x200)
    offset = case['boundary_gp'][4] - stack['address']
    return struct.unpack_from('<' + 'I' * count, bytes.fromhex(stack['after']), offset)


def comparisons(image, scratch):
    rows = list(inputs(image))
    starts = tracking.capture(scratch, rows, 'genuine-query-cancel-calls', lambda _: ENTRY)
    ends = tracking.capture(scratch, rows, 'genuine-query-cancel-returns', lambda row: row['boundary'] or row['join'])
    guarded = [row for row in rows if row['site'] == GUARDED]
    original_epilogues = tracking.capture(scratch, guarded, 'original-guarded-reset-before-ret', lambda _: 0x1ea661)
    output, limitations = [], {}
    for row in rows:
        start, end = starts[row['id']], ends[row['id']]
        assert start['completed'] and end['completed']
        assert stack_words(start, 3) == (row['join'], row['head'], row['behavior'])
        sites = set(end['executed_sites'])
        if row['boundary']:
            query_row = ROWS + (row['query'] & 0xffff) * 0xbc
            assert 0x278348 in sites
            assert stack_words(end, 4) == (0x27834a, row['head'], row['behavior'], query_row)
            assert 0x278b74 not in sites
        else:
            assert 0x278350 in sites and 0x278b74 in sites, (row['name'],
                hex(row['join']), hex(end['return_pc']), start['boundary_gp'], end['boundary_gp'],
                [hex(pc) for pc in sorted(sites) if 0x1ea580 <= pc <= 0x1ea661 or
                    0x278300 <= pc <= 0x278c50], end.get('fault'), end.get('boundary'))
            assert end['boundary_gp'][4] == start['boundary_gp'][4] + 12
            assert (0x16e92d in sites) == (row['count'] == 1)
            assert (0x16e8d1 in sites) == row['debug']
            assert (0x278c11 in sites) == (row['member_state'] == 'match')
        if row['site'] == GUARDED:
            selector, = stack_words(end, 1)
            assert selector & 0xff == 1
            before_ret = original_epilogues[row['id']]
            assert before_ret['completed'] and 0x1ea65e in before_ret['executed_sites']
            ret, = stack_words(before_ret, 1)
            assert ret == row['head'] and ret != 0x277958
            limitations[row['name']] = dict(descriptor_kind=row['kind'], selector=hex(selector),
                real_outer_return_word=hex(ret), expected_1ea580_join='0x277958')
        before = {bank['address']: bank['after'] for bank in start['banks']}
        output.append(dict(name=row['name'], site=row['site'], start=abi(start), end=abi(end),
            boundary=row['boundary'], stores=end['writes'][len(start['writes']):],
            banks=[dict(bank, before=before[bank['address']]) for bank in end['banks']]))
    return output, limitations


DRIVER = tracking.DRIVER[:tracking.DRIVER.index('int main(')] + r'''
#include "campaign/ai/native_campaign_ai_query_cancel_abi_tu15.hpp"
namespace cancel = halo2::native_campaign_ai_query_cancel_abi_tu15;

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
        services.required_owner = [&](auto &owner, const auto &call, auto &, const auto &) {
            check(&owner == &memory && !call.tail && (call.target == 0x1bd8f0u || call.target == 0x1c2fd0u) &&
                call.instruction == 0x278348u, "actual cancellation callback");
            throw Child{call.target};
        };
        const auto site = row.at("site").get<unsigned>();
        const SourcePhysicsContactRuntimeCall call{site, cancel::entry, false};
        const bool guarded = site == cancel::reset_site;
        const bool has_boundary = row.at("boundary").get<unsigned>() != 0;
        if (guarded || has_boundary) {
            check(!cancel::try_run(memory, call, state, *state.floating_point, services, observe),
                "bounded production admission");
            check(stores.empty(), "declined query cancellation stores");
            compare(state, row.at("start"));
            for (const auto &bank : row.at("banks"))
                check(memory.banks.at(bank.at("address")) == bytes(bank.at("before")), "declined cancellation bank");
        }
        const auto scope = guarded ? cancel::Scope::ObserveResetBoundary :
            has_boundary ? cancel::Scope::RequiredCancellation : cancel::Scope::CompleteOnly;
        try {
            check(cancel::try_run(memory, call, state, *state.floating_point, services, observe, scope),
                "qualified query cancellation declined");
        } catch (const Child &child) { boundary = child.target; }
        check(boundary == row.at("boundary"), "cancellation boundary");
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
    std::cout << rows.size() << " native Cairo query cancellation comparisons passed\n";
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
    child_sources = (ROOT / 'src/campaign/ai/native_campaign_ai_query_scheduler_tu15.cpp',
        ROOT / 'src/core/native_tu15_data_array_delete.cpp')
    proof = (Path(__file__).resolve(), OBSERVER, Path(tracking.__file__).resolve(),
        Path(tracking.actor.__file__).resolve(), Path(tracking.squad.__file__).resolve(),
        Path(tracking.group.__file__).resolve(), Path(tracking.group.foundation.__file__).resolve(), *child_sources,
        *(ROOT / name for name in (HEADER, 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_group_orders_abi_tu15.hpp',
            'src/physics/runtime/physics_world_runtime_internal.hpp',
            'src/physics/runtime/physics_contact_runtime_internal.hpp',
            'src/physics/runtime/native_tu15_datum_delete_abi.hpp',
            'include/halo2/native_tu15_datum_delete_kernel.hpp',
            'include/halo2/native_campaign_ai_query_scheduler_tu15.hpp',
            'tools/audit_rendering.py', 'tools/validate_native_campaign_ai_save_timer_tu15.py',
            'tools/validate_native_campaign_save_pending_tu15.py')))
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    tracking.group.foundation.PINS.update(PINS)
    tracking.reference(image, scratch)
    rows, limitations = comparisons(image, scratch)
    data, driver = scratch / 'query-cancel.json', scratch / 'query-cancel.cpp'
    data.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        exe = scratch / f'query-cancel-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, *child_sources, '-o', exe])
        results[label] = run([exe, data])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_owners={hex(key): value for key, value in PINS.items()},
        stock_cairo_sha256=tracking.group.MAPS['01b_spacestation'],
        complete_callback_returns=[row['name'] for row in rows if not row['boundary']],
        exact_cancellation_handoffs={row['name']: hex(row['boundary']) for row in rows if row['boundary']},
        guarded_caller_unbalanced_original_frames=limitations, ordered_stores=sum(len(row['stores']) for row in rows),
        source_hashes=pins, native_results=results, owned_scratch=str(scratch), retained_large_artifacts=[],
        world_source_edited=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
