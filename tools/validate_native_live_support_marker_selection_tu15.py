#!/usr/bin/env python3
"""Compare both Live Support callers of the TU1.5 Havok marker selector."""

import argparse
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

from native_model_marker_lookup_replacements import digest, function
import validate_native_biped_impulse_body_tu15 as impulse_body
import validate_native_biped_marker_selection_tu15 as marker


prior = marker.prior
contact, impact, engine = marker.contact, marker.impact, marker.engine
report, reference, setup, attribution = marker.report, marker.reference, marker.setup, marker.attribution
SUPPORT = 'src/physics/physics_live_support_tu15_generated.cpp'
DEATH = prior.prior.prior.binding.UNIT
CALLER, SAMPLE, SAMPLE_RETURN, RESUME = 0xe36ae, 0x1f5710, 0xe36f9, 0xe370d
CHOSEN, NO_SELECTION, NO_COMPONENT = 0xe371c, 0xe3b07, 0xe3b5d
CLOCK, STACK = 0x101d400, 0x101ca00
ORIGINAL_BODY = '61da8655b8922ef524fcc8e7e140b79d9804251f94f7c423289bdf04b37583b0'
SPECIALIZED_BODY = 'f50341479e58e8ce19cd32b0033f256bc33d84febd3178f4db3e62e43a7580d8'
INCLUDE = '#include "' + marker.HEADER.removeprefix('src/') + '"\n'
NATIVE_OWNER = '''static void run_186ad0(WorldState &s) {
    halo2::native_tu15_biped_marker_selection::MarkerSelection{s}.select();
}'''
RANGES = (*marker.RANGES,
          (CALLER, CHOSEN, 'd77bba0b4ad7500c7534ccbe6fd28d21cf7e7077cdc6f7348689b6dbcd890a4b'),
          (SAMPLE, 0x1f5773, '5ab21e629d3ca90a8ddf75f45934818647da0bcc6381a4917865d017702ab9f8'))
E3440_CASES = (
    ('fresh_cairo_node', 'cairo', 18, ((0,), (1,), (2,), (3,)), 1, 268, True),
    ('fresh_lockout_node', 'lockout', 17, None, 8, 268, True),
    ('fresh_missing_slot', 'cairo', 18, ((), ()), -1, 268, True),
    ('missing_sample', 'cairo', 18, ((1,),), None, 0xffffffff, True),
    ('expired_sample', 'cairo', 18, ((1,),), None, 0, True),
    ('component_flag_clear', 'cairo', 18, ((1,),), None, 268, False),
    ('absent_component', 'cairo', 18, ((1,),), None, 268, None),
)


def sample_caller_inputs(cpu, image, code, stock, models, donors, difficulty, allocation):
    prior.prior.caller.prior.capture(cpu, image, code, stock, 'tu15', 0, 'marker_sample_setup',
                                   None, models, donors, difficulty)
    child = impact.run_until(cpu, prior.prior.prior.CHILD)
    component, _, _ = prior.declare_inputs(cpu, child, 'tu15', 'declared_active_first', allocation)
    rows = contact.word(cpu, contact.word(cpu, 0x4ecbd0) + 0x44)
    receiver = contact.word(cpu, rows + (setup.VICTIM & 0xffff) * 12 + 8)
    return component, receiver, child


def capture_sample_caller(cpu, code, case, inputs, payloads, lockout, sample_position):
    name, asset, request, groups, expected, timestamp, enabled = case
    groups = lockout if groups is None else groups
    component, receiver, child = inputs
    marker.mount_tags(cpu, payloads[asset], receiver)
    cpu.write(0x51df54, impact.words(CLOCK))
    cpu.write(CLOCK, struct.pack('<HHII', 0, 30, 0, 268))
    cpu.write(receiver + 0xb4, impact.words(0xffffffff if enabled is None else prior.ALLOCATED))
    cpu.write(receiver + 0x44c, impact.words(timestamp, request) + sample_position)
    cpu.write(component + 4, impact.words(1 << 11 if enabled else 0))
    cpu.write(component + 0x74, impact.words(len(groups)))
    for index, members in enumerate(groups):
        item = prior.ENTRIES + index * 0x60
        owner = marker.MEMBERS + index * 0x40
        cpu.write(item + 0x48, impact.words(owner, len(members)))
        if members:
            cpu.write(owner, bytes(members))

    cpu.prepare(CALLER, STACK, {'rbx': receiver, 'rbp': setup.VICTIM, 'rsi': 0x100, 'rdi': child.rdi})
    regs = cpu.registers()
    before = contact.frame(cpu, regs)
    final = NO_COMPONENT if enabled is None else CHOSEN if expected is not None and expected >= 0 else NO_SELECTION
    sites, reads, stores, edges = [], [], [], []
    while regs.rip != final:
        pc = regs.rip
        assert any(start <= pc < end for start, end, _ in RANGES) and len(sites) < 650, (name, hex(pc))
        if pc == SAMPLE:
            assert regs.rcx == receiver + 0x3ec and regs.rsi == STACK + 0x34
            assert contact.word(cpu, regs.rsp) == SAMPLE_RETURN
            assert contact.word(cpu, regs.rsp + 4) == STACK + 0x14
            edges.append([pc, SAMPLE_RETURN, regs.rcx])
        if pc == marker.ENTRY:
            assert regs.rcx == setup.VICTIM and contact.word(cpu, regs.rsp) == RESUME
            assert contact.word(cpu, regs.rsp + 4) == request
            edges.append([pc, RESUME, regs.rcx])
        if pc == 0x1f5741:
            # FISTP stores the rounded tick count. Capstone classifies this
            # memory operand as a read, so observe the actual hardware store.
            operation = code.at(pc)
            assert operation.mnemonic == 'fistp' and operation.operands[0].size == 4
            address = regs.rsp + operation.operands[0].mem.disp
            previous = cpu.read(address, 4).hex()
            sites.append(pc)
            regs = impact.step(cpu, regs, code)
            stores.append([pc, address, previous, cpu.read(address, 4).hex()])
        else:
            regs = marker.trace_step(cpu, code, regs, sites, reads, stores)
    assert [edge[0] for edge in edges] == ([SAMPLE, marker.ENTRY] if expected is not None else
                                          [SAMPLE] if enabled else [])
    assert regs.rsp == STACK - (4 if enabled is not None else 0)
    if expected is not None:
        assert contact.word(cpu, STACK + 0x20) == expected & 0xffffffff
        assert cpu.read(STACK + 0x34, 12) == sample_position
    return dict(name=name, before=before, after=contact.frame(cpu, regs), exit=final, expected=expected,
                marker=request, sample_timestamp=timestamp, edges=edges, sites=sites, reads=reads, stores=stores,
                banks=marker.banks_at_return(cpu, reads, stores, restore=False))


def capture_all(scratch):
    stock, models = report.local.stock_damage_reference(), setup.authored_models()
    donors = report.body_stage.force.ancestor.authored_donors()
    difficulty = report.body_stage.force.authored_difficulty()
    image = attribution.authenticate()['tu15']
    code = contact._Code(image, '.text')
    reference.authenticate(image, code, 'tu15')
    for start, end, pin in RANGES:
        actual = contact.sha(image.read(start, end - start))
        assert actual == pin, (hex(start), hex(end), actual)
    assert [code.at(site).operands[0].imm for site in (0x1cd982, 0xe36f4, 0xe3708)] == [
        marker.ENTRY, SAMPLE, marker.ENTRY]
    payloads = {name: marker.authored_cache(name) for name in marker.DONORS}
    grouping = marker.retained_lockout_grouping()
    allocation = prior.original_allocation()
    position = impulse_body.motion_donor()[0x70]
    with contact.OriginalAudioCpu(image, scratch / 'original-live-support-marker.elf', 0x27f, 0x1f80,
                                  marker.full_regions(payloads), source_bank_bytes=0x20000) as cpu:
        stack = 0x101d000
        cpu.write(stack, impact.words(marker.RETURN, 0xffffffff))
        cpu.prepare(marker.ENTRY, stack, {'rcx': 0x12345678})
        sentinel, _ = marker.observe_leaf(cpu, code, 'none_marker_bypasses_model_reads',
                                         cpu.registers(), marker.RETURN, -1, False)
        captured = [marker.capture(cpu, image, code, stock, case, models, donors, difficulty, allocation,
                                   payloads, grouping) for case in marker.CASES]
        sample_inputs = sample_caller_inputs(cpu, image, code, stock, models, donors, difficulty, allocation)
        sample_cases = [capture_sample_caller(cpu, code, case, sample_inputs, payloads, grouping, position)
                        for case in E3440_CASES]
    leaves, parents = zip(*captured)
    return dict(leaf=[sentinel, *leaves], parent=parents, sample=sample_cases), position.hex()


def selected_source(path, scratch):
    canonical = Path(path).read_text()
    filename = scratch / Path(path).name
    subprocess.run([sys.executable, impact.SPECIALIZER, '--source', path, '--output', str(filename)],
                   check=True, stdout=subprocess.DEVNULL)
    selected = filename.read_text()
    manifest = json.loads(filename.with_suffix('.operands.json').read_text())
    assert manifest['canonical_sha256'] == digest(canonical)
    assert manifest['specialized_sha256'] == digest(selected)
    return canonical, selected, manifest


def driver_source(support, death):
    selector = function(support, 'run_186ad0')
    assert selector == NATIVE_OWNER
    support_state = 'struct LiveState :' + support.split('struct LiveState :', 1)[1].split('\n};', 1)[0] + '\n};'
    source = function(support, 'run_1cd7f0')
    stage = source[source.index('L1cd96f: '):source.index('L1cd9c2: ')]
    assert 'run_186ad0(s);' in stage
    caller = function(support, 'run_e3440').splitlines(keepends=True)
    begin = next(n for n, line in enumerate(caller) if '0xe36aeu' in line)
    end = next(n for n, line in enumerate(caller) if '0xe371cu' in line)
    sample_stage = ''.join(caller[begin:end])
    assert 'dispatch(s,target,0xe36f4u,false);' in sample_stage and 'run_186ad0(s);' in sample_stage
    sample = function(death, 'run_1f5710').replace('WorldState &s', 'LiveState &s', 1)
    sign_extend = engine.function(death, 'std::uint32_t sign_extend(')
    selected = engine.source_line(death, 'std::uint32_t selected(')
    common = prior.prior.caller.reporting
    prefix = common.COMPARE_PREFIX.replace(
        prior.prior.caller.prior.binding.REPORTING_SETUP_HEADER.removeprefix('src/'), marker.HEADER.removeprefix('src/'))
    providers = '\n'.join((sign_extend, selected, sample, selector.replace('WorldState &s', 'LiveState &s', 1)))
    prefix = prefix.replace('@OBSERVATIONS@', support_state).replace('@PROVIDERS@', providers)
    glue = r'''
void dispatch(LiveState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target != 0x1f5710u || site != 0xe36f4u || tail)
        throw std::runtime_error("Unreached marker sample owner");
    run_1f5710(s);
}
'''
    frames = '\n'.join(('std::uint32_t select_parent(LiveState &s) {', stage, '''
    return 0x1cd9c2u;
L1cdb43:
    return 0x1cdb43u;
}
std::uint32_t select_sample(LiveState &s) {
''', sample_stage, '''
    return 0xe371cu;
Le3b07:
    return 0xe3b07u;
Le3b5d:
    return 0xe3b5du;
}
'''))
    verifier = common.COMPARE_TAIL.split('void compare(', 1)[0]
    compare = marker.COMPARE.replace('bool parent, bool diagnostic', 'std::string_view phase, bool diagnostic')
    compare = compare.replace('    WorldState state{', '    LiveState state{')
    compare = compare.replace('    if (parent) {', '''    if (phase == "sample") {
        if (select_sample(state) != row.at("exit")) throw std::runtime_error("Sample continuation differs");
    } else if (phase == "parent") {''')
    compare = compare.replace('{"leaf", "parent"}', '{"leaf", "parent", "sample"}')
    compare = compare.replace('        const bool parent = std::string_view(phase) == "parent";\n', '')
    compare = compare.replace('compare(row, parent,', 'compare(row, phase,')
    compare = compare.replace(' composed Marine selections and matching quiet replays',
                              ' Marine selections, " << input.at("sample").size() << " sample gates and quiet replays')
    return prefix + glue + frames + verifier + compare


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--original-only', action='store_true')
    mode.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    # The driver compiles only the emitted Support caller slices and the
    # DeathCycle sample provider. Other live World and damage C++ bodies
    # are outside these captures and can be developed independently.
    paths = (SUPPORT, DEATH, marker.HEADER, __file__, 'tools/validate_native_biped_marker_selection_tu15.py',
             'tools/native_biped_marker_selection_replacements.py', impulse_body.POSE_SOURCE,
             impulse_body.POSE_PROVENANCE, *(path for path in prior.SOURCES if path.startswith('tests/fixtures/')))
    pins = {path: contact.sha(Path(path).read_bytes()) for path in paths}
    commands, outputs, selected = [], {}, {}
    if not args.original_only:
        canonical, support, manifest = selected_source(SUPPORT, scratch)
        assert digest(function(canonical, 'run_186ad0')) == ORIGINAL_BODY
        leaf = function(support, 'run_186ad0')
        if args.production:
            assert leaf == NATIVE_OWNER and INCLUDE in support
        else:
            assert digest(leaf) == SPECIALIZED_BODY and INCLUDE not in support
            support = INCLUDE + support.replace(leaf, NATIVE_OWNER, 1)
        _, death, death_manifest = selected_source(DEATH, scratch)
        selected = dict(support=digest(support), support_prepared=manifest['specialized_sha256'],
                        death=death_manifest['specialized_sha256'], support_leaf=digest(NATIVE_OWNER))
        driver = scratch / 'compare-live-support-marker.cpp'
        driver.write_text(driver_source(support, death))
        for compiler in ('g++', 'clang++'):
            command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                       '-Iinclude', '-Isrc', str(driver), '-o', str(scratch / compiler)]
            subprocess.run(command, check=True)
            commands.append(command)
    rows, position = capture_all(scratch)
    if not args.original_only:
        fixture = scratch / 'support-marker.json'
        fixture.write_text(json.dumps(rows))
        for compiler in ('g++', 'clang++'):
            outputs[compiler] = subprocess.check_output([scratch / compiler, fixture], text=True).strip()
            print(compiler, outputs[compiler], flush=True)
    drift = [path for path, pin in pins.items() if contact.sha(Path(path).read_bytes()) != pin]
    assert not drift, ('Live Support marker comparison inputs changed while running', drift)
    receipt = dict(passed=True, source_pins=pins, scratch=str(scratch), selected=selected, installed=args.production,
                   ranges=RANGES, compiler_results=outputs, commands=commands, sample_position=position,
                   retained_large_artifacts=[],
                   limits=['The B98B0 capture uses the authentic caller frame with staged marker and component inputs.',
                           'The staged E3440 frame starts immediately after the earlier damage admission and statistics increment.',
                           'Actual 1F5710 samples and the E3708 marker results are compared through the immediate continuation.',
                           'Later E3440 force, effects and live campaign delivery remain open.'],
                   cases={name: [{k: v for k, v in row.items() if k != 'banks'} for row in cases]
                          for name, cases in rows.items()})
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(receipt, indent=2) + '\n')
    print([(row['name'], row['exit'], row['edges']) for row in rows['sample']], flush=True)


if __name__ == '__main__':
    main()
