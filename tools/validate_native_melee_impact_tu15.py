#!/usr/bin/env python3
"""Compare native D18C0 setup and ray frames with unchanged physical TU1.5."""

import argparse
import ctypes
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys

from native_frame_misc_replacements import body
from validate_native_campaign_cache_header_validation_tu15 import run_until, step
from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, ROOT,
    Xbe, _Code, destinations, frame,
)
from validate_native_melee_action_tu15 import (
    ACTION_RESUME, OBJECT_ROWS, SEMANTIC, UNIT, UNIT_DATUM, setup as setup_action, words,
)


HEADER = 'src/gameplay/units/native_tu15_melee_impact.hpp'
CANONICAL = 'src/gameplay/units/source_combat_action_tu15_generated.cpp'
SPECIALIZER = 'tools/specialize_native_operands.py'
SOURCES = (HEADER, CANONICAL, SPECIALIZER, 'tools/native_frame_misc_replacements.py',
           'src/gameplay/units/native_tu15_melee_action.hpp', 'tools/validate_native_melee_action_tu15.py',
           'tools/validate_native_melee_impact_tu15.py', 'tools/original_audio_cpu.py',
           'tools/validate_native_campaign_menu_local_users_tu15.py',
           'tools/validate_native_campaign_cache_header_validation_tu15.py',
           'src/physics/runtime/physics_world_runtime_internal.hpp',
           'src/physics/runtime/physics_contact_runtime_internal.hpp',
           'src/physics/runtime/physics_step_internal.hpp', 'src/physics/runtime/native_tu15_codec_format_four_math.hpp')

ENTRY, GRID, UNARMED, CAST, CAST_RETURN, CAST_OWNER = 0xd18c0, 0xd1aa0, 0xd1da3, 0xd1ac0, 0xd1b89, 0x16c620
WEAPON, PARENT = 0x1005b00, 0x1005e00
TAGS, UNIT_TAG, WEAPON_TAG = 0x1006000, 0x1008000, 0x1008400
WORLD, BSP, NODES, PLANES = 0x1008800, 0x1008a00, 0x1008b00, 0x1008c00
WEAPON_DATUM, PARENT_DATUM, UNIT_DEFINITION, WEAPON_DEFINITION = 0xa327002b, 0xb8e0002c, 0x8eea000b, 0x96c6000d
EDGES = {0xd19b9: (0xcd4a0, 0xd19be, 1), 0xd19ca: (0x11f9c0, 0xd19cf, 1),
         0xd19cf: (0x30bd0, 0xd19d4, 1), 0xd1b84: (CAST_OWNER, CAST_RETURN, 7)}
RANGES = {
    (ENTRY, 0xd1a99): '44c7abc45d4a9948bd2309c43e3f355967a0092170baa7e5903231e95d52f85b',
    (CAST, CAST_RETURN): '9b6f8ce89bcf66e972a58b7aa1c5a45b9904f47b6f3d8332faa3a351b5a83ac7',
    (0xcd4a0, 0xcd904): '9d4e1d6389b7e1250baf0251ccf3da0a94395bddb7698e07b78080077af80d24',
    (0x11f9c0, 0x11fa4b): 'bbc432fea894bf7504f7d77a26ece3795558b6763da5257794996cc4f7560b3f',
    (0x30bd0, 0x30c3d): '4f4c2d45c01d134bfeb13a241868b18f6448b804f7af06c285206cd9c3a94db9',
}


def sha(value):
    return hashlib.sha256(value).hexdigest()


def setup(cpu, image, code, seed, *, mode='armed', forward=(0.6, 0.8, 0.0), dims=(1.5, 2.0, 3.5)):
    declared, _, _, _, _ = setup_action(cpu, image, seed, progress=6, parent=True)
    control = next(iter(declared))
    stack = control + 0x480
    initial = dict(declared)
    del initial[control]
    initial[stack - 0x1000] = cpu.read(stack - 0x1000, 0x1000) + declared[control][-32:]
    unit_address = UNIT - 0x100
    unit = bytearray(initial[unit_address])
    unit_slot = {'armed': 1, 'signed_armed': -3, 'no_slot': -1, 'empty_slot': 2}[mode]
    struct.pack_into('<I', unit, 0x100, UNIT_DEFINITION)
    struct.pack_into('<I', unit, 0x100 + 0x14, PARENT_DATUM)
    struct.pack_into('<3f', unit, 0x100 + 0x64, -0.5, 2.25, 0.625)
    struct.pack_into('<I', unit, 0x100 + 0x13c, 0xffffffff)
    struct.pack_into('<3f', unit, 0x100 + 0x168, *forward)
    struct.pack_into('<H', unit, 0x100 + 0x1fc, 0xffff)
    struct.pack_into('<b', unit, 0x100 + 0x212, unit_slot)
    struct.pack_into('<I', unit, 0x100 + 0x218 + unit_slot * 4,
                     WEAPON_DATUM if mode in ('armed', 'signed_armed') else 0xffffffff)
    initial[unit_address] = bytes(unit)
    initial[OBJECT_ROWS] += words(0x94ba0000, 0, WEAPON, 0xbf8b0000, 0, PARENT)
    initial[WEAPON] = words(WEAPON_DEFINITION) + bytes(0x100)
    parent = bytearray(0x118)
    struct.pack_into('<I', parent, 0x14, 0xffffffff)
    struct.pack_into('<I', parent, 0xb4, 0xffffffff)
    struct.pack_into('<3f', parent, 0x64, 1.25, -0.75, 0.5)
    initial[PARENT] = bytes(parent)
    tag_rows = bytearray(0x100)
    struct.pack_into('<I', tag_rows, (UNIT_DEFINITION & 0xffff) * 16 + 8, UNIT_TAG)
    struct.pack_into('<I', tag_rows, (WEAPON_DEFINITION & 0xffff) * 16 + 8, WEAPON_TAG)
    initial[TAGS] = bytes(tag_rows)
    unit_tag = bytearray(0x210)
    struct.pack_into('<I', unit_tag, 0x168, 0xffffffff)
    initial[UNIT_TAG] = bytes(unit_tag)
    weapon_tag = bytearray(0x210)
    for address in (0x190, 0x198, 0x1c0, 0x1c8, 0x1d0, 0x1d8, 0x1e0, 0x1e8, 0x1f0, 0x1f8):
        struct.pack_into('<I', weapon_tag, address, 0xffffffff)
    struct.pack_into('<3f', weapon_tag, 0x1b0, *dims)
    weapon_tag[0x1fc] = 0xd7
    initial[WEAPON_TAG] = bytes(weapon_tag)
    start_default = image.read(0x474d10, 4)
    start_default_address = struct.unpack('<I', start_default)[0]
    initial.update({0x4f0414: words(TAGS), 0x48a0b0: image.read(0x48a0b0, 2),
                    0x474d10: start_default, start_default_address: image.read(start_default_address, 12),
                    0x46a0cc: image.read(0x46a0cc, 4), 0x46a0d0: image.read(0x46a0d0, 4),
                    0x46a0ec: image.read(0x46a0ec, 4), 0x474c24: image.read(0x474c24, 2),
                    0x45695c: image.read(0x45695c, 4), 0x4ecc18: words(WORLD), 0x4ecc10: words(BSP),
                    0x4f9b50: words(WORLD + 0x60), WORLD: bytes(0xa0),
                    BSP: words(1, NODES, 1, PLANES) + bytes(0x30),
                    NODES: struct.pack('<H', 0) + b'\xff' * 6,
                    PLANES: struct.pack('<4f', 1, 0, 0, 0)})
    for address, data in initial.items():
        cpu.write(address, data)
    # Start at the real tick harness again, keeping this newly declared world
    # backing in place before its unmodified type-27 callback advances.
    cpu.prepare(0xe8d80, stack, {})
    registers = run_until(cpu, ENTRY)
    assert cpu.read(registers.rsp, 16) == words(0xec689, UNIT_DATUM, SEMANTIC, 0x96)
    return {address: len(data) for address, data in initial.items()}, registers


def stage(cpu, code, ranges, registers, name, exits, *, return_ray=True):
    before = frame(cpu, registers)
    initial = {address: cpu.read(address, n) for address, n in ranges.items()}
    start = registers.rip
    sites, writes, edges = [], [], []
    for _ in range(128):
        pc = registers.rip
        if pc in exits:
            break
        assert (ENTRY <= pc < GRID) if start == ENTRY else (CAST <= pc < CAST_RETURN)
        sites.append(pc)
        pending = [(at, n, cpu.read(at, n).hex()) for at, n in destinations(code.at(pc), registers)]
        registers = step(cpu, registers, code)
        writes.extend([pc, at, old, cpu.read(at, n).hex()] for at, n, old in pending)
        if pc not in EDGES:
            continue
        target, resume, count = EDGES[pc]
        args = cpu.read(registers.rsp, count * 4)
        assert registers.rip == target and struct.unpack_from('<I', args)[0] == resume
        edge = dict(site=pc, target=target, args=args.hex(), before=frame(cpu, registers))
        edges.append(edge)
        if target == CAST_OWNER:
            _, mask, origin, direction, unit, ignored, result = struct.unpack('<7I', args)
            assert mask == 0x2480000f and unit == UNIT_DATUM and ignored == 0xffffffff
            assert cpu.read(origin, 12) == struct.pack('<3f', 1.25, -0.75, 0.5)
            edge['ray'] = dict(origin=cpu.read(origin, 12).hex(), delta=cpu.read(direction, 12).hex(),
                               result_pointer=result)
            if not return_ray:
                break
        banks = {address: cpu.read(address, n) for address, n in ranges.items()}
        registers = run_until(cpu, resume)
        if target == CAST_OWNER:
            assert registers.rax & 0xff == 0
        edge['returned'] = frame(cpu, registers)
        edge['banks'] = [[address, current.hex()] for address, n in ranges.items()
                         if (current := cpu.read(address, n)) != banks[address]]
    else:
        raise AssertionError('Original D18C0 failed to arrive at a verified boundary')
    assert registers.rip in exits or registers.rip == CAST_OWNER and not return_ray
    return registers, dict(name=name, operation='begin' if start == ENTRY else 'cast', exit=registers.rip,
                           before=before, after=frame(cpu, registers), sites=sites, stores=writes, edges=edges,
                           banks=[[address, data.hex(), cpu.read(address, len(data)).hex()]
                                  for address, data in initial.items()])


def capture(cpu, image, code, name, seed, options):
    choices = dict(options)
    request = choices.pop('casts', 0)
    ranges, registers = setup(cpu, image, code, seed, **choices)
    registers, begin = stage(cpu, code, ranges, registers, name, (GRID, UNARMED))
    if not request:
        assert registers.rip == UNARMED
        return [begin]
    assert registers.rip == GRID
    rows = [begin]
    for index in range(request):
        registers = run_until(cpu, CAST)
        assert registers.rax & 0xffffffff == (index % 5 - 2) & 0xffffffff
        assert struct.unpack('<f', cpu.read(registers.rsp + 0x28, 4))[0] == index // 5 - 2
        checked_return = request == 25
        registers, row = stage(cpu, code, ranges, registers, f'{name}_ray_{index}',
                               (CAST_RETURN,), return_ray=checked_return)
        rows.append(row)
    if request == 25:
        original_return = run_until(cpu, ACTION_RESUME)
        assert original_return.rax & 0xff == 1
        rows[-1]['action_parent_return'] = True
    return rows


COMPARE = COMPARE_PREFIX.replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"',
    '#include "gameplay/units/native_tu15_melee_impact.hpp"').replace(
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

std::uint32_t begin(WorldState &s) {
    if (@BEGIN@) return 0xd1aa0;
    return 0xd1da3;
}

std::uint32_t cast(WorldState &s) {
    @CAST@
    return 0xd1b89;
}

std::size_t compare(const json &fixture) {
    Memory memory;
    for (const auto &bank : fixture.at("banks")) memory.banks.emplace(bank.at(0), unhex(bank.at(1)));
    auto stores = json::array(), sites = json::array();
    SourcePhysicsContactRecordObserver observe = [&](const auto &store) {
        stores.push_back(json::array({store.instruction, store.address, hex(store.before), hex(store.written)}));
    };
    const auto &edges = fixture.at("edges");
    std::size_t index = 0;
    SourcePhysicsContactRuntimeServices services;
    services.instruction = [&](auto site) { sites.push_back(site); };
    services.required_owner = [&](auto &, const auto &call, auto &state, const auto &) {
        const auto &edge = edges.at(index++);
        if (call.target != edge.at("target") || call.instruction != edge.at("site") || call.tail)
            throw std::runtime_error("Melee impact selected different provider");
        const auto expected = edge.at("args").get<std::string>();
        std::vector<std::byte> bytes(expected.size() / 2);
        memory.read(state.gp[4], bytes);
        if (hex(bytes) != expected) throw std::runtime_error("Melee impact provider frame differs");
        if (edge.contains("ray")) {
            const auto arg = [&](unsigned offset) { return physics_step_detail::r(memory, state.gp[4] + offset, 4); };
            std::array<std::byte, 12> origin, delta;
            memory.read(arg(8), origin);
            memory.read(arg(12), delta);
            if (hex(origin) != edge.at("ray").at("origin").get<std::string>() ||
                hex(delta) != edge.at("ray").at("delta").get<std::string>())
                throw std::runtime_error("Melee impact ray differs");
        }
        check_frame(state, edge.at("before"), 0xed5u);
        if (!edge.contains("returned")) throw ChildBoundary{call.target};
        // Continue across a real provider result measured on the original
        // hardware. Runtime code uses the checked provider directly.
        for (const auto &bank : edge.at("banks")) memory.banks.at(bank.at(0)) = unhex(bank.at(1));
        state = load(edge.at("returned"));
    };
    const auto abi = load(fixture.at("before"));
    FpScope fp(*abi.floating_point);
    WorldState state{memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    std::uint32_t outcome;
    try {
        outcome = fixture.at("operation") == "begin" ? begin(state) : cast(state);
    } catch (const ChildBoundary &child) {
        outcome = child.owner;
    }
    if (outcome != fixture.at("exit") || index != edges.size()) throw std::runtime_error("Melee impact exit differs");
    if (sites != fixture.at("sites") || stores != fixture.at("stores")) {
        const auto &expected = fixture.at("stores");
        for (std::size_t i = 0; i < std::min(stores.size(), expected.size()); ++i)
            if (stores.at(i) != expected.at(i))
                throw std::runtime_error("Melee impact store differs at " + std::to_string(i) + " " +
                                         expected.at(i).dump() + " " + stores.at(i).dump());
        throw std::runtime_error("Melee impact instruction or store count differs");
    }
    check_frame(state.save(), fixture.at("after"), 0xed5u);
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(2))) throw std::runtime_error("Melee impact bank differs");
    return stores.size();
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream stream(argv[1]);
    const auto rows = json::parse(stream);
    unsigned writes = 0;
    for (const auto &row : rows) try {
        writes += compare(row);
    } catch (const std::exception &error) {
        std::cerr << row.at("name") << ": " << error.what() << '\n';
        return 1;
    }
    std::cout << rows.size() << " physical melee impact stages and " << writes << " ordered stores match\n";
}
'''


def native_source(scratch):
    specialized = scratch / 'combat-specialized.cpp'
    command = [sys.executable, SPECIALIZER, '--source', CANONICAL, '--output', str(specialized)]
    subprocess.run(command, cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
    output = specialized.read_text()
    receipt = json.loads(specialized.with_suffix('.operands.json').read_text())
    assert 'd18c0' in receipt['native_spatial_owners']
    owner = body(output, 'd18c0')[0]
    assert output.count('case 0xd18c0u:run_d18c0(s);break;') == 1
    prefix = re.search(r'if \(!([^\n]+)\)\) goto Ld1da3;', owner)[1] + ')'
    cast = re.search(r'halo2::native_tu15_melee_impact::MeleeImpact\{s\}\.cast[^\n]+;', owner)[0]
    result = ('halo2::native_tu15_melee_contact::MeleeContact{s}.select()'
              if 'd1b89' in receipt['native_spatial_owners'] else '0xd1b89u')
    assert owner.index('Ld1ac0:') < owner.index(cast) < owner.index(result)
    assert '0xd18c0u' not in owner and '0xd1ac0u' not in owner
    return COMPARE.replace('@BEGIN@', prefix).replace('@CAST@', cast), {
        'specialization': command, 'specialized_sha256': sha(specialized.read_bytes()),
        'production_owner_sha256': sha(owner.encode()), 'exact_public_d18c0_route': True,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = {name: sha((ROOT / name).read_bytes()) for name in SOURCES}
    image = Xbe(NEW_DEFAULT)
    assert sha(image.data) == NEW_PIN
    for (start, end), pin in RANGES.items():
        assert sha(image.read(start, end - start)) == pin
    code = _Code(image, '.text')
    for site, (target, resume, _) in EDGES.items():
        op = code.at(site)
        assert op.mnemonic == 'call' and op.operands[0].imm == target and site + op.size == resume
    cases = [('no_slot', {'mode': 'no_slot'}), ('empty_slot', {'mode': 'empty_slot'}),
             ('armed_real_empty_world', {'casts': 25}),
             ('negative_slot_axis_z', {'casts': 1, 'mode': 'signed_armed', 'forward': (-0.7, 0.125, 0.8)}),
             ('axis_x_signed_extents', {'casts': 1, 'forward': (-0.75, 0.0, 0.25), 'dims': (-1.2, 0.3, 2.25)}),
             ('axis_y_signed_zero', {'casts': 1, 'forward': (-0.0, -1.0, 0.0), 'dims': (-0.0, 0, 3)})]
    rows = []
    with OriginalAudioCpu(image, scratch / 'melee-original.elf', 0x27f, 0x1f80) as cpu:
        fp = bytearray(cpu.fp.raw)
        fp[160:288] = bytes((i * 23 + 7) & 0xff for i in range(128))
        ctypes.memmove(cpu.fp, bytes(fp), len(fp))
        for seed, (name, options) in enumerate(cases):
            rows.extend(capture(cpu, image, code, name, seed, options))
    fixtures = scratch / 'melee-impact.json'
    fixtures.write_text(json.dumps(rows))
    native, production = native_source(scratch)
    source = scratch / 'melee-impact-production.cpp'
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
    assert all(sha((ROOT / name).read_bytes()) == pin for name, pin in sources.items())
    report = dict(passed=True, original_sha256=NEW_PIN, reference_cpu='hardware Linux IA-32',
                  original_ranges={f'{start:x}-{end:x}': pin for (start, end), pin in RANGES.items()},
                  source_pins=sources, production=production, compilers=compilers, commands=commands,
                  original_action_parents=len(cases), native_source_sha256=sha(source.read_bytes()),
                  rows=[dict(name=row['name'], exit=row['exit'], sites=len(row['sites']), stores=len(row['stores']),
                             action_parent_return=row.get('action_parent_return', False),
                             providers=[{key: edge[key] for key in ('site', 'target', 'args')}
                                        | (dict(ray=edge['ray']) if 'ray' in edge else {})
                                        | dict(real_original_return='returned' in edge) for edge in row['edges']])
                        for row in rows], scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
