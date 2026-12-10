#!/usr/bin/env python3
"""Compare the native damage constructor with unchanged TU1.5 on physical i386."""

import argparse
from dataclasses import dataclass
import ctypes
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

from native_frame_misc_replacements import body, digest
from split_native_translation_unit import split
import validate_native_melee_local_damage_tu15 as local


contact, impact, action = local.contact, local.impact, local.action
HEADER = 'src/gameplay/units/native_tu15_damage_request_initializer.hpp'
SUPPORT = 'src/physics/physics_live_support_tu15_generated.cpp'
ENTRY, END, REP, RET = 0xd8bb0, 0xd8c20, 0xd8bc2, 0xd8c15
BODY_PIN = 'a0cf98a9a47883e306b346d4a6181cf438a52dece2267972d353f29932bfb7a3'
CANONICAL_PIN = 'fd639101deac9e9388d7f273816d5d5b7812361f6f14e11e7b324e3760484d65'
LITERAL_READS = {0xd8bb0: (0x46a0d0, 4), 0xd8bca: (0x48a0b0, 2), 0xd8bd5: (0x474c24, 2)}
DF = 0x400
REQUEST_BANK = 0x100a000
RETURN = 0x3000000
STANDALONE_OWNER = '''
static void run_d8bb0(WorldState &s) {
    halo2::native_tu15_damage_request_initializer::initialize(s);
}
'''


@dataclass(frozen=True)
class Case:
    name: str
    displacement: int = 0x100
    df: bool = False
    datum: int = 0xe28c0117
    default_scale: int | None = None
    stack_alias: bool = False


CASES = (
    Case('ordinary_forward'),
    Case('unaligned_negative_zero', displacement=0x101, datum=0xffffffff, default_scale=0x80000000),
    Case('forward_signaling_nan_bits', displacement=0x102, default_scale=0x7f801a55),
    Case('backward_unaligned', displacement=0x103, df=True),
    Case('backward_aliases_saved_edi', df=True, stack_alias=True),
)


def literal_values(image, case):
    values = {address: image.read(address, size) for address, size in LITERAL_READS.values()}
    if case.default_scale is not None:
        values[0x46a0d0] = impact.words(case.default_scale)
        values[0x48a0b0] = struct.pack('<H', 0xa608)
        values[0x474c24] = struct.pack('<H', 0x3674)
    return values


def standalone(cpu, image, seed, case):
    stack = action.STACK - 0x400 - seed * 4
    request = stack - 4 if case.stack_alias else REQUEST_BANK + case.displacement
    pattern = lambda length: bytes((i * 31 + seed * 13) % 255 + 1 for i in range(length))
    bank = {stack - 0x100: pattern(0x100) + impact.words(RETURN, case.datum) + pattern(0x100),
            REQUEST_BANK: pattern(0x200), **literal_values(image, case)}
    for address, raw in bank.items():
        cpu.write(address, raw)
    inputs = dict(rax=0x18234567, rcx=0x8910453a, rdx=request, rbx=0xaf8d1a62,
                  rbp=0x89ad1230, rsi=0x90385931, rdi=0xaeaf1310, eflags=0x8d7 | (DF if case.df else 0))
    cpu.prepare(ENTRY, stack, inputs)
    fp = ctypes.create_string_buffer(512)
    cpu.trace(14, 0, ctypes.addressof(fp))
    seeded = bytearray(fp.raw)
    seeded[160:288] = pattern(128)
    cpufp = ctypes.create_string_buffer(bytes(seeded), 512)
    cpu.trace(15, 0, ctypes.addressof(cpufp))
    return cpu.registers(), {address: len(raw) for address, raw in bank.items()}, RETURN


def real_melee_call(cpu, image, code, stock):
    # Reset authored operands after the preceding declared constructor cases.
    for address, size in LITERAL_READS.values():
        cpu.write(address, image.read(address, size))
    sizes, _, _, _ = local.prepare(cpu, image, code, stock, 7, local.CASES[0])
    registers = impact.run_until(cpu, ENTRY)
    assert cpu.read(registers.rsp, 8) == impact.words(0xd21ca, stock.datum)
    assert registers.rdx == registers.rsp + 0x18
    return registers, sizes, 0xd21ca


def capture(cpu, code, name, registers, sizes, resume):
    before = contact.frame(cpu, registers)
    assert registers.rip == ENTRY
    initial = {address: cpu.read(address, size) for address, size in sizes.items()}
    stores, reads, sites = [], [], []
    rep_steps = 0
    while registers.rip != resume:
        pc = registers.rip
        assert ENTRY <= pc < END and len(stores) < 60, (name, hex(pc))
        if not sites or sites[-1] != pc:
            sites.append(pc)
        op = code.at(pc)
        if pc == REP:
            rep_steps += 1
            assert rep_steps <= 35
            destinations = [(registers.rdi, 4)] if registers.rcx else []
        else:
            destinations = contact.destinations(op, registers)
        targets = [(address, size, cpu.read(address, size).hex()) for address, size in destinations]
        if pc in LITERAL_READS:
            address, size = LITERAL_READS[pc]
        elif pc in (0xd8bc4, 0xd8c14, RET):
            address, size = registers.rsp + (8 if pc == 0xd8bc4 else 0), 4
        else:
            address = None
        if address is not None:
            reads.append([pc, address, size, cpu.read(address, size).hex()])
        registers = impact.step(cpu, registers, code)
        stores.extend([pc, address, old, cpu.read(address, size).hex()] for address, size, old in targets)
    ordered_clear = [int(store[1]) for store in stores if store[0] == REP]
    stride = -4 if before['flags'] & DF else 4
    assert ordered_clear == [before['gp'][2] + stride * i for i in range(34)]
    after = contact.frame(cpu, registers)
    assert after['gp'][4] == before['gp'][4] + 8 and after['flags'] & DF == before['flags'] & DF
    return dict(name=name, before=before, after=after, sites=sites, rep_steps=rep_steps, stores=stores, reads=reads,
                banks=[[address, raw.hex(), cpu.read(address, len(raw)).hex()] for address, raw in initial.items()])


COMPARE = (impact.COMPARE.split('void dispatch(', 1)[0]
           .replace('gameplay/units/native_tu15_melee_impact.hpp', 'gameplay/units/native_tu15_damage_request_initializer.hpp')
           .replace('    std::map<std::uint32_t, std::vector<std::byte>> banks;', '''
    std::map<std::uint32_t, std::vector<std::byte>> banks;
    std::uint32_t pc{};
    mutable json reads = json::array();''')
           .replace('std::ranges::copy(std::span(banks.at(base)).subspan(address - base, bytes.size()), bytes.begin());', '''
        std::ranges::copy(std::span(banks.at(base)).subspan(address - base, bytes.size()), bytes.begin());
        switch (pc) {
        case 0xd8bb0: case 0xd8bc4: case 0xd8bca: case 0xd8bd5: case 0xd8c14: case 0xd8c15:
            reads.push_back(json::array({pc, address, bytes.size(), hex(bytes)}));
            break;
        }''')) + r'''
@OWNER@

void compare(const json &row) {
    Memory memory;
    for (const auto &bank : row.at("banks")) memory.banks.emplace(bank.at(0), unhex(bank.at(1)));
    auto stores = json::array(), sites = json::array();
    std::size_t rep_observations = 0;
    SourcePhysicsContactRecordObserver observe = [&](const auto &store) {
        stores.push_back(json::array({store.instruction, store.address, hex(store.before), hex(store.written)}));
    };
    SourcePhysicsContactRuntimeServices services;
    services.instruction = [&](auto pc) {
        memory.pc = pc;
        if (pc == 0xd8bc2u) ++rep_observations;
        if (sites.empty() || sites.back() != pc) sites.push_back(pc);
    };
    const auto abi = load(row.at("before"));
    FpScope fp(*abi.floating_point);
    WorldState state{memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    run_d8bb0(state);
    check_frame(state.save(), row.at("after"), 0xed5u);
    if (rep_observations != 35 || sites != row.at("sites")) throw std::runtime_error("D8BB0 instruction trace differs");
    if (stores != row.at("stores")) throw std::runtime_error("D8BB0 store trace differs");
    if (memory.reads != row.at("reads")) throw std::runtime_error("D8BB0 input read trace differs");
    for (const auto &bank : row.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(2))) throw std::runtime_error("D8BB0 memory differs");
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream stream(argv[1]);
    const auto rows = json::parse(stream);
    std::size_t stores = 0, reads = 0;
    for (const auto &row : rows) try {
        compare(row);
        stores += row.at("stores").size();
        reads += row.at("reads").size();
    } catch (const std::exception &e) {
        std::cerr << row.at("name") << ": " << e.what() << '\n';
        return 1;
    }
    std::cout << rows.size() << " physical D8BB0 cases, " << stores << " ordered writes and "
              << reads << " reads match\n";
}
'''


def installed_source(scratch):
    output = scratch / Path(SUPPORT).name
    command = [sys.executable, impact.SPECIALIZER, '--source', SUPPORT, '--output', str(output)]
    subprocess.run(command, cwd=contact.ROOT, check=True, stdout=subprocess.DEVNULL)
    original = body((contact.ROOT / SUPPORT).read_text(), 'd8bb0')
    assert original and digest(original) == CANONICAL_PIN
    text = output.read_text()
    receipt = json.loads(output.with_suffix('.operands.json').read_text())
    assert 'd8bb0' in receipt['native_spatial_owners']
    assert text.count('case 0xd8bb0u:run_d8bb0(s);break;') == 1
    assert text.count(f'#include "{HEADER.removeprefix("src/")}"') == 1
    owner = body(text, 'd8bb0')[0]
    assert 'native_tu15_damage_request_initializer::initialize(s);' in owner and '0xd8bb0u' not in owner
    actual = contact.sha(output.read_bytes())
    assert actual == receipt['specialized_sha256']
    components = scratch / 'support-partition'
    manifest = split(output, components, 32)
    assert manifest['source_sha256'] == actual
    partition = next(row for row in manifest['entries'] if row['entry'] == 'run_d8bb0')
    shard = f"body_{partition['chunk']:03d}.cpp"
    assert owner.removeprefix('static ') in (components / shard).read_text()
    return owner, dict(specialized_sha256=actual, installed_owner_sha256=contact.sha(owner.encode()),
                       normalized_canonical_owner_sha256=CANONICAL_PIN, partition=partition, shard=shard,
                       shard_sha256=contact.sha((components / shard).read_bytes()), command=command)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = (HEADER, 'tools/validate_native_damage_request_initializer_tu15.py', *local.SOURCE_PINS)
    if args.production:
        sources += (SUPPORT, impact.SPECIALIZER, 'tools/native_frame_misc_replacements.py',
                    'tools/split_native_translation_unit.py')
    pins = {name: contact.sha((contact.ROOT / name).read_bytes()) for name in sources}
    image = contact.Xbe(contact.NEW_DEFAULT)
    assert contact.sha(image.data) == contact.NEW_PIN and contact.sha(image.read(ENTRY, END - ENTRY)) == BODY_PIN
    code = contact._Code(image, '.text')
    assert code.at(REP).bytes.hex() == 'f3ab' and code.at(RET).bytes.hex() == 'c20400'
    assert code.at(0xd21c5).operands[0].imm == ENTRY
    stock = local.stock_damage_reference()
    with contact.OriginalAudioCpu(image, scratch / 'original-damage-request.elf', 0x27f, 0x1f80,
                                  [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000)]) as cpu:
        cases = [capture(cpu, code, case.name, *standalone(cpu, image, seed, case)) for seed, case in enumerate(CASES)]
        cases.append(capture(cpu, code, 'real_d2180_melee_call', *real_melee_call(cpu, image, code, stock)))
    fixture = scratch / 'd8bb0-fixture.json'
    fixture.write_text(json.dumps(cases))
    owner, production = installed_source(scratch) if args.production else (STANDALONE_OWNER, None)
    driver = scratch / 'compare-d8bb0.cpp'
    driver.write_text(COMPARE.replace('@OWNER@', owner))
    compilers, commands = {}, []
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-Iinclude', '-Isrc', str(driver), '-o', str(binary)]
        subprocess.run(command, cwd=contact.ROOT, check=True)
        compilers[compiler] = subprocess.check_output([binary, fixture], text=True).strip()
        commands.append(command)
        print(compilers[compiler], flush=True)
    assert all(contact.sha((contact.ROOT / name).read_bytes()) == pin for name, pin in pins.items())
    report = dict(passed=True, original_sha256=contact.NEW_PIN, original_range=[ENTRY, END, BODY_PIN],
                  reference_cpu='hardware Linux IA-32', compilers=compilers, commands=commands,
                  source_pins=pins, production=production,
                  cases=[{key: value for key, value in case.items() if key != 'banks'} for case in cases],
                  scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
