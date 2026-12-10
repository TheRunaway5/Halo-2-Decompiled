#!/usr/bin/env python3
"""Compare the melee authority caller with the unchanged original provider chain."""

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
import validate_native_melee_hit_record_tu15 as hit


contact, impact, action = hit.contact, hit.impact, hit.action
HEADER = 'src/gameplay/units/native_tu15_melee_damage_routing.hpp'
SOURCES = (HEADER, 'src/gameplay/units/native_tu15_melee_authority.hpp',
           'tools/validate_native_melee_damage_routing_tu15.py', *hit.SOURCES)
START, FINISH, LOCAL, REPLICATED = hit.SUBMIT, hit.FINISH, hit.LOCAL, hit.REPLICATED
RANGES = {
    (START, FINISH): '03392c92513d1983e169e1d62d01cf763e7e4bfe270c1e73a8a3d981988ccff2',
    (0xb18b0, 0xb18fe): '905cd5efef6a52d25a234982f2a1b14b6c19a1fd5f7b549d5c96627611bd6e39',
    (0xb1900, 0xb19bd): 'd92e58bda71f2b27cb53e6119edf1377dad91b718cf71b02e1cb9be42314558c',
}
BINDING = '''
    switch (halo2::native_tu15_melee_damage_routing::MeleeDamageRouting{s}.prepare()) {
    case halo2::native_tu15_melee_damage_routing::Route::replicated:
        run_b3490(s);
        s.instruction_literal(0xd1f40u);
        break;
    case halo2::native_tu15_melee_damage_routing::Route::local:
        run_d2180(s);
        break;
    case halo2::native_tu15_melee_damage_routing::Route::none:
        break;
    }
'''
COMPARE = contact.COMPARE.replace('native_tu15_melee_contact.hpp', 'native_tu15_melee_damage_routing.hpp')
COMPARE = COMPARE[:COMPARE.index('std::uint32_t select(WorldState &s)')] + r'''
struct DeliveryBoundary { std::uint32_t address; };
void run_b3490(WorldState &) { throw DeliveryBoundary{0xb3490u}; }
void run_d2180(WorldState &) { throw DeliveryBoundary{0xd2180u}; }

std::uint32_t select(WorldState &s) {
    try {
        @INSTALLED@
    } catch (const DeliveryBoundary &edge) {
        return edge.address;
    }
    return 0xd1f60u;
}
''' + COMPARE[COMPARE.index('unsigned compare(const json &fixture)'):]
COMPARE = (COMPARE.replace('Melee grid exit', 'Melee authority exit')
           .replace('Melee contact', 'Melee authority')
           .replace('physical melee contacts', 'physical melee authority cases'))


@dataclass(frozen=True)
class Case:
    name: str
    mode: int
    edge: int
    player_source: str = 'absent'
    binding: int = 1
    target: str = 'object'
    allow_provider_return: bool = False


CASES = (
    Case('local_object', 0, LOCAL),
    Case('local_bsp_descriptor', 0, LOCAL, target='surface'),
    Case('mode_five_goes_local', 5, LOCAL),
    Case('mode_four_direct_player', 4, REPLICATED, 'direct', allow_provider_return=True),
    Case('mode_four_linked_player', 4, REPLICATED, 'linked'),
    Case('mode_four_missing_player', 4, FINISH),
    Case('mode_four_unbound_player', 4, FINISH, 'direct', -1),
    Case('mode_four_other_signed_binding', 4, REPLICATED, 'direct', -2),
)


def prepare_mode(cpu, sizes, case):
    game, players, rows = (contact.DYNAMIC + x for x in (0x23500, 0x26000, 0x27000))
    hit.prepare_game(cpu, hit.Case(case.name))
    cpu.write(game + 0xc, bytes([case.mode]))
    sizes[0x4f3218] = 4
    sizes[game] = 0x10
    if case.mode != 4:
        return
    player = 0x8dae0003
    cpu.write(impact.UNIT + 0x248, impact.words(0xffffffff))
    if case.player_source == 'absent':
        return
    if case.player_source == 'linked':
        cpu.write(impact.UNIT + 0x248, impact.words(impact.PARENT_DATUM))
        cpu.write(contact.PARENT + 0x13c, impact.words(player))
        sizes[contact.PARENT] = 0x140
    else:
        assert case.player_source == 'direct'
        cpu.write(impact.UNIT + 0x13c, impact.words(player))
    cpu.write(0x4f54f4, impact.words(players))
    cpu.write(players + 0x44, impact.words(rows))
    cpu.write(rows + (player & 0xffff) * 0x21c + 0x28, struct.pack('<h', case.binding))
    sizes[0x4f54f4] = 4
    sizes[players] = 0x48
    sizes[rows] = 4 * 0x21c
    if case.allow_provider_return:
        # B3490 can return naturally when the selected object has no network
        # entity. Its original selector-one authority check still runs.
        cpu.write(contact.PARENT + 0xd4, impact.words(0xffffffff))


def original_trial(cpu, image, code, records, damage, seed, case):
    sizes, _ = impact.setup(cpu, image, code, seed, forward=(1, 0, 0), dims=(0, 0, 2.0))
    cpu.write(contact.PARENT + 0x64, struct.pack('<3f', -1, 0.25, 0.25))
    contact.static_geometry(cpu, image)
    if case.target == 'object':
        contact.dynamic_geometry(cpu, image, sizes, 'promoted')
    prepare_mode(cpu, sizes, case)
    for offset, pair in records.items():
        cpu.write(impact.WEAPON_TAG + offset, pair)
    cpu.write(impact.UNIT + 0x440 + 0x30, bytes([0, 127]))
    cpu.prepare(action.ACTIONS, action.STACK - seed % 4 * 4, {})
    frame = impact.run_until(cpu, START)
    record = frame.rsp + 0x74
    target = impact.PARENT_DATUM if case.target == 'object' else 0xffffffff
    assert contact.word(cpu, record) == target and frame.rbp == damage
    if case.target == 'surface':
        assert contact.word(cpu, record + 4) == 35
    before = contact.frame(cpu, frame)
    initial = {at: cpu.read(at, size) for at, size in sizes.items()}
    sites, stores, child_frames = [], [], []
    while frame.rip not in (LOCAL, REPLICATED, FINISH):
        pc = frame.rip
        assert any(lo <= pc < hi for lo, hi in RANGES), (case.name, hex(pc))
        assert len(sites) < 100
        sites.append(pc)
        if pc == 0xb18b0:
            assert cpu.read(frame.rsp, 8) == impact.words(0xd1f32, impact.UNIT_DATUM) and frame.rdx == 0
            child_frames.append(dict(provider=pc, stack=cpu.read(frame.rsp, 8).hex(), selector=frame.rdx))
        if pc == 0xb1900:
            assert contact.word(cpu, frame.rsp) == 0xb18cf and frame.rcx == impact.UNIT_DATUM
            assert contact.word(cpu, frame.rsp + 4) == 0
            child_frames.append(dict(provider=pc, stack=cpu.read(frame.rsp, 12).hex(), attacker=frame.rcx))
        writes = [(at, n, cpu.read(at, n).hex()) for at, n in contact.destinations(code.at(pc), frame)]
        frame = impact.step(cpu, frame, code)
        stores.extend([pc, at, old, cpu.read(at, n).hex()] for at, n, old in writes)
    assert frame.rip == case.edge, (case.name, hex(frame.rip))
    if case.edge == LOCAL:
        assert cpu.read(frame.rsp, 16) == impact.words(FINISH, impact.UNIT_DATUM, damage, record)
    if case.edge == REPLICATED:
        assert cpu.read(frame.rsp, 8) == impact.words(0xd1f40, damage)
        assert frame.rsi == record and frame.rdi == impact.UNIT_DATUM
    row = dict(name=case.name, before=before, after=contact.frame(cpu, frame), exit=frame.rip,
               sites=sites, stores=stores, child_frames=child_frames, hit_record=cpu.read(record, 0x1c).hex(),
               banks=[[at, raw.hex(), cpu.read(at, len(raw)).hex()] for at, raw in initial.items()])
    if case.allow_provider_return:
        frame = impact.run_until(cpu, 0xd1f40)
        assert impact.step(cpu, frame, code).rip == FINISH
        row['original_replicated_return'] = [0xd1f40, FINISH]
    return row


def installed_source(scratch):
    output = scratch / 'combat-production.cpp'
    command = [sys.executable, impact.SPECIALIZER, '--source', impact.CANONICAL, '--output', str(output)]
    subprocess.run(command, cwd=contact.ROOT, check=True, stdout=subprocess.DEVNULL)
    text = output.read_text()
    receipt = json.loads(output.with_suffix('.operands.json').read_text())
    assert {'d18c0', 'd1b89', 'd1cf8', 'd1e3b', 'd1e44', 'd1f23'} <= set(receipt['native_spatial_owners'])
    assert text.count('case 0xd18c0u:run_d18c0(s);break;') == 1
    owner = body(text, 'd18c0')[0]
    start = owner.index('    switch (halo2::native_tu15_melee_damage_routing::')
    end = owner.index('\nLd1f60:', start)
    assert 'dispatch(s,target,0xd1f2du,false);' not in owner and '0xd1f5bu' not in owner
    binding = owner[start:end].strip()
    assert binding == BINDING.strip()
    actual = contact.sha(output.read_bytes())
    assert actual == receipt['specialized_sha256']
    return binding, dict(specialized_sha256=actual, specialized_owner_sha256=contact.sha(owner.encode()),
                         command=command, retained_owners=[LOCAL, REPLICATED, FINISH])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = {name: contact.sha((contact.ROOT / name).read_bytes()) for name in SOURCES}
    image = contact.Xbe(contact.NEW_DEFAULT)
    assert contact.sha(image.data) == contact.NEW_PIN
    assert all(contact.sha(image.read(begin, end - begin)) == pin for (begin, end), pin in RANGES.items())
    code = contact._Code(image, '.text')
    cache = Cache(contact.ROOT / 'assets/disc/maps/lockout.map')
    assert contact.sha(cache.data) == hit.reference.CACHE_PIN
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
    fixture = scratch / 'melee-damage-routing.json'
    fixture.write_text(json.dumps(rows))
    binding, production = installed_source(scratch) if args.production else (BINDING.strip(), None)
    source = scratch / 'native-melee-damage-routing.cpp'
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
                  original_ranges=[[start, end, pin] for (start, end), pin in RANGES.items()],
                  cache_sha256=hit.reference.CACHE_PIN, damage_reference=damage, original_action_root=action.ACTIONS,
                  source_pins=sources, compilers=compilers, commands=commands, production=production,
                  rows=[{k: v for k, v in row.items() if k not in ('before', 'after', 'banks')} for row in rows],
                  scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
