#!/usr/bin/env python3
"""Verify the native 44-byte event record on actual TU1.5 melee frames."""

import argparse
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

from capstone.x86 import X86_REG_FS
from inspect_multiplayer import Cache
from native_frame_misc_replacements import body
import validate_native_game_event_publisher_tu15 as publisher


melee, contact, impact, action = publisher.melee, publisher.contact, publisher.impact, publisher.action
SETUP_STACK, HOST_RETURN = 0x100fb00, 0x3000000
FS, ARENA, ARENA_SIZE, WRAPPER = 0x4000000, 0x5000000, 0x1000000, 0x6000000
ALLOCATOR, VTABLE, DIRECTORY = WRAPPER + 0x100, 0x460a78, publisher.NET + 0x16200
ENTRY, RETURN, METHOD = 0x8dc00, 0x8f3b2, 0x3343c0
CANONICAL = publisher.CANONICAL
SOURCES = (*publisher.SOURCES, 'tools/validate_native_melee_event_record_tu15.py',
           'src/gameplay/multiplayer/native_tu15_game_event_allocation.hpp',
           'src/gameplay/multiplayer/native_tu15_replication_allocator_allocation.hpp',
           'src/gameplay/multiplayer/native_tu15_replication_allocator_method_frame.hpp',
           'src/gameplay/multiplayer/native_tu15_replication_class_allocation.hpp',
           'src/gameplay/multiplayer/native_tu15_replication_size_class.hpp',
           'src/gameplay/multiplayer/native_tu15_replication_slot_allocation.hpp',
           'src/gameplay/multiplayer/native_tu15_replication_store.hpp')
RANGES = {
    (ENTRY, 0x8dc80): 'ef4b93dbb38f518d171c35de6968483b437262f7c877d9c8c18dc8f5e6fa508b',
    (METHOD, 0x33446b): '6e02e99fa103496bc14e68854e575771281e3928afa3cbd9337367b134c43a07',
    (0x3361f0, 0x33625f): 'b21b628a1ff59039e82436b24c811cc2dd17f6c80321780787fb34a323d63f04',
    (0x3385e0, 0x338710): 'f20479f3827e039bbd7bb6157d0cb285d3d80dccaffe557b7a918c73becd1c15',
    (0x339cb0, 0x339d01): 'feed0a19d6b7dc5f1a0f74b63ab64d6f6a6f0c0eb2728297110300e89de7778b',
    (0x3395e0, 0x3396af): '771fad5faa46a7ee2dc5ed8737334fef6f212eff56578fbfc2ead26f40487f24',
}
COMPARE = contact.COMPARE.replace(
    '#include "gameplay/units/native_tu15_melee_contact.hpp"',
    '#include "gameplay/multiplayer/native_tu15_game_event_allocation.hpp"\n'
    '#include "gameplay/multiplayer/native_tu15_replication_allocator_allocation.hpp"')
COMPARE = COMPARE[:COMPARE.index('std::uint32_t select(WorldState &s)')] + r'''
void dispatch(WorldState &, std::uint32_t, std::uint32_t, bool) {
    throw std::runtime_error("Unexpected external event allocation provider");
}
void run_334610(WorldState &) { throw std::runtime_error("Unexpected compaction"); }
void run_3355a0(WorldState &) { throw std::runtime_error("Expected a boot-prewarmed size class"); }
void run_335020(WorldState &) { throw std::runtime_error("Unexpected class wait"); }
void run_3350d0(WorldState &) { throw std::runtime_error("Unexpected class wake"); }
void run_3381d0(WorldState &) { throw std::runtime_error("Unexpected queue storage"); }
void run_339c10(WorldState &) { throw std::runtime_error("Unexpected deferred batch"); }

@INSTALLED@

std::uint32_t select(WorldState &s) {
    run_8dc00(s);
    return 0x8f3b2u;
}
''' + COMPARE[COMPARE.index('unsigned compare(const json &fixture)'):]
COMPARE = (COMPARE.replace('    abi.gp =', '    abi.fs_base = 0x4000000u;\n    abi.gp =')
           .replace('Melee grid exit', 'Event allocation exit')
           .replace('Melee contact', 'Event allocation')
           .replace('physical melee contacts', 'physical melee record allocations'))


def boot_allocator(cpu, scratch):
    # The shim only installs the IA-32 FS segment on the host. Original
    # allocation code and all constructor-owned bytes come from TU1.5.
    shim = scratch / 'setup-fs.s'
    shim.write_text(r'''
.text
.code32
mov $123,%eax
mov $1,%ebx
mov $0x1008040,%ecx
mov $16,%edx
int $0x80
test %eax,%eax
jne failed
mov $7,%eax
mov %ax,%fs
int3
failed:
int3
.org 0x40
.long 0,0x4000000,0xfffff,0x51
''')
    obj, binary = scratch / 'setup-fs.o', scratch / 'setup-fs.bin'
    subprocess.run(['as', '--32', str(shim), '-o', str(obj)], check=True)
    subprocess.run(['objcopy', '-O', 'binary', '-j', '.text', str(obj), str(binary)], check=True)
    cpu.write(0x1008000, binary.read_bytes())
    cpu.prepare(0x1008000, SETUP_STACK, {})
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    cpu.trace(7)
    regs = cpu.wait_stop()
    assert regs.fs == 7 and regs.rax == 7
    cpu.initial.fs, cpu.initial.fs_base = regs.fs, regs.fs_base
    cpu.write(ARENA, b'\xcd' * ARENA_SIZE)
    cpu.write(WRAPPER, b'\xa5' * 0x1000)
    cpu.write(FS, impact.words(0xffffffff))
    cpu.write(SETUP_STACK + 0x14, impact.words(ARENA_SIZE))
    cpu.prepare(0x85a89, SETUP_STACK, dict(rsi=ARENA, rbx=ALLOCATOR, rbp=WRAPPER))
    impact.run_until(cpu, 0x85b39)
    assert contact.word(cpu, 0x4e5458) == WRAPPER and contact.word(cpu, WRAPPER) == ALLOCATOR
    assert contact.word(cpu, ALLOCATOR) == VTABLE and contact.word(cpu, WRAPPER + 4) == 0
    assert contact.word(cpu, VTABLE + 0x14) == METHOD and contact.word(cpu, FS) == 0xffffffff
    cpu.write(SETUP_STACK, impact.words(HOST_RETURN))
    cpu.prepare(0x85e30, SETUP_STACK, dict(rdi=44))
    warm = impact.run_until(cpu, HOST_RETURN).rax
    assert ARENA + 0x1000 <= warm < ARENA + ARENA_SIZE
    assert contact.word(cpu, WRAPPER + 4) == 1 and contact.word(cpu, FS) == 0xffffffff
    return warm


def enter_original_melee(cpu, image, code, records, seed, parent_queue):
    case = publisher.Case('positive_melee_record', 4, publisher.ALLOCATE, ready_channel=True)
    sizes = melee.prepare_trial(cpu, image, code, records, seed, melee.Case(case.name))
    publisher.prepare_network(cpu, sizes, case)
    if parent_queue:
        cpu.write(publisher.ALLOCATOR + 0x48, parent_queue)
    totals = DIRECTORY + 0x200
    cpu.write(SETUP_STACK, impact.words(HOST_RETURN, totals))
    cpu.prepare(0x85e70, SETUP_STACK, dict(rax=DIRECTORY, rcx=totals + 4))
    impact.run_until(cpu, HOST_RETURN)
    assert contact.word(cpu, DIRECTORY + 0xe4) == 0x485fd0
    cpu.write(publisher.DATA + 0xb0ac + 0x10, impact.words(DIRECTORY))
    cpu.prepare(action.ACTIONS, action.STACK - seed % 4 * 4, {})
    frame = impact.run_until(cpu, publisher.ENTRY)
    original_payload = cpu.read(contact.word(cpu, frame.rsp + 0x14), 0x1c)
    frame = impact.run_until(cpu, publisher.PACKET)
    packet = publisher.packet_frame(cpu, frame, original_payload, case)
    frame = impact.run_until(cpu, ENTRY)
    assert frame.rbx == publisher.ALLOCATOR and contact.word(cpu, frame.rsp) == RETURN
    assert contact.word(cpu, frame.rsp + 0x24) == 1 << 17
    sizes.update({FS: 0x1000, ARENA: 0x40000, WRAPPER: 0x1000, 0x4e5458: 4,
                  0x460a64: 0x54, 0x46f220: 1})
    return frame, sizes, packet


def destination_addresses(op, frame):
    addresses = contact.destinations(op, frame)
    fs_write = any(arg.type == 3 and arg.access & 2 and arg.mem.segment == X86_REG_FS for arg in op.operands)
    return [(address + FS if fs_write else address, width) for address, width in addresses]


def capture(cpu, image, code, records, seed, previous_record):
    queue = publisher.ALLOCATOR + 0x48
    existing = cpu.read(queue, 8) if previous_record else None
    frame, sizes, packet = enter_original_melee(cpu, image, code, records, seed, existing)
    initial = {at: cpu.read(at, size) for at, size in sizes.items()}
    before = contact.frame(cpu, frame)
    sites, stores = [], []
    allocation_in = allocation_out = None
    for _ in range(2500):
        pc = frame.rip
        if pc == RETURN:
            break
        if pc == METHOD:
            args = struct.unpack('<4I', cpu.read(frame.rsp, 16))
            assert args == (0x8dc15, 44, 0, 0) and frame.rcx == ALLOCATOR
            allocation_in = dict(entry=pc, receiver=frame.rcx, stack=list(args))
        if pc == 0x8dc15:
            assert contact.word(cpu, FS) == 0xffffffff
            allocation_out = dict(resume=pc, returned_address=frame.rax)
        # Preserve instruction order from original owner text, including the
        # already qualified allocator and every real child it chooses.
        sites.append(pc)
        op = code.at(pc)
        changed = [(at, width, cpu.read(at, width).hex()) for at, width in destination_addresses(op, frame)]
        frame = impact.step(cpu, frame, code)
        stores.extend([pc, at, old, cpu.read(at, width).hex()] for at, width, old in changed)
    assert frame.rip == RETURN and allocation_out is not None and allocation_in is not None
    record = frame.rax
    assert ARENA <= record < ARENA + 0x40000 and record != previous_record
    assert record == allocation_out['returned_address'] and contact.word(cpu, FS) == 0xffffffff
    assert contact.word(cpu, WRAPPER + 4) == seed + 2
    count, head = struct.unpack('<2I', cpu.read(queue, 8))
    assert count == seed + 1
    if previous_record:
        assert head == previous_record and contact.word(cpu, previous_record + 0x28) == record
    else:
        assert head == record
    # The event type and payload are owned by the enclosing packet caller.
    assert contact.word(cpu, record + 4) == 0xffffffff and contact.word(cpu, record + 0x28) == 0
    result = dict(name='append_existing_record' if previous_record else 'first_record',
                  exit=RETURN, before=before, after=contact.frame(cpu, frame), sites=sites, stores=stores,
                  packet=packet, allocator_entry=allocation_in, allocator_return=allocation_out,
                  record_link=dict(record=record, head=head, previous=previous_record, count=count,
                                   record_hex=cpu.read(record, 44).hex()),
                  banks=[[at, raw.hex(), cpu.read(at, len(raw)).hex()] for at, raw in initial.items()])
    return result, record


def production_source(scratch):
    output = scratch / 'live.cpp'
    command = [sys.executable, impact.SPECIALIZER, '--source', CANONICAL, '--output', str(output)]
    subprocess.run(command, cwd=contact.ROOT, check=True, stdout=subprocess.DEVNULL)
    text = output.read_text()
    receipt = json.loads(output.with_suffix('.operands.json').read_bytes())
    assert {'b8050', '8f310', '8dc00', '3343c0'} <= set(receipt['native_spatial_owners'])
    caller, method = body(text, '8dc00')[0], body(text, '3343c0')[0]
    first_or_retry = 'if ((site == 0x8dc12u || site == 0x8dc29u) && target == 0x3343c0u)'
    assert first_or_retry in caller and 'run_3343c0(v);' in caller
    assert 'AllocatorAllocation{s}.run' in method
    actual = contact.sha(output.read_bytes())
    assert actual == receipt['specialized_sha256']
    return COMPARE.replace('@INSTALLED@', method + '\n' + caller), dict(
        generated_sha256=actual, command=command, caller_body_sha256=contact.sha(caller.encode()),
        allocator_body_sha256=contact.sha(method.encode()))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    pins = {p: contact.sha((contact.ROOT / p).read_bytes()) for p in SOURCES}
    image = contact.Xbe(contact.NEW_DEFAULT)
    assert contact.sha(image.data) == contact.NEW_PIN
    assert all(contact.sha(image.read(lo, hi - lo)) == pin for (lo, hi), pin in RANGES.items())
    assert image.read(0x85fcd, 10) == bytes.fromhex('c780e4000000d05f4800')
    code = contact._Code(image, '.text')
    map_file = Cache(contact.ROOT / 'assets/disc/maps/lockout.map')
    assert contact.sha(map_file.data) == melee.route.hit.reference.CACHE_PIN
    smg = next(tag for tag in map_file.tags.values() if tag['group'] == 'weap' and tag['name'].endswith('\\smg\\smg'))
    records = {off: bytes(map_file.data[smg['offset'] + off:smg['offset'] + off + 16])
               for off in (0x18c, 0x1bc, 0x1cc, 0x1dc, 0x1ec)}
    map_file.data.close()
    map_file.stream.close()
    with contact.OriginalAudioCpu(image, scratch / 'original-melee-event.elf', 0x27f, 0x1f80,
                                  [(FS, 0x1000), (ARENA, ARENA_SIZE), (WRAPPER, 0x1000),
                                   (contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000),
                                   (publisher.NET, 0x18000)]) as cpu:
        warm = boot_allocator(cpu, scratch)
        first, record = capture(cpu, image, code, records, 0, 0)
        second, extra = capture(cpu, image, code, records, 1, record)
        assert len({warm, record, extra}) == 3
    fixtures = scratch / 'fixtures.json'
    rows = [first, second]
    fixtures.write_text(json.dumps(rows))
    print('Both unchanged original B3490 events returned from the real 44-byte allocator and pending-list link', flush=True)
    native, production = production_source(scratch)
    driver = scratch / 'native-event-record.cpp'
    driver.write_text(native)
    compilers, commands = {}, []
    for compiler in ('g++', 'clang++'):
        executable = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-Iinclude', '-Isrc', str(driver), '-o', str(executable)]
        subprocess.run(command, cwd=contact.ROOT, check=True)
        compilers[compiler] = subprocess.check_output([executable, fixtures], text=True).strip()
        commands.append(command)
        print(compilers[compiler], flush=True)
    assert all(contact.sha((contact.ROOT / p).read_bytes()) == pin for p, pin in pins.items())
    result = dict(passed=True, original_sha256=contact.NEW_PIN, reference_cpu='hardware Linux IA-32',
                  original_ranges=[[lo, hi, pin] for (lo, hi), pin in RANGES.items()],
                  original_boot=[0x85a89, 0x85b39], original_prewarmer=0x85e30, prewarmed_block=warm,
                  production=production, compilers=compilers, commands=commands, source_pins=pins,
                  cases=[{k: v for k, v in row.items() if k not in ('before', 'after', 'banks')} for row in rows],
                  scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(result, indent=2) + '\n')


if __name__ == '__main__':
    main()
