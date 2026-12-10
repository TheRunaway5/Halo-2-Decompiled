#!/usr/bin/env python3
"""Compare the call-free motion impulse methods and their DeathCycle callers."""

import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

import native_isotropic_motion_impulse_replacements as binding
import validate_native_biped_impulse_body_tu15 as prior


contact, impact, engine = prior.contact, prior.impact, prior.engine
report, reference, setup, attribution = prior.report, prior.reference, prior.setup, prior.attribution
MOTION = prior.MOTION
VECTOR, POINT = MOTION + 0x300, MOTION + 0x340
ENTRY_POINT, ENTRY_SECONDARY, RETURN = 0x323c80, 0x323e00, 0x3000000
HEADER = binding.HEADER
RANGES = (
    (ENTRY_POINT, 0x323d0e, '69a0e694642ce9bdb3d96a44ce2a17f12a8c1f61ce8222da202adf4a510298da'),
    (ENTRY_SECONDARY, 0x323e2d, 'd3bc835e368ab5ba7e3e6544e171d4b675084ef184fed61fb8af578b10f4d5f1'),
)


def original_motion_inputs(cpu, image):
    rotation, _ = prior.original_pose(cpu, image)
    stack = 0x101d000
    cpu.write(MOTION, bytes(0x110))
    # This is the kind-2 initialization tranche inherited by the kind-3
    # constructor. Keep its actual zeroed +D0 accumulator intact.
    cpu.prepare(0x31b944, stack, {'rsi': MOTION})
    impact.run_until(cpu, 0x31b9ac)
    assert contact.word(cpu, MOTION) == prior.TABLES[2][0]
    accumulator = cpu.read(MOTION + 0xd0, 16)
    # The actual isotropic-inertia setter consumes its three diagonal
    # entries from the matrix previously produced by original 37C5D0.
    cpu.write(prior.ROTATION, rotation)
    cpu.write(stack, impact.words(RETURN, prior.ROTATION))
    cpu.prepare(0x323c10, stack, {'rcx': MOTION})
    result = impact.run_until(cpu, RETURN)
    assert result.rsp == stack + 8
    inertia = cpu.read(MOTION + 0x10, 4)
    assert inertia == image.read(0x46a0d0, 4)
    return {**prior.motion_donor(), 0x10: inertia, 0xd0: accumulator}


def original_marine_vectors(cpu, image, code):
    stock, models = report.local.stock_damage_reference(), setup.authored_models()
    donors = report.body_stage.force.ancestor.authored_donors()
    difficulty = report.body_stage.force.authored_difficulty()
    prior.prior.prior.caller.prior.capture(cpu, image, code, stock, 'tu15', 0, 'motion_donor',
                                          None, models, donors, difficulty)
    kernel = impact.run_until(cpu, prior.prior.prior.prior.CHILD)
    point, impulse = (contact.word(cpu, kernel.rsp + offset) for offset in (0xc, 0x10))
    assert point and impulse and contact.word(cpu, kernel.rsp + 0x14) == 0
    return cpu.read(point, 12) + bytes(4), cpu.read(impulse, 12) + bytes(4)


def mount_motion(cpu, motion, kind):
    cpu.write(MOTION, bytes(0x110))
    cpu.write(MOTION, impact.words(prior.TABLES[kind][0]))
    for offset, raw in motion.items():
        cpu.write(MOTION + offset, raw)


def capture_direct(cpu, code, name, kind, target, motion, vectors, alignment):
    mount_motion(cpu, motion, kind)
    point, impulse = vectors
    cpu.write(VECTOR, impulse)
    cpu.write(POINT, point)
    args = [VECTOR, POINT] if target == ENTRY_POINT else [VECTOR]
    if name.endswith('alias'):
        # The point is read after the first velocity store. Exercise a real
        # alias while keeping the original body bytes rather than a model value.
        assert target == ENTRY_POINT
        args[1] = MOTION + 0x40
    if name.endswith('repeat'):
        assert target == ENTRY_SECONDARY
        first_stack = 0x101dfb0
        cpu.write(first_stack, impact.words(RETURN, *args))
        cpu.prepare(target, first_stack, {'rcx': MOTION})
        assert impact.run_until(cpu, RETURN).rsp == first_stack + 8
        assert cpu.read(MOTION + 0xdc, 4) == b'\x00\x00\x80\x3f'
    stack = 0x101e000 + alignment * 4
    cpu.write(stack - 0x30, bytes([0xa5]) * 0x30)
    cpu.write(stack, impact.words(RETURN, *args))
    saved = {'rcx': MOTION, 'rax': 0x12345678, 'rdx': 0x19283746, 'rbx': 0x00c0ffee,
             'rbp': 0x11223344, 'rsi': 0x12000080, 'rdi': 0x22000090}
    cpu.prepare(target, stack, saved)
    regs = cpu.registers()
    before = contact.frame(cpu, regs)
    span = next(row for row in RANGES if row[0] == target)
    sites, reads, stores = [], [], []
    while regs.rip != RETURN:
        pc = regs.rip
        assert len(sites) < 64 and span[0] <= pc < span[1], (name, hex(pc))
        op = code.at(pc)
        assert not op.mnemonic.startswith('call')
        sites.append(pc)
        reads.extend([pc, address, size, cpu.read(address, size).hex()]
                     for address, size in report.read_operands(op, regs))
        pending = [(address, width, cpu.read(address, width).hex())
                   for address, width in contact.destinations(op, regs)]
        regs = impact.step(cpu, regs, code)
        stores.extend([pc, address, old, cpu.read(address, width).hex()] for address, width, old in pending)
    assert regs.rsp == stack + 4 * (len(args) + 1) and regs.rbp == saved['rbp']
    output = [pc for pc, address, old, new in stores if MOTION <= address < MOTION + 0x110 and old != new]
    expected = ((0x323cb0, 0x323d04) if target == ENTRY_POINT else (0x323e13,) if name.endswith('repeat')
                else (0x323e13, 0x323e1d))
    assert tuple(output) == expected, (name, output)
    if target == ENTRY_SECONDARY:
        assert cpu.read(MOTION + 0xdc, 4) == b'\x00\x00\x80\x3f'
    extents = [(address, address + width) for _, address, width, _ in reads]
    extents.extend((address, address + len(bytes.fromhex(old))) for _, address, old, _ in stores)
    extents = prior.prior.prior.caller.compact_extents(extents)
    final = {start: cpu.read(start, end - start) for start, end in extents}
    for _, address, old, _ in reversed(stores):
        cpu.write(address, bytes.fromhex(old))
    banks = [[start, cpu.read(start, end - start).hex(), final[start].hex()] for start, end in extents]
    return dict(name=name, kind=kind, target=target, before=before, after=contact.frame(cpu, regs),
                sites=sites, reads=reads, stores=stores, banks=banks, changed_motion_sites=output)


def capture_direct_cases(scratch):
    image = attribution.authenticate()['tu15']
    code = contact._Code(image, '.text')
    reference.authenticate(image, code, 'tu15')
    for start, end, digest in RANGES:
        assert contact.sha(image.read(start, end - start)) == digest
    for kind in (2, 3):
        table, getter = prior.TABLES[kind]
        assert image.read(table + 0x18, 4) == impact.words(getter)
        assert image.read(table + 0x60, 4) == impact.words(ENTRY_POINT)
        assert image.read(table + 0x70, 4) == impact.words(ENTRY_SECONDARY)
    regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *setup.REGIONS,
               (0x80513000, 0x2000), (prior.prior.POOL, 0x20000)]
    with contact.OriginalAudioCpu(image, scratch / 'isotropic-motion-original.elf', 0x27f, 0x1f80,
                                  regions, source_bank_bytes=0x20000) as cpu:
        motion = original_motion_inputs(cpu, image)
        vectors = original_marine_vectors(cpu, image, code)
        rows = []
        for kind in (2, 3):
            for alignment, (name, target) in enumerate((('point', ENTRY_POINT), ('point_alias', ENTRY_POINT),
                    ('secondary', ENTRY_SECONDARY), ('secondary_repeat', ENTRY_SECONDARY))):
                rows.append(capture_direct(cpu, code, f'kind_{kind}_{name}', kind, target, motion, vectors, alignment))
    return rows, dict(motion={f'{key:#x}': raw.hex() for key, raw in motion.items()},
                      point=vectors[0].hex(), impulse=vectors[1].hex())


def capture_composed_cases(scratch):
    stock, models = report.local.stock_damage_reference(), setup.authored_models()
    donors = report.body_stage.force.ancestor.authored_donors()
    difficulty = report.body_stage.force.authored_difficulty()
    image = attribution.authenticate()['tu15']
    code = contact._Code(image, '.text')
    reference.authenticate(image, code, 'tu15')
    for start, end, digest in (*RANGES, *prior.RANGES):
        assert contact.sha(image.read(start, end - start)) == digest
    allocation = prior.prior.original_allocation()
    regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *setup.REGIONS,
               (0x80513000, 0x2000), (prior.prior.POOL, 0x20000)]
    with contact.OriginalAudioCpu(image, scratch / 'isotropic-motion-composed.elf', 0x27f, 0x1f80,
                                  regions, source_bank_bytes=0x20000) as cpu:
        pose = prior.original_pose(cpu, image)
        motion = original_motion_inputs(cpu, image)
        rows = []
        for kind in (2, 3):
            for name in ('point_provider', 'secondary_provider', 'point_and_secondary'):
                row = prior.capture(cpu, image, code, stock, name, kind, models, donors, difficulty, allocation,
                                    motion, pose, RANGES)
                row['name'] = f'kind_{kind}_{name}'
                rows.append(row)
    return rows, dict(motion={f'{key:#x}': raw.hex() for key, raw in motion.items()},
                      original_caller='real Marine impulse, 1CD9C2 through B98E0')


def direct_driver():
    support = prior.prior.prior.caller.reporting
    prefix = support.COMPARE_PREFIX.replace(
        prior.prior.prior.caller.prior.binding.REPORTING_SETUP_HEADER.removeprefix('src/'), HEADER.removeprefix('src/'))
    prefix = prefix.replace('@OBSERVATIONS@', '').replace('@PROVIDERS@', '')
    prefix = prefix.replace('    void write(std::uint32_t address, std::span<const std::byte> bytes) override {',
        '    void read_vector(std::uint32_t p, std::span<std::byte,16> bytes) const override { read(p, bytes); }\n\n'
        '    void write(std::uint32_t address, std::span<const std::byte> bytes) override {', 1)
    verifier = support.COMPARE_TAIL.split('void compare(', 1)[0]
    return prefix + verifier + DIRECT_COMPARE


DIRECT_COMPARE = r'''
void compare(const json &row) {
    Memory memory;
    for (const auto &bank : row.at("banks")) memory.banks.emplace(bank[0], unhex(bank[1]));
    const auto abi = load(row.at("before"));
    FpScope fp(*abi.floating_point);
    SourcePhysicsContactRuntimeServices services;
    auto sites = json::array(), stores = json::array();
    const SourcePhysicsContactRecordObserver observe = [&](const auto &store) {
        stores.push_back(json::array({store.instruction, store.address, hex(store.before), hex(store.written)}));
    };
    services.instruction = [&](auto site) { memory.pc = site; sites.push_back(site); };
    for (const auto &read : row.at("reads")) memory.observed_reads.push_back(read[0]);
    WorldState state{memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    namespace native = halo2::native_tu15_isotropic_motion_impulse;
    native::MotionImpulse impulse{state};
    if (row.at("target") == native::point_entry) impulse.apply_point();
    else if (row.at("target") == native::secondary_entry) impulse.accumulate_secondary();
    else throw std::runtime_error("Unknown source motion method");
    check_frame(state.save(), row.at("after"), row.at("target") == native::point_entry ? 3797 : 3781);
    verify_trace(sites, row.at("sites"), "motion instructions");
    verify_trace(memory.reads, row.at("reads"), "motion reads");
    auto expected_stores = json::array();
    for (const auto &store : row.at("stores")) {
        const auto old = store[2].get<std::string>(), updated = store[3].get<std::string>();
        if (old.size() != 32) { expected_stores.push_back(store); continue; }
        const auto address = store[1].get<std::uint32_t>();
        expected_stores.push_back(json::array({store[0], address, old.substr(0, 16), updated.substr(0, 16)}));
        expected_stores.push_back(json::array({store[0], address + 8, old.substr(16), updated.substr(16)}));
    }
    verify_trace(stores, expected_stores, "motion stores");
    for (const auto &bank : row.at("banks"))
        if (memory.banks.at(bank[0]) != unhex(bank[2])) throw std::runtime_error("Motion final memory differs");
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream stream(argv[1]);
    const auto rows = json::parse(stream);
    for (const auto &row : rows) try { compare(row); }
    catch (const std::exception &error) {
        std::cerr << row.at("name") << ": " << error.what() << '\n';
        return 1;
    }
    std::cout << rows.size() << " call-free motion cases returned through the original ABI\n";
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    scope = parser.add_mutually_exclusive_group()
    scope.add_argument('--composed', action='store_true')
    scope.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    composed = args.composed or args.production
    release = prior.prior.prior.prior.binding.UNIT
    paths = (HEADER, __file__, prior.POSE_SOURCE, prior.POSE_PROVENANCE,
             'src/physics/runtime/native_tu15_packed_sse.hpp')
    if composed:
        paths += (release, prior.binding.HEADER, prior.binding.ACTIVATION_KEYS,
                  prior.IMPULSE_UNIT, prior.PHANTOM_FORCE, prior.POINT, prior.LINEAR, prior.VELOCITY,
                  'tools/validate_native_biped_impulse_body_tu15.py',
                  'tools/native_isotropic_motion_impulse_replacements.py', *prior.prior.SOURCES)
    pins = {path: contact.sha(Path(path).read_bytes()) for path in paths}
    if composed:
        checked = Path(release).read_text()
        candidate = binding.install(checked)
        assert binding.strip(candidate) == binding.strip(checked)
        assert (candidate == checked) == args.production
        prior.prior.prior.check_routes(candidate)
        death, death_pins = prior.selection.selected_source(candidate, release if args.production else None, scratch)
        world, world_pins = prior.prior.select_native(prior.prior.prior.WORLD_UNIT, scratch)
        impulse, impulse_pins = prior.prior.select_native(prior.IMPULSE_UNIT, scratch)
        cpp = prior.driver_source(death, world, impulse, Path(prior.PHANTOM_FORCE).read_text())
        rows, inputs = capture_composed_cases(scratch)
        sources = [prior.binding.ACTIVATION_KEYS]
    else:
        death_pins = world_pins = impulse_pins = None
        cpp = direct_driver()
        rows, inputs = capture_direct_cases(scratch)
        sources = []
    fixture, driver = scratch / 'isotropic-motion.json', scratch / 'compare-isotropic-motion.cpp'
    fixture.write_text(json.dumps(rows))
    driver.write_text(cpp)
    results, commands = {}, []
    for compiler in ('g++', 'clang++'):
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-Iinclude', '-Isrc',
                   str(driver), *sources, '-o', str(scratch / compiler)]
        subprocess.run(command, check=True)
        results[compiler] = subprocess.check_output([scratch / compiler, fixture], text=True).strip()
        commands.append(command)
        print(results[compiler], flush=True)
    assert all(contact.sha(Path(name).read_bytes()) == digest for name, digest in pins.items()
               if name != prior.prior.prior.prior.WORLD)
    scopes = ('Selected DeathCycle calls through B98E0.' if composed else
              'The two entry points return without nested calls.')
    receipt = dict(passed=True, scopes=scopes, death_source=death_pins, world_source=world_pins,
                   impulse_source=impulse_pins,
                   source_pins=pins, original_ranges=RANGES, original_motion_inputs=inputs,
                   commands=commands, compiler_results=results, scratch=str(scratch), retained_large_artifacts=[],
                   cases=[{key: value for key, value in row.items() if key != 'banks'} for row in rows])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(receipt, indent=2) + '\n')


if __name__ == '__main__':
    main()
