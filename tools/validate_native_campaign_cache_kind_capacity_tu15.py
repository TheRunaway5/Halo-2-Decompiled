#!/usr/bin/env python3
"""Compare the TU1.5 cache-kind capacity leaf and its validator-call frames."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

from validate_native_campaign_cache_header_validation_tu15 import (
    KIND_CAPACITY, KIND_LIMITS, KIND_TABLE, step,
)
from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, ROOT, RETURN, STACK,
    Xbe, _Code, frame,
)


HEADER = 'src/campaign/native_campaign_cache_kind_capacity_tu15.hpp'
ENTRY, END = KIND_CAPACITY, KIND_TABLE
BODY_PIN = 'e8c6361f794629c38923ca9d3de9aa5e1257f936edabf78bd42fcb7105309ef0'
TABLE_PIN = '4fd3774a596c182dc21898697e24585a1d005aa02be7780a25134b0b2b8a2927'
CALLER, CALL, CONTINUATION = 0x1252a5, 0x1252a8, 0x1252ad
TABLE = (0x1a5304, 0x1a52fe, 0x1a52fe, 0x1a530a, 0x1a5310)


def capture(cpu, code, kind, seed, through_caller):
    stack = STACK - 4 * (seed % 4)
    gp = [0x83f21c18 + seed * 0x876 + i * 0x37ab for i in range(8)]
    gp[4] = stack
    if through_caller:
        gp[0] = (gp[0] & 0xffff0000) | kind
    else:
        gp[1] = kind
    stack_bank = stack - 36
    stack_pattern = bytes((i + seed * 14) % 255 + 1 for i in range(36))
    cpu.write(stack_bank, stack_pattern + struct.pack('<I', RETURN) + stack_pattern[-12:])
    initial = dict(zip(REGS, gp, strict=True))
    initial['eflags'] = 0xed7 if seed & 1 else 0x202
    cpu.prepare(CALLER if through_caller else ENTRY, stack, initial)
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    registers = cpu.registers()
    if through_caller:
        registers = step(cpu, registers, code)
        assert registers.rip == CALL and registers.rcx == kind
        registers = step(cpu, registers, code)
        assert registers.rip == ENTRY and cpu.read(registers.rsp, 4) == struct.pack('<I', CONTINUATION)
    before = frame(cpu, registers)
    memory = cpu.read(stack_bank, 52)
    sites = []
    stop = CONTINUATION if through_caller else RETURN
    while registers.rip != stop:
        assert ENTRY <= registers.rip < END and len(sites) < 7
        sites.append(registers.rip)
        registers = step(cpu, registers, code)
    outcome = KIND_LIMITS[kind] if kind < len(KIND_LIMITS) else 0
    assert registers.rax == outcome and registers.rsp == before['gp'][4] + 4
    assert cpu.read(stack_bank, len(memory)) == memory
    name = f'{"caller" if through_caller else "direct"}_{kind:08x}_{seed}'
    return dict(name=name, through_caller=through_caller, before=before, after=frame(cpu, registers),
                sites=sites, banks=[[stack_bank, memory.hex()]])


COMPARE = COMPARE_PREFIX.replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"',
    '#include "campaign/native_campaign_cache_kind_capacity_tu15.hpp"').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;',
    'namespace cache = native_campaign_cache_kind_capacity_tu15;') + r'''
void compare(const json &fixture) {
    Memory memory;
    for (const auto &bank : fixture.at("banks")) memory.banks.emplace(bank.at(0), unhex(bank.at(1)));
    auto instructions = json::array();
    SourcePhysicsContactRecordObserver observer = [](const auto &) {
        throw std::runtime_error("Native cache capacity wrote memory");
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
    cache::cache_kind_capacity(state);
    if (instructions != fixture.at("sites"))
        throw std::runtime_error("Cache capacity instruction order differs");
    check_frame(state.save(), fixture.at("after"), 0xed5u);
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(1)))
            throw std::runtime_error("Cache capacity stack differs");
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream input(argv[1]);
    const auto rows = json::parse(input);
    for (const auto &row : rows) try {
        compare(row);
    } catch (const std::exception &error) {
        std::cerr << row.at("name") << ": " << error.what() << '\n';
        return 1;
    }
    std::cout << rows.size() << " physical cache-kind capacity returns match\n";
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    files = (
        HEADER, 'tools/validate_native_campaign_cache_kind_capacity_tu15.py',
        'tools/validate_native_campaign_cache_header_validation_tu15.py',
        'tools/validate_native_campaign_menu_local_users_tu15.py', 'tools/validate_native_campaign_game_exit_tu15.py',
        'tools/original_audio_cpu.py', 'src/physics/runtime/physics_step_internal.hpp',
        'src/physics/runtime/physics_world_runtime_internal.hpp',
    )
    pins = {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in files}
    image = Xbe(NEW_DEFAULT)
    code = _Code(image, '.text')
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    assert hashlib.sha256(image.read(ENTRY, END - ENTRY)).hexdigest() == BODY_PIN
    raw_table = image.read(KIND_TABLE, 20)
    assert struct.unpack('<5I', raw_table) == TABLE and hashlib.sha256(raw_table).hexdigest() == TABLE_PIN
    assert code.at(CALLER).bytes.hex() == '0fbfc8'
    assert code.at(CALL).bytes.hex() == 'e843000800' and code.at(CALL).operands[0].imm == ENTRY
    cases = [(kind, caller) for kind in range(5) for caller in (False, True)]
    cases += [(kind, False) for kind in (5, 6, 0xff, 0x100, 0x10000, 0x7fffffff, 0x80000000, 0xffffffff)]
    with OriginalAudioCpu(image, scratch / 'original.elf', 0x27f, 0x1f80) as cpu:
        rows = [capture(cpu, code, kind, seed, caller)
                for seed, (kind, caller) in enumerate(cases * 2)]
    covered = {pc for row in rows for pc in row['sites']}
    assert covered == {op.address for op in code.md.disasm(image.read(ENTRY, END - ENTRY), ENTRY)
                       if op.address != 0x1a5316}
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
                  dispatch_table=[KIND_TABLE, *TABLE], dispatch_table_sha256=TABLE_PIN,
                  original_caller=[CALL, ENTRY, CONTINUATION], physical_returns=len(rows),
                  actual_validator_frames=sum(row['through_caller'] for row in rows),
                  all_executable_sites=[hex(pc) for pc in sorted(covered)], kind_capacity_bytes=KIND_LIMITS,
                  out_of_table_returns=sum(row['after']['gp'][0] == 0 for row in rows),
                  ordered_stores=0, original_instructions_patched=False, production_binding_qualified=False,
                  address_undefined_sanitizers=args.sanitizers, compilers=compilers, commands=commands,
                  source_sha256=pins, owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
