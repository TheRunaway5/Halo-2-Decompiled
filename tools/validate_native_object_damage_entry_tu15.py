#!/usr/bin/env python3
"""Compare the live Support DA0D0 entry through its first two real providers."""

import argparse
from dataclasses import dataclass
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

from generate_physics_live_support_tu15 import complete_body
from native_frame_misc_replacements import OBJECT_DAMAGE_BODY, body, digest, object_damage_setup_bound
import validate_native_damage_attribution_tu15 as attribution
import validate_native_melee_local_damage_tu15 as local


contact, impact = local.contact, local.impact
HEADER = 'src/gameplay/units/native_tu15_object_damage_entry.hpp'
SUPPORT = 'src/physics/physics_live_support_tu15_generated.cpp'
ENTRY, CONTINUE = 0xda0d0, 0xda180
RANGE_PIN = '828c97dfb6e829cacf59ec348e0a596837c8de0aea12cd0c499a7f41d1de0cad'
CANONICAL_PIN = '3c3de69f5d1e044ddb49ce5278ff5979b3fffd368d55f68e5599e7ae1f6af7bb'
EDGES = {0xda119: (0xdc0b0, 0xda11e, 2), 0xda17b: (0xd80a0, CONTINUE, 1)}
CONTINUATION_MARKER = '\n' + object_damage_setup_bound('da180', 'after_model')
ACTIVE = '''static void run_da0d0(WorldState &s) {
    halo2::native_tu15_object_damage_entry::ObjectDamageEntry{s}.start(
        [](auto &v) { dispatch(v, 0xdc0b0u, 0xda119u, false); },
        [](auto &v) { run_d80a0(v); });
'''


@dataclass(frozen=True)
class Case:
    name: str
    flags: int = 1
    parents: int = 0
    absent: bool = False
    resolved_model: bool = False


CASES = (
    Case('actual_melee_damage_call'),
    Case('flag_4_uses_only_target', 4, parents=2),
    Case('flag_0x200_uses_only_target', 0x200, parents=2),
    Case('unflagged_single_target', 0),
    Case('unflagged_target_and_two_ancestors', 0, parents=2),
    Case('unflagged_no_target', 0, absent=True),
    Case('unrelated_flag_keeps_ancestry', 0x100, parents=1),
    Case('real_model_provider_returns_damage_info', 1, resolved_model=True),
)


def prepare(cpu, image, code, stock, seed, case):
    reference = next(row for row in local.CASES if row.no_model_damage)
    sizes, _, _, _ = local.prepare(cpu, image, code, stock, seed, reference)
    registers = impact.run_until(cpu, ENTRY)
    resume, request, target, *regions = struct.unpack('<7I', cpu.read(registers.rsp, 28))
    assert resume == 0xd22fe and target == impact.PARENT_DATUM
    assert regions == [local.NONE, local.NONE, local.NONE, 0]
    assert contact.word(cpu, request) == stock.datum and contact.word(cpu, request + 4) == 1
    if case.flags != 1:
        cpu.write(request + 4, impact.words(case.flags))
    if case.absent:
        target = local.NONE
        cpu.write(registers.rsp + 8, impact.words(target))

    ancestors = [0x992a0020 + i for i in range(case.parents)]
    if ancestors:
        cpu.write(contact.PARENT + 0x14, impact.words(ancestors[0]))
    for index, datum in enumerate(ancestors):
        parent = contact.DYNAMIC + 0x2b000 + index * 0x100
        next_datum = ancestors[index + 1] if index + 1 < len(ancestors) else local.NONE
        cpu.write(impact.OBJECT_ROWS + (datum & 0xffff) * 12 + 8, impact.words(parent))
        cpu.write(parent, bytes(0x14) + impact.words(next_datum))
        sizes[parent] = 0x18

    model_info = 0
    if case.resolved_model:
        definition = contact.DYNAMIC + 0x29000
        model = contact.DYNAMIC + 0x2c000
        model_info = contact.DYNAMIC + 0x2d000
        model_index = 0x119
        model_row = impact.TAGS + model_index * 16 + 8
        cpu.write(definition + 0x38, impact.words(0xca9a0000 + model_index))
        cpu.write(model_row, impact.words(model))
        cpu.write(model + 0x60, impact.words(1, model_info))
        cpu.write(model_info, impact.words(0x50))
        sizes.update({model_row: 4, model + 0x60: 8, model_info: 4})

    expected = ([target] if case.flags & 0x205 else [] if case.absent else [target, *ancestors])
    return registers, sizes, request, expected, model_info


def capture(cpu, image, code, stock, seed, case):
    registers, sizes, request, expected_targets, model_info = prepare(cpu, image, code, stock, seed, case)
    before = contact.frame(cpu, registers)
    initial = {address: cpu.read(address, size) for address, size in sizes.items()}
    sites, stores, reads, edges = [], [], [], []
    amount = None
    while registers.rip != CONTINUE:
        pc = registers.rip
        assert ENTRY <= pc < CONTINUE and len(sites) < 100, (case.name, hex(pc))
        sites.append(pc)
        op = code.at(pc)
        reads.extend([pc, at, size, cpu.read(at, size).hex()] for at, size in attribution.read_operands(op, registers))
        pending = [(address, size, cpu.read(address, size).hex()) for address, size in contact.destinations(op, registers)]
        registers = impact.step(cpu, registers, code)
        stores.extend([pc, address, old, cpu.read(address, size).hex()] for address, size, old in pending)
        if pc not in EDGES:
            continue
        provider, resume, count = EDGES[pc]
        args = cpu.read(registers.rsp, count * 4)
        assert registers.rip == provider and struct.unpack_from('<I', args)[0] == resume
        edge = dict(site=pc, provider=provider, args=args.hex(), before=contact.frame(cpu, registers),
                    request=cpu.read(request, 0x88).hex())
        edges.append(edge)
        if provider == 0xdc0b0:
            assert args[4:] == impact.words(registers.rsp + 0x18)
            assert registers.rax == request and registers.rcx == contact.DYNAMIC + 0x28010
            assert cpu.read(registers.rsp + 0x18, 1) == bytes(1)
        else:
            assert registers.rcx == (expected_targets[0] if expected_targets else local.NONE)
            assert contact.word(cpu, registers.rsp + 0x2c) == len(expected_targets)
            assert cpu.read(registers.rsp + 0x28, 4).hex() == cpu.read(registers.rsp + 0x68, 4).hex() == amount
            if expected_targets:
                assert cpu.read(registers.rsp + 0x70, len(expected_targets) * 4) == impact.words(*expected_targets)
        starts = {address: cpu.read(address, size) for address, size in sizes.items()}
        registers = impact.run_until(cpu, resume)
        edge['returned'] = contact.frame(cpu, registers)
        edge['memory_after'] = [[address, raw.hex()] for address, size in sizes.items()
                                if (raw := cpu.read(address, size)) != starts[address]]
        if provider == 0xdc0b0:
            amount = edge['returned']['xmm'][:8]
        else:
            assert registers.rax == model_info
    assert len(edges) == 2
    return dict(name=case.name, before=before, after=contact.frame(cpu, registers), request=request,
                sites=sites, stores=stores, reads=reads, edges=edges, exit=registers.rip,
                target_ancestry=expected_targets, original_amount=amount, original_model_info=model_info,
                banks=[[address, raw.hex(), cpu.read(address, len(raw)).hex()] for address, raw in initial.items()])


COMPARE = (local.COMPARE
           .replace('gameplay/units/native_tu15_melee_local_damage.hpp', HEADER.removeprefix('src/'))
           .replace('void run_10c420(WorldState &s) { s.required(0xd22dcu, 0x10c420u, false); }\n'
                    'void run_186ed0(WorldState &s) { s.required(0xd2315u, 0x186ed0u, false); }',
                    'void run_d80a0(WorldState &s) { s.required(0xda17bu, 0xd80a0u, false); }')
           .replace('run_d2180(state);', 'run_da0d0(state);')
           .replace('std::uint32_t outcome = 0xd1f60u;', 'std::uint32_t outcome = 0xda180u;')
           .replace('    std::map<std::uint32_t, std::vector<std::byte>> banks;', '''
    std::map<std::uint32_t, std::vector<std::byte>> banks;
    std::vector<std::uint32_t> observed_reads;
    std::uint32_t pc{};
    mutable json reads = json::array();''')
           .replace('std::ranges::copy(std::span(banks.at(base)).subspan(address - base, bytes.size()), bytes.begin());', '''
        std::ranges::copy(std::span(banks.at(base)).subspan(address - base, bytes.size()), bytes.begin());
        if (std::ranges::find(observed_reads, pc) != observed_reads.end())
            reads.push_back(json::array({pc, address, bytes.size(), hex(bytes)}));''')
           .replace('    auto stores = json::array(), sites = json::array();', '''
    auto stores = json::array(), sites = json::array();
    for (const auto &read : fixture.at("reads")) memory.observed_reads.push_back(read[0]);''')
           .replace('services.instruction = [&](auto pc) { sites.push_back(pc); };',
                    'services.instruction = [&](auto pc) { memory.pc = pc; sites.push_back(pc); };')
           .replace('        check_frame(child, edge.at("before"), 0xed5u);', '''
        // DA0FE's multi-bit SHL leaves AF/OF undefined. The original DC0B0
        // executes MOVSS then SUB ESP,8 before any flags consumer.
        const auto flag_mask = call.target == 0xdc0b0u ? (0xed5u & ~0x810u) : 0xed5u;
        check_frame(child, edge.at("before"), flag_mask);''')
           .replace('    compare_trace(stores, fixture.at("stores"), "D2180 ordered store trace");', '''
    compare_trace(stores, fixture.at("stores"), "DA0D0 stores");
    compare_trace(memory.reads, fixture.at("reads"), "DA0D0 reads");''')
           .replace('D2180 instruction trace', 'DA0D0 instructions')
           .replace('physical D2180 cases', 'physical DA0D0 entry cases'))


def authenticate(image, code):
    assert contact.sha(image.data) == contact.NEW_PIN
    assert contact.sha(image.read(ENTRY, CONTINUE - ENTRY)) == RANGE_PIN
    original = complete_body(code, ENTRY)
    assert len(original.code) == 532 and sum(ENTRY <= pc < CONTINUE for pc in original.code) == 50
    for pc in original.code:
        if pc >= CONTINUE and code.at(pc).mnemonic.startswith('j'):
            operands = code.at(pc).operands
            assert not operands or operands[0].type != 2 or not ENTRY <= operands[0].imm < CONTINUE
    for pc, (provider, resume, _) in EDGES.items():
        op = code.at(pc)
        assert op.mnemonic == 'call' and op.operands[0].imm == provider and pc + op.size == resume
    assert code.at(0xd22f9).operands[0].imm == ENTRY
    assert code.at(0xda0fe).bytes.hex() == 'c1e004'
    assert code.at(0xdc0b0).mnemonic == 'movss' and code.at(0xdc0b5).bytes.hex() == '83ec08'


def installed_source(scratch, specializer):
    output = scratch / Path(SUPPORT).name
    bootstrap = ('import sys; from pathlib import Path; copy = sys.argv.pop(1); real = sys.argv.pop(1); '
                 'sys.path.insert(0, str(Path(real).parent)); '
                 'exec(compile(Path(copy).read_bytes(), real, "exec"), {"__name__": "__main__", "__file__": real})')
    command = [sys.executable, '-B', '-c', bootstrap, str(specializer), impact.SPECIALIZER,
               '--source', SUPPORT, '--output', str(output)]
    subprocess.run(command, cwd=contact.ROOT, check=True, stdout=subprocess.DEVNULL)
    canonical = OBJECT_DAMAGE_BODY.search((contact.ROOT / SUPPORT).read_text())
    assert canonical and digest(canonical) == CANONICAL_PIN
    text = output.read_text()
    receipt = json.loads(output.with_suffix('.operands.json').read_text())
    assert 'da0d0' in receipt['native_spatial_owners']
    assert text.count('case 0xda0d0u:run_da0d0(s);break;') == 1
    owner = OBJECT_DAMAGE_BODY.search(text)[0]
    assert owner.count(CONTINUATION_MARKER) == 1
    seam = owner.index(CONTINUATION_MARKER)
    assert owner[:seam].rstrip() == ACTIVE.rstrip()
    retained = owner[seam:]
    assert 'DamageEpilogue{s,' in retained
    retained_hash = contact.sha(retained.encode())
    assert receipt['native_object_damage_entry_continuation_sha256'] == retained_hash
    specialized = contact.sha(output.read_bytes())
    assert specialized == receipt['specialized_sha256']
    from split_native_translation_unit import split
    manifest = split(output, scratch / 'support-parts', 32)
    partition = next(row for row in manifest['entries'] if row['entry'] == 'run_da0d0')
    assert manifest['source_sha256'] == specialized
    return owner[:seam] + '\n}', dict(
        specialized_sha256=specialized, installed_owner_sha256=contact.sha(owner.encode()),
        retained_continuation=CONTINUE, retained_continuation_sha256=retained_hash,
        neighboring_support_owners={name: contact.sha(body(text, name)[0].encode()) for name in ('b8050', 'd8bb0')},
        partition=partition, command=command)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = (HEADER, 'tools/validate_native_object_damage_entry_tu15.py',
               'tools/validate_native_damage_attribution_tu15.py', *local.SOURCE_PINS)
    if args.production:
        sources += (SUPPORT, 'tools/native_frame_misc_replacements.py', 'tools/native_live_object_damage_tail_replacements.py',
                    'tools/split_native_translation_unit.py')
        specializer = scratch / 'specializer.py'
        specializer.write_bytes((contact.ROOT / impact.SPECIALIZER).read_bytes())
    pins = {name: contact.sha((contact.ROOT / name).read_bytes()) for name in sources}
    image = contact.Xbe(contact.NEW_DEFAULT)
    code = contact._Code(image, '.text')
    authenticate(image, code)
    stock = local.stock_damage_reference()
    with contact.OriginalAudioCpu(image, scratch / 'original-object-damage.elf', 0x27f, 0x1f80,
                                  [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000)]) as cpu:
        cases = [capture(cpu, image, code, stock, seed, case) for seed, case in enumerate(CASES)]
    fixture = scratch / 'da0d0-entry.json'
    fixture.write_text(json.dumps(cases))
    owner, production = installed_source(scratch, specializer) if args.production else (ACTIVE + '}', None)
    driver = scratch / 'compare-da0d0-entry.cpp'
    driver.write_text(COMPARE.replace('@OWNER@', owner))
    commands, compilers = [], {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-Iinclude', '-Isrc', str(driver), '-o', str(binary)]
        subprocess.run(command, cwd=contact.ROOT, check=True)
        compilers[compiler] = subprocess.check_output([binary, fixture], text=True).strip()
        commands.append(command)
        print(compilers[compiler], flush=True)
    assert all(contact.sha((contact.ROOT / name).read_bytes()) == pin for name, pin in pins.items())
    if production:
        pins[impact.SPECIALIZER] = contact.sha(specializer.read_bytes())
        production['specializer_matches_workspace'] = pins[impact.SPECIALIZER] == contact.sha(
            (contact.ROOT / impact.SPECIALIZER).read_bytes())
    report = dict(passed=True, original_sha256=contact.NEW_PIN, original_range=[ENTRY, CONTINUE, RANGE_PIN],
                  reference_cpu='hardware Linux IA-32', source_pins=pins, compilers=compilers, commands=commands,
                  original_case_count=len(cases), ordered_stores=sum(len(case['stores']) for case in cases),
                  ordered_reads=sum(len(case['reads']) for case in cases),
                  genuine_provider_returns=sum(len(case['edges']) for case in cases),
                  undefined_flags_at_amount_provider_entry={'mask': 0x810, 'defined_before_use_at': 0xdc0b5},
                  production=production, scratch=str(scratch), retained_large_artifacts=[],
                  rows=[{key: value for key, value in case.items() if key != 'banks'} for case in cases])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
