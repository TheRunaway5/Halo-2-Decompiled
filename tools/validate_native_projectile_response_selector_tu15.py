#!/usr/bin/env python3
"""Compare the prepared response selector against unchanged Xbox TU1.5 code."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

from native_projectile_response_selector_replacements import ROUTES, SPAN
from oracle_sniper_ricochet_tu15 import HARDWARE_PROBE, NEW_DEFAULT, NEW_PIN, ROOT, Xbe
from unicorn import UC_ARCH_X86, UC_HOOK_CODE, UC_HOOK_MEM_WRITE, UC_MODE_32, Uc
from unicorn import x86_const as xc


START, END = 0xfffb0, 0x100118
EXITS = tuple(int(pc, 16) for pc in ROUTES)
STACK, HIT, ROW, SEED, POOL = 0x02000000, 0x02002000, 0x02003000, 0x02004000, 0x02005000
HEADERS = POOL + 0x100
BANK_SIZE = 0x6000
GP = tuple(getattr(xc, f'UC_X86_REG_{name}') for name in ('EAX', 'ECX', 'EDX', 'EBX', 'ESP', 'EBP', 'ESI', 'EDI'))
XMM = tuple(getattr(xc, f'UC_X86_REG_XMM{i}') for i in range(8))
INITIAL_GP = (0x13243546, 0x24354657, 0x35465768, 0x02001000, STACK, HIT, 0x68798A9B, 0x798A9BAC)
INITIAL_XMM = [[0x3f800000 + 0x10000 * i + 0x100000 * lane for lane in range(4)] for i in range(8)]
CANONICAL = 'src/physics/physics_live_support_tu15_generated.cpp'
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_response_selector.hpp'
INSTALLER = 'tools/native_projectile_response_selector_replacements.py'
SPECIALIZER = 'tools/specialize_native_operands.py'

CPP = r'''
#include "gameplay/weapons/native_tu15_projectile_response_selector.hpp"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

using namespace halo2;
using Json = nlohmann::json;

struct WorldState : halo2::physics_world_runtime_detail::WorldState {
    using halo2::physics_world_runtime_detail::WorldState::WorldState;
};

class Memory final : public SourcePhysicsContactMemory {
public:
    std::map<std::uint32_t, std::uint8_t> bytes;

    void read(std::uint32_t address, std::span<std::byte> output) const override {
        for (auto &byte : output) {
            const auto it = bytes.find(address++);
            byte = it == bytes.end() ? std::byte{} : std::byte{it->second};
        }
    }

    void write(std::uint32_t address, std::span<const std::byte> input) override {
        for (auto byte : input)
            bytes[address++] = std::to_integer<std::uint8_t>(byte);
    }
};

static std::uint32_t prepared_branch(WorldState &s) {
@BOUND@
@EXITS@
}

static void verify(const Json &row, const Json &constants) {
    Memory memory;
    for (const auto &source : {std::cref(constants), std::cref(row.at("initial"))}) {
        for (const auto &entry : source.get()) {
            auto address = entry.at(0).get<std::uint32_t>();
            for (auto byte : entry.at(1)) memory.bytes[address++] = byte.get<std::uint8_t>();
        }
    }
    const auto &expected = row.at("expected");
    const auto &stores = expected.at("stores");
    Memory expected_memory = memory;
    for (const auto &store : stores) {
        auto address = store.at(1).get<std::uint32_t>();
        for (auto byte : store.at(3)) expected_memory.bytes[address++] = byte.get<std::uint8_t>();
    }
    std::size_t next_store = 0;
    const SourcePhysicsContactRecordObserver observe = [&](const auto &store) {
        const auto &original = stores.at(next_store++);
        auto raw = [](const auto &bytes) {
            std::vector<unsigned> result;
            for (auto value : bytes) result.push_back(std::to_integer<unsigned>(value));
            return Json(result);
        };
        if (store.address != original[1] || store.instruction != original[0] ||
            raw(store.before) != original[2] || raw(store.written) != original[3])
            throw std::runtime_error("Ordered store differs at index " + std::to_string(next_store - 1));
    };
    std::vector<std::uint32_t> trace;
    SourcePhysicsWorldRuntimeServices services;
    services.instruction = [&](std::uint32_t pc) { trace.push_back(pc); };
    SourcePhysicsContactRuntimeAbi seed{};
    seed.gp = row.at("gp");
    seed.xmm = row.at("xmm");
    seed.eflags = 0x202u;
    seed.floating_point = SourcePhysicsFactoryFloatingPoint{0x027fu, 0x1f80u};
    WorldState state{memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(seed);
    const auto result = prepared_branch(state);
    const auto after = state.save();
    if (result != expected.at("route") || next_store != stores.size() || Json(trace) != expected.at("trace"))
        throw std::runtime_error("Source route or instruction trace differs " + Json(trace).dump());
    if (Json(after.gp) != expected.at("gp") || after.eflags != expected.at("flags"))
        throw std::runtime_error("GP/EFLAGS differ " + Json(after.gp).dump() + " " + std::to_string(after.eflags));
    if (Json(after.xmm) != expected.at("xmm") || after.floating_point->mxcsr != expected.at("mxcsr"))
        throw std::runtime_error("XMM/MXCSR differs " + Json(after.xmm).dump() + " " + std::to_string(after.floating_point->mxcsr));
    if (after.x87_depth != 0 || after.x87_status != expected.at("x87_status"))
        throw std::runtime_error("x87 stack/status differs " + std::to_string(after.x87_status));
    if (memory.bytes != expected_memory.bytes)
        throw std::runtime_error("Final memory differs");
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream stream(argv[1]);
    const auto document = Json::parse(stream);
    for (const auto &row : document.at("cases")) {
        try {
            verify(row, document.at("constants"));
        } catch (const std::exception &e) {
            std::cerr << row.at("name") << ": " << e.what() << '\n';
            return 1;
        }
    }
}
'''


def sha(data):
    return hashlib.sha256(data).hexdigest()


def f32(value):
    return struct.unpack('<I', struct.pack('<f', value))[0]


def make_fixtures(authored):
    for row in authored:
        yield f'{row["map"]}_{row["rifle"]}_{row["name"]}', bytes.fromhex(row['original_row']), {}

    def row(chance=0., default=4, alternate=5, flags=0, angle_upper=0., speed_upper=0.):
        data = bytearray(0x58)
        struct.pack_into('<H', data, 2, default)
        struct.pack_into('<HH', data, 0x14, alternate, flags)
        struct.pack_into('<5I', data, 0x18, f32(chance), f32(.25), f32(angle_upper), f32(.25), f32(speed_upper))
        return data

    for default in (*range(8), 0xffff, 0x8000):
        yield f'default_{default}', row(default=default), {}
    for chance in (1., 2., -1., -.0, float('inf'), float('nan')):
        yield f'chance_{chance}', row(chance=chance), {}
    for chance in (.2, .5, .8):
        for seed in (0, 0x12345678, 0xffffffff):
            yield f'roll_{chance}_{seed}', row(chance=chance), {'seed': seed}
    for criteria in ('angle', 'speed'):
        for value in (.125, .25, .5, .75, .875, float('nan')):
            yield f'{criteria}_{value}', row(chance=1., **{criteria + '_upper': .75}), {criteria: value}
    for flags in (1, 2, 3):
        for kind, target_type in ((1, 0), (4, 0), (4, 1), (4, 2), (4, 32)):
            yield f'target_{flags}_{kind}_{target_type}', row(chance=1., flags=flags), dict(kind=kind, target_type=target_type)


def create_hardware_probe(image, scratch, start, end, exits, constants, parts=None, providers=()):
    prefix = ['.section .original, "ax"', '.code32']
    fragments = []
    for number, (first, last) in enumerate(parts if parts is not None else ((start, end),)):
        filename = f'original_{number}.bin'
        (scratch / filename).write_bytes(image.read(first, last-first))
        fragments.append((first, f'.incbin "{filename}"'))
    fragments.extend((pc, f'jmp route_{pc:x}') for pc in exits)
    base = min(pc for pc, _ in fragments)
    for pc, assembly in sorted(fragments):
        prefix.extend((f'.org {pc-base}', assembly))
    sections = []
    sections_with_data = [(address, raw, 'a') for address, raw in constants]
    sections_with_data.extend((address, raw, 'ax') for address, raw in providers)
    for number, (address, raw, flags) in enumerate(sections_with_data):
        name, binary = f'.constant_{number}', f'constant_{number}.bin'
        (scratch / binary).write_bytes(raw)
        prefix.extend((f'.section {name}, "{flags}"', f'.incbin "{binary}"'))
        sections.append(f'--section-start={name}={address:#x}')
    hardware = '\n'.join(prefix) + '\n' + HARDWARE_PROBE[HARDWARE_PROBE.index('.section .fixture'):]
    hardware = hardware.replace('context: .skip 168', 'context: .skip 168\nroute: .skip 4\nstatus: .skip 4')
    hardware = hardware.replace('$0x60a8', '$0x60b0')
    hardware = hardware.replace('    ldmxcsr', '    fninit\n    fldcw control_word\n    ldmxcsr')
    hardware = hardware.replace('    stmxcsr', '    fnstsw status\n    stmxcsr')
    thunks = ''.join(f'route_{pc:x}:\n    movl ${pc}, route\n    jmp capture\n' for pc in exits)
    hardware = hardware.replace('capture:\n', thunks + 'capture:\n')
    hardware = hardware.replace('.section .note.GNU-stack', 'control_word: .word 0x027f\n.section .note.GNU-stack')
    (scratch / 'wrapper.S').write_text(hardware)
    commands = [
        ['as', '--64', 'wrapper.S', '-o', 'wrapper.o'],
        ['ld', '-m', 'elf_x86_64', f'--section-start=.original={base:#x}', *sections,
         '--section-start=.fixture=0x2000000', '--section-start=.text=0x3000000',
         '--defsym', f'original_entry={start:#x}', 'wrapper.o', '-o', 'original'],
    ]
    for command in commands:
        subprocess.run(command, cwd=scratch, check=True)
    return commands


def initial_values(raw, fixture):
    def u32(value):
        return struct.pack('<I', value)

    return [
        (STACK + 0x10, u32(f32(fixture.get('speed', 0.5)))), (STACK + 0x14, u32(ROW)),
        (STACK + 0x20, u32(f32(fixture.get('angle', 0.5)))), (ROW, bytes(raw)),
        (HIT, u32(fixture.get('kind', 1))), (HIT + 0x40, u32(0x12340003)),
        (POOL + 0x44, u32(HEADERS)), (HEADERS + 3 * 12 + 3, bytes((fixture.get('target_type', 0),))),
        (SEED, u32(fixture.get('seed', 0x12345678))),
    ]


def original_case(image, scratch, initial, name, start, end, exits, constants, gp_input, xmm_input,
                  emulated_undefined_flags=0, providers=(), instruction_limit=160, parts=None):
    emu = Uc(UC_ARCH_X86, UC_MODE_32)
    mapped = set()
    # End the translation block at each probe exit. The hook stops before the
    # sentinel executes, including when the exit lies beside a page boundary.
    ranges = parts if parts is not None else ((start, end),)
    original = [(first, image.read(first, last-first)) for first, last in ranges]
    for address, raw in (*original, *[(pc, b'\xcc') for pc in exits], *constants, *providers):
        for page in range(address & ~0xfff, (address + len(raw) + 0xfff) & ~0xfff, 0x1000):
            if page not in mapped:
                emu.mem_map(page, 0x1000)
                mapped.add(page)
        emu.mem_write(address, raw)
    emu.mem_map(STACK, BANK_SIZE)
    for address, raw in initial:
        emu.mem_write(address, raw)
    for reg, value in zip(GP, gp_input):
        emu.reg_write(reg, value)
    for reg, lanes in zip(XMM, xmm_input):
        emu.reg_write(reg, int.from_bytes(struct.pack('<4I', *lanes), 'little'))
    emu.reg_write(xc.UC_X86_REG_EFLAGS, 0x202)
    emu.reg_write(xc.UC_X86_REG_MXCSR, 0x1f80)
    emu.reg_write(xc.UC_X86_REG_FPCW, 0x027f)
    emu.reg_write(xc.UC_X86_REG_FPTAG, 0xffff)
    trace, stores = [], []
    provider_pcs = {pc for pc, _ in providers}

    def at(cpu, pc, size, _):
        if pc in exits:
            cpu.emu_stop()
            return
        if pc in provider_pcs:
            return
        assert any(first <= pc < last for first, last in ranges), (name, hex(pc))
        assert image.read(pc, size) == bytes(cpu.mem_read(pc, size)), (name, hex(pc))
        trace.append(pc)

    def write(cpu, _access, address, size, value, _):
        previous = list(cpu.mem_read(address, size))
        stores.append([cpu.reg_read(xc.UC_X86_REG_EIP), address, previous, list(value.to_bytes(size, 'little'))])

    emu.hook_add(UC_HOOK_CODE, at)
    emu.hook_add(UC_HOOK_MEM_WRITE, write)
    bank = bytes(emu.mem_read(STACK, BANK_SIZE))
    emu.emu_start(start, 0, count=instruction_limit)
    exit_pc = emu.reg_read(xc.UC_X86_REG_EIP)
    assert exit_pc in exits
    seed = struct.pack('<44I', *gp_input, 0x202, 0x1f80, *(x for lanes in xmm_input for x in lanes), 0, 0)
    real = subprocess.run(['./original'], check=True, cwd=scratch, input=bank + seed,
                          stdout=subprocess.PIPE).stdout
    assert len(real) == BANK_SIZE + len(seed)
    assert real[:BANK_SIZE] == bytes(emu.mem_read(STACK, BANK_SIZE)), name
    registers = struct.unpack_from('<44I', real, BANK_SIZE)
    assert list(registers[:8]) == [emu.reg_read(reg) for reg in GP] and registers[42] == exit_pc, name
    emulated_flags = emu.reg_read(xc.UC_X86_REG_EFLAGS)
    assert ((registers[8] ^ emulated_flags) & ~emulated_undefined_flags) == 0, (
        name, hex(registers[8]), hex(emulated_flags))
    for reg, offset in zip(XMM, range(10, 42, 4)):
        assert struct.pack('<4I', *registers[offset:offset+4]) == emu.reg_read(reg).to_bytes(16, 'little'), name
    return dict(trace=trace, stores=stores, gp=list(registers[:8]), flags=registers[8], mxcsr=registers[9],
                xmm=[list(registers[i:i+4]) for i in range(10, 42, 4)], route=exit_pc, x87_status=registers[43])


def verify_prepared(scratch, cases, constants, candidate, installer, entry, span, call, exits, prepared_dir=None,
                    receipt_key='native_spatial_owners', probe_branch=None, canonical=CANONICAL,
                    allow_literal_fallback=False, preamble=''):
    data = scratch / 'cases.json'
    data.write_text(json.dumps(dict(cases=cases, constants=[(addr, list(raw)) for addr, raw in constants])))
    source_hashes = {path: sha((ROOT / path).read_bytes()) for path in (canonical, candidate, installer)}
    shared = prepared_dir if prepared_dir is not None else scratch
    saved_specializer = shared / 'specializer.py'
    prepared = shared / 'prepared.cpp'
    launcher = ('import sys; from pathlib import Path; source = sys.argv.pop(1); real = sys.argv.pop(1); '
                'sys.path.insert(0,str(Path(real).parent)); '
                'exec(compile(Path(source).read_bytes(), real, "exec"), {"__name__":"__main__","__file__":real})')
    command = [sys.executable, '-B', '-c', launcher, str(saved_specializer), str(ROOT / SPECIALIZER),
               '--source', canonical, '--output', str(prepared)]
    if not prepared.exists():
        saved_specializer.write_bytes((ROOT / SPECIALIZER).read_bytes())
        subprocess.run(command, cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
    receipt = json.loads(prepared.with_suffix('.operands.json').read_text())
    prepared_bytes = prepared.read_bytes()
    assert receipt['specialized_sha256'] == sha(prepared_bytes)
    assert entry in receipt[receipt_key]
    bound, = span.findall(prepared_bytes.decode())
    assert call in bound
    assert ('instruction_literal' in bound) == allow_literal_fallback
    entries = '\n'.join(f'L{pc:x}: return {pc:#x}u;' for pc in exits)
    cpp = scratch / 'verify.cpp'
    branch = bound if probe_branch is None else probe_branch
    if allow_literal_fallback:
        branch = '    using namespace halo2::physics_step_detail;\n' + branch
    cpp.write_text(preamble + '\n' + CPP.replace(CANDIDATE.removeprefix('src/'), candidate.removeprefix('src/'))
                   .replace('@BOUND@', branch).replace('@EXITS@', entries))
    binary = scratch / 'verify'
    compiler = ['c++', '-std=c++20', '-O2', '-frounding-math', '-ffp-contract=off', '-Iinclude', '-Isrc',
                str(cpp), '-o', str(binary)]
    subprocess.run(compiler, cwd=ROOT, check=True)
    subprocess.run([str(binary), str(data)], cwd=ROOT, check=True)
    assert all(sha((ROOT / path).read_bytes()) == digest for path, digest in source_hashes.items())
    source_hashes[SPECIALIZER] = sha(saved_specializer.read_bytes())
    return dict(source_sha256=source_hashes, prepared_sha256=sha(prepared_bytes),
                prepared_branch_sha256=sha(bound.encode()), commands=[command, compiler])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original', type=Path, required=True)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    pinned = json.loads(args.original.read_text())
    image = Xbe(NEW_DEFAULT)
    assert sha(image.data) == NEW_PIN == pinned['original_xbe_sha256']
    constants = ((0x46a0c8, image.read(0x46a0c8, 0x9c)), (0x100d04, image.read(0x100d04, 28)),
                 (0x4ecbd0, struct.pack('<I', POOL)), (0x4f3cd8, struct.pack('<I', SEED)))
    hardware_commands = create_hardware_probe(image, scratch, START, END, EXITS, constants)
    cases = []
    for name, raw, spec in make_fixtures(pinned['original_material_rows']):
        initial = initial_values(raw, spec)
        expected = original_case(image, scratch, initial, name, START, END, EXITS, constants, INITIAL_GP, INITIAL_XMM)
        cases.append(dict(name=name, initial=[(addr, list(data)) for addr, data in initial], gp=INITIAL_GP,
                          xmm=INITIAL_XMM, expected=expected))
    prepared = verify_prepared(scratch, cases, constants, CANDIDATE, INSTALLER, 'fffb0', SPAN,
                               'native_projectile_response_selector::choose(s)', EXITS)
    prepared['commands'] = hardware_commands + prepared['commands']
    report = dict(passed=True, original_xbe_sha256=NEW_PIN,
                  original_branch_sha256=sha(image.read(START, END - START)),
                  cases=len(cases), stock_rows=len(pinned['original_material_rows']),
                  instructions=sum(len(case['expected']['trace']) for case in cases),
                  stores=sum(len(case['expected']['stores']) for case in cases),
                  routes=sorted({hex(case['expected']['route']) for case in cases}),
                  physical_cpu_x87_mxcsr_gp_and_xmm=True, no_instruction_patches=True,
                  scratch=str(scratch), retained_large_artifacts=[], **prepared)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
