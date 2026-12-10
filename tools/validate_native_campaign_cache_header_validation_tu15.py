#!/usr/bin/env python3
"""Compare TU1.5 cache-header validation with unchanged i386 and a real host UTC service."""

import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import time

from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, ROOT, RETURN, STACK,
    Xbe, _Code, destinations, frame,
)
from validate_native_constraint_initializer_tu15 import CLOCK_ASSEMBLY


HEADER = 'src/campaign/native_campaign_cache_header_validation_tu15.hpp'
ENTRY, END = 0x125260, 0x1252e0
BODY_PIN = 'df0b453b57bf4a50a67b2b7e4fd2990ff0c67dd04b49284e8139409561ef6ded'
CLOCK_THUNK, IMPORT_CELL, PLATFORM_CLOCK = 0x33a4d3, 0x41b668, 0x80000080
KIND_CAPACITY, KIND_TABLE = 0x1a52f0, 0x1a5318
PROVIDER_EDGES = {0x12526b: (CLOCK_THUNK, 0x125270, 8), 0x1252a8: (KIND_CAPACITY, 0x1252ad, 4)}
STAGES = {ENTRY: 'entry', 0x125270: 'after_clock', 0x1252ad: 'after_capacity'}
CALLER, CALL, CALL_RETURN, CACHE_HEADER = 0x12532e, 0x125335, 0x12533a, 0x556590
CALLERS = {
    'tag': (CALLER, CALL, CALL_RETURN, CACHE_HEADER, 2, (0x125434, 0x125342)),
    'file': (0x1a3c67, 0x1a3c71, 0x1a3c76, 0x1004000, 3, (0x1a3c7c, 0x1a3c80)),
    'campaign': (0x1a4787, 0x1a478c, 0x1a4791, 0x56a338, 2, (0x1a47ed, 0x1a4795)),
    'cache_bank': (0x1a4e53, 0x1a4e5d, 0x1a4e62, 0x5672e0, 3, (0x1a4e68, 0x1a4e6c)),
}
KIND_LIMITS = (0x11800000, 0x05000000, 0x05000000, 0x0b400000, 0x20800000)
FILETIME_EPOCH = 116444736000000000
SETUP = 0x1000100
# This test-only i386 entry makes the separately declared host service page
# executable. Neither the retained image nor its encoded import data is changed.
PROTECTION_ASSEMBLY = r'''.code32
.section .test_setup,"ax"
 mov $125,%eax
 mov $0x80000000,%ebx
 mov $4096,%ecx
 mov $5,%edx
 int $0x80
 int3
'''


def authenticate(image, code):
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    assert hashlib.sha256(image.read(ENTRY, END - ENTRY)).hexdigest() == BODY_PIN
    assert code.at(CALL).bytes.hex() == 'e826ffffff' and code.at(CALL).operands[0].imm == ENTRY
    assert code.at(CALLER).bytes.hex() == 'be90655500'
    for start, site, resume, *_ in CALLERS.values():
        operation = code.at(site)
        assert operation.mnemonic == 'call' and operation.operands[0].imm == ENTRY
        assert site + operation.size == resume
        assert code.at(start).mnemonic == ('cmp' if start in (0x1a3c67, 0x1a4e53) else 'mov')
    for site, (target, resume, _) in PROVIDER_EDGES.items():
        operation = code.at(site)
        assert operation.mnemonic == 'call' and operation.operands[0].imm == target
        assert site + operation.size == resume
    assert code.at(CLOCK_THUNK).bytes.hex() == 'ff2568b64100'
    assert image.read(IMPORT_CELL, 4) == struct.pack('<I', PLATFORM_CLOCK)
    assert struct.unpack('<5I', image.read(KIND_TABLE, 20)) == (0x1a5304, 0x1a52fe, 0x1a52fe, 0x1a530a, 0x1a5310)


def provide_platform_clock(cpu, scratch):
    assembly, obj = scratch / 'clock.s', scratch / 'clock.o'
    assembly.write_text(CLOCK_ASSEMBLY + PROTECTION_ASSEMBLY)
    subprocess.run(['as', '--32', str(assembly), '-o', str(obj)], check=True)
    assembled = {}
    for section, address in (('.test_setup', SETUP), ('.native_clock', PLATFORM_CLOCK)):
        binary = scratch / section.removeprefix('.')
        subprocess.run(['objcopy', '-O', 'binary', '-j', section, str(obj), str(binary)], check=True)
        raw = binary.read_bytes()
        cpu.write(address, raw)
        assembled[section] = hashlib.sha256(raw).hexdigest()
    cpu.prepare(SETUP, STACK, {})
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    cpu.trace(7)
    registers = cpu.wait_stop()
    assert registers.rax == 0
    assert any(line.split()[0] == '80000000-80001000' and line.split()[1].startswith('r-x')
               for line in Path(f'/proc/{cpu.pid}/maps').read_text().splitlines())
    assert cpu.read(IMPORT_CELL, 4) == struct.pack('<I', PLATFORM_CLOCK)
    return assembled


def case(name, *, head=True, foot=True, size=2, kind=1, length=3, version=8, accepted=False):
    data = bytearray(0x800)
    struct.pack_into('<IIi', data, 0, 0x68656164 if head else 0, version, size)
    struct.pack_into('<h', data, 0x140, kind)
    data[0x198:0x198 + length] = bytes(0x61 + i % 26 for i in range(length))
    struct.pack_into('<I', data, 0x7fc, 0x666f6f74 if foot else 0)
    return name, bytes(data), accepted


def corpus():
    yield case('wrong_header_magic', head=False)
    yield case('wrong_footer_magic', foot=False)
    yield case('negative_cache_size', size=-1)
    yield case('minimum_signed_cache_size', size=-0x80000000)
    yield case('above_absolute_limit', size=0x20800001, kind=4)
    yield case('negative_cache_kind', kind=-1)
    yield case('minimum_signed_cache_kind', kind=-0x8000)
    yield case('unsupported_cache_kind', kind=5)
    yield case('maximum_signed_cache_kind', kind=0x7fff)
    for kind, limit in enumerate(KIND_LIMITS):
        yield case(f'kind_{kind}_zero', kind=kind, size=0, length=0, accepted=True)
        yield case(f'kind_{kind}_exact_limit', kind=kind, size=limit, length=31, accepted=True)
        if limit < max(KIND_LIMITS):
            yield case(f'kind_{kind}_over_limit', kind=kind, size=limit + 1)
    yield case('name_exactly_32', length=32)
    yield case('name_length_33', length=33)
    yield case('name_length_127', length=127)
    yield case('version_7', version=7)
    yield case('version_9', version=9)


def step(cpu, registers, code):
    op = code.at(registers.rip)
    assert cpu.read(op.address, op.size) == op.bytes
    cpu.trace(9)
    return cpu.wait_stop()


def run_until(cpu, resume):
    cpu.trace(6, cpu.debug_offset, resume)
    cpu.trace(6, cpu.debug_offset + 7 * 8, 1)
    cpu.trace(7)
    registers = cpu.wait_stop()
    assert registers.rip == resume, hex(registers.rip)
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    return registers


def filetime_now():
    return FILETIME_EPOCH + time.time_ns() // 100


def capture(cpu, code, name, data, accepted, seed, caller):
    stack = STACK - (seed % 4) * 4
    start, call, stop, header, steps, outcomes = CALLERS.get(caller, (ENTRY, None, RETURN, 0x1004000, 0, ()))
    gp = [0xcbd20501 + seed * 0x876 + i * 0x37ab for i in range(8)]
    gp[4], gp[6] = stack, header
    if caller == 'cache_bank':
        gp[7] = header - 4
    pattern = bytes((i + seed + 3) % 255 + 1 for i in range(0x100))
    bank_stack = bytearray(pattern + struct.pack('<I', RETURN) + pattern[:24])
    if caller in ('file', 'cache_bank'):
        struct.pack_into('<I', bank_stack, 0x110, 0x800)
    banks = {stack - 0x100: bank_stack,
             header: data, IMPORT_CELL: struct.pack('<I', PLATFORM_CLOCK)}
    for address, raw in banks.items():
        if address != IMPORT_CELL:
            cpu.write(address, raw)
    cpu.prepare(start, stack, dict(zip(REGS, gp, strict=True)))
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    registers = cpu.registers()
    if call:
        while registers.rip != call:
            assert start <= registers.rip < call
            registers = step(cpu, registers, code)
        assert registers.rsi == header
        registers = step(cpu, registers, code)
        assert registers.rip == ENTRY and cpu.read(registers.rsp, 4) == struct.pack('<I', stop)
    owner_stack = registers.rsp
    rows, providers = [], []
    while registers.rip != stop:
        stage = STAGES[registers.rip]
        before = frame(cpu, registers)
        starts = {at: cpu.read(at, len(raw)) for at, raw in banks.items()}
        sites, stores, edge = [], [], None
        while registers.rip != stop:
            pc = registers.rip
            assert ENTRY <= pc < END and len(sites) < 600
            sites.append(pc)
            pending = [(at, n, cpu.read(at, n)) for at, n in destinations(code.at(pc), registers)]
            registers = step(cpu, registers, code)
            stores.extend([pc, at, old.hex(), cpu.read(at, n).hex()] for at, n, old in pending)
            if pc in PROVIDER_EDGES:
                target, resume, stack_bytes = PROVIDER_EDGES[pc]
                arg = cpu.read(registers.rsp, stack_bytes)
                assert registers.rip == target and struct.unpack_from('<I', arg)[0] == resume
                edge = dict(site=pc, target=target, args=arg.hex())
                break
        rows.append(dict(name=f'{name}_{caller}_{stage}', stage=stage, caller=caller,
                         before=before, after=frame(cpu, registers), sites=sites, stores=stores, edge=edge,
                         flag_mask=0xec5 if edge and edge['target'] == CLOCK_THUNK else 0xed5,
                         banks=[[at, raw.hex(), cpu.read(at, len(raw)).hex()] for at, raw in starts.items()]))
        if edge is None:
            break
        if target == CLOCK_THUNK:
            platform_stack = registers.rsp
            output, = struct.unpack_from('<I', arg, 4)
            assert output == platform_stack + 12 and platform_stack == owner_stack - 20
            assert registers.rax == output and registers.rsi == header and registers.rbx & 0xff == 0
            registers = step(cpu, registers, code)
            assert registers.rip == PLATFORM_CLOCK and registers.rsp == platform_stack
            start = filetime_now()
            registers = run_until(cpu, resume)
            filetime, = struct.unpack('<Q', cpu.read(output, 8))
            assert start <= filetime <= filetime_now()
            assert registers.rsp == platform_stack + 8 and registers.rsi == header
            providers.append(dict(target=target, kernel=PLATFORM_CLOCK, actual_filetime=filetime))
        else:
            kind, size = registers.rcx, registers.rdx
            registers = run_until(cpu, resume)
            assert registers.rax == KIND_LIMITS[kind] and registers.rdx == size
            providers.append(dict(target=target, kind=kind, capacity=registers.rax))
    assert registers.rax & 0xff == int(accepted) and registers.rsp == owner_stack + 4
    assert cpu.read(header, len(data)) == data
    if call:
        for _ in range(steps):
            registers = step(cpu, registers, code)
        assert registers.rip == outcomes[accepted]
    return rows, providers


COMPARE = COMPARE_PREFIX.replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"',
    '#include "campaign/native_campaign_cache_header_validation_tu15.hpp"\n'
    '#include "platform/native_tu15_cache_header_clock.hpp"').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;',
    'namespace cache = native_campaign_cache_header_validation_tu15;') + r'''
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

    const auto &edge = fixture.at("edge");
    const auto dispatch = [&](auto &child, std::uint32_t owner, std::uint32_t site) {
        if (edge.is_null() || site != edge.at("site") || owner != edge.at("target"))
            throw std::runtime_error("Native cache-header validation selected a different provider");
        const auto args = edge.at("args").get<std::string>();
        std::vector<std::byte> frame(args.size() / 2);
        memory.read(child.gp[4], frame);
        if (hex(frame) != args) throw std::runtime_error("Native cache header provider frame differs");
        if (owner == 0x33a4d3u) {
            const auto abi = child.save();
            const auto read = [&](auto address) { return physics_step_detail::r(memory, address); };
            const bool real_caller = fixture.at("caller") != "direct";
            if (native_tu15_cache_header_clock_frame(abi, read) != real_caller)
                throw std::runtime_error("Native World system-clock admission differs");
            if (real_caller) {
                auto invalid = abi;
                invalid.gp[0] += 4;
                if (native_tu15_cache_header_clock_frame(invalid, read))
                    throw std::runtime_error("Native World admitted a different clock output");
                const auto wrong_resume = [&](auto address) {
                    return address == abi.gp[4]+20u ? 0xffffffffu : read(address);
                };
                if (native_tu15_cache_header_clock_frame(abi, wrong_resume))
                    throw std::runtime_error("Native World admitted a foreign clock caller");
            }
        }
        throw ChildBoundary{owner};
    };

    cache::CacheHeaderValidation validator(state, dispatch);
    json reached;
    try {
        if (fixture.at("stage") == "entry") validator.run();
        else if (fixture.at("stage") == "after_clock") validator.continue_after_clock();
        else if (fixture.at("stage") == "after_capacity") validator.continue_after_capacity();
        else throw std::runtime_error("Unrecognized cache-header validation continuation");
    } catch (const ChildBoundary &call) {
        reached = call.owner;
    }
    if (reached != (edge.is_null() ? json() : edge.at("target")) ||
        instructions != fixture.at("sites") || writes != fixture.at("stores"))
        throw std::runtime_error("Cache-header validation provider, instruction, or store observations differ");
    check_frame(state.save(), fixture.at("after"), fixture.at("flag_mask"));
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(2)))
            throw std::runtime_error("Cache-header validation final bank differs");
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
    std::cout << rows.size() << " physical cache-header stages and " << stores << " ordered stores match\n";
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    files = (
        HEADER, 'src/platform/native_tu15_cache_header_clock.hpp',
        'tools/validate_native_campaign_cache_header_validation_tu15.py',
        'tools/validate_native_campaign_menu_local_users_tu15.py', 'tools/validate_native_constraint_initializer_tu15.py',
        'tools/validate_native_campaign_game_exit_tu15.py', 'tools/original_audio_cpu.py',
        'src/physics/runtime/physics_step_internal.hpp', 'src/physics/runtime/physics_world_runtime_internal.hpp',
    )
    pins = {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in files}
    image, cases, rows, providers = Xbe(NEW_DEFAULT), list(corpus()), [], []
    code = _Code(image, '.text')
    authenticate(image, code)
    with OriginalAudioCpu(image, scratch / 'original.elf', 0x27f, 0x1f80,
                          extra_declared_regions=((0x80000000, 0x1000),)) as cpu:
        clock_pins = provide_platform_clock(cpu, scratch)
        for index, (name, data, accepted) in enumerate(cases):
            for number, caller in enumerate(('direct', *CALLERS)):
                captured, edges = capture(cpu, code, name, data, accepted, index * 5 + number, caller)
                rows.extend(captured)
                providers.extend(edges)
    covered = {pc for row in rows for pc in row['sites']}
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
                  authentic_caller_edges={name: [fields[1], ENTRY, fields[2]] for name, fields in CALLERS.items()},
                  native_stages=len(rows), direct_original_cases=len(cases),
                  original_file_clock_frames=len(cases) * len(CALLERS),
                  accepted_original_cases=(len(CALLERS) + 1) * sum(accepted for _, _, accepted in cases),
                  all_executable_sites=[hex(pc) for pc in sorted(covered)],
                  ordered_stores=sum(len(row['stores']) for row in rows), actual_provider_edges=PROVIDER_EDGES,
                  original_provider_returns=Counter(hex(row['target']) for row in providers),
                  kind_capacity_bytes=KIND_LIMITS, clock_import=[CLOCK_THUNK, IMPORT_CELL, PLATFORM_CLOCK],
                  platform_clock_uses_real_host_utc=True, original_console_kernel_executed=False,
                  platform_clock_assembled_code_sha256=clock_pins, original_instructions_patched=False,
                  original_import_cell_patched=False, native_provider_results_supplied=False,
                  native_world_frame_guard_verified=True, address_undefined_sanitizers=args.sanitizers,
                  compilers=compilers, commands=commands, source_sha256=pins,
                  owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
