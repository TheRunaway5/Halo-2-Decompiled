#!/usr/bin/env python3
"""Compare the selected Marine body and its real impulse providers."""

import argparse
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys

import native_biped_impulse_body_replacements as binding
import native_isotropic_motion_impulse_replacements as isotropic
import validate_native_biped_impulse_selection_tu15 as selection


prior = selection.prior
contact, impact, engine = prior.contact, prior.impact, prior.engine
report, reference, setup, attribution = prior.report, prior.reference, prior.setup, prior.attribution
ENTRY, EXIT = selection.SELECTED, 0xb98e0
MOTION, ROTATION, QUATERNION = (prior.POOL + x for x in (0x1c000, 0x1d000, 0x1d080))
TABLES = {2: (0x41e458, 0x31d520), 3: (0x41e4d8, 0x31e2f0), 4: (0x41f360, 0x2e8cf0),
          5: (0x41f2e0, 0x31dd70), 6: (0x41f1e0, 0x31edf0), 7: (0x41f260, 0x31ede0)}
POSE_SOURCE = 'tests/fixtures/biped_contact_impulse_original.tsv'
POSE_PROVENANCE = 'tests/fixtures/biped_contact_impulse_original.provenance.json'
POSE_PIN = '52808150a8a6c307c975a821cd2cb36b2a3dee4ab6146c864f96c056d17f3c70'
IMPULSE_UNIT = 'src/physics/source_body_impulse_tu15_generated.cpp'
POINT = 'src/physics/native_tu15_body_point_impulse.hpp'
LINEAR = 'src/physics/native_tu15_body_linear_impulse.hpp'
PHANTOM_FORCE = 'src/physics/physics_phantom_force_tu15_generated.cpp'
VELOCITY = 'src/physics/runtime/native_tu15_body_velocity_frame.hpp'
RANGES = (
    (ENTRY, 0x1cdb54, '0e9635714801b4ae49948de0069ca1e5a272f736e1cf10c206a5ebadf88d0b7a'),
    (0x1d9410, 0x1d94d6, '56d4f8602c42e0c67b96e303636aa6e3d400a0446899d47bb569e6c897de0f30'),
    (0x1d9360, 0x1d9402, '5e0ab8880ee8824455718d7cb417f6e9e5ed87eb0af03da5fdb1dac62f6798be'),
    (0x1d92c0, 0x1d9357, 'fc83faf19faa0e1447be750e9d24c4f67375c6e56e70ede0ef14fa67807d1071'),
    (0x1d9080, 0x1d90fd, '0cc982f79eab3bcf06fa5b69806dbc3471562ccd4dbf79c9c6be2ccdf2a95c37'),
    (0x315c90, 0x315cad, '815e390e6359aa489e0fc3243d95f2ebe4f9f10e4b9c14223d705aa7da26f56a'),
    (0x3239f0, 0x3239fe, 'bcbf48343593ea31800d87d0b86776caa7999d62bada2ae64fa333975bf465e3'),
    (0x324e60, 0x324e8d, '3b70081a4ab32f0874202bcacfc8cfcb511d5ef93c133bff6113fd93d130cdbd'),
    (0x324f80, 0x32509e, '5b5bb0d98d63eae82d1ae7197cfdc4e72780ccdbee2813ad7eaef7310d0b81ac'),
)
CASES = (('flag_reject', 5), ('kind_six_reject', 6), ('direct_linear_kind_two', 2),
         ('direct_linear_kind_three', 3), ('direct_linear_kind_four', 4),
         ('separate_linear_flag', 5), ('point_provider', 5), ('secondary_provider', 5),
         ('point_and_secondary', 5), ('kind_seven_quiet_point', 7))
EXTERNAL = (0x1d9410, 0x1d9360, 0x1d92c0, 0x1d9080, 0x315c90, 0x3239f0, 0x324e60, 0x324f80, 0x8fdb0)


def motion_donor():
    raw = Path(POSE_SOURCE).read_bytes()
    provenance = json.loads(Path(POSE_PROVENANCE).read_text())
    assert contact.sha(raw) == provenance['fixture_sha256'] == POSE_PIN
    assert not provenance['instruction_patches'] and not provenance['supplied_dependency_returns']
    case = raw.split(b'\nC node_0 ', 1)[1].split(b'\nC ', 1)[0]
    memory = {}
    for line in case.splitlines():
        words = line.split()
        if words[0] == b'M':
            offset = int(words[1], 16)
            memory.update({offset + i: value for i, value in enumerate(bytes.fromhex(words[2].decode()))})
    def read(address, size):
        return bytes(memory[address + i] for i in range(size))

    link = next(line.split() for line in case.splitlines() if line.startswith(b'D '))
    component, ordinal = (int(value, 16) for value in link[1:3])
    entries, = struct.unpack('<I', read(component + 0x70, 4))
    body, = struct.unpack('<I', read(entries + ordinal * 0x60 + 0x40, 4))
    motion, = struct.unpack('<I', read(body + 0x3c, 4))
    assert (body, motion) == (0x601a580, 0x601aae0)
    return {offset: read(motion + offset, size) for offset, size in ((0x2c, 4), (0x40, 16), (0x70, 12))}


def original_pose(cpu, image):
    # The donor contributes the center and existing velocity. The remaining
    # declared identity quaternion is converted by the actual constructor's
    # matrix owner, never by the candidate or by a supplied callee result.
    stack = 0x101d000
    constants = image.read(0x46a0d0, 4)
    assert constants.hex() == '0000803f'
    cpu.write(QUATERNION, bytes(12) + constants)
    cpu.write(stack, impact.words(0x3000000, QUATERNION))
    cpu.prepare(0x37c5d0, stack, {'rcx': ROTATION})
    result = impact.run_until(cpu, 0x3000000)
    assert result.rip == 0x3000000 and result.rsp == stack + 8
    rotation = cpu.read(ROTATION, 48)
    assert rotation == b''.join(impact.words(*words) for words in (
        (0x3f800000, 0, 0, 0), (0, 0x3f800000, 0, 0), (0, 0, 0x3f800000, 0)))

    # Execute the isolated, call-free tail of original 324E90. It initializes
    # inverse inertia and the actual +100 accumulator for this motion class.
    cpu.write(MOTION, bytes(0x110))
    cpu.prepare(0x324eab, stack, {'rsi': MOTION})
    impact.run_until(cpu, 0x324ef4)
    assert contact.word(cpu, MOTION) == TABLES[4][0]
    return rotation, cpu.read(MOTION + 0xe0, 0x30)


def capture(cpu, image, code, stock, name, kind, models, donors, difficulty, allocation, motion_donor, pose,
            other_methods=()):
    prior.prior.caller.prior.capture(cpu, image, code, stock, 'tu15', 0, name, None, models, donors, difficulty)
    child = impact.run_until(cpu, prior.prior.prior.CHILD)
    component, _, attachment = prior.declare_inputs(cpu, child, 'tu15', 'declared_active_first', allocation)
    first_body, second_body = prior.BODIES, prior.BODIES + 0x100
    declared = {first_body + 0x3c: MOTION, MOTION: TABLES[kind][0]}
    cpu.write(MOTION, bytes(0x110))
    cpu.write(MOTION + 0x80, pose[0])
    cpu.write(MOTION + 0xe0, pose[1])
    for offset, bytes_ in motion_donor.items():
        cpu.write(MOTION + offset, bytes_)
    cpu.write(first_body + 0x40, bytes([int(name == 'flag_reject')]))
    cpu.write(second_body + 0x40, b'\x01')
    for address, value in declared.items():
        cpu.write(address, impact.words(value))
    regs = impact.run_until(cpu, ENTRY)
    stack = regs.rsp
    assert regs.rsi == component and regs.rbx == 0
    point, first, second = [contact.word(cpu, stack + n) for n in (0x140, 0x144, 0x148)]
    assert point and first and not second
    if name.startswith('direct_linear'):
        declared[stack + 0x140] = 0
    if name == 'separate_linear_flag':
        declared[component + 4] = 2
        declared[stack + 0x148] = first
    if name == 'secondary_provider':
        declared[stack + 0x144] = 0
        declared[stack + 0x148] = first
        cpu.write(stack + 0x24, cpu.read(first, 12))
    if name == 'point_and_secondary':
        declared[stack + 0x148] = first
        cpu.write(stack + 0x24, cpu.read(first, 12))
    for address, value in declared.items():
        cpu.write(address, impact.words(value))

    before = contact.frame(cpu, regs)
    sites, reads, stores, edges = [], [], [], []
    getter = TABLES[kind][1]
    spans = [(start, end) for start, end, _ in (*RANGES, *other_methods)] + [(getter, getter + 6), (0x8fdb0, 0x8fdb3)]
    entries = (*EXTERNAL, getter, *(start for start, _, _ in other_methods))
    while regs.rip != EXIT:
        pc = regs.rip
        assert len(sites) < 450 and any(start <= pc < end for start, end in spans), (name, hex(pc))
        if pc in entries:
            edges.append([pc, contact.word(cpu, regs.rsp), regs.rcx])
        op = code.at(pc)
        sites.append(pc)
        reads.extend([pc, address, width, cpu.read(address, width).hex()]
                     for address, width in report.read_operands(op, regs))
        pending = [(address, width, cpu.read(address, width).hex())
                   for address, width in contact.destinations(op, regs)]
        regs = impact.step(cpu, regs, code)
        stores.extend([pc, address, old, cpu.read(address, width).hex()] for address, width, old in pending)
    setters = [at for at, address, old, new in stores if MOTION <= address < MOTION + 0x110 and old != new]
    assert (regs.rax & 255) == int(name not in ('flag_reject', 'kind_six_reject'))
    if name.startswith('direct_linear') or name == 'separate_linear_flag':
        assert 0x3239f7 in setters
    if name in ('point_provider', 'point_and_secondary'):
        linear, angular = (0x323cb0, 0x323d04) if kind in (2, 3) else (0x324fb0, 0x325094)
        assert linear in setters and angular in setters, (name, edges, setters)
    if name in ('secondary_provider', 'point_and_secondary'):
        accumulator, unit_w = (0x323e13, 0x323e1d) if kind in (2, 3) else (0x324e73, 0x324e7d)
        assert accumulator in setters and unit_w in setters

    extents = [(address, address + width) for _, address, width, _ in reads]
    extents.extend((address, address + len(bytes.fromhex(old))) for _, address, old, _ in stores)
    extents = prior.prior.caller.compact_extents(extents)
    final = {start: cpu.read(start, end - start) for start, end in extents}
    for _, address, old, _ in reversed(stores):
        cpu.write(address, bytes.fromhex(old))
    banks = [[start, cpu.read(start, end - start).hex(), final[start].hex()] for start, end in extents]
    return dict(name=name, kind=kind, before=before, after=contact.frame(cpu, regs), edges=edges,
                sites=sites, reads=reads, stores=stores, banks=banks, declared_words={**attachment, **declared},
                changed_motion_sites=setters)


def capture_all(scratch):
    stock, models = report.local.stock_damage_reference(), setup.authored_models()
    donors = report.body_stage.force.ancestor.authored_donors()
    difficulty = report.body_stage.force.authored_difficulty()
    image = attribution.authenticate()['tu15']
    code = contact._Code(image, '.text')
    reference.authenticate(image, code, 'tu15')
    for start, end, digest in RANGES:
        assert contact.sha(image.read(start, end - start)) == digest
    table_pins = {}
    for kind, (table, target) in TABLES.items():
        assert image.read(table + 0x18, 4) == impact.words(target)
        assert image.read(target, 6) == b'\xb8' + impact.words(kind) + b'\xc3'
        table_pins[hex(table)] = contact.sha(image.read(table, 0x74))
    allocation = prior.original_allocation()
    motion = motion_donor()
    regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *setup.REGIONS,
               (0x80513000, 0x2000), (prior.POOL, 0x20000)]
    with contact.OriginalAudioCpu(image, scratch / 'original-biped-body.elf', 0x27f, 0x1f80,
                                  regions, source_bank_bytes=0x20000) as cpu:
        pose = original_pose(cpu, image)
        rows = [capture(cpu, image, code, stock, name, kind, models, donors, difficulty, allocation, motion, pose)
                for name, kind in CASES]
    return rows, table_pins, [part.hex() for part in pose]


def driver_source(death, world, impulse, phantom):
    parent = engine.function(death, 'static void run_1cd7f0(WorldState &s) {')
    stage = parent[parent.index(binding.BOUND):]
    assert 'native_tu15_biped_impulse_receiver::ImpulseDependency{s}.finish();' in stage
    stage = 'void apply_body_rows(ObservedWorldState &s) {\n' + stage
    children = [engine.function(death, f'static void run_{key}(WorldState &s) {{')
                .replace('WorldState &s)', 'ObservedWorldState &s)', 1)
                .replace('{\n', f'{{\n    observe_edge(s.gp, 0x{key}u);\n', 1)
                for key in ('1d9410', '1d9360')]
    if isotropic.INCLUDE in death:
        for _, _, entry, method, _ in isotropic.SITES:
            marker = f'{isotropic.NATIVE}::MotionImpulse{{s}}.{method}();'
            assert sum(child.count(marker) for child in children) == 1
            children = [child.replace(marker, f'observe_edge(s.gp, {isotropic.NATIVE}::{entry}); {marker}')
                        for child in children]
    impulses = []
    for key in ('324e60', '324f80'):
        function = engine.function(impulse, f'static void run_{key}(WorldState &s) {{')
        assert 'native_body_' in function
        ref = engine.function(impulse, f'void native_frame_misc_reference_{key}(WorldState &s) {{')
        impulses.extend(body.replace('WorldState &s)', 'ObservedWorldState &s)', 1) for body in (ref, function))
    velocity = engine.function(phantom, 'void run_1d92c0(MathState &s) {')
    assert 'native_body_velocity_frame_detail::add_body_linear(s)' in velocity
    observed = world.split('struct ObservedWorldState :', 1)[1].split('\n};', 1)[0] + '\n};'
    observed = 'struct ObservedWorldState :' + observed
    world_pc = engine.function(world, 'std::uint32_t world_observation_pc(')
    world_providers = [engine.function(world, f'static void run_{key}(ObservedWorldState &s) {{')
                       for key in ('3121a0', '2b4590')]
    assert 'query_body' in world_providers[0]
    sign_extend = engine.function(death, 'std::uint32_t sign_extend(')
    prefix = prior.prior.caller.reporting.COMPARE_PREFIX.replace(
        prior.prior.caller.prior.binding.REPORTING_SETUP_HEADER.removeprefix('src/'), binding.HEADER.removeprefix('src/'))
    prefix = prefix.replace('    void write(std::uint32_t address, std::span<const std::byte> bytes) override {', '''    void read_vector(std::uint32_t address, std::span<std::byte,16> bytes) const override {
        // These bank extents are ordinary retained memory, matching the
        // production SourceRuntimeMemory transfer for aligned operands.
        read(address, bytes);
    }

    void write(std::uint32_t address, std::span<const std::byte> bytes) override {''', 1)
    extras = (VELOCITY, POINT, LINEAR, prior.prior.prior.binding.HEADER)
    prefix = '\n'.join(f'#include "{path.removeprefix("src/")}"' for path in extras) + '\n' + prefix
    if isotropic.INCLUDE in death:
        prefix = isotropic.INCLUDE + prefix
    glue = r'''
using physics_vehicle_motion_math_detail::MathState;
std::function<void(const std::array<std::uint32_t, 8> &, std::uint32_t)> observe_edge;
void dispatch(ObservedWorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    s.required(site, target, tail);
}
'''
    bodies = '\n'.join((sign_extend, world_pc, glue, *world_providers, *impulses, velocity, *children, stage))
    verifier = prior.prior.caller.reporting.COMPARE_TAIL.split('void compare(', 1)[0]
    selectors = ', '.join(hex(target) for target in (0x1d9080, 0x315c90, *(getter for _, getter in TABLES.values())))
    return (prefix.replace('@OBSERVATIONS@', observed).replace('@PROVIDERS@', bodies) + verifier +
            COMPARE.replace('@OPTIONAL_EDGES@', selectors))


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
            // The observer fetches the old destination after the source
            // operand read at an indirect CALL. That fetch is instrumentation.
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
    observe_edge = [&](const auto &gp, auto target) {
        const auto pc = memory.pc;
        memory.pc = 0;
        const auto ret = r(memory, gp[4]);
        memory.pc = pc;
        edges.push_back(json::array({target, ret, gp[1]}));
    };
    services.required_owner = [&](auto &bank, const auto &call, auto &frame, const auto &observer) {
        if (call.tail) throw std::runtime_error("Unexpected impulse tail call");
        switch (call.target) {
        case 0x1d92c0u: {
            observe_edge(frame.gp, call.target);
            MathState velocity{bank, observer, services, image};
            velocity.load(frame);
            run_1d92c0(velocity);
            frame = velocity.save();
            return;
        }
        case 0x3239f0u: {
            observe_edge(frame.gp, call.target);
            MathState velocity{bank, observer, services, image};
            velocity.load(frame);
            halo2::native_body_velocity_frame_detail::set_motion_linear(velocity);
            frame = velocity.save();
            return;
        }
        }
        ObservedWorldState provider{bank, observer, services, image};
        provider.selected_observation_pcs = true;
        provider.load(frame);
        switch (call.target) {
        case 0x315c90u: run_3121a0(provider); break;
        case 0x8fdb0u: observe_edge(frame.gp, call.target); run_2b4590(provider); break;
        case 0x324e60u: observe_edge(frame.gp, call.target); run_324e60(provider); break;
        case 0x324f80u: observe_edge(frame.gp, call.target); run_324f80(provider); break;
        default: throw std::runtime_error("Unreached impulse dependency " + std::to_string(call.target));
        }
        frame = provider.save();
    };
    ObservedWorldState state{memory, observe, services, image};
    state.selected_observation_pcs = true;
    state.load(abi);
    auto &point_coverage = halo2::native_body_point_impulse_detail::coverage();
    auto &linear_coverage = halo2::native_body_linear_impulse_detail::coverage();
    point_coverage.store(0);
    linear_coverage.store(0);
    apply_body_rows(state);
    check_frame(state.save(), row.at("after"), 3797);
    constexpr std::uint32_t internal[] = {@OPTIONAL_EDGES@};
    auto required_edges = json::array();
    for (const auto &edge : row.at("edges"))
        if (std::ranges::find(internal, edge[0].get<std::uint32_t>()) == std::end(internal))
            required_edges.push_back(edge);
    verify_trace(edges, required_edges, "actual impulse ABI edges");
    for (const auto &bank : row.at("banks"))
        if (memory.banks.at(bank[0]) != unhex(bank[2])) throw std::runtime_error("Impulse final memory differs");
    if (diagnostic) {
        verify_trace(sites, row.at("sites"), "impulse instructions");
        auto expected_stores = json::array();
        for (const auto &store : row.at("stores")) {
            const auto before = store[2].get<std::string>();
            const auto after = store[3].get<std::string>();
            if (before.size() != 32) {
                expected_stores.push_back(store);
                continue;
            }
            // Existing vw() publishes a physical 16-byte store as two
            // ordered 8-byte observations with the same instruction PC.
            const auto address = store[1].get<std::uint32_t>();
            expected_stores.push_back(json::array({store[0], address, before.substr(0, 16), after.substr(0, 16)}));
            expected_stores.push_back(json::array({store[0], address + 8, before.substr(16), after.substr(16)}));
        }
        verify_trace(stores, expected_stores, "impulse stores");
        verify_trace(memory.reads, row.at("reads"), "impulse reads");
    } else {
        if (cursor != row.at("sites").back()) throw std::runtime_error("Impulse cursor differs");
        const auto reached = [&](auto target) {
            return std::ranges::any_of(edges, [target](const auto &edge) { return edge[0] == target; });
        };
        if (point_coverage.load() != unsigned(reached(0x324f80u)) ||
            linear_coverage.load() != unsigned(reached(0x324e60u)))
            throw std::runtime_error("Native point/linear body owner was not exercised");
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
    std::cout << rows.size() << " full selected-body cases and native quiet replays\n";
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
    paths = (release, binding.HEADER, binding.ACTIVATION_KEYS, IMPULSE_UNIT, PHANTOM_FORCE, POINT, LINEAR, VELOCITY,
             POSE_SOURCE, POSE_PROVENANCE, __file__, 'tools/native_biped_impulse_body_replacements.py',
             isotropic.HEADER, 'tools/native_isotropic_motion_impulse_replacements.py', *prior.SOURCES)
    pins = {name: contact.sha(Path(name).read_bytes()) for name in paths}
    results, commands = {}, []
    death_pins = world_pins = impulse_pins = None
    checked = Path(release).read_text()
    candidate = binding.install(checked)
    assert binding.strip(candidate) == binding.strip(checked)
    if not args.original_only:
        assert (candidate == checked) == args.production
        prior.prior.check_routes(candidate)
        death, death_pins = selection.selected_source(candidate, release if args.production else None, scratch)
        world, world_pins = prior.select_native(prior.prior.WORLD_UNIT, scratch)
        impulse, impulse_pins = prior.select_native(IMPULSE_UNIT, scratch)
        phantom = Path(PHANTOM_FORCE).read_text()
        driver = scratch / 'compare-biped-body.cpp'
        driver.write_text(driver_source(death, world, impulse, phantom))
        for compiler in ('g++', 'clang++'):
            command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                       '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-Iinclude', '-Isrc',
                       str(driver), binding.ACTIVATION_KEYS, '-o', str(scratch / compiler)]
            subprocess.run(command, check=True)
            commands.append(command)
    rows, tables, pose = capture_all(scratch)
    if not args.original_only:
        fixture = scratch / 'biped-body.json'
        fixture.write_text(json.dumps(rows))
        for compiler in ('g++', 'clang++'):
            results[compiler] = subprocess.check_output([scratch / compiler, fixture], text=True).strip()
            print(results[compiler], flush=True)
    assert all(contact.sha(Path(name).read_bytes()) == sha for name, sha in pins.items() if name != prior.prior.prior.WORLD)
    receipt = dict(passed=True, table_pins=tables, original_pose_outputs=pose, original_ranges=RANGES,
                   scratch=str(scratch), retained_large_artifacts=[],
                   source_pins=pins, candidate_sha256=contact.sha(candidate.encode()),
                   predecessor_sha256=contact.sha(binding.strip(candidate).encode()),
                   death_source=death_pins, world_source=world_pins, impulse_source=impulse_pins,
                   commands=commands, compiler_results=results,
                   limits=['Marine frame and retained motion mass, velocity and center come from original evidence.',
                           'The original matrix routine converted a declared identity quaternion. Original constructor instructions initialized inertia and accumulator.',
                           'Links, displacement controls and relabeling the selected motion class are declared test inputs.',
                           'Original code computes and applies the resulting linear, point and secondary impulses on the staged motion.',
                           'Explicit-marker selection, different-root mass scaling and live campaign solver delivery remain open.'],
                   cases=[{key: value for key, value in row.items() if key != 'banks'} for row in rows])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(receipt, indent=2) + '\n')
    print([(row['name'], [hex(edge[0]) for edge in row['edges']]) for row in rows], flush=True)


if __name__ == '__main__':
    main()
