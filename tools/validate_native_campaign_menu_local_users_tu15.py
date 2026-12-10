#!/usr/bin/env python3
"""Compare the TU1.5 menu local-user controller around its genuine providers."""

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
HEADER = 'src/campaign/native_campaign_menu_local_users_tu15.hpp'
EXIT_TOOL = 'tools/validate_native_campaign_game_exit_tu15.py'
ENTRY, END, RETURN = 0x13b120, 0x13b2e0, 0x3000000
BODY_PIN = '8b00c7e576f93f3641bad1e90eb45f192ea5aa486bf6391802608babc9acf573'
OPTIONS, STACK, CONTROLLERS, REP = 0x1003000, 0x100f000, 0x4f2a9c, 0x13b225
COMPARATOR, EMPTY_NAME = 0x13b0e0, 0x45c7cc
EDGES = {0x13b20c: (0x32b560, 0x13b211, 20), 0x13b28f: (0x32a8ed, 0x13b294, 16)}
STAGES = {ENTRY: 'entry', 0x13b211: 'after_sort', 0x13b294: 'after_name_copy'}
CALLERS = {0x191f99: 'e88291faff', 0x19202d: 'e8ee90faff'}


def authenticate(image, code):
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    assert hashlib.sha256(image.read(ENTRY, END - ENTRY)).hexdigest() == BODY_PIN
    for site, (target, resume, _) in EDGES.items():
        operation = code.at(site)
        assert operation.mnemonic == 'call' and operation.operands[0].imm == target
        assert site + operation.size == resume
    for site, expected in CALLERS.items():
        operation = code.at(site)
        assert operation.bytes.hex() == expected and operation.operands[0].imm == ENTRY
    assert code.at(REP).bytes.hex() == 'f3ab'
    assert code.at(0x13b2dd).bytes.hex() == 'c20800'
    assert image.read(EMPTY_NAME, 2) == bytes(2)


def inputs(count, mask, mode, seed):
    stack = STACK - (seed % 4) * 4
    gp = [0x8fd21220 + seed * 0x123 + i * 0x135 for i in range(8)]
    gp[4] = stack
    pattern = lambda width: bytes((i + seed * 53) % 255 + 1 for i in range(width))
    options = struct.pack('<I', mode) + pattern(0x11b0 - 4)
    stack_bytes = pattern(0x400) + struct.pack('<IiI', RETURN, count, OPTIONS) + pattern(0x30)
    controls = struct.pack('<4I', *(0x91e27000 + i if mask & (1 << i) else 0 for i in range(4)))
    return gp, {OPTIONS: options, stack - 0x400: stack_bytes, CONTROLLERS: controls}


def frame(cpu, registers):
    fp = ctypes.create_string_buffer(512)
    cpu.trace(14, 0, ctypes.addressof(fp))
    x87, status = struct.unpack_from('<HH', fp.raw)
    mxcsr, = struct.unpack_from('<I', fp.raw, 24)
    return dict(gp=[getattr(registers, name) & 0xffffffff for name in REGS],
                flags=registers.eflags, fp=[x87, status, mxcsr], xmm=fp.raw[160:288].hex())


def destinations(operation, registers):
    if operation.address == REP:
        return [(registers.rdi, 4)]
    if operation.mnemonic in ('call', 'push'):
        return [(registers.rsp - 4, 4)]
    addresses = []
    for operand in operation.operands:
        if operand.type == 3 and operand.access & 2:
            mem = operand.mem
            gp = lambda key: getattr(registers, REG_INDEX[operation.reg_name(key)]) if key else 0
            addresses.append(((gp(mem.base) + gp(mem.index) * mem.scale + mem.disp) & 0xffffffff,
                              operand.size))
    return addresses


def execute_provider(cpu, image, code, registers, target, resume):
    operation = code.at(target)
    assert cpu.read(target, operation.size) == image.read(target, operation.size)
    is_sort = target == 0x32b560
    cpu.trace(6, cpu.debug_offset, resume)
    cpu.trace(6, cpu.debug_offset + 8, COMPARATOR)
    cpu.trace(6, cpu.debug_offset + 7 * 8, 5 if is_sort else 1)
    hits = 0
    while registers.rip != resume:
        cpu.trace(7)
        registers = cpu.wait_stop()
        if registers.rip == COMPARATOR and is_sort:
            comparator = code.at(COMPARATOR)
            assert cpu.read(COMPARATOR, comparator.size) == image.read(COMPARATOR, comparator.size)
            hits += 1
            assert hits <= 12
        else:
            assert registers.rip == resume, hex(registers.rip)
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    return registers, hits


def capture(cpu, image, code, count, mask, mode, seed):
    gp, banks = inputs(count, mask, mode, seed)
    for address, value in banks.items():
        cpu.write(address, value)
    cpu.prepare(ENTRY, gp[4], dict(zip(REGS, gp, strict=True)))
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    registers = cpu.registers()
    rows, providers = [], []
    case = f'count_{count}_controllers_{mask:x}_mode_{mode}'
    sorted_slots = None
    while registers.rip != RETURN:
        entry = registers.rip
        before, starts = frame(cpu, registers), {at: cpu.read(at, len(raw)) for at, raw in banks.items()}
        sites, stores, steps, provider = [], [], 0, None
        while registers.rip != RETURN:
            pc = registers.rip
            operation = code.at(pc)
            assert ENTRY <= pc < END and cpu.read(pc, operation.size) == operation.bytes
            assert steps < 1200, (case, hex(pc))
            if not sites or sites[-1] != pc:
                sites.append(pc)
            pending = [(at, n, cpu.read(at, n)) for at, n in destinations(operation, registers)]
            cpu.trace(9)
            registers = cpu.wait_stop()
            steps += 1
            stores.extend([pc, at, old.hex(), cpu.read(at, n).hex()] for at, n, old in pending)
            if pc in EDGES:
                target, resume, args_size = EDGES[pc]
                args = cpu.read(registers.rsp, args_size)
                assert registers.rip == target and struct.unpack_from('<I', args)[0] == resume
                provider = dict(site=pc, target=target, args=args.hex())
                break
        rows.append(dict(name=f'{case}_{len(rows)}_{STAGES[entry]}', stage=STAGES[entry],
                         before=before, after=frame(cpu, registers), sites=sites, stores=stores,
                         steps=steps, provider=provider,
                         banks=[[at, raw.hex(), cpu.read(at, len(raw)).hex()] for at, raw in starts.items()]))
        if provider is None:
            break
        arguments = bytes.fromhex(provider['args'])
        argument_pointer, = struct.unpack_from('<I', arguments, 4)
        if target == 0x32b560:
            assert struct.unpack_from('<III', arguments, 8) == (4, 4, COMPARATOR)
            original_slots = struct.unpack('<4i', cpu.read(argument_pointer, 16))
        else:
            assert struct.unpack_from('<II', arguments, 8) == (EMPTY_NAME, 0x1f)
        registers, hits = execute_provider(cpu, image, code, registers, target, resume)
        provider_report = dict(site=pc, target=target, resume=resume, comparator_calls=hits)
        if target == 0x32b560:
            sorted_slots = struct.unpack('<4i', cpu.read(argument_pointer, 16))
            assert sorted_slots == tuple(sorted(original_slots, key=lambda slot: 4 if slot == -1 else slot))
            provider_report['original_slots'] = original_slots
            provider_report['sorted_slots'] = sorted_slots
        else:
            assert cpu.read(argument_pointer, 0x1f * 2) == bytes(0x1f * 2)
        providers.append(provider_report)
    assert sorted_slots is not None
    selected = max(0, count)
    assert len(providers) == selected + 1
    for index in range(16):
        row = OPTIONS + 0x2d4 + index * 0xe4
        assert cpu.read(row, 1) == bytes([index < selected])
        if index < selected:
            assert struct.unpack('<I', cpu.read(row + 4, 4))[0] == sorted_slots[index]
            assert cpu.read(row + 0x98, 1) == bytes([index if mode == 2 else 1])
        else:
            assert cpu.read(row, 0xe4) == bytes(0xe4)
    assert registers.rsp == gp[4] + 12
    return rows, providers


COMPARE_PREFIX = EXIT_COMPARE.split('unsigned compare(', 1)[0].replace(
    '#include "campaign/native_campaign_game_exit_tu15.hpp"\n#include "campaign/native_campaign_map_retirement_tu15.hpp"',
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"').replace(
    'namespace exit_game = native_campaign_game_exit_tu15;',
    'namespace menu = native_campaign_menu_local_users_tu15;')
COMPARE = COMPARE_PREFIX + r'''
void compare_log(const json &observed, const json &expected, const char *kind) {
    if (observed == expected) return;
    std::size_t index = 0;
    while (index < observed.size() && index < expected.size() && observed[index] == expected[index]) ++index;
    throw std::runtime_error(std::string(kind) + " differ at " + std::to_string(index) +
                             " observed " + (index < observed.size() ? observed[index].dump() : "end") +
                             " expected " + (index < expected.size() ? expected[index].dump() : "end"));
}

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

    const auto &expected = fixture.at("provider");
    const auto dispatch = [&](auto &child, std::uint32_t owner, std::uint32_t site) {
        if (expected.is_null() || site != expected.at("site") || owner != expected.at("target"))
            throw std::runtime_error("Unexpected native menu provider");
        const auto args = expected.at("args").get<std::string>();
        std::vector<std::byte> frame(args.size() / 2);
        memory.read(child.gp[4], frame);
        if (hex(frame) != args) throw std::runtime_error("Native menu provider arguments differ");
        throw ChildBoundary{owner};
    };
    menu::MenuLocalUsers controller(state, dispatch);
    if (fixture.at("stage") == "decline") {
        try {
            controller.run();
        } catch (const menu::UnsupportedUserCount &) {
            check_frame(state.save(), before, 0xcd5u);
            if (!instructions.empty() || !writes.empty()) throw std::runtime_error("Rejection mutated caller state");
            return 0;
        }
        throw std::runtime_error("Accepted an unsupported local-user count");
    }

    json stopped;
    try {
        if (fixture.at("stage") == "entry") controller.run();
        else if (fixture.at("stage") == "after_sort") controller.continue_after_sort();
        else if (fixture.at("stage") == "after_name_copy") controller.continue_after_slot_copy();
        else throw std::runtime_error("No declared native menu-local-users continuation");
    } catch (const ChildBoundary &edge) {
        stopped = edge.owner;
    }
    if (stopped != (expected.is_null() ? json() : expected.at("target")))
        throw std::runtime_error("Native menu provider stop differs");
    compare_log(instructions, fixture.at("sites"), "Instruction order");
    compare_log(writes, fixture.at("stores"), "Ordered writes");
    const unsigned flags = expected.is_null() ? 0xcd5u : 0xcc5u;
    check_frame(state.save(), fixture.at("after"), flags);
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(2)))
            throw std::runtime_error("Native menu-local-users memory differs");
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
    std::cout << rows.size() << " menu local-user stages and " << stores << " ordered native stores match\n";
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    files = (HEADER, EXIT_TOOL, 'tools/validate_native_campaign_menu_local_users_tu15.py',
             'tools/original_audio_cpu.py', 'src/physics/runtime/physics_step_internal.hpp',
             'src/physics/runtime/physics_world_runtime_internal.hpp')
    pins = {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in files}
    image, rows, providers = Xbe(NEW_DEFAULT), [], []
    code = _Code(image, '.text')
    authenticate(image, code)
    with OriginalAudioCpu(image, scratch / 'original.elf', 0x27f, 0x1f80) as cpu:
        cases = [(count, mask, mode)
                 for count in (-0x80000000, -1, 0, 1, 2, 3, 4)
                 for mask, mode in ((0, 2), (1, 3), (0xa, 2), (0xf, 3))]
        for seed, (count, mask, mode) in enumerate(cases):
            captured_rows, captured_providers = capture(cpu, image, code, count, mask, mode, seed)
            rows.extend(captured_rows)
            providers.extend(captured_providers)
    physical = len(rows)
    for seed, count in enumerate((5, 0x7fffffff)):
        gp, banks = inputs(count, 0xf, 2, seed)
        rows.append(dict(name=f'count_{count}_native_admission', stage='decline',
                         before=dict(gp=gp, flags=0x202, fp=[0x27f, 0, 0x1f80], xmm=bytes(128).hex()),
                         banks=[[at, raw.hex()] for at, raw in banks.items()], provider=None))
    reached = {pc for row in rows[:physical] for pc in row['sites']}
    body_sites = {operation.address for operation in code.md.disasm(image.read(ENTRY, END - ENTRY), ENTRY)}
    omitted_sites = {
        0x13b1ec: 'Fallback exhausted after four selections, outside the admitted count',
        0x13b236: 'Alignment skipped by the unconditional jump at 13B234',
        0x13b23d: 'Alignment skipped by the unconditional jump at 13B234',
    }
    assert body_sites - reached == set(omitted_sites)
    assert {0x13b1c4, 0x13b1ce, 0x13b2b5, 0x13b2bd, REP} <= reached
    assert any(p['comparator_calls'] and p['original_slots'] != p['sorted_slots'] for p in providers)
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
    report = dict(passed=True, original_sha256=NEW_PIN, body=[ENTRY, END], body_sha256=BODY_PIN,
                  actual_call_sites=CALLERS, actual_provider_edges=EDGES, original_execution_cases=len(cases),
                  stage_counts=Counter(row['stage'] for row in rows), physical_native_stages=physical,
                  controller_sites=[hex(pc) for pc in sorted(reached)],
                  unreached_controller_sites={hex(pc): reason for pc, reason in omitted_sites.items()},
                  original_provider_returns=Counter(hex(p['target']) for p in providers),
                  original_comparator_calls=sum(p['comparator_calls'] for p in providers),
                  sorted_reorder_cases=sum(p.get('original_slots') != p.get('sorted_slots') for p in providers),
                  original_steps=sum(row['steps'] for row in rows[:physical]),
                  ordered_stores=sum(len(row['stores']) for row in rows[:physical]),
                  rep_words=sum(store[0] == REP for row in rows[:physical] for store in row['stores']),
                  local_user_counts=sorted({count for count, _, _ in cases}),
                  controller_masks_and_options_modes=sorted({(mask, mode) for _, mask, mode in cases}),
                  original_direction_flag=False,
                  native_providers_supplied=False, native_production_binding_qualified=False,
                  original_instructions_patched=False, compilers=results, commands=commands,
                  address_undefined_sanitizers=args.sanitizers, source_sha256=pins,
                  owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
