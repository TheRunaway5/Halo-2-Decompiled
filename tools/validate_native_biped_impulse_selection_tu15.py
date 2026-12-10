#!/usr/bin/env python3
"""Qualify the Marine inactive-wake gate and all-component selection."""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys

import native_biped_impulse_selection_replacements as binding
import validate_native_biped_impulse_component_tu15 as prior


contact, impact, engine = prior.contact, prior.impact, prior.engine
report, reference, setup, attribution = prior.report, prior.reference, prior.setup, prior.attribution
ENTRY, SELECTED, EMPTY = 0x1cd966, 0x1cd9c2, 0x1cdb43
WORLD, ISLAND, ACTIVE, INACTIVE, ISLAND_BODIES = (prior.POOL + offset for offset in
    (0x1a000, 0x1a500, 0x1b000, 0x1b100, 0x1b200))
CASES = ('allocated_empty', 'flagged_empty', 'active_skip', 'inactive_world_null',
         'inactive_unindexed', 'inactive_indexed', 'inactive_indexed_deferred')
WAKE_WORLD = 'src/physics/runtime/native_tu15_wake_world_frame.hpp'
ITEM_NOTICE = 'src/gameplay/objects/native_tu15_item_notice.hpp'
ITEM_SYSTEMS = 'src/gameplay/objects/native_tu15_item_notice_systems.hpp'
WORLD_OWNERS = {'3121c0': 0x315cb0, '312a90': 0x3165d0, '3131c0': 0x316d40, '31ead0': 0x322660}
RANGES = (
    (ENTRY, SELECTED, '1f6cb4f6bedc3e2b3e199f54b531d38bfdcfd3f3e9afa47e0eaad8d175bfb93b'),
    (0x1d9f10, 0x1d9f4a, '3f9b6b20d442a17152da1dd109ddd13dc48c085879cccc98ebd69a4928f217c5'),
    (0x315cb0, 0x315cdb, '896a4db261dabf93176390f7b709991ca25f0e14942edd8d1b6c736dee29c382'),
    (0x3165d0, 0x31667b, '1eb3cc89ead3839c8a27c70e885e5c5afa3b75ecad8e455c708477a74ccdfa7e'),
    (0x316d40, 0x316db6, 'ba258a5e4aed423a6a2b8a63f4c0c08c670f35c0437156590f20bba77f86c766'),
    (0x322660, 0x32273a, '6e69881326acbeb20d27bdeefdb91d9e265e07e189bb29aa801dbab7f733388d'),
)
EXPECTED_EDGES = {
    'allocated_empty': (0x1d9f10,), 'flagged_empty': (0x1d9f10,), 'active_skip': (),
    'inactive_world_null': (0x1d9f10, 0x315cb0, 0x315cb0),
    'inactive_unindexed': (0x1d9f10, 0x315cb0, 0x3165d0, 0x315cb0, 0x3165d0),
    'inactive_indexed': (0x1d9f10, 0x315cb0, 0x3165d0, 0x316d40, 0x322660, 0x315cb0, 0x3165d0),
    'inactive_indexed_deferred': (0x1d9f10, 0x315cb0, 0x3165d0, 0x316d40, 0x322660, 0x315cb0, 0x3165d0),
}


def declared_activation(cpu, component, name):
    if name == 'allocated_empty':
        return {}
    # Exact layout is the admitted no-growth activation cohort previously
    # compared in validate_native_island_activation_tu15.py. The address
    # relocation and Marine/body links are declared inputs to this test.
    fields = {component + 4: 0x20}
    if name.startswith(('inactive_unindexed', 'inactive_indexed')):
        second_body = prior.BODIES + 0x100
        fields.update({WORLD + 8: ACTIVE, WORLD + 0xc: 0, WORLD + 0x10: 8,
                       WORLD + 0x14: INACTIVE, WORLD + 0x18: 1, WORLD + 0x7c: 0,
                       WORLD + 0x108: ISLAND_BODIES + 0x100, WORLD + 0x10c: 0,
                       INACTIVE: ISLAND, ISLAND + 0x24: 0, ISLAND + 0x34: 0x12345678,
                       ISLAND + 0x38: 0xabcdef01, ISLAND + 0x3c: ISLAND_BODIES, ISLAND + 0x40: 2,
                       ISLAND_BODIES: prior.BODIES, ISLAND_BODIES + 4: second_body,
                       prior.BODIES + 8: WORLD, prior.BODIES + 0x44: ISLAND, prior.BODIES + 0x74: 0,
                       second_body + 8: WORLD, second_body + 0x44: ISLAND, second_body + 0x74: 0})
        cpu.write(ISLAND + 0x29, b'\x00')
        cpu.write(ISLAND + 0x30, b'\x01')
        if name == 'inactive_unindexed':
            fields[ISLAND + 0x24] = 0xffffffff
        if name.endswith('deferred'):
            fields.update({WORLD + 0x10c: 1, ISLAND_BODIES + 0x100: prior.BODIES})
            cpu.write(prior.BODIES + 6, b'\x04\x00')
    for address, value in fields.items():
        cpu.write(address, impact.words(value))
    return fields


def capture(cpu, image, code, stock, name, models, donors, difficulty, allocation):
    prior.prior.caller.prior.capture(cpu, image, code, stock, 'tu15', 0, name, None, models, donors, difficulty)
    child = impact.run_until(cpu, prior.prior.prior.CHILD)
    kind = ('allocated_empty' if name.endswith('empty') else
            'declared_active_first' if name == 'active_skip' else 'declared_rows_inactive')
    component, _, attachment = prior.declare_inputs(cpu, child, 'tu15', kind, allocation)
    fields = declared_activation(cpu, component, name)
    regs = impact.run_until(cpu, ENTRY)
    assert regs.rsi == component and (regs.rax & 255) == int(name == 'active_skip')
    before = contact.frame(cpu, regs)
    assert contact.word(cpu, regs.rsp + 0x13c) == 0xffffffff, (name, hex(regs.rsp))
    has_rows = not name.endswith('empty')
    boundary = SELECTED if has_rows else EMPTY
    spans = [(start, end) for start, end, _ in RANGES]
    sites, reads, stores, edges = [], [], [], []
    while regs.rip != boundary:
        pc = regs.rip
        assert len(sites) < 380 and any(start <= pc < end for start, end in spans), (name, hex(pc))
        if pc in EXPECTED_EDGES[name]:
            edges.append([pc, contact.word(cpu, regs.rsp), regs.rcx])
        op = code.at(pc)
        sites.append(pc)
        reads.extend([pc, address, width, cpu.read(address, width).hex()]
                     for address, width in report.read_operands(op, regs))
        pending = [(address, width, cpu.read(address, width).hex())
                   for address, width in contact.destinations(op, regs)]
        regs = impact.step(cpu, regs, code)
        stores.extend([pc, address, old, cpu.read(address, width).hex()] for address, width, old in pending)
    assert tuple(edge[0] for edge in edges) == EXPECTED_EDGES[name], (name, edges)
    assert regs.rsp == before['gp'][4]
    assert contact.word(cpu, regs.rsp + 0x14) == 2 * has_rows
    if has_rows:
        assert cpu.read(regs.rsp + 0x34, 8) == impact.words(0, 1)
    if name.startswith('inactive_indexed'):
        assert contact.word(cpu, ACTIVE) == ISLAND and contact.word(cpu, WORLD + 0xc) == 1
        assert contact.word(cpu, WORLD + 0x18) == 0 and cpu.read(ISLAND + 0x29, 1) == b'\x01'
    extents = [(address, address + width) for _, address, width, _ in reads]
    extents.extend((address, address + len(bytes.fromhex(old))) for _, address, old, _ in stores)
    extents = prior.prior.caller.compact_extents(extents)
    final = {start: cpu.read(start, end - start) for start, end in extents}
    for _, address, old, _ in reversed(stores):
        cpu.write(address, bytes.fromhex(old))
    banks = [[start, cpu.read(start, end - start).hex(), final[start].hex()] for start, end in extents]
    return dict(name=name, before=before, after=contact.frame(cpu, regs), exit=boundary, edges=edges,
                sites=sites, reads=reads, stores=stores, banks=banks, declarations={**attachment, **fields})


def capture_all(scratch):
    stock, models = report.local.stock_damage_reference(), setup.authored_models()
    donors = report.body_stage.force.ancestor.authored_donors()
    difficulty = report.body_stage.force.authored_difficulty()
    image = attribution.authenticate()['tu15']
    code = contact._Code(image, '.text')
    reference.authenticate(image, code, 'tu15')
    for start, end, sha in RANGES:
        assert sha and contact.sha(image.read(start, end - start)) == sha
    allocation = prior.original_allocation()
    regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *setup.REGIONS,
               (0x80513000, 0x2000), (prior.POOL, 0x20000)]
    with contact.OriginalAudioCpu(image, scratch / 'original-biped-selection.elf', 0x27f, 0x1f80,
                                  regions, source_bank_bytes=0x20000) as cpu:
        return [capture(cpu, image, code, stock, name, models, donors, difficulty, allocation) for name in CASES]


def selected_source(candidate, installed, scratch):
    source = scratch / 'death-cycle-canonical.cpp'
    source.write_text(candidate)
    output = scratch / 'death-cycle-selected.cpp'
    command = [sys.executable, impact.SPECIALIZER, '--source', installed if installed else str(source),
               '--output', str(output)]
    subprocess.run(command, check=True, stdout=subprocess.DEVNULL)
    result = output.read_text()
    manifest = json.loads(output.with_suffix('.operands.json').read_text())
    assert manifest['canonical_sha256'] == contact.sha(candidate.encode())
    assert manifest['specialized_sha256'] == contact.sha(result.encode())
    return result, {key: manifest[key] for key in ('canonical_sha256', 'specialized_sha256')}


def driver_source(death, world):
    parent = engine.function(death, 'static void run_1cd7f0(WorldState &s) {')
    start = parent.index(binding.WAKE)
    selection = parent[start:parent.index('L1cd9c2: ')]
    assert binding.SELECT in selection
    notice = engine.function(death, 'static void run_1d9f10(WorldState &s) {')
    assert 'native_item_notice_detail::bridge' in notice
    notice_ref = engine.function(death, 'void native_frame_misc_reference_1d9f10(WorldState &s) {')
    observed = world.split('struct ObservedWorldState :', 1)[1].split('\n};', 1)[0] + '\n};'
    observed = 'struct ObservedWorldState :' + observed
    world_pc = engine.function(world, 'std::uint32_t world_observation_pc(')
    selected = engine.source_line(world, 'std::uint32_t selected(')
    providers = [engine.function(world, f'static void run_{owner}(ObservedWorldState &s) {{')
                 for owner in WORLD_OWNERS]
    assert 'native_tu15_wake_world_frame::Frame' not in providers[0]
    assert all('native_tu15_wake_world_frame::Frame' in body for body in providers[1:])
    redirects = []
    for key, target in WORLD_OWNERS.items():
        redirects.append(f'    if (target == 0x{target:x}u && !tail) {{ run_{key}(s); return; }}')
    stubs = set(re.findall(r'run_([0-9a-f]+)\(s\);', '\n'.join(providers))) - WORLD_OWNERS.keys()
    guards = '\n'.join(f'static void run_{key}(ObservedWorldState &) {{ throw std::runtime_error("Unreached {key}"); }}'
                       for key in sorted(stubs))
    forwards = '\n'.join(f'static void run_{key}(ObservedWorldState &);' for key in WORLD_OWNERS)
    for key, target in WORLD_OWNERS.items():
        providers = [body.replace(f'run_{key}(ObservedWorldState &s) {{',
                                  f'run_{key}(ObservedWorldState &s) {{\n    observe_edge(s, 0x{target:x}u);', 1)
                     for body in providers]
    notice = notice.replace('WorldState &s) {', 'ObservedWorldState &s) {\n    observe_edge(s, 0x1d9f10u);', 1)
    notice_ref = notice_ref.replace('WorldState &s) {', 'ObservedWorldState &s) {', 1)
    prefix = prior.prior.caller.reporting.COMPARE_PREFIX.replace(
        prior.prior.caller.prior.binding.REPORTING_SETUP_HEADER.removeprefix('src/'), binding.HEADER.removeprefix('src/'))
    prefix = '\n'.join(f'#include "{path.removeprefix("src/")}"' for path in (WAKE_WORLD, ITEM_NOTICE)) + '\n' + prefix
    glue = r'''
std::function<void(ObservedWorldState &, std::uint32_t)> observe_edge;
void dispatch(ObservedWorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target == 0x315cb0u && site == 0x1d9f37u && !tail) {
        s.required(site, target, tail);
        return;
    }
''' + '\n'.join(redirects[1:]) + r'''
    throw std::runtime_error("Unexpected wake dependency " + std::to_string(target));
}
'''
    body = r'''
std::uint32_t select_rows(ObservedWorldState &s) {
''' + selection + r'''
    return 0x1cd9c2;
L1cdb43:
    return 0x1cdb43;
}
'''
    guard = 'run_186ad0'
    assert guard in selection
    guards += f'\nstatic void {guard}(ObservedWorldState &) {{ throw std::runtime_error("Explicit attachment marker is outside this comparison"); }}'
    bodies = '\n'.join((selected, world_pc, forwards, guards, glue, *providers, notice_ref, notice, body))
    verifier = prior.prior.caller.reporting.COMPARE_TAIL.split('void compare(', 1)[0]
    return prefix.replace('@OBSERVATIONS@', observed).replace('@PROVIDERS@', bodies) + verifier + COMPARE


COMPARE = r'''
void compare(const json &row, bool diagnostic) {
    Memory memory;
    for (const auto &bank : row.at("banks")) memory.banks.emplace(bank[0], unhex(bank[1]));
    const auto abi = load(row.at("before"));
    FpScope fp(*abi.floating_point);
    constexpr auto image = SourcePhysicsContactImage::TitleUpdate15;
    SourcePhysicsContactRuntimeServices services;
    SourcePhysicsContactRecordObserver observe;
    auto sites = json::array(), stores = json::array(), edges = json::array();
    std::uint32_t cursor{};
    const bool trace_active = false;
    constexpr std::uint32_t service_sites[] = {0x38846eu, 0x21f590u, 0x33b595u};
    if (diagnostic) {
        observe = [&](const auto &store) {
            const auto old = hex(store.before);
            // The store observer reads the old bytes. An original RMW already
            // contributes the physical source read at this instruction.
            if (!memory.reads.empty() && memory.reads.back() ==
                json::array({store.instruction, store.address, store.before.size(), old}))
                memory.reads.erase(memory.reads.size() - 1);
            stores.push_back(json::array({store.instruction, store.address, old, hex(store.written)}));
        };
        services.instruction = [&](auto site) { memory.pc = site; sites.push_back(site); };
        for (const auto &read : row.at("reads")) memory.observed_reads.push_back(read[0]);
    } else {
        services.instruction = [&](auto site) { cursor = site; };
        services.instruction_cursor = {&cursor, &trace_active, &trace_active, service_sites,
            std::this_thread::get_id(), &services.instruction.target_type(), true, false};
    }
    observe_edge = [&](auto &state, auto target) {
        const auto pc = memory.pc;
        memory.pc = 0;
        const auto ret = r(memory, state.gp[4]);
        memory.pc = pc;
        edges.push_back(json::array({target, ret, state.gp[1]}));
    };
    services.required_owner = [&](auto &bank, const auto &call, auto &frame, const auto &observer) {
        if (call.tail || call.instruction != 0x1d9f37u || call.target != 0x315cb0u)
            throw std::runtime_error("Unexpected DeathCycle activation dependency");
        ObservedWorldState body{bank, observer, services, image};
        body.selected_observation_pcs = true;
        body.load(frame);
        run_3121c0(body);
        frame = body.save();
    };
    ObservedWorldState state{memory, observe, services, image};
    state.selected_observation_pcs = true;
    state.load(abi);
    auto &coverage = halo2::native_item_notice_detail::coverage();
    coverage.store(0);
    if (select_rows(state) != row.at("exit")) throw std::runtime_error("Component selection exit differs");
    check_frame(state.save(), row.at("after"), 3797);
    verify_trace(edges, row.at("edges"), "actual wake ABI edges");
    for (const auto &bank : row.at("banks"))
        if (memory.banks.at(bank[0]) != unhex(bank[2])) throw std::runtime_error("Activation final memory differs");
    if (diagnostic) {
        verify_trace(sites, row.at("sites"), "activation instructions");
        verify_trace(stores, row.at("stores"), "activation stores");
        verify_trace(memory.reads, row.at("reads"), "activation reads");
    } else {
        if (cursor != row.at("sites").back()) throw std::runtime_error("Activation cursor differs");
        const std::string name = row.at("name");
        const auto expected = name == "active_skip" ? 0u : name == "allocated_empty" ? 1u : name == "flagged_empty" ? 2u : 4u;
        if (coverage.load() != expected) throw std::runtime_error("Native item notice was not exercised");
    }
    observe_edge = {};
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream stream(argv[1]);
    const auto rows = json::parse(stream);
    for (const auto &row : rows) try { compare(row, true); compare(row, false); }
    catch (const std::exception &error) {
        std::cerr << row.at("name") << ": " << error.what() << '\n';
        return 1;
    }
    std::cout << rows.size() << " diagnostic wake and selection cases with matching native quiet replays\n";
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    parser.add_argument('--original-only', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    release = prior.prior.prior.binding.UNIT
    paths = (release, binding.HEADER, WAKE_WORLD, ITEM_NOTICE, ITEM_SYSTEMS, __file__,
             'tools/native_biped_impulse_selection_replacements.py', *prior.SOURCES)
    pins = {name: contact.sha(Path(name).read_bytes()) for name in paths}
    results, commands = {}, []
    death_pins = world_pins = None
    checked = Path(release).read_text()
    candidate = binding.install(checked)
    assert binding.strip(candidate) == binding.strip(checked)
    if not args.original_only:
        assert (candidate == checked) == args.production
        prior.prior.check_routes(candidate)
        death, death_pins = selected_source(candidate, release if args.production else None, scratch)
        world, world_pins = prior.select_native(prior.prior.WORLD_UNIT, scratch)
        driver = scratch / 'compare-biped-selection.cpp'
        driver.write_text(driver_source(death, world))
        for compiler in ('g++', 'clang++'):
            command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                       '-Iinclude', '-Isrc', str(driver), '-o', str(scratch / compiler)]
            subprocess.run(command, check=True)
            commands.append(command)
    rows = capture_all(scratch)
    if not args.original_only:
        fixture = scratch / 'biped-selection.json'
        fixture.write_text(json.dumps(rows))
        for compiler in ('g++', 'clang++'):
            results[compiler] = subprocess.check_output([scratch / compiler, fixture], text=True).strip()
            print(results[compiler], flush=True)
    assert all(contact.sha(Path(name).read_bytes()) == sha for name, sha in pins.items() if name != prior.prior.prior.WORLD)
    receipt = dict(passed=True, original=True, ranges=RANGES, scratch=str(scratch), retained_large_artifacts=[],
                   source_pins=pins, prior_canonical_sha256=contact.sha(binding.strip(candidate).encode()),
                   candidate_sha256=contact.sha(candidate.encode()), death_source=death_pins, world_source=world_pins,
                   commands=commands, compiler_results=results,
                   limits=['Marine origin and allocated component come from original execution; body/island banks are declared.',
                           'Scoped active arrays have spare capacity, and no custom listeners or destructors are present.',
                           'Positive selection stops at 1CD9C2 before the first downstream body/solver read.',
                           'Different-root mass scaling and explicit attachment marker selection remain open.'],
                   cases=[{key: value for key, value in row.items() if key != 'banks'} for row in rows])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(receipt, indent=2) + '\n')


if __name__ == '__main__':
    main()
