#!/usr/bin/env python3
"""Compare the real object root call and its linked impulse continuation."""

import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

import native_biped_attached_impulse_replacements as binding
import validate_native_biped_impulse_receiver_tu15 as prior


caller, contact, impact, engine = prior.caller, prior.contact, prior.impact, prior.engine
report, reference, setup, attribution = prior.report, prior.reference, prior.setup, prior.attribution
WORLD_UNIT = 'src/physics/runtime/physics_world_runtime_generated.cpp'
WORLD_ENTRIES = 'src/physics/physics_live_entries_tu15.hpp'
RENDER_ROOT_SOURCES = ('src/rendering/models/native_tu15_render_object_ownership.cpp',
                       'src/rendering/models/native_tu15_render_object_ownership_binding.cpp')
SOURCES = (binding.HEADER, WORLD_UNIT, WORLD_ENTRIES, *RENDER_ROOT_SOURCES,
           'src/rendering/models/native_tu15_render_object_ownership_bridge.hpp',
           'src/rendering/models/native_tu15_render_ownership_transport.hpp',
           'tools/native_biped_attached_impulse_replacements.py', 'tools/validate_native_biped_attached_impulse_tu15.py',
           *prior.SOURCES)
ROOT, RESUME, DEPENDENT, EXIT = 0xbcfb0, 0x1cd833, 0x1cd88e, 0xb98e0
RANGES = (
    (ROOT, 0xbcfd8, 0x1140, 'fa04234d8efee22e4a6c214c801949080bfd249d583171d413dea864f705227f',
     '4096d3ba3d6a7e55b6b7155773bf7ac39b0afa478ac0d2370c358eff858d81f6'),
    (RESUME, DEPENDENT, 0x5270, 'e3c600a16d0763e88cad150c590b7592c21bb11599530145651ba8baa138f072',
     'e3c600a16d0763e88cad150c590b7592c21bb11599530145651ba8baa138f072'),
    (0x1cdb43, 0x1cdb54, 0x5270, 'c4ce41d4fa0bdf25f2fec0582e205e247729db1386b3462167a8b5e5f1d2c1e6',
     'c4ce41d4fa0bdf25f2fec0582e205e247729db1386b3462167a8b5e5f1d2c1e6'),
)
CASES = {'disc': ('original_first_vector', 'declared_no_vectors'),
         'tu15': ('original_first_vector', 'declared_second_vector', 'declared_both_vectors',
                  'declared_other_root_without_dependency')}


def select(actual, profile):
    if profile == 'tu15':
        return actual
    if actual == DEPENDENT:
        return actual - 0x5270
    for start, end, shift, *_ in RANGES:
        if start <= actual < end:
            return actual - shift
    return prior.select(actual, profile)


def capture(cpu, image, code, stock, profile, name, models, donors, difficulty):
    caller.prior.capture(cpu, image, code, stock, profile, 0, name, None, models, donors, difficulty)
    source = lambda pc: select(pc, profile)
    child = impact.run_until(cpu, source(prior.CHILD))
    table = 0x4ecbd0 if profile == 'tu15' else 0x4e78d0
    rows = contact.word(cpu, contact.word(cpu, table) + 0x44)
    receiver = contact.word(cpu, rows + (setup.VICTIM & 0xffff) * 12 + 8)
    assert cpu.read(receiver + 0x14, 4) == cpu.read(receiver + 0xb4, 4) == impact.words(0xffffffff)
    first, second = (contact.word(cpu, child.rsp + n) for n in (0x10, 0x14))
    assert first and not second
    origin = contact.word(cpu, child.rsp + 0xc)
    declared = {receiver + 0xb4: impact.UNIT_DATUM}
    if name == 'declared_no_vectors':
        first = 0
        declared[child.rsp + 0x10] = first
    elif name == 'declared_second_vector':
        second, first = first, 0
        declared.update({child.rsp + 0x10: first, child.rsp + 0x14: second})
    elif name == 'declared_both_vectors':
        second = origin
        declared[child.rsp + 0x14] = second

    empty_root = name == 'declared_other_root_without_dependency'
    root = impact.UNIT_DATUM if empty_root else setup.VICTIM
    if empty_root:
        root_body = contact.word(cpu, rows + (root & 0xffff) * 12 + 8)
        assert root_body != receiver and contact.word(cpu, root_body + 0x14) == setup.VICTIM
        declared.update({receiver + 0x14: root, root_body + 0x14: 0xffffffff, root_body + 0xb4: 0xffffffff})
    for address, value in declared.items():
        cpu.write(address, impact.words(value))

    regs = impact.run_until(cpu, source(ROOT))
    before = contact.frame(cpu, regs)
    assert regs.rcx == setup.VICTIM and contact.word(cpu, regs.rsp) == source(RESUME)
    boundary = source(EXIT if empty_root else DEPENDENT)
    spans = [(source(start), source(start) + end - start) for start, end, *_ in RANGES]
    root_sites, root_reads, sites, reads, stores = [], [], [], [], []
    root_return = None
    while regs.rip != boundary:
        pc = regs.rip
        assert len(sites) < 70 and any(begin <= pc < end for begin, end in spans)
        if pc == source(RESUME):
            assert regs.rax == root and regs.rcx == 0xffffffff and regs.rdx == rows
            root_return = contact.frame(cpu, regs)
        op = code.at(pc)
        accessed = [[pc, address, width, cpu.read(address, width).hex()]
                    for address, width in report.read_operands(op, regs)]
        pending = [(address, width, cpu.read(address, width).hex()) for address, width in contact.destinations(op, regs)]
        if root_return is None:
            assert not pending
            root_sites.append(pc)
            root_reads.extend(accessed)
        else:
            sites.append(pc)
            reads.extend(accessed)
        regs = impact.step(cpu, regs, code)
        stores.extend([pc, address, old, cpu.read(address, width).hex()] for address, width, old in pending)

    assert root_return and len(stores) == 3 * (bool(first) + bool(second))
    stage_stack = root_return['gp'][4]
    for pointer, offset in ((first, 0x18), (second, 0x24)):
        if pointer:
            assert cpu.read(stage_stack + offset, 12) == cpu.read(pointer, 12)
    if empty_root:
        assert regs.rax & 0xff == 0 and regs.rsp == child.rsp + 0x24
    else:
        assert regs.rax == impact.UNIT_DATUM and not (regs.eflags & 64)

    after = contact.frame(cpu, regs)
    extents = [(address, address + width) for _, address, width, _ in root_reads + reads]
    extents.extend((address, address + len(bytes.fromhex(old))) for _, address, old, _ in stores)
    extents = caller.compact_extents(extents)
    final = {start: cpu.read(start, finish - start) for start, finish in extents}
    for _, address, old, _ in reversed(stores):
        cpu.write(address, bytes.fromhex(old))
    banks = [[start, cpu.read(start, finish - start).hex(), final[start].hex()] for start, finish in extents]
    return dict(name=name, profile=profile, entry=source(ROOT), exit=boundary, before=before, after=after,
                root_return=root_return, root_sites=root_sites, root_reads=root_reads, sites=sites, reads=reads,
                stores=stores, banks=banks, declared_changes=declared, root_datum=root,
                vectors=[None if not pointer else cpu.read(pointer, 12).hex() for pointer in (first, second)])


def capture_all(scratch):
    stock, models = report.local.stock_damage_reference(), setup.authored_models()
    donors = report.body_stage.force.ancestor.authored_donors()
    difficulty = report.body_stage.force.authored_difficulty()
    rows = []
    for profile, image in attribution.authenticate().items():
        code = contact._Code(image, '.text')
        reference.authenticate(image, code, profile)
        for start, end, _, old, new in RANGES:
            assert contact.sha(image.read(select(start, profile), end - start)) == (new if profile == 'tu15' else old)
        assert code.at(select(0x1cd82e, profile)).operands[0].imm == select(ROOT, profile)
        assert code.at(select(0x1cd888, profile)).operands[0].imm == select(0x1cdb43, profile)
        regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *setup.REGIONS, (0x80513000, 0x2000)]
        elf = scratch / f'original-biped-attached-impulse-{profile}.elf'
        with contact.OriginalAudioCpu(image, elf, 0x27f, 0x1f80, regions, source_bank_bytes=0x20000) as cpu:
            rows.extend(capture(cpu, image, code, stock, profile, name, models, donors, difficulty)
                        for name in CASES[profile])
    return rows


def driver_source(damage, receiver, world):
    observed = damage.split(attribution.OBSERVER[0], 1)[1].split(attribution.OBSERVER[1], 1)[0]
    root = engine.function(world, 'static void run_bbe70(ObservedWorldState &s) {')
    assert 'native_tu15_render_object_ownership_bridge(s,0xbcfb0u);return;' in root
    root = root.replace('ObservedWorldState &s', 'ObservedDamageState &s', 1).replace('world_observation_pc(', 'damage_observation_pc(')
    root = engine.source_line(world, 'std::uint32_t selected(') + '\n' + root
    child = engine.function(receiver, 'static void run_1cd7f0(WorldState &s) {')
    assert child.count(binding.BOUND + binding.REFERENCE) == 1
    ret = child[child.index('L1cdb43: '):child.index('L1cdb48:\n')]
    ret = ret.replace('selected(', 'receiver_selected(')
    selected = engine.source_line(receiver, 'std::uint32_t selected(').replace('selected(', 'receiver_selected(', 1)
    run = '''
std::uint32_t run_attached(ObservedDamageState &s) {
''' + binding.BOUND + '''    return s.image == SourcePhysicsContactImage::TitleUpdate15 ? 0x1cd88eu : 0x1c861eu;
''' + ret + '''    return native_tu15_biped_impulse_receiver::ImpulseDependency{s}.finish();
}
'''
    prefix = caller.reporting.COMPARE_PREFIX.replace(caller.prior.binding.REPORTING_SETUP_HEADER.removeprefix('src/'),
                                                      binding.HEADER.removeprefix('src/'))
    prefix = ('#include "gameplay/units/native_tu15_biped_impulse_receiver.hpp"\n'
              '#include "rendering/models/native_tu15_render_object_ownership_bridge.hpp"\n' + prefix)
    tail = r'''
void compare(const json &row) {
    Memory memory;
    for (const auto &bank : row.at("banks")) memory.banks.emplace(bank[0], unhex(bank[1]));
    const auto update = row.at("profile") == "tu15";
    const auto image = update ? SourcePhysicsContactImage::TitleUpdate15 : SourcePhysicsContactImage::MapPack11;
    const auto abi = load(row.at("before"));
    FpScope fp(*abi.floating_point);
    SourcePhysicsContactRuntimeServices services;
    auto sites = json::array(), stores = json::array();
    SourcePhysicsContactRecordObserver observe = [&](const auto &store) {
        stores.push_back(json::array({store.instruction, store.address, hex(store.before), hex(store.written)}));
    };
    ObservedDamageState state{memory, observe, services, image};
    state.selected_observation_pcs = true;
    state.load(abi);
    auto root_reads = row.at("root_reads");
    auto root_sites = row.at("root_sites");
    memory.pc = row.at("entry");
    if (update) {
        // The existing native World bridge publishes the root data accesses
        // without exposing its internal instruction addresses.
        root_sites = json::array();
        for (auto &read : root_reads) read[0] = row.at("entry");
    }
    for (const auto &reads : {root_reads, row.at("reads")})
        for (const auto &read : reads) memory.observed_reads.push_back(read[0]);
    services.instruction = [&](auto site) { memory.pc = site; sites.push_back(site); };
    run_bbe70(state);
    check_frame(state.save(), row.at("root_return"), 3797);
    verify_trace(sites, root_sites, "root owner observations");
    verify_trace(memory.reads, root_reads, "root owner reads");
    sites = memory.reads = json::array();
    if (run_attached(state) != row.at("exit")) throw std::runtime_error("Linked impulse continuation differs");
    check_frame(state.save(), row.at("after"), 3797);
    verify_trace(sites, row.at("sites"), "linked continuation instructions");
    verify_trace(stores, row.at("stores"), "linked continuation stores");
    verify_trace(memory.reads, row.at("reads"), "linked continuation reads");
    for (const auto &bank : row.at("banks"))
        if (memory.banks.at(bank[0]) != unhex(bank[2])) throw std::runtime_error("Linked continuation memory differs");
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream stream(argv[1]);
    const auto rows = json::parse(stream);
    std::size_t reads = 0, writes = 0;
    for (const auto &row : rows) try {
        compare(row);
        reads += row.at("root_reads").size() + row.at("reads").size();
        writes += row.at("stores").size();
    } catch (const std::exception &error) {
        std::cerr << row.at("profile") << '/' << row.at("name") << ": " << error.what() << '\n';
        return 1;
    }
    std::cout << rows.size() << " linked impulse cases, " << reads << " reads and " << writes << " writes\n";
}
'''
    verifier = caller.reporting.COMPARE_TAIL.split('void compare(', 1)[0]
    return prefix.replace('@OBSERVATIONS@', observed).replace('@PROVIDERS@', root + '\n' + selected) + run + verifier + tail


def selected_world(source, scratch):
    output = scratch / Path(WORLD_UNIT).name
    command = [sys.executable, impact.SPECIALIZER, '--source', WORLD_UNIT, '--output', str(output)]
    subprocess.run(command, cwd=contact.ROOT, check=True, stdout=subprocess.DEVNULL)
    result = output.read_text()
    manifest = json.loads(output.with_suffix('.operands.json').read_text())
    assert manifest['canonical_sha256'] == contact.sha(source.encode())
    assert manifest['specialized_sha256'] == contact.sha(result.encode())
    return result, dict(canonical_sha256=manifest['canonical_sha256'], specialized_sha256=manifest['specialized_sha256'], command=command)


def check_routes(candidate):
    world = Path(prior.WORLD).read_text()
    prior.qualify_route(candidate, world)
    assert '{0xbcfb0u,0xbbe70u,Module::World}' in Path(WORLD_ENTRIES).read_text()
    assert '0xbcfb0' not in world.lower()
    return contact.sha(world.encode())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    selector_inputs = (impact.SPECIALIZER, 'tools/native_frame_misc_replacements.py') if args.production else ()
    sources = SOURCES + selector_inputs
    pins = {path: contact.sha(Path(path).read_bytes()) for path in sources}
    checked = Path(prior.binding.UNIT).read_text()
    candidate = binding.install(checked)
    assert (candidate == checked) == args.production and binding.strip(candidate) == binding.strip(checked)
    world_route = check_routes(candidate)
    assert world_route == pins[prior.WORLD]
    world = Path(WORLD_UNIT).read_text()
    receiver, receiver_production = prior.selected_death_cycle(candidate, scratch) if args.production else (candidate, None)
    selected, world_production = selected_world(world, scratch) if args.production else (world, None)
    # The comparisons pin the emitted owners independently of concurrent
    # changes to the shared generator and unrelated families it selects.
    selector_sources_after_emission = {path: contact.sha(Path(path).read_bytes()) for path in selector_inputs}
    fixture = scratch / 'linked-impulse.json'
    rows = capture_all(scratch)
    fixture.write_text(json.dumps(rows))
    driver = scratch / 'compare-linked-impulse.cpp'
    driver.write_text(driver_source(Path(caller.UNIT).read_text(), receiver, selected))
    compilers, commands = {}, []
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-Iinclude', '-Isrc',
                   str(driver), *RENDER_ROOT_SOURCES, '-o', str(binary)]
        subprocess.run(command, cwd=contact.ROOT, check=True)
        compilers[compiler] = subprocess.check_output([binary, fixture], text=True).strip()
        commands.append(command)
        print(compilers[compiler], flush=True)
    unchanged = {path: pin for path, pin in pins.items() if path not in (prior.WORLD, *selector_inputs)}
    assert all(contact.sha(Path(path).read_bytes()) == pin for path, pin in unchanged.items())
    receipt = dict(passed=True, compilers=compilers, commands=commands, source_pins=pins,
                   candidate_sha256=contact.sha(candidate.encode()), previous_receiver_sha256=contact.sha(binding.strip(candidate).encode()),
                   receiver_production=receiver_production, root_production=world_production, original_ranges=RANGES,
                   latest_world_route_sha256=check_routes(candidate),
                   selector_sources_after_emission=selector_sources_after_emission,
                   root_observation_policy='TU1.5 native World groups its root reads. Map Pack 1.1 retains instruction PCs.',
                   scratch=str(scratch), retained_large_artifacts=[], original_cpu='hardware Linux IA-32',
                   cases=[{k: v for k, v in row.items() if k != 'banks'} for row in rows])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(receipt, indent=2) + '\n')


if __name__ == '__main__':
    main()
