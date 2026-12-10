#!/usr/bin/env python3
"""Compare pre-save player healing and its accepted mode-3 call on physical TU1.5."""
import argparse
import copy
import json
import os
import struct
from pathlib import Path

from generate_physics_live_support_tu15 import complete_body
from validate_native_campaign_ai_save_actor_tu15 import (
    ACTOR_UNIT_BODY, OBJECT_HEADERS, OBJECT_POOL, PLAYER_BODY, WEAPON_BODY,
)
from validate_native_campaign_ai_save_timer_tu15 import (
    ROOT, Xbe, _Code, NEW_DEFAULT, NEW_PIN, OBSERVER, STOP, digest, physical, run,
)
from validate_native_campaign_save_player_unit_tu15 import PLAYER_ARRAY, PLAYER_BITS, PLAYER_ROWS, STRIDE
from validate_native_campaign_save_timestamp_tu15 import OWNER_PINS, cases as timestamp_cases, reference

CHECK, CALL, RETURN = 0x22CCD0, 0x22CB38, 0x22CB3D
HEALTH, CLEAR = 0x22CDA2, 0x22CDAA
ONE = 0x46A0D0
NONE = 0xffffffff
BODY = (PLAYER_BODY, ACTOR_UNIT_BODY, WEAPON_BODY)
DATUMS = (0xD42A0001, 0x823C0002, 0x23A50003)


def cases():
    seed = timestamp_cases()[0]
    rows = []

    def add(label, direct, expected, *, slots=None, headers=None, health=(0x3e800000, 0, 0),
        clearing=(0x8f71, 0xcdab, 0x92ac), player_limit=None, object_limit=4, zero_rows=False, mxcsr=0):
        if slots is None:
            slots = {0: DATUMS[0]}
        if headers is None:
            headers = [(0xd42a, 0, BODY[0]), (0x823c, 1, BODY[1]), (0x23a5, 0x21, BODY[2])]
        row = copy.deepcopy(seed)
        number = len(rows)
        top = row['gp'][4]
        banks = {bank['address']: bytearray.fromhex(bank['before']) for bank in row['banks']}
        struct.pack_into('<I', banks[top - 768], 768, RETURN if direct else STOP)

        def word(address, offset, value):
            struct.pack_into('<I', banks[address], offset, value & NONE)

        word(PLAYER_ARRAY, 0x38, max(slots, default=-1) + 1 if player_limit is None else player_limit)
        word(PLAYER_ARRAY, 0x44, 0 if zero_rows else PLAYER_ROWS)
        struct.pack_into('<Q', banks[PLAYER_BITS], 0, sum(1 << i for i in slots))
        for i in range(40):
            word(PLAYER_ROWS, i * STRIDE + 0x2c, slots.get(i, NONE))
        word(OBJECT_POOL, 0x38, object_limit)
        banks[OBJECT_HEADERS][:] = bytes(len(banks[OBJECT_HEADERS]))
        for i, (salt, kind, address) in enumerate(headers, 1):
            struct.pack_into('<HBBII', banks[OBJECT_HEADERS], i * 12, salt, 1, kind, 0x498d4cef, address)
        for i, (address, bits, clear) in enumerate(zip(BODY, health, clearing)):
            word(address, 0xec, bits)
            struct.pack_into('<HHH', banks[address], 0x104, 0x7520 + i, clear, 0x9ea0 + i)
        rounding = number % 4
        row.update(id=number, name=('direct_' if direct else 'caller_') + label, entry=CHECK if direct else 0x22CA50,
            gameplay_entry=CHECK, return_pc=RETURN, expected=expected,
            before_fp=[0x027f | rounding << 10, (number % 8) << 11, 0x1f80 | rounding << 13 | mxcsr],
            live_x87=[struct.pack('<QH', 0x8000000000000000 + (lane << 58), 0x3fff + lane).hex()
                      for lane in range(number % 4)],
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())])
        rows.append(row)

    profiles = (
        ('empty_players', [], dict(slots={})),
        ('negative_player_horizon', [], dict(player_limit=-1)),
        ('occupied_horizon_without_players', [], dict(slots={}, player_limit=35)),
        ('missing_unit', [], dict(slots={1: NONE})),
        ('null_row', [], dict(zero_rows=True)),
        ('stale_full_salt', [], dict(slots={0: 0x942A0001})),
        ('zero_slot_salt', [], dict(headers=[(0, 1, BODY[0])])),
        ('object_beyond_horizon', [], dict(object_limit=1)),
        ('negative_object_horizon', [], dict(object_limit=-1)),
        ('kind_rejects', [], dict(headers=[(0xd42a, 2, BODY[0])])),
        ('zero_body', [], dict(headers=[(0xd42a, 1, 0)])),
        ('biped_heals', [BODY[0]], dict()),
        ('vehicle_heals', [BODY[1]], dict(slots={0: DATUMS[1]})),
        ('masked_type_heals', [BODY[2]], dict(slots={0: DATUMS[2]})),
        ('health_at_one', [], dict(health=(0x3f800000, 0, 0))),
        ('health_above_one', [], dict(health=(0x3f800001, 0, 0))),
        ('negative_zero', [BODY[0]], dict(health=(0x80000000, 0, 0))),
        ('minus_infinity', [BODY[0]], dict(health=(0xff800000, 0, 0))),
        ('positive_infinity', [], dict(health=(0x7f800000, 0, 0))),
        ('quiet_nan', [], dict(health=(0x7fc523b0, 0, 0))),
        ('signaling_nan', [], dict(health=(0x7fa51311, 0, 0))),
        ('subnormal', [BODY[0]], dict(health=(5, 0, 0))),
        ('subnormal_daz', [BODY[0]], dict(health=(5, 0, 0), mxcsr=0x40)),
        ('same_value_two_byte_clear', [BODY[0]], dict(clearing=(0, 0, 0))),
        ('retained_slots_in_bitmap_order', [BODY[1], BODY[2]],
            dict(slots={1: NONE, 5: 0x841A0001, 31: DATUMS[1], 33: DATUMS[2]})),
        ('duplicate_player_unit_heals_once', [BODY[0]], dict(slots={3: DATUMS[0], 34: DATUMS[0]})),
        ('nan_then_later_healthy', [BODY[2]], dict(slots={0: DATUMS[0], 1: DATUMS[2]}, health=(0x7fc523b0, 0, 0))),
    )
    for direct in (True, False):
        for label, expected, options in profiles:
            add(label, direct, expected, **options)
    return rows


CPP = r'''
#include "halo2/native_campaign_save_player_heal_tu15.hpp"
#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>

using namespace halo2;
using Json = nlohmann::json;

void expect(bool value, const std::string &reason) {
    if (!value)
        throw std::runtime_error(reason);
}

std::vector<std::byte> bytes(const std::string &hex) {
    std::vector<std::byte> result;
    for (std::size_t i = 0; i < hex.size(); i += 2)
        result.emplace_back(std::byte(std::stoul(hex.substr(i, 2), nullptr, 16)));
    return result;
}

class Memory final : public SourcePhysicsContactMemory {
    std::uint32_t owner(std::uint32_t address, std::size_t size) const {
        auto row = banks.upper_bound(address);
        expect(row != banks.begin(), "Missing save heal bank");
        --row;
        expect(std::uint64_t(address - row->first) + size <= row->second.size(), "Save heal overran bank");
        return row->first;
    }
public:
    std::map<std::uint32_t, std::vector<std::byte>> banks;

    void read(std::uint32_t address, std::span<std::byte> out) const override {
        const auto start = owner(address, out.size());
        std::copy_n(banks.at(start).begin() + address - start, out.size(), out.begin());
    }

    void write(std::uint32_t address, std::span<const std::byte> in) override {
        const auto start = owner(address, in.size());
        std::ranges::copy(in, banks.at(start).begin() + address - start);
    }
};

void check_stores(std::span<const SourcePhysicsContactRecordStore> stores, const Json &original) {
    expect(stores.size() == original.size(), "ordered store count");
    for (std::size_t i = 0; i < stores.size(); ++i) {
        const auto &actual = stores[i];
        const auto &expected = original[i];
        expect(actual.instruction == expected.at("instruction") && actual.address == expected.at("address") &&
            actual.before == bytes(expected.at("before")) && actual.written == bytes(expected.at("written")),
            "ordered store " + std::to_string(i));
    }
}

int main(int argc, char **argv) try {
    if (argc != 2)
        return 2;
    std::ifstream input(argv[1]);
    const auto rows = Json::parse(input);
    std::string label;
    for (const auto &row : rows) try {
        label = row.at("name");
        Memory initial;
        for (const auto &bank : row.at("banks"))
            initial.banks.emplace(bank.at("address"), bytes(bank.at("before")));
        const auto &before = row.at("before");
        const auto &before_fp = before.at("fp");
        const auto &after_fp = row.at("fp");

        for (bool raw : {false, true}) {
            auto memory = initial;
            std::vector<SourcePhysicsContactRecordStore> stores;
            const auto observe = [&](const auto &event) { stores.push_back(event); };
            if (raw) {
                SourcePhysicsWorldRuntimeAbi abi{};
                abi.gp = before.at("gp");
                abi.xmm = before.at("xmm");
                abi.eflags = before.at("eflags");
                const SourcePhysicsFactoryFloatingPoint controls{before_fp[0], before_fp[2]};
                abi.floating_point = controls;
                abi.x87_status = before_fp[1];
                for (const auto &word : row.at("live_x87")) {
                    const auto bits = bytes(word);
                    std::memcpy(&abi.x87.at(abi.x87_depth++), bits.data(), bits.size());
                }
                native_campaign_save_player_heal_tu15(memory, abi, controls, {}, observe);
                expect(abi.gp == row.at("gp").get<decltype(abi.gp)>() &&
                    abi.xmm == row.at("xmm").get<decltype(abi.xmm)>() && abi.eflags == row.at("eflags"), "raw return ABI");
                expect(abi.floating_point->x87_control_word == after_fp[0] && abi.x87_status == after_fp[1] &&
                    abi.floating_point->mxcsr == after_fp[2], "raw floating point");
                expect(abi.x87_depth == row.at("live_x87").size(), "x87 depth");
                for (std::size_t i = 0; i < abi.x87_depth; ++i) {
                    const auto bits = bytes(row.at("live_x87")[i]);
                    expect(!std::memcmp(&abi.x87[i], bits.data(), bits.size()), "x87 value");
                }
            } else {
                NativeTu15PhysicsFrameFp fp{before_fp[0], before_fp[1], before_fp[2]};
                native_campaign_heal_players_for_save_tu15(memory, fp, observe);
                expect(fp.control_word == after_fp[0] && fp.status == after_fp[1] &&
                    fp.mxcsr == after_fp[2], "typed floating point");
            }
            check_stores(stores, row.at(raw ? "raw_writes" : "typed_writes"));
            for (const auto &bank : row.at("banks"))
                expect(memory.banks.at(bank.at("address")) ==
                    bytes(bank.at(!raw && bank.at("stack").get<bool>() ? "before" : "after")), "bank bytes");
        }
    } catch (const std::exception &error) {
        throw std::runtime_error(label + ": " + error.what());
    }
    std::cout << rows.size() << " original player-heal outcomes match in typed and raw forms.\n";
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
    sources = [ROOT / path for path in ('src/campaign/ai/native_campaign_save_player_heal_tu15.cpp',
        'src/core/native_tu15_data_array_iteration.cpp', 'src/gameplay/objects/raw_datum_pool_identity.cpp')]
    proof = [*sources, OBSERVER, Path(__file__).resolve(), ROOT / 'include/halo2/native_campaign_save_player_heal_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'include/halo2/raw_datum_pool.hpp', ROOT / 'include/halo2/native_tu15_data_array_iteration.hpp',
        ROOT / 'tools/validate_native_campaign_save_timestamp_tu15.py',
        ROOT / 'tools/validate_native_campaign_save_biped_motion_tu15.py',
        ROOT / 'tools/validate_native_campaign_save_player_unit_tu15.py',
        ROOT / 'tools/validate_native_campaign_save_projectile_tu15.py',
        ROOT / 'tools/validate_native_campaign_ai_save_actor_tu15.py']
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    reference(image, scratch)
    const = image.read(ONE, 4).hex()
    assert const == '0000803f'
    inputs = cases()
    parents = [copy.deepcopy(row) for row in inputs if row['entry'] != CHECK]
    for row in parents:
        row['return_pc'] = CHECK
    observed = physical(scratch, inputs, 'original-player-heal-complete')
    joins = {row['id']: row for row in physical(scratch, parents, 'original-accepted-mode3-entry')}
    compared = []
    for row in observed:
        prefix = joins.get(row['id'])
        assert row['completed'] and row['callee_entry']['stack_hex'][:8] == struct.pack('<I', RETURN).hex()
        if prefix:
            assert prefix['completed'] and prefix['callee_entry'] is None and CALL in prefix['executed_sites']
            assert row['callee_entry']['gp'] == prefix['boundary_gp'] and row['callee_entry']['fp'] == prefix['after_fp']
        abi = row['callee_entry']
        pre = {bank['address']: bank['after'] for bank in prefix['banks']} if prefix else {}
        writes = row['writes'][len(prefix['writes']) if prefix else 0:]
        typed = [event for event in writes if event['instruction'] in (HEALTH, CLEAR)]
        assert [(event['instruction'], event['address'], event['written']) for event in typed] == [
            item for body in row['expected'] for item in ((HEALTH, body + 0xec, const), (CLEAR, body + 0x106, '0000'))], row['name']
        if 'nan' in row['name']:
            assert row['after_fp'][2] & 1
        assert len(writes) == 4 + len(typed)
        compared.append(dict(name=row['name'], before=dict(gp=abi['gp'], xmm=abi['xmm'], fp=abi['fp'], eflags=abi['eflags']),
            gp=row['boundary_gp'], xmm=row['returned_xmm'], eflags=row['returned_eflags'], fp=row['after_fp'],
            live_x87=row['live_x87'], raw_writes=writes, typed_writes=typed,
            banks=[dict(address=bank['address'], before=pre.get(bank['address'], bank['before']), after=bank['after'],
                        stack=bank['address'] == row['gp'][4] - 768) for bank in row['banks']] +
                    [dict(address=ONE, before=const, after=const, stack=False)]))
    original_visits = set().union(*(row['executed_sites'] for row in observed))
    owner = set(complete_body(_Code(image, '.text'), CHECK).code)
    assert owner <= original_visits, [hex(pc) for pc in sorted(owner - original_visits)]
    data, driver = scratch / 'player-heal.json', scratch / 'player-heal.cpp'
    data.write_text(json.dumps(compared))
    driver.write_text(CPP)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer'])):
        executable = scratch / f'player-heal-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, *sources, '-o', executable])
        results[label] = run([executable, data])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_owner_sha256=OWNER_PINS[CHECK],
        reference='offline physical unchanged i386', original_owner_sites=len(owner), comparisons=len(compared),
        accepted_mode3_caller_frames=len(joins), ordered_raw_stores=sum(len(row['raw_writes']) for row in compared),
        ordered_typed_stores=sum(len(row['typed_writes']) for row in compared), native_results=results,
        source_hashes=pins, owned_scratch=str(scratch), retained_large_artifacts=[], production_binding=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
