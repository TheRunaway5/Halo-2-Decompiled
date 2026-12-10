#!/usr/bin/env python3
"""Compare native TU1.5 map phase preparation against unchanged original i386."""

import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, ROOT, RETURN, STACK,
    Xbe, _Code, destinations, frame,
)


HEADER = 'src/campaign/native_campaign_map_phase_preparation_tu15.hpp'
ENTRY, END = 0x191a10, 0x191a50
BODY_PIN = '3ad9f10ea0c41ad3fc989623736dcf396747eefe50079cf6437382c243f3b863'
PARTITION_DEPTH, RESOURCE_PHASE = 0x4f2cf0, 0x4f9b64
PREFIX, CALL, RESUME = 0x1918c7, 0x1918c9, 0x1918ce
READER_CALL, READER, READER_RESUME = 0x1918d0, 0x1252e0, 0x1918d5
CLONE_SITES = (0x191a1e, 0x191a23, 0x191a2a, 0x191a31, 0x191a34, 0x191a39, 0x191a40, 0x191a47)
OVERLAPS = {
    0x191ef0: (0x191ef0, 0x191ef5, 0x191efc, 0x191f03, 0x191f06, 0x191f0b, 0x191f12, 0x191f1a),
    0x191c50: (0x191c50, 0x191c55, 0x191c5c, 0x191c63, 0x191c66, 0x191c6b, 0x191c72, 0x191c79),
}


def authenticate(image, code):
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    assert hashlib.sha256(image.read(ENTRY, END - ENTRY)).hexdigest() == BODY_PIN
    assert code.at(PREFIX).bytes.hex() == '32c0'
    assert code.at(CALL).bytes.hex() == 'e842010000' and code.at(CALL).operands[0].imm == ENTRY
    assert code.at(READER_CALL).bytes.hex() == 'e80b3af9ff' and code.at(READER_CALL).operands[0].imm == READER
    assert code.at(0x191a4d).bytes.hex() == 'c3'
    for sites in OVERLAPS.values():
        for main, related in zip(CLONE_SITES, sites, strict=True):
            assert code.at(main).bytes == code.at(related).bytes
    assert code.at(0x191f19).bytes.hex() == '53'


def step(cpu, registers, code):
    op = code.at(registers.rip)
    assert cpu.read(op.address, op.size) == op.bytes
    cpu.trace(9)
    return cpu.wait_stop()


def capture(cpu, code, low_byte, depth, seed, through_caller):
    stack = STACK - 4 * (seed % 4)
    gp = [0xa0928231 + seed * 0x10223 + i * 0x5513 for i in range(8)]
    gp[0] = (gp[0] & 0xffffff00) | low_byte
    gp[4] = stack
    phase = (0, 1, 2, 5, 0xa8bef325)[seed % 5]
    partition = [depth] + [0x8371baf2 + i * 0xc2d + seed * 0x57 for i in range(14)]
    banks = {
        stack - 32: bytes(range(32)) + struct.pack('<I', RETURN) + bytes(range(12)),
        PARTITION_DEPTH: struct.pack('<15I', *partition),
        RESOURCE_PHASE: struct.pack('<I', phase),
    }
    for address, raw in banks.items():
        cpu.write(address, raw)
    initial = dict(zip(REGS, gp, strict=True))
    initial['eflags'] = 0xed7 if seed & 1 else 0x202
    cpu.prepare(PREFIX if through_caller else ENTRY, stack, initial)
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    registers = cpu.registers()
    if through_caller:
        registers = step(cpu, registers, code)
        assert registers.rip == CALL and registers.rax == gp[0] & 0xffffff00
        registers = step(cpu, registers, code)
        assert registers.rip == ENTRY and registers.rsp == stack - 4
        assert cpu.read(registers.rsp, 4) == struct.pack('<I', RESUME)
    before, instructions, stores = frame(cpu, registers), [], []
    starts = {address: cpu.read(address, len(raw)) for address, raw in banks.items()}
    stop = RESUME if through_caller else RETURN
    while registers.rip != stop:
        pc = registers.rip
        assert ENTRY <= pc < END and len(instructions) < 12
        instructions.append(pc)
        pending = [(at, n, cpu.read(at, n)) for at, n in destinations(code.at(pc), registers)]
        registers = step(cpu, registers, code)
        stores.extend([pc, at, old.hex(), cpu.read(at, n).hex()] for at, n, old in pending)
    after = frame(cpu, registers)
    assert registers.rsp == before['gp'][4] + 4
    assert cpu.read(RESOURCE_PHASE, 4) == bytes.fromhex('01000000')
    if through_caller or low_byte == 0:
        partition[3 + depth + 1] = partition[3 + depth]
        partition[8 + depth + 1] = partition[8 + depth]
        partition[0] = depth + 1
        assert [store[0] for store in stores] == [0x191a12, 0x191a2a, 0x191a40, 0x191a47]
    else:
        assert [store[0] for store in stores] == [0x191a12]
    assert cpu.read(PARTITION_DEPTH, len(banks[PARTITION_DEPTH])) == struct.pack('<15I', *partition)
    captures = [[address, raw.hex(), cpu.read(address, len(raw)).hex()] for address, raw in starts.items()]
    if through_caller:
        registers = step(cpu, registers, code)
        assert registers.rip == READER_CALL and registers.rax == gp[6]
        registers = step(cpu, registers, code)
        assert registers.rip == READER and cpu.read(registers.rsp, 4) == struct.pack('<I', READER_RESUME)
    name = f'{"caller" if through_caller else "direct"}_AL_{low_byte:02x}_depth_{depth:08x}_seed_{seed}'
    return dict(name=name, before=before, after=after, banks=captures, instructions=instructions,
                stores=stores, through_caller=through_caller, low_byte=before['gp'][0] & 0xff)


COMPARE = COMPARE_PREFIX.replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"',
    '#include "campaign/native_campaign_map_phase_preparation_tu15.hpp"').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;',
    'namespace preparation = native_campaign_map_phase_preparation_tu15;') + r'''
unsigned compare(const json &fixture) {
    Memory memory;
    for (const auto &bank : fixture.at("banks")) memory.banks.emplace(bank.at(0), unhex(bank.at(1)));
    auto writes = json::array(), instructions = json::array();
    SourcePhysicsContactRecordObserver observer = [&](const auto &store) {
        writes.push_back(json::array({store.instruction, store.address, hex(store.before), hex(store.written)}));
    };
    SourcePhysicsContactRuntimeServices services;
    services.instruction = [&](std::uint32_t site) { instructions.push_back(site); };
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

    preparation::prepare_map_phase(state);
    if (instructions != fixture.at("instructions") || writes != fixture.at("stores"))
        throw std::runtime_error("Map preparation instruction or store observations differ");
    check_frame(state.save(), fixture.at("after"), 0xec5u);
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(2)))
            throw std::runtime_error("Map preparation final memory differs");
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
    std::cout << rows.size() << " physical phase preparations and " << stores << " ordered stores match\n";
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    files = (
        HEADER, 'tools/validate_native_campaign_map_phase_preparation_tu15.py',
        'tools/validate_native_campaign_menu_local_users_tu15.py', 'tools/validate_native_campaign_game_exit_tu15.py',
        'tools/original_audio_cpu.py', 'src/physics/runtime/physics_step_internal.hpp',
        'src/physics/runtime/physics_world_runtime_internal.hpp',
    )
    pins = {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in files}
    image = Xbe(NEW_DEFAULT)
    code = _Code(image, '.text')
    authenticate(image, code)
    direct_inputs = [(low, depth, False)
                     for low in (0, 1, 2, 0x40, 0x7f, 0x80, 0xfe, 0xff)
                     for depth in range(4)]
    direct_inputs.extend((low, 0xffffffff, False) for low in (1, 0x80, 0xff))
    caller_inputs = [(low, depth, True) for low in (1, 0x80, 0xff) for depth in range(4)]
    with OriginalAudioCpu(image, scratch / 'original.elf', 0x27f, 0x1f80) as cpu:
        rows = [capture(cpu, code, low, depth, seed, caller)
                for seed, (low, depth, caller) in enumerate(direct_inputs + caller_inputs)]
    covered = {pc for row in rows for pc in row['instructions']}
    assert covered == {op.address for op in code.md.disasm(image.read(ENTRY, END - ENTRY), ENTRY)
                       if op.mnemonic != 'int3'}
    source, fixtures = scratch / 'compare.cpp', scratch / 'cases.json'
    source.write_text(COMPARE)
    fixtures.write_text(json.dumps(rows, separators=(',', ':')))
    compilers, commands = {}, []
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-Iinclude', '-Isrc', str(source), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-omit-frame-pointer'))
        commands.append(command)
        subprocess.run(command, cwd=ROOT, check=True)
        compilers[compiler] = subprocess.check_output([binary, fixtures], text=True).strip()
        print(compilers[compiler], flush=True)
    assert all(hashlib.sha256((ROOT / name).read_bytes()).hexdigest() == pin for name, pin in pins.items())
    report = dict(passed=True, original_sha256=NEW_PIN, body=[ENTRY, END], body_sha256=BODY_PIN,
                  physical_returns=len(rows), direct_entries=len(direct_inputs), actual_caller_frames=len(caller_inputs),
                  actual_caller_edge=[CALL, ENTRY, RESUME], original_following_edge=[READER_CALL, READER, READER_RESUME],
                  original_following_edge_entered=True, original_following_edge_body_executed=False,
                  all_executable_sites=[hex(pc) for pc in sorted(covered)],
                  ordered_stores=sum(len(row['stores']) for row in rows),
                  branch_cases=Counter('opens_partition' if row['low_byte'] == 0 else 'publishes_phase_only' for row in rows),
                  partition_clone_overlaps={hex(owner): list(zip(CLONE_SITES, sites, strict=True))
                                             for owner, sites in OVERLAPS.items()},
                  temporary_cache_probe_saves_ebx_before_depth_publication=0x191f19,
                  address_undefined_sanitizers=args.sanitizers, compilers=compilers, commands=commands,
                  source_sha256=pins, production_binding_qualified=False, original_instructions_patched=False,
                  owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
