#!/usr/bin/env python3
"""Compare 191970 and its declared continuations on unchanged TU1.5 i386."""

import argparse
from collections import Counter
import ctypes
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

from original_audio_cpu import OriginalAudioCpu
from oracle_smg_firing_1_1 import Xbe, _Code
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN


ROOT = Path(__file__).resolve().parents[1]
ENTRY, END, TABLE, PHASE, PHASE_JUMP = 0x191970, 0x1919f6, 0x1919f8, 0x4f9b64, 0x1919cd
BASE, STACK, STOP = 0x1000000, 0x100f000, 0x3000000
GAME, SESSION = BASE + 0x100, BASE + 0x2000
UNLOAD_TABLE, UNLOAD_BYTES = 0x44aedc, 0x44b848 - 0x44aedc + 4
REGS = ('rax', 'rcx', 'rdx', 'rbx', 'rsp', 'rbp', 'rsi', 'rdi')
REG_INDEX = dict(zip(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'), REGS, strict=True))
CALLERS = {0x12e1cf: 'e89c370600', 0x19163f: 'e82c030000',
           0x1916a4: 'e8c7020000', 0x191d9a: 'e8d1fbffff'}
EDGES = {0x1919b0: (0x6a7c0, 0x1919b5), 0x1919be: (0x11e8e0, 0x1919c3),
         0x1919c3: (0x13a7e0, 0x1919c8), 0x1919d4: (0x191ba0, 0x1919d9),
         0x1919d9: (0x11e580, 0x1919de), 0x1919ef: (0x12eda0, 0x1919f4)}
PHASE_TARGETS = (0x1919ee, 0, 0x1919d4, 0, 0x1919d4, 0x1919ef)
BODY_PIN = 'a82ec1612b6e9feb371fa991987a0bf611ddc5995b3481e2283e4d6758b70456'
STAGES = {'start': ENTRY, 'clear_session_readiness': 0x1919b5, 'retire_map': 0x1919c3,
          'retire_loader': 0x1919d9, 'release_partition': 0x1919de,
          'finish_temporary_partition': 0x1919f4}


def authenticate(image, code):
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    assert hashlib.sha256(image.read(ENTRY, END - ENTRY)).hexdigest() == BODY_PIN
    assert struct.unpack('<6I', image.read(TABLE, 24)) == PHASE_TARGETS
    for caller, literal in CALLERS.items():
        call = code.at(caller)
        assert call.bytes.hex() == literal and call.mnemonic == 'call' and call.operands[0].imm == ENTRY
    for site, (owner, resume) in EDGES.items():
        call = code.at(site)
        assert call.mnemonic == 'call' and call.operands[0].imm == owner and site + call.size == resume


def fixture(name, seed, *, stage='start', game=True, ready=0, phase=0, active=0,
            session_flag=0, blocked=0, suppressed=0, partition=7, execute_unload=False):
    stack = STACK + seed % 16
    flags = 0x202 | (0x401 if seed & 1 else 0)
    gp = [0x93283110 + seed * 0x145 + i * 0x1022 for i in range(8)]
    gp[4] = stack
    heap = bytearray(0x2400)
    heap[GAME - BASE + 1] = 0x93
    heap[GAME - BASE + 0x1120] = ready
    heap[SESSION - BASE + 0x2f] = session_flag
    stack_data = [STOP]
    if stage == 'clear_session_readiness':
        gp[6] = SESSION
        stack_data.insert(0, 0x91ca415d)
    banks = {
        BASE: bytes(heap), stack - 0x80: b'\x97' * 0x80 + struct.pack(f'<{len(stack_data)}I', *stack_data) + bytes(12),
        0x4f3218: struct.pack('<I', GAME if game else 0), 0x4dc040: bytes([active]),
        0x4dc04c: struct.pack('<I', SESSION), 0x4dc04a: bytes([blocked]),
        0x4f9c6c: bytes([suppressed]), PHASE: struct.pack('<I', phase),
        0x4f2cf0: struct.pack('<I', partition), UNLOAD_TABLE: bytes(UNLOAD_BYTES),
    }
    return dict(name=name, seed=seed, stage=stage, gp=gp, flags=flags, banks=banks,
                phase=phase, execute_unload=execute_unload)


def corpus():
    for seed in range(8):
        for phase in (0, 1, 2, 3, 4, 5, 6, 0x80000000, 0xffffffff):
            yield fixture(f'cold_phase_{phase:x}_{seed}', seed, phase=phase, game=bool(seed & 2))
        for active, ready, blocked, suppressed in ((0, 0x80, 0, 0), (0x80, 0, 0, 0),
                                                    (1, 1, 0x80, 0), (1, 1, 0, 0x80), (1, 0x80, 0, 0)):
            yield fixture(f'live_gate_{active}_{ready}_{blocked}_{suppressed}_{seed}', seed,
                          ready=0x80, active=active, session_flag=ready, blocked=blocked, suppressed=suppressed)
        for stage, data in (
            ('clear_session_readiness', dict(session_flag=0x80, active=1, ready=0x80)),
            ('retire_map', dict(ready=0x80)),
            ('retire_map', dict(ready=0x80, execute_unload=True, phase=(0, 2, 4, 5)[seed % 4])),
            ('retire_loader', dict(phase=(2, 4)[seed % 2])),
            ('release_partition', dict(phase=(2, 4)[seed % 2],
                                       partition=(0, 1, 2, 0x80000000, 0xffffffff, 0x7fffffff, 0xf, 0x10)[seed])),
            ('finish_temporary_partition', dict(phase=5, partition=(0, 1, 2, 0x80000000)[seed % 4])),
        ):
            yield fixture(f'{stage}_{seed}_{len(data)}', seed, stage=stage, **data)


def capture(cpu, image, code, case):
    gp, banks = case['gp'], case['banks']
    for address, value in banks.items():
        cpu.write(address, value)
    regs = dict(zip(REGS, gp, strict=True))
    cpu.prepare(STAGES[case['stage']], gp[4], dict(regs, eflags=case['flags']))
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    regs = cpu.registers()
    writes, calls, observations = [], [], []
    steps = 0

    def collect_banks():
        return [[at, before.hex(), cpu.read(at, len(before)).hex()] for at, before in banks.items()]

    def collect_frame():
        fp = ctypes.create_string_buffer(512)
        cpu.trace(14, 0, ctypes.addressof(fp))
        x87, status = struct.unpack_from('<HH', fp.raw)
        mxcsr, = struct.unpack_from('<I', fp.raw, 24)
        return dict(gp=[getattr(regs, name) & 0xffffffff for name in REGS], flags=regs.eflags,
                    fp=[x87, status, mxcsr], xmm=fp.raw[160:288].hex())

    entry_frame = collect_frame()
    stopped_child = None
    unsupported = None
    while regs.rip != STOP:
        pc = regs.rip
        if ENTRY <= pc < END:
            observations.append(pc)
        if pc == PHASE_JUMP and regs.rax not in (0, 2, 4, 5):
            unsupported = int(regs.rax)
            if unsupported in (1, 3):
                assert PHASE_TARGETS[unsupported] == 0
                cpu.trace(9)
                regs = cpu.wait_stop()
                assert regs.rip == 0
                steps += 1
            break
        op = code.at(pc)
        assert cpu.read(pc, op.size) == image.read(pc, op.size)
        assert steps < 600, (case['name'], hex(pc))
        addresses = [(regs.rsp - 4, 4)] if op.mnemonic in ('call', 'push') else []
        for operand in op.operands:
            if operand.type == 3 and operand.access & 2:
                mem = operand.mem
                register = lambda key: getattr(regs, REG_INDEX[op.reg_name(key)]) if key else 0
                addresses.append(((register(mem.base) + register(mem.index) * mem.scale + mem.disp) & 0xffffffff,
                                  operand.size))
        before = [(at, width, cpu.read(at, width)) for at, width in addresses]
        cpu.trace(9)
        regs = cpu.wait_stop()
        steps += 1
        writes.extend([pc, at, old.hex(), cpu.read(at, width).hex()] for at, width, old in before)
        if pc in EDGES:
            owner, resume = EDGES[pc]
            assert regs.rip == owner and cpu.read(regs.rsp, 4) == struct.pack('<I', resume)
            calls.append(dict(site=pc, owner=owner, args=cpu.read(regs.rsp, 12).hex(), **collect_frame()))
            if owner != 0x13a7e0 or not case['execute_unload']:
                stopped_child = owner
                break
    final = collect_frame()
    return {**case, 'banks': collect_banks(), 'instructions': observations, 'stores': writes, 'calls': calls,
            'original_steps': steps, 'terminal_child': stopped_child, 'unsupported_phase': unsupported,
            'original_stop_pc': regs.rip, 'before': entry_frame, 'after': final,
            'flag_mask': 0xcd5 if any(store[0] == 0x1919de for store in writes) else 0xcc5}


COMPARE = r'''
#include "campaign/native_campaign_game_exit_tu15.hpp"
#include "campaign/native_campaign_map_retirement_tu15.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>

using namespace halo2;
using nlohmann::json;
namespace exit_game = native_campaign_game_exit_tu15;

std::vector<std::byte> unhex(const std::string &hex) {
    std::vector<std::byte> out;
    for (std::size_t i = 0; i < hex.size(); i += 2)
        out.push_back(std::byte(std::stoul(hex.substr(i, 2), nullptr, 16)));
    return out;
}

std::string hex(std::span<const std::byte> bytes) {
    constexpr char nibble[] = "0123456789abcdef";
    std::string out;
    for (const auto byte : bytes) {
        const auto n = std::to_integer<unsigned>(byte);
        out += nibble[n >> 4];
        out += nibble[n & 15u];
    }
    return out;
}

class Memory final : public SourcePhysicsContactMemory {
public:
    std::map<std::uint32_t, std::vector<std::byte>> banks;

    void read(std::uint32_t address, std::span<std::byte> bytes) const override {
        const auto base = locate(address, bytes.size());
        std::ranges::copy(std::span(banks.at(base)).subspan(address - base, bytes.size()), bytes.begin());
    }

    void write(std::uint32_t address, std::span<const std::byte> bytes) override {
        const auto base = locate(address, bytes.size());
        std::ranges::copy(bytes, banks.at(base).begin() + (address - base));
    }

private:
    std::uint32_t locate(std::uint32_t address, std::size_t width) const {
        auto it = banks.upper_bound(address);
        if (it == banks.begin() || std::uint64_t(address - std::prev(it)->first) + width > std::prev(it)->second.size())
            throw std::runtime_error("Unbacked native recovery field " + std::to_string(address));
        return std::prev(it)->first;
    }
};

struct ChildBoundary { std::uint32_t owner; };

void check_frame(const SourcePhysicsWorldRuntimeAbi &state, const json &expected, unsigned flags) {
    if (json(state.gp) != expected.at("gp") || (state.eflags & flags) != (expected.at("flags").get<unsigned>() & flags))
        throw std::runtime_error("Native recovery GP/flags differ " + json(state.gp).dump());
    if (json::array({state.floating_point->x87_control_word, state.x87_status,
                     state.floating_point->mxcsr}) != expected.at("fp") ||
        hex(std::as_bytes(std::span(state.xmm))) != expected.at("xmm").get<std::string>())
        throw std::runtime_error("Native recovery FP/Simd state differs");
}

unsigned compare(const json &fixture) {
    const auto stage = fixture.at("stage").get<std::string>();
    Memory memory;
    for (const auto &bank : fixture.at("banks")) memory.banks.emplace(bank.at(0), unhex(bank.at(1)));
    auto writes = json::array(), instructions = json::array();
    SourcePhysicsContactRecordObserver observer = [&](const auto &store) {
        writes.push_back(json::array({store.instruction, store.address, hex(store.before), hex(store.written)}));
    };
    SourcePhysicsContactRuntimeServices services;
    services.instruction = [&](std::uint32_t site) {
        if (site >= 0x191970u && site < 0x1919f6u) instructions.push_back(site);
    };
    physics_world_runtime_detail::WorldState state{memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
    SourcePhysicsWorldRuntimeAbi abi{};
    const auto &before = fixture.at("before");
    abi.gp = before.at("gp").get<decltype(abi.gp)>();
    abi.eflags = before.at("flags");
    abi.x87_status = before.at("fp")[1];
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{before.at("fp")[0], before.at("fp")[2]};
    const auto xmm = unhex(before.at("xmm"));
    std::memcpy(abi.xmm.data(), xmm.data(), xmm.size());
    state.load(abi);

    unsigned next_call = 0;
    const auto dispatch = [&](auto &child, std::uint32_t owner, std::uint32_t site) {
        const auto &expected = fixture.at("calls").at(next_call++);
        if (site != expected.at("site") || owner != expected.at("owner"))
            throw std::runtime_error("Native recovery called the wrong child");
        check_frame(child.save(), expected, 0xcc5u);
        std::array<std::byte, 12> frame;
        memory.read(child.gp[4], frame);
        if (hex(frame) != expected.at("args").get<std::string>())
            throw std::runtime_error("Native recovery child arguments differ");
        if (owner != 0x13a7e0u || !fixture.at("execute_unload").get<bool>()) throw ChildBoundary{owner};
        native_campaign_map_retirement_tu15::retire_map(child, [](auto &, auto, auto) {
            throw std::runtime_error("Original empty unload table reached an unexpected callback");
        });
    };

    json stopped, unsupported;
    try {
        exit_game::GameExit controller(state, dispatch);
        if (stage == "start") controller.run();
        else if (stage == "clear_session_readiness") {
            controller.clear_session_readiness();
            controller.deactivate_bsp();
        } else if (stage == "retire_map") {
            controller.retire_map();
            controller.retire_resource_stage();
        } else if (stage == "retire_loader") controller.retire_loader();
        else if (stage == "release_partition") controller.release_partition();
        else if (stage == "finish_temporary_partition") controller.finish_temporary_partition();
        else throw std::runtime_error("Missing declared controller continuation");
    } catch (const ChildBoundary &edge) {
        stopped = edge.owner;
    } catch (const exit_game::UnsupportedPhase &phase) {
        unsupported = phase.phase();
        if (phase.has_null_target() != (fixture.at("original_stop_pc") == 0))
            throw std::runtime_error("Native recovery invalid phase target differs");
    }
    if (stopped != fixture.at("terminal_child") || unsupported != fixture.at("unsupported_phase") ||
        next_call != fixture.at("calls").size() || instructions != fixture.at("instructions") || writes != fixture.at("stores"))
        throw std::runtime_error("Native recovery path/store observations differ");
    check_frame(state.save(), fixture.at("after"), fixture.at("flag_mask"));
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(2)))
            throw std::runtime_error("Native recovery final memory differs");
    return unsigned(writes.size());
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream input(argv[1]);
    const auto rows = json::parse(input);
    unsigned stores = 0;
    for (const auto &row : rows) try {
        stores += compare(row);
    } catch (const std::exception &error) {
        std::cerr << row.at("name") << ": " << error.what() << '\n';
        return 1;
    }
    std::cout << rows.size() << " physical original stages and " << stores << " ordered native stores match\n";
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    names = ('src/campaign/native_campaign_game_exit_tu15.hpp',
             'src/campaign/native_campaign_map_retirement_tu15.hpp',
             'tools/validate_native_campaign_game_exit_tu15.py', 'tools/original_audio_cpu.py')
    pins = {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in names}
    image = Xbe(NEW_DEFAULT)
    code = _Code(image, '.text')
    authenticate(image, code)
    with OriginalAudioCpu(image, scratch / 'original.elf', 0x27f, 0x1f80) as cpu:
        rows = [capture(cpu, image, code, case) for case in corpus()]
    parent_sites = {ins.address for ins in code.md.disasm(image.read(ENTRY, END - ENTRY), ENTRY)}
    observed_sites = {pc for row in rows for pc in row['instructions']}
    assert observed_sites == parent_sites, sorted(parent_sites - observed_sites)
    source, fixtures = scratch / 'compare.cpp', scratch / 'cases.json'
    source.write_text(COMPARE)
    fixtures.write_text(json.dumps(rows, separators=(',', ':')))
    units = ('src/physics/native_tu15_object_deletion.cpp', 'src/physics/native_tu15_object_detachment.cpp',
             'src/campaign/scripting/native_campaign_script_builtins_tu15.cpp',
             'src/campaign/scripting/native_campaign_script_presentation_tu15.cpp')
    results = {}
    commands = []
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-Iinclude', '-Isrc',
                   str(source), *units, '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-omit-frame-pointer'))
        commands.append(command)
        subprocess.run(command, cwd=ROOT, check=True)
        results[compiler] = subprocess.check_output([binary, fixtures], text=True).strip()
        print(results[compiler], flush=True)
    assert all(hashlib.sha256((ROOT / name).read_bytes()).hexdigest() == pin for name, pin in pins.items())
    report = dict(passed=True, stage_counts=Counter(row['stage'] for row in rows),
                  original_sha256=NEW_PIN, original_body_sha256=BODY_PIN, phase_targets=PHASE_TARGETS,
                  actual_callers=CALLERS, actual_edges=EDGES, child_targets=Counter(
                      call['owner'] for row in rows for call in row['calls']),
                  terminal_child_targets=Counter(row['terminal_child'] for row in rows if row['terminal_child']),
                  actual_empty_map_retirements=sum(row['execute_unload'] for row in rows),
                  successful_call_free_starts=sum(row['stage']=='start' and row['original_stop_pc']==STOP for row in rows),
                  null_jump_boundaries=sum(row['original_stop_pc']==0 for row in rows),
                  out_of_table_boundaries=sum(row['original_stop_pc']==PHASE_JUMP for row in rows),
                  ordered_stores=sum(len(row['stores']) for row in rows),
                  original_instruction_steps=sum(row['original_steps'] for row in rows),
                  observed_controller_sites=[hex(pc) for pc in sorted(observed_sites)],
                  compilers=results, commands=commands, address_undefined_sanitizers=args.sanitizers,
                  original_instructions_patched=False,
                  callee_results_supplied=False, production_binding_qualified=False,
                  source_sha256=pins, owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
