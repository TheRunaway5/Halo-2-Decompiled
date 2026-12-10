#!/usr/bin/env python3
"""Compare the installed melee contact selector with genuine TU1.5 ray results."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

import validate_native_bsp_surface_query_tu15 as surface
import validate_native_camera_collision_ray_tu15 as camera
import validate_native_melee_impact_tu15 as impact
from native_frame_misc_replacements import body
from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, ROOT,
    Xbe, _Code, destinations, frame,
)


HEADER = 'src/gameplay/units/native_tu15_melee_contact.hpp'
SOURCES = (HEADER, impact.HEADER, impact.CANONICAL, impact.SPECIALIZER,
           'tools/native_frame_misc_replacements.py', 'tools/validate_native_melee_contact_tu15.py',
           'tools/validate_native_melee_impact_tu15.py', 'tools/validate_native_melee_action_tu15.py',
           'tools/validate_native_bsp_surface_query_tu15.py', 'tools/validate_native_bsp_segment_query_tu15.py',
           'tools/validate_native_camera_collision_ray_tu15.py', 'tools/validate_native_camera_collision_regions_tu15.py',
           'tools/validate_native_campaign_menu_local_users_tu15.py', 'tools/original_audio_cpu.py',
           'src/physics/runtime/physics_world_runtime_internal.hpp', 'src/physics/runtime/physics_contact_runtime_internal.hpp')

SELECTION, NEXT_COLUMN, NEXT_ROW, NEXT_DAMAGE = 0xd1b89, 0xd1ab5, 0xd1aa0, 0xd1cf8
PARENT = impact.PARENT
TARGET_DATUM = 0xa654002d
STATIC, DYNAMIC, SOURCE_BASE = 0x9000000, 0x9100000, 0x1000000
RANGE_PIN = '87b4128f43250f1c83ad3dc7fa0512d2465de314b1eb75f541262fe466a1f7ef'


def sha(data):
    return hashlib.sha256(data).hexdigest()


def word(cpu, address):
    return struct.unpack('<I', cpu.read(address, 4))[0]


def relocate(raw, address):
    result = bytearray(raw)
    for at in range(0, len(result) - 3, 4):
        value, = struct.unpack_from('<I', result, at)
        if SOURCE_BASE <= value < SOURCE_BASE + len(result):
            struct.pack_into('<I', result, at, address + value - SOURCE_BASE)
    return result


def fill_surface(data, geometry_offset):
    for i, (y, z) in enumerate(((0, 0), (1, 0), (1, 1), (0, 1))):
        struct.pack_into('<3f', data, geometry_offset + 0x2800 + 16 * i, 0.0, y, z)
    for i in range(2):
        struct.pack_into('<h', data, geometry_offset + 0x1800 + 8 * i + 6, 0)


def static_geometry(cpu, image):
    seed = surface.cases(image)[326]
    assert seed['name'] == 'bsp_326_1e6e80_p0_a2_w1' and seed['banks'][0]['address'] == SOURCE_BASE
    data = relocate(bytes.fromhex(seed['banks'][0]['before']), STATIC)
    struct.pack_into('<I', data, 0x104, STATIC + 0x600)
    struct.pack_into('<4f', data, 0x800, 1, 0, 0, 0)
    struct.pack_into('<H', data, 0x600, 0)
    data[0x602:0x608] = bytes.fromhex('000080ffffff')
    struct.pack_into('<BBH', data, 0x900, 0, 1, 0)
    fill_surface(data, 0)
    layout = {
        0x4ecc10: impact.words(STATIC + 0x100), 0x4ecc0c: impact.words(0x1008e40),
        0x1008e40: impact.words(1, 0x1008e60, 1, STATIC + 0x800),
        0x1008e60: bytes.fromhex('0000000080000080'),
        impact.WORLD + 0x10: impact.words(0x1008d00), 0x1008d00: bytes(64),
        impact.WORLD + 0x30: impact.words(0x1008d40), 0x1008d40: bytes(64),
        impact.WORLD + 0xa0: impact.words(0x1008d80),
        0x1008d80: bytes(0x70) + b'\xff' + bytes(0x3f),
        0x4eabb0: impact.words(0x1008e30), 0x1008e30: impact.words(0xffffffff),
    }
    cpu.write(STATIC, data)
    for address, value in layout.items():
        cpu.write(address, value)
    return sha(data)


def dynamic_geometry(cpu, image, ranges, parent_mode):
    fixture = camera.cases(image)[36]
    assert fixture['name'] == 'collision_ray_36_count2_scale3f800000_flags1'
    geom = relocate(bytes.fromhex(fixture['banks'][0]['before']), DYNAMIC)
    fill_surface(geom, 0x10000)
    cpu.write(DYNAMIC, geom)

    target, definition, model = (DYNAMIC + address for address in (0x20000, 0x21000, 0x21200))
    matrices = bytearray(geom[0x5000:0x5000 + 156])
    for i in range(3):
        # Move the collider ahead of the static plane, preserving the model's
        # genuine inverse transform and collision response.
        struct.pack_into('<f', matrices, i * 52 + 40, -0.5)
    row = bytearray(0x400)
    struct.pack_into('<I', row, 0, 0xaaa0000e)
    parent = impact.PARENT_DATUM if parent_mode == 'promoted' else 0xffffffff
    struct.pack_into('<3I', row, 0xc, 0xffffffff, 0xffffffff, parent)
    row[0xaa] = 0 if parent_mode == 'direct' else 2
    struct.pack_into('<h', row, 0x116, 0x300)
    struct.pack_into('<h', row, 0x11a, 0x240)
    row[0x300:0x300 + len(matrices)] = matrices
    cpu.write(target, row)
    cpu.write(PARENT + 0xaa, b'\0')
    ranges[target] = len(row)
    cpu.write(impact.OBJECT_ROWS + 45 * 12, impact.words(0x00020000, 0, target))
    ranges[impact.OBJECT_ROWS] += 12
    for index, address in ((14, definition), (15, model), (16, DYNAMIC + 0x100)):
        cpu.write(impact.TAGS + index * 16 + 8, impact.words(address))
    cpu.write(definition + 0x38, impact.words(0xaaa1000f))
    cpu.write(model + 0xc, impact.words(0xaaa20010))
    cpu.write(model + 0x5c, impact.words(model + 0x100))
    cpu.write(model + 0x70, impact.words(2, DYNAMIC + 0x800))
    cpu.write(model + 0x110, struct.pack('<H', 7))
    cpu.write(0x1008e30, impact.words(0xcac00000))
    pool, member = DYNAMIC + 0x22000, DYNAMIC + 0x22100
    cpu.write(0x4eabb4, impact.words(pool))
    cpu.write(pool + 0x24, impact.words(0x20))
    cpu.write(pool + 0x44, impact.words(member))
    node = bytearray(0x20)
    struct.pack_into('<3I', node, 0, 0, TARGET_DATUM, 0xffffffff)
    struct.pack_into('<4f', node, 0x10, -0.5, 0.25, 0.25, 0.75)
    cpu.write(member, node)
    return sha(geom)


def result_slice(cpu, code, registers, ranges, name):
    before, initial = frame(cpu, registers), {at: cpu.read(at, size) for at, size in ranges.items()}
    sites, stores = [], []
    for _ in range(84):
        pc = registers.rip
        if pc in (NEXT_COLUMN, NEXT_ROW, NEXT_DAMAGE):
            break
        assert SELECTION <= pc < NEXT_DAMAGE
        sites.append(pc)
        pending = [(at, n, cpu.read(at, n).hex()) for at, n in destinations(code.at(pc), registers)]
        registers = impact.step(cpu, registers, code)
        stores.extend([pc, at, old, cpu.read(at, n).hex()] for at, n, old in pending)
    assert registers.rip in (NEXT_COLUMN, NEXT_ROW, NEXT_DAMAGE)
    return registers, dict(name=name, before=before, after=frame(cpu, registers), exit=registers.rip,
                           sites=sites, stores=stores,
                           banks=[[at, raw.hex(), cpu.read(at, len(raw)).hex()] for at, raw in initial.items()])


def original_trial(cpu, image, code, name, case_seed, parent_mode):
    ranges, _ = impact.setup(cpu, image, code, case_seed, forward=(1, 0, 0), dims=(0, 0, 2.0))
    cpu.write(PARENT + 0x64, struct.pack('<3f', -1, 0.25, 0.25))
    settings = DYNAMIC + 0x23000
    cpu.write(0x4ecc1c, impact.words(settings))
    cpu.write(settings + 0x150, impact.words(0))
    pins = {}
    if parent_mode != 'empty':
        pins['static_bsp'] = static_geometry(cpu, image)
    if parent_mode in ('promoted', 'direct', 'orphan'):
        pins['posed_model_bsp'] = dynamic_geometry(cpu, image, ranges, parent_mode)

    rows = []
    for index in range(25):
        edge = impact.run_until(cpu, impact.CAST_OWNER)
        args = struct.unpack('<7I', cpu.read(edge.rsp, 28))
        assert args[:2] == (SELECTION, 0x2480000f) and args[4] == impact.UNIT_DATUM
        result = impact.run_until(cpu, SELECTION)
        contact = args[-1]
        kind, fraction = struct.unpack('<II', cpu.read(contact, 8))
        expected_kind = {'empty': 0, 'surface': 1, 'promoted': 4, 'direct': 4, 'orphan': 4}[parent_mode]
        assert kind == expected_kind and (result.rax & 0xff) == bool(kind)
        if kind in (1, 4):
            expected_fraction = 0.25 if kind == 4 else 0.50
            assert fraction == struct.unpack('<I', struct.pack('<f', expected_fraction))[0]
        if kind == 4:
            assert word(cpu, contact + 0x40) == TARGET_DATUM
        registers, row = result_slice(cpu, code, result, ranges, f'{name}_ray_{index}')
        candidate = word(cpu, registers.rsp + 0x18)
        material = struct.unpack('<h', cpu.read(registers.rsp + 0x14, 2))[0]
        expected_target = impact.PARENT_DATUM if parent_mode == 'promoted' else (TARGET_DATUM if kind == 4 else 0xffffffff)
        assert candidate == expected_target
        assert material == (-1 if kind == 0 else (0 if kind == 1 else 7))
        row['positive'] = dict(kind=kind, fraction_bits=fraction, candidate=candidate, material=material,
                               original_provider=impact.CAST_OWNER, context=parent_mode)
        rows.append(row)
    assert registers.rip == NEXT_DAMAGE
    # The action fixture declares absent response tags. Let the original
    # complete its selector and return through the real action callback.
    returned = impact.run_until(cpu, impact.ACTION_RESUME)
    assert (returned.rax & 0xff) == 1
    return rows, pins


COMPARE = COMPARE_PREFIX.replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"',
    '#include "gameplay/units/native_tu15_melee_contact.hpp"').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;', '') + r'''
using physics_world_runtime_detail::WorldState;
using physics_world_runtime_detail::FpScope;

std::uint32_t select(WorldState &s) {
    @INSTALLED@
    return 0xd1cf8;
Ld1ab5:
    return 0xd1ab5;
Ld1aa0:
    return 0xd1aa0;
}

unsigned compare(const json &fixture) {
    Memory memory;
    for (const auto &bank : fixture.at("banks")) memory.banks.emplace(bank.at(0), unhex(bank.at(1)));
    auto stores = json::array(), sites = json::array();
    SourcePhysicsContactRecordObserver observe = [&](const auto &store) {
        stores.push_back(json::array({store.instruction, store.address, hex(store.before), hex(store.written)}));
    };
    SourcePhysicsContactRuntimeServices services;
    services.instruction = [&](auto site) { sites.push_back(site); };
    const auto &before = fixture.at("before");
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = before.at("gp").get<decltype(abi.gp)>();
    abi.eflags = before.at("flags");
    abi.x87_status = before.at("fp")[1];
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{before.at("fp")[0], before.at("fp")[2]};
    const auto xmm = unhex(before.at("xmm"));
    std::memcpy(abi.xmm.data(), xmm.data(), xmm.size());
    FpScope fp(*abi.floating_point);
    WorldState state{memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    if (select(state) != fixture.at("exit")) throw std::runtime_error("Melee grid exit differs");
    if (sites != fixture.at("sites") || stores != fixture.at("stores")) {
        const auto &expected = fixture.at("stores");
        for (std::size_t i = 0; i < std::min(stores.size(), expected.size()); ++i)
            if (stores.at(i) != expected.at(i))
                throw std::runtime_error("Melee contact store differs at " + std::to_string(i) + " " +
                                         expected.at(i).dump() + " " + stores.at(i).dump());
        throw std::runtime_error("Melee contact instructions or stores differ");
    }
    check_frame(state.save(), fixture.at("after"), 0xed5u);
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(2))) throw std::runtime_error("Melee contact bank differs");
    return stores.size();
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream stream(argv[1]);
    const auto rows = json::parse(stream);
    unsigned writes = 0;
    for (const auto &row : rows) try {
        writes += compare(row);
    } catch (const std::exception &error) {
        std::cerr << row.at("name") << ": " << error.what() << '\n';
        return 1;
    }
    std::cout << rows.size() << " physical melee contacts and " << writes << " ordered stores match\n";
}
'''


def installed_source(scratch):
    output = scratch / 'combat-production.cpp'
    command = [sys.executable, impact.SPECIALIZER, '--source', impact.CANONICAL, '--output', str(output)]
    subprocess.run(command, cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
    text = output.read_text()
    receipt = json.loads(output.with_suffix('.operands.json').read_text())
    assert {'d18c0', 'd1b89'} <= set(receipt['native_spatial_owners'])
    assert text.count('case 0xd18c0u:run_d18c0(s);break;') == 1
    owner = body(text, 'd18c0')[0]
    start = owner.index('halo2::native_tu15_melee_contact::MeleeContact{s}.select();')
    end = owner.index('\n', owner.index('NextRay::finished: break;', start))
    end = owner.index('}', end) + 1
    assert '0xd1b89u' not in owner and '0xd1cd4u' not in owner
    return COMPARE.replace('@INSTALLED@', owner[start:end]), dict(
        specialized_sha256=sha(output.read_bytes()), specialized_owner_sha256=sha(owner.encode()), command=command,
        same_d18c0_public_entry=True, retained_damage_selection=NEXT_DAMAGE)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = {name: sha((ROOT / name).read_bytes()) for name in SOURCES}
    image = Xbe(NEW_DEFAULT)
    assert sha(image.data) == NEW_PIN and sha(image.read(SELECTION, NEXT_DAMAGE - SELECTION)) == RANGE_PIN
    code = _Code(image, '.text')
    rows, shapes = [], {}
    cases = ('empty', 'surface', 'promoted', 'direct', 'orphan')
    with OriginalAudioCpu(image, scratch / 'original-melee.elf', 0x27f, 0x1f80,
                          [(STATIC, 0x6000), (DYNAMIC, 0x30000)]) as cpu:
        for index, kind in enumerate(cases):
            result, shapes[kind] = original_trial(cpu, image, code, kind, index, kind)
            rows.extend(result)
    fixture = scratch / 'melee-contacts.json'
    fixture.write_text(json.dumps(rows))
    native, production = installed_source(scratch)
    source = scratch / 'melee-contact-production.cpp'
    source.write_text(native)
    compilers, commands = {}, []
    for compiler in ('g++', 'clang++'):
        executable = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-Iinclude', '-Isrc', str(source), '-o', str(executable)]
        subprocess.run(command, cwd=ROOT, check=True)
        compilers[compiler] = subprocess.check_output([executable, fixture], text=True).strip()
        commands.append(command)
        print(compilers[compiler], flush=True)
    assert all(sha((ROOT / name).read_bytes()) == pin for name, pin in sources.items())
    report = dict(passed=True, original_sha256=NEW_PIN, reference_cpu='hardware Linux IA-32',
                  original_range=[SELECTION, NEXT_DAMAGE, RANGE_PIN], original_action_root=0xe8d80,
                  original_impact_callback=0xec620, exact_collision_owner=impact.CAST_OWNER,
                  original_completed_parent_runs=list(cases), declared_geometry_sha256=shapes,
                  production=production, source_pins=sources, native_source_sha256=sha(source.read_bytes()),
                  compilers=compilers, commands=commands,
                  rows=[dict(name=row['name'], exit=row['exit'], sites=len(row['sites']), stores=len(row['stores']),
                             **row['positive']) for row in rows], scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
