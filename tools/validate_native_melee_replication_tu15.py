#!/usr/bin/env python3
"""Compare B3490 with original melee action frames and an actual B8050 handoff."""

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
import validate_native_melee_damage_routing_tu15 as route


contact, impact, action = route.contact, route.impact, route.action
HEADER = 'src/gameplay/units/native_tu15_melee_replication.hpp'
SOURCES = (HEADER, 'tools/validate_native_melee_replication_tu15.py', *route.SOURCES)
START, EVENT, EPILOGUE, RETURN = 0xb3490, 0xb8050, 0xb355b, 0xd1f40
PIN = '65ab0063943c2d3cd5a8212af7f633164b51088b211f5c223a401978ad480494'
RANGES = {(START, 0xb3561): PIN, **{r: p for r, p in route.RANGES.items() if r[0] != route.START}}
BINDING = '''
    halo2::native_tu15_melee_replication::MeleeReplication event{s};
    if (event.prepare()) dispatch(s, 0xb8050u, 0xb3556u, false);
    event.finish();
'''
COMPARE = contact.COMPARE.replace('native_tu15_melee_contact.hpp', 'native_tu15_melee_replication.hpp')
COMPARE = COMPARE[:COMPARE.index('std::uint32_t select(WorldState &s)')] + r'''
struct EventBoundary {};
void dispatch(WorldState &, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target != 0xb8050u || site != 0xb3556u || tail)
        throw std::runtime_error("Melee publication provider differs");
    throw EventBoundary{};
}

std::uint32_t select(WorldState &s, bool epilogue) {
    if (epilogue) {
        halo2::native_tu15_melee_replication::MeleeReplication{s}.finish();
        return 0xd1f40u;
    }
    try {
        @INSTALLED@
    } catch (const EventBoundary &) {
        return 0xb8050u;
    }
    return 0xd1f40u;
}
''' + COMPARE[COMPARE.index('unsigned compare(const json &fixture)'):]
COMPARE = (COMPARE.replace('select(state) !=', 'select(state, fixture.at("epilogue")) !=')
           .replace('Melee grid exit', 'Melee event exit')
           .replace('Melee contact', 'Melee replication')
           .replace('physical melee contacts', 'physical melee replication stages'))


@dataclass(frozen=True)
class Case:
    name: str
    edge: int = EVENT
    geometry: str = 'object'
    selector_one: str = 'direct'
    entity: int = 0x0a180005
    declared_empty_descriptor: bool = False
    provider_returns: bool = False


CASES = (
    Case('object_event', provider_returns=True),
    Case('bsp_descriptor_event', geometry='surface'),
    Case('selector_one_linked_player', selector_one='linked'),
    Case('selector_one_missing_player', edge=RETURN, selector_one='missing'),
    Case('selector_one_unbound_player', edge=RETURN, selector_one='unbound'),
    Case('object_has_no_replication_entity', edge=RETURN, entity=0xffffffff),
    Case('bsp_descriptor_absent_abi_control', edge=RETURN, geometry='surface', declared_empty_descriptor=True),
)


def prepare_trial(cpu, image, code, records, seed, case):
    sizes, _ = impact.setup(cpu, image, code, seed, forward=(1, 0, 0), dims=(0, 0, 2.0))
    cpu.write(contact.PARENT + 0x64, struct.pack('<3f', -1, 0.25, 0.25))
    contact.static_geometry(cpu, image)
    if case.geometry == 'object':
        contact.dynamic_geometry(cpu, image, sizes, 'promoted')
        cpu.write(contact.PARENT + 0xd4, impact.words(case.entity))
    mode = route.Case(case.name, 4, START, 'direct' if case.selector_one == 'direct' else 'linked')
    route.prepare_mode(cpu, sizes, mode)
    cpu.write(impact.UNIT + 0x24c, impact.words(0xffffffff))
    if case.selector_one in ('linked', 'unbound'):
        secondary = 0x8dc20005
        target = contact.DYNAMIC + 0x20000
        players = contact.DYNAMIC + 0x27000
        cpu.write(impact.UNIT + 0x24c, impact.words(contact.TARGET_DATUM))
        cpu.write(target + 0x13c, impact.words(secondary))
        cpu.write(players + 5 * 0x21c + 0x28, struct.pack('<h', -1 if case.selector_one == 'unbound' else 2))
        sizes[players] = 6 * 0x21c
    cpu.write(0x4db7c8, image.read(0x4db7c8, 4))
    sizes[0x4db7c8] = 4
    if case.provider_returns:
        # Original B8050 only admits world states 4 and 5. Declared inactive
        # world state reaches its natural return without an event allocation.
        world = contact.DYNAMIC + 0x29000
        cpu.write(0x4dc04c, impact.words(world))
        cpu.write(world, bytes(12))
        sizes[0x4dc04c] = 4
        sizes[world] = 12
    for offset, raw in records.items():
        cpu.write(impact.WEAPON_TAG + offset, raw)
    cpu.write(impact.UNIT + 0x440 + 0x30, bytes([0, 29 + seed * 17]))
    cpu.prepare(action.ACTIONS, action.STACK - seed % 4 * 4, {})
    return sizes


def snapshot(cpu, code, registers, sizes, name, *, epilogue=False):
    initial = {at: cpu.read(at, size) for at, size in sizes.items()}
    before = contact.frame(cpu, registers)
    sites, stores, children = [], [], []
    while registers.rip not in (EVENT, RETURN):
        pc = registers.rip
        assert len(sites) < 140 and any(low <= pc < high for low, high in RANGES), (name, hex(pc))
        sites.append(pc)
        if pc == 0xb18b0:
            assert registers.rdx == 1 and cpu.read(registers.rsp, 8) == impact.words(0xb349e, impact.UNIT_DATUM)
            children.append(dict(entry=pc, stack=cpu.read(registers.rsp, 8).hex(), edx=registers.rdx))
        if pc == 0xb1900:
            assert registers.rcx == impact.UNIT_DATUM
            assert cpu.read(registers.rsp, 8) == impact.words(0xb18cf, 1)
            children.append(dict(entry=pc, stack=cpu.read(registers.rsp, 12).hex(), ecx=registers.rcx))
        writes = [(at, n, cpu.read(at, n).hex()) for at, n in contact.destinations(code.at(pc), registers)]
        registers = impact.step(cpu, registers, code)
        stores.extend([pc, at, previous, cpu.read(at, n).hex()] for at, n, previous in writes)
    return registers, dict(name=name, epilogue=epilogue, exit=registers.rip,
                           before=before, after=contact.frame(cpu, registers),
                           sites=sites, stores=stores, original_authority_entries=children,
                           banks=[[at, raw.hex(), cpu.read(at, len(raw)).hex()] for at, raw in initial.items()])


def original_trial(cpu, image, code, records, damage, seed, case):
    sizes = prepare_trial(cpu, image, code, records, seed, case)
    registers = impact.run_until(cpu, START)
    hit_record = registers.rsi
    assert cpu.read(registers.rsp, 8) == impact.words(RETURN, damage) and registers.rdi == impact.UNIT_DATUM
    target = impact.PARENT_DATUM if case.geometry == 'object' else 0xffffffff
    assert contact.word(cpu, hit_record) == target
    if case.geometry == 'surface':
        assert contact.word(cpu, hit_record + 4) == 35 and contact.word(cpu, hit_record + 0xc) != 0xffffffff
        if case.declared_empty_descriptor:
            cpu.write(hit_record + 0xc, impact.words(0xffffffff))
    payload_source = cpu.read(hit_record, 0x1c)
    registers, observed = snapshot(cpu, code, registers, sizes, case.name)
    assert registers.rip == case.edge, (case.name, hex(registers.rip))
    observed['declared_empty_descriptor'] = case.declared_empty_descriptor
    rows = [observed]
    if case.edge == EVENT:
        arguments = struct.unpack('<7I', cpu.read(registers.rsp, 28))
        resume, event, count, references, size, payload, context = arguments
        assert (resume, event, count, size, context) == (EPILOGUE, 0x17, 2, 0x1c, contact.word(cpu, 0x4db7c8))
        assert cpu.read(references, 8) == impact.words(impact.UNIT_DATUM, target)
        expected = (impact.words(damage) + payload_source[4:0x12] + b'\0\0' +
                    payload_source[0x14:0x19] + b'\0\0\0')
        payload_bytes = cpu.read(payload, size)
        assert payload_bytes == expected
        observed['original_event'] = dict(arguments=list(arguments), attacker=impact.UNIT_DATUM, target=target,
                                          payload=payload_bytes.hex())
    if case.provider_returns:
        registers = impact.run_until(cpu, EPILOGUE)
        registers, finish = snapshot(cpu, code, registers, sizes, case.name + '_after_original_b8050', epilogue=True)
        assert registers.rip == RETURN
        rows.append(finish)
    return rows


def installed_source(scratch):
    output = scratch / 'combat-production.cpp'
    command = [sys.executable, impact.SPECIALIZER, '--source', impact.CANONICAL, '--output', str(output)]
    subprocess.run(command, cwd=contact.ROOT, check=True, stdout=subprocess.DEVNULL)
    text = output.read_text()
    receipt = json.loads(output.with_suffix('.operands.json').read_text())
    assert {'d1f23', 'b3490'} <= set(receipt['native_spatial_owners'])
    assert text.count('case 0xb3490u:run_b3490(s);break;') == 1
    current = body(text, 'b3490')[0]
    start = current.index('{') + 1
    end = current.index('\n    return;', start)
    binding = current[start:end].strip()
    assert binding == BINDING.strip() and '0xb3499u' not in current
    actual = contact.sha(output.read_bytes())
    assert actual == receipt['specialized_sha256']
    return binding, dict(specialized_sha256=actual, specialized_owner_sha256=contact.sha(current.encode()),
                         command=command, publication_provider=EVENT)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = {name: contact.sha((contact.ROOT / name).read_bytes()) for name in SOURCES}
    image = contact.Xbe(contact.NEW_DEFAULT)
    assert contact.sha(image.data) == contact.NEW_PIN
    assert all(contact.sha(image.read(lo, hi - lo)) == pin for (lo, hi), pin in RANGES.items())
    code = contact._Code(image, '.text')
    cache = Cache(contact.ROOT / 'assets/disc/maps/lockout.map')
    assert contact.sha(cache.data) == route.hit.reference.CACHE_PIN
    smg = next(tag for tag in cache.tags.values() if tag['group'] == 'weap' and tag['name'].endswith('\\smg\\smg'))
    records = {offset: bytes(cache.data[smg['offset'] + offset:smg['offset'] + offset + 16])
               for offset in (0x18c, 0x1bc, 0x1cc, 0x1dc, 0x1ec)}
    damage = struct.unpack_from('<I', records[0x1bc], 4)[0]
    assert damage == 0xe28c0117 and cache.tags[damage]['group'] == 'jpt!'
    cache.data.close()
    cache.stream.close()
    rows = []
    with contact.OriginalAudioCpu(image, scratch / 'original-melee.elf', 0x27f, 0x1f80,
                                  [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000)]) as cpu:
        for seed, case in enumerate(CASES):
            rows.extend(original_trial(cpu, image, code, records, damage, seed, case))
    fixture = scratch / 'melee-replication.json'
    fixture.write_text(json.dumps(rows))
    chosen, production = installed_source(scratch) if args.production else (BINDING.strip(), None)
    source = scratch / 'native-melee-replication.cpp'
    source.write_text(COMPARE.replace('@INSTALLED@', chosen))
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
                  original_ranges=[[lo, hi, pin] for (lo, hi), pin in RANGES.items()],
                  cache_sha256=route.hit.reference.CACHE_PIN, original_action_root=action.ACTIONS,
                  source_pins=sources, compilers=compilers, commands=commands, production=production,
                  rows=[{k: v for k, v in row.items() if k not in ('before', 'after', 'banks')} for row in rows],
                  scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
