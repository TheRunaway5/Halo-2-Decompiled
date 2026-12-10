#!/usr/bin/env python3
"""Verify original melee packet allocation and payload handoff against production C++."""

import argparse
import json
import os
from pathlib import Path
import struct
import subprocess

from inspect_multiplayer import Cache
from native_frame_misc_replacements import body
import validate_native_melee_event_record_tu15 as record


publisher, melee, contact, impact, action = record.publisher, record.melee, record.contact, record.impact, record.action
PAYLOAD, PUBLISH = 0x8eef0, 0x8dd30
SOURCES = (*record.SOURCES, 'tools/validate_native_melee_event_payload_tu15.py',
           'src/gameplay/multiplayer/native_tu15_game_event_descriptor.hpp')
RANGES = ((PAYLOAD, 0x8ef55, '8723c3f7ce4071ee5b8048599817f09c8d0ff46db1ec5d0181d8a603039b02cd'),
          (0xa5e80, 0xa5e83, '01cb47d078b4841b8408ec4fe278efa83115c6f6e101972987507d2b2b57dcf0'))
REPEAT_SITES = (0x8ef3e, 0x8ef45)

COMPARE = record.COMPARE.replace(
    '#include "gameplay/multiplayer/native_tu15_game_event_allocation.hpp"',
    '#include "gameplay/multiplayer/native_tu15_game_event_allocation.hpp"\n'
    '#include "gameplay/multiplayer/native_tu15_game_event_packet_8f310.hpp"')
COMPARE = COMPARE.replace('@INSTALLED@', r'''
struct PublicationBoundary {};
void run_8dd30(WorldState &) { throw PublicationBoundary{}; }
void run_8dc80(WorldState &) { throw std::runtime_error("Unexpected payload allocation failure"); }
@INSTALLED@
''')
COMPARE = COMPARE.replace('    run_8dc00(s);\n    return 0x8f3b2u;', r'''
    try {
        run_8f310(s);
    } catch (const PublicationBoundary &) {
        return 0x8dd30u;
    }
    throw std::runtime_error("Packet returned without the expected publication call");
'''.strip('\n'))
COMPARE = COMPARE.replace('services.instruction = [&](auto site) { sites.push_back(site); };', r'''
    services.instruction = [&](auto site) {
        if ((site == 0x8ef3eu || site == 0x8ef45u) && !sites.empty() && sites.back() == site)
            return;
        sites.push_back(site);
    };
'''.strip())
COMPARE = COMPARE.replace('physical melee record allocations', 'physical melee payload handoffs')


def warm_payload_allocator(cpu):
    cpu.write(record.SETUP_STACK, impact.words(record.HOST_RETURN))
    cpu.prepare(0x85e30, record.SETUP_STACK, dict(rdi=28))
    address = impact.run_until(cpu, record.HOST_RETURN).rax
    assert record.ARENA + 0x1000 <= address < record.ARENA + 0x40000
    assert contact.word(cpu, record.WRAPPER + 4) == 2
    return address


def enter_original_packet(cpu, image, code, records, seed, geometry):
    case = publisher.Case('melee_' + geometry, 4, publisher.ALLOCATE, geometry=geometry, ready_channel=True)
    sizes = melee.prepare_trial(cpu, image, code, records, seed, melee.Case(case.name, geometry=geometry))
    publisher.prepare_network(cpu, sizes, case)
    totals = record.DIRECTORY + 0x200
    cpu.write(record.SETUP_STACK, impact.words(record.HOST_RETURN, totals))
    cpu.prepare(0x85e70, record.SETUP_STACK, dict(rax=record.DIRECTORY, rcx=totals + 4))
    impact.run_until(cpu, record.HOST_RETURN)
    assert contact.word(cpu, record.DIRECTORY + 0xe4) == 0x485fd0
    assert contact.word(cpu, 0x485fd0) == 0x45ddc8
    assert contact.word(cpu, 0x45ddc8 + 0x10) == 0xa5e80
    cpu.write(publisher.DATA + 0xb0ac + 0x10, impact.words(record.DIRECTORY))
    cpu.prepare(action.ACTIONS, action.STACK - seed % 4 * 4, {})
    frame = impact.run_until(cpu, publisher.ENTRY)
    original = cpu.read(contact.word(cpu, frame.rsp + 0x14), 0x1c)
    frame = impact.run_until(cpu, publisher.PACKET)
    packet = publisher.packet_frame(cpu, frame, original, case)
    sizes.update({record.FS: 0x1000, record.ARENA: 0x40000, record.WRAPPER: 0x1000,
                  0x4e5458: 4, 0x460a64: 0x54, 0x46f220: 1, 0x485fd0: 4, 0x45ddc8: 0x14})
    return frame, sizes, packet


def capture(cpu, image, code, records, seed, geometry):
    frame, sizes, packet = enter_original_packet(cpu, image, code, records, seed, geometry)
    before = contact.frame(cpu, frame)
    initial = {at: cpu.read(at, size) for at, size in sizes.items()}
    sites, stores, allocations = [], [], []
    event = None
    for _ in range(3000):
        pc = frame.rip
        if pc == PUBLISH:
            break
        if pc == record.METHOD:
            stack = list(struct.unpack('<4I', cpu.read(frame.rsp, 16)))
            assert frame.rcx == record.ALLOCATOR and stack in ([0x8dc15, 44, 0, 0], [0x8ef06, 28, 0, 0])
            allocations.append(dict(entry=pc, receiver=frame.rcx, stack=stack))
        if pc in (0x8dc15, 0x8ef06):
            assert contact.word(cpu, record.FS) == 0xffffffff
            allocations[-1]['return'] = frame.rax
        if pc == PAYLOAD:
            event = frame.rbx
            assert frame.rax == 28 and contact.word(cpu, frame.rsp) == 0x8f426
            assert cpu.read(contact.word(cpu, frame.rsp + 4), 28).hex() == packet['payload']
        op = code.at(pc)
        if pc not in REPEAT_SITES or not sites or sites[-1] != pc:
            sites.append(pc)
        if pc in REPEAT_SITES:
            destinations = [(frame.rdi, 4 if pc == 0x8ef3e else 1)] if frame.rcx else []
        else:
            destinations = record.destination_addresses(op, frame)
        changed = [(at, width, cpu.read(at, width).hex()) for at, width in destinations]
        frame = impact.step(cpu, frame, code)
        stores.extend([pc, at, old, cpu.read(at, width).hex()] for at, width, old in changed)

    assert frame.rip == PUBLISH and event == frame.rsi
    assert [call['stack'][1] for call in allocations] == [44, 28]
    assert all(record.ARENA <= call['return'] < record.ARENA + 0x40000 for call in allocations)
    assert 0xa5e80 in sites and 0xa5e82 in sites
    assert 0x8f43f not in sites, 'The registered A5E80 method returned a reference hold'
    stack = list(struct.unpack('<3I', cpu.read(frame.rsp, 12)))
    assert stack == [0x8f475, publisher.ALLOCATOR, 1 << 17]
    payload_at = contact.word(cpu, event + 0x18)
    assert event == allocations[0]['return'] and payload_at == allocations[1]['return']
    assert contact.word(cpu, event + 4) == 0x17 and contact.word(cpu, event + 0x1c) == 28
    assert cpu.read(event + 0x10, 8) == impact.words(*packet['entity_references'])
    assert cpu.read(payload_at, 28).hex() == packet['payload']
    assert contact.word(cpu, publisher.ALLOCATOR + 0x48) == 1
    assert contact.word(cpu, publisher.ALLOCATOR + 0x4c) == event
    assert contact.word(cpu, record.WRAPPER + 4) == 4 + seed * 2
    return dict(name=geometry, exit=PUBLISH, before=before, after=contact.frame(cpu, frame),
                sites=sites, stores=stores, packet=packet, allocator_calls=allocations,
                publication=dict(entry=PUBLISH, stack=stack, record=event, data=payload_at,
                                 record_bytes=cpu.read(event, 44).hex(), payload_bytes=cpu.read(payload_at, 28).hex(),
                                 registration=0x485fd0, descriptor_method=0xa5e80),
                banks=[[at, raw.hex(), cpu.read(at, len(raw)).hex()] for at, raw in initial.items()])


def production_source(scratch):
    _, produced = record.production_source(scratch)
    text = (scratch / 'live.cpp').read_text()
    receipt = json.loads((scratch / 'live.operands.json').read_bytes())
    assert {'8f310', '8eef0', '3343c0', '8dd30'} <= set(receipt['native_spatial_owners'])
    names = ('3343c0', '8dc00', '8eef0', '8f310')
    owners = {name: body(text, name)[0] for name in names}
    assert 'if ((site == 0x8ef03u || site == 0x8ef1bu) && target == 0x3343c0u)' in owners['8eef0']
    assert all(f'run_{name}(v);' in owners['8f310'] for name in ('8dc00', '8eef0', '8dd30', '8dc80'))
    produced['additional_owner_sha256'] = {name: contact.sha(owners[name].encode()) for name in ('8eef0', '8f310')}
    return COMPARE.replace('@INSTALLED@', '\n'.join(owners.values())), produced


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    pins = {p: contact.sha((contact.ROOT / p).read_bytes()) for p in SOURCES}
    image = contact.Xbe(contact.NEW_DEFAULT)
    assert contact.sha(image.data) == contact.NEW_PIN
    assert all(contact.sha(image.read(lo, hi - lo)) == pin for lo, hi, pin in RANGES)
    assert image.read(0x85fcd, 10) == bytes.fromhex('c780e4000000d05f4800')
    code = contact._Code(image, '.text')
    cache = Cache(contact.ROOT / 'assets/disc/maps/lockout.map')
    assert contact.sha(cache.data) == melee.route.hit.reference.CACHE_PIN
    smg = next(tag for tag in cache.tags.values() if tag['group'] == 'weap' and tag['name'].endswith('\\smg\\smg'))
    records = {off: bytes(cache.data[smg['offset'] + off:smg['offset'] + off + 16])
               for off in (0x18c, 0x1bc, 0x1cc, 0x1dc, 0x1ec)}
    cache.data.close()
    cache.stream.close()
    with contact.OriginalAudioCpu(image, scratch / 'original-melee-payload.elf', 0x27f, 0x1f80,
                                  [(record.FS, 0x1000), (record.ARENA, record.ARENA_SIZE),
                                   (record.WRAPPER, 0x1000), (contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000),
                                   (publisher.NET, 0x18000)]) as cpu:
        warm_record = record.boot_allocator(cpu, scratch)
        warm_payload = warm_payload_allocator(cpu)
        rows = [capture(cpu, image, code, records, seed, name) for seed, name in enumerate(('object', 'surface'))]
        assert len({warm_record, warm_payload, *(x['return'] for row in rows for x in row['allocator_calls'])}) == 6
    fixture = scratch / 'fixtures.json'
    fixture.write_text(json.dumps(rows))
    print('Unchanged original object and BSP melee packets reached 8DD30 with both allocated blocks', flush=True)
    native, production = production_source(scratch)
    driver = scratch / 'compare-payload.cpp'
    driver.write_text(native)
    compilers, commands = {}, []
    for compiler in ('g++', 'clang++'):
        executable = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-Iinclude', '-Isrc', str(driver), '-o', str(executable)]
        subprocess.run(command, cwd=contact.ROOT, check=True)
        compilers[compiler] = subprocess.check_output([executable, fixture], text=True).strip()
        commands.append(command)
        print(compilers[compiler], flush=True)
    assert all(contact.sha((contact.ROOT / p).read_bytes()) == pin for p, pin in pins.items())
    report = dict(passed=True, reference_cpu='hardware Linux IA-32', original_sha256=contact.NEW_PIN,
                  original_ranges=[list(x) for x in RANGES], original_boot=[0x85a89, 0x85b39],
                  prewarmed=[warm_record, warm_payload], production=production, compilers=compilers,
                  commands=commands, source_pins=pins,
                  cases=[{k: v for k, v in row.items() if k not in ('before', 'after', 'banks')} for row in rows],
                  scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
