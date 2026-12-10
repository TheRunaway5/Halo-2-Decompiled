#!/usr/bin/env python3
"""Compare Live Support's selected marker setup and its first body-weight call."""

import argparse
import json
import os
from pathlib import Path
import re
import struct
import subprocess

import validate_native_live_support_marker_selection_tu15 as caller


marker, prior = caller.marker, caller.prior
contact, impact, engine = caller.contact, caller.impact, caller.engine
report, reference, setup, attribution = caller.report, caller.reference, caller.setup, caller.attribution
HEADER = 'src/physics/runtime/native_tu15_marker_body_setup.hpp'
EFFECT = 'src/gameplay/weapons/native_weapon_effect_dispatch_tu15.cpp'
MOTION = 'src/physics/vehicles/physics_vehicle_motion_generated.cpp'
PHANTOM = 'src/physics/physics_phantom_world_tu15_generated.cpp'
START, LOOP, BYPASS, RETURN = 0xe371c, 0xe37e0, 0xe3856, 0xe37e9
RANDOM, MASS = 0x259b0, 0x1d8e60
RNG = 0x101d440
RANGES = (
    (START, LOOP, '6b9620eed90a9a94f448e471d19d9f67161d4c4c3a530b6fdb09e5a194915fcb'),
    (LOOP, RETURN, '64696177b4065adb646a24afbd2568d95dfaddb214fb41e6c6f8d35780cc84c1'),
    (RANDOM, 0x259eb, '99474863a1815f7bdf3d2f6b97b8a5d56253048745ce41a1b0f524a5722bd6f3'),
    (MASS, 0x1d8eaa, 'f2db6b8206cbd4f2693f6a3d92e70a0652bbb605c752e924fba5636dc83113e2'),
)
CASES = (
    ('cairo_body', 0, 0, None),
    ('lockout_body', 1, 0xffffffff, None),
    ('zero_count_after_selection', 0, 0x80000000, 0),
    ('signed_count_after_selection', 1, 0x12345678, 0xffffffff),
)
BOUND = marker.binding.SETUP_BOUND


def authored_body_rows():
    donor = caller.impulse_body
    raw = Path(donor.POSE_SOURCE).read_bytes()
    provenance = json.loads(Path(donor.POSE_PROVENANCE).read_text())
    assert contact.sha(raw) == provenance['fixture_sha256'] == donor.POSE_PIN
    assert not provenance['instruction_patches'] and not provenance['supplied_dependency_returns']
    case = raw.split(b'\nC node_0 ', 1)[1].split(b'\nC ', 1)[0]
    bank = {}
    for line in case.splitlines():
        atoms = line.split()
        if atoms[0] == b'M':
            start = int(atoms[1], 16)
            bank.update({start + i: value for i, value in enumerate(bytes.fromhex(atoms[2].decode()))})
    def read(address, width):
        return bytes(bank[address + i] for i in range(width))

    def word(address):
        return struct.unpack('<I', read(address, 4))[0]

    datum = next(line.split() for line in case.splitlines() if line.startswith(b'D '))
    table = word(int(datum[1], 16) + 0x70)
    bodies = {}
    for slot in (0, 1, 8):
        body = word(table + slot * 0x60 + 0x40)
        motion = word(body + 0x3c)
        bodies[slot] = (body, motion, read(motion + 0x2c, 4), read(motion + 0x70, 12))
    return bodies


def observe_step(cpu, code, regs, sites, reads, stores):
    pc = regs.rip
    if pc not in (0xe374b, 0xe3760):
        return marker.trace_step(cpu, code, regs, sites, reads, stores)
    operation = code.at(pc)
    assert operation.mnemonic == 'fstp' and operation.operands[0].size == 4
    address = regs.rsp + operation.operands[0].mem.disp
    previous = cpu.read(address, 4).hex()
    sites.append(pc)
    regs = impact.step(cpu, regs, code)
    stores.append([pc, address, previous, cpu.read(address, 4).hex()])
    return regs


def capture(cpu, code, case, inputs, payloads, grouping, position, bodies):
    name, sample, seed, count_override = case
    sample_frame = caller.capture_sample_caller(cpu, code, caller.E3440_CASES[sample],
                                               inputs, payloads, grouping, position)
    assert sample_frame['exit'] == START
    for _, address, _, data in sample_frame['stores']:
        cpu.write(address, bytes.fromhex(data))
    regs = cpu.registers()
    component = inputs[0]
    selected = sample_frame['expected']
    assert regs.rip == START and regs.rdi == component and regs.rbp == selected
    for slot in (0, selected):
        _, _, inverse_mass, center = bodies[slot]
        body = prior.BODIES + slot * 0x100
        motion = caller.impulse_body.MOTION + slot * 0x200
        cpu.write(prior.ENTRIES + slot * 0x60 + 0x40, impact.words(body))
        cpu.write(body + 0x3c, impact.words(motion))
        cpu.write(motion + 0x2c, inverse_mass)
        cpu.write(motion + 0x70, center)
    cpu.write(0x4f3cd8, impact.words(RNG))
    cpu.write(RNG, impact.words(seed))
    if count_override is not None:
        cpu.write(component + 0x74, impact.words(count_override))

    before = contact.frame(cpu, regs)
    sites, reads, stores, edges = [], [], [], []
    boundary = BYPASS if count_override is not None else LOOP
    while regs.rip != boundary:
        pc = regs.rip
        assert any(start <= pc < end for start, end, _ in RANGES) and len(sites) < 150, (name, hex(pc))
        if pc == RANDOM:
            edges.append([pc, contact.word(cpu, regs.rsp), regs.rcx])
            assert regs.rcx == RNG
        regs = observe_step(cpu, code, regs, sites, reads, stores)
    assert edges == [[RANDOM, 0xe374b, RNG], [RANDOM, 0xe3760, RNG]]
    post_seed = ((seed * 1664525 + 1013904223) * 1664525 + 1013904223) & 0xffffffff
    assert contact.word(cpu, RNG) == post_seed
    assert cpu.read(before['gp'][4] + 0x44, 12) == bodies[selected][3]
    prepared = dict(name=name + '/setup', before=before, after=contact.frame(cpu, regs), exit=boundary,
                    query=False, edges=list(edges), sites=list(sites), reads=list(reads), stores=list(stores),
                    banks=marker.banks_at_return(cpu, reads, stores, restore=True))
    if count_override is not None:
        return (prepared,)

    while regs.rip != RETURN:
        pc = regs.rip
        assert len(sites) < 200 and any(start <= pc < end for start, end, _ in RANGES), (name, hex(pc))
        if pc == MASS:
            assert regs.rax == 0 and regs.rcx == component and contact.word(cpu, regs.rsp) == RETURN
            edges.append([pc, RETURN, regs.rcx])
        regs = observe_step(cpu, code, regs, sites, reads, stores)
    assert edges[-1] == [MASS, RETURN, component]
    queried = dict(name=name + '/query_return', before=before, after=contact.frame(cpu, regs), exit=RETURN,
                   query=True, edges=edges, sites=sites, reads=reads, stores=stores,
                   banks=marker.banks_at_return(cpu, reads, stores, restore=False))
    return prepared, queried


def capture_all(scratch):
    stock, models = report.local.stock_damage_reference(), setup.authored_models()
    donors = report.body_stage.force.ancestor.authored_donors()
    difficulty = report.body_stage.force.authored_difficulty()
    image = attribution.authenticate()['tu15']
    code = contact._Code(image, '.text')
    reference.authenticate(image, code, 'tu15')
    for start, end, expected in RANGES:
        assert contact.sha(image.read(start, end - start)) == expected
    assert [code.at(pc).operands[0].imm for pc in (0xe3746, 0xe375b, 0xe37e4)] == [RANDOM, RANDOM, MASS]
    payloads = {name: marker.authored_cache(name) for name in marker.DONORS}
    grouping, allocation = marker.retained_lockout_grouping(), prior.original_allocation()
    position, bodies = caller.impulse_body.motion_donor()[0x70], authored_body_rows()
    with contact.OriginalAudioCpu(image, scratch / 'original-marker-body.elf', 0x27f, 0x1f80,
                                  marker.full_regions(payloads), source_bank_bytes=0x20000) as cpu:
        inputs = caller.sample_caller_inputs(cpu, image, code, stock, models, donors, difficulty, allocation)
        rows = [row for case in CASES for row in capture(cpu, code, case, inputs, payloads, grouping, position, bodies)]
    return rows, {slot: [body, motion, mass.hex(), center.hex()] for slot, (body, motion, mass, center) in bodies.items()}


def driver_source(support, installed):
    source = Path(EFFECT).read_text()
    scope = source[source.index('using Memory='):source.index('void call(Memory &m,')]
    helpers = [engine.function(source, sig) for sig in (
        'std::uint32_t iterator_flags(IteratorRegisters &a,',
        'void iterator_logic_flags(IteratorRegisters &a,', 'std::uint32_t state_product(')]
    random_wrapper = engine.function(support, 'static void run_259b0(WorldState &s) {')
    assert 'native_weapon_effect_dispatch_tu15_run(s.memory,0x259b0u,abi,s.services,s.observe);' in random_wrapper
    native_rng = '\n'.join((scope, *helpers,
                           '#include "gameplay/weapons/native_weapon_effect_fp_tu15_internal.hpp"',
                           '#include "gameplay/weapons/native_weapon_effect_random_range_tu15_internal.hpp"'))
    glue = r'''
namespace actual_random {
@RANDOM@
}
namespace halo2 {
void native_weapon_effect_dispatch_tu15_run(actual_random::Memory &m, std::uint32_t entry,
    actual_random::Abi &a, const actual_random::Services &s, const actual_random::Observer &o) {
    if (entry != 0x259b0u) throw std::runtime_error("Unreached RNG owner");
    actual_random::effect_random_range(m, a, o, s);
}
}
'''.replace('@RANDOM@', native_rng)
    motion = Path(MOTION).read_text()
    weight = engine.function(motion, 'static void run_1d45a0(MotionState &s) {')
    weight = weight.replace('MotionState &s', 'WorldState &s', 1)
    mapping = Path(PHANTOM).read_text()
    def actual_site(match):
        pc = int(match[1], 16)
        actual = pc + 0x48c0
        assert f'{{0x{pc:x}u,0x{actual:x}u}}' in mapping
        return f's.instruction_literal(0x{actual:x}u);'

    weight = re.sub(r'if\(s\.services\.instruction\)\{s\.services\.instruction\(0x([0-9a-f]+)u\);\}',
                    actual_site, weight)
    selected = engine.source_line(motion, 'std::uint32_t selected(')
    parent = engine.function(support, 'static void run_e3440(WorldState &s) {')
    bound = BOUND
    if installed:
        assert parent.count(BOUND) == 1 and 's.instruction_literal(0xe371cu);' not in parent
        bound = parent[parent.index(BOUND):parent.index('Le37e0: ')]
        assert bound == BOUND
    lines = parent[parent.index('Le37e0: '):].splitlines()
    assert 'dispatch(s,target,0xe37e4u,false);' in lines[2]
    stage = '\n'.join(lines[:3])
    common = prior.prior.caller.reporting
    prefix = common.COMPARE_PREFIX.replace(
        prior.prior.caller.prior.binding.REPORTING_SETUP_HEADER.removeprefix('src/'), HEADER.removeprefix('src/'))
    prefix = '#include <cfloat>\n' + prefix.replace('@OBSERVATIONS@', '').replace(
        '@PROVIDERS@', '\n'.join((glue, random_wrapper, selected, weight)))
    run = r'''
void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target != 0x1d8e60u || site != 0xe37e4u || tail)
        throw std::runtime_error("Unreached body-weight provider");
    run_1d45a0(s);
}
std::uint32_t select_parent(WorldState &s, bool query) {
@BOUND@
    if (!query) return 0xe37e0u;
@STAGE@
    return 0xe37e9u;
Le3856:
    return 0xe3856u;
}
'''.replace('@BOUND@', bound).replace('@STAGE@', stage)
    compare = marker.COMPARE.replace('        if (select_parent(state)',
                                     '        if (select_parent(state, row.at("query").get<bool>())')
    compare = compare.replace('        run_186ad0(state);', '        throw std::logic_error("Unexpected leaf case");')
    output = compare.index('    std::cout << input.at("leaf").size()')
    compare = (compare[:output] + '    std::cout << input.at("parent").size() << '
               '" marker body setup and provider comparisons with quiet replays\\n";\n}\n')
    verifier = common.COMPARE_TAIL.split('void compare(', 1)[0]
    return prefix + run + verifier + compare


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
    paths = (caller.SUPPORT, HEADER, EFFECT, MOTION, PHANTOM, __file__,
             'tools/validate_native_live_support_marker_selection_tu15.py',
             'tools/native_biped_marker_selection_replacements.py',
             'src/gameplay/weapons/native_weapon_effect_fp_tu15_internal.hpp',
             'src/gameplay/weapons/native_weapon_effect_random_range_tu15_internal.hpp',
             caller.impulse_body.POSE_SOURCE, caller.impulse_body.POSE_PROVENANCE)
    pins = {path: contact.sha(Path(path).read_bytes()) for path in paths}
    commands, results, selected = [], {}, None
    if not args.original_only:
        driver = scratch / 'compare-marker-body.cpp'
        if args.production:
            if args.selected_source:
                support = args.selected_source.read_text()
                manifest = json.loads(args.selected_source.with_suffix('.operands.json').read_text())
                assert manifest['canonical_sha256'] == pins[caller.SUPPORT]
                assert manifest['specialized_sha256'] == contact.sha(support.encode())
            else:
                _, support, manifest = caller.selected_source(caller.SUPPORT, scratch)
            assert manifest['native_marker_body_setup_preimage_sha256'] == marker.binding.SETUP_PREPARED
            selected = manifest['specialized_sha256']
        else:
            support = Path(caller.SUPPORT).read_text()
            support = re.sub(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}',
                             r's.instruction_literal(\1);', support)
        driver.write_text(driver_source(support, args.production))
        for compiler in ('g++', 'clang++'):
            command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                       '-Iinclude', '-Isrc', str(driver), '-o', str(scratch / compiler)]
            subprocess.run(command, check=True)
            commands.append(command)
    rows, bodies = capture_all(scratch)
    if not args.original_only:
        fixture = scratch / 'marker-body.json'
        fixture.write_text(json.dumps(dict(leaf=[], parent=rows)))
        for compiler in ('g++', 'clang++'):
            results[compiler] = subprocess.check_output([scratch / compiler, fixture], text=True).strip()
            print(compiler, results[compiler], flush=True)
    assert all(contact.sha(Path(path).read_bytes()) == pin for path, pin in pins.items())
    receipt = dict(passed=True, scratch=str(scratch), source_pins=pins, original_ranges=RANGES,
                   selected_sha256=selected, installed=args.production,
                   authored_bodies=bodies, compiler_results=results, commands=commands,
                   retained_large_artifacts=[],
                   cases=[{key: value for key, value in row.items() if key != 'banks'} for row in rows],
                   limits=['Original 1F5710 and 186AD0 produce the selected slots before the compared setup.',
                           'Two additional cases declare a nonpositive count after a real positive selection.',
                           'Real 259B0 writes the seed twice and produces the two x87 outputs.',
                           'Positive composition reaches the actual first 1D8E60 return at E37E9.',
                           'Later body accumulation, force application and visible campaign delivery remain open.'])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(receipt, indent=2) + '\n')
    print([(row['name'], hex(row['exit']), len(row['stores'])) for row in rows], flush=True)


if __name__ == '__main__':
    main()
