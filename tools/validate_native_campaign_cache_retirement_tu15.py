#!/usr/bin/env python3
"""Compare unchanged TU1.5 cache retirement at provider and REP boundaries."""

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
from validate_native_campaign_game_exit_tu15 import COMPARE as EXIT_COMPARE, REG_INDEX, REGS


ROOT = Path(__file__).resolve().parents[1]
HEADER = 'src/campaign/native_campaign_cache_retirement_tu15.hpp'
EXIT_TOOL = 'tools/validate_native_campaign_game_exit_tu15.py'
STOP, STACK = 0x3000000, 0x100f000
MAP_EXIT, CACHE_EXIT, REP = 0x11e580, 0x125570, 0x1255a8
BODIES = {
    MAP_EXIT: (0x11e5b6, '8b03368e8c1d3b82f9782d078ffcbef4f092ab07bbc8a52497dd177fae0d3610'),
    CACHE_EXIT: (0x1255be, '7866fbe62a68db9b650122bd7ea75dd081156f163ce2171661d071200c4fb85d'),
}
SLOT, TABLE, CACHE_WORDS = 0x569af0, 0x556590, 0x200
CALLS = {0x1919d9: (MAP_EXIT, 0x1919de), 0x11e580: (CACHE_EXIT, 0x11e585),
         0x125579: (0x1a3ca0, 0x12557e), 0x125589: (0x21b710, 0x12558e)}
PROVIDERS = {0x1a3ca0, 0x21b710}
STAGES = {'game_exit_call': 0x1919d9, 'map_exit': MAP_EXIT, 'cache_exit': CACHE_EXIT,
          'finish_handle_retirement': 0x12557e, 'clear_cache_tables': 0x12558e,
          'clear_map_bindings': 0x11e585}


def authenticate(image, code):
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    for owner, (end, digest) in BODIES.items():
        assert hashlib.sha256(image.read(owner, end - owner)).hexdigest() == digest
    for site, (owner, resume) in CALLS.items():
        op = code.at(site)
        assert op.mnemonic == 'call' and op.operands[0].imm == owner and site + op.size == resume
    assert code.at(0x191b46).operands[0].imm == CACHE_EXIT
    assert code.at(REP).bytes.hex() == 'f3ab'


def fixture(stage, seed, *, handle=0xffffffff, fault=None):
    stack = STACK + seed % 16
    flags = 0x202 | (0x401 if seed & 1 else 0)
    gp = [0x8fd21220 + seed * 0x123 + i * 0x135 for i in range(8)]
    gp[4] = stack
    stack_words = { 'clear_cache_tables': [0x98125e11, 0x11e585, STOP],
                    'finish_handle_retirement': [0x11e585, STOP] }.get(stage, [STOP])
    begin, end = TABLE - 4 * CACHE_WORDS, TABLE + 4 * CACHE_WORDS + 8
    pattern = bytes((i + seed * 53) % 255 + 1 for i in range(end - begin))
    banks = {begin: pattern, SLOT: struct.pack('<I', handle), 0x4f0414: bytes.fromhex('952631ad'),
             0x474c20: bytes.fromhex('e2a71de1ac7b543f'), 0x4ecc0c: b'\x98' * 24,
             stack - 0x80: b'\x96' * 0x80 + struct.pack(f'<{len(stack_words)}I', *stack_words) + bytes(16)}
    name = f'{stage}_{seed}_{handle:x}'
    if fault:
        name += f'_fault_{fault[0]:x}_{fault[1]}'
    return dict(name=name, stage=stage, gp=gp, flags=flags, banks=banks, fault=fault)


def corpus():
    for seed in range(8):
        for stage in ('game_exit_call', 'map_exit', 'cache_exit'):
            for handle in (0xffffffff, seed * 0xffaa435):
                yield fixture(stage, seed, handle=handle)
        yield fixture('finish_handle_retirement', seed, handle=0x127baf21)
        yield fixture('clear_cache_tables', seed)
        yield fixture('clear_map_bindings', seed)
    for seed in (0, 1):
        for index in (0, 1, 128, 511):
            yield fixture('clear_cache_tables', seed, fault=(REP, index, True))
        for site in (0x12559c, 0x1255a2, 0x1255aa, 0x1255b0, 0x1255b6, 0x11e59a):
            yield fixture('clear_cache_tables', seed, fault=(site, 0, True))
        yield fixture('finish_handle_retirement', seed, handle=0x127baf21, fault=(0x12557e, 0, True))
        yield fixture('cache_exit', seed, fault=(CACHE_EXIT, 0, False))


def capture(cpu, image, code, case):
    gp, banks, fault = case['gp'], case['banks'], case['fault']
    for address, value in banks.items():
        cpu.write(address, value)
    cpu.prepare(STAGES[case['stage']], gp[4], dict(zip(REGS, gp, strict=True), eflags=case['flags']))
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    regs = cpu.registers()
    stores, sites, calls, steps = [], [], [], 0
    stopped_child, fault_address = None, None

    def frame():
        fp = ctypes.create_string_buffer(512)
        cpu.trace(14, 0, ctypes.addressof(fp))
        x87, status = struct.unpack_from('<HH', fp.raw)
        mxcsr, = struct.unpack_from('<I', fp.raw, 24)
        return dict(gp=[getattr(regs, name) & 0xffffffff for name in REGS], flags=regs.eflags,
                    fp=[x87, status, mxcsr], xmm=fp.raw[160:288].hex())

    before = frame()
    repetitions = 0
    while regs.rip != STOP:
        pc = regs.rip
        op = code.at(pc)
        assert cpu.read(pc, op.size) == image.read(pc, op.size)
        assert steps < 600, (case['name'], hex(pc))
        if not sites or sites[-1] != pc:
            sites.append(pc)
        addresses = [(regs.rsp - 4, 4)] if op.mnemonic in ('call', 'push') else []
        if pc == REP:
            addresses = [(regs.rdi, 4)]
        else:
            for operand in op.operands:
                if operand.type == 3 and operand.access & 2:
                    mem = operand.mem
                    register = lambda key: getattr(regs, REG_INDEX[op.reg_name(key)]) if key else 0
                    addresses.append(((register(mem.base) + register(mem.index) * mem.scale + mem.disp) & 0xffffffff,
                                      operand.size))
        if fault and pc == fault[0] and (pc != REP or repetitions == fault[1]):
            fault_address = addresses[0][0] if fault[2] else SLOT
            break
        preimage = [(at, width, cpu.read(at, width)) for at, width in addresses]
        cpu.trace(9)
        regs = cpu.wait_stop()
        steps += 1
        if pc == REP:
            repetitions += 1
        stores.extend([pc, at, old.hex(), cpu.read(at, width).hex()] for at, width, old in preimage)
        if pc in CALLS:
            owner, resume = CALLS[pc]
            assert regs.rip == owner and cpu.read(regs.rsp, 4) == struct.pack('<I', resume)
            if owner in PROVIDERS:
                calls.append(dict(site=pc, owner=owner, args=cpu.read(regs.rsp, 12).hex(), **frame()))
                stopped_child = owner
                break
        if regs.rip == 0x1919de:
            raise AssertionError('The independent game-exit call prefix must stop at a real provider')
    return {**case, 'banks': [[at, old.hex(), cpu.read(at, len(old)).hex()] for at, old in banks.items()],
            'before': before, 'after': frame(), 'stores': stores, 'instructions': sites, 'calls': calls,
            'terminal_child': stopped_child, 'fault_address': fault_address, 'rep_words': repetitions,
            'original_steps': steps, 'flag_mask': 0xcd5 if stopped_child == 0x1a3ca0 or fault and fault[0] == 0x12557e else 0xcc5}


# Reuse the direct GameExit fixture's representation, frame comparison, and
# byte decoder. The cache probe adds provider-stop and REP-specific memory faults.
COMPARE_PREFIX = EXIT_COMPARE.split('class Memory final', 1)[0].replace(
    '#include "campaign/native_campaign_game_exit_tu15.hpp"\n#include "campaign/native_campaign_map_retirement_tu15.hpp"',
    '#include "campaign/native_campaign_cache_retirement_tu15.hpp"').replace(
    'namespace exit_game = native_campaign_game_exit_tu15;',
    'namespace cache_exit = native_campaign_cache_retirement_tu15;')
FRAME_COMPARE = EXIT_COMPARE.split('void check_frame(', 1)[1].split('unsigned compare(', 1)[0]
COMPARE = COMPARE_PREFIX + 'void check_frame(' + FRAME_COMPARE + r'''
struct ChildBoundary { std::uint32_t owner; };
struct MemoryFault {};

class Memory final : public SourcePhysicsContactMemory {
public:
    Memory(std::uint32_t &site, const json &fixture) : site_(site), fixture_(fixture) {}
    std::map<std::uint32_t, std::vector<std::byte>> banks;

    void read(std::uint32_t address, std::span<std::byte> bytes) const override {
        fault(address, false);
        const auto base = locate(address, bytes.size());
        std::ranges::copy(std::span(banks.at(base)).subspan(address - base, bytes.size()), bytes.begin());
    }

    void write(std::uint32_t address, std::span<const std::byte> bytes) override {
        fault(address, true);
        const auto base = locate(address, bytes.size());
        std::ranges::copy(bytes, banks.at(base).begin() + (address - base));
    }

private:
    std::uint32_t &site_;
    const json &fixture_;

    void fault(std::uint32_t address, bool is_write) const {
        const auto &expected = fixture_.at("fault");
        if (!expected.is_null() && expected[0] == site_ && expected[2] == is_write &&
            fixture_.at("fault_address") == address) throw MemoryFault{};
    }

    std::uint32_t locate(std::uint32_t address, std::size_t width) const {
        const auto it = banks.upper_bound(address);
        if (it == banks.begin() || std::uint64_t(address - std::prev(it)->first) + width > std::prev(it)->second.size())
            throw std::runtime_error("Unbacked native cache field " + std::to_string(address));
        return std::prev(it)->first;
    }
};

unsigned compare(const json &fixture) {
    const auto stage = fixture.at("stage").get<std::string>();
    std::uint32_t pc{};
    Memory memory(pc, fixture);
    for (const auto &bank : fixture.at("banks")) memory.banks.emplace(bank.at(0), unhex(bank.at(1)));
    auto writes = json::array(), instructions = json::array();
    SourcePhysicsContactRecordObserver observer = [&](const auto &store) {
        writes.push_back(json::array({store.instruction, store.address, hex(store.before), hex(store.written)}));
    };
    SourcePhysicsContactRuntimeServices services;
    services.instruction = [&](std::uint32_t site) { pc = site; instructions.push_back(site); };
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
            throw std::runtime_error("Native cache retirement called the wrong child");
        check_frame(child.save(), expected, 0xcd5u);
        std::array<std::byte, 12> frame;
        memory.read(child.gp[4], frame);
        if (hex(frame) != expected.at("args").get<std::string>())
            throw std::runtime_error("Native cache-retirement child arguments differ");
        throw ChildBoundary{owner};
    };

    json stopped;
    bool fault{};
    try {
        cache_exit::CacheRetirement controller(state, dispatch);
        if (stage == "game_exit_call") {
            state.instruction_literal(0x1919d9u);
            state.push(0x1919d9u, 0x1919deu);
            controller.run();
        } else if (stage == "map_exit") controller.run();
        else if (stage == "cache_exit") controller.retire_cache();
        else if (stage == "finish_handle_retirement") {
            controller.finish_handle_retirement();
            controller.retire_physical_backing();
        } else if (stage == "clear_cache_tables") {
            controller.clear_cache_tables();
            controller.clear_map_bindings();
        } else if (stage == "clear_map_bindings") controller.clear_map_bindings();
        else throw std::runtime_error("Missing declared cache-retirement continuation");
    } catch (const ChildBoundary &edge) {
        stopped = edge.owner;
    } catch (const MemoryFault &) {
        fault = true;
    }
    if (stopped != fixture.at("terminal_child") || fault != !fixture.at("fault").is_null() ||
        next_call != fixture.at("calls").size() || instructions != fixture.at("instructions") || writes != fixture.at("stores"))
        throw std::runtime_error("Native cache-retirement path/store observations differ");
    check_frame(state.save(), fixture.at("after"), fixture.at("flag_mask"));
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(2)))
            throw std::runtime_error("Native cache-retirement final memory differs");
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
    std::cout << rows.size() << " physical cache stages and " << stores << " ordered native stores match\n";
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    names = (HEADER, EXIT_TOOL, 'tools/validate_native_campaign_cache_retirement_tu15.py',
             'tools/original_audio_cpu.py')
    pins = {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in names}
    image = Xbe(NEW_DEFAULT)
    code = _Code(image, '.text')
    authenticate(image, code)
    with OriginalAudioCpu(image, scratch / 'original.elf', 0x27f, 0x1f80) as cpu:
        rows = [capture(cpu, image, code, case) for case in corpus()]
    parent_sites = {op.address for owner, (end, _) in BODIES.items()
                    for op in code.md.disasm(image.read(owner, end - owner), owner)}
    observed_sites = {pc for row in rows for pc in row['instructions'] if pc != 0x1919d9}
    assert observed_sites == parent_sites, sorted(parent_sites - observed_sites)
    source, fixtures = scratch / 'compare.cpp', scratch / 'cases.json'
    source.write_text(COMPARE)
    fixtures.write_text(json.dumps(rows, separators=(',', ':')))
    results, commands = {}, []
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-Iinclude', '-Isrc', str(source), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-omit-frame-pointer'))
        commands.append(command)
        subprocess.run(command, cwd=ROOT, check=True)
        results[compiler] = subprocess.check_output([binary, fixtures], text=True).strip()
        print(results[compiler], flush=True)
    assert all(hashlib.sha256((ROOT / name).read_bytes()).hexdigest() == pin for name, pin in pins.items())
    report = dict(passed=True, original_sha256=NEW_PIN, original_body_spans=BODIES, actual_call_edges=CALLS,
                  additional_cache_caller=0x191b46, stage_counts=Counter(row['stage'] for row in rows),
                  observed_controller_sites=[hex(pc) for pc in sorted(observed_sites)],
                  child_boundaries=Counter(row['terminal_child'] for row in rows if row['terminal_child']),
                  declared_memory_fault_prefixes=sum(bool(row['fault']) for row in rows),
                  complete_rep_passes=sum(row['rep_words'] == CACHE_WORDS for row in rows),
                  rep_words=sum(row['rep_words'] for row in rows),
                  reverse_rep_words=sum(row['rep_words'] for row in rows if row['flags'] & 0x400),
                  ordered_stores=sum(len(row['stores']) for row in rows),
                  original_instruction_steps=sum(row['original_steps'] for row in rows),
                  compilers=results, commands=commands, address_undefined_sanitizers=args.sanitizers,
                  external_callee_results_supplied=False, original_instructions_patched=False,
                  production_binding_qualified=False, source_sha256=pins, owned_scratch=str(scratch),
                  retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
