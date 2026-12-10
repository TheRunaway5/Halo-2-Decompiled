#!/usr/bin/env python3
"""Compare native melee hit-record staging from authentic TU1.5 action callers."""

import argparse
from dataclasses import dataclass
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

from inspect_multiplayer import Cache
from native_frame_misc_replacements import body
import validate_native_melee_action_tu15 as action
import validate_native_melee_contact_tu15 as contact
import validate_native_melee_damage_reference_tu15 as reference


impact = contact.impact
HEADER = 'src/gameplay/units/native_tu15_melee_hit_record.hpp'
PRIMARY, TARGET, SUBMIT, FINISH = 0xd1e3b, 0xd1e44, 0xd1f23, 0xd1f60
LOCAL, REPLICATED = 0xd2180, 0xb3490
RANGE_PIN = '6ddc0107fb7eebd6baec093b72fabb853990933e65b663ddf6c88fd4421645ca'
SOURCES = (HEADER, 'tools/validate_native_melee_hit_record_tu15.py', *reference.SOURCES)
COMPARE = contact.COMPARE.replace('native_tu15_melee_contact.hpp', 'native_tu15_melee_hit_record.hpp')
COMPARE = COMPARE[:COMPARE.index('std::uint32_t select(WorldState &s)')] + r'''
std::uint32_t select(WorldState &s, std::uint32_t entry) {
    if (entry == 0xd1e44u) goto Ld1e44;
    @INSTALLED@
    return 0xd1f23u;
Ld1f60:
    return 0xd1f60u;
}
''' + COMPARE[COMPARE.index('unsigned compare(const json &fixture)'):]
COMPARE = (COMPARE.replace('select(state) !=', 'select(state, fixture.at("entry")) !=')
           .replace('Melee grid exit', 'Hit-record staging exit')
           .replace('Melee contact', 'Hit-record staging')
           .replace('physical melee contacts', 'physical melee hit records'))
BINDING = '''
    if (!halo2::native_tu15_melee_hit_record::MeleeHitRecord{s}.has_primary()) goto Ld1f60;
Ld1e44:
    if (!halo2::native_tu15_melee_hit_record::MeleeHitRecord{s}.stage()) goto Ld1f60;
'''


@dataclass(frozen=True)
class Case:
    name: str
    seam: int = TARGET
    exit: int = SUBMIT
    edge: int = LOCAL
    strength: int = 127
    geometry: str = 'promoted'
    seat_flags: int | None = None
    suppress: int = 0
    modifier_control: float | None = None
    default_reference: bool = False
    replicated_mode: bool = False


CASES = (
    Case('weapon_without_target', exit=FINISH, edge=0, geometry='empty'),
    Case('local_zero', strength=0),
    Case('local_midpoint'),
    Case('local_maximum', strength=255),
    Case('direct_target', geometry='direct'),
    Case('surface_instance_descriptor', geometry='surface'),
    Case('no_damage_reference', seam=PRIMARY, exit=FINISH, edge=0),
    Case('unit_damage_fallback', seam=PRIMARY, default_reference=True),
    Case('attachment_allows_melee', seat_flags=0x800),
    Case('attachment_blocks_melee', seat_flags=0, exit=FINISH, edge=0),
    Case('caller_suppresses_submission', suppress=0x96, exit=FINISH, edge=0),
    Case('lower_clamp_abi_control', modifier_control=-1.25),
    Case('upper_clamp_abi_control', modifier_control=2.0),
    Case('replicated_authority', edge=REPLICATED, replicated_mode=True),
    Case('replicated_missing_player', edge=0, replicated_mode=True),
)


def snapshot(cpu, frame, code, sizes, case):
    before = contact.frame(cpu, frame)
    initial = {at: cpu.read(at, size) for at, size in sizes.items()}
    sites, stores = [], []
    while PRIMARY <= frame.rip < SUBMIT:
        pc = frame.rip
        assert len(sites) < 50
        sites.append(pc)
        writes = [(at, n, cpu.read(at, n).hex()) for at, n in contact.destinations(code.at(pc), frame)]
        frame = impact.step(cpu, frame, code)
        stores.extend([pc, at, old, cpu.read(at, n).hex()] for at, n, old in writes)
    assert frame.rip == case.exit, (case.name, hex(frame.rip), hex(case.exit))
    row = dict(name=case.name, entry=case.seam, exit=case.exit, before=before,
               after=contact.frame(cpu, frame), sites=sites, stores=stores,
               banks=[[at, raw.hex(), cpu.read(at, len(raw)).hex()] for at, raw in initial.items()])
    if stores:
        hit = frame.rsp + 0x74
        row['staged_record'] = cpu.read(hit, 0x1c).hex()
        row['declared_strength_bits'] = contact.word(cpu, frame.rsp + 0x19c)
        row['staged_strength_bits'] = contact.word(cpu, hit + 0x14)
        assert row['staged_strength_bits'] == {
            -1.25: 0, 2.0: 0x3f800000,
        }.get(case.modifier_control, row['declared_strength_bits'])
    return frame, row


def prepare_seat(cpu, sizes, flags):
    definition = contact.DYNAMIC + 0x24000
    seats = contact.DYNAMIC + 0x25000
    cpu.write(impact.UNIT + 0x1fc, struct.pack('<h', 1))
    cpu.write(contact.PARENT, impact.words(0x91a00011))
    cpu.write(contact.PARENT + 0xaa, b'\x01')
    cpu.write(impact.TAGS + 17 * 16 + 8, impact.words(definition))
    sizes[impact.TAGS] = 0x120
    cpu.write(definition + 0x1cc, impact.words(seats))
    seats_bytes = bytearray(0x160)
    struct.pack_into('<I', seats_bytes, 0xb0, flags)
    cpu.write(seats, seats_bytes)
    sizes[definition] = 0x1d0
    sizes[seats] = len(seats_bytes)


def prepare_game(cpu, case):
    settings = contact.DYNAMIC + 0x23000
    game = contact.DYNAMIC + 0x23500
    cpu.write(0x4ecc1c, impact.words(settings))
    cpu.write(settings + 0x150, impact.words(0))
    cpu.write(0x4f3218, impact.words(game))
    cpu.write(game + 0xc, bytes([4 if case.replicated_mode else 0]))
    if not case.replicated_mode:
        return
    # The original B1900 resolves this attacker to its live player when the
    # session is authoritative. B18B0 checks that player's signed binding.
    cpu.write(impact.UNIT + 0x248, impact.words(0xffffffff))
    if case.edge == REPLICATED:
        players = contact.DYNAMIC + 0x26000
        row = contact.DYNAMIC + 0x27000
        cpu.write(impact.UNIT + 0x13c, impact.words(0x8dae0000))
        cpu.write(0x4f54f4, impact.words(players))
        cpu.write(players + 0x44, impact.words(row))
        cpu.write(row + 0x28, struct.pack('<h', 1))


def original_trial(cpu, image, code, records, damage, seed, case):
    sizes, _ = impact.setup(cpu, image, code, seed, forward=(1, 0, 0), dims=(0, 0, 2.0))
    cpu.write(contact.PARENT + 0x64, struct.pack('<3f', -1, 0.25, 0.25))
    if case.geometry != 'empty':
        contact.static_geometry(cpu, image)
    if case.geometry not in ('empty', 'surface'):
        contact.dynamic_geometry(cpu, image, sizes, case.geometry)
    if case.seat_flags is not None:
        prepare_seat(cpu, sizes, case.seat_flags)
    prepare_game(cpu, case)
    for offset, pair in records.items():
        cpu.write(impact.WEAPON_TAG + offset, pair)
    if case.default_reference:
        cpu.write(impact.UNIT_TAG + 0x168, impact.words(damage))
    animation = 0x140005b4 if case.seam == PRIMARY else action.SEMANTIC
    cpu.write(impact.UNIT + 0x440 + 0x2c, impact.words(animation))
    cpu.write(impact.UNIT + 0x440 + 0x30, bytes([case.suppress, case.strength]))
    cpu.prepare(action.ACTIONS, action.STACK - seed % 4 * 4, {})
    try:
        if case.modifier_control is not None:
            frame = impact.run_until(cpu, impact.ENTRY)
            cpu.write(frame.rsp + 0x10, struct.pack('<f', case.modifier_control))
        frame = impact.run_until(cpu, case.seam)
        target = contact.word(cpu, frame.rsp + 0x18)
        assert target == {'promoted': impact.PARENT_DATUM, 'direct': contact.TARGET_DATUM,
                          'surface': 0xffffffff, 'empty': 0xffffffff}[case.geometry]
        instance, = struct.unpack('<h', cpu.read(frame.rsp + 0x2c, 2))
        if case.geometry in ('empty', 'surface'):
            assert (instance != -1) == (case.geometry == 'surface')
        frame, row = snapshot(cpu, frame, code, sizes, case)
        row['target_and_instance'] = [target, instance]
        if case.exit == SUBMIT:
            hit = frame.rsp + 0x74
            assert contact.word(cpu, hit) == target and frame.rbp == damage
            frame = impact.run_until(cpu, case.edge or FINISH)
            if case.edge == LOCAL:
                assert cpu.read(frame.rsp, 16) == impact.words(FINISH, impact.UNIT_DATUM, damage, hit)
            if case.edge == REPLICATED:
                assert cpu.read(frame.rsp, 8) == impact.words(0xd1f40, damage)
                assert frame.rsi == hit and frame.rdi == impact.UNIT_DATUM
            row['original_submission'] = dict(entry=frame.rip, hit_record_address=hit, target=target,
                                              damage_reference=damage)
    except RuntimeError as error:
        frame = cpu.registers()
        raise RuntimeError(f'{case.name}: original stopped at {frame.rip:#x}') from error
    return row


def installed_source(scratch):
    output = scratch / 'combat-production.cpp'
    command = [sys.executable, impact.SPECIALIZER, '--source', impact.CANONICAL, '--output', str(output)]
    subprocess.run(command, cwd=contact.ROOT, check=True, stdout=subprocess.DEVNULL)
    text = output.read_text()
    receipt = json.loads(output.with_suffix('.operands.json').read_text())
    assert {'d18c0', 'd1b89', 'd1cf8', 'd1e3b'} <= set(receipt['native_spatial_owners'])
    assert text.count('case 0xd18c0u:run_d18c0(s);break;') == 1
    owner = body(text, 'd18c0')[0]
    start = owner.index('\nLd1e3b:') + len('\nLd1e3b:')
    route = '    switch (halo2::native_tu15_melee_damage_routing::'
    end = (owner.index(route, start) if route in owner
           else owner.rindex('\n', start, owner.index('0xd1f23u', start)))
    assert all(site not in owner for site in ('0xd1e3bu', '0xd1e44u', '0xd1f21u'))
    binding = owner[start:end].strip()
    assert binding == BINDING.strip()
    actual = contact.sha(output.read_bytes())
    assert actual == receipt['specialized_sha256']
    return binding, dict(specialized_sha256=actual, specialized_owner_sha256=contact.sha(owner.encode()),
                         command=command, retained_exits=[SUBMIT, FINISH])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = {name: contact.sha((contact.ROOT / name).read_bytes()) for name in SOURCES}
    image = contact.Xbe(contact.NEW_DEFAULT)
    assert contact.sha(image.data) == contact.NEW_PIN and contact.sha(image.read(PRIMARY, SUBMIT - PRIMARY)) == RANGE_PIN
    code = contact._Code(image, '.text')
    cache = Cache(contact.ROOT / 'assets/disc/maps/lockout.map')
    assert contact.sha(cache.data) == reference.CACHE_PIN
    smg = next(tag for tag in cache.tags.values() if tag['group'] == 'weap' and tag['name'].endswith('\\smg\\smg'))
    records = {offset: bytes(cache.data[smg['offset'] + offset:smg['offset'] + offset + 16])
               for offset in (0x18c, 0x1bc, 0x1cc, 0x1dc, 0x1ec)}
    damage = struct.unpack_from('<I', records[0x1bc], 4)[0]
    assert damage == 0xe28c0117 and cache.tags[damage]['group'] == 'jpt!'
    cache.data.close()
    cache.stream.close()
    with contact.OriginalAudioCpu(image, scratch / 'original-melee.elf', 0x27f, 0x1f80,
                                  [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000)]) as cpu:
        rows = [original_trial(cpu, image, code, records, damage, seed, case) for seed, case in enumerate(CASES)]
    fixture = scratch / 'melee-hit-record.json'
    fixture.write_text(json.dumps(rows))
    binding, production = installed_source(scratch) if args.production else (BINDING.strip(), None)
    source = scratch / 'native-melee-hit-record.cpp'
    source.write_text(COMPARE.replace('@INSTALLED@', binding))
    compilers, commands = {}, []
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-Iinclude', '-Isrc', str(source), '-o', str(binary)]
        subprocess.run(command, cwd=contact.ROOT, check=True)
        compilers[compiler] = subprocess.check_output([binary, fixture], text=True).strip()
        commands.append(command)
        print(compilers[compiler], flush=True)
    assert all(contact.sha((contact.ROOT / path).read_bytes()) == pin for path, pin in sources.items())
    report = dict(passed=True, original_sha256=contact.NEW_PIN, reference_cpu='hardware Linux IA-32',
                  original_range=[PRIMARY, SUBMIT, RANGE_PIN], cache_sha256=reference.CACHE_PIN,
                  weapon=smg, damage_reference=damage, source_pins=sources, compilers=compilers, commands=commands,
                  original_action_root=action.ACTIONS, production=production,
                  rows=[{k: v for k, v in row.items() if k not in ('before', 'after', 'banks')} for row in rows],
                  scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
