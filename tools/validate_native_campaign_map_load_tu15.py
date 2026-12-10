#!/usr/bin/env python3
"""Compare the native 191DF0 controller with unchanged TU1.5 host CPU code.

The fixtures enter the local controller stages at their original addresses.
The successful paths stop at real providers or return on the no-checkpoint
branch. Failure runs through the real map-unload routine with an empty table.
"""

import argparse
from collections import Counter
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
BASE, STACK, STOP = 0x1000000, 0x100f000, 0x3000000
GAME, OPTIONS, SESSION = (BASE + n for n in (0x100, 0x1800, 0x2200))
TABLE, TABLE_SIZE = 0x44aedc, 0x44b848 - 0x44aedc + 4
REGISTERS = ('rax', 'rcx', 'rdx', 'rbx', 'rsp', 'rbp', 'rsi', 'rdi')
FLAGS = 0x8c5  # AF is undefined after TEST and XOR.
RANGE = {
    'open_new_map': (0x191df0, 0x13a780),
    'activate_bsp': (0x191e15, 0x11e8e0),
    'publish_readiness': (0x191e24, 0x15afb0),
    'failure': (0x191e24, STOP),
    'finish_started_map': (0x191e58, STOP),
    'checkpoint': (0x191e58, 0x209040),
}


def fixture(stage, seed, ordinal=0, mode=1, local=0, session_active=0, session_ready=0):
    gp = [0xae112200 + seed * 0x10000 + i * 0x111 for i in range(8)]
    gp[4] = STACK
    if stage == 'open_new_map':
        gp[0] = OPTIONS
    elif stage == 'activate_bsp':
        gp[6] = OPTIONS
    elif stage == 'publish_readiness':
        gp[0] |= 1 + seed
    elif stage == 'failure':
        gp[3] &= 0xffffff00
    heap = bytearray(0x2400)
    struct.pack_into('<I', heap, GAME - BASE + 8, mode)
    struct.pack_into('<H', heap, OPTIONS - BASE + 0x120, ordinal & 0xffff)
    heap[GAME - BASE + 0xc] = local
    heap[GAME - BASE + 0x1120] = 0xa9
    heap[GAME - BASE + 1] = 0x63
    heap[SESSION - BASE + 0x2f] = session_ready
    frame = [STOP] if stage == 'open_new_map' else [0x9123ccdf, 0x1b3f9018, STOP]
    banks = {
        BASE: bytes(heap), STACK - 0x100: b'\x97' * 0x100 + struct.pack(f'<{len(frame)}I', *frame),
        0x4f3218: struct.pack('<I', GAME), 0x4dc040: bytes([session_active]),
        0x4dc04c: struct.pack('<I', SESSION), TABLE: bytes(TABLE_SIZE),
    }
    return gp, banks


def capture(cpu, image, code, stage, seed, **settings):
    gp, banks = fixture(stage, seed, **settings)
    entry, stop = RANGE[stage]
    for address, value in banks.items():
        cpu.write(address, value)
    cpu.prepare(entry, STACK, dict(zip(REGISTERS, gp, strict=True)))
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    regs = cpu.registers()
    instructions, stores, calls = [], [], []
    while regs.rip != stop:
        pc = regs.rip
        op = code.at(pc)
        assert cpu.read(pc, op.size) == image.read(pc, op.size)
        instructions.append(pc)
        assert len(instructions) < 500, (stage, hex(pc))
        addresses = []
        if op.mnemonic in ('push', 'call'):
            addresses.append((regs.rsp - 4, 4))
        if pc in (0x191e2e, 0x191e4a, 0x13a7e6, 0x13a80b):
            addresses.append(({
                0x191e2e: regs.rcx + 0x1120, 0x191e4a: regs.rax + 0x2f,
                0x13a7e6: regs.rax + 0x1120, 0x13a80b: regs.rcx + 1,
            }[pc], 1))
        before = [(at, size, cpu.read(at, size)) for at, size in addresses]
        cpu.trace(9)
        regs = cpu.wait_stop()
        if op.mnemonic == 'call':
            calls.append([pc, regs.rip])
        stores.extend([pc, at, old.hex(), cpu.read(at, size).hex()] for at, size, old in before)
    return dict(stage=stage, entry_gp=gp, result_gp=[getattr(regs, reg) & 0xffffffff for reg in REGISTERS],
                flags=regs.eflags & FLAGS, stop=stop, stores=stores, calls=calls,
                instructions=[at for at in instructions if 0x191df0 <= at < 0x191e85],
                banks=[[at, old.hex(), cpu.read(at, len(old)).hex()] for at, old in banks.items()])


COMPARE_SOURCE = r'''
#include "campaign/native_campaign_map_load_tu15.hpp"
#include "campaign/native_campaign_map_retirement_tu15.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

using namespace halo2;
using Json=nlohmann::json;
using physics_world_runtime_detail::WorldState;

std::string hex(std::span<const std::byte> bytes) {
    constexpr auto digits="0123456789abcdef";
    std::string result;
    for(auto byte:bytes) {
        const auto value=std::to_integer<unsigned>(byte);
        result+=digits[value>>4u];
        result+=digits[value&15u];
    }
    return result;
}

struct Memory final:SourcePhysicsContactMemory {
    struct Bank { std::uint32_t base; std::vector<std::byte> bytes; };
    std::vector<Bank> banks;

    unsigned locate(std::uint32_t address,std::size_t size) const {
        for(unsigned i=0;i<banks.size();++i) {
            const auto &bank=banks[i];
            if(address>=bank.base && std::uint64_t(address-bank.base)+size<=bank.bytes.size()) return i;
        }
        throw std::runtime_error("Map-load memory at "+std::to_string(address));
    }
    void read(std::uint32_t address,std::span<std::byte> out) const override {
        const auto &bank=banks[locate(address,out.size())];
        std::ranges::copy(std::span(bank.bytes).subspan(address-bank.base,out.size()),out.begin());
    }
    void write(std::uint32_t address,std::span<const std::byte> in) override {
        auto &bank=banks[locate(address,in.size())];
        std::ranges::copy(in,bank.bytes.begin()+address-bank.base);
    }
};

struct Boundary { std::uint32_t address; };

int main(int argc,char **argv) {
    assert(argc==2);
    std::ifstream input(argv[1]);
    const auto fixtures=Json::parse(input);
    unsigned writes=0;
    for(const auto &fixture:fixtures) {
        const auto stage=fixture.at("stage").get<std::string>();
        Memory memory;
        for(const auto &row:fixture.at("banks")) {
            Memory::Bank bank{row.at(0),{}};
            const auto bytes=row.at(1).get<std::string>();
            for(unsigned i=0;i<bytes.size();i+=2)
                bank.bytes.push_back(std::byte(std::stoul(bytes.substr(i,2),nullptr,16)));
            memory.banks.push_back(std::move(bank));
        }
        auto seen=Json::array(), stores=Json::array(), calls=Json::array();
        const SourcePhysicsContactRecordObserver observer=[&](const auto &store) {
            stores.push_back(Json::array({store.instruction,store.address,hex(store.before),hex(store.written)}));
        };
        SourcePhysicsContactRuntimeServices services;
        services.instruction=[&](std::uint32_t pc) {
            if(pc>=0x191df0u && pc<0x191e85u)seen.push_back(pc);
        };
        WorldState state{memory,observer,services,SourcePhysicsContactImage::TitleUpdate15};
        SourcePhysicsContactRuntimeAbi abi{};
        abi.gp=fixture.at("entry_gp").get<decltype(abi.gp)>();
        abi.eflags=0x202u;
        state.load(abi);
        auto dispatch=[&](auto &s,std::uint32_t target,std::uint32_t site) {
            calls.push_back(Json::array({site,target}));
            if(target!=0x13a7e0u)throw Boundary{target};
            native_campaign_map_retirement_tu15::retire_map(s,[](auto &,auto,auto) {
                throw std::runtime_error("Unscheduled unload callback");
            });
        };
        const auto expected=fixture.at("stop").get<std::uint32_t>();
        auto stop=0x3000000u;
        try {
            native_campaign_map_load_tu15::MapLoad load(state,dispatch);
            if(stage=="open_new_map")load.run();
            else if(stage=="activate_bsp")load.activate_bsp();
            else if(stage=="publish_readiness" || stage=="failure")assert(!load.publish_readiness());
            else load.finish_started_map();
        } catch(const Boundary &hit) { stop=hit.address; }
        assert(stop==expected);
        assert(seen==fixture.at("instructions"));
        assert(stores==fixture.at("stores"));
        assert(calls==fixture.at("calls"));
        assert(Json(state.gp)==fixture.at("result_gp"));
        assert((state.save().eflags&0x8c5u)==fixture.at("flags"));
        for(unsigned i=0;i<memory.banks.size();++i)
            assert(hex(memory.banks[i].bytes)==fixture.at("banks").at(i).at(2).get<std::string>());
        writes+=stores.size();
    }
    std::cout<<fixtures.size()<<" original stages and "<<writes<<" ordered stores match\n";
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    source_names = ('src/campaign/native_campaign_map_load_tu15.hpp',
                    'src/campaign/native_campaign_map_retirement_tu15.hpp',
                    'tools/validate_native_campaign_map_load_tu15.py')

    def pins():
        return {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in source_names}

    before = pins()
    image = Xbe(NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    code = _Code(image, '.text')
    with OriginalAudioCpu(image, scratch / 'original.elf', 0x27f, 0x1f80) as cpu:
        rows = [capture(cpu, image, code, 'open_new_map', seed) for seed in range(4)]
        rows += [capture(cpu, image, code, 'activate_bsp', seed, ordinal=ordinal)
                 for seed, ordinal in enumerate((0, 1, 3, 0x7fff, -1, -0x8000))]
        rows += [capture(cpu, image, code, 'publish_readiness', seed, session_active=active, session_ready=ready)
                 for seed in range(4) for active, ready in ((0, 0), (1, 0), (1, 1), (0x80, 0x80))]
        rows += [capture(cpu, image, code, 'failure', seed) for seed in range(4)]
        rows += [capture(cpu, image, code, 'checkpoint' if local != 4 and mode in (1, 2) else 'finish_started_map',
                         seed, mode=mode, local=local)
                 for seed in range(4) for mode in (1, 2, 3, 8) for local in (0, 4)]

    source, fixture_file, binary = (scratch / name for name in ('compare.cpp', 'cases.json', 'compare'))
    source.write_text(COMPARE_SOURCE)
    fixture_file.write_text(json.dumps(rows, separators=(',', ':')))
    units = ('src/physics/native_tu15_object_deletion.cpp', 'src/physics/native_tu15_object_detachment.cpp',
             'src/campaign/scripting/native_campaign_script_builtins_tu15.cpp',
             'src/campaign/scripting/native_campaign_script_presentation_tu15.cpp')
    results = {}
    for compiler in ('g++', 'clang++'):
        subprocess.run([compiler, '-std=c++20', '-O2', '-ffunction-sections', '-fdata-sections',
                        '-Wl,--gc-sections', '-Iinclude', '-Isrc', str(source), *units, '-o', str(binary)],
                       cwd=ROOT, check=True)
        results[compiler] = subprocess.check_output([binary, fixture_file], text=True).strip()
        print(results[compiler], flush=True)
    assert pins() == before
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(dict(passed=True, stages=dict(Counter(row['stage'] for row in rows)),
        ordered_stores=sum(len(row['stores']) for row in rows), compilers=results, original_sha256=NEW_PIN,
        original_instructions_patched=False, source_sha256=before, owned_scratch=str(scratch),
        retained_large_artifacts=[]), indent=2) + '\n')


if __name__ == '__main__':
    main()
