#!/usr/bin/env python3
"""Compare production TU1.5 melee update and interruption with original x86."""

import argparse
import ctypes
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

from native_frame_misc_replacements import body
from validate_native_campaign_cache_header_validation_tu15 import run_until, step
from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, RETURN, ROOT,
    STACK, Xbe, _Code, destinations, frame,
)


HEADER = 'src/gameplay/units/native_tu15_melee_action.hpp'
CANONICAL = 'src/physics/physics_live_support_tu15_generated.cpp'
SPECIALIZER = 'tools/specialize_native_operands.py'
SOURCES = (HEADER, CANONICAL, SPECIALIZER, 'tools/native_frame_misc_replacements.py',
           'src/physics/runtime/physics_contact_runtime_internal.hpp', 'src/physics/runtime/physics_step_internal.hpp',
           'src/physics/runtime/physics_world_runtime_internal.hpp', 'tools/original_audio_cpu.py',
           'tools/validate_native_melee_action_tu15.py', 'tools/validate_native_campaign_menu_local_users_tu15.py',
           'tools/validate_native_campaign_cache_header_validation_tu15.py')

UPDATE, INTERRUPT, ACTIONS, ACTION_RESUME = 0xec620, 0xec750, 0xe8d80, 0xe8de0
IMPACT, RESTART = 0xd18c0, 0xebfa0
OBJECT_HEADER, OBJECT_ROWS, UNIT, CLOCK = 0x1001000, 0x1002000, 0x1005000, 0x1007000
UNIT_DATUM = 0x92bc002a
SEMANTIC, MELEE_LUNGE, SWORD_LUNGE = 0xe000607, 0xa0005bb, 0x130005bc
RANGES = {
    (UPDATE, INTERRUPT): '3d1a6b9049a604e027a7b9cbd383efe3332329823303911e85d90a6a2099e5ac',
    (INTERRUPT, 0xec780): '47a5ef8e3604b736b5f322f875a2dd523900164120f6677b0f2ee0c676554ae4',
}
EDGES = {0xec684: (IMPACT, 0xec689), 0xec722: (RESTART, 0xec727)}
INPUTS = {0x46a0c4: '8180803b', 0x44a8a0: '9a99193e', 0x44a8d4: 'ae47613e'}


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def words(*values):
    return struct.pack(f'<{len(values)}I', *values)


def authenticate(image, code):
    assert sha(image.data) == NEW_PIN
    for (start, end), pin in RANGES.items():
        assert sha(image.read(start, end - start)) == pin
    for address, value in INPUTS.items():
        assert image.read(address, 4).hex() == value
    slot = 0x473d28 + 27 * 4
    assert image.read(slot, 4) == words(0x473b74)
    assert image.read(0x473b74 + 4, 12) == words(UPDATE, 0, INTERRUPT)
    assert code.at(0xe8dde).bytes.hex() == 'ffd0'
    for site, (target, resume) in EDGES.items():
        instruction = code.at(site)
        assert instruction.mnemonic == 'call' and instruction.operands[0].imm == target and site + instruction.size == resume


def setup(cpu, image, seed, *, entry=UPDATE, animation=SEMANTIC, progress=0, impact=6, duration=30,
          type_byte=0, lunge_age=8, rate=30, negative_action_offset=False, rounding=0,
          parent=False, real_restart_decline=False):
    stack = STACK - seed % 4 * 4
    gp = dict(zip(REGS, (0x89247900 + seed * 0x24d + i * 0x137 for i in range(8)), strict=True))
    gp['rsp'] = stack
    action_offset = -0x80 if negative_action_offset else 0x440
    unit = bytearray(0x630)
    unit_base = UNIT - 0x100
    action = UNIT + action_offset - unit_base
    flags = (1 << 27) if parent else (1 << 27) | 0x90400402
    struct.pack_into('<I', unit, action + 4, flags)
    struct.pack_into('<I', unit, action + 0x2c, animation)
    struct.pack_into('<6B', unit, action + 0x30, 0x96, (seed * 19) & 0xff, progress, impact, 25, duration)
    struct.pack_into('<h', unit, UNIT + 0x346 - unit_base, action_offset)
    unit[UNIT + 0x212 - unit_base] = 0xff
    unit[UNIT + 0x3dc - unit_base] = type_byte
    struct.pack_into('<i', unit, UNIT + 0x3ec - unit_base, lunge_age)
    header = bytearray(0x48)
    struct.pack_into('<I', header, 0x44, OBJECT_ROWS)
    rows = bytearray(12 * ((UNIT_DATUM & 0xffff) + 1))
    struct.pack_into('<I', rows, len(rows) - 4, UNIT)
    banks = {stack - 0x480: bytes((i * 37 + seed) & 0xff for i in range(0x480)) +
             words(RETURN, UNIT_DATUM, 27) + b'\xa5' * 20,
             unit_base: bytes(unit), OBJECT_HEADER: bytes(header), OBJECT_ROWS: bytes(rows),
             CLOCK: struct.pack('<Hh', 0xa048, rate), 0x4ecbd0: words(OBJECT_HEADER), 0x51df54: words(CLOCK),
             **{address: image.read(address, 4) for address in INPUTS}}
    for address, data in banks.items():
        cpu.write(address, data)
    cpu.control_word = 0x27f | rounding << 10
    cpu.prepare(ACTIONS if parent else entry, stack, gp)
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    registers = run_until(cpu, UPDATE) if parent else cpu.registers()
    if parent:
        assert cpu.read(registers.rsp, 12) == words(ACTION_RESUME, UNIT_DATUM, 27)
    return banks, registers, ACTION_RESUME if parent else RETURN, action + unit_base, flags


def capture(cpu, image, code, name, seed, **options):
    banks, registers, stop, action, initial_flags = setup(cpu, image, seed, **options)
    start = registers.rip
    banks = {address: cpu.read(address, len(data)) for address, data in banks.items()}
    before = frame(cpu, registers)
    sites, stores, edge = [], [], None
    for _ in range(130):
        pc = registers.rip
        if pc == stop:
            break
        assert UPDATE <= pc < 0xec780
        sites.append(pc)
        targets = [(registers.rsp + 0x10, 4)] if pc == 0xec6cc else destinations(code.at(pc), registers)
        changes = [(at, n, cpu.read(at, n).hex()) for at, n in targets]
        registers = step(cpu, registers, code)
        stores.extend([pc, at, old, cpu.read(at, n).hex()] for at, n, old in changes)
        if pc not in EDGES:
            continue
        owner, resume = EDGES[pc]
        stack = cpu.read(registers.rsp, 20)
        assert registers.rip == owner and struct.unpack_from('<I', stack)[0] == resume
        edge = dict(site=pc, target=owner, arguments=stack.hex(), before=frame(cpu, registers))
        if not options.get('real_restart_decline'):
            break
        assert owner == RESTART
        registers = run_until(cpu, resume)
        assert registers.rax & 0xff == 0
        edge['returned'] = frame(cpu, registers)
        edge['banks'] = [[at, cpu.read(at, len(data)).hex()] for at, data in banks.items()]
    else:
        raise AssertionError('Original melee action did not reach its return or a real provider')

    active = bool(cpu.read(action + 7, 1)[0] & 8)
    if registers.rip == stop:
        if start == INTERRUPT:
            assert cpu.read(action + 4, 4) == words(initial_flags)
            assert cpu.read(action + 0x2c, 4) == words(0xffffffff)
        elif options.get('real_restart_decline') or options.get('animation') == 0xffffffff:
            assert not active and cpu.read(action + 0x2c, 4) == words(0xffffffff)
        else:
            assert active and registers.rax & 0xff == 1
    result = dict(name=name, entry=start, parent=bool(options.get('parent')), before=before, after=frame(cpu, registers),
                  sites=sites, stores=stores, edge=edge, banks=[[at, data.hex(), cpu.read(at, len(data)).hex()]
                                                              for at, data in banks.items()])
    if options.get('parent'):
        assert registers.rip == ACTION_RESUME
        returned = run_until(cpu, RETURN)
        result['action_parent_completed_al'] = returned.rax & 0xff
        assert result['action_parent_completed_al'] == int(active)
    return result


COMPARE = COMPARE_PREFIX.replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"',
    '#include "gameplay/units/native_tu15_melee_action.hpp"').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;', '') + r'''
using physics_world_runtime_detail::WorldState;
using physics_world_runtime_detail::FpScope;

SourcePhysicsWorldRuntimeAbi load(const json &frame) {
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = frame.at("gp").get<decltype(abi.gp)>();
    abi.eflags = frame.at("flags");
    abi.x87_status = frame.at("fp")[1];
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{frame.at("fp")[0], frame.at("fp")[2]};
    const auto xmm = unhex(frame.at("xmm"));
    std::memcpy(abi.xmm.data(), xmm.data(), xmm.size());
    return abi;
}

void dispatch(WorldState &state, std::uint32_t target, std::uint32_t site, bool tail) {
    state.required(site, target, tail);
}

@PRODUCTION_BODIES@

unsigned compare(const json &fixture) {
    Memory memory;
    for (const auto &bank : fixture.at("banks")) memory.banks.emplace(bank.at(0), unhex(bank.at(1)));
    auto observed = json::array(), instructions = json::array();
    SourcePhysicsContactRecordObserver observe = [&](const auto &store) {
        observed.push_back(json::array({store.instruction, store.address, hex(store.before), hex(store.written)}));
    };
    const auto &edge = fixture.at("edge");
    bool reached = false;
    SourcePhysicsContactRuntimeServices services;
    services.instruction = [&](auto pc) { instructions.push_back(pc); };
    services.required_owner = [&](auto &, const auto &call, auto &child, const auto &) {
        if (reached || edge.is_null() || call.tail || call.target != edge.at("target") || call.instruction != edge.at("site"))
            throw std::runtime_error("Retained melee child route differs");
        reached = true;
        std::array<std::byte, 20> args;
        memory.read(child.gp[4], args);
        if (hex(args) != edge.at("arguments").get<std::string>())
            throw std::runtime_error("Retained melee child frame differs");
        check_frame(child, edge.at("before"), 0xed5u);
        if (!edge.contains("returned")) throw ChildBoundary{call.target};
        // Replay only this genuine original child's closed decline and its
        // private stack output. The live owner dispatches the ordinary child.
        for (const auto &bank : edge.at("banks")) memory.banks.at(bank.at(0)) = unhex(bank.at(1));
        child = load(edge.at("returned"));
    };
    const auto abi = load(fixture.at("before"));
    FpScope fps(*abi.floating_point);
    WorldState state{memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    try {
        switch (fixture.at("entry").get<unsigned>()) {
        @PRODUCTION_CASES@
        default: throw std::runtime_error("Melee fixture contains an unowned entry");
        }
    } catch (const ChildBoundary &child) {
        if (edge.at("target") != child.owner || edge.contains("returned")) throw;
    }
    if (reached == edge.is_null() || instructions != fixture.at("sites") || observed != fixture.at("stores")) {
        if (instructions != fixture.at("sites")) {
            const auto &expected = fixture.at("sites");
            for (std::size_t i = 0; i < std::min(expected.size(), instructions.size()); ++i)
                if (expected.at(i) != instructions.at(i))
                    throw std::runtime_error("Instruction mismatch at " + std::to_string(i) + " " +
                                             expected.at(i).dump() + " " + instructions.at(i).dump());
        }
        if (observed != fixture.at("stores")) {
            const auto &expected = fixture.at("stores");
            for (std::size_t i = 0; i < std::min(expected.size(), observed.size()); ++i)
                if (expected.at(i) != observed.at(i))
                    throw std::runtime_error("Store mismatch at " + std::to_string(i) + " " +
                                             expected.at(i).dump() + " " + observed.at(i).dump());
        }
        throw std::runtime_error("Melee child, instruction or store counts differ");
    }
    check_frame(state.save(), fixture.at("after"), 0xed5u);
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(2)))
            throw std::runtime_error("Melee retained memory differs");
    return observed.size();
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream stream(argv[1]);
    const auto rows = json::parse(stream);
    unsigned stores = 0;
    for (const auto &row : rows) try {
        stores += compare(row);
    } catch (const std::exception &error) {
        std::cerr << row.at("name") << ": " << error.what() << '\n';
        return 1;
    }
    std::cout << rows.size() << " original physical melee cases and " << stores << " ordered stores match\n";
}
'''


def production_source(scratch):
    derived = scratch / 'physics_live_support_tu15_specialized.cpp'
    command = [sys.executable, SPECIALIZER, '--source', CANONICAL, '--output', str(derived)]
    subprocess.run(command, cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
    output = derived.read_text()
    proof = json.loads(derived.with_suffix('.operands.json').read_text())
    installed = proof['native_spatial_owners']
    assert {'ec620', 'ec750'} <= set(installed)
    functions, public_cases = [], []
    for entry, method in ((UPDATE, 'update'), (INTERRUPT, 'interrupt')):
        owner = f'{entry:x}'
        public_case = f'case 0x{entry:x}u:run_{owner}(s);break;'
        assert output.count(public_case) == 1
        assert output.count(f'case 0x{entry:x}u:run_{owner}(s);return;') == 1
        function = body(output, owner)[0]
        assert f'halo2::native_tu15_melee_action::MeleeAction{{s}}.{method}(' in function
        assert 's.services.instruction' not in function
        functions.append(function)
        public_cases.append(public_case.replace('(s)', '(state)'))
    native = COMPARE.replace('@PRODUCTION_BODIES@', '\n\n'.join(functions)).replace('@PRODUCTION_CASES@', '\n        '.join(public_cases))
    return native, {'specializer_command': command, 'specialized_sha256': sha(derived.read_bytes()),
                    'compiled_production_body_sha256': [sha(value.encode()) for value in functions],
                    'exact_live_support_public_and_internal_routes': True}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    source_pins = {name: sha((ROOT / name).read_bytes()) for name in SOURCES}
    image = Xbe(NEW_DEFAULT)
    code = _Code(image, '.text')
    authenticate(image, code)
    cases = [
        ('melee_parent_continues', dict(parent=True)),
        ('melee_parent_genuine_restart_decline', dict(parent=True, progress=29, real_restart_decline=True)),
        ('no_animation_clears_flag', dict(animation=0xffffffff, negative_action_offset=True)),
        ('interruption_clears_only_animation', dict(entry=INTERRUPT, negative_action_offset=True)),
        ('signed_progress_wrap_keeps_action', dict(progress=127, duration=0xf0)),
        ('signed_progress_boundary_restarts', dict(progress=255, duration=0xff, real_restart_decline=True)),
        ('ordinary_impact_frame', dict(progress=6)),
        ('impact_frame_at_signed_wrap', dict(progress=255, impact=255, negative_action_offset=True)),
        ('generic_lunge_before_threshold', dict(animation=MELEE_LUNGE, type_byte=6, lunge_age=5)),
        ('generic_lunge_equal_threshold', dict(animation=MELEE_LUNGE, type_byte=6, lunge_age=4)),
        ('generic_lunge_ends_on_wrong_animation', dict(animation=MELEE_LUNGE, type_byte=5)),
        ('generic_lunge_ends_on_negative_age', dict(animation=MELEE_LUNGE, type_byte=6, lunge_age=-1)),
        ('signed_lunge_rate_continues', dict(animation=MELEE_LUNGE, type_byte=6, lunge_age=0, rate=-30)),
        ('sword_lunge_before_threshold', dict(animation=SWORD_LUNGE, type_byte=6, lunge_age=8)),
        ('sword_lunge_ends_on_equal_threshold', dict(animation=SWORD_LUNGE, type_byte=6, lunge_age=7)),
        ('sword_lunge_shall_keep_floor_rounding', dict(animation=SWORD_LUNGE, type_byte=6, lunge_age=7, rounding=1)),
        ('sword_lunge_shall_end_ceiling_rounding', dict(animation=SWORD_LUNGE, type_byte=6, lunge_age=7, rounding=2)),
    ]
    rows = []
    with OriginalAudioCpu(image, scratch / 'original-melee.elf', 0x27f, 0x1f80) as cpu:
        x87_and_sse = bytearray(cpu.fp.raw)
        x87_and_sse[160:288] = bytes((i * 17 + 5) & 0xff for i in range(128))
        ctypes.memmove(cpu.fp, bytes(x87_and_sse), len(x87_and_sse))
        for seed, (name, inputs) in enumerate(cases):
            rows.append(capture(cpu, image, code, name, seed, **inputs))
    fixtures = scratch / 'melee-physical.json'
    fixtures.write_text(json.dumps(rows))
    native, production = production_source(scratch)
    source = scratch / 'melee-production.cpp'
    source.write_text(native)
    compilers, commands = {}, []
    for compiler in ('g++', 'clang++'):
        executable = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-Iinclude', '-Isrc', str(source), '-o', str(executable)]
        subprocess.run(command, cwd=ROOT, check=True)
        compilers[compiler] = subprocess.check_output([executable, fixtures], text=True).strip()
        commands.append(command)
        print(compilers[compiler], flush=True)
    assert all(sha((ROOT / name).read_bytes()) == pin for name, pin in source_pins.items())
    result = dict(passed=True, original_sha256=NEW_PIN, original_machine='Linux hardware IA-32 mode',
                  original_bodies={f'{start:x}-{end:x}': pin for (start, end), pin in RANGES.items()},
                  production=production, sources=source_pins, native_source_sha256=sha(source.read_bytes()),
                  cases=[dict(name=row['name'], sites=len(row['sites']), stores=len(row['stores']),
                              original_action_parent_al=row.get('action_parent_completed_al'),
                              provider=None if row['edge'] is None else dict(
                                  site=row['edge']['site'], target=row['edge']['target'],
                                  arguments=row['edge']['arguments'], original_child_return_observed='returned' in row['edge']))
                         for row in rows],
                  compiler_commands=commands, compilers=compilers, scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(result, indent=2) + '\n')


if __name__ == '__main__':
    main()
