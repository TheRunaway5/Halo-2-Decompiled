#!/usr/bin/env python3
"""Compare original melee event queue acceptance and the no-subscriber edge."""

import argparse
import ctypes
import json
import os
from pathlib import Path
import struct
import subprocess

from inspect_multiplayer import Cache
from native_frame_misc_replacements import body
import validate_native_melee_event_payload_tu15 as payload


record, publisher, melee, contact, impact = payload.record, payload.publisher, payload.melee, payload.contact, payload.impact
QUEUE, RETURN, CLEANUP = 0x8dd30, 0xb816e, 0x8f2a0
CHANNEL, MILLIS = publisher.NET + 0x16600, publisher.NET + 0x16800
EVENT_WORLD = publisher.DATA + 0xb0ac
SOURCES = (*payload.SOURCES, 'tools/validate_native_melee_event_queue_tu15.py',
           'src/gameplay/multiplayer/native_tu15_game_event_publication_8dd30.hpp',
           'src/platform/native_tu15_millisecond_clock.hpp', 'include/halo2/native_tu15_millisecond_clock_kernel.hpp')
RANGES = ((QUEUE, 0x8de35, '564e49648bfbb6c9dd508550bbbf31c090b8e856143da1e714605fbaf8071f84'),
          (0x33b590, 0x33b598, 'abfa298be7f633d46662ec6a3c33515e5e48bd4188c1d023de457568e225e087'))
CASES = (
    ('object', 6, 7, 0, 4),
    ('surface', 14, 29, 0x80, 9),
    ('object', 6, None, 0, 0),
)

COMPARE = payload.COMPARE.replace(
    '#include "gameplay/multiplayer/native_tu15_game_event_packet_8f310.hpp"',
    '#include "gameplay/multiplayer/native_tu15_game_event_packet_8f310.hpp"\n'
    '#include "gameplay/multiplayer/native_tu15_game_event_publication_8dd30.hpp"\n'
    '#include "platform/native_tu15_millisecond_clock.hpp"')
COMPARE = COMPARE.replace(
    'struct PublicationBoundary {};\nvoid run_8dd30(WorldState &) { throw PublicationBoundary{}; }', r'''
using physics_step_detail::r;
struct NoSubscriber {};
void run_8f2a0(WorldState &) { throw NoSubscriber{}; }
void run_334070(WorldState &) { throw std::runtime_error("Unexpected block query before world cleanup"); }
void run_333f40(WorldState &) { throw std::runtime_error("Unexpected block release before world cleanup"); }
'''.strip())
COMPARE = COMPARE.replace(r'''
    } catch (const PublicationBoundary &) {
        return 0x8dd30u;
    }
    throw std::runtime_error("Packet returned without the expected publication call");''', r'''
    } catch (const NoSubscriber &) {
        return 0x8f2a0u;
    }
    return 0xb816eu;''')
COMPARE = COMPARE.replace('physical melee payload handoffs', 'physical melee queue cases')


def prepare_event_world(cpu, frame):
    # Original constructor/binding instructions generate the virtual edge in
    # the declared network backing. Keep the packet's live register and FP ABI.
    fp = ctypes.create_string_buffer(512)
    cpu.trace(14, 0, ctypes.addressof(fp))
    cpu.prepare(0x8585b, record.SETUP_STACK, dict(rsi=publisher.DATA))
    impact.run_until(cpu, 0x85865)
    cpu.prepare(0x6a100, record.SETUP_STACK, dict(rax=EVENT_WORLD, rcx=publisher.ALLOCATOR))
    impact.run_until(cpu, 0x6a103)
    assert contact.word(cpu, publisher.ALLOCATOR + 4) == EVENT_WORLD
    assert contact.word(cpu, EVENT_WORLD) == 0x45cb40 and contact.word(cpu, 0x45cb40 + 0xc) == CLEANUP
    cpu.trace(13, 0, ctypes.addressof(frame))
    cpu.trace(15, 0, ctypes.addressof(fp))


def capture(cpu, image, code, records, seed, case):
    geometry, slot, identity, override, backlog = case
    frame, sizes, packet = payload.enter_original_packet(cpu, image, code, records, seed, geometry)
    # B8050's incoming peer mask is untouched. 8F310 reads the session row
    # for the first time after this entry, using our declared live channel.
    cpu.write(publisher.ROW + 0x10, impact.words(slot))
    cpu.write(CHANNEL, bytes(0x24))
    if identity is not None:
        cpu.write(publisher.ALLOCATOR + 0xc + slot * 4, impact.words(CHANNEL))
        cpu.write(CHANNEL + 0xc, impact.words(identity))
        cpu.write(CHANNEL + 0x20, impact.words(backlog))
    else:
        prepare_event_world(cpu, frame)
    sample, forced = 0x38b000a0 + seed, 0x91e71dd4 + seed
    cpu.write(0x41b774, impact.words(MILLIS))
    cpu.write(MILLIS, impact.words(sample))
    cpu.write(0x51d048, impact.words(override, forced))
    sizes.update({publisher.NET: 0x16900, 0x41b774: 4, 0x51d048: 8, 0x45cb40: 0x10})
    before = contact.frame(cpu, frame)
    initial = {at: cpu.read(at, size) for at, size in sizes.items()}
    initial_live = contact.word(cpu, record.WRAPPER + 4)
    event = data = None
    sites, writes = [], []
    for _ in range(4000):
        pc = frame.rip
        if pc in (RETURN, CLEANUP):
            break
        if pc == QUEUE:
            assert cpu.read(frame.rsp, 12) == impact.words(0x8f475, publisher.ALLOCATOR, 1 << slot)
            event = frame.rsi
            data = contact.word(cpu, event + 0x18)
            assert contact.word(cpu, event + 4) == 0x17
            assert contact.word(cpu, event + 0x1c) == 28 and cpu.read(data, 28).hex() == packet['payload']
        op = code.at(pc)
        if pc not in payload.REPEAT_SITES or not sites or sites[-1] != pc:
            sites.append(pc)
        if pc in payload.REPEAT_SITES:
            destinations = [(frame.rdi, 4 if pc == 0x8ef3e else 1)] if frame.rcx else []
        else:
            destinations = record.destination_addresses(op, frame)
        previous = [(at, size, cpu.read(at, size).hex()) for at, size in destinations]
        frame = impact.step(cpu, frame, code)
        writes.extend([pc, at, old, cpu.read(at, size).hex()] for at, size, old in previous)
    expected = RETURN if identity is not None else CLEANUP
    assert frame.rip == expected and event is not None
    assert contact.word(cpu, event) == 1 and contact.word(cpu, event + 8) == (forced if override else sample)
    assert (0x33b590 in sites) == (not override)
    assert contact.word(cpu, event + 0x20) == (0 if identity is None else 1 << identity)
    assert contact.word(cpu, publisher.ALLOCATOR + 0x48) == 1
    assert contact.word(cpu, publisher.ALLOCATOR + 0x4c) == event
    assert contact.word(cpu, record.WRAPPER + 4) == initial_live + 2
    if identity is not None:
        assert contact.word(cpu, CHANNEL + 0x20) == backlog + 1
    name = geometry + (f'_accepted_slot_{slot}' if identity is not None else '_missing_queue_subscriber')
    row = dict(name=name, exit=frame.rip, before=before, after=contact.frame(cpu, frame), sites=sites, stores=writes,
               packet=packet, queue=dict(event=event, data=data, request=1 << slot, timestamp=contact.word(cpu, event + 8),
                                        subscriber_mask=contact.word(cpu, event + 0x20),
                                        subscriber_backlog=contact.word(cpu, CHANNEL + 0x20)),
               banks=[[at, raw.hex(), cpu.read(at, len(raw)).hex()] for at, raw in initial.items()])
    if identity is None:
        assert frame.rcx == EVENT_WORLD and cpu.read(frame.rsp, 8) == impact.words(0x8dda1, event)
        impact.run_until(cpu, RETURN)
        assert contact.word(cpu, publisher.ALLOCATOR + 0x48) == contact.word(cpu, publisher.ALLOCATOR + 0x4c) == 0
        assert contact.word(cpu, record.WRAPPER + 4) == initial_live
        row['original_cleanup_return'] = dict(continuation=RETURN, allocated_blocks=initial_live, pending_count=0)
    return row


def production_source(scratch):
    _, produced = record.production_source(scratch)
    text = (scratch / 'live.cpp').read_text()
    receipt = json.loads((scratch / 'live.operands.json').read_bytes())
    assert {'8dd30', '8f2a0', '8f310', '8eef0'} <= set(receipt['native_spatial_owners'])
    owners = {x: body(text, x)[0] for x in ('33b590', '3343c0', '8dc00', '8eef0', '8dd30', '8f310')}
    assert 'EventPublication{s}.run' in owners['8dd30']
    assert 'run_33b590(v);' in owners['8dd30'] and 'run_8f2a0(v);' in owners['8dd30']
    assert 'native_millisecond_clock_detail::bridge(s)' in owners['33b590']
    produced['queue_owner_sha256'] = contact.sha(owners['8dd30'].encode())
    produced['clock_owner_sha256'] = contact.sha(owners['33b590'].encode())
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
    with contact.OriginalAudioCpu(image, scratch / 'original-melee-queue.elf', 0x27f, 0x1f80,
                                  [(record.FS, 0x1000), (record.ARENA, record.ARENA_SIZE),
                                   (record.WRAPPER, 0x1000), (contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000),
                                   (publisher.NET, 0x18000)]) as cpu:
        warm_record = record.boot_allocator(cpu, scratch)
        warm_payload = payload.warm_payload_allocator(cpu)
        rows = [capture(cpu, image, code, records, seed, case) for seed, case in enumerate(CASES)]
    fixture = scratch / 'fixtures.json'
    fixture.write_text(json.dumps(rows))
    print('Original object and BSP queue admissions returned; absent subscriber ran original cleanup', flush=True)
    native, production = production_source(scratch)
    source = scratch / 'compare-queue.cpp'
    source.write_text(native)
    compilers, commands = {}, []
    env = dict(os.environ)
    env.pop('HALO2_REFERENCE_MILLISECOND_CLOCK', None)
    for compiler in ('g++', 'clang++'):
        executable = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-Iinclude', '-Isrc', str(source), '-o', str(executable)]
        subprocess.run(command, cwd=contact.ROOT, check=True)
        compilers[compiler] = subprocess.check_output([executable, fixture], text=True, env=env).strip()
        commands.append(command)
        print(compilers[compiler], flush=True)
    assert all(contact.sha((contact.ROOT / p).read_bytes()) == pin for p, pin in pins.items())
    report = dict(passed=True, reference_cpu='hardware Linux IA-32', original_sha256=contact.NEW_PIN,
                  original_ranges=[list(x) for x in RANGES], prewarmed=[warm_record, warm_payload],
                  production=production, compilers=compilers, commands=commands, source_pins=pins,
                  cases=[{k: v for k, v in row.items() if k not in ('before', 'after', 'banks')} for row in rows],
                  scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
