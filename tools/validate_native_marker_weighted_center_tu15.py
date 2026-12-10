#!/usr/bin/env python3
"""Compare the Live Support weighted center and the real normalize boundary."""

import argparse
import json
import os
from pathlib import Path
import re
import struct
import subprocess

from native_sniper_firing_leaf_replacements import NATIVE as firing_owners
import validate_native_marker_body_setup_tu15 as setup


caller, marker, prior = setup.caller, setup.marker, setup.prior
contact, impact, engine = setup.contact, setup.impact, setup.engine
HEADER = 'src/physics/runtime/native_tu15_marker_weighted_center.hpp'
NORMALIZE_HEADER = 'src/gameplay/weapons/native_tu15_projectile_normalize_vector.hpp'
LENGTH_HEADER = 'src/gameplay/weapons/native_tu15_projectile_length_measure.hpp'
NORMALIZE_SOURCE = 'src/campaign/ai/native_campaign_ai_vector_math_tu15.cpp'
START, CENTER, NORMALIZE, RETURN = setup.RETURN, setup.BYPASS, 0x30bd0, 0xe38a7
RANGES = (
    *setup.RANGES[1:2], setup.RANGES[3],
    (START, CENTER, 'dddf99079d0b832a4c5af8b96b043c072aba8b6236a43d015f80fd06c8fd0063'),
    (CENTER, RETURN, 'dd2fed49c5a02d15ad458ae3feed5dd111127b7b75d8fb040bfccc095ab2617f'),
    (NORMALIZE, 0x30c3d, '4f4c2d45c01d134bfeb13a241868b18f6448b804f7af06c285206cd9c3a94db9'),
)
ACCUMULATE = '''    if (halo2::native_tu15_marker_weighted_center::WeightedCenter{s}.accumulate_body()) goto Le37e0;
'''
DIRECTION = '''Le3856:
    halo2::native_tu15_marker_weighted_center::WeightedCenter{s}.normalize_displacement(
        [](auto &v) { run_30bd0(v); });
'''


def recorded_bodies():
    donor = caller.impulse_body
    original = setup.authored_body_rows()
    raw = Path(donor.POSE_SOURCE).read_bytes()
    assert contact.sha(raw) == donor.POSE_PIN
    case = raw.split(b'\nC node_0 ', 1)[1].split(b'\nC ', 1)[0]
    bank = {}
    for row in case.splitlines():
        atoms = row.split()
        if atoms[0] == b'M':
            address = int(atoms[1], 16)
            bank.update({address + i: value for i, value in enumerate(bytes.fromhex(atoms[2].decode()))})

    def read(address, size):
        return bytes(bank[address + i] for i in range(size))

    def word(address):
        return struct.unpack('<I', read(address, 4))[0]

    source = next(row.split() for row in case.splitlines() if row.startswith(b'D '))
    table = word(int(source[1], 16) + 0x70)
    bodies = {}
    for slot in range(10):
        body = word(table + slot * 0x60 + 0x40)
        motion = word(body + 0x3c)
        bodies[slot] = body, motion, read(motion + 0x2c, 4), read(motion + 0x70, 12)
    assert all(bodies[slot] == data for slot, data in original.items())
    return bodies


def observe_step(cpu, code, regs, sites, reads, stores):
    if regs.rip != 0x30bf1:
        return marker.trace_step(cpu, code, regs, sites, reads, stores)
    operation = code.at(regs.rip)
    assert operation.mnemonic == 'fst' and operation.operands[0].size == 4
    address = regs.rsp + operation.operands[0].mem.disp
    previous = cpu.read(address, 4).hex()
    sites.append(regs.rip)
    regs = impact.step(cpu, regs, code)
    stores.append([0x30bf1, address, previous, cpu.read(address, 4).hex()])
    return regs


def capture(cpu, code, case, inputs, payloads, grouping, position, bodies):
    name, sample, _, override = case
    upstream = setup.capture(cpu, code, case, inputs, payloads, grouping, position, bodies)[-1]
    assert upstream['exit'] == (CENTER if override is not None else START)
    for _, address, _, updated in upstream['stores']:
        cpu.write(address, bytes.fromhex(updated))
    selection = caller.E3440_CASES[sample][3]
    actual_count = len(grouping if selection is None else selection)
    if override is None:
        for slot in range(actual_count):
            _, _, inverse_mass, center = bodies[slot]
            body = prior.BODIES + slot * 0x100
            motion = caller.impulse_body.MOTION + slot * 0x200
            cpu.write(prior.ENTRIES + slot * 0x60 + 0x40, impact.words(body))
            cpu.write(body + 0x3c, impact.words(motion))
            cpu.write(motion + 0x2c, inverse_mass)
            cpu.write(motion + 0x70, center)

    regs = cpu.registers()
    before = contact.frame(cpu, regs)
    assert regs.rip == (CENTER if override is not None else START)
    sites, reads, stores, edges = [], [], [], []
    checkpoints = []
    while regs.rip != RETURN:
        pc = regs.rip
        assert len(sites) < 800 and any(a <= pc < b for a, b, _ in RANGES), (name, hex(pc))
        if pc == setup.MASS:
            assert regs.rcx == inputs[0] and contact.word(cpu, regs.rsp) == START
            edges.append([pc, regs.rax, regs.rcx])
        if pc == CENTER and override is None:
            assert regs.rsi == actual_count and contact.word(cpu, regs.rsp + 0x18) == (
                prior.ENTRIES + actual_count * 0x60 + 0x40)
            assert [edge[1] for edge in edges] == list(range(1, actual_count))
            checkpoints.append(('center', regs.rip, contact.frame(cpu, regs), list(edges), list(sites), list(reads), list(stores),
                                marker.banks_at_return(cpu, reads, stores, restore=True)))
        if pc == NORMALIZE:
            assert contact.word(cpu, regs.rsp) == RETURN and regs.rax == regs.rsp + 0x48
            edges.append([pc, RETURN, regs.rax])
            checkpoints.append(('normalizer_entry', regs.rip, contact.frame(cpu, regs), list(edges), list(sites), list(reads), list(stores),
                                marker.banks_at_return(cpu, reads, stores, restore=True)))
        regs = observe_step(cpu, code, regs, sites, reads, stores)
    assert len(checkpoints) == (1 if override is not None else 2)
    checkpoints.append(('normalizer_return', regs.rip, contact.frame(cpu, regs), edges, sites, reads, stores,
                        marker.banks_at_return(cpu, reads, stores, restore=False)))
    return [dict(name=f'{name}/{stage}', stage=stage, bypass=override is not None,
                 before=before, after=frame, exit=exit_pc,
                 edges=providers, sites=ins, reads=loads, stores=writes, banks=banks)
            for stage, exit_pc, frame, providers, ins, loads, writes, banks in checkpoints]


def capture_all(scratch):
    stock, models = setup.report.local.stock_damage_reference(), setup.setup.authored_models()
    donors = setup.report.body_stage.force.ancestor.authored_donors()
    difficulty = setup.report.body_stage.force.authored_difficulty()
    image = setup.attribution.authenticate()['tu15']
    code = contact._Code(image, '.text')
    setup.reference.authenticate(image, code, 'tu15')
    for start, end, expected in RANGES:
        assert contact.sha(image.read(start, end - start)) == expected
    assert code.at(0xe38a2).operands[0].imm == NORMALIZE
    payloads = {name: marker.authored_cache(name) for name in marker.DONORS}
    grouping, allocation = marker.retained_lockout_grouping(), prior.original_allocation()
    position, bodies = caller.impulse_body.motion_donor()[0x70], recorded_bodies()
    with contact.OriginalAudioCpu(image, scratch / 'original-marker-weighted-center.elf', 0x27f, 0x1f80,
                                  marker.full_regions(payloads), source_bank_bytes=0x20000) as cpu:
        inputs = caller.sample_caller_inputs(cpu, image, code, stock, models, donors, difficulty, allocation)
        rows = [row for case in setup.CASES for row in capture(cpu, code, case, inputs, payloads, grouping, position, bodies)]
    return rows, {slot: [body, motion, mass.hex(), center.hex()] for slot, (body, motion, mass, center) in bodies.items()}


def driver_source(support, installed):
    code = setup.driver_source(support, installed)
    parent = engine.function(support, 'static void run_e3440(WorldState &s) {')
    loop_start = parent.index('Le37e0: ')
    loop = '\n'.join(parent[loop_start:].splitlines()[:3]).removeprefix('Le37e0: ')
    assert 'dispatch(s,target,0xe37e4u,false);' in loop
    accumulate, direction = ACCUMULATE, DIRECTION
    if installed:
        assert parent.count(ACCUMULATE) == parent.count(DIRECTION) == 1
        start = parent.index(ACCUMULATE)
        end = parent.index('s.instruction_literal(0xe38a7u);', start)
        assert parent[start:end] == ACCUMULATE + DIRECTION
        accumulate = parent[start:start + len(ACCUMULATE)]
        direction = parent[start + len(ACCUMULATE):end]
    owner = engine.function(support, 'static void run_30bd0(WorldState &s) {')
    normalize = firing_owners['30bd0']
    if installed:
        assert owner == f'static void run_30bd0(WorldState &s) {{\n{normalize}\n}}'
    else:
        assert 'native_tu15_normalize_vector_try(s,NativeTu15NormalizeProfile::Tu15Literal)' in owner
    expected = engine.function(code, 'std::uint32_t select_parent(WorldState &s, bool query) {')
    native = r'''
bool advance_normalizer{};
void run_30bd0(WorldState &s) {
    if (!advance_normalizer) return;
@NORMALIZE@
}

std::uint32_t select_parent(WorldState &s, const json &row) {
    if (row.at("bypass").get<bool>()) goto BeforeCenter;
    goto FirstMassReturned;
Le37e0:
@LOOP@
FirstMassReturned:
@ACCUMULATE@
BeforeCenter:
    if (row.at("stage") == "center") return 0xe3856u;
    advance_normalizer = row.at("stage") == "normalizer_return";
@DIRECTION@
    return advance_normalizer ? 0xe38a7u : 0x30bd0u;
}
'''.replace('@NORMALIZE@', normalize).replace('@LOOP@', loop).replace('@ACCUMULATE@', accumulate)
    native = native.replace('@DIRECTION@', direction.removeprefix('Le3856:\n'))
    pointer = '''    std::map<std::uint32_t, std::vector<std::byte>> banks;'''
    assert code.count(pointer) == 1
    code = code.replace(pointer, pointer + r'''

    std::optional<std::span<const std::byte>> try_read_view(
        std::uint32_t address, std::size_t bytes) const noexcept override {
        for (const auto &[base, bank] : banks) {
            if (address < base) continue;
            const auto offset = std::size_t(address - base);
            if (offset <= bank.size() && bytes <= bank.size() - offset)
                return std::span<const std::byte>{bank}.subspan(offset, bytes);
        }
        return std::nullopt;
    }

    std::optional<std::span<const std::byte>> try_write_extent(
        std::uint32_t address, std::size_t bytes) const noexcept override {
        return try_read_view(address, bytes);
    }
''', 1)
    callback = r'''
    NativeTu15NormalizeStats stats{};
    if (row.at("stage") == "normalizer_return") {
        services.normalize_vector_30bd0_guarded = [](auto &bank, auto vector, auto stack, const auto &observer,
                                                        auto constants) -> std::optional<NativeTu15NormalizeOutcome> {
            const auto result = native_tu15_normalize_vector_30bd0_resident(bank, vector, observer, constants);
            w(bank, {}, 0x30bf1u, stack - 4u, 4, result.magnitude_bits);
            return result;
        };
        services.normalize_vector_30bd0_stats = &stats;
    }
'''
    code = code.replace('    WorldState state{memory, observe, services,', callback + '    WorldState state{memory, observe, services,', 1)
    code = code.replace('    check_frame(state.save(),', '''    if (row.at("stage") == "normalizer_return" &&
        (stats.attempts != 1 || stats.admitted != unsigned(!diagnostic)))
        throw std::runtime_error("Expected the selected diagnostic or resident normalize owner");
    check_frame(state.save(),''', 1)
    code = code.replace('select_parent(state, row.at("query").get<bool>())', 'select_parent(state, row)')
    code = code.replace('marker body setup and provider comparisons with quiet replays',
                        'marker weight and normalization comparisons in diagnostic and quiet modes')
    includes = ''.join(f'#include "{path.removeprefix("src/")}"\n' for path in (HEADER, NORMALIZE_HEADER))
    return includes + code.replace(expected, native, 1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--original-only', action='store_true')
    mode.add_argument('--production', action='store_true')
    parser.add_argument('--selected-source', type=Path)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    assert not args.selected_source or (args.production and args.selected_source.resolve().is_relative_to(scratch))
    paths = (HEADER, caller.SUPPORT, setup.HEADER, setup.MOTION, setup.PHANTOM, setup.EFFECT,
             NORMALIZE_HEADER, LENGTH_HEADER, NORMALIZE_SOURCE, __file__, 'tools/validate_native_marker_body_setup_tu15.py',
             'tools/native_sniper_firing_leaf_replacements.py',
             'tools/native_biped_marker_selection_replacements.py',
             caller.impulse_body.POSE_SOURCE, caller.impulse_body.POSE_PROVENANCE)
    pins = {name: contact.sha(Path(name).read_bytes()) for name in paths}
    commands, results, selected = [], {}, None
    if not args.original_only:
        driver = scratch / 'compare-marker-weighted-center.cpp'
        if args.production:
            if args.selected_source:
                support = args.selected_source.read_text()
                manifest = json.loads(args.selected_source.with_suffix('.operands.json').read_text())
                assert manifest['canonical_sha256'] == pins[caller.SUPPORT]
                assert manifest['specialized_sha256'] == contact.sha(support.encode())
            else:
                _, support, manifest = caller.selected_source(caller.SUPPORT, scratch)
            assert 'e37e9' in manifest['native_partial_frame_owners']
            assert tuple(manifest['native_marker_weighted_center_preimage_sha256']) == marker.binding.WEIGHT_PREPARED
            selected = manifest['specialized_sha256']
        else:
            support = Path(caller.SUPPORT).read_text()
            support = re.sub(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}',
                             r's.instruction_literal(\1);', support)
        driver.write_text(driver_source(support, args.production))
        for compiler in ('g++', 'clang++'):
            command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                       '-Iinclude', '-Isrc', str(driver), NORMALIZE_SOURCE, '-o', str(scratch / compiler)]
            subprocess.run(command, check=True)
            commands.append(command)
    rows, bodies = capture_all(scratch)
    if not args.original_only:
        fixture = scratch / 'marker-weighted-center.json'
        fixture.write_text(json.dumps(dict(leaf=[], parent=rows)))
        for compiler in ('g++', 'clang++'):
            results[compiler] = subprocess.check_output([scratch / compiler, fixture], text=True).strip()
            print(compiler, results[compiler], flush=True)
    assert all(contact.sha(Path(name).read_bytes()) == pin for name, pin in pins.items())
    receipt = dict(passed=True, scratch=str(scratch), source_pins=pins, original_ranges=RANGES,
                   selected_sha256=selected, installed=args.production, authored_bodies=bodies,
                   compiler_results=results, commands=commands, retained_large_artifacts=[],
                   cases=[{key: value for key, value in row.items() if key != 'banks'} for row in rows],
                   limits=['Each original staged row begins at the already qualified E371C body setup continuation.',
                           'Cairo and Lockout use the retained actual Havok motion centers and inverse masses.',
                           'Diagnostic snapshots compare the selected native normalization owner through its complete return.',
                           'Quiet returns exercise the guarded resident kernel from that same selected owner.',
                           'Force synthesis, application and live campaign delivery follow the compared return.'])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(receipt, indent=2) + '\n')
    print([(row['name'], hex(row['exit']), len(row['stores'])) for row in rows], flush=True)


if __name__ == '__main__':
    main()
