#!/usr/bin/env python3
"""Compare the Marine component lookup and actual Phantom activity query."""

import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

import native_biped_impulse_component_replacements as binding
import validate_native_biped_attached_impulse_tu15 as prior


contact, impact, engine = prior.contact, prior.impact, prior.engine
report, reference, setup, attribution = prior.report, prior.reference, prior.setup, prior.attribution
PHANTOM_UNIT = 'src/physics/physics_phantom_world_tu15_generated.cpp'
PHANTOM_HEADER = 'src/physics/runtime/native_tu15_phantom_island.hpp'
PHANTOM_BUILD = 'cmake/PhysicsPhantomWorldTu15.cmake'
POOL_FIXTURE = 'tests/fixtures/biped_component_storage_original.tsv'
POOL_PROVENANCE = 'tests/fixtures/biped_component_storage_original.provenance.json'
POOL_HASH = '01b00e8e95794053ed83305b26065aa3a094dbff81d298d8c2590276a445a22e'
SOURCES = (binding.HEADER, PHANTOM_UNIT, PHANTOM_HEADER, PHANTOM_BUILD, POOL_FIXTURE, POOL_PROVENANCE,
           'tools/native_biped_impulse_component_replacements.py', __file__, *prior.SOURCES)
ENTRY, OTHER, CALL, RETURN = 0x1cd88e, 0x1cd8ac, 0x1cd961, 0x1cd966
PHANTOM, BODY_QUERY = 0x1d9ec0, 0x315c90
POOL, ENTRIES, BODIES, ISLANDS = 0x80980000, 0x80996000, 0x80997000, 0x80998000
POOL_POINTER = {'disc': 0x526248, 'tu15': 0x52be5c}
OBJECT_TABLE = {'disc': 0x4e78d0, 'tu15': 0x4ecbd0}
ALLOCATED = 0xe1680000
CASES = ('allocated_empty', 'declared_rows_inactive', 'declared_active_first',
         'declared_active_second', 'declared_self_root_slot_one')
OTHER_ROOT = 'declared_other_root_slot_one'
RANGES = (
    (ENTRY, OTHER, 0x5270, '19ac9a9247c8a55c17e613ac250e0cebca1103dcd4e1e44fbb9b4a5a7c14be9c',
     '0c64785926f5daf3bf2e7da34e2517657d1d379bfd2e1e53278ee5d5b4252924'),
    (CALL, RETURN, 0x5270, 'fd4993882c77770e1d8ec9ae7aadaa8872175f09fde6bc62a1bfc3f129334fc2',
     '22f746580cd7cf399f60de9a4cf656da2b1b05df488c7de43eb4b8cde7a8986b'),
    (PHANTOM, 0x1d9f06, 0x48c0, 'de3f8a313e526acb759e40d036f3d0f61d5e773839de24c41219d38e41a51111',
     'b3b53c9f228fdec8fd89e2b87f2e9f625d1a7a80aaabae8e68a9f394016533cc'),
    (BODY_QUERY, 0x315cad, 0x3af0, '815e390e6359aa489e0fc3243d95f2ebe4f9f10e4b9c14223d705aa7da26f56a',
     '815e390e6359aa489e0fc3243d95f2ebe4f9f10e4b9c14223d705aa7da26f56a'),
)


def select(actual, profile):
    if profile == 'tu15':
        return actual
    if actual in (OTHER, RETURN):
        return actual - 0x5270
    for begin, end, shift, *_ in RANGES:
        if begin <= actual < end:
            return actual - shift
    return prior.select(actual, profile)


def original_allocation():
    raw = Path(POOL_FIXTURE).read_bytes()
    provenance = json.loads(Path(POOL_PROVENANCE).read_text())
    assert contact.sha(raw) == provenance['fixture_sha256'] == POOL_HASH
    stage_three = raw.split(b'C 3 01000000 e1680000\n', 1)[1].split(b'\nC ', 1)[0]
    line = next(line for line in stage_three.splitlines() if line.startswith(b'A 01000000 '))
    original = bytes.fromhex(line.split()[2].decode())
    assert original[:16] == b'havok components'
    assert original[0x24:0x28] == impact.words(0xa0)
    assert original[0x44:0x48] == impact.words(0x01000050)
    assert original[0x50:0x52] == b'\x68\xe1' and original[0xc0:0xc8] == bytes(8)
    return original


def declare_inputs(cpu, regs, profile, name, original):
    rows = contact.word(cpu, contact.word(cpu, OBJECT_TABLE[profile]) + 0x44)
    get_object = lambda datum: contact.word(cpu, rows + (datum & 0xffff) * 12 + 8)
    receiver = get_object(setup.VICTIM)
    assert contact.word(cpu, receiver + 0x14) == contact.word(cpu, receiver + 0xb4) == 0xffffffff
    assert contact.word(cpu, regs.rsp) == select(prior.EXIT, profile)
    slot = int(name.endswith('slot_one'))
    component = POOL + 0x50 + slot * 0xa0
    cpu.write(POOL, original)
    # Relocate the allocated bank and its header's row directory. The code
    # does not consume the original header's other pointers on this route.
    declared = {POOL_POINTER[profile]: POOL, POOL + 0x44: POOL + 0x50}
    if slot:
        cpu.write(component, original[0x50:0xf0])
    if name == OTHER_ROOT:
        root = get_object(impact.UNIT_DATUM)
        assert root != receiver and contact.word(cpu, root + 0x14) == setup.VICTIM
        declared.update({receiver + 0x14: impact.UNIT_DATUM, receiver + 0xb4: ALLOCATED, root + 0x14: 0xffffffff,
                         root + 0xb4: ALLOCATED | slot})
    else:
        declared[receiver + 0xb4] = ALLOCATED | slot
    activity = {'declared_rows_inactive': (None, 0), 'declared_active_first': (1, 0),
                'declared_active_second': (0, 1)}.get(name)
    if activity:
        declared.update({component + 0x70: ENTRIES, component + 0x74: len(activity)})
        for index, active in enumerate(activity):
            body, island = BODIES + index * 0x100, ISLANDS + index * 0x100
            declared[ENTRIES + index * 0x60 + 0x40] = body
            declared[body + 0x44] = island if active is not None else 0
            if active is not None:
                cpu.write(island + 0x29, bytes([active]))
    for address, value in declared.items():
        cpu.write(address, impact.words(value))
    return component, activity, declared


def capture(cpu, image, code, stock, profile, name, models, donors, difficulty, original):
    prior.caller.prior.capture(cpu, image, code, stock, profile, 0, name, None, models, donors, difficulty)
    source = lambda pc: select(pc, profile)
    child = impact.run_until(cpu, source(prior.prior.CHILD))
    component, activity, declared = declare_inputs(cpu, child, profile, name, original)
    try:
        regs = impact.run_until(cpu, source(ENTRY))
    except RuntimeError as error:
        stopped = cpu.registers()
        raise RuntimeError(f'{profile}/{name} stopped at {stopped.rip:#x} before component entry') from error
    other = name == OTHER_ROOT
    assert regs.rax == (ALLOCATED | int(name.endswith('slot_one'))) and (regs.rbx != regs.rbp) == other
    before = contact.frame(cpu, regs)
    boundary = source(OTHER if other else RETURN)
    spans = [(source(start), source(start) + end - start) for start, end, *_ in RANGES]
    sites, reads, stores, edges = [], [], [], []
    handoff = None
    while regs.rip != boundary:
        pc = regs.rip
        assert len(sites) < 120 and any(start <= pc < end for start, end in spans), (profile, name, hex(pc))
        if pc == source(CALL):
            handoff = dict(frame=contact.frame(cpu, regs), site_count=len(sites), read_count=len(reads),
                           store_count=len(stores))
        elif pc == source(PHANTOM):
            assert regs.rsi == component and contact.word(cpu, regs.rsp) == boundary
            edges.append([pc, boundary, component])
        elif pc == source(BODY_QUERY):
            assert contact.word(cpu, regs.rsp) == source(0x1d9ee2)
            edges.append([pc, contact.word(cpu, regs.rsp), regs.rcx])
        op = code.at(pc)
        sites.append(pc)
        reads.extend([pc, address, width, cpu.read(address, width).hex()]
                     for address, width in report.read_operands(op, regs))
        pending = [(address, width, cpu.read(address, width).hex())
                   for address, width in contact.destinations(op, regs)]
        regs = impact.step(cpu, regs, code)
        stores.extend([pc, address, old, cpu.read(address, width).hex()] for address, width, old in pending)

    assert regs.rsi == component and bool(handoff) != other and regs.rsp == before['gp'][4]
    if not other:
        expected = int(activity is not None and 1 in activity)
        queries = (activity.index(1) + 1 if expected else len(activity)) if activity else 0
        assert (regs.rax & 0xff, len(edges)) == (expected, queries + 1)
    extents = [(address, address + width) for _, address, width, _ in reads]
    extents.extend((address, address + len(bytes.fromhex(old))) for _, address, old, _ in stores)
    extents = prior.caller.compact_extents(extents)
    final = {start: cpu.read(start, end - start) for start, end in extents}
    for _, address, old, _ in reversed(stores):
        cpu.write(address, bytes.fromhex(old))
    banks = [[start, cpu.read(start, end - start).hex(), final[start].hex()] for start, end in extents]
    return dict(profile=profile, name=name, entry=source(ENTRY), exit=boundary, handoff=handoff,
                before=before, after=contact.frame(cpu, regs), edges=edges, sites=sites, reads=reads, stores=stores,
                banks=banks, declared_words=declared, declared_island_activity=activity)


def capture_all(scratch):
    stock, models = report.local.stock_damage_reference(), setup.authored_models()
    donors = report.body_stage.force.ancestor.authored_donors()
    difficulty = report.body_stage.force.authored_difficulty()
    original = original_allocation()
    rows = []
    for profile, image in attribution.authenticate().items():
        code = contact._Code(image, '.text')
        reference.authenticate(image, code, profile)
        for start, end, _, old, update in RANGES:
            assert contact.sha(image.read(select(start, profile), end - start)) == (update if profile == 'tu15' else old)
        assert code.at(select(CALL, profile)).operands[0].imm == select(PHANTOM, profile)
        assert code.at(select(0x1d9edd, profile)).operands[0].imm == select(BODY_QUERY, profile)
        regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *setup.REGIONS,
                   (0x80513000, 0x2000), (POOL, 0x20000)]
        elf = scratch / f'original-biped-component-impulse-{profile}.elf'
        cases = (*CASES, OTHER_ROOT) if profile == 'tu15' else CASES
        with contact.OriginalAudioCpu(image, elf, 0x27f, 0x1f80, regions, source_bank_bytes=0x20000) as cpu:
            rows.extend(capture(cpu, image, code, stock, profile, name, models, donors, difficulty, original)
                        for name in cases)
    return rows


def driver_source(receiver, world, phantom):
    parent = engine.function(receiver, 'static void run_1cd7f0(WorldState &s) {')
    lines = parent.splitlines()
    pool_start = next(index for index, line in enumerate(lines) if '0x1cd88eu' in line)
    mass_start = next(index for index, line in enumerate(lines) if '0x1cd8acu' in line)
    pool_read = lines[pool_start]
    older_pool_read = pool_read.replace('0x1cd88eu', '0x1c861eu').replace('0x52be5cu', '0x526248u')
    assert pool_read.count('0x52be5cu') == 1
    stage = '\n'.join((f'if (update) {{ {pool_read} }} else {{ {older_pool_read} }}', *lines[pool_start + 1:mass_start]))
    assert binding.BOUND in stage
    call = next(line for line in parent.splitlines() if line.startswith('L1cd961: '))
    assert 's.push' in call and 'dispatch(s,target,0x1cd961u,false);' in call
    selected = engine.source_line(receiver, 'std::uint32_t selected(')
    world_entry = engine.function(world, 'static void run_3121a0(ObservedWorldState &s) {')
    assert 'native_phantom_island_detail::query_body' in world_entry
    world_pc = engine.function(world, 'std::uint32_t world_observation_pc(')
    phantom_entry = engine.function(phantom, 'void run_1d9ec0(MathState &s) {')
    assert 'native_phantom_island_detail::query_component' in phantom_entry
    sites = phantom.split('> world_sites=', 1)[1].split('}};', 1)[0]
    body_sites = [line for line in sites.splitlines() if line.startswith(('{0x3121a', '{0x3121b'))]
    assert len(body_sites) == 10
    assert 'SourcePhysicsContactImage::TitleUpdate15,fp,bound(world_sites),observer(world_sites)' in phantom
    observed = world.split('struct ObservedWorldState :', 1)[1].split('\n};', 1)[0] + '\n};'
    observed = 'struct ObservedWorldState :' + observed
    prefix = prior.caller.reporting.COMPARE_PREFIX.replace(
        prior.caller.prior.binding.REPORTING_SETUP_HEADER.removeprefix('src/'), binding.HEADER.removeprefix('src/'))
    prefix = ('#include <utility>\n'
              '#include "physics/runtime/native_tu15_phantom_island.hpp"\n'
              '#include "physics/vehicles/physics_vehicle_motion_math_internal.hpp"\n' + prefix)
    body_remap = ('constexpr PhysicsInstructionRemapTu15::Binding body_sites[] = {\n' +
                  '\n'.join(body_sites) + '\n};')
    providers = '\n'.join((selected, world_pc, world_entry, body_remap,
                           'using physics_vehicle_motion_math_detail::MathState;', phantom_entry))
    native = r'''
void dispatch(ObservedWorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail || site != 0x1cd961u || target != 0x1d9ec0u)
        throw std::runtime_error("Unexpected DeathCycle dependency");
    s.required(site, target, tail);
}

bool component_row(ObservedWorldState &s) {
    const bool update = s.image == SourcePhysicsContactImage::TitleUpdate15;
''' + stage + r'''
    return false;
L1cd961:
    return true;
}

void call_phantom(ObservedWorldState &s) {
''' + call.removeprefix('L1cd961: ') + r'''
}
'''
    verifier = prior.caller.reporting.COMPARE_TAIL.split('void compare(', 1)[0]
    return prefix.replace('@OBSERVATIONS@', observed).replace('@PROVIDERS@', providers) + native + verifier + COMPARE


COMPARE = r'''
void compare(const json &row, bool trace) {
    Memory memory;
    for (const auto &bank : row.at("banks")) memory.banks.emplace(bank[0], unhex(bank[1]));
    const bool update = row.at("profile") == "tu15";
    const auto image = update ? SourcePhysicsContactImage::TitleUpdate15 : SourcePhysicsContactImage::MapPack11;
    const auto abi = load(row.at("before"));
    FpScope fp(*abi.floating_point);
    SourcePhysicsContactRuntimeServices services;
    auto sites = json::array(), stores = json::array(), edges = json::array();
    SourcePhysicsContactRecordObserver observe;
    std::uint32_t cursor{};
    const bool trace_active = false;
    constexpr std::uint32_t service_sites[] = {0x38846eu, 0x21f590u, 0x33b595u};
    if (trace) {
        observe = [&](const auto &store) {
            stores.push_back(json::array({store.instruction, store.address, hex(store.before), hex(store.written)}));
        };
        services.instruction = [&](auto site) { memory.pc = site; sites.push_back(site); };
        for (const auto &read : row.at("reads")) memory.observed_reads.push_back(read[0]);
    } else {
        services.instruction = [&](auto site) { cursor = site; };
        services.instruction_cursor = {&cursor, &trace_active, &trace_active, service_sites,
            std::this_thread::get_id(), &services.instruction.target_type(), true, false};
    }
    services.required_owner = [&](auto &bank, const auto &call, auto &frame, const auto &observer) {
        if (call.tail) throw std::runtime_error("Unexpected tail dependency");
        const auto original_pc = std::exchange(memory.pc, 0);
        const auto ret = r(bank, frame.gp[4]);
        memory.pc = original_pc;
        if (call.instruction == 0x1cd961u && call.target == 0x1d9ec0u) {
            edges.push_back(json::array({call.target, ret, frame.gp[6]}));
            MathState phantom{bank, observer, services, image};
            phantom.load(frame);
            run_1d9ec0(phantom);
            frame = phantom.save();
            return;
        }
        if (call.instruction == 0x1d9eddu && call.target == 0x315c90u) {
            edges.push_back(json::array({call.target, ret, frame.gp[1]}));
            auto body_services = services;
            const PhysicsInstructionRemapTu15 remap{&services, body_sites};
            body_services.instruction = remap;
            SourcePhysicsContactRecordObserver body_observer;
            if (observer) body_observer = [&](const auto &store) {
                auto actual = store;
                const auto *binding = remap.find(store.instruction);
                if (!binding) throw std::runtime_error("Unbound body store PC");
                actual.instruction = binding->value;
                observer(actual);
            };
            ObservedWorldState body{bank, body_observer, body_services, image};
            body.load(frame);
            run_3121a0(body);
            frame = body.save();
            return;
        }
        throw std::runtime_error("Unexpected Phantom dependency");
    };
    ObservedWorldState state{memory, observe, services, image};
    state.selected_observation_pcs = true;
    state.load(abi);
    const auto &handoff = row.at("handoff");
    auto expected_sites = row.at("sites"), expected_reads = row.at("reads"), expected_stores = row.at("stores");
    if (component_row(state) != !handoff.is_null()) throw std::runtime_error("Wrong component branch");
    if (!update && !handoff.is_null()) {
        check_frame(state.save(), handoff.at("frame"), 3797);
        expected_sites.erase(expected_sites.begin() + handoff.at("site_count").get<unsigned>(), expected_sites.end());
        expected_reads.erase(expected_reads.begin() + handoff.at("read_count").get<unsigned>(), expected_reads.end());
        expected_stores.erase(expected_stores.begin() + handoff.at("store_count").get<unsigned>(), expected_stores.end());
    } else {
        if (!handoff.is_null()) {
            check_frame(state.save(), handoff.at("frame"), 3797);
            call_phantom(state);
        }
        check_frame(state.save(), row.at("after"), 3797);
        if (update) verify_trace(edges, row.at("edges"), "Phantom call frames");
        for (const auto &bank : row.at("banks"))
            if (memory.banks.at(bank[0]) != unhex(bank[2])) throw std::runtime_error("Component query memory differs");
    }
    if (trace) {
        verify_trace(sites, expected_sites, "component instructions");
        verify_trace(stores, expected_stores, "component stores");
        verify_trace(memory.reads, expected_reads, "component reads");
    } else if (cursor != expected_sites.back()) throw std::runtime_error("Native activity cursor differs");
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream stream(argv[1]);
    const auto rows = json::parse(stream);
    unsigned quiet = 0;
    for (const auto &row : rows) try {
        compare(row, true);
        if (row.at("profile") == "tu15") { compare(row, false); ++quiet; }
    } catch (const std::exception &error) {
        std::cerr << row.at("profile") << '/' << row.at("name") << ": " << error.what() << '\n';
        return 1;
    }
    std::cout << rows.size() << " diagnostic component cases and " << quiet << " TU1.5 quiet replays\n";
}
'''


def select_native(path, scratch):
    source = Path(path).read_bytes()
    output = scratch / Path(path).name
    command = [sys.executable, impact.SPECIALIZER, '--source', path, '--output', str(output)]
    subprocess.run(command, check=True, stdout=subprocess.DEVNULL)
    selected = output.read_text()
    manifest = json.loads(output.with_suffix('.operands.json').read_text())
    assert manifest['canonical_sha256'] == contact.sha(source)
    assert manifest['specialized_sha256'] == contact.sha(selected.encode())
    return selected, {name: manifest[name] for name in ('canonical_sha256', 'specialized_sha256')}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    pins = {path: contact.sha(Path(path).read_bytes()) for path in SOURCES}
    checked = Path(prior.prior.binding.UNIT).read_text()
    candidate = binding.install(checked)
    assert (candidate == checked) == args.production and binding.strip(candidate) == binding.strip(checked)
    world_route = prior.check_routes(candidate)
    entries = Path(prior.WORLD_ENTRIES).read_text()
    assert all(edge in entries for edge in ('{0x1d9ec0u,0x1d9ec0u,Module::Phantom}', '{0x315c90u,0x3121a0u,Module::World}'))
    receiver, installed = prior.prior.selected_death_cycle(candidate, scratch) if args.production else (candidate, None)
    world, world_pins = select_native(prior.WORLD_UNIT, scratch)
    assert f'add_library(halo2_physics_phantom_world_tu15 STATIC {PHANTOM_UNIT})' in Path(PHANTOM_BUILD).read_text()
    phantom = Path(PHANTOM_UNIT).read_text()
    phantom_pins = dict(literal_cmake_source_sha256=contact.sha(phantom.encode()))
    driver = scratch / 'compare-component-impulse.cpp'
    driver.write_text(driver_source(receiver, world, phantom))
    results, commands = {}, []
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-Iinclude', '-Isrc', str(driver), '-o', str(binary)]
        subprocess.run(command, check=True)
        commands.append(command)
    rows = capture_all(scratch)
    fixture = scratch / 'component-impulse-fixtures.json'
    fixture.write_text(json.dumps(rows))
    for compiler in ('g++', 'clang++'):
        results[compiler] = subprocess.check_output([scratch / compiler, fixture], text=True).strip()
        print(results[compiler], flush=True)
    assert all(contact.sha(Path(path).read_bytes()) == pin for path, pin in pins.items() if path != prior.prior.WORLD)
    receipt = dict(passed=True, original_cpu='hardware Linux IA-32', source_pins=pins, world_route=world_route,
                   candidate_sha256=contact.sha(candidate.encode()), receiver_production=installed,
                   world_production=world_pins, phantom_production=phantom_pins, original_ranges=RANGES,
                   previous_receiver_sha256=contact.sha(binding.strip(candidate).encode()),
                   compilers=results, commands=commands, scratch=str(scratch), retained_large_artifacts=[],
                   cases=[{key: value for key, value in row.items() if key != 'banks'} for row in rows],
                   limits=['The original previously allocated row was relocated into the Marine fixture.',
                           'Island contents and slot-one attachment were declared test inputs.',
                           'TU1.5 composes through the actual Phantom and World body query return.',
                           'Older original executes the same provider chain. Native comparison stops at its handoff.',
                           'The different-root path stops before its mass read. Activity application after 1CD966 remains open.'])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(receipt, indent=2) + '\n')


if __name__ == '__main__':
    main()
