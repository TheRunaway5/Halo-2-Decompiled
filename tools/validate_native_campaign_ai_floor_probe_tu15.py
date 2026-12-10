#!/usr/bin/env python3
"""Check campaign floor probing and its object caller against physical TU1.5."""

import argparse
import copy
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys

from capstone.x86_const import X86_OP_MEM
from generate_physics_live_support_tu15 import complete_body
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN
import oracle_native_campaign_ai_area_perform_tu15 as original
import oracle_native_campaign_ai_navigation_lookup_tu15 as navigation
import validate_native_camera_geometric_query_full_actual_tu15 as geometry
import validate_native_bsp_segment_query_tu15 as bsp


FLOOR, RAY, RAY_RETURN = 0x276E10, 0x16C620, 0x276EB1
OBJECT_POINT, OBJECT_FLOOR_CALL, OBJECT_JOIN = 0x275CB0, 0x275D66, 0x275D6B
POINT, UP, RESULT, OUTPUT = 0x1005400, 0x1005410, 0x1005500, 0x1005600
SCENE, CLUSTERS, SPATIAL = 0x1004600, 0x1004100, 0x1005800
STACK = original.SP - 0xA00


DRIVER = r'''
#include "halo2/native_campaign_ai_behavior_129_probe_tu15.hpp"
#include "halo2/native_campaign_ai_biped_refresh_tu15.hpp"
#include "halo2/native_campaign_ai_object_navigation_tu15.hpp"
#include "halo2/native_campaign_ai_route_traversal_tu15.hpp"
#include "halo2/native_campaign_object_world_point_tu15.hpp"
#include "campaign/ai/native_campaign_ai_floor_probe_tu15.hpp"
#include "campaign/ai/native_campaign_ai_floor_world_ray_tu15.hpp"
#include "halo2/source_runtime_memory.hpp"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace halo2 {
NativeCampaignAiPerformRequiredOwnerTu15::NativeCampaignAiPerformRequiredOwnerTu15(
    std::uint32_t site, std::uint32_t entry)
    : std::runtime_error("Missing actual floor owner"), site_(site), entry_(entry) {}
void native_campaign_ai_route_traversal_call_tu15(SourcePhysicsContactMemory &,
    std::uint32_t, SourcePhysicsWorldRuntimeAbi &, const NativeCampaignAiPerformServicesTu15 &,
    const SourcePhysicsContactRecordObserver &) {
    throw std::runtime_error("Admission actor has no starting sector");
}
void native_campaign_ai_biped_refresh_call_tu15(SourcePhysicsContactMemory &,
    std::uint32_t, SourcePhysicsWorldRuntimeAbi &, const SourcePhysicsContactRecordObserver &) {
    throw std::runtime_error("Floor projection fixture has no biped refresh");
}
void native_campaign_object_world_point_frame_tu15(SourcePhysicsContactMemory &,
    std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t,
    NativeTu15PhysicsFrameFp &, const SourcePhysicsContactRecordObserver &) {
    throw std::runtime_error("Floor projection fixture has no biped world-point lookup");
}
}

namespace {
using namespace halo2;
using J = nlohmann::json;
using U = std::uint32_t;

void check(bool pass, const std::string &message) {
    if (!pass) throw std::runtime_error(message);
}
std::vector<std::byte> unhex(const std::string &hex) {
    std::vector<std::byte> data;
    for (std::size_t i = 0; i < hex.size(); i += 2)
        data.push_back(std::byte(std::stoul(hex.substr(i, 2), nullptr, 16)));
    return data;
}
std::string hex(std::span<const std::byte> bytes) {
    static constexpr char digits[] = "0123456789abcdef";
    std::string out;
    for (auto b : bytes) {
        const auto value = std::to_integer<unsigned>(b);
        out += digits[value >> 4];
        out += digits[value & 15];
    }
    return out;
}
J fp(const SourcePhysicsWorldRuntimeAbi &abi) {
    return J::array({abi.floating_point->x87_control_word, abi.x87_status, abi.floating_point->mxcsr});
}
void adopt_fp(SourcePhysicsWorldRuntimeAbi &abi, const J &fp) {
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{fp[0], fp[2]};
    abi.x87_status = fp[1];
}
void execute(const J &row, bool live) {
    const auto name = row.at("name").get<std::string>();
    SourceRuntimeMemory memory;
    for (const auto &bank : row.at("banks"))
        memory.mount(bank.at("address"), unhex(bank.at("before")),
                     SourceRuntimeMemory::Access::ReadWrite, name);
    J writes = J::array();
    const U ray_stack = row.at("ray_entry").at("gp")[4];
    const auto observe = [&](const auto &store) {
        if ((store.instruction >= 0x276e10u && store.instruction < 0x276f99u) ||
            (live && store.instruction >= 0x16c620u && store.instruction <= 0x16ce94u &&
             (store.address >= ray_stack || store.address < row.at("stack").get<U>())))
            writes.push_back({store.instruction, store.address, hex(store.before), hex(store.written)});
    };
    const goal_tu15::Port port{memory, observe};
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = row.at("gp");
    abi.xmm = row.at("xmm");
    abi.eflags = 0x202u;
    adopt_fp(abi, row.at("before_fp"));
    unsigned calls{};
    const auto ray = [&](U site, U owner, auto &state) {
        check(++calls == 1 && site == 0x276eacu && owner == 0x16c620u, name + " wrong collision edge");
        const auto &entry = row.at("ray_entry");
        check(J(state.gp) == entry.at("gp") && J(state.xmm) == entry.at("xmm") &&
              fp(state) == entry.at("fp") && (state.eflags & 0x8c5u) ==
              (entry.at("flags").get<U>() & 0x8c5u), name + " collision input ABI differs");
        check(J(hex(memory.view(ray_stack, 28))) == entry.at("arguments") &&
              J(hex(memory.view(ray_stack + 44, 24))) == entry.at("staging"),
              name + " collision arguments or staged points differ");
        const auto &returned = row.at("ray_return");
        if (live) {
            campaign_ai_floor_probe::cast_world_ray(port, site, owner, state);
            check(state.gp[0] == returned.at("gp")[0] && state.gp[4] == returned.at("gp")[4] &&
                  fp(state) == returned.at("fp"), name + " actual native collision ABI differs");
        } else {
            for (const auto &write : returned.at("deltas"))
                memory.write(write.at("address").get<U>(), unhex(write.at("bytes")));
            state.gp = returned.at("gp");
            state.xmm = returned.at("xmm");
            state.eflags = returned.at("flags");
            adopt_fp(state, returned.at("fp"));
        }
    };
    const auto host = _mm_getcsr();
    _mm_setcsr(0x5f84u);
    campaign_ai_floor_probe::call(port, abi, ray);
    check(_mm_getcsr() == 0x5f84u, name + " emitted original FP controls into host");
    _mm_setcsr(host);
    check(calls == 1 && abi.gp[0] == row.at("boundary_gp")[0] &&
          std::equal(abi.gp.begin() + 3, abi.gp.end(), row.at("boundary_gp").begin() + 3,
                     [](auto value, const auto &other) { return value == other; }) &&
          fp(abi) == row.at("after_fp") &&
          (abi.eflags & 0x8d5u) == (row.at("boundary_eflags").get<U>() & 0x8d5u),
          name + " floor return ABI differs");
    if (!live)
        check(J(abi.gp) == row.at("boundary_gp") && J(abi.xmm) == row.at("boundary_xmm"),
              name + " floor full registers differ: " + J(abi.gp).dump());
    check(writes == row.at(live ? "native_writes" : "floor_writes"),
          name + " ordered stores differ: " + writes.dump());
    for (const auto &bank : row.at("banks")) {
        const auto before = unhex(bank.at("before"));
        const auto address = bank.at("address").get<U>();
        const auto after = memory.view(address, before.size());
        const auto expected = unhex(bank.at("after"));
        for (std::size_t i = 0; i < after.size(); ++i) {
            // The native collision owner leases private DATA instead of using
            // the original 16C620 frame below its actual entry stack.
            if (live && address == row.at("stack") && address + i < ray_stack) continue;
            check(after[i] == expected[i], name + " postimage differs at " + std::to_string(address + i));
        }
    }
}

struct ReachedFloorCollision {};
void verify_actor_admission(const J &row) {
    SourceRuntimeMemory memory;
    for (const auto &bank : row.at("banks"))
        memory.mount(bank.at("address"), unhex(bank.at("before")),
                     SourceRuntimeMemory::Access::ReadWrite, "actor probe briefing");
    constexpr U pool = 0x1020000u, actor = 0x1021000u;
    const std::array<std::byte, 0x2000> actor_pool{};
    const std::array<std::byte, 4> zero{};
    memory.mount(pool, actor_pool, SourceRuntimeMemory::Access::ReadWrite, "actor datum pool");
    memory.mount(0x5020c8u, zero, SourceRuntimeMemory::Access::ReadWrite, "actor owner");
    memory.mount(0x474d10u, zero, SourceRuntimeMemory::Access::ReadWrite, "navigation up vector");
    const SourcePhysicsContactRecordObserver unused;
    const goal_tu15::Port port{memory, unused};
    port.w32(0, pool + 0x44u, actor);
    port.w32(0, 0x5020c8u, pool);
    port.w32(0, 0x474d10u, row.at("gp")[0]);
    for (U axis = 0; axis < 3u; ++axis)
        port.w32(0, actor + 0x238u + axis * 4u, std::bit_cast<U>(0.25f));
    port.w32(0, actor + 0x18u, 0x93510000u);
    port.w32(0, actor + 0x28cu, 0xffffffffu);
    port.w32(0, actor + 0x290u, std::bit_cast<U>(1.0f));
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = row.at("gp");
    abi.xmm = row.at("xmm");
    abi.gp[3] = 0;
    abi.gp[7] = 0x93510000u;
    abi.eflags = 0x202u;
    adopt_fp(abi, row.at("before_fp"));
    NativeCampaignAiPerformServicesTu15 services;
    unsigned direction_calls{}, staged{};
    services.behavior_direction_geometry = [&](U site, U entry, auto &state) {
        check(site == 0x1ca7a5u && entry == 0x16c620u && ++direction_calls == 1u,
              "Real actor probe used the whole-floor fallback");
        state.gp[0] &= 0xffffff00u;
        state.gp[4] += 28u;
    };
    const SourcePhysicsContactRecordObserver observer = [&](const auto &store) {
        if (store.instruction == 0x276eacu) ++staged;
        if (store.instruction == 0x16c66du) throw ReachedFloorCollision{};
    };
    try {
        native_campaign_ai_behavior_129_probe_call_tu15(memory, 0x1caa20u, abi, services, observer);
    } catch (const ReachedFloorCollision &) {
        check(direction_calls == 1u && staged == 1u, "Pending actor probe used another collision call");
        return;
    }
    throw std::runtime_error("Pending actor probe skipped its native floor collision");
}

void verify_object_point(const J &row) {
    const auto label = row.at("name").get<std::string>();
    SourceRuntimeMemory memory;
    for (const auto &bank : row.at("banks"))
        memory.mount(bank.at("address"), unhex(bank.at("before")),
                     SourceRuntimeMemory::Access::ReadWrite, label);
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = row.at("gp");
    abi.xmm = row.at("xmm");
    abi.eflags = 0x202u;
    adopt_fp(abi, row.at("before_fp"));
    unsigned floor_calls{}, ray_calls{}, sector_stores{};
    J writes = J::array();
    const auto ray_stack = row.at("ray_stack").get<U>(), stack = row.at("stack").get<U>();
    const auto observer = [&](const auto &store) {
        if (store.instruction == 0x275d61u) {
            auto gp = abi.gp;
            gp[4] -= 4u;
            check(J(gp) == row.at("floor_entry").at("gp") &&
                  J(abi.xmm) == row.at("floor_entry").at("xmm") &&
                  fp(abi) == row.at("floor_entry").at("fp") &&
                  (abi.eflags & 0x8d5u) == (row.at("floor_entry").at("flags").get<U>() & 0x8d5u),
                  label + " caller-specific floor ABI differs");
            ++floor_calls;
        }
        if (store.instruction == 0x16c66du) ++ray_calls;
        if (store.instruction == 0x275e1bu) ++sector_stores;
        if ((store.instruction >= 0x275cb0u && store.instruction <= 0x275e23u) ||
            (store.instruction >= 0x276e10u && store.instruction < 0x276f99u) ||
            (store.instruction >= 0x16c620u && store.instruction <= 0x16ce94u &&
             (store.address >= ray_stack || store.address < stack)))
            writes.push_back({store.instruction, store.address, hex(store.before), hex(store.written)});
    };
    const auto host = _mm_getcsr();
    _mm_setcsr(0x5f84u);
    native_campaign_ai_object_navigation_call_tu15(memory, 0x275cb0u, abi, observer);
    check(_mm_getcsr() == 0x5f84u, label + " leaked caller FP controls into host");
    _mm_setcsr(host);
    check(floor_calls == 1 && ray_calls == 1 && sector_stores == (row.at("matrix").get<U>() != 0),
          label + " caller skipped the original floor route or index publication");
    const auto &after = row.at("boundary_gp");
    check(abi.gp[0] == after[0] &&
          std::equal(abi.gp.begin() + 3, abi.gp.end(), after.begin() + 3,
                     [](auto value, const auto &other) { return value == other; }) &&
          fp(abi) == row.at("after_fp") &&
          (abi.eflags & 0x8d5u) == (row.at("boundary_eflags").get<U>() & 0x8d5u),
          label + " original RET8 result differs");
    check(writes == row.at("native_writes"), label + " ordered caller, floor or ray stores differ");
    for (const auto &bank : row.at("banks")) {
        const auto address = bank.at("address").get<U>();
        const auto expected = unhex(bank.at("after"));
        const auto actual = memory.view(address, expected.size());
        for (std::size_t i = 0; i < actual.size(); ++i) {
            if (address == stack && address + i < ray_stack) continue;
            check(actual[i] == expected[i], label + " retained caller postimage differs");
        }
    }
}
}

int main(int argc, char **argv) try {
    if (argc != 2) return 2;
    std::ifstream input(argv[1]);
    const auto rows = J::parse(input);
    for (const auto &row : rows) {
        if (row.at("entry") == 0x275cb0u) {
            verify_object_point(row);
            continue;
        }
        for (bool live : {false, true}) {
            if (live && row.contains("moving_frame_input")) continue;
            try {
                execute(row, live);
            } catch (const std::exception &e) {
                throw std::runtime_error(row.at("name").get<std::string>() +
                    (live ? " composed: " : " retained-ray boundary: ") + e.what());
            }
        }
    }
    verify_actor_admission(rows.front());
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
'''


def metadata(image):
    entries = (FLOOR, OBJECT_POINT, *navigation.ENTRIES, *geometry.OWNERS)
    meta = original.metadata(image, tuple(dict.fromkeys(entries)))
    by_pc = {entry['instruction']: entry for entry in meta['sites']}
    code = _Code(image, '.text')
    body = complete_body(code, FLOOR)
    assert len(body.code) == 132
    pointer = code.at(0x276EAC)
    assert pointer.operands[0].imm == RAY and pointer.address + pointer.size == RAY_RETURN
    caller = code.at(OBJECT_FLOOR_CALL)
    assert caller.operands[0].imm == FLOOR and caller.address + caller.size == OBJECT_JOIN
    assert code.at(OBJECT_JOIN).op_str == 'edi, eax'
    for pc in body.code:
        ins = code.at(pc)
        row = by_pc[pc]
        if ins.mnemonic in ('push', 'call', 'pop', 'ret'):
            write = ins.mnemonic in ('push', 'call')
            row['operands'].append(dict(base=4, index=-1, scale=1, displacement=0xFFFFFFFC if write else 0,
                                        bytes=4, read=not write, write=write))
    for pc, row in by_pc.items():
        if code.at(pc).mnemonic == 'prefetcht0':
            row['operands'] = []
    meta['sites'] = list(by_pc.values())
    return meta


def word(value):
    return struct.pack('<I', value)


def value(row, address, size):
    for bank in row['banks']:
        offset = address - bank['address']
        data = bank['after']
        if 0 <= offset and (offset + size) * 2 <= len(data):
            return data[offset * 2:(offset + size) * 2]
    raise AssertionError(hex(address))


def inputs(image):
    rows = []
    # The same shape descriptor as the verified native BSP test provides
    # polygon edges and the packed leaf representation.
    seed = bytes.fromhex(bsp.cases(image)[256]['banks'][0]['before'])
    for hit in (False, True):
        for output in (False, True):
            for mode in (0x1F80, 0x3F80, 0x5F80, 0x7F80, 0x9FC0, 0x1F84):
                raw = bytearray(0x6000)
                raw[:len(seed)] = seed

                def put(address, value):
                    start = address - 0x1000000
                    raw[start:start + len(value)] = value

                put(bsp.P, struct.pack('<4f', 0, 0, 1, 0))
                put(bsp.N, bytes.fromhex('0000ffffff000080') if hit else bytes.fromhex('0000ffffffffffff'))
                for surface in (0x1001800, 0x1001808):
                    put(surface, struct.pack('<H', 0))
                    put(surface + 4, bytes(4))
                put(POINT, struct.pack('<3f', 0.25, 0.25, 0.25))
                put(UP, struct.pack('<3f', 0, 0, 1))
                put(SCENE, bytes(0xD0))
                put(SCENE + 16, word(0x1004300))
                put(SCENE + 48, word(0x1004500))
                put(SCENE + 0xA0, word(CLUSTERS))
                put(SCENE + 0xC4, word(1))
                put(SCENE + 0xC8, word(0x1005900))
                put(0x1005910, word(2))
                put(0x1005914, word(0x1005A00))
                put(0x1005A00, struct.pack('<II', 12, 13))
                put(CLUSTERS, bytes(0xB0))
                put(0x1004500, bytes(16))
                put(0x1004300, bytes(0x20))
                put(SPATIAL, word(0xFFFFFFFF))
                put(0x1003300, bytes(0x100))
                put(RESULT, bytes([0xA7]) * 0x60)
                put(OUTPUT, bytes([0xC3]) * 0x10)
                stack = bytearray([0xA5]) * 0xA40
                struct.pack_into('<3I', stack, original.SP - STACK, original.STOP, POINT, 0xA5A5A5A5)
                banks = {
                    0x1000000: raw, STACK: stack,
                    0x44AC8C: image.read(0x44AC8C, 36),
                    0x45695C: image.read(0x45695C, 4),
                    0x46A000: image.read(0x46A000, 0x1000),
                    0x474C24: b'\x00\x00',
                    0x48A0B0: b'\x00\x00',
                    0x4EABB0: word(SPATIAL),
                    0x4EABC8: bytes(8),
                    0x4ECC10: word(bsp.D),
                    0x4ECC18: word(SCENE),
                    0x4F3CE0: bytes(16),
                    0x4F44E8: bytes(8),
                    0x4F9B50: word(0x1003300),
                }
                number = len(rows)
                rows.append(dict(id=number, name=f'floor_{int(hit)}_output_{int(output)}_fp{mode:x}',
                                 entry=FLOOR, gp=[UP, RESULT, OUTPUT if output else 0, 0xABCD0003,
                                                  original.SP, 0xABCD0005, 0xABCD0006, 0xABCD0007],
                                 xmm=[[0x6B000000 + i * 4 + k for k in range(4)] for i in range(8)],
                                 before_fp=[0x27F, 0x1800, mode], live_x87=[], strict_writes=True,
                                 matrix=POINT, source=0xA5A5A5A5, stop_before_entries=[], stack=STACK,
                                 banks=[dict(address=address, before=raw.hex()) for address, raw in sorted(banks.items())]))
    return rows


def state(row):
    return dict(gp=row['boundary_gp'], xmm=row['boundary_xmm'], fp=row['after_fp'], flags=row['boundary_eflags'])


def attach_ray(complete, ray_entry, ray_return):
    sp = ray_entry['boundary_gp'][4]
    complete['ray_entry'] = dict(state(ray_entry), arguments=value(ray_entry, sp, 28),
                                 staging=value(ray_entry, sp + 44, 24))
    deltas = []
    for before, after in zip(ray_entry['banks'], ray_return['banks'], strict=True):
        for offset, (a, b) in enumerate(zip(bytes.fromhex(before['after']), bytes.fromhex(after['after']), strict=True)):
            if a != b:
                deltas.append(dict(address=before['address'] + offset, bytes=f'{b:02x}'))
    complete['ray_return'] = dict(state(ray_return), deltas=deltas)
    floor = lambda pc: FLOOR <= pc < 0x276F99
    writes = [[w['instruction'], w['address'], w['before'], w['written']] for w in complete['writes']]
    complete['floor_writes'] = [w for w in writes if floor(w[0])]
    complete['native_writes'] = [w for w in writes if floor(w[0]) or
                                 (RAY <= w[0] <= 0x16CE94 and not STACK <= w[1] < sp)]


def collect(owned, rows):
    phases = []
    for stop in (RAY, RAY_RETURN, original.STOP):
        phase = copy.deepcopy(rows)
        for row in phase:
            row['stop_before_entries'] = [stop]
        phases.append(original.physical(owned, phase, f'{stop:x}'))
    for ray_entry, ray_return, complete in zip(*phases, strict=True):
        assert (ray_entry['stopped_at'], ray_return['stopped_at'], complete['stopped_at']) == (
            RAY, RAY_RETURN, original.STOP)
        attach_ray(complete, ray_entry, ray_return)
    return phases[-1]


def moving_frame_cases(image, owned, seed):
    nav = next(row for row in navigation.inputs(image) if row['name'] == '202660_object_base_27f')
    rows = []
    for mode in ('no_frame', 'frame_missing', 'frame_transformed'):
        for fp_index in (0, 3, 6, 9):
            row = copy.deepcopy(seed[fp_index])
            row.update(id=len(rows), name=f'{mode}_{fp_index}', moving_frame_input=mode,
                       stop_before_entries=[RAY])
            data = bytearray(bytes.fromhex(next(bank['before'] for bank in nav['banks']
                                                if bank['address'] == navigation.BASE)))
            data.extend(bytes(0x6000 - len(data)))

            def put(p, content):
                offset = p - navigation.BASE
                data[offset:offset + len(content)] = content

            put(POINT, struct.pack('<3f', 0.75, -2.5, 0.25))
            put(UP, struct.pack('<3f', 0, 0, 1))
            put(RESULT, bytes([0xA7]) * 0x60)
            put(OUTPUT, bytes([0xC3]) * 0x10)
            put(navigation.FRAMES + 8, struct.pack('<H', 0xFFFF if mode == 'no_frame' else 0))
            frame_table = 0x1005B00
            put(frame_table, struct.pack('<IHHIBBH', 0xFFFFFFFF if mode == 'frame_missing' else 0x81370000,
                                         0, 0, 0, 2, 0, 0))
            put(navigation.BODY + 0x114, struct.pack('<H', 52 * 3))
            put(navigation.BODY + 0x180, struct.pack('<13f', 1, 1, 0, 0, 0, 1, 0, 0, 0, 1, 1, -2, 3))
            banks = {b['address']: b['before'] for b in row['banks']
                     if b['address'] in (STACK, 0x46A000, 0x44AC8C)}
            banks.update({b['address']: b['before'] for b in nav['banks']
                          if b['address'] in (0x4ECBD0, 0x4ECC18, 0x4F0414)})
            banks[0x505E78] = word(frame_table).hex()
            banks[navigation.BASE] = data.hex()
            row['banks'] = [dict(address=p, before=raw) for p, raw in sorted(banks.items())]
            rows.append(row)
    prefixes = original.physical(owned, copy.deepcopy(rows), 'moving-entry')
    tails, declared_returns = [], []
    for row, prefix in zip(rows, prefixes, strict=True):
        assert prefix['stopped_at'] == RAY
        returned = copy.deepcopy(prefix)
        returned['boundary_gp'][0] = (returned['boundary_gp'][0] & 0xFFFFFF00) | 1
        returned['boundary_gp'][4] += 28
        bank = next(bank for bank in returned['banks'] if bank['address'] == navigation.BASE)
        data = bytearray.fromhex(bank['after'])
        packet = RESULT - navigation.BASE
        struct.pack_into('<I', data, packet, 4)
        struct.pack_into('<3f', data, packet + 8, 3.25, -5.5, 7.75)
        struct.pack_into('<II', data, packet + 0x3C, 0xFFFFFFFF, 0x81370000)
        struct.pack_into('<I', data, packet + 0x48, 0x11000002)
        struct.pack_into('<I', data, packet + 0x50, 2)
        bank['after'] = data.hex()
        declared_returns.append(returned)
        # Independent physical entry at 276EB1 with a declared moving-object
        # hit packet. The observer loads the live saved words explicitly.
        tail = dict(row, entry=RAY_RETURN, gp=returned['boundary_gp'], xmm=returned['boundary_xmm'],
                    before_fp=returned['after_fp'], stop_before_entries=[],
                    return_pc=row['gp'][7], matrix=row['gp'][6], source=row['gp'][5],
                    banks=[dict(address=b['address'], before=b['after']) for b in returned['banks']])
        tails.append(tail)
    physical = original.physical(owned, tails, 'moving-continue')
    result = []
    classified = {'no_frame': 0x276F1C, 'frame_missing': 0x276F63, 'frame_transformed': 0x276F3C}
    for row, prefix, returned, tail in zip(rows, prefixes, declared_returns, physical, strict=True):
        assert tail['stopped_at'] == original.STOP and tail['boundary_gp'][0] == 12
        if row['gp'][2]:
            assert classified[row['moving_frame_input']] in tail['executed_sites'], row['name']
        complete = dict(row, **{key: tail[key] for key in ('boundary_gp', 'boundary_xmm', 'after_fp', 'boundary_eflags')})
        complete['writes'] = prefix['writes'] + tail['writes']
        complete['original_instructions'] = prefix['original_instructions'] + tail['original_instructions']
        for before, after in zip(complete['banks'], tail['banks'], strict=True):
            assert before['address'] == after['address']
            before['after'] = after['after']
        attach_ray(complete, prefix, returned)
        result.append(complete)
    return result


def object_point_cases(owned, seeds):
    rows = []
    pool, lookup, child, parent = 0x1020000, 0x1020100, 0x1020800, 0x1021000
    for hit, shape in ((False, seeds[:6]), (True, seeds[12:18])):
        for index, point, alias in ((False, False, False), (True, False, False),
                                    (False, True, False), (True, True, False), (True, True, True)):
            selected = shape[:1] if alias else shape
            for seed in selected:
                row = copy.deepcopy(seed)
                index_output = (OUTPUT if alias else OUTPUT + 16) if index else 0
                point_output = OUTPUT if point else 0
                row.update(id=len(rows), entry=OBJECT_POINT, matrix=index_output, source=point_output,
                           name=f'object_floor_{hit}_{index}_{point}_{alias}_{seed["before_fp"][2]:x}')
                row['gp'][1] = 0x81370000
                data = bytearray(0x2000)
                for p, v in ((pool + 0x44, lookup), (lookup + 8, child), (lookup + 20, parent),
                             (child + 0x14, 0x81380001), (parent + 0x14, 0xFFFFFFFF)):
                    struct.pack_into('<I', data, p - pool, v)
                data[parent - pool + 0xAA] = 2
                struct.pack_into('<3f', data, parent - pool + 0x30, 0.25, 0.25, 0.25)
                row['banks'] += [dict(address=p, before=b.hex()) for p, b in (
                    (pool, data), (0x4ECBD0, word(pool)), (0x474D10, word(UP)))]
                row['banks'].sort(key=lambda b: b['address'])
                stack = next(b for b in row['banks'] if b['address'] == STACK)
                raw = bytearray.fromhex(stack['before'])
                struct.pack_into('<III', raw, original.SP - STACK, original.STOP, index_output, point_output)
                stack['before'] = raw.hex()
                rows.append(row)
    phases = []
    for stop in (FLOOR, OBJECT_JOIN, original.STOP):
        phase = copy.deepcopy(rows)
        for row in phase:
            row['stop_before_entries'] = [stop]
        phases.append(original.physical(owned, phase, f'object-{stop:x}'))
    for entry, join, complete in zip(*phases, strict=True):
        assert (entry['stopped_at'], join['stopped_at'], complete['stopped_at']) == (FLOOR, OBJECT_JOIN, original.STOP)
        sector = join['boundary_gp'][0]
        assert sector == (12 if complete['name'].startswith('object_floor_True') else 0xFFFFFFFF)
        if complete['matrix']:
            assert value(complete, complete['matrix'], 4) == word(sector).hex()
        assert {OBJECT_FLOOR_CALL, OBJECT_JOIN, 0x275E10, 0x275E23}.issubset(complete['executed_sites'])
        complete['floor_entry'] = state(entry)
        complete['ray_stack'] = ray_stack = entry['boundary_gp'][4] - 0x44
        complete['native_writes'] = [
            [w['instruction'], w['address'], w['before'], w['written']] for w in complete['writes']
            if OBJECT_POINT <= w['instruction'] <= 0x275E23 or FLOOR <= w['instruction'] < 0x276F99 or
            (RAY <= w['instruction'] <= 0x16CE94 and not STACK <= w['address'] < ray_stack)
        ]
    return phases[-1]


def compile_and_run(scratch, output, cases):
    fixture = scratch / 'fixture.json'
    fixture.write_text(json.dumps(cases))
    (scratch / 'test.cpp').write_text(DRIVER)
    units = re.search(r'set\(HALO2_COLLISION_RAY_TEST_SOURCES.*?\)', (
        ROOT / 'cmake/NativeTu15CollisionRay.cmake').read_text(), re.S).group()
    sources = re.findall(r'src/[^\s)]+\.cpp', units) + [
        'src/campaign/ai/native_campaign_ai_behavior_129_probe_tu15.cpp',
        'src/campaign/ai/native_campaign_ai_object_navigation_tu15.cpp',
        'src/campaign/ai/native_campaign_ai_navigation_lookup_tu15.cpp',
        'src/campaign/ai/native_campaign_ai_perception_refs_tu15.cpp',
        'src/campaign/ai/native_campaign_ai_vector_math_tu15.cpp',
        'src/runtime/source_runtime_memory.cpp',
    ]
    sources = ' '.join(f'"{ROOT / path}"' for path in sources)
    (scratch / 'CMakeLists.txt').write_text(f'''
cmake_minimum_required(VERSION 3.20)
project(CampaignFloorProbe LANGUAGES CXX)
include(CTest)
add_executable(floor_probe test.cpp {sources})
target_include_directories(floor_probe PRIVATE "{ROOT}/include" "{ROOT}/src")
target_compile_features(floor_probe PRIVATE cxx_std_20)
target_compile_options(floor_probe PRIVATE -fno-fast-math -ffp-contract=off -frounding-math -ffunction-sections)
target_link_options(floor_probe PRIVATE -Wl,--gc-sections)
add_test(NAME campaign_floor_probe COMMAND floor_probe "{fixture}")
''')
    for compiler in ('g++', 'clang++'):
        subprocess.run([sys.executable, str(ROOT / 'tools/run_tests.py'), '--source', str(scratch),
                        '--scratch-root', str(scratch / 'builds'), '--output', str(output / compiler),
                        '--target', 'floor_probe', '--filter', '^campaign_floor_probe$', '--jobs', '4',
                        '--cmake-arg=-DCMAKE_CXX_COMPILER=' + compiler], check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--reference-only', action='store_true')
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    paths = ('src/campaign/ai/native_campaign_ai_floor_probe_tu15.hpp',
             'src/campaign/ai/native_campaign_ai_floor_world_ray_tu15.hpp',
             'src/campaign/ai/native_campaign_ai_object_navigation_tu15.cpp',
             'include/halo2/native_campaign_ai_object_navigation_tu15.hpp',
             'src/campaign/ai/native_campaign_ai_behavior_129_obstacle_probe.hpp',
             'src/campaign/ai/native_campaign_ai_behavior_129_probe_tu15.cpp',
             'src/physics/runtime/native_tu15_collision_ray.hpp', str(Path(__file__).relative_to(ROOT)))
    hashes = {path: hashlib.sha256((ROOT / path).read_bytes()).hexdigest() for path in paths}
    image = Xbe(NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    seeds = inputs(image)
    owned = original.prepare(image, metadata(image), scratch)
    cases = collect(owned, seeds)
    hits = sum(row['ray_return']['gp'][0] & 255 for row in cases)
    print(f'{len(cases)} floor queries, {hits} actual collision hits', flush=True)
    assert 0 < hits < len(cases)
    if args.reference_only:
        return
    moving = moving_frame_cases(image, owned, seeds)
    objects = object_point_cases(owned, seeds)
    compile_and_run(scratch, args.output, cases + moving + objects)
    assert hashes == {path: hashlib.sha256((ROOT / path).read_bytes()).hexdigest() for path in paths}
    report = dict(passed=True, original_sha256=NEW_PIN, original_cases=len(cases) + len(moving),
                  declared_moving_hit_continuation_cases=len(moving),
                  production_actor_admission_cases=1, admission_direction_result_declared=True,
                  physical_collision_hits=hits, native_production_collision_returns=len(cases),
                  object_floor_call_cases=len(objects), object_optional_output_combinations=4,
                  object_aliased_output_cases=2,
                  original_object_instructions=sum(row['original_instructions'] for row in objects),
                  ordered_object_stores=sum(len(row['native_writes']) for row in objects),
                  ordered_floor_stores=sum(len(row['floor_writes']) for row in cases + moving),
                  ordered_composed_stores=sum(len(row['native_writes']) for row in cases),
                  original_instructions=sum(row['original_instructions'] for row in cases + moving),
                  unchanged_original_instructions=True, native_collision_supplied_results=False,
                  scratch=str(scratch), retained_large_artifacts=[],
                  source_sha256=hashes)
    (args.output / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
