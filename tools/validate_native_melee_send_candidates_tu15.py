#!/usr/bin/env python3
"""Compare native send candidate selection on actual TU1.5 queued melee events."""

import argparse
import json
import os
from pathlib import Path
import struct
import subprocess

from inspect_multiplayer import Cache
import validate_native_melee_event_queue_tu15 as queue


record, publisher, melee, contact, impact = queue.record, queue.publisher, queue.melee, queue.contact, queue.impact
SENDER, SCORE, CLOCK, DISCARD, RELEASE = 0xa10f0, 0x8f0f0, 0x33b590, 0x8f2a0, 0x8dc80
ENCODE_EVENT, ENCODE_WORLD, ENCODE_MELEE = 0xa1280, 0x8f0c0, 0xa95a0
ACKNOWLEDGE, SEND_RESULT, RETIRE = 0xa1700, 0xa1710, 0xa1730
CONTEXT, CONNECTION, VIEW, FLAGS, OUTPUT = (
    publisher.NET + offset for offset in (0x16a00, 0x16b00, 0x17000, 0x17600, 0x17700))
BITSTREAM, BITSTREAM_BYTES = publisher.NET + 0x17800, publisher.NET + 0x17900
POLICY = 0x4db5f8 + 20 * 0x17
HEADER = 'src/gameplay/multiplayer/native_tu15_melee_send_candidates.hpp'
SOURCES = (*queue.SOURCES, HEADER, 'tools/validate_native_melee_send_candidates_tu15.py')
RANGES = {
    (SENDER, 0xa1271): 'a2be557b2ddae6fcb54b1b8f8467388ef4c7d8740e575f86dcbc0c109c908b69',
    (SCORE, 0x8f25c): '5c062c7913a8a3c7f59ef92bbd0ddf89cfd49e05511bbc924488e0b519b1b240',
    (0x680c0, 0x68395): '0824435dcbafb6de717bfa610d7d13b41e15e2df0daa45d29f5952fdf06c8b66',
    (0x84f70, 0x84fe3): '993cce54b8d6419b0d5388f2b666aae86a9832b0673ff9853e6f13a35cf84982',
    (0xa5e80, 0xa5e83): '01cb47d078b4841b8408ec4fe278efa83115c6f6e101972987507d2b2b57dcf0',
    (0x31d520, 0x31d526): '7140f35dee6220b79b12aecc27acf5105bf3b77d1588e89fce345de7c16c72b7',
    (0x25bca0, 0x25bca5): '96bb05a9b4b1029fe7f666a311c7c16bed4d239a715c81b90e12ebf3a7657c4d',
    (0xa9550, 0xa955d): '39cd23cf5f55f672f386a14046fb3347074f655646a405c16f20d74415172af2',
    (ENCODE_EVENT, 0xa1500): '2cf546db11cac1512d56349dd3cefd98b3c90ffeb4ecca1b150401dc9e5e3f70',
    (ENCODE_WORLD, 0x8f0e8): 'c6cb6aaa227a9300473f686adb44f47a1a9f53619deea90d412e412f9f62c4e9',
    (ENCODE_MELEE, 0xa9760): '36ae9e6235aa9e14f26eac0cad5fc7ee216bb4494be628e8bb4fdbbbeae9dead',
    (ACKNOWLEDGE, 0xa1870): '8d46c6c94189a9121b9480eb85911c5976c082894a6946152e0717aa2e1bf2ed',
}
CASES = (
    ('object_two_references', queue.CASES[0], 1),
    ('bsp_one_reference', queue.CASES[1], 1),
    ('object_missing_mapping', queue.CASES[0], 1),
    ('object_flagged_mapping', queue.CASES[0], 1),
    ('object_zero_capacity', queue.CASES[0], 0),
    ('bsp_expired_last_subscriber', queue.CASES[1], 1),
)

COMPARE = contact.COMPARE_PREFIX.replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"',
    '#include "gameplay/multiplayer/native_tu15_melee_send_candidates.hpp"\n'
    '#include "halo2/native_tu15_millisecond_clock_kernel.hpp"'
).replace('namespace menu = native_campaign_menu_local_users_tu15;', '') + r'''
struct LastSubscriber { std::uint32_t world, queue, event; };

unsigned compare(const json &fixture) {
    Memory memory;
    for (const auto &bank : fixture.at("banks"))
        memory.banks.emplace(bank.at(0), unhex(bank.at(1)));
    unsigned clock_reads = 0;
    struct Context { Memory &memory; unsigned &clock_reads; } context{memory, clock_reads};
    const native_tu15_melee_send::CandidateServices services{
        [](void *opaque) {
            auto &state = *static_cast<Context *>(opaque);
            ++state.clock_reads;
            return native_tu15_sample_millisecond_clock(state.memory, [](auto cell) { return cell; }).milliseconds;
        },
        [](void *, auto world, auto queue, auto event) { throw LastSubscriber{world, queue, event}; },
        &context,
    };
    auto stores = json::array();
    SourcePhysicsContactRecordObserver observe = [&](const auto &store) {
        stores.push_back(json::array({store.instruction, store.address, hex(store.before), hex(store.written)}));
    };
    auto exit = json::array();
    native_tu15_melee_send::Candidates candidates{memory, observe, services};
    try {
        exit.push_back(candidates.collect(fixture.at("view"), fixture.at("context"),
                                          fixture.at("capacity"), fixture.at("output")));
    } catch (const LastSubscriber &removed) {
        exit = json::array({removed.world, removed.queue, removed.event});
    }
    if (exit != fixture.at("result") || clock_reads != fixture.at("clock_calls"))
        throw std::runtime_error("Candidate result, clock or discard boundary differs");
    if (stores != fixture.at("stores"))
        throw std::runtime_error("Ordered candidate or retirement writes differ: " + stores.dump());
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(2)))
            throw std::runtime_error("Candidate storage differs at " + bank.at(0).dump());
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
    std::cout << rows.size() << " physical TU1.5 send candidate cases, " << writes << " ordered writes\n";
}
'''


def setup_sender(cpu, event, case, capacity):
    # Construct the view and event-world vtables. The standalone sender frame
    # declares the links to them and the recipient's existing entity mappings.
    stack = record.SETUP_STACK
    cpu.prepare(0x84f70, stack, dict(rsi=queue.CHANNEL - 0x18))
    impact.run_until(cpu, 0x84f77)
    cpu.prepare(0x8585b, stack, dict(rsi=publisher.DATA))
    impact.run_until(cpu, 0x85865)
    cpu.prepare(0x6a100, stack, dict(rax=queue.EVENT_WORLD, rcx=publisher.ALLOCATOR))
    impact.run_until(cpu, 0x6a103)
    cpu.write(queue.CHANNEL + 4, impact.words(0x72500113))
    cpu.write(queue.CHANNEL + 0x18, impact.words(publisher.ALLOCATOR))
    cpu.write(queue.CHANNEL + 0x24, impact.words(0))
    cpu.write(CONTEXT, impact.words(CONTEXT + 0x10))
    cpu.write(CONTEXT + 0x14, impact.words(CONNECTION))
    cpu.write(CONNECTION + 8, impact.words(VIEW))
    cpu.write(VIEW, bytes(0x100))
    cpu.write(VIEW + 0x44, impact.words(FLAGS))
    cpu.write(FLAGS, bytes(0x100))
    cpu.write(OUTPUT, bytes([0xab] * 0x40))
    for offset in (0x10, 0x14):
        entity = contact.word(cpu, event + offset)
        if entity == 0xffffffff or (offset == 0x14 and case == 'object_missing_mapping'):
            continue
        entity_slot = entity & 0x3ff
        cpu.write(VIEW + 0x54 + 20 * entity_slot, impact.words(entity))
        cpu.write(VIEW + 0x5c + 20 * entity_slot, b'\x03\x00')
        if case == 'object_flagged_mapping':
            cpu.write(FLAGS + 0x44 + 8 * entity_slot, b'\x06')
    if case == 'bsp_one_reference':
        entity_slot = contact.word(cpu, event + 0x10) & 0x3ff
        cpu.write(FLAGS + 0x44 + 8 * entity_slot, b'\x04')
    elapsed = contact.word(cpu, event + 0xc) if case.startswith('bsp_expired') else 23
    now = (contact.word(cpu, event + 8) + elapsed) & 0xffffffff
    cpu.write(0x51d04c if cpu.read(0x51d048, 1) != b'\x00' else queue.MILLIS, impact.words(now))
    cpu.write(stack, impact.words(record.HOST_RETURN, CONTEXT, capacity, OUTPUT))
    assert contact.word(cpu, queue.CHANNEL) == 0x45cb58
    assert contact.word(cpu, 0x45cb58 + 0x24) == SENDER
    assert contact.word(cpu, contact.word(cpu, queue.EVENT_WORLD) + 0x10) == SCORE
    cpu.prepare(SENDER, stack, dict(rcx=queue.CHANNEL))


def publish(cpu, image, code, records, seed, case):
    geometry, slot, identity, override, backlog = case
    prepared = publisher.Case('melee_' + geometry, 4, publisher.ALLOCATE, geometry=geometry, ready_channel=True)
    sizes = melee.prepare_trial(cpu, image, code, records, seed, melee.Case(prepared.name, geometry=geometry))
    publisher.prepare_network(cpu, sizes, prepared)
    cpu.write(record.SETUP_STACK, impact.words(record.HOST_RETURN))
    cpu.prepare(0x680c0, record.SETUP_STACK, {})
    impact.run_until(cpu, record.HOST_RETURN)
    assert cpu.read(POLICY, 8) == impact.words(0x3f19999a, 5000)
    totals = record.DIRECTORY + 0x200
    cpu.write(record.SETUP_STACK, impact.words(record.HOST_RETURN, totals))
    cpu.prepare(0x85e70, record.SETUP_STACK, dict(rax=record.DIRECTORY, rcx=totals + 4))
    impact.run_until(cpu, record.HOST_RETURN)
    assert contact.word(cpu, record.DIRECTORY + 0xe4) == 0x485fd0
    cpu.write(queue.EVENT_WORLD + 0x10, impact.words(record.DIRECTORY))
    cpu.prepare(publisher.action.ACTIONS, publisher.action.STACK - seed % 4 * 4, {})
    frame = impact.run_until(cpu, publisher.PACKET)
    packet = list(struct.unpack('<9I', cpu.read(frame.rsp, 36)))
    assert (packet[0], packet[1], packet[2], packet[3], packet[6], packet[8]) == (
        queue.RETURN, queue.EVENT_WORLD, 0x17, 2, 28, 5000)
    entities = list(struct.unpack('<2I', cpu.read(packet[4], 8)))
    payload = cpu.read(packet[7], 28)
    cpu.write(publisher.ROW + 0x10, impact.words(slot))
    cpu.write(publisher.ALLOCATOR + 0xc + slot * 4, impact.words(queue.CHANNEL))
    cpu.write(queue.CHANNEL, bytes(0x24))
    cpu.write(queue.CHANNEL + 0xc, impact.words(identity))
    cpu.write(queue.CHANNEL + 0x20, impact.words(backlog))
    cpu.write(0x41b774, impact.words(queue.MILLIS))
    cpu.write(queue.MILLIS, impact.words(0x38b000a0 + seed))
    cpu.write(0x51d048, impact.words(override, 0x91e71dd4 + seed))
    queue.prepare_event_world(cpu, frame)
    frame = impact.run_until(cpu, queue.QUEUE)
    event = frame.rsi
    data = contact.word(cpu, event + 0x18)
    assert cpu.read(data, 28) == payload
    impact.run_until(cpu, queue.RETURN)
    assert contact.word(cpu, publisher.ALLOCATOR + 0x4c) == event
    assert contact.word(cpu, event + 0x20) == 1 << identity
    assert contact.word(cpu, queue.CHANNEL + 0x20) == backlog + 1
    return dict(event=event, data=data, arguments=packet, payload=payload.hex(), entity_references=entities,
                timestamp=contact.word(cpu, event + 8), mask=1 << identity, backlog=backlog + 1)


def original_send_buffer(cpu, publication, candidate):
    # The same returned candidate supplies the event pointer. The direct
    # encoder call declares a writable buffer and connection sequence.
    event = candidate[4]
    assert event == publication['event']
    assert contact.word(cpu, 0x45cb58 + 0x2c) == ENCODE_EVENT
    assert contact.word(cpu, 0x45cb40 + 8) == ENCODE_WORLD
    assert contact.word(cpu, 0x45ddc8 + 0x24) == ENCODE_MELEE
    cpu.write(BITSTREAM, impact.words(BITSTREAM_BYTES, 0x100) + bytes(0x58))
    cpu.write(BITSTREAM_BYTES, bytes(0x100))
    stack = record.SETUP_STACK
    cpu.write(stack, impact.words(record.HOST_RETURN, event, 0, 0, 0x911, BITSTREAM, 0))
    allocated = contact.word(cpu, record.WRAPPER + 4)
    cpu.prepare(ENCODE_EVENT, stack, dict(rcx=queue.CHANNEL))
    frame = impact.run_until(cpu, ENCODE_WORLD)
    assert frame.rcx == queue.EVENT_WORLD
    arguments = list(struct.unpack('<5I', cpu.read(frame.rsp, 20)))
    assert arguments == [0xa1443, 0x17, 28, publication['data'], BITSTREAM]
    impact.run_until(cpu, ENCODE_MELEE)
    impact.run_until(cpu, record.HOST_RETURN)
    bit_count = contact.word(cpu, BITSTREAM + 0x10)
    assert bit_count == (90 if publication['entity_references'][1] == 0xffffffff else 78), bit_count
    assert contact.word(cpu, event + 0x24) == publication['mask']
    assert contact.word(cpu, queue.CHANNEL + 0x20) == publication['backlog'] - 1
    assert contact.word(cpu, queue.CHANNEL + 0x24) == 1
    assert contact.word(cpu, record.WRAPPER + 4) == allocated + 2
    pending = contact.word(cpu, queue.CHANNEL + 0x10)
    assert contact.word(cpu, pending) == 0x911
    assert contact.word(cpu, contact.word(cpu, pending + 4)) == event
    return dict(entry=ENCODE_EVENT, world_entry=ENCODE_WORLD, descriptor_entry=ENCODE_MELEE,
                world_arguments=arguments, bit_count=bit_count,
                encoded_buffer=cpu.read(BITSTREAM_BYTES, (bit_count + 7) // 8).hex(),
                pending_head=pending, pending_mask=publication['mask'],
                unsent_count=publication['backlog'] - 1, in_flight_count=1)


def original_send_result(cpu, publication, delivered):
    # Supply a declared host-side result for the sequence the original sender
    # created. The acknowledgement and retry use the real original callbacks.
    stack = record.SETUP_STACK
    assert contact.word(cpu, 0x45cb58 + 0x3c) == ACKNOWLEDGE
    assert contact.word(cpu, 0x45cb58 + 0x40) == SEND_RESULT
    allocated = contact.word(cpu, record.WRAPPER + 4)
    cpu.write(stack, impact.words(record.HOST_RETURN, 0x911, 0))
    callback = ACKNOWLEDGE if delivered else SEND_RESULT
    cpu.prepare(callback, stack, dict(rcx=queue.CHANNEL))
    frame = impact.run_until(cpu, RETIRE)
    assert frame.rax == queue.CHANNEL and frame.rcx == 0x911
    impact.run_until(cpu, record.HOST_RETURN)
    assert contact.word(cpu, queue.CHANNEL + 0x10) == contact.word(cpu, queue.CHANNEL + 0x24) == 0
    event = publication['event']
    queue_depth = contact.word(cpu, publisher.ALLOCATOR + 0x48)
    backlog = contact.word(cpu, queue.CHANNEL + 0x20)
    if delivered:
        assert contact.word(cpu, publisher.ALLOCATOR + 0x4c) == queue_depth == 0
        assert backlog == publication['backlog'] - 1
        assert contact.word(cpu, record.WRAPPER + 4) == allocated - 4
    else:
        assert contact.word(cpu, publisher.ALLOCATOR + 0x4c) == event and queue_depth == 1
        assert contact.word(cpu, event + 0x20) == publication['mask']
        assert contact.word(cpu, event + 0x24) == 0 and backlog == publication['backlog']
        assert contact.word(cpu, record.WRAPPER + 4) == allocated - 2
    return dict(entry=callback, retire_entry=RETIRE, declared_delivered=delivered, queued_records=queue_depth,
                backlog=backlog, released_blocks=4 if delivered else 2)


def capture(cpu, image, code, records, seed, test):
    name, publication_case, capacity = test
    publication = publish(cpu, image, code, records, seed, publication_case)
    event, data = (publication[key] for key in ('event', 'data'))
    assert contact.word(cpu, event + 0xc) == contact.word(cpu, POLICY + 4) == 5000
    setup_sender(cpu, event, name, capacity)
    frame = impact.run_until(cpu, SENDER)
    sizes = {publisher.NET: 0x18000, event: 44, data: 28, 0x41b774: 4, 0x51d048: 8,
             0x45cb40: 0x18, 0x45ddc8: 0x24, 0x485fd0: 4, POLICY: 20, 0x4dbd1c: 4}
    before = {at: cpu.read(at, size) for at, size in sizes.items()}
    sites, stores, calls = [], [], []
    providers = (SCORE, CLOCK, DISCARD, RELEASE, 0x31d520, 0xa5e80, 0x25bca0, 0xa9550)
    for _ in range(700):
        pc = frame.rip
        if pc in providers:
            calls.append(pc)
        if pc in (record.HOST_RETURN, DISCARD):
            break
        sites.append(pc)
        destinations = record.destination_addresses(code.at(pc), frame)
        active = [(at, size, cpu.read(at, size).hex()) for at, size in destinations
                  if any(base <= at and at + size <= base + length for base, length in sizes.items())]
        frame = impact.step(cpu, frame, code)
        stores.extend([pc, at, old, cpu.read(at, size).hex()] for at, size, old in active)
    result = [frame.rax]
    candidate = None
    if name in ('object_two_references', 'bsp_one_reference'):
        candidate = list(struct.unpack('<5I', cpu.read(OUTPUT, 20)))
        assert candidate == [0x72500113, 0x3f19999a, 78 if name.startswith('object') else 64, 0xffffffff, event]
        assert frame.rip == record.HOST_RETURN and result == [1]
        assert all(method in calls for method in (SCORE, 0x31d520, 0x25bca0, 0xa9550))
    elif name.startswith('bsp_expired'):
        assert frame.rip == DISCARD and frame.rcx == queue.EVENT_WORLD
        assert cpu.read(frame.rsp, 8) == impact.words(0xa11a0, event)
        assert contact.word(cpu, event + 0x20) == 0
        assert contact.word(cpu, queue.CHANNEL + 0x20) == publication_case[-1]
        result = [frame.rcx, publisher.ALLOCATOR, event]
    else:
        assert frame.rip == record.HOST_RETURN and result == [0]
        assert cpu.read(OUTPUT, 0x40) == bytes([0xab] * 0x40)
        if capacity:
            assert SCORE in calls and 0xa5e80 in calls and 0xa9550 not in calls
        else:
            assert not calls
    row = dict(name=name, view=queue.CHANNEL, context=CONTEXT, capacity=capacity, output=OUTPUT,
               result=result, candidate=candidate, calls=calls, sites=sites, stores=stores,
               clock_calls=calls.count(CLOCK), publication=publication,
               banks=[[at, raw.hex(), cpu.read(at, len(raw)).hex()] for at, raw in before.items()])
    if frame.rip == DISCARD:
        allocated = contact.word(cpu, record.WRAPPER + 4)
        released = impact.run_until(cpu, RELEASE)
        assert released.rax == event and released.rdx == publisher.ALLOCATOR
        impact.run_until(cpu, record.HOST_RETURN)
        assert contact.word(cpu, publisher.ALLOCATOR + 0x48) == contact.word(cpu, publisher.ALLOCATOR + 0x4c) == 0
        assert contact.word(cpu, record.WRAPPER + 4) == allocated - 2
        row['original_release'] = dict(entry=RELEASE, returned=record.HOST_RETURN, remaining_blocks=allocated - 2)
    elif candidate is not None:
        row['original_encode'] = original_send_buffer(cpu, publication, candidate)
        row['original_send_result'] = original_send_result(cpu, publication, name == 'object_two_references')
    return row


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    pins = {path: contact.sha((contact.ROOT / path).read_bytes()) for path in SOURCES}
    image = contact.Xbe(contact.NEW_DEFAULT)
    assert contact.sha(image.data) == contact.NEW_PIN
    assert all(contact.sha(image.read(lo, hi - lo)) == digest for (lo, hi), digest in RANGES.items())
    code = contact._Code(image, '.text')
    cache = Cache(contact.ROOT / 'assets/disc/maps/lockout.map')
    assert contact.sha(cache.data) == melee.route.hit.reference.CACHE_PIN
    smg = next(tag for tag in cache.tags.values() if tag['group'] == 'weap' and tag['name'].endswith('\\smg\\smg'))
    records = {off: bytes(cache.data[smg['offset'] + off:smg['offset'] + off + 16])
               for off in (0x18c, 0x1bc, 0x1cc, 0x1dc, 0x1ec)}
    cache.data.close()
    cache.stream.close()
    with contact.OriginalAudioCpu(image, scratch / 'original-melee-send.elf', 0x27f, 0x1f80,
                                  [(record.FS, 0x1000), (record.ARENA, record.ARENA_SIZE),
                                   (record.WRAPPER, 0x1000), (contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000),
                                   (publisher.NET, 0x18000)]) as cpu:
        warm_record = record.boot_allocator(cpu, scratch)
        warm_payload = queue.payload.warm_payload_allocator(cpu)
        rows = [capture(cpu, image, code, records, seed, test) for seed, test in enumerate(CASES)]
    print('Original sender returned candidates for the actual object and BSP rows', flush=True)
    fixture = scratch / 'fixtures.json'
    fixture.write_text(json.dumps(rows))
    source = scratch / 'compare.cpp'
    source.write_text(COMPARE)
    compilers, commands = {}, []
    for compiler in ('g++', 'clang++'):
        executable = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off',
                   '-Iinclude', '-Isrc', str(source), '-o', str(executable)]
        subprocess.run(command, cwd=contact.ROOT, check=True)
        compilers[compiler] = subprocess.check_output([executable, fixture], text=True).strip()
        commands.append(command)
        print(compilers[compiler], flush=True)
    assert all(contact.sha((contact.ROOT / path).read_bytes()) == digest for path, digest in pins.items())
    report = dict(passed=True, reference_cpu='hardware Linux IA-32', original_sha256=contact.NEW_PIN,
                  original_ranges=[[lo, hi, digest] for (lo, hi), digest in RANGES.items()],
                  prewarmed=[warm_record, warm_payload], compilers=compilers, commands=commands, source_pins=pins,
                  cases=[{key: value for key, value in row.items() if key != 'banks'} for row in rows],
                  scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
