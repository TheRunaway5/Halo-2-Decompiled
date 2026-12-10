#!/usr/bin/env python3
"""Compare paired damage attribution with unchanged original bodies on physical i386."""

import argparse
from dataclasses import dataclass
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

from capstone.x86 import X86_OP_MEM
from fix_damage_delivery_observation_tu15 import QUALIFIED_BASELINES, canonical
from oracle_smg_firing_1_1 import PIN as DISC_PIN
import native_damage_attribution_replacements as binding
import validate_native_melee_local_damage_tu15 as local


contact, impact, action = local.contact, local.impact, local.action
DISC = contact.ROOT / 'assets/multiplayer-map-pack/demos/update/Updates/default.xbe.03'
PROFILE = {
    'disc': (DISC, DISC_PIN, 0xd7cd0, 0xd7d8e, 0x4e78d0, 0x46e8c0,
             'd1b2daad1c0ea6b37594bcf082bb2054ca35540e56cfdcfce51aa1420d3c958c'),
    'tu15': (contact.NEW_DEFAULT, contact.NEW_PIN, 0xd8c20, 0xd8cde, 0x4ecbd0, 0x473980,
             '3435a0f601de5c4893319c12a6db74c53ff2358a7765b818e076fa16b3fecde2'),
}
NONE, RETURN = 0xffffffff, 0x3000000
BASE = 0x1002000
DATUMS = (0xfa110005, 0x44210009, 0x1231000f)
ALIAS = {'eax': 'rax', 'ecx': 'rcx', 'edx': 'rdx', 'ebx': 'rbx',
         'esp': 'rsp', 'ebp': 'rbp', 'esi': 'rsi', 'edi': 'rdi'}
OBSERVER = ('// BEGIN authenticated damage delivery observation addresses\n',
            '// END authenticated damage delivery observation addresses\n')


@dataclass(frozen=True)
class Case:
    name: str
    kinds: tuple[int, ...]
    actor: bool = False
    player: bool = False
    aliased_output: bool = False


CASES = (
    Case('absent_uses_original_default_record', ()),
    Case('nonunit_uses_cached_attribution', (2,), True, True),
    Case('unbound_biped_uses_cached_attribution', (0,)),
    Case('unbound_vehicle_uses_cached_attribution', (1,)),
    Case('unit_player_binding', (1,), player=True),
    Case('unit_actor_binding_without_player', (0,), actor=True),
    Case('unit_actor_and_player', (0,), True, True),
    Case('linked_owner_overrides_attacker_binding', (0, 1), player=True),
    Case('two_links_end_in_unbound_unit', (1, 0, 0)),
    Case('link_ends_in_nonunit', (0, 2), True, True),
    Case('source_type_shift_wraps', (33,), player=True),
    Case('fallback_observes_aliased_preceding_store', (2,), aliased_output=True),
)


def prepare(cpu, image, profile, seed, case):
    _, _, entry, _, object_cell, default_cell, _ = PROFILE[profile]
    rows, bodies = BASE + 0x80, BASE + 0x200
    attribution = bodies + 0xc0 if case.aliased_output else BASE + 0x1000
    stack = action.STACK - 0x200 - (seed % 4) * 4
    current = DATUMS[0] if case.kinds else NONE
    memory = bytearray(0x1040)

    def words(address, *values):
        struct.pack_into('<' + 'I' * len(values), memory, address - BASE, *values)

    words(BASE + 0x44, rows)
    for index, kind in enumerate(case.kinds):
        body = bodies + index * 0x350
        words(rows + 12 * (DATUMS[index] & 0xffff) + 8, body)
        memory[body - BASE + 0xaa] = kind
        struct.pack_into('<H', memory, body - BASE + 0xc2, 0x7771 + index)
        words(body + 0xc4, 0xabc10007 + index, 0xdef10005 + index)
        words(body + 0x12c, 0xf00e0004 + index if case.actor else NONE)
        struct.pack_into('<H', memory, body - BASE + 0x138, 0x440d + index)
        words(body + 0x13c, 0x83100007 + index if case.player else NONE)
        words(body + 0x248, DATUMS[index + 1] if index + 1 < len(case.kinds) else NONE)
    if not case.aliased_output:
        words(attribution, 0x13577ca6, 0x79df1f4b, 0xaf0277ed)
    default_address = struct.unpack('<I', image.read(default_cell, 4))[0]
    initial = {
        BASE: bytes(memory), object_cell: impact.words(BASE),
        default_cell: image.read(default_cell, 4), default_address: image.read(default_address, 12),
        stack - 0x80: bytes((seed + n * 31) & 0xff for n in range(0x80)) + impact.words(RETURN, current, attribution),
    }
    for address, data in initial.items():
        cpu.write(address, data)
    cpu.prepare(entry, stack, dict(rax=0x183800dd, rcx=0x570aa812, rdx=0x3a920867, rbx=0x775d0641,
                                   rbp=0xca7d8f81, rsi=0xa015fe87, rdi=0x8c88d099, eflags=0xa93))
    return cpu.registers(), {address: len(data) for address, data in initial.items()}, attribution, RETURN


def real_melee_call(cpu, image, code, stock):
    sizes, _, _, _ = local.prepare(cpu, image, code, stock, 13, local.CASES[0])
    registers = impact.run_until(cpu, PROFILE['tu15'][2])
    resume, attacker, attribution = struct.unpack('<3I', cpu.read(registers.rsp, 12))
    assert (resume, attacker, attribution) == (0xd21fc, impact.UNIT_DATUM, registers.rsp + 0x24)
    return registers, sizes, attribution, resume


def read_operands(operation, registers):
    if operation.mnemonic in ('pop', 'ret'):
        return [(registers.rsp, 4)]

    def reg(index):
        return getattr(registers, ALIAS[operation.reg_name(index)]) if index else 0

    result = []
    for operand in operation.operands:
        if operand.type == X86_OP_MEM and operand.access & 1 and operation.mnemonic != 'lea':
            mem = operand.mem
            result.append(((reg(mem.base) + reg(mem.index) * mem.scale + mem.disp) & NONE, operand.size))
    return result


def capture(cpu, code, profile, name, registers, sizes, attribution, resume):
    _, _, entry, end, *_ = PROFILE[profile]
    assert registers.rip == entry
    before = contact.frame(cpu, registers)
    initial = {address: cpu.read(address, size) for address, size in sizes.items()}
    reads, stores, sites = [], [], []
    while registers.rip != resume:
        pc = registers.rip
        assert entry <= pc < end and len(sites) < 150, (name, hex(pc))
        op = code.at(pc)
        sites.append(pc)
        reads.extend([pc, at, size, cpu.read(at, size).hex()] for at, size in read_operands(op, registers))
        pending = [(address, size, cpu.read(address, size).hex())
                   for address, size in contact.destinations(op, registers)]
        registers = impact.step(cpu, registers, code)
        stores.extend([pc, address, old, cpu.read(address, size).hex()] for address, size, old in pending)
    after = contact.frame(cpu, registers)
    assert after['gp'][4] == before['gp'][4] + 12
    return dict(name=name, profile=profile, before=before, after=after, sites=sites, stores=stores, reads=reads,
                attribution=cpu.read(attribution, 12).hex(),
                banks=[[address, raw.hex(), cpu.read(address, len(raw)).hex()] for address, raw in initial.items()])


COMPARE = (impact.COMPARE.split('void dispatch(', 1)[0]
           .replace('gameplay/units/native_tu15_melee_impact.hpp', binding.HEADER.removeprefix('src/'))
           .replace('    std::map<std::uint32_t, std::vector<std::byte>> banks;', '''
    std::map<std::uint32_t, std::vector<std::byte>> banks;
    std::vector<std::uint32_t> observed_reads;
    std::uint32_t pc{};
    mutable json reads = json::array();''')
           .replace('std::ranges::copy(std::span(banks.at(base)).subspan(address - base, bytes.size()), bytes.begin());', '''
        std::ranges::copy(std::span(banks.at(base)).subspan(address - base, bytes.size()), bytes.begin());
        if (std::ranges::find(observed_reads, pc) != observed_reads.end())
            reads.push_back(json::array({pc, address, bytes.size(), hex(bytes)}));''')) + r'''
@OBSERVATIONS@
@OWNER@

void verify_trace(const json &actual, const json &expected, const char *label) {
    if (actual == expected) return;
    std::size_t index = 0;
    while (index < actual.size() && index < expected.size() && actual[index] == expected[index]) ++index;
    throw std::runtime_error(std::string(label) + " differs at " + std::to_string(index) +
        " expected " + (index < expected.size() ? expected[index].dump() : "end") +
        " actual " + (index < actual.size() ? actual[index].dump() : "end"));
}

void compare(const json &row, bool selected) {
    Memory memory;
    for (const auto &bank : row.at("banks")) memory.banks.emplace(bank.at(0), unhex(bank.at(1)));
    const bool update = row.at("profile") == "tu15";
    const auto image = update ? SourcePhysicsContactImage::TitleUpdate15 : SourcePhysicsContactImage::MapPack11;
    const auto pc_delta = update && !selected ? 0xf50u : 0u;
    auto stores = json::array(), sites = json::array();
    auto expected_sites = row.at("sites"), expected_stores = row.at("stores"), expected_reads = row.at("reads");
    for (auto &site : expected_sites) site = site.get<std::uint32_t>() - pc_delta;
    for (auto &store : expected_stores) store[0] = store[0].get<std::uint32_t>() - pc_delta;
    for (auto &read : expected_reads) {
        read[0] = read[0].get<std::uint32_t>() - pc_delta;
        memory.observed_reads.push_back(read[0]);
    }
    SourcePhysicsContactRecordObserver observe = [&](const auto &store) {
        stores.push_back(json::array({store.instruction, store.address, hex(store.before), hex(store.written)}));
    };
    SourcePhysicsContactRuntimeServices services;
    services.instruction = [&](auto pc) { memory.pc = pc; sites.push_back(pc); };
    const auto abi = load(row.at("before"));
    FpScope fp(*abi.floating_point);
    ObservedDamageState state{memory, observe, services, image};
    state.selected_observation_pcs = selected;
    state.load(abi);
    run_d7cd0(state);
    check_frame(state.save(), row.at("after"), 0xed5u);
    verify_trace(sites, expected_sites, "damage attribution instructions");
    verify_trace(stores, expected_stores, "damage attribution stores");
    verify_trace(memory.reads, expected_reads, "damage attribution reads");
    for (const auto &bank : row.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(2))) throw std::runtime_error("Damage attribution memory differs");
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream stream(argv[1]);
    const auto rows = json::parse(stream);
    std::size_t stores = 0, reads = 0;
    for (const auto &row : rows) try {
        compare(row, false);
        compare(row, true);
        stores += row.at("stores").size();
        reads += row.at("reads").size();
    } catch (const std::exception &e) {
        std::cerr << row.at("profile") << '/' << row.at("name") << ": " << e.what() << '\n';
        return 1;
    }
    std::cout << rows.size() << " physical attribution cases, " << stores << " writes and " << reads <<
              " reads match in both observer modes\n";
}
'''


def authenticate():
    results, ranges = {}, {}
    for name, (path, pin, entry, end, *_, body_pin) in PROFILE.items():
        image = contact.Xbe(path)
        original = image.read(entry, end - entry)
        assert contact.sha(image.data) == pin and contact.sha(original) == body_pin
        results[name] = image
        ranges[name] = original
    relocated = ranges['disc']
    for old, new in binding.OPERANDS.items():
        if old != PROFILE['disc'][2]:
            assert relocated.count(impact.words(old)) == 1
            relocated = relocated.replace(impact.words(old), impact.words(new))
    assert relocated == ranges['tu15']
    return results


def production_alias(candidate, scratch):
    alias = scratch / Path(binding.UNIT).name
    command = [sys.executable, impact.SPECIALIZER, '--source', binding.UNIT, '--output', str(alias)]
    subprocess.run(command, cwd=contact.ROOT, check=True, stdout=subprocess.DEVNULL)
    specialized = alias.read_text()
    receipt = json.loads(alias.with_suffix('.operands.json').read_text())
    assert receipt['canonical_sha256'] == contact.sha(candidate.encode())
    assert receipt['specialized_sha256'] == contact.sha(specialized.encode())
    assert specialized.count(binding.INCLUDE) == 1
    assert specialized.count('case 0xd7cd0u:run_d7cd0(s);break;') == 1
    owner = binding.owner(specialized)
    assert owner and owner[0].startswith(binding.ROUTE) and owner[0].endswith(binding.REFERENCE_END)
    return specialized, dict(command=command, specialized_sha256=receipt['specialized_sha256'])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = (binding.HEADER, binding.UNIT, 'tools/native_damage_attribution_replacements.py',
               'tools/validate_native_damage_attribution_tu15.py', 'tools/fix_damage_delivery_observation_tu15.py',
               *local.SOURCE_PINS)
    if args.production:
        sources += (impact.SPECIALIZER, 'tools/native_frame_misc_replacements.py')
    pins = {name: contact.sha((contact.ROOT / name).read_bytes()) for name in sources}
    checked = (contact.ROOT / binding.UNIT).read_text()
    candidate = binding.install(checked)
    assert (checked == candidate) == args.production
    assert binding.install(binding.strip(candidate)) == candidate
    canonical_pin = contact.sha(canonical(candidate).encode())
    assert canonical_pin in QUALIFIED_BASELINES
    compared, production = production_alias(candidate, scratch) if args.production else (candidate, None)
    native_owner = binding.owner(compared)[0]
    assert native_owner.startswith(binding.ROUTE)
    observer = compared.split(OBSERVER[0], 1)[1].split(OBSERVER[1], 1)[0]
    images, rows = authenticate(), []
    stock = local.stock_damage_reference()
    for profile, image in images.items():
        code = contact._Code(image, '.text')
        with contact.OriginalAudioCpu(image, scratch / f'original-{profile}.elf', 0x27f, 0x1f80,
                                      [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000)]) as cpu:
            rows.extend(capture(cpu, code, profile, case.name, *prepare(cpu, image, profile, seed, case))
                        for seed, case in enumerate(CASES))
            if profile == 'tu15':
                assert code.at(0xd21f7).operands[0].imm == PROFILE[profile][2]
                rows.append(capture(cpu, code, profile, 'real_d2180_melee_call',
                                    *real_melee_call(cpu, image, code, stock)))
    fixture = scratch / 'attribution.json'
    fixture.write_text(json.dumps(rows))
    driver = scratch / 'compare-attribution.cpp'
    driver.write_text(COMPARE.replace('@OBSERVATIONS@', observer).replace('@OWNER@', native_owner))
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
    report = dict(passed=True, original={name: values[1:] for name, values in PROFILE.items()},
                  reference_cpu='hardware Linux IA-32', source_pins=pins, compilers=compilers, commands=commands,
                  direct_production_source=args.production, native_candidate_sha256=contact.sha(candidate.encode()),
                  native_owner_sha256=contact.sha(native_owner.encode()), canonical_audit_sha256=canonical_pin,
                  production_specialization=production, scratch=str(scratch), retained_large_artifacts=[],
                  rows=[{key: value for key, value in row.items() if key != 'banks'} for row in rows])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
