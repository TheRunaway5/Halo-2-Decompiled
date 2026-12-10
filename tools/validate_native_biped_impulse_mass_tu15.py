#!/usr/bin/env python3
"""Compare the different-root impulse scale on the original Marine call path."""

import argparse
import json
import os
from pathlib import Path
import struct
import subprocess

from inspect_multiplayer import Cache
import native_biped_impulse_mass_replacements as binding
import validate_native_biped_impulse_body_tu15 as body
import validate_native_biped_marker_selection_tu15 as marker


selection = body.selection
component = selection.prior
receiver = component.prior.prior
contact, impact, engine = body.contact, body.impact, body.engine
report, reference, setup, attribution = body.report, body.reference, body.setup, body.attribution
ENTRY, HANDOFF, RETURN = component.OTHER, component.CALL, body.EXIT
TAG_TABLE = component.POOL + 0x30000
GETTER = body.TABLES[5][1]
RANGES = (
    (ENTRY, HANDOFF, 'bbb84647c4f9ac65458a963fa9b00a491a635ff3780beb2a49607a295a105330'),
    (HANDOFF, body.ENTRY, '164e41ec727c5a4ed3510663bcd79cb3ac2d979704002635c71d324077172caa'),
    (component.PHANTOM, 0x1d9f06, component.RANGES[2][-1]),
    (GETTER, GETTER + 6, '21faa16607cb70438711aab3fa582829af50aa15d5946524996fc7aa8a8e4e6d'),
    *body.RANGES,
)
DONORS = {
    'marine': (0xeb580925, 'cdccac3f'),
    'warthog': (0xfdc91b91, '0000403f'),
    'turret': (0xfe4a1c12, '0000c03f'),
    'chief': (0xfb66192e, '9a99993f'),
    'banshee': (0xfd3a1b02, '0000a03f'),
    'cortana': (0xf3cd1195, '00000000'),
}
CASES = (
    ('root_reduces_point', 'marine', 'warthog', True, False, None),
    ('root_increases_point_and_secondary', 'marine', 'turret', True, True, None),
    ('root_reduces_secondary', 'marine', 'chief', False, True, None),
    ('no_vectors', 'marine', 'banshee', False, False, None),
    ('receiver_below_cutoff', 'cortana', 'warthog', True, True, None),
    ('receiver_at_cutoff', 'marine', 'warthog', True, True, '6f12833a'),
    ('receiver_unordered', 'marine', 'warthog', True, True, '0000c07f'),
    ('root_zeroes_both_vectors', 'marine', 'cortana', True, True, None),
)


def authored_definitions():
    cache = Cache(contact.ROOT / setup.CAIRO)
    try:
        assert contact.sha(cache.data) == setup.CAIRO_PIN
        index = cache.u(0x10)
        table = cache.u(index + 8) - (cache.u(index) - (index + 32))
        definitions = {}
        for name, (datum, scale) in DONORS.items():
            tag = cache.tags[datum]
            start, size = tag['offset'], tag['size']
            address = start + cache.magic
            row = table + (datum & 0xffff) * 16
            raw = bytes(cache.data[row:row + 16])
            payload = bytes(cache.data[start:start + size])
            assert raw[4:] == impact.words(datum, address, size)
            assert payload[0x14:0x18].hex() == scale
            definitions[name] = (datum, address, raw, payload)
        return definitions
    finally:
        cache.data.close()
        cache.stream.close()


def capture(cpu, image, code, stock, case, models, donors, difficulty, allocation, motion, pose, definitions):
    name, receiver_asset, root_asset, has_first, has_second, receiver_override = case
    component.prior.caller.prior.capture(cpu, image, code, stock, 'tu15', 0, name, None, models, donors, difficulty)
    child = impact.run_until(cpu, receiver.CHILD)
    root_component, _, attachment = component.declare_inputs(cpu, child, 'tu15', component.OTHER_ROOT, allocation)
    rows = contact.word(cpu, contact.word(cpu, 0x4ecbd0) + 0x44)
    receiver_object = contact.word(cpu, rows + (setup.VICTIM & 0xffff) * 12 + 8)
    root_object = contact.word(cpu, rows + (impact.UNIT_DATUM & 0xffff) * 12 + 8)
    for datum, address, raw, data in (definitions[receiver_asset], definitions[root_asset]):
        cpu.write(address, data)
        cpu.write(TAG_TABLE + (datum & 0xffff) * 16, raw)
    if receiver_override:
        cpu.write(definitions[receiver_asset][1] + 0x14, bytes.fromhex(receiver_override))
    first = contact.word(cpu, child.rsp + 0x10)
    assert first and contact.word(cpu, child.rsp + 0x14) == 0
    declared = {
        child.rsp + 0x10: first if has_first else 0,
        child.rsp + 0x14: first if has_second else 0,
        0x4f0414: TAG_TABLE,
        receiver_object: definitions[receiver_asset][0],
        root_object: definitions[root_asset][0],
        root_component + 0x70: component.ENTRIES,
        root_component + 0x74: 2,
        component.ENTRIES + 0x40: component.BODIES,
        component.ENTRIES + 0xa0: component.BODIES + 0x100,
        component.BODIES + 0x3c: body.MOTION,
        component.BODIES + 0x44: component.ISLANDS,
        body.MOTION: body.TABLES[5][0],
    }
    cpu.write(body.MOTION, bytes(0x110))
    cpu.write(body.MOTION + 0x80, pose[0])
    cpu.write(body.MOTION + 0xe0, pose[1])
    for offset, data in motion.items():
        cpu.write(body.MOTION + offset, data)
    cpu.write(component.BODIES + 0x40, b'\x00')
    cpu.write(component.BODIES + 0x140, b'\x01')
    cpu.write(component.ISLANDS + 0x29, b'\x01')
    for address, value in declared.items():
        cpu.write(address, impact.words(value))

    regs = impact.run_until(cpu, ENTRY)
    assert (regs.rbx, regs.rbp, regs.rdx, regs.rdi, regs.rsi) == (
        impact.UNIT_DATUM, setup.VICTIM, root_object, receiver_object, root_component)
    assert (contact.word(cpu, regs.rsp + 0x144), contact.word(cpu, regs.rsp + 0x148)) == (
        declared[child.rsp + 0x10], declared[child.rsp + 0x14])
    before = contact.frame(cpu, regs)
    sites, reads, stores, edges = [], [], [], []
    while regs.rip != HANDOFF:
        assert ENTRY <= regs.rip < HANDOFF and len(sites) < 45, (name, hex(regs.rip))
        regs = marker.trace_step(cpu, code, regs, sites, reads, stores)
    scaled = receiver_asset != 'cortana' and not receiver_override
    expected_stores = 3 * (has_first + has_second) if scaled else 0
    assert len(stores) == expected_stores and (0x1cd8e6 in sites) == scaled
    if root_asset == 'cortana':
        assert all(struct.unpack('<I', bytes.fromhex(new))[0] & 0x7fffffff == 0 for _, _, _, new in stores)
    mass = dict(name=name + '/scale', before=before, after=contact.frame(cpu, regs), mass_only=True,
                edges=[], sites=list(sites), reads=list(reads), stores=list(stores),
                banks=marker.banks_at_return(cpu, reads, stores, restore=True))

    entries = (component.PHANTOM, GETTER, *body.EXTERNAL)
    while regs.rip != RETURN:
        pc = regs.rip
        assert len(sites) < 500 and any(start <= pc < end for start, end, _ in RANGES), (name, hex(pc))
        if pc in entries:
            edges.append([pc, contact.word(cpu, regs.rsp), regs.rcx])
        regs = marker.trace_step(cpu, code, regs, sites, reads, stores)
    assert edges[0][:2] == [component.PHANTOM, component.RETURN]
    targets = {item[0] for item in edges}
    # Original TU1.5 applies the admitted row itself, including both motion vtable branches.
    assert (0x324f80 in targets, 0x324e60 in targets) == (has_first, has_second), (name, edges)
    changed = [pc for pc, address, old, new in stores if body.MOTION <= address < body.MOTION + 0x110 and old != new]
    if root_asset != 'cortana':
        assert not has_first or {0x324fb0, 0x325094} <= set(changed), (name, changed)
        assert not has_second or {0x324e73, 0x324e7d} <= set(changed), (name, changed)
    whole = dict(name=name + '/caller_return', before=before, after=contact.frame(cpu, regs), edges=edges,
                 sites=sites, reads=reads, stores=stores, banks=marker.banks_at_return(cpu, reads, stores, False),
                 declared_words={**attachment, **declared}, changed_motion_sites=changed,
                 receiver_override=receiver_override)
    return (mass, whole)


def capture_all(scratch):
    stock, models = report.local.stock_damage_reference(), setup.authored_models()
    donors = report.body_stage.force.ancestor.authored_donors()
    difficulty = report.body_stage.force.authored_difficulty()
    image = attribution.authenticate()['tu15']
    code = contact._Code(image, '.text')
    reference.authenticate(image, code, 'tu15')
    assert image.read(0x46a180, 4).hex() == '6f12833a'
    for start, end, digest in RANGES:
        actual = contact.sha(image.read(start, end - start))
        assert actual == digest, (hex(start), hex(end), actual)
    table = body.TABLES[5][0]
    table_data = image.read(table, 0x74)
    assert table_data[0x18:0x1c] == impact.words(GETTER)
    definitions = authored_definitions()
    pages = [(address & ~0xfff, (address + len(data) + 0xfff) & ~0xfff)
             for _, address, _, data in definitions.values()]
    regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *setup.REGIONS, (0x80513000, 0x2000),
               (component.POOL, 0x20000), (TAG_TABLE, 0x20000)]
    pages.extend((start, start + size) for start, size in regions)
    regions = [(start, end - start) for start, end in component.prior.caller.compact_extents(pages)]
    allocation, motion = component.original_allocation(), body.motion_donor()
    with contact.OriginalAudioCpu(image, scratch / 'original-biped-impulse-scale.elf', 0x27f, 0x1f80,
                                  regions, source_bank_bytes=0x20000) as cpu:
        pose = body.original_pose(cpu, image)
        cases = [capture(cpu, image, code, stock, case, models, donors, difficulty, allocation, motion, pose, definitions)
                 for case in CASES]
    return [row for pair in cases for row in pair], {
        'cairo_map': setup.CAIRO_PIN,
        'motion_vtable': contact.sha(table_data),
        'definitions': {name: dict(datum=datum, address=address, sha256=contact.sha(data), scale=DONORS[name][1])
                        for name, (datum, address, _, data) in definitions.items()},
    }


def driver_source(death, world, impulse, force, phantom):
    driver = body.driver_source(death, world, impulse, force)
    parent = engine.function(death, 'static void run_1cd7f0(WorldState &s) {')
    start = next(line for line in parent.splitlines(keepends=True) if '0x1cd8acu' in line)
    mass = parent[parent.index(start):parent.index(binding.CONTINUE)]
    assert binding.BOUND in mass
    selected = engine.source_line(death, 'std::uint32_t selected(')
    phantom_query = engine.function(phantom, 'void run_1d9ec0(MathState &s) {')
    assert 'native_phantom_island_detail::query_component' in phantom_query
    guards = '\n'.join(f'void run_{key}(ObservedWorldState &) {{ throw std::runtime_error("Unreached {key}"); }}'
                       for key in ('1d9f10', '186ad0'))
    funcs = '\n'.join((selected, phantom_query, guards,
                       'void apply_scale(ObservedWorldState &s) {', mass, '}',
                       'void apply_caller(ObservedWorldState &s) {', parent[parent.index(start):]))
    driver = (binding.INCLUDE + selection.binding.INCLUDE +
              '#include "' + component.PHANTOM_HEADER.removeprefix('src/') + '"\n' + driver)
    driver = driver.replace('void compare(const json &row, bool diagnostic) {',
                            funcs + '\nvoid compare(const json &row, bool diagnostic) {', 1)
    driver = driver.replace('        case 0x1d92c0u: {', '''        case 0x1d9ec0u: {
            observe_edge(frame.gp, call.target);
            MathState phantom{bank, observer, services, image};
            phantom.load(frame);
            run_1d9ec0(phantom);
            frame = phantom.save();
            return;
        }
        case 0x1d92c0u: {''', 1)
    return driver.replace('    apply_body_rows(state);', '''    if (row.value("mass_only", false)) apply_scale(state);
    else apply_caller(state);''', 1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    parser.add_argument('--original-only', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    canonical = Path(receiver.binding.UNIT)
    release = canonical.read_text()
    candidate = binding.install(release)
    assert binding.strip(candidate) == binding.strip(release)
    sources = (str(canonical), binding.HEADER, 'tools/native_biped_impulse_mass_replacements.py', __file__,
               'tools/validate_native_biped_impulse_body_tu15.py', 'tools/validate_native_biped_marker_selection_tu15.py',
               body.IMPULSE_UNIT, body.PHANTOM_FORCE, body.VELOCITY, body.POINT, body.LINEAR,
               body.POSE_SOURCE, body.POSE_PROVENANCE, body.binding.HEADER, body.binding.ACTIVATION_KEYS, *component.SOURCES)
    pins = {name: contact.sha(Path(name).read_bytes()) for name in sources}
    selected = {}
    commands, outputs = [], {}
    if not args.original_only:
        assert (candidate == release) == args.production
        component.prior.check_routes(candidate)
        death, selected['death_cycle'] = selection.selected_source(candidate, str(canonical) if args.production else None, scratch)
        world, selected['world'] = component.select_native(component.prior.WORLD_UNIT, scratch)
        impulse, selected['impulse'] = component.select_native(body.IMPULSE_UNIT, scratch)
        driver = scratch / 'compare-biped-impulse-scale.cpp'
        driver.write_text(driver_source(death, world, impulse, Path(body.PHANTOM_FORCE).read_text(),
                                        Path(component.PHANTOM_UNIT).read_text()))
        for compiler in ('g++', 'clang++'):
            command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                       '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-Iinclude', '-Isrc',
                       str(driver), body.binding.ACTIVATION_KEYS, '-o', str(scratch / compiler)]
            subprocess.run(command, check=True)
            commands.append(command)

    rows, donors = capture_all(scratch)
    if not args.original_only:
        fixture = scratch / 'scale-impulse.json'
        fixture.write_text(json.dumps(rows))
        for compiler in ('g++', 'clang++'):
            outputs[compiler] = subprocess.check_output([scratch / compiler, fixture], text=True).strip()
            print(compiler, outputs[compiler], flush=True)
    assert all(contact.sha(Path(name).read_bytes()) == pin for name, pin in pins.items())
    result = dict(passed=True, scratch=str(scratch), source_pins=pins, original_ranges=RANGES, donors=donors,
                  installed=args.production, selected=selected, predecessor_sha256=contact.sha(binding.strip(candidate).encode()),
                  candidate_sha256=contact.sha(candidate.encode()), compiler_results=outputs, commands=commands,
                  retained_large_artifacts=[],
                  limits=['The authored definition scalars feed the original different-root branch on the captured Marine damage caller.',
                          'The attachment and active body links, optional vector controls and identity pose are private test inputs.',
                          'Two additional receiver controls use the exact cutoff and a quiet NaN in the private definition bank.',
                          'Native comparisons begin at the scaled branch entry and reach the original Phantom and Marine caller return.',
                          'Composed live campaign or vehicle-seat delivery remains unverified.'],
                  cases=[{k: v for k, v in row.items() if k != 'banks'} for row in rows])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(result, indent=2) + '\n')
    print([(row['name'], len(row['stores']), len(row['edges'])) for row in rows], flush=True)


if __name__ == '__main__':
    main()
