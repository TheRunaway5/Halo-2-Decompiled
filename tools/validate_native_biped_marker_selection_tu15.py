#!/usr/bin/env python3
"""Compare the marker-to-Havok slot selector and the actual Marine call."""

import argparse
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

from inspect_multiplayer import Cache
import native_biped_marker_selection_replacements as binding
import validate_native_biped_impulse_selection_tu15 as selection


prior = selection.prior
contact, impact, engine = prior.contact, prior.impact, prior.engine
report, reference, setup, attribution = prior.report, prior.reference, prior.setup, prior.attribution
ENTRY, RETURN, PARENT, RESUME, CHOSEN, EMPTY = 0x186ad0, 0x3000000, 0x1cd96f, 0x1cd987, 0x1cd9c2, 0x1cdb43
TAG_TABLE, MEMBERS = prior.POOL + 0x30000, prior.POOL + 0x1e000
MOTION_DONOR = 'tests/fixtures/biped_contact_impulse_original.tsv'
MOTION_PIN = '52808150a8a6c307c975a821cd2cb36b2a3dee4ab6146c864f96c056d17f3c70'
HEADER = binding.HEADER
RANGES = (
    (ENTRY, 0x186bf3, '0ccb61c2dcfae5c1acd82d7212df2bba7e1cfcab7fa7bca04edac19087d6254d'),
    (PARENT, CHOSEN, '9f00473127399ebc6e437c3ea32bc173e6cb57afaccf80ac84919e6e90307e23'),
)
DONORS = {
    'cairo': (setup.CAIRO, setup.CAIRO_PIN, (0xeb580925, 0xeb590926, 0xebc60993),
              (16, 18, 15, 36, 17, 5, 1, 6, 3, 0)),
    'lockout': ('assets/disc/maps/lockout.map', '14c54046f259842bdac765526e7fe2d991369502041647f47db409ce845987a9',
                (0xe9f2086d, 0xe9f3086e, 0xe94e07c9), (15, 17, 14, 18, 16, 4, 1, 5, 2, 0)),
}
CASES = (
    ('cairo_first_above_request', 'cairo', 3, ((0,), (1,), (4,), (8,), (9,)), 0),
    ('cairo_exact_node', 'cairo', 18, ((0,), (1,), (2,), (3,), (4,)), 1),
    ('cairo_maximum_node', 'cairo', 36, ((0,), (1,), (2,), (3,), (4,)), 3),
    ('cairo_compound_members', 'cairo', 17, ((), (5, 6, 8), (0, 2), (4, 0), (3,)), 3),
    ('cairo_first_equal_wins', 'cairo', 19, ((0,), (1,), (1,)), 1),
    ('cairo_empty_members_fallback', 'cairo', 18, ((), ()), -1),
    ('cairo_empty_component', 'cairo', 18, (), -1),
    ('lockout_retained_grouping_exact', 'lockout', 17, None, 8),
    ('lockout_retained_grouping_max', 'lockout', 18, None, 9),
)


def authored_cache(name):
    path, pin, chain, expected = DONORS[name]
    cache = Cache(contact.ROOT / path)
    try:
        assert contact.sha(cache.data) == pin
        index = cache.u(0x10)
        table = cache.u(index + 8) - (cache.u(index) - (index + 32))
        payloads = {}
        for group, datum in zip(('bipd', 'hlmt', 'phmo'), chain, strict=True):
            tag = cache.tags[datum]
            assert tag['group'] == group
            start, size = tag['offset'], tag['size']
            row = table + (datum & 0xffff) * 0x10
            address = start + cache.magic
            payload = bytes(cache.data[start:start + size])
            raw = bytes(cache.data[row:row + 0x10])
            assert raw[4:] == impact.words(datum, address, size)
            payloads[datum] = address, raw, payload
        assert struct.unpack_from('<I', payloads[chain[0]][2], 0x38)[0] == chain[1]
        assert struct.unpack_from('<I', payloads[chain[1]][2], 0x24)[0] == chain[2]
        phmo = cache.tags[chain[2]]['offset']
        assert tuple(cache.h(row) for row in cache.block(phmo + 0x38, 0x90)) == expected
        return payloads
    finally:
        cache.data.close()
        cache.stream.close()


def retained_lockout_grouping():
    raw = Path(MOTION_DONOR).read_bytes()
    assert contact.sha(raw) == MOTION_PIN
    case = raw.split(b'\nC node_0 ', 1)[1].split(b'\nC ', 1)[0]
    memory = {}
    for line in case.splitlines():
        data = line.split()
        if data[0] == b'M':
            address = int(data[1], 16)
            memory.update({address + i: value for i, value in enumerate(bytes.fromhex(data[2].decode()))})

    def read(address, width=4):
        return int.from_bytes(bytes(memory[address + i] for i in range(width)), 'little')

    table, object_pool, component_pool = [read(address) for address in (0x4eb114, 0x4e78d0, 0x526248)]
    obj = read(read(object_pool + 0x44) + 8)
    definition = read(obj)
    model = read(read(table + (definition & 0xffff) * 16 + 8) + 0x38)
    phmo = read(read(table + (model & 0xffff) * 16 + 8) + 0x24)
    assert (definition, model, phmo) == DONORS['lockout'][2]
    component = read(component_pool + 0x44) + (read(obj + 0xb4) & 0xffff) * 0xa0
    entries = read(component + 0x70)
    groups = tuple(tuple(read(read(entries + i * 0x60 + 0x48) + j, 1)
                         for j in range(read(entries + i * 0x60 + 0x4c)))
                   for i in range(read(component + 0x74)))
    assert groups == ((9,), (6,), (8,), (5,), (7,), (2,), (0,), (4,), (1,), (3,))
    return groups


def full_regions(payloads):
    regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *setup.REGIONS,
               (0x80513000, 0x2000), (prior.POOL, 0x20000), (TAG_TABLE, 0x10000)]
    for donor in payloads.values():
        for address, _, data in donor.values():
            start = address & ~0xfff
            regions.append((start, ((address + len(data) + 0xfff) & ~0xfff) - start))
    return [(start, end - start) for start, end in prior.prior.caller.compact_extents(
        [(start, start + size) for start, size in regions])]


def mount_tags(cpu, donor, receiver):
    for datum, (address, raw, payload) in donor.items():
        cpu.write(address, payload)
        cpu.write(TAG_TABLE + (datum & 0xffff) * 16, raw)
    cpu.write(0x4f0414, impact.words(TAG_TABLE))
    cpu.write(receiver, impact.words(next(iter(donor))))


def trace_step(cpu, code, regs, sites, reads, stores):
    pc = regs.rip
    op = code.at(pc)
    sites.append(pc)
    reads.extend([pc, address, width, cpu.read(address, width).hex()]
                 for address, width in report.read_operands(op, regs))
    pending = [(address, width, cpu.read(address, width).hex())
               for address, width in contact.destinations(op, regs)]
    regs = impact.step(cpu, regs, code)
    stores.extend([pc, address, old, cpu.read(address, width).hex()] for address, width, old in pending)
    return regs


def banks_at_return(cpu, reads, stores, restore):
    extents = [(address, address + width) for _, address, width, _ in reads]
    extents.extend((address, address + len(bytes.fromhex(old))) for _, address, old, _ in stores)
    extents = prior.prior.caller.compact_extents(extents)
    final = {start: cpu.read(start, end - start) for start, end in extents}
    for _, address, old, _ in reversed(stores):
        cpu.write(address, bytes.fromhex(old))
    banks = [[start, cpu.read(start, end - start).hex(), final[start].hex()] for start, end in extents]
    if restore:
        for _, address, _, update in stores:
            cpu.write(address, bytes.fromhex(update))
    return banks


def observe_leaf(cpu, code, name, entry, resume, expected, restore):
    assert entry.rip == ENTRY and contact.word(cpu, entry.rsp) == resume
    before = contact.frame(cpu, entry)
    regs = entry
    sites, reads, stores = [], [], []
    while regs.rip != resume:
        assert ENTRY <= regs.rip < RANGES[0][1] and len(sites) < 560, (name, hex(regs.rip))
        assert not code.at(regs.rip).mnemonic.startswith('call')
        regs = trace_step(cpu, code, regs, sites, reads, stores)
    assert regs.rax == (expected & 0xffffffff) and regs.rsp == entry.rsp + 8, (name, hex(regs.rax), expected)
    row = dict(name=name, marker=contact.word(cpu, entry.rsp + 4), expected=expected,
               before=before, after=contact.frame(cpu, regs), sites=sites, reads=reads, stores=stores,
               banks=banks_at_return(cpu, reads, stores, restore))
    return row, regs


def capture(cpu, image, code, stock, case, models, donors, difficulty, allocation, payloads, lockout_groups):
    name, asset, marker, groups, expected = case
    groups = lockout_groups if groups is None else groups
    prior.prior.caller.prior.capture(cpu, image, code, stock, 'tu15', 0, name, None, models, donors, difficulty)
    receiver_entry = impact.run_until(cpu, prior.prior.prior.PARENT)
    assert receiver_entry.rip == 0xb98b0 and contact.word(cpu, receiver_entry.rsp + 8) == 0xffffffff
    cpu.write(receiver_entry.rsp + 8, impact.words(marker))
    child = impact.run_until(cpu, prior.prior.prior.CHILD)
    assert contact.word(cpu, child.rsp + 8) == marker
    component, _, _ = prior.declare_inputs(cpu, child, 'tu15', 'declared_active_first', allocation)
    rows = contact.word(cpu, contact.word(cpu, 0x4ecbd0) + 0x44)
    receiver = contact.word(cpu, rows + (setup.VICTIM & 0xffff) * 12 + 8)
    mount_tags(cpu, payloads[asset], receiver)
    cpu.write(component + 0x74, impact.words(len(groups)))
    for index, members in enumerate(groups):
        item = prior.ENTRIES + index * 0x60
        owner = MEMBERS + index * 0x40
        cpu.write(item + 0x48, impact.words(owner, len(members)))
        if members:
            cpu.write(owner, bytes(members))
    regs = impact.run_until(cpu, PARENT)
    before = contact.frame(cpu, regs)
    assert contact.word(cpu, regs.rsp + 0x13c) == marker
    end = CHOSEN if groups else EMPTY
    sites, reads, stores = [], [], []
    leaf = None
    while regs.rip != end:
        if regs.rip == ENTRY:
            assert regs.rcx == setup.VICTIM and contact.word(cpu, regs.rsp + 4) == marker
            leaf, regs = observe_leaf(cpu, code, name, regs, RESUME, expected, restore=True)
            sites.extend(leaf['sites'])
            reads.extend(leaf['reads'])
            stores.extend(leaf['stores'])
            continue
        assert PARENT <= regs.rip < CHOSEN and len(sites) < 660, (name, hex(regs.rip))
        regs = trace_step(cpu, code, regs, sites, reads, stores)
    assert leaf and regs.rsp == before['gp'][4]
    count = contact.word(cpu, regs.rsp + 0x14)
    expected_count = 1 if expected >= 0 else len(groups)
    assert count == expected_count, (name, count, expected_count)
    selected = [contact.word(cpu, regs.rsp + 0x34 + n * 4) for n in range(count)]
    assert selected == ([expected] if expected >= 0 else list(range(len(groups))))
    row = dict(name=name, asset=asset, marker=marker, expected=expected, groups=groups,
               before=before, after=contact.frame(cpu, regs), exit=end, sites=sites, reads=reads,
               stores=stores, banks=banks_at_return(cpu, reads, stores, restore=False), selected=selected)
    return leaf, row


def capture_all(scratch):
    stock, models = report.local.stock_damage_reference(), setup.authored_models()
    donors = report.body_stage.force.ancestor.authored_donors()
    difficulty = report.body_stage.force.authored_difficulty()
    image = attribution.authenticate()['tu15']
    code = contact._Code(image, '.text')
    reference.authenticate(image, code, 'tu15')
    for start, end, digest in RANGES:
        assert contact.sha(image.read(start, end - start)) == digest
    assert code.at(0x1cd982).operands[0].imm == ENTRY
    payloads = {name: authored_cache(name) for name in DONORS}
    lockout = retained_lockout_grouping()
    allocation = prior.original_allocation()
    with contact.OriginalAudioCpu(image, scratch / 'original-biped-marker.elf', 0x27f, 0x1f80,
                                  full_regions(payloads), source_bank_bytes=0x20000) as cpu:
        stack = 0x101d000
        cpu.write(stack, impact.words(RETURN, 0xffffffff))
        cpu.prepare(ENTRY, stack, {'rcx': 0x12345678})
        sentinel, _ = observe_leaf(cpu, code, 'none_marker_bypasses_model_reads', cpu.registers(), RETURN, -1, False)
        captured = [capture(cpu, image, code, stock, case, models, donors, difficulty, allocation, payloads, lockout)
                    for case in CASES]
    leaves, parents = zip(*captured)
    assets = {name: {f'{datum:08x}': contact.sha(data) for datum, (_, _, data) in donor.items()}
              for name, donor in payloads.items()}
    return [sentinel, *leaves], parents, assets


def driver_source(death):
    selector = engine.function(death, binding.DECLARATION.rstrip())
    assert binding.BOUND in selector
    sign_extend = engine.function(death, 'std::uint32_t sign_extend(')
    parent = engine.function(death, 'static void run_1cd7f0(WorldState &s) {')
    stage = parent[parent.index('L1cd96f: '):parent.index('L1cd9c2: ')]
    assert 'run_186ad0(s);' in stage and 'select_all_component_rows(s);' in stage
    support = prior.prior.caller.reporting
    prefix = support.COMPARE_PREFIX.replace(
        prior.prior.caller.prior.binding.REPORTING_SETUP_HEADER.removeprefix('src/'), HEADER.removeprefix('src/'))
    prefix = selection.binding.INCLUDE + prefix
    prefix = prefix.replace('@OBSERVATIONS@', '').replace('@PROVIDERS@', '\n'.join((sign_extend, selector)))
    stage = 'std::uint32_t select_parent(WorldState &s) {\n' + stage + '''
    return 0x1cd9c2u;
L1cdb43:
    return 0x1cdb43u;
}
'''
    verifier = support.COMPARE_TAIL.split('void compare(', 1)[0]
    return prefix + stage + verifier + COMPARE


COMPARE = r'''
void compare(const json &row, bool parent, bool diagnostic) {
    Memory memory;
    for (const auto &bank : row.at("banks")) memory.banks.emplace(bank[0], unhex(bank[1]));
    const auto abi = load(row.at("before"));
    FpScope fp(*abi.floating_point);
    SourcePhysicsContactRuntimeServices services;
    SourcePhysicsContactRecordObserver observe;
    auto sites = json::array(), stores = json::array();
    std::uint32_t cursor{};
    const bool trace_active = false;
    constexpr std::uint32_t service_sites[] = {0x38846eu, 0x21f590u, 0x33b595u};
    if (diagnostic) {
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
    WorldState state{memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    if (parent) {
        if (select_parent(state) != row.at("exit")) throw std::runtime_error("Marker selection continuation differs");
    } else {
        run_186ad0(state);
    }
    check_frame(state.save(), row.at("after"), 3797);
    for (const auto &bank : row.at("banks"))
        if (memory.banks.at(bank[0]) != unhex(bank[2])) throw std::runtime_error("Marker selection final memory differs");
    if (diagnostic) {
        verify_trace(sites, row.at("sites"), "marker selection instructions");
        verify_trace(stores, row.at("stores"), "marker selection stores");
        verify_trace(memory.reads, row.at("reads"), "marker selection reads");
    } else if (cursor != row.at("sites").back()) {
        throw std::runtime_error("Marker selection cursor differs");
    }
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream stream(argv[1]);
    const auto input = json::parse(stream);
    for (const auto *phase : {"leaf", "parent"}) for (const auto &row : input.at(phase)) try {
        const bool parent = std::string_view(phase) == "parent";
        compare(row, parent, true);
        compare(row, parent, false);
    } catch (const std::exception &error) {
        std::cerr << phase << '/' << row.at("name") << ": " << error.what() << '\n';
        return 1;
    }
    std::cout << input.at("leaf").size() << " complete marker lookups, " << input.at("parent").size()
              << " composed Marine selections and matching quiet replays\n";
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    scope = parser.add_mutually_exclusive_group()
    scope.add_argument('--original-only', action='store_true')
    scope.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    release = prior.prior.prior.binding.UNIT
    paths = (release, HEADER, MOTION_DONOR, __file__, 'tools/native_biped_marker_selection_replacements.py',
             'tests/fixtures/biped_contact_impulse_original.provenance.json', *prior.SOURCES)
    pins = {path: contact.sha(Path(path).read_bytes()) for path in paths}
    checked = Path(release).read_text()
    candidate = binding.install(checked)
    assert binding.strip(candidate) == binding.strip(checked)
    results, commands = {}, []
    death_pins = None
    if not args.original_only:
        assert (candidate == checked) == args.production
        prior.prior.check_routes(candidate)
        death, death_pins = selection.selected_source(candidate, release if args.production else None, scratch)
        driver = scratch / 'compare-biped-marker.cpp'
        driver.write_text(driver_source(death))
        for compiler in ('g++', 'clang++'):
            command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                       '-Iinclude', '-Isrc', str(driver), '-o', str(scratch / compiler)]
            subprocess.run(command, check=True)
            commands.append(command)
    leaves, parents, assets = capture_all(scratch)
    if not args.original_only:
        fixture = scratch / 'marker-selection.json'
        fixture.write_text(json.dumps(dict(leaf=leaves, parent=parents)))
        for compiler in ('g++', 'clang++'):
            results[compiler] = subprocess.check_output([scratch / compiler, fixture], text=True).strip()
            print(results[compiler], flush=True)
    assert all(contact.sha(Path(name).read_bytes()) == digest for name, digest in pins.items()
               if name != prior.prior.prior.WORLD)
    public = lambda rows: [{key: value for key, value in row.items() if key != 'banks'} for row in rows]
    receipt = dict(passed=True, original_ranges=RANGES, authenticated_labels=assets, scratch=str(scratch),
                   source_pins=pins, death_source=death_pins, commands=commands, compiler_results=results,
                   canonical_candidate_sha256=contact.sha(candidate.encode()),
                   predecessor_sha256=contact.sha(binding.strip(candidate).encode()),
                   limits=['All tag definitions and node ranks are unchanged authored map data.',
                           'Marine member groups are declared. Lockout groups retain original admitted rows in order.',
                           'The explicit selector rank is declared at the actual B98B0 argument before child dispatch.',
                           'Composed cases stop before body application, or at the original empty return path.',
                           'Support E3708, different-root mass and live campaign delivery remain separate.'],
                   retained_large_artifacts=[], leaf=public(leaves), parent=public(parents))
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(receipt, indent=2) + '\n')
    print([(row['name'], row['selected']) for row in parents], flush=True)


if __name__ == '__main__':
    main()
