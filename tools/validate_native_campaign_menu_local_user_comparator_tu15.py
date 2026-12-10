#!/usr/bin/env python3
"""Compare the native menu qsort callback with the unchanged TU1.5 callback."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, ROOT, RETURN, STACK,
    Xbe, _Code, frame,
)


HEADER = 'src/campaign/native_campaign_menu_local_user_comparator_tu15.hpp'
ENTRY, END = 0x13b0e0, 0x13b120
BODY_PIN = 'da778aebbfb5c9734555045fc7e716718787d2b8e2cf0ab00baacd01505efede'
SHORT_SORT_CALLBACK, SHORT_SORT_RESUME = 0x32b512, 0x32b516
LEFT, RIGHT = 0x1003004, 0x1003408
VALUES = (0xffff, 0x8000, 0xfffe, 0, 1, 2, 3, 0x7fff)


def capture(cpu, image, code, left, right, seed):
    stack = STACK - (seed % 4) * 4
    gp = [0x8fd21220 + seed * 0x123 + i * 0x135 for i in range(8)]
    gp[4] = stack
    banks = {
        stack - 16: bytes.fromhex('a6f3e1c529134324d82d1199c624f532') + struct.pack('<III', RETURN, LEFT, RIGHT),
        LEFT - 4: struct.pack('<IHHI', 0x98302498, left, (0x4286 + seed * 9) & 0xffff, 0x2f8ab57f),
        RIGHT - 4: struct.pack('<IHHI', 0x60948302, right, (0xc12a - seed * 15) & 0xffff, 0x8a20759c),
    }
    for address, raw in banks.items():
        cpu.write(address, raw)
    initial_gp = dict(zip(REGS, gp, strict=True))
    initial_gp['eflags'] = 0x202 if seed & 1 else 0xed7
    cpu.prepare(ENTRY, stack, initial_gp)
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    registers = cpu.registers()
    before, instructions = frame(cpu, registers), []
    while registers.rip != RETURN:
        pc = registers.rip
        op = code.at(pc)
        assert ENTRY <= pc < END and cpu.read(pc, op.size) == image.read(pc, op.size)
        assert len(instructions) < 21 and all(operand.type != 3 or not operand.access & 2
                                             for operand in op.operands)
        instructions.append(pc)
        cpu.trace(9)
        registers = cpu.wait_stop()
    order = lambda value: 0x8000 if value == 0xffff else struct.unpack('<h', struct.pack('<H', value))[0]
    lhs, rhs = order(left), order(right)
    expected = (lhs > rhs) - (lhs < rhs)
    assert registers.rsp == stack + 4 and registers.rax == expected & 0xffffffff
    assert all(cpu.read(address, len(raw)) == raw for address, raw in banks.items())
    return dict(name=f'{left:04x}_{right:04x}', before=before, after=frame(cpu, registers), result=expected,
                instructions=instructions, banks=[[address, raw.hex()] for address, raw in banks.items()],
                flags_mask=0xec5 if 0x13b105 in instructions else 0xed5)


COMPARE = COMPARE_PREFIX.replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"',
    '#include "campaign/native_campaign_menu_local_user_comparator_tu15.hpp"').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;',
    'namespace menu = native_campaign_menu_local_user_comparator_tu15;') + r'''
void compare(const json &fixture) {
    Memory memory;
    for (const auto &bank : fixture.at("banks")) memory.banks.emplace(bank.at(0), unhex(bank.at(1)));
    auto instructions = json::array();
    SourcePhysicsContactRecordObserver observer = [](const auto &) {
        throw std::runtime_error("Menu comparator wrote to source memory");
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
    menu::compare_local_user_slots(state);
    if (instructions != fixture.at("instructions"))
        throw std::runtime_error("Menu comparator instruction order differs");
    check_frame(state.save(), fixture.at("after"), fixture.at("flags_mask"));
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(1)))
            throw std::runtime_error("Menu comparator input memory differs");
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
    std::cout << rows.size() << " physical menu qsort comparator returns match\n";
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    files = (
        HEADER, 'tools/validate_native_campaign_menu_local_user_comparator_tu15.py',
        'tools/validate_native_campaign_menu_local_users_tu15.py', 'tools/validate_native_campaign_game_exit_tu15.py',
        'tools/original_audio_cpu.py', 'src/physics/runtime/physics_step_internal.hpp',
        'src/physics/runtime/physics_world_runtime_internal.hpp',
    )
    pins = {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in files}
    image = Xbe(NEW_DEFAULT)
    code = _Code(image, '.text')
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    assert hashlib.sha256(image.read(ENTRY, END - ENTRY)).hexdigest() == BODY_PIN
    assert code.at(SHORT_SORT_CALLBACK).bytes.hex() == 'ff542424'
    assert code.at(SHORT_SORT_CALLBACK).size + SHORT_SORT_CALLBACK == SHORT_SORT_RESUME
    assert code.at(0x13b1fe).operands[0].imm == ENTRY
    cases = [(lhs, rhs) for lhs in VALUES for rhs in VALUES]
    with OriginalAudioCpu(image, scratch / 'original.elf', 0x27f, 0x1f80) as cpu:
        rows = [capture(cpu, image, code, lhs, rhs, seed) for seed, (lhs, rhs) in enumerate(cases)]
    covered = {pc for row in rows for pc in row['instructions']}
    executable_sites = {op.address for op in code.md.disasm(image.read(ENTRY, END - ENTRY), ENTRY)
                        if op.mnemonic != 'int3'}
    assert covered == executable_sites
    fixtures, source = scratch / 'cases.json', scratch / 'compare.cpp'
    fixtures.write_text(json.dumps(rows, separators=(',', ':')))
    source.write_text(COMPARE)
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
                  original_short_sort_callback=SHORT_SORT_CALLBACK, original_short_sort_resume=SHORT_SORT_RESUME,
                  original_menu_comparator_argument=0x13b1fe,
                  physical_returns=len(rows), all_executable_sites=[hex(pc) for pc in sorted(covered)],
                  signed_inputs=[hex(value) for value in VALUES],
                  results={str(result): sum(row['result'] == result for row in rows) for result in (-1, 0, 1)},
                  initial_direction_flag_cases=sum(bool(row['before']['flags'] & 0x400) for row in rows),
                  ordered_stores=0, address_undefined_sanitizers=args.sanitizers, compilers=compilers,
                  commands=commands, source_sha256=pins, production_provider_binding_qualified=False,
                  original_instructions_patched=False, owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
