#!/usr/bin/env python3
"""Compare native structure BSP selection with unchanged TU1.5 on i386."""

import argparse
import ctypes
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

from capstone import CS_AC_WRITE
from capstone.x86_const import X86_OP_MEM

from generate_physics_live_support_tu15 import complete_body
from original_audio_cpu import OriginalAudioCpu
from validate_native_campaign_map_load_tu15 import NEW_DEFAULT, NEW_PIN, ROOT, Xbe, _Code
from validate_native_campaign_save_pending_tu15 import CPP


ENTRY, MAP, EXIT, REQUEST = 0x11E8E0, 0x191E1F, 0x1919BE, 0x12E861
CALLERS = (0x126B3C, 0x126C49, 0x126F2F, REQUEST, 0x19153E, EXIT, MAP)
COLLISION_ENTRY, COLLISION_CALLER = 0x171120, 0x11EA20
TABLE, TABLE_SIZE = 0x44AEE0, 0x990
GAME, SCENARIO, ROWS, STACK = 0x1000100, 0x1002000, 0x1003000, 0x100F800
GLOBALS, STRUCTURE = 0x4ECC0C, 0x474C24
SOURCE = 'src/campaign/native_campaign_bsp_activation_tu15.cpp'
REGS = ('rax', 'rcx', 'rdx', 'rbx', 'rsp', 'rbp', 'rsi', 'rdi')
ALIASES = {f'e{reg[1:]}': reg for reg in REGS}


def words(*values):
    return struct.pack('<' + 'I' * len(values), *(value & 0xFFFFFFFF for value in values))


def short(value):
    return struct.pack('<H', value & 0xFFFF)


def registered(image, column, last=False, exclude=()):
    rows = reversed(range(68)) if last else range(68)
    return next((row, target) for row in rows
                if (target := struct.unpack('<I', image.read(TABLE + row * 0x24 + column, 4))[0])
                and target not in exclude)


def cases(image):
    before = registered(image, 8)
    unload = registered(image, 4, last=True)
    load = registered(image, 0)
    assert unload[1] == 0x31D400 and load[1] == 0x126830
    next_unload = registered(image, 4, last=True, exclude=(unload[1],))
    empty_load = registered(image, 0, exclude=(load[1],))
    assert empty_load[1] == 0x31D400
    next_load = registered(image, 0, exclude=(load[1], empty_load[1]))
    profiles = (
        ('already_resident', MAP, 0, 0, 0, 1, 2, None, 0),
        ('already_resident_second', MAP, 1, 1, 0xBA990001, 1, 2, None, 0),
        ('negative_ordinal', MAP, 0, 0, -2, 1, 2, None, 0),
        ('ordinal_at_count', MAP, 0, 0, 2, 1, 2, None, 0),
        ('negative_authored_count', MAP, 0, 0, 0, 1, -1, None, 0),
        ('already_unloaded', EXIT, -1, -1, -1, 0, 0, None, 0),
        ('unload_no_subsystem_rows', EXIT, 1, 1, -1, 0, 2, None, 0),
        ('unload_keeps_other_game_ordinal_until_reset', EXIT, 1, 0, -1, 0, 2, None, 0),
        ('load_visibility_backward', MAP, 0, -1, 0, 1, 2, None, 0),
        ('before_registered_row', MAP, -1, -1, 0, 1, 2, (8, *before), before[1]),
        ('unload_registered_empty_physics_slot', EXIT, 0, 0, -1, 0, 2, (4, *unload), 0),
        ('load_registered_arena_metadata', MAP, 0, -1, 0, 1, 2, (0, *load), 0),
        ('load_registered_empty_slot', MAP, 0, -1, 0, 1, 2, (0, *empty_load), 0),
        ('unload_remaining_registered_row', REQUEST, 0, 0, 1, 1, 2, (4, *next_unload), next_unload[1]),
        ('load_remaining_registered_row', MAP, 0, -1, 0, 1, 2, (0, *next_load), next_load[1]),
        ('retire_previous_resources', REQUEST, 0, 0, 1, 1, 2, None, 0x1256E0),
        ('load_cold_first_structure', MAP, -1, -1, 0, 1, 2, None, 0x1255C0),
        ('load_second_after_unload', REQUEST, 0, 0, 1, 0, 2, None, 0x1255C0),
        ('already_loaded_cache_without_game_ordinal', MAP, 0, -1, 0, 1, 2, None, 0),
    )
    for number, (name, caller, active, current, requested, release, count, callback, stop) in enumerate(profiles):
        owners = bytearray(TABLE_SIZE)
        if callback is not None:
            column, row, target = callback
            struct.pack_into('<I', owners, row * 0x24 + column, target)
        game = bytearray((i * 81 + number * 31) & 255 for i in range(0x1200))
        game[2:4] = short(current)
        scenario = bytes(0x210) + words(count, ROWS)
        state = bytes((i * 29 + number * 7) & 255 for i in range(0x150)) + words(requested, release)
        banks = {GAME: game, SCENARIO: scenario, ROWS: bytes(0x88), STACK - 0x150: state,
                 TABLE: owners, 0x4F3218: words(GAME), STRUCTURE: short(active),
                 GLOBALS: words(0x129811CE, 0x8277Fede, 0xCABA371C, 0x297B73BC, 0, SCENARIO),
                 0x4922D0: words(0xCFA76129, 0x62FAEB34), 0x4F2C68: words(0x2187EB43, 0xC9381247)}
        if name == 'load_registered_arena_metadata':
            arena = 0x1004000
            banks[0x4F2964] = words(arena)
            banks[arena+0x1248] = short(0xffff)
        gp = [0xA917C367 + number * 0x12345 + i * 0x89A7 for i in range(8)]
        gp[4] = STACK
        yield name, ENTRY, caller, stop, banks, gp, 0x202 | (0x400 if name.endswith('backward') else 0)


def collision_cases():
    tags, root, instances, shapes = 0x1004000, 0x1005000, 0x1006000, 0x1007000
    for seed, (name, count, plane_counts) in enumerate((
        ('no_collision_instances', 0, ()),
        ('negative_instance_count', -1, ()),
        ('empty_instance_mopp', 1, (0,)),
        ('one_instance_mopp', 1, (1,)),
        ('multiple_live_mopps_with_empty_rows', 4, (2, 0, -1, 1)),
    )):
        stack = bytes((i * 25 + seed * 29) & 255 for i in range(0x160))
        directory = bytearray(0x40)
        struct.pack_into('<I', directory, 0x28, root)
        structure = bytes(0x138) + words(count, instances)
        rows = bytearray(0xc8 * len(plane_counts))
        owners = bytes((i * 9 + seed * 37) & 255 for i in range(0x400))
        for n, planes in enumerate(plane_counts):
            rows[n*0xc8+0x98:n*0xc8+0x9c] = words(planes)
            rows[n*0xc8+0xb4:n*0xc8+0xb8] = words(shapes + n*0x100)
        banks = {0x4f0414: words(tags), tags: directory, root: structure, shapes: owners,
                 STACK - 0x150: stack}
        if rows:
            banks[instances] = rows
        gp = [0x95786402 + (i+seed) * 0x5253 for i in range(8)]
        gp[0], gp[4] = 0xa03c0002, STACK
        yield name, COLLISION_ENTRY, COLLISION_CALLER, 0, banks, gp, 0x203


def frame(cpu, regs):
    fp = ctypes.create_string_buffer(512)
    cpu.trace(14, 0, ctypes.addressof(fp))
    control, status = struct.unpack_from('<HH', fp.raw)
    mxcsr, = struct.unpack_from('<I', fp.raw, 24)
    return dict(gp=[getattr(regs, name) & 0xFFFFFFFF for name in REGS], eflags=regs.eflags,
                fp=[control, status, mxcsr], xmm=[struct.unpack_from('<4I', fp.raw, 160 + i * 16)
                                                for i in range(8)])


def write_addresses(ins, regs):
    if ins.mnemonic in ('push', 'call'):
        yield regs.rsp - 4, 4
        return
    if ins.mnemonic == 'rep stosd':
        if regs.rcx:
            yield regs.rdi, 4
        return

    def reg(register):
        return getattr(regs, ALIASES[ins.reg_name(register)]) if register else 0

    for op in ins.operands:
        if op.type == X86_OP_MEM and op.access & CS_AC_WRITE:
            yield (reg(op.mem.base) + reg(op.mem.index) * op.mem.scale + op.mem.disp) & 0xFFFFFFFF, op.size


def capture(cpu, image, code, body, case):
    name, target, caller, stop, banks, gp, flags = case
    for at, value in banks.items():
        cpu.write(at, value)
    ins = code.at(caller)
    assert cpu.read(caller, ins.size) == image.read(caller, ins.size)
    cpu.prepare(caller, STACK, dict(zip(REGS, gp, strict=True), eflags=flags))
    cpu.trace(9)
    regs = cpu.wait_stop()
    assert regs.rip == target and cpu.read(regs.rsp, 4) == words(caller + 5)
    entry = frame(cpu, regs)
    banks = {address: cpu.read(address, len(before)) for address, before in banks.items()}
    stores, instructions, handoff = [], [], None
    for _ in range(2600):
        if regs.rip == (stop or caller + 5):
            break
        pc = regs.rip
        assert pc in body, (name, hex(pc))
        op = code.at(pc)
        assert cpu.read(pc, op.size) == image.read(pc, op.size)
        before = [(address, size, cpu.read(address, size)) for address, size in write_addresses(op, regs)]
        if not instructions or instructions[-1] != pc or op.mnemonic != 'rep stosd':
            instructions.append(pc)
        cpu.trace(9)
        regs = cpu.wait_stop()
        stores.extend(dict(instruction=pc, address=address, before=old.hex(), written=cpu.read(address, size).hex())
                      for address, size, old in before)
        if regs.rip == stop:
            assert op.mnemonic == 'call'
            handoff = [pc, stop]
    else:
        raise RuntimeError(f'{name} did not reach its original boundary')
    return dict(name=name, target=target, start=entry, end=frame(cpu, regs), handoff=handoff, instructions=instructions,
                writes=stores, banks=[dict(address=at, before=old.hex(), after=cpu.read(at, len(old)).hex())
                                      for at, old in sorted(banks.items())])


DRIVER = CPP[:CPP.index('int main(')].replace('native_campaign_save_pending_tu15.hpp',
                                                'native_campaign_bsp_activation_tu15.hpp') + r'''
int main(int argc, char **argv) try {
    if (argc != 2) return 2;
    std::ifstream input(argv[1]);
    const auto rows = Json::parse(input);
    for (const auto &row : rows) try {
        Memory memory;
        for (const auto &bank : row.at("banks"))
            memory.banks.emplace(bank.at("address"), bytes(bank.at("before")));
        SourcePhysicsWorldRuntimeAbi abi{};
        load(abi, row.at("start"));
        std::vector<SourcePhysicsContactRecordStore> stores;
        std::vector<std::uint32_t> instructions;
        const SourcePhysicsContactRecordObserver observe = [&](const auto &store){ stores.push_back(store); };
        SourcePhysicsWorldRuntimeServices services;
        services.instruction = [&](auto pc){ instructions.push_back(pc); };
        services.required_owner = [&](auto &, const auto &call, auto &, const auto &) {
            check(!call.tail && Json::array({call.instruction, call.target}) == row.at("handoff"), "actual owner");
            throw SoundBoundary{};
        };
        bool stopped = false;
        try {
            if (row.at("target") == 0x171120u)
                native_campaign_bsp_prepare_collision_tu15(memory, abi, *abi.floating_point, services, observe);
            else
                native_campaign_bsp_activation_tu15(memory, abi, *abi.floating_point, services, observe);
        }
        catch (const SoundBoundary &) { stopped = true; }
        check(stopped == !row.at("handoff").is_null(), "completion or dependency boundary");
        compare(abi, row.at("end"));
        const auto &wanted = row.at("instructions");
        check(instructions.size() == wanted.size(), "instruction count " + std::to_string(instructions.size())
            + " expected " + std::to_string(wanted.size()));
        for (std::size_t n = 0; n < wanted.size(); ++n)
            check(instructions[n] == wanted[n], "instruction " + std::to_string(n) + " got "
                + std::to_string(instructions[n]) + " expected " + wanted[n].dump());
        check(stores.size() == row.at("writes").size(), "store count");
        for (std::size_t n = 0; n < stores.size(); ++n)
            check(equal(stores[n], decode(row.at("writes")[n])), "ordered store " + std::to_string(n));
        for (const auto &bank : row.at("banks"))
            check(memory.banks.at(bank.at("address")) == bytes(bank.at("after")), "retained bank");
    } catch(const std::exception &error) {
        throw std::runtime_error(row.at("name").get<std::string>() + ": " + error.what());
    }
    std::cout << rows.size() << " native BSP selection and collision comparisons matched\n";
    return 0;
} catch(const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = Xbe(NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    code = _Code(image, '.text')
    caller_targets = [(caller, ENTRY) for caller in CALLERS]
    caller_targets.append((COLLISION_CALLER, COLLISION_ENTRY))
    for caller, target in caller_targets:
        op = code.at(caller)
        assert op.mnemonic == 'call' and op.size == 5 and op.operands[0].imm == target
    entries = (ENTRY, 0x13A880, 0x13A820, 0x126830, 0x31D400, COLLISION_ENTRY, 0x24FF70)
    body = set().union(*(complete_body(code, entry).code for entry in entries))
    source_paths = (SOURCE, 'include/halo2/native_campaign_bsp_activation_tu15.hpp',
                    'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
                    'tools/original_audio_cpu.py', 'tools/validate_native_campaign_bsp_activation_tu15.py')

    def hashes():
        return {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in source_paths}

    pins = hashes()
    with OriginalAudioCpu(image, scratch / 'original.elf', 0x027F, 0x1F80) as cpu:
        cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
        rows = [capture(cpu, image, code, body, case) for case in (*cases(image), *collision_cases())]
    fixture, driver = scratch / 'bsp.json', scratch / 'compare.cpp'
    fixture.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    compilers = (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
                 ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie']))
    for label, compiler, options in compilers:
        binary = scratch / label
        subprocess.run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                        '-Iinclude', '-Isrc', str(driver), SOURCE, '-o', str(binary)], cwd=ROOT, check=True)
        results[label] = subprocess.check_output([str(binary), str(fixture)], text=True).strip()
        print(results[label], flush=True)
    assert hashes() == pins
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(dict(passed=True, original_image_sha256=NEW_PIN,
        authenticated_callers=[hex(caller) for caller in CALLERS], native_results=results,
        cases=len(rows), completed=[row['name'] for row in rows if not row['handoff']],
        collision_cases=[row['name'] for row in rows if row['target'] == COLLISION_ENTRY],
        handoffs={row['name']: [hex(value) for value in row['handoff']] for row in rows if row['handoff']},
        executed_original_instructions=sum(len(row['instructions']) for row in rows),
        ordered_stores=sum(len(row['writes']) for row in rows), source_hashes=pins,
        owned_scratch=str(scratch), retained_large_artifacts=[]), indent=2) + '\n')


if __name__ == '__main__':
    main()
