#!/usr/bin/env python3
"""Pair the prepared native FFA60 ricochet branches with Xbox TU1.5."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys

from oracle_sniper_ricochet_tu15 import NEW_PIN, ROOT


SUPPORT = 'src/physics/physics_live_support_tu15_generated.cpp'
HEADER = 'src/gameplay/weapons/native_tu15_projectile_ricochet.hpp'
SPECIALIZER = 'tools/specialize_native_operands.py'
BINDING = 'tools/native_projectile_ricochet_replacements.py'

PROBE = r'''
#include "gameplay/weapons/native_tu15_projectile_ricochet.hpp"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

using namespace halo2;
using namespace halo2::physics_step_detail;
using halo2::physics_world_runtime_detail::WorldState;
using Json = nlohmann::json;

constexpr std::uint32_t stack_address = 0x02000000u;
constexpr std::uint32_t projectile_address = 0x02001000u;
constexpr std::uint32_t collision_address = 0x02002000u;
constexpr std::uint32_t row_address = 0x02003000u;
constexpr std::uint32_t incoming_address = 0x02004000u;
constexpr std::uint32_t accumulator_address = 0x02005000u;
constexpr std::uint32_t one_address = 0x0046a0d0u;

struct DeliberateStoreFault {};

class Memory final : public SourcePhysicsContactMemory {
public:
    std::array<std::byte, 0x6000> bank{};
    std::optional<std::uint32_t> fault_address;

    void read(std::uint32_t address, std::span<std::byte> output) const override {
        if (address == one_address && output.size() == 4) {
            constexpr std::array one{std::byte{0}, std::byte{0}, std::byte{128}, std::byte{63}};
            std::ranges::copy(one, output.begin());
            return;
        }
        const auto bytes = std::span(bank).subspan(index(address, output.size()), output.size());
        std::ranges::copy(bytes, output.begin());
    }

    void write(std::uint32_t address, std::span<const std::byte> input) override {
        if (address == fault_address)
            throw DeliberateStoreFault{};
        std::ranges::copy(input, bank.begin() + index(address, input.size()));
    }

    void put(std::uint32_t address, std::uint32_t bits) {
        write(address, std::as_bytes(std::span(&bits, 1)));
    }

    std::uint32_t get(std::uint32_t address) const {
        std::uint32_t bits{};
        read(address, std::as_writable_bytes(std::span(&bits, 1)));
        return bits;
    }

    void vector(std::uint32_t address, const Json &values) {
        const auto bits = values.get<std::array<std::uint32_t, 3>>();
        write(address, std::as_bytes(std::span(bits)));
    }

private:
    std::size_t index(std::uint32_t address, std::size_t size) const {
        const auto offset = address - stack_address;
        if (std::uint64_t(offset) + size > bank.size())
            throw std::runtime_error("Ricochet accessed memory outside the declared fixture");
        return offset;
    }
};

static std::uint32_t prepared_branch(WorldState &s) {
@RESPONSE@
L10050b: return 0x10050bu;
@BOUNCE@
L1006af: return 0x1006afu;
}

static void verify(const Json &row) {
    const auto &input = row.at("input");
    const auto &expected = row.at("expected");
    Memory memory;
    memory.put(stack_address + 0x14u, row_address);
    memory.put(stack_address + 0x238u, incoming_address);
    memory.put(row_address + 0x50u, input.at("parallel_friction_bits"));
    memory.put(row_address + 0x54u, input.at("perpendicular_friction_bits"));
    memory.put(projectile_address + 0x188u, input.at("projectile_scale_bits"));
    memory.vector(collision_address + 0x28u, input.at("normal_bits"));
    memory.vector(incoming_address, input.at("incoming_bits"));
    memory.vector(accumulator_address, input.at("accumulator_bits"));

    const auto &expected_stores = expected.at("stores");
    Memory expected_memory = memory;
    std::size_t next_store = 0;
    const SourcePhysicsContactRecordObserver observe = [&](const auto &store) {
        const auto &want = expected_stores.at(next_store++);
        const auto name = want.at("region").get<std::string>();
        const auto base = name == "stack" ? stack_address :
                          name == "projectile" ? projectile_address :
                          name == "incoming" ? incoming_address : accumulator_address;
        const auto address = base + want.at("offset").get<std::uint32_t>();
        const auto value = want.at("bits").get<std::uint32_t>();
        std::uint32_t before{}, written{};
        if (store.before.size() != 4 || store.written.size() != 4)
            throw std::runtime_error("Ricochet changed the original store width");
        std::memcpy(&before, store.before.data(), 4);
        std::memcpy(&written, store.written.data(), 4);
        if (store.address != address || store.instruction != want.at("pc") ||
            before != expected_memory.get(address) || written != value)
            throw std::runtime_error("Ricochet ordered store differs at index " + std::to_string(next_store-1));
        expected_memory.put(address, value);
    };

    std::vector<std::uint32_t> trace;
    SourcePhysicsWorldRuntimeServices services;
    services.instruction = [&](std::uint32_t pc) { trace.push_back(pc); };
    SourcePhysicsContactRuntimeAbi abi{};
    abi.gp = input.at("gp");
    abi.xmm = input.at("xmm");
    abi.eflags = input.at("flags");
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{0x027fu, input.at("mxcsr")};
    WorldState state{memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    const auto fault = row.contains("stop_before_pc");
    if (fault)
        memory.fault_address = row.at("write_address").get<std::uint32_t>();
    std::uint32_t exit = 0;
    try {
        exit = prepared_branch(state);
    } catch (const DeliberateStoreFault &) {
        if (!fault || trace.empty() || trace.back() != row.at("stop_before_pc"))
            throw std::runtime_error("Ricochet faulted at the wrong instruction");
        trace.pop_back();
    }
    const auto after = state.save();
    if (exit != (fault ? 0u : 0x10050bu) ||
        next_store != expected_stores.size() || Json(trace) != expected.at("trace"))
        throw std::runtime_error("Ricochet source control flow differs");
    if (memory.bank != expected_memory.bank)
        throw std::runtime_error("Ricochet retained memory differs");
    if (Json(after.gp) != expected.at("gp"))
        throw std::runtime_error("Ricochet GP register file differs: " + Json(after.gp).dump());
    if (Json(after.xmm) != expected.at("xmm"))
        throw std::runtime_error("Ricochet XMM lanes differ: " + Json(after.xmm).dump());
    if (after.eflags != expected.at("flags"))
        throw std::runtime_error("Ricochet EFLAGS differ");
    if (after.floating_point->mxcsr != expected.at("mxcsr"))
        throw std::runtime_error("Ricochet MXCSR differs: native " + std::to_string(after.floating_point->mxcsr) +
                                 ", reference " + expected.at("mxcsr").dump());
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream stream(argv[1]);
    const auto document = Json::parse(stream);
    const auto &cases = document.at("cases");
    std::size_t stores = 0, instructions = 0;
    for (std::size_t index = 0; index < cases.size(); ++index) {
        const auto &row = cases.at(index);
        try {
            verify(row);
        } catch (const std::exception &error) {
            std::cerr << "case " << index << " " << row.value("rifle", "control") << " "
                      << row.at("geometry") << ": " << error.what() << '\n';
            return 1;
        }
        stores += row.at("expected").at("stores").size();
        instructions += row.at("expected").at("trace").size();
    }
    const auto &fault = document.at("store_fault_checkpoint");
    try {
        verify(fault);
    } catch (const std::exception &error) {
        std::cerr << "mid-branch store fault: " << error.what() << '\n';
        return 1;
    }
    std::cout << Json{{"cases", cases.size()}, {"instructions", instructions}, {"stores", stores},
                       {"store_fault_pc", fault.at("stop_before_pc")},
                       {"store_fault_published_prefix", fault.at("expected").at("stores").size()},
                       {"memory_bytes_per_case", Memory{}.bank.size()}}.dump() << '\n';
}
'''


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def branch(text, entry, exit):
    result, = re.findall(rf'^L{entry}:[\s\S]*?(?=^L{exit}:)', text, re.M)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--original', type=Path, required=True)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    assert scratch.is_dir()
    original = args.original.resolve()
    data = json.loads(original.read_text())
    assert data['original_xbe_sha256'] == NEW_PIN and len(data['cases']) == 64
    assert not data['instruction_patches'] and not data['supplied_callees']
    assert data['hardware']['verified_memory_gp_xmm_eflags_cases'] == 64
    assert data['fault_hardware']['verified_memory_gp_xmm_eflags_cases'] == 1

    sources = {name: digest(ROOT / name) for name in (SUPPORT, HEADER, SPECIALIZER, BINDING)}
    specializer = scratch / 'specializer.py'
    specializer.write_bytes((ROOT / SPECIALIZER).read_bytes())
    assert digest(specializer) == sources[SPECIALIZER]
    prepared = scratch / 'physics_live_support_tu15.cpp'
    launcher = ('import sys; from pathlib import Path; copy = sys.argv.pop(1); real = sys.argv.pop(1); '
                'sys.path.insert(0,str(Path(real).parent)); '
                'exec(compile(Path(copy).read_bytes(), real, "exec"), {"__name__":"__main__","__file__":real})')
    command = [sys.executable, '-B', '-c', launcher, str(specializer), str(ROOT / SPECIALIZER),
               '--source', SUPPORT, '--output', str(prepared)]
    subprocess.run(command, cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
    text = prepared.read_text()
    receipt = json.loads(prepared.with_suffix('.operands.json').read_text())
    assert receipt['specialized_sha256'] == digest(prepared)
    assert receipt['native_spatial_owners'].count('100418') == 1
    response = branch(text, '100406', '10050b')
    bounce = branch(text, '1006a5', '1006af')
    assert 'apply(s, halo2::native_projectile_ricochet_tu15::Response::bounce_dud);' in response
    assert 'apply(s, halo2::native_projectile_ricochet_tu15::Response::bounce);' in bounce

    src = scratch / 'verify.cpp'
    src.write_text(PROBE.replace('@RESPONSE@', response).replace('@BOUNCE@', bounce))
    binary = scratch / 'verify'
    flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
             '-fmax-errors=3', '-Iinclude', '-Isrc']
    compile_command = [args.compiler, *flags, str(src), '-o', str(binary)]
    subprocess.run(compile_command, cwd=ROOT, check=True)
    result = json.loads(subprocess.check_output([str(binary), str(original)], cwd=ROOT, text=True))
    assert all(digest(ROOT / name) == sha256 for name, sha256 in sources.items() if name != SPECIALIZER)
    result.update(passed=True, compiler=args.compiler, source_sha256=sources,
                  specializer_matches_current=digest(ROOT / SPECIALIZER) == sources[SPECIALIZER],
                  reference_sha256=digest(original), original_xbe_sha256=NEW_PIN,
                  candidate_prepared_sha256=digest(prepared), fixture_sha256=digest(src),
                  source_commands=[command, compile_command], scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result))


if __name__ == '__main__':
    main()
