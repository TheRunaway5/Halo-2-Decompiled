#!/usr/bin/env python3
"""Compare B8050 with an original B3490 melee event in an active TU1.5 world."""

import argparse
import ctypes
from dataclasses import dataclass
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

from inspect_multiplayer import Cache
from native_frame_misc_replacements import body
import validate_native_melee_replication_tu15 as melee


contact, impact, action = melee.contact, melee.impact, melee.action
HEADER = 'src/gameplay/multiplayer/native_tu15_game_event_publisher_b8050.hpp'
CANONICAL = 'src/physics/physics_live_support_tu15_generated.cpp'
SOURCES = (HEADER, CANONICAL, 'tools/validate_native_game_event_publisher_tu15.py',
           'src/gameplay/multiplayer/native_tu15_game_event_router_b8180.hpp',
           'src/gameplay/multiplayer/native_tu15_peer_identity_lookup_877c0.hpp',
           'src/gameplay/multiplayer/native_tu15_game_event_packet_8f310.hpp',
           'src/gameplay/multiplayer/native_tu15_session_recipient_iterator_6a890.hpp',
           *melee.SOURCES)
ENTRY, RETURN, PACKET, ALLOCATE = 0xb8050, 0xb355b, 0x8f310, 0x8dc00
NET = 0x9200000
WORLD, DATA, ENTITIES, SESSION, CONNECTION, IDENTITIES, ROW, ALLOCATOR = (
    NET + offset for offset in (0x1000, 0x2000, 0xf000, 0x12000, 0x13000, 0x14000, 0x15000, 0x16000))
ATTACKER_ENTITY, TARGET_ENTITY, NONE = 0x0a180002, 0x0a180005, 0xffffffff
RANGES = {
    (ENTRY, 0xb8178): 'd32f30d2a159242b7731cc466e06a7b72184dc3ee5f137839e29a1bb3784e1d6',
    (0xafb30, 0xafb80): '25c63947cb3afd5c37f4353304b2958eebb2b455f10d8862279a4efe786871ce',
    (0xafb80, 0xafbd0): '82f5ccda5e1f6089d4a56056ec3cc48a92c8aedb66dcdcd86bb52780721488d2',
    (0x877c0, 0x8780d): '8ecc8d496d21f1a2c6dfabdbfaad6313604c9308378dafe277333554fd20fc55',
    (0x6a890, 0x6a8d9): '44e658a506eed3e6ed90b7a98c686e023277e1236eb65317ff060096e690b011',
    (PACKET, 0x8f497): '409f847028b6f7303fcf4d4fd98f5a0e76f67e3316271d96f3762fead06fd915',
}
BINDING = '''
    halo2::native_game_event_publisher_detail::EventPublisher{s}.run(
        [](auto &v) { run_877c0(v); },
        [](auto &v) { run_8f310(v); });
'''
COMPARE = contact.COMPARE.replace(
    '#include "gameplay/units/native_tu15_melee_contact.hpp"',
    '#include "gameplay/multiplayer/native_tu15_game_event_publisher_b8050.hpp"\n'
    '#include "gameplay/multiplayer/native_tu15_peer_identity_lookup_877c0.hpp"\n'
    '#include "gameplay/multiplayer/native_tu15_game_event_packet_8f310.hpp"')
COMPARE = COMPARE[:COMPARE.index('std::uint32_t select(WorldState &s)')] + r'''
struct ProviderBoundary { std::uint32_t entry; };
bool stop_at_packet_provider{};

void run_877c0(WorldState &s) {
    native_peer_identity_lookup_detail::PeerIdentityLookup{s}.run();
}

void run_8f310(WorldState &state) {
    if (stop_at_packet_provider) throw ProviderBoundary{0x8f310u};
    const auto unexpected = [](WorldState &) { throw std::runtime_error("Unexpected packet service"); };
    native_game_event_packet_detail::EventPacket{state}.run(
        [](WorldState &) { throw ProviderBoundary{0x8dc00u}; }, unexpected,
        [](WorldState &, std::uint32_t) { throw std::runtime_error("Unexpected event descriptor"); },
        unexpected, unexpected);
}

std::uint32_t select(WorldState &s, bool stop_at_packet) {
    stop_at_packet_provider = stop_at_packet;
    try {
        @INSTALLED@
    } catch (const ProviderBoundary &edge) {
        return edge.entry;
    }
    return 0xb355bu;
}
''' + COMPARE[COMPARE.index('unsigned compare(const json &fixture)'):]
COMPARE = (COMPARE.replace('select(state) !=', 'select(state, fixture.at("stop_at_packet")) !=')
           .replace('Melee grid exit', 'Publication exit')
           .replace('Melee contact', 'Publication')
           .replace('physical melee contacts', 'physical B8050 publication cases'))


@dataclass(frozen=True)
class Case:
    name: str
    mode: int
    exit: int = RETURN
    geometry: str = 'object'
    attacker_has_entity: bool = True
    ready_channel: bool = False
    peer_control: str | None = None
    empty_reference_control: bool = False


CASES = (
    Case('inactive_world', 0),
    Case('active_mode_four_empty_session', 4),
    Case('active_mode_five_empty_session', 5),
    Case('active_bsp_descriptor', 4, PACKET, geometry='surface'),
    Case('active_attacker_entity_absent', 4, attacker_has_entity=False),
    Case('active_ready_channel', 4, ALLOCATE, ready_channel=True),
    Case('excluded_peer_abi_control', 4, ready_channel=True, peer_control='match'),
    Case('unmatched_peer_abi_control', 4, ALLOCATE, ready_channel=True, peer_control='mismatch'),
    Case('empty_reference_abi_control', 4, PACKET, empty_reference_control=True),
)


def prepare_network(cpu, sizes, case):
    cpu.write(NET, bytes(0x16400))
    sizes[NET] = 0x16400
    cpu.write(0x4dc04c, impact.words(WORLD))
    cpu.write(WORLD, impact.words(CONNECTION, DATA, case.mode))
    cpu.write(DATA + 0x20a4, impact.words(ENTITIES))
    cpu.write(DATA + 0xb0ac + 8, impact.words(SESSION, ALLOCATOR))
    cpu.write(impact.UNIT + 0xd4, impact.words(ATTACKER_ENTITY if case.attacker_has_entity else NONE))
    for handle in (ATTACKER_ENTITY, TARGET_ENTITY):
        cpu.write(ENTITIES + 0x44 + (handle & 0x3ff) * 8, bytes([0 if case.mode == 5 else 4]))
    sizes[0x4dc04c] = 4
    if case.ready_channel:
        cpu.write(SESSION + 0x44, impact.words(ROW))
        cpu.write(ROW + 2, b'\x05')
        cpu.write(ROW + 0x10, impact.words(17))
        cpu.write(ROW + 0x1c, impact.words(9))
        cpu.write(ROW + 0x3c, impact.words(1))
        cpu.write(ROW + 0x75, b'\x01')
    if case.peer_control:
        players = contact.DYNAMIC + 0x27000
        cpu.write(players + 3 * 0x21c + 0x1a, struct.pack('<h', 1))
        cpu.write(0x4f54f0, impact.words(IDENTITIES))
        cpu.write(IDENTITIES + 9 * 6, bytes.fromhex('31525734ac19'))
        cpu.write(CONNECTION + 0x1c, impact.words(1 << 9))
        match = '31525734ac19' if case.peer_control == 'match' else '30525734ac19'
        cpu.write(CONNECTION + 0x24 + 9 * 6, bytes.fromhex(match))
        sizes[0x4f54f0] = 4


def packet_frame(cpu, frame, original_payload, case):
    resume, context, opcode, count, references, mask, size, payload, options = struct.unpack(
        '<9I', cpu.read(frame.rsp, 36))
    assert (resume, context, opcode, size, options) == (0xb816e, DATA + 0xb0ac, 0x17, 0x1c, 0)
    expected_mask = (NONE ^ (1 << 9)) if case.peer_control == 'match' else NONE
    assert mask == expected_mask and cpu.read(payload, size) == original_payload
    if case.empty_reference_control:
        assert count == 0 and references == 0
        entities = []
    else:
        assert count == 2
        entities = list(struct.unpack('<2I', cpu.read(references, 8)))
        assert entities == [ATTACKER_ENTITY, TARGET_ENTITY if case.geometry == 'object' else NONE]
    return dict(arguments=[resume, context, opcode, count, references, mask, size, payload, options],
                entity_references=entities, payload=original_payload.hex())


def original_trial(cpu, image, code, records, seed, case):
    sizes = melee.prepare_trial(cpu, image, code, records, seed, melee.Case(case.name, geometry=case.geometry))
    prepare_network(cpu, sizes, case)
    frame = impact.run_until(cpu, ENTRY)
    assert frame.rax == NONE and contact.word(cpu, frame.rsp + 4) == 0x17
    assert contact.word(cpu, frame.rsp + 8) == 2
    original_payload = cpu.read(contact.word(cpu, frame.rsp + 0x14), 0x1c)
    if case.peer_control:
        frame.rax = 0x8dae0003
        cpu.trace(13, 0, ctypes.addressof(frame))
    if case.empty_reference_control:
        cpu.write(frame.rsp + 8, impact.words(0))

    before = contact.frame(cpu, frame)
    initial = {at: cpu.read(at, size) for at, size in sizes.items()}
    sites, writes, packet, providers = [], [], None, []
    for _ in range(750):
        pc = frame.rip
        if pc == PACKET:
            packet = packet_frame(cpu, frame, original_payload, case)
        if pc in (RETURN, ALLOCATE) or (pc == PACKET and case.exit == PACKET):
            break
        assert any(lo <= pc < hi for lo, hi in RANGES), (case.name, hex(pc))
        if pc != 0x877ef or not sites or sites[-1] != pc:
            sites.append(pc)
        if pc in (0xafb30, 0xafb80, 0x877c0, PACKET, 0x6a890):
            providers.append(pc)
        pending = [(at, n, cpu.read(at, n).hex()) for at, n in contact.destinations(code.at(pc), frame)]
        frame = impact.step(cpu, frame, code)
        writes.extend([pc, at, old, cpu.read(at, n).hex()] for at, n, old in pending)
    assert frame.rip == case.exit, (case.name, hex(frame.rip))
    if frame.rip == ALLOCATE:
        assert contact.word(cpu, frame.rsp) == 0x8f3b2 and frame.rbx == ALLOCATOR
        assert contact.word(cpu, frame.rsp + 0x24) == 1 << 17
    if packet is None:
        assert case.mode == 0 or not case.attacker_has_entity
    return dict(name=case.name, exit=case.exit, stop_at_packet=case.exit == PACKET,
                declared_controls=[name for name, val in (('excluded_player', case.peer_control),
                                                           ('reference_count', case.empty_reference_control)) if val],
                packet=packet, original_providers=providers, before=before, after=contact.frame(cpu, frame),
                sites=sites, stores=writes,
                banks=[[at, raw.hex(), cpu.read(at, len(raw)).hex()] for at, raw in initial.items()])


def installed_source(scratch):
    output = scratch / 'native-live-support.cpp'
    command = [sys.executable, impact.SPECIALIZER, '--source', CANONICAL, '--output', str(output)]
    subprocess.run(command, cwd=contact.ROOT, check=True, stdout=subprocess.DEVNULL)
    text = output.read_text()
    receipt = json.loads(output.with_suffix('.operands.json').read_text())
    assert {'b8050', '877c0', '8f310', '6a890'} <= set(receipt['native_spatial_owners'])
    assert text.count('case 0xb8050u:run_b8050(s);break;') == 1
    assert text.count('case 0xb8050u:run_b8050(s);return;') == 1
    current = body(text, 'b8050')[0]
    native = current[current.index('{') + 1:current.index('\n    return;')].strip()
    assert native == BINDING.strip() and '0xb8169u' not in current
    actual = contact.sha(output.read_bytes())
    assert actual == receipt['specialized_sha256']
    return native, dict(specialized_sha256=actual, specialized_owner_sha256=contact.sha(current.encode()),
                        command=command, packet_owner=PACKET)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = {name: contact.sha((contact.ROOT / name).read_bytes()) for name in SOURCES}
    image = contact.Xbe(contact.NEW_DEFAULT)
    assert contact.sha(image.data) == contact.NEW_PIN
    assert all(contact.sha(image.read(lo, hi - lo)) == pin for (lo, hi), pin in (RANGES | melee.RANGES).items())
    code = contact._Code(image, '.text')
    cache = Cache(contact.ROOT / 'assets/disc/maps/lockout.map')
    assert contact.sha(cache.data) == melee.route.hit.reference.CACHE_PIN
    smg = next(tag for tag in cache.tags.values() if tag['group'] == 'weap' and tag['name'].endswith('\\smg\\smg'))
    records = {offset: bytes(cache.data[smg['offset'] + offset:smg['offset'] + offset + 16])
               for offset in (0x18c, 0x1bc, 0x1cc, 0x1dc, 0x1ec)}
    assert struct.unpack_from('<I', records[0x1bc], 4)[0] == 0xe28c0117
    cache.data.close()
    cache.stream.close()
    with contact.OriginalAudioCpu(image, scratch / 'original-melee.elf', 0x27f, 0x1f80,
                                  [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), (NET, 0x18000)]) as cpu:
        rows = [original_trial(cpu, image, code, records, index, case) for index, case in enumerate(CASES)]
    fixture = scratch / 'b8050-events.json'
    fixture.write_text(json.dumps(rows))
    binding, production = installed_source(scratch) if args.production else (BINDING.strip(), None)
    source = scratch / 'native-b8050.cpp'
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
                  ranges=[[lo, hi, pin] for (lo, hi), pin in RANGES.items()], original_action_root=action.ACTIONS,
                  original_replicated_melee_owner=melee.START, source_pins=sources,
                  commands=commands, compilers=compilers, production=production,
                  rows=[{k: v for k, v in row.items() if k not in ('before', 'after', 'banks')} for row in rows],
                  scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
