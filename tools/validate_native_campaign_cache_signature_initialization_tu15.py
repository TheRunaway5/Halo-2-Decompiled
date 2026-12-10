#!/usr/bin/env python3
"""Compare TU1.5 cache signature initialization at its real provider boundaries."""

import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

from validate_native_campaign_cache_header_validation_tu15 import run_until, step
from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, ROOT, RETURN, STACK,
    Xbe, _Code, destinations, frame,
)


HEADER = 'src/campaign/native_campaign_cache_signature_initialization_tu15.hpp'
ENTRY, END = 0x21b4e0, 0x21b540
BODY_PIN = '65518a3a51280e88f51454e9e80336411a733bfa53dfaaa3a07ff0284e862360'
CALLER, CALL, CALL_RETURN, NEXT_ENTRY = 0x1252e0, 0x1252f1, 0x1252f6, 0x21b540
COPY, LOOKUP, BEGIN = 0x32a4e0, 0x21b7b0, 0x2e07e5
SIGNATURE_ALLOCATOR, ALLOCATOR_RETURN = 0x2da8b0, 0x2e0716
NAME, SIGNED, INITIALIZED, FAILED = 0x47c610, 0x47c72c, 0x47c72d, 0x47c72e
PATH = 0x1004000
REGISTERED, REGISTERED_ENABLED, BUILTIN, ROW_BYTES = 0x52beb0, 0x52d494, 0x453c28, 0x118
EDGES = {0x21b4f2: (COPY, 0x21b4f7, 16), 0x21b502: (LOOKUP, 0x21b507, 8),
         0x21b512: (BEGIN, 0x21b517, 8)}
STAGES = {ENTRY: 'entry', 0x21b4f7: 'after_copy', 0x21b507: 'after_lookup', 0x21b517: 'after_signature_begin'}


def authenticate(image, code):
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    assert hashlib.sha256(image.read(ENTRY, END - ENTRY)).hexdigest() == BODY_PIN
    for site, (target, resume, _) in EDGES.items():
        op = code.at(site)
        assert op.mnemonic == 'call' and op.operands[0].imm == target and site + op.size == resume
    assert code.at(CALL).bytes.hex() == 'e8ea610f00' and code.at(CALL).operands[0].imm == ENTRY
    assert code.at(0x1252fb).operands[0].imm == NEXT_ENTRY
    assert code.at(0x2e0711).operands[0].imm == 0x12280
    assert code.at(0x122b0).operands[0].imm == SIGNATURE_ALLOCATOR


def corpus(image):
    builtins = [image.read(BUILTIN + i * ROW_BYTES, 0x104).split(b'\0')[0] for i in range(13)]
    custom = b'scenarios\\custom\\native_fixture'
    yield 'ordinary', b'scenarios\\solo\\00a_introduction\\00a_introduction', (), False, False
    yield 'empty', b'', (), False, False
    yield 'unknown_large', b'x' * 263, (), False, False
    yield 'unknown_registered_enabled', b'unknown', (custom, builtins[5]), True, False
    yield 'registered_disabled', custom, (custom,), False, False
    yield 'registered_empty_builtin', builtins[7], (), True, True
    yield 'registered_case_insensitive', custom.upper(), (b'unrelated', custom), True, True
    yield 'registered_disabled_builtin', builtins[0], (), False, True
    yield 'builtin_case_insensitive', builtins[-1].upper(), (custom,), True, True


def setup(cpu, path, registered, enabled, seed):
    stack, source = STACK - (seed % 4) * 4, PATH + seed % 4
    gp = [0x8cc419e1 + seed * 0xa3 + i * 0x135 for i in range(8)]
    gp[0], gp[4], gp[6] = source, stack, source
    path_data = path + b'\0' + bytes(0x120 - len(path) - 1)
    entries = bytearray(REGISTERED_ENABLED + 1 - REGISTERED)
    struct.pack_into('<I', entries, 0, len(registered))
    for i, value in enumerate(registered):
        start = 4 + i * ROW_BYTES
        entries[start:start + len(value)] = value
    entries[-1] = int(enabled)
    pattern = lambda size: bytes((i + seed * 7) % 255 + 1 for i in range(size))
    banks = {
        stack - 0x600: pattern(0x600) + struct.pack('<I', RETURN) + pattern(0x20),
        source: path_data,
        NAME - 4: pattern(0x12c),
        REGISTERED: bytes(entries),
    }
    for address, raw in banks.items():
        cpu.write(address, raw)
    return gp, banks


def capture_stage(cpu, code, registers, banks, stop, name):
    stage = STAGES[registers.rip]
    before = frame(cpu, registers)
    starts = {at: cpu.read(at, len(raw)) for at, raw in banks.items()}
    sites, stores, edge = [], [], None
    while registers.rip != stop:
        pc = registers.rip
        assert ENTRY <= pc < END and len(sites) < 16
        sites.append(pc)
        pending = [(at, n, cpu.read(at, n)) for at, n in destinations(code.at(pc), registers)]
        registers = step(cpu, registers, code)
        stores.extend([pc, at, old.hex(), cpu.read(at, n).hex()] for at, n, old in pending)
        if pc in EDGES:
            target, resume, width = EDGES[pc]
            args = cpu.read(registers.rsp, width)
            assert registers.rip == target and struct.unpack_from('<I', args)[0] == resume
            edge = dict(site=pc, target=target, resume=resume, args=args.hex())
            break
    return registers, dict(name=f'{name}_{stage}', stage=stage, before=before, after=frame(cpu, registers),
                           sites=sites, stores=stores, edge=edge,
                           flag_mask=0xec5 if stage == 'after_lookup' else 0xed5,
                           banks=[[at, raw.hex(), cpu.read(at, len(raw)).hex()] for at, raw in starts.items()])


def capture(cpu, code, name, path, registered, enabled, signed, seed, real_caller):
    gp, banks = setup(cpu, path, registered, enabled, seed)
    cpu.prepare(CALLER if real_caller else ENTRY, gp[4], dict(zip(REGS, gp, strict=True)))
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    registers = cpu.registers()
    if real_caller:
        registers = run_until(cpu, ENTRY)
        assert cpu.read(registers.rsp, 4) == struct.pack('<I', CALL_RETURN)
    owner_stack = registers.rsp
    stop = CALL_RETURN if real_caller else RETURN
    rows, providers, next_entry = [], [], False
    while registers.rip != stop:
        registers, row = capture_stage(cpu, code, registers, banks, stop,
                                       f'{name}_{"loader" if real_caller else "direct"}')
        rows.append(row)
        if row['edge'] is None:
            assert not signed and registers.rsp == owner_stack + 4
            assert cpu.read(SIGNED, 3) == b'\0\1\0'
            if real_caller:
                registers = run_until(cpu, NEXT_ENTRY)
                assert cpu.read(registers.rsp, 8) == struct.pack('<II', 0x125300, gp[6])
                assert registers.rax == registers.rsp + 24
                next_entry = True
            break
        target, resume = row['edge']['target'], row['edge']['resume']
        arguments = bytes.fromhex(row['edge']['args'])
        start = registers.rsp
        if target == BEGIN:
            assert signed and struct.unpack_from('<I', arguments, 4)[0] == 4
            assert cpu.read(SIGNED, 1) == b'\1'
            registers = run_until(cpu, SIGNATURE_ALLOCATOR)
            assert cpu.read(registers.rsp, 12) == struct.pack('<III', ALLOCATOR_RETURN, 0x7c, 0x24830000)
            providers.append(dict(target=target, allocator=SIGNATURE_ALLOCATOR))
            break
        registers = run_until(cpu, resume)
        if target == COPY:
            assert struct.unpack_from('<III', arguments, 4) == (NAME, gp[6], 0x104)
            expected = path[:0x104].ljust(0x104, b'\0')
            assert cpu.read(NAME, 0x104) == expected and registers.rsp == start + 4
        else:
            assert struct.unpack_from('<I', arguments, 4)[0] == gp[6]
            assert registers.rax & 0xff == int(signed) and registers.rsp == start + 8
        providers.append(dict(target=target, returned=True))
    assert cpu.read(NAME + 0x103, 1) == b'\0'
    return rows, providers, next_entry


def declared_continuation(cpu, code, seed, outcome):
    gp, banks = setup(cpu, b'case', (), False, seed)
    gp[0] = outcome
    cpu.write(SIGNED, b'\1')
    cpu.write(FAILED, b'\0')
    cpu.prepare(0x21b517, gp[4], dict(zip(REGS, gp, strict=True)))
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    registers, row = capture_stage(cpu, code, cpu.registers(), banks, RETURN, f'declared_eax_{outcome:08x}_{seed}')
    assert cpu.read(SIGNED - 4, 7) == struct.pack('<I3B', outcome, 1, 1, int(outcome == 0xffffffff))
    assert registers.rsp == gp[4] + 4
    return row


COMPARE = COMPARE_PREFIX.replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"',
    '#include "campaign/native_campaign_cache_signature_initialization_tu15.hpp"').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;',
    'namespace cache = native_campaign_cache_signature_initialization_tu15;') + r'''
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
            throw std::runtime_error("Native signature initializer selected a different provider");
        const auto args = edge.at("args").get<std::string>();
        std::vector<std::byte> frame(args.size() / 2);
        memory.read(child.gp[4], frame);
        if (hex(frame) != args) throw std::runtime_error("Native signature initializer provider arguments differ");
        throw ChildBoundary{owner};
    };
    cache::SignatureInitialization controller(state, dispatch);
    json reached;
    try {
        if (fixture.at("stage") == "entry") controller.run();
        else if (fixture.at("stage") == "after_copy") controller.continue_after_copy();
        else if (fixture.at("stage") == "after_lookup") controller.continue_after_path_lookup();
        else if (fixture.at("stage") == "after_signature_begin") controller.continue_after_signature_begin();
        else throw std::runtime_error("Unrecognized signature initializer continuation");
    } catch (const ChildBoundary &call) {
        reached = call.owner;
    }
    if (reached != (edge.is_null() ? json() : edge.at("target")) ||
        instructions != fixture.at("sites") || writes != fixture.at("stores"))
        throw std::runtime_error("Signature initializer provider, instruction, or store observations differ");
    check_frame(state.save(), fixture.at("after"), fixture.at("flag_mask"));
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(2)))
            throw std::runtime_error("Signature initializer final bank differs");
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
    std::cout << rows.size() << " physical signature initializer stages and " << stores << " ordered stores match\n";
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    files = (
        HEADER, 'tools/validate_native_campaign_cache_signature_initialization_tu15.py',
        'tools/validate_native_campaign_cache_header_validation_tu15.py',
        'tools/validate_native_campaign_menu_local_users_tu15.py', 'tools/validate_native_campaign_game_exit_tu15.py',
        'tools/original_audio_cpu.py', 'src/physics/runtime/physics_step_internal.hpp',
        'src/physics/runtime/physics_world_runtime_internal.hpp',
    )
    pins = {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in files}
    image = Xbe(NEW_DEFAULT)
    code = _Code(image, '.text')
    authenticate(image, code)
    rows, providers, next_entries = [], [], 0
    cases = list(corpus(image))
    declared_handles = (0, 0x1006000, 0x4a92e130, 0xffffffff)
    with OriginalAudioCpu(image, scratch / 'original.elf', 0x27f, 0x1f80) as cpu:
        # The signature SDK reads the actual certificate pointer from the XBE header.
        header_size, = struct.unpack_from('<I', image.data, 0x108)
        assert image.base == 0x10000 and header_size == 0x2000
        cpu.write(image.base, image.data[:header_size])
        for index, case in enumerate(cases):
            for real_caller in (False, True):
                captured, hits, advanced = capture(cpu, code, *case, index * 2 + real_caller, real_caller)
                rows.extend(captured)
                providers.extend(hits)
                next_entries += int(advanced)
        before_declared = len(rows)
        rows.extend(declared_continuation(cpu, code, i, v) for i, v in enumerate(declared_handles))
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
                  original_loader_edge=[CALL, ENTRY, CALL_RETURN], actual_loader_caller_frames=len(cases),
                  original_signature_lookup_returns=Counter(hex(p['target']) for p in providers if p.get('returned')),
                  actual_loader_ordinary_returns_and_next_preparation_entries=next_entries,
                  signature_begin_allocation_stops=sum(p.get('allocator') == SIGNATURE_ALLOCATOR for p in providers),
                  source_signature_tagged_allocator_entry=SIGNATURE_ALLOCATOR,
                  actual_signed_provider_returns=0, declared_post_provider_register_cases=list(declared_handles),
                  physical_stages=len(rows), physical_stages_before_declared_continuations=before_declared,
                  all_executable_sites=[hex(pc) for pc in sorted(covered)],
                  ordered_stores=sum(len(row['stores']) for row in rows), actual_provider_edges=EDGES,
                  production_binding_qualified=False, platform_allocator_results_injected=False,
                  original_instructions_patched=False, address_undefined_sanitizers=args.sanitizers,
                  compilers=compilers, commands=commands, source_sha256=pins,
                  owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
