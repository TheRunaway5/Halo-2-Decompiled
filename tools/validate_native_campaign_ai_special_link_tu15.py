#!/usr/bin/env python3
"""Compare the native special-link owner and exercise its obstacle-probe call."""

import argparse
import copy
import hashlib
import json
import os
import struct
import subprocess
import sys
from pathlib import Path

from capstone import CS_AC_READ, CS_AC_WRITE
from capstone.x86_const import X86_OP_MEM
from generate_physics_live_support_tu15 import complete_body
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN
import validate_native_campaign_ai_direction_boundary_tu15 as direction
import validate_native_island_agent_phase_tu15 as original

OWNER, CALL, CONTINUATION = 0x202970, 0x1CA82F, 0x1CA834
SECTOR, NAVIGATION, LINKS = 0x1020000, 0x1020100, 0x1020300
SCENARIO, DEVICE_OWNER, DEVICES, BITS = 0x1020800, 0x1020900, 0x1020A00, 0x1020C00

NATIVE = r'''
#include "campaign/ai/native_campaign_ai_behavior_129_obstacle_probe.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace halo2 {
NativeCampaignAiPerformRequiredOwnerTu15::NativeCampaignAiPerformRequiredOwnerTu15(
    std::uint32_t site, std::uint32_t entry)
    : std::runtime_error("Unexpected special-link owner"), site_(site), entry_(entry) {}
void native_campaign_ai_route_traversal_call_tu15(SourcePhysicsContactMemory &,
    std::uint32_t, SourcePhysicsWorldRuntimeAbi &, const NativeCampaignAiPerformServicesTu15 &,
    const SourcePhysicsContactRecordObserver &) {
    throw std::runtime_error("The probe begins outside any navigation sector");
}
}

namespace {
using namespace halo2;
using J = nlohmann::json;
using U = std::uint32_t;
void check(bool ok, const std::string &message) {
    if (!ok) throw std::runtime_error(message);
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
struct Memory final : SourcePhysicsContactMemory {
    struct Bank { U address; std::vector<std::byte> bytes; };
    std::vector<Bank> banks;
    mutable J *reads{};

    explicit Memory(const J &row) {
        for (const auto &bank : row.at("banks")) {
            const auto bytes = bank.at("before").get<std::string>();
            Bank entry{bank.at("address"), {}};
            for (std::size_t i = 0; i < bytes.size(); i += 2)
                entry.bytes.push_back(std::byte(std::stoul(bytes.substr(i, 2), nullptr, 16)));
            banks.push_back(std::move(entry));
        }
    }
    template<class Banks>
    static auto locate(Banks &banks, U address, std::size_t size) {
        for (auto &bank : banks)
            if (address >= bank.address && std::uint64_t(address - bank.address) + size <= bank.bytes.size())
                return bank.bytes.begin() + (address - bank.address);
        throw std::runtime_error("Undeclared special-link address " + std::to_string(address));
    }
    void read(U address, std::span<std::byte> out) const override {
        if (reads) reads->push_back(J::array({address, out.size()}));
        std::copy_n(locate(banks, address, out.size()), out.size(), out.begin());
    }
    void write(U address, std::span<const std::byte> in) override {
        std::copy(in.begin(), in.end(), locate(banks, address, in.size()));
    }
};

void compare_original(const J &row) {
    const auto name = row.at("name").get<std::string>();
    for (const bool read_pass : {false, true}) {
        Memory memory(row);
        J reads = J::array(), writes = J::array();
        if (read_pass) memory.reads = &reads;
        SourcePhysicsContactRecordObserver observe;
        if (!read_pass) observe = [&](const auto &s) {
            writes.push_back(J::array({s.instruction, s.address, hex(s.before), hex(s.written)}));
        };
        const goal_tu15::Port port{memory, observe};
        SourcePhysicsWorldRuntimeAbi abi{};
        abi.gp = row.at("gp");
        abi.eflags = 0x202u;
        if (row.at("entry") == 0x1ca82fu) {
            abi.gp[4] -= 4;
            port.w32(0x1ca82fu, abi.gp[4], 0x1ca834u);
        }
        campaign_ai_special_link::call(port, abi);
        check(J(abi.gp) == row.at("boundary_gp"), name + " original register result differs");
        const U flags = row.at("boundary_eflags"), mask = row.at("flag_mask");
        check((abi.eflags & mask) == (flags & mask), name + " defined flags differ");
        if (read_pass) {
            J expected = J::array();
            for (const auto &r : row.at("reads")) expected.push_back(J::array({r.at("address"), r.at("bytes")}));
            check(expected == reads, name + " ordered reads differ");
        } else {
            J expected = J::array();
            for (const auto &w : row.at("writes"))
                expected.push_back(J::array({w.at("instruction"), w.at("address"), w.at("before"), w.at("written")}));
            check(expected == writes, name + " ordered stores differ");
        }
        for (std::size_t i = 0; i < memory.banks.size(); ++i)
            check(hex(memory.banks[i].bytes) == row.at("banks")[i].at("after").get<std::string>(),
                  name + " retained postimage differs");
    }
}

struct DecisionReached {};
void verify_actor_admission(const J &row) {
    Memory memory(row);
    const auto input_fp = row.at("before_fp");
    NativeTu15PhysicsFrameFp fp{input_fp[0], input_fp[1], input_fp[2]};
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = row.at("gp");
    abi.xmm = row.at("xmm");
    abi.eflags = 0x202u;
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{fp.control_word, fp.mxcsr};
    abi.x87_status = fp.status;
    const SourcePhysicsContactRecordObserver unused;
    const goal_tu15::Port port{memory, unused};
    U external_calls = 0;
    NativeCampaignAiPerformServicesTu15 services;
    services.behavior_direction_geometry = [&](U site, U owner, auto &state) {
        ++external_calls;
        if (site == 0x1ca7a5u && owner == 0x16c620u && external_calls == 1) {
            state.gp[0] &= 0xffffff00u;
            state.gp[4] += 28u;
        } else if (site == 0x1ca7c7u && owner == 0x276e10u && external_calls == 2) {
            port.w32(site, state.gp[1] + 0x10u, std::bit_cast<U>(3.25f));
            state.gp[0] = 0;
            state.gp[4] += 8u;
        } else {
            throw std::runtime_error("Obstacle probe called an unexpected service");
        }
    };
    U local_call = 0;
    const SourcePhysicsContactRecordObserver observe = [&](const auto &store) {
        if (store.instruction == 0x2029bbu) ++local_call;
        if (store.instruction == row.at("decision_site")) throw DecisionReached{};
    };
    bool completed = false;
    try {
        behavior_129_direction::ObstacleProbe(memory, abi, fp, services, observe).run();
    } catch (const DecisionReached &) {
        completed = true;
    }
    check(completed && local_call == 1 && external_calls == 2,
          "Pending obstacle probe did not consume its native special-link decision");
}
}

int main(int argc, char **argv) try {
    check(argc == 2, "Missing special-link fixture");
    std::ifstream file(argv[1]);
    const auto fixture = J::parse(file);
    for (const auto &row : fixture.at("original")) compare_original(row);
    for (const auto &row : fixture.at("admission")) verify_actor_admission(row);
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
'''


def metadata(image):
    code = _Code(image, '.text')
    registers = {name: index for index, name in
                 enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    owners = tuple(sorted(complete_body(code, entry).code) for entry in (OWNER, 0x186E30))
    assert list(map(len, owners)) == [41, 13]
    assert code.at(CALL).operands[0].imm == OWNER and code.at(CONTINUATION).op_str == 'al, al'
    sites = []
    for pc in [CALL, *owners[0], *owners[1]]:
        ins = code.at(pc)
        operands = []
        for op in ins.operands:
            if op.type != X86_OP_MEM or ins.mnemonic == 'lea':
                continue
            operands.append(dict(base=registers.get(ins.reg_name(op.mem.base), -1),
                                 index=registers.get(ins.reg_name(op.mem.index), -1),
                                 scale=op.mem.scale, displacement=op.mem.disp & 0xffffffff,
                                 bytes=op.size, read=bool(op.access & CS_AC_READ) or ins.mnemonic == 'test',
                                 write=bool(op.access & CS_AC_WRITE)))
        if ins.mnemonic in ('push', 'call', 'pop', 'ret'):
            write = ins.mnemonic in ('push', 'call')
            operands.append(dict(base=4, index=-1, scale=1, displacement=0xfffffffc if write else 0,
                                 bytes=4, read=not write, write=write))
        sites.append(dict(instruction=pc, operands=operands))
    return dict(sites=sites, boundaries=[], regions=[], body_sites=[41, 13])


def banks_for(mode, group, argument, bit, set_bit):
    banks = {SECTOR: bytearray(0x1000), 0x4ECC18: bytearray(4), 0x474C24: bytearray(2),
             0x4F9B50: bytearray(4)}

    def put(address, value, size=4):
        base = next(base for base, data in banks.items() if base <= address <= base + len(data) - size)
        offset = address - base
        banks[base][offset:offset + size] = (value & ((1 << (size * 8)) - 1)).to_bytes(size, 'little')

    put(SECTOR, 3, 2)
    put(SECTOR + 2, -1 if mode == 'absent' else -2, 2)
    put(NAVIGATION + 4, SECTOR)
    put(NAVIGATION + 0x3c, LINKS)
    put(LINKS - 40, 3, 2)
    put(LINKS - 38, 1, 2)
    put(LINKS + 20, 6 if mode == 'ordinary' else 7, 2)
    put(LINKS + 22, -1, 2)
    put(LINKS + 24, 2)
    put(LINKS + 28, argument)
    put(0x4ECC18, SCENARIO)
    put(SCENARIO + 0x18, DEVICE_OWNER)
    put(DEVICE_OWNER + 0x2C, DEVICES)
    put(DEVICES + 20, 0x18 if mode == 'gated' else 0x10, 1)
    put(DEVICES + 21, bit, 1)
    put(0x474c24, group, 2)
    displacement = (group << 5) + 1 if argument == 0xffffffff else (group << 10) + argument + 0x201
    put(0x4F9B50, BITS - displacement)
    put(BITS + (bit >> 5) * 4, (1 << (bit & 31)) if set_bit else 0)
    return banks


def encoded(banks):
    return [dict(address=address, before=data.hex()) for address, data in sorted(banks.items())]


def original_rows():
    cases = []
    variants = [(kind, 0, 0xffffffff, 0, False) for kind in ('absent', 'ordinary', 'disabled')]
    variants.extend(('gated', group, argument, bit, value)
                    for group in (-32768, -1, 0, 1, 32767)
                    for argument in (0xffffffff, 0x71001200)
                    for bit in (0, 31, 32, 127, 255)
                    for value in (False, True))
    for mode, group, argument, bit, set_bit in variants:
        for entry in (OWNER, CALL):
            banks = banks_for(mode, group, argument, bit, set_bit)
            stack = bytearray(b'\xa5' * 0x24)
            struct.pack_into('<I', stack, 0x20, original.STOP)
            banks[original.SP - 0x20] = stack
            gp = [0x89abcdf7, SECTOR, NAVIGATION, 0xbac00303, original.SP, 0xbac00505, 0xbac00606, 0xbac00707]
            regs = dict(zip(('eax', 'ecx', 'edx', 'ebx', 'ebp', 'esi', 'edi'),
                            (gp[n] for n in (0, 1, 2, 3, 5, 6, 7))))
            cases.append(dict(name=f'{entry:x}-{mode}-{group}-{argument:x}-{bit}-{set_bit}',
                              entry=entry, receiver=SECTOR, gp=gp, entry_registers=regs, arguments=[],
                              before_fp=[0x27f, 0, 0x1f80], stop_pc=CONTINUATION if entry == CALL else original.STOP,
                              flag_mask=0x8c5 if mode == 'disabled' else 0x8d5, banks=encoded(banks)))
    return cases


def admission_rows(image):
    result = []
    for set_bit in (False, True):
        case = copy.deepcopy(direction.inputs(image)[0])
        banks = {row['address']: bytearray.fromhex(row['before']) for row in case['banks']}
        special = banks_for('gated', -1, 0xffffffff, 255, set_bit)
        shared = banks[direction.MANAGER]
        struct.pack_into('<II', shared, direction.SCENARIO - direction.MANAGER + 0xc4, 1, NAVIGATION)
        struct.pack_into('<I', shared, direction.SCENARIO - direction.MANAGER + 0x18, DEVICE_OWNER)
        del special[0x4ECC18]
        banks.update(special)
        banks[0x51df54] = (0x1022000).to_bytes(4, 'little')
        banks[0x1022000] = b'\0\0\x1e\0'
        case.update(banks=encoded(banks), decision_site=0x1ca86b if set_bit else 0x1ca843)
        result.append(case)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    args.output = args.output.resolve()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = Xbe(NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    observer_source = original.observer_source
    def observer_with_flags():
        source = observer_source()
        marker = '{"actual_stop",std::uint32_t(regs.rip)}'
        assert source.count(marker) == 1
        return source.replace(marker, '{"boundary_eflags",std::uint32_t(regs.eflags)},' + marker)
    original.observer_source = observer_with_flags
    original.boundary = lambda c, result: None
    physical = original.physical(image, metadata(image), original_rows(), scratch)
    assert all(row['before_fp'] == row['after_fp'] for row in physical)
    admission = admission_rows(image)
    fixture = scratch / 'fixture.json'
    fixture.write_text(json.dumps(dict(original=physical, admission=admission)))
    source = scratch / 'test.cpp'
    source.write_text(NATIVE)
    (scratch / 'CMakeLists.txt').write_text(f'''
cmake_minimum_required(VERSION 3.20)
project(CampaignSpecialLink LANGUAGES CXX)
include(CTest)
add_executable(special_link test.cpp
    "{ROOT}/src/campaign/ai/native_campaign_ai_navigation_lookup_tu15.cpp"
    "{ROOT}/src/physics/native_tu15_camera_query_object_context.cpp")
target_include_directories(special_link PRIVATE "{ROOT}/include" "{ROOT}/src")
target_compile_features(special_link PRIVATE cxx_std_20)
target_compile_options(special_link PRIVATE -fno-fast-math -ffp-contract=off -frounding-math)
add_test(NAME campaign_special_link COMMAND special_link "{fixture}")
''')
    for compiler in ('g++', 'clang++'):
        subprocess.run([sys.executable, str(ROOT / 'tools/run_tests.py'), '--source', str(scratch),
                        '--scratch-root', str(scratch / 'builds'), '--output', str(args.output / compiler),
                        '--target', 'special_link', '--filter', '^campaign_special_link$', '--jobs', '1',
                        '--cmake-arg=-DCMAKE_CXX_COMPILER=' + compiler], check=True)
    files = (
        'src/campaign/ai/native_campaign_ai_special_link_tu15.hpp',
        'src/campaign/ai/native_campaign_ai_path_search_tu15.cpp',
        'src/campaign/ai/native_campaign_ai_behavior_129_obstacle_probe.hpp',
        'tools/validate_native_campaign_ai_special_link_tu15.py',
    )
    result = dict(passed=True, original_sha256=NEW_PIN, original_cases=len(physical),
                  original_caller_cases=sum(row['entry'] == CALL for row in physical),
                  production_probe_admission_cases=len(admission), adjacent_geometry_results_declared_for_admission_only=True,
                  original_outcomes_supplied_to_owner=False,
                  ordered_reads=sum(len(row['reads']) for row in physical),
                  ordered_stores=sum(len(row['writes']) for row in physical), owned_scratch=str(scratch),
                  source_sha256={name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in files})
    (args.output / 'report.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result))


if __name__ == '__main__':
    main()
