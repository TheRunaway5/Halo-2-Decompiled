#!/usr/bin/env python3
"""Pair native shot publication and effect selection with unmodified Xbox TU1.5."""

import argparse
import hashlib
import itertools
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

from native_model_marker_lookup_replacements import function
from oracle_smg_firing_1_1 import ROOT, Xbe
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN
from unicorn import UC_ARCH_X86, UC_HOOK_CODE, UC_HOOK_MEM_WRITE, UC_MODE_32, Uc
from unicorn import x86_const as xc


ENTRY, JOIN = 0x1085AE, 0x10862F
EFFECT_ENTRY, EFFECT_JOIN = 0x108510, 0x1085A2
STACK, WEAPON, CLOCK = 0x2000000, 0x2002000, 0x2003000
CLOCK_GLOBAL = 0x51DF54
SOURCE = 'src/gameplay/objects/source_sandbox_special_tu15_generated.cpp'
GP = tuple(getattr(xc, 'UC_X86_REG_' + name) for name in ('EAX', 'ECX', 'EDX', 'EBX', 'ESP', 'EBP', 'ESI', 'EDI'))
XMM = tuple(getattr(xc, f'UC_X86_REG_XMM{index}') for index in range(8))


def digest(data):
    return hashlib.sha256(data).hexdigest()


def publication_inputs():
    for extras, alternate, index, count, sequence in itertools.product(
            (0, 1, 3, 0xFFFFFFFF), (0, 1), (0, 1), (0, 0xFFFF), (0, 0xFF)):
        backing = bytearray(0x4000)
        offset = index * 0x34
        struct.pack_into('<B', backing, 0x12, alternate)
        struct.pack_into('<I', backing, 0x18, offset)
        struct.pack_into('<I', backing, 0x30, extras)
        struct.pack_into('<H', backing, 0x1C78, index)
        struct.pack_into('<H', backing, WEAPON - STACK + offset + 0x1AA, count)
        struct.pack_into('<f', backing, WEAPON - STACK + offset + 0x1C8, 3.25)
        struct.pack_into('<B', backing, WEAPON - STACK + offset + 0x1D2, sequence)
        struct.pack_into('<I', backing, CLOCK - STACK + 8, 0x01040506)
        gp = [0x12345678, 0x76543210, 0x65432100, 0x11223344, STACK, WEAPON, 0x98765432, 0xFFEEDDCC]
        xmm = [[0x3f800000 + index_] * 4 for index_ in range(8)]
        yield backing, gp, xmm


def effect_inputs():
    effects, definition = CLOCK, CLOCK + 0x100
    for prepared, misfire, index, threshold, heat in itertools.product(
            (0, 1), (0, 1), (0, 1), (0., .5, -1., float('nan')), (0., .25, 1.)):
        backing = bytearray(0x4000)
        struct.pack_into('<BB', backing, 0x12, misfire, prepared)
        offset = index * 0x34
        struct.pack_into('<f', backing, WEAPON - STACK + offset + 0x1B4, .875)
        struct.pack_into('<B', backing, WEAPON - STACK + offset + 0x1A8, 0x21)
        struct.pack_into('<f', backing, WEAPON - STACK + 0x180, heat)
        struct.pack_into('<f', backing, definition - STACK + 0x154, threshold)
        for variant in range(3):
            struct.pack_into('<I', backing, effects - STACK + 8 + variant * 8, 0x12340000 + variant)
            struct.pack_into('<I', backing, effects - STACK + 0x20 + variant * 8, 0x43210000 + variant)
        gp = [0x12345678, effects, definition, 0x11223344, STACK, WEAPON, 0x98765432, offset]
        xmm = [[0x3f800000 + index_] * 4 for index_ in range(8)]
        xmm[2] = [0] * 4
        xmm[3] = [0x3f800000, 0, 0, 0]
        yield backing, gp, xmm


def original_cases(image, entry, join, inputs):
    reference = Uc(UC_ARCH_X86, UC_MODE_32)
    reference.mem_map(entry & ~0xFFF, 0x1000)
    reference.mem_write(entry & ~0xFFF, image.read(entry & ~0xFFF, 0x1000))
    reference.mem_map(CLOCK_GLOBAL & ~0xFFF, 0x1000)
    reference.mem_write(CLOCK_GLOBAL, struct.pack('<I', CLOCK))
    reference.mem_map(STACK, 0x4000)
    trace, stores = [], []

    def observe_instruction(machine, address, size, _):
        assert entry <= address < join
        assert bytes(machine.mem_read(address, size)) == image.read(address, size)
        trace.append(address)

    def observe_write(machine, _, address, size, value, __):
        before = int.from_bytes(machine.mem_read(address, size), 'little')
        stores.append([machine.reg_read(xc.UC_X86_REG_EIP), address, before, value & ((1 << (size * 8)) - 1), size])

    reference.hook_add(UC_HOOK_CODE, observe_instruction)
    reference.hook_add(UC_HOOK_MEM_WRITE, observe_write)

    def lanes(register):
        return list(struct.unpack('<4I', reference.reg_read(register).to_bytes(16, 'little')))

    cases = []
    for backing, gp, xmm_input in inputs:
        for register, value in zip(GP, gp):
            reference.reg_write(register, value)
        for register, value in zip(XMM, xmm_input):
            reference.reg_write(register, int.from_bytes(struct.pack('<4I', *value), 'little'))
        xmm = [lanes(register) for register in XMM]
        reference.reg_write(xc.UC_X86_REG_EFLAGS, 0x202)
        reference.reg_write(xc.UC_X86_REG_MXCSR, 0x1F80)
        reference.mem_write(STACK, bytes(backing))
        trace.clear()
        stores.clear()
        reference.emu_start(entry, join, count=128)
        assert reference.reg_read(xc.UC_X86_REG_EIP) == join
        cases.append(dict(input=dict(gp=gp, xmm=xmm, backing=backing.hex()),
                          expected=dict(gp=[reference.reg_read(register) for register in GP],
                                        xmm=[lanes(register) for register in XMM],
                                        flags=reference.reg_read(xc.UC_X86_REG_EFLAGS),
                                        backing=bytes(reference.mem_read(STACK, len(backing))).hex(),
                                        trace=trace.copy(), stores=stores.copy())))
    return cases


PROBE = r'''
#include "gameplay/weapons/native_tu15_shot_publication.hpp"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

using namespace halo2;
using Json = nlohmann::json;
using halo2::physics_world_runtime_detail::WorldState;

class Memory final : public SourcePhysicsContactMemory {
public:
    std::array<std::byte, 0x4000> backing{};
    static constexpr auto stack = 0x2000000u;
    static constexpr auto clock = 0x2003000u;
    void read(std::uint32_t address, std::span<std::byte> out) const override {
        if (address == 0x51df54u && out.size() == sizeof(clock)) {
            std::memcpy(out.data(), &clock, sizeof(clock));
            return;
        }
        std::ranges::copy(std::span(backing).subspan(offset(address, out.size()), out.size()), out.begin());
    }
    void write(std::uint32_t address, std::span<const std::byte> in) override {
        std::ranges::copy(in, backing.begin() + offset(address, in.size()));
    }
    std::size_t offset(std::uint32_t address, std::size_t size) const {
        if (address < stack || std::uint64_t(address - stack) + size > backing.size())
            throw std::runtime_error("Shot publication left the declared original fixture");
        return address - stack;
    }
};

void load_bytes(auto& out, const std::string& hex) {
    if (hex.size() != out.size() * 2) throw std::runtime_error("Invalid test byte bank");
    for (std::size_t i = 0; i < out.size(); ++i)
        out[i] = std::byte(std::stoul(hex.substr(i * 2, 2), nullptr, 16));
}

void prepared(WorldState &s) {
@STAGE@
}

int main(int argc, char **argv) try {
    if (argc != 2) return 2;
    std::ifstream stream(argv[1]);
    std::size_t cases = 0, writes = 0, sites = 0;
    for (const auto &row : Json::parse(stream)) {
        const auto &input = row.at("input");
        const auto &expected = row.at("expected");
        Memory memory;
        load_bytes(memory.backing, input.at("backing"));
        auto final_bank = memory.backing;
        load_bytes(final_bank, expected.at("backing"));
        SourcePhysicsContactRuntimeAbi abi{};
        abi.gp = input.at("gp");
        abi.xmm = input.at("xmm");
        abi.eflags = 0x202;
        abi.floating_point = SourcePhysicsFactoryFloatingPoint{0x027f, 0x1f80};
        std::vector<std::uint32_t> trace;
        std::vector<std::array<std::uint32_t, 5>> stores;
        const SourcePhysicsContactRecordObserver observer = [&](const auto &store) {
            std::uint32_t before{}, after{};
            std::memcpy(&before, store.before.data(), store.before.size());
            std::memcpy(&after, store.written.data(), store.written.size());
            stores.push_back({store.instruction, store.address, before, after, unsigned(store.written.size())});
        };
        SourcePhysicsWorldRuntimeServices services;
        services.instruction = [&](std::uint32_t pc) { trace.push_back(pc); };
        WorldState state{memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
        state.load(abi);
        prepared(state);
        const auto result = state.save();
        if (Json(trace) != expected.at("trace") || Json(stores) != expected.at("stores") ||
            Json(result.gp) != expected.at("gp") || Json(result.xmm) != expected.at("xmm") ||
            (result.eflags & 0xcd5u) != (expected.at("flags").get<unsigned>() & 0xcd5u) ||
            memory.backing != final_bank)
            throw std::runtime_error("Shot publication differs at original case " + std::to_string(cases));
        ++cases;
        writes += stores.size();
        sites += trace.size();
    }
    std::cout << Json{{"cases", cases}, {"stores", writes}, {"instruction_sites", sites}}.dump() << '\n';
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--effect-variant', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = Xbe(NEW_DEFAULT)
    assert digest(image.data) == NEW_PIN
    fixture = scratch / 'cases.json'
    entry, join = (EFFECT_ENTRY, EFFECT_JOIN) if args.effect_variant else (ENTRY, JOIN)
    inputs = effect_inputs() if args.effect_variant else publication_inputs()
    cases = original_cases(image, entry, join, inputs)
    fixture.write_text(json.dumps(cases, separators=(',', ':')))
    prepared = scratch / 'sandbox.cpp'
    subprocess.run([sys.executable, '-B', 'tools/specialize_native_operands.py',
                    '--source', SOURCE, '--output', str(prepared)], cwd=ROOT,
                   stdout=subprocess.DEVNULL, check=True)
    receipt = json.loads(prepared.with_suffix('.operands.json').read_text())
    assert receipt['native_spatial_owners'].count(f'{entry:x}') == 1
    owner = function(prepared.read_text(), 'run_108080')
    entry_function = 'select_effect_variant' if args.effect_variant else 'publish'
    stage, = [line for line in owner.splitlines() if f'native_tu15_shot_publication::{entry_function}' in line]
    probe = scratch / 'shot.cpp'
    binary = scratch / 'shot'
    probe.write_text(PROBE.replace('@STAGE@', stage))
    command = [args.compiler, '-O2', '-std=c++20', '-fno-fast-math', '-ffp-contract=off',
               '-frounding-math', '-Iinclude', '-Isrc', str(probe), '-o', str(binary)]
    subprocess.run(command, cwd=ROOT, check=True)
    result = json.loads(subprocess.check_output([str(binary), str(fixture)], cwd=ROOT, text=True))
    assert result['cases'] == len(cases)
    result.update(passed=True, original_xbe_sha256=NEW_PIN,
                  original_range=[entry, join], original_code_sha256=digest(image.read(entry, join - entry)),
                  prepared_source_sha256=receipt['specialized_sha256'],
                  native_header_sha256=digest((ROOT / 'src/gameplay/weapons/native_tu15_shot_publication.hpp').read_bytes()),
                  fixture_sha256=digest(fixture.read_bytes()), scratch=str(scratch),
                  original_instruction_patches=[], supplied_callees=[], retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result))


if __name__ == '__main__':
    main()
