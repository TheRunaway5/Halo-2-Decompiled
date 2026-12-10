#!/usr/bin/env python3
"""Compare TU1.5 request construction, allocation, and queue publication."""

import argparse
from contextlib import ExitStack
import ctypes
import hashlib
import json
from pathlib import Path
import os
import struct
import subprocess

from validate_native_campaign_cache_blocking_read_tu15 import (
    QUEUE, QUEUE_SIZE, initialize_queue, put, step, word,
)
from validate_native_campaign_cache_read_submission_tu15 import (
    DESTINATION, ENTRY as SELECT_FILE, FILE_PINS, LOWER, LOWER_CALL, LOWER_JOIN, LOWER_SHA,
    OUTPUTS, RECORD, RECORD_BYTES, FilePlatform, Profile, authenticate as authenticate_submission,
    initialize, profiles,
)
from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, ROOT, RETURN,
    Xbe, _Code, destinations, frame,
)


HEADER = 'src/campaign/native_campaign_cache_request_queue_tu15.hpp'
SUBMITTED, FREE_HEAD, QUEUED_HEAD, SEQUENCE = 0x4ef1c0, 0x4ef1b8, 0x4ef1bc, 0x4ecc34
OLD_DONE, OLD_DESTINATION, OLD_STACK = 0x1004380, DESTINATION + 0xa00, 0x100d000
OUTER_SHA = {LOWER: LOWER_SHA, 0x123270: 'efbb5471a0aec261578108c12b90848bbe1df2f84b6b73111357e267706a750a',
             0x123380: 'fc2c31bf6c3947199b75c28478710baa3c2575388b5a23c96de850fb01ed7bc8',
             0x1232c0: 'a1b521a76c8861d2c9871428bb3ee42dc8dc5a6a3dad0472bc91508eceb57c11',
             0x1ab330: 'e27eff3ed2783813a7e32bdf4298f320f9883774dde182887736e498f28dff8a'}
RANGES = {LOWER: 0x1aabb7, 0x123270: 0x1232b6, 0x123380: 0x1233ee, 0x1232c0: 0x12337a, 0x1ab330: 0x1ab3bc}
BOUNDARIES = {
    0x12327b: (0x2e0478, 0x123280, 12), 0x1232a2: (0x2e0342, 0x1232a7, 8),
    0x1232ab: (0x2dbf74, 0x1232b0, 4), 0x12338c: (0x2e0478, 0x123391, 12),
    0x123392: (0x1232c0, 0x123397, 8), 0x1233c9: (0x2e0342, 0x1233ce, 8),
    0x1233e4: (0x2e02c4, 0x1233e9, 16),
}


def authenticate(image, code):
    authenticate_submission(image, code)
    for start, end in RANGES.items():
        assert hashlib.sha256(image.read(start, end - start)).hexdigest() == OUTER_SHA[start]
    internal = ((0x1aab80, 0x123270, 0x1aab85), (0x1aabaa, 0x123380, 0x1aabaf))
    for site, owner, resume in (*internal, *((site, owner, resume) for site, (owner, resume, _) in BOUNDARIES.items())):
        op = code.at(site)
        assert op.bytes[0] == 0xe8 and op.operands[0].imm == owner and site + op.size == resume
    assert code.at(0x1aab95).bytes.hex() == 'f3a5'


def enqueue_older(platform, regs, handle, priority, depth=0):
    cpu = platform.cpu
    available = word(cpu, FREE_HEAD)
    done = OLD_DONE + 8 * depth
    destination = OLD_DESTINATION + 0x200 * depth
    stack = OLD_STACK - 0x100 * depth
    saved_fp = ctypes.create_string_buffer(512)
    cpu.trace(14, 0, ctypes.addressof(saved_fp))
    cpu.write(done, b'\xff\xff\xff\xff\x81\x82\x83\x84')
    cpu.write(destination, b'\xa5' * 0x200)
    cpu.write(stack, struct.pack('<7I', RETURN, handle, 0x200, 0x1800, 3, priority, done + 4))
    cpu.prepare(LOWER, stack, {'rbx': done, 'rdx': destination})
    current = cpu.registers()
    while current.rip != RETURN:
        current = platform.step(current)
    assert word(cpu, QUEUED_HEAD) == RECORD and word(cpu, FREE_HEAD) == available + RECORD_BYTES
    assert word(cpu, available + 4) == current.rax and cpu.read(done, 1) == b'\0'
    cpu.trace(13, 0, ctypes.addressof(regs))
    cpu.trace(15, 0, ctypes.addressof(saved_fp))


def case_inputs(files):
    for profile in profiles(files):
        yield f'{profile.route}_{profile.selector}', profile, 'empty'
    yield 'occupied_prepend', Profile('blocking', 0, 3, 0x1800, 0x200, 55), 'prepend'
    yield 'occupied_append', Profile('animation', 1, 4, 0x1a00, 0x200, 72), 'append'
    yield 'exhausted_then_recycled', Profile('blocking', 0, 5, 0x1c00, 0x200, 99), 'exhausted'
    yield 'occupied_compare_insert', Profile('blocking', 0, 3, 0x1e00, 0x200, 141), 'compare_insert'
    yield 'occupied_compare_append', Profile('blocking', 0, 4, 0x2000, 0x200, 207), 'compare_append'


def capture(cpu, image, code, files, queue, name, profile, pending):
    (regs, caller, base, stack_size, slots, encoded, group, priority, done,
     count) = initialize(cpu, image, queue, profile)
    platform = FilePlatform(cpu, code, dict(zip(slots.values(), files, strict=True)))
    if pending != 'empty':
        compare_existing = pending.startswith('compare_')
        old_priority = priority + 2 if compare_existing else priority + (1 if pending == 'append' else -1)
        existing_handle = next(iter(slots.values()))
        enqueue_older(platform, regs, existing_handle, old_priority)
        if compare_existing:
            enqueue_older(platform, regs, existing_handle, priority + (1 if pending == 'compare_append' else -1), 1)
        if pending == 'exhausted':
            # The other slots are held in this exhaustion fixture. One live
            # request remains queued so its authentic worker can recycle it.
            put(cpu, FREE_HEAD, 0)
    put(cpu, SUBMITTED, 0xffffffff if profile.selector == 3 else profile.generation)
    for _ in range(120):
        pc = regs.rip
        regs = step(cpu, regs, code)
        if regs.rip == LOWER:
            assert pc == LOWER_CALL
            break
    assert regs.rip == LOWER

    request = struct.unpack('<7I', cpu.read(regs.rsp, 28))
    _, handle, size, offset, _, _, _ = request
    assert request == (LOWER_JOIN, handle, profile.size, profile.offset, group, priority, count)
    assert regs.rbx == done and regs.rdx == DESTINATION
    before, sequence = frame(cpu, regs), word(cpu, SEQUENCE)
    initial_count = word(cpu, SUBMITTED)
    initial_free = word(cpu, FREE_HEAD)
    expected_slot = initial_free if initial_free else RECORD
    expected_ticket = (sequence << 8 & 0xffffffff) | ((expected_slot - RECORD) // RECORD_BYTES)
    bank_ranges = {base: stack_size, QUEUE: QUEUE_SIZE, OUTPUTS: 8, OLD_DONE: 16,
                   OLD_DESTINATION: 0x400, DESTINATION: profile.size, 0x51db10: 4}

    def snapshot():
        return [cpu.read(at, length).hex() for at, length in bank_ranges.items()]

    initial = snapshot()
    edges, sites, stores = [], [], []
    comparisons = 0
    while regs.rip != LOWER_JOIN:
        pc = regs.rip
        assert any(start <= pc < RANGES[start] for start in (LOWER, 0x123270, 0x123380)) and len(sites) < 150
        sites.append(pc)
        writes = [(regs.rdi, 4)] if pc == 0x1aab95 else destinations(code.at(pc), regs)
        previous = [(at, length, cpu.read(at, length)) for at, length in writes]
        regs = step(cpu, regs, code)
        stores.extend([pc, at, data.hex(), cpu.read(at, length).hex()] for at, length, data in previous)
        if pc not in BOUNDARIES:
            continue
        owner, resume, size = BOUNDARIES[pc]
        assert regs.rip == owner
        arguments = cpu.read(regs.rsp, size)
        assert word(cpu, regs.rsp) == resume
        edge_before, bank_before = frame(cpu, regs), snapshot()
        for _ in range(900):
            if regs.rip == resume:
                break
            comparisons += int(regs.rip == 0x1ab330)
            regs = platform.step(regs)
        assert regs.rip == resume
        if owner == 0x2dbf74:
            assert pending == 'exhausted' and cpu.read(OLD_DONE, 1) == b'\0'
            platform.complete(regs, OLD_DONE)
            assert word(cpu, OLD_DONE + 4) == 0x200 and word(cpu, FREE_HEAD) == RECORD
        updated = snapshot()
        edges.append(dict(site=pc, owner=owner, frame=arguments.hex(), before=edge_before, after=frame(cpu, regs),
                          writes=[[at, data] for at, old, data in zip(bank_ranges, bank_before, updated, strict=True)
                                  if old != data]))

    assert regs.rax == expected_ticket and regs.rsp == before['gp'][4] + 28
    assert word(cpu, SUBMITTED) == (initial_count + 1) & 0xffffffff and word(cpu, SEQUENCE) == sequence + 1
    assert cpu.read(done, 1) == b'\0' and word(cpu, expected_slot + 4) == expected_ticket
    next_node = RECORD if pending == 'prepend' else RECORD + RECORD_BYTES if pending == 'compare_insert' else 0
    descriptor = (priority, expected_ticket, handle, DESTINATION, profile.size, offset, count, 0, 0, 0, 0, 0,
                  group, 0x1aaa80, done, next_node)
    assert struct.unpack('<16I', cpu.read(expected_slot, RECORD_BYTES)) == descriptor
    pending_head = word(cpu, QUEUED_HEAD)
    links = {'empty': [expected_slot], 'exhausted': [expected_slot], 'prepend': [expected_slot, RECORD],
             'append': [RECORD, expected_slot], 'compare_insert': [RECORD, expected_slot, RECORD + RECORD_BYTES],
             'compare_append': [RECORD, RECORD + RECORD_BYTES, expected_slot]}[pending]
    cursor = pending_head
    for node in links:
        assert cursor == node
        cursor = word(cpu, node + 0x3c)
    assert cursor == 0
    assert comparisons == int(pending.startswith('compare_'))
    after, final = frame(cpu, regs), snapshot()

    # Check the original queued result separately from constructing/publishing
    # the request. This worker uses real cache files at the platform boundary.
    file_record = None
    if pending in ('empty', 'exhausted'):
        platform.complete(regs, done)
        file_record = platform.file_reads[-1]
        assert file_record[:4] == [handle, offset, DESTINATION, profile.size]
        if count:
            assert word(cpu, count) == file_record[4]
    return dict(name=name, caller=caller[1] if caller else None, encoded_offset=encoded, request=list(request),
                queue=descriptor, ticket=expected_ticket, slot=expected_slot, links=links, profile=pending, comparisons=comparisons,
                worker_read=file_record, original_platform_calls=dict(platform.counts),
                before=before, after=after, stores=stores, sites=sites, providers=edges,
                banks=[[at, data, expected] for at, data, expected in zip(bank_ranges, initial, final, strict=True)])


COMPARE = COMPARE_PREFIX.replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"',
    '#include "campaign/native_campaign_cache_request_queue_tu15.hpp"\n#include "platform/native_tu15_async_order.hpp"').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;',
    'namespace request = native_campaign_cache_request_queue_tu15;') + r'''
void load_frame(physics_world_runtime_detail::WorldState &state, const json &data) {
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = data.at("gp").get<decltype(abi.gp)>();
    abi.eflags = data.at("flags");
    abi.x87_status = data.at("fp")[1];
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{data.at("fp")[0], data.at("fp")[2]};
    const auto xmm = unhex(data.at("xmm"));
    std::memcpy(abi.xmm.data(), xmm.data(), xmm.size());
    state.load(abi);
}

unsigned compare(const json &fixture, bool compose_order) {
    Memory memory;
    for (const auto &bank : fixture.at("banks")) memory.banks.emplace(bank.at(0), unhex(bank.at(1)));
    physics_step_detail::FpScope fp({fixture.at("before").at("fp")[0], fixture.at("before").at("fp")[2]});
    auto stores = json::array(), sites = json::array();
    SourcePhysicsContactRecordObserver observer;
    SourcePhysicsContactRuntimeServices services;
    if (!compose_order) {
        services.instruction = [&](std::uint32_t site) { sites.push_back(site); };
        observer = [&](const auto &store) {
            stores.push_back(json::array({store.instruction, store.address, hex(store.before), hex(store.written)}));
        };
    }
    physics_world_runtime_detail::WorldState state{memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
    load_frame(state, fixture.at("before"));
    std::size_t next = 0;
    unsigned comparisons = 0;
    const auto dispatch = [&](auto &child, std::uint32_t owner, std::uint32_t site) {
        const auto &edge = fixture.at("providers").at(next++);
        if (edge.at("owner") != owner || edge.at("site") != site)
            throw std::runtime_error("Request queue child owner differs");
        check_frame(child.save(), edge.at("before"), 0xec5u);
        const auto expected = unhex(edge.at("frame"));
        std::vector<std::byte> arguments(expected.size());
        memory.read(child.gp[4], arguments);
        if (arguments != expected) throw std::runtime_error("Request queue call frame differs");
        if (compose_order && owner == 0x1232c0u) {
            const bool admitted = native_async_order_detail::insert(child, owner, [&](auto &ordering) {
                ++comparisons;
                if (!native_async_order_detail::compare(ordering, 0x1ab330u))
                    throw std::runtime_error("Native queue comparison declined");
            });
            if (!admitted) throw std::runtime_error("Native queue insertion declined");
            check_frame(child.save(), edge.at("after"), 0xed5u);
            for (const auto &bank : edge.at("writes"))
                if (memory.banks.at(bank.at(0)) != unhex(bank.at(1))) throw std::runtime_error("Native queue insertion bank differs");
            return;
        }
        // The untouched original services have their own OS/worker backing.
        // Applying those observed effects here isolates the native queue bodies.
        for (const auto &bank : edge.at("writes")) memory.write(bank.at(0), unhex(bank.at(1)));
        load_frame(child, edge.at("after"));
    };
    request::ReadRequestQueue(state, dispatch).submit();
    check_frame(state.save(), fixture.at("after"), 0xed5u);
    if (next != fixture.at("providers").size()) throw std::runtime_error("Request queue did not call all owners");
    if (compose_order && comparisons != fixture.at("comparisons").get<unsigned>())
        throw std::runtime_error("Native queue comparison count differs");
    if (!compose_order && (sites != fixture.at("sites") || stores != fixture.at("stores")))
        throw std::runtime_error("Request queue instruction or store order differs");
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(2))) throw std::runtime_error("Request queue final bank differs");
    return unsigned(stores.size());
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream input(argv[1]);
    const auto fixtures = json::parse(input);
    unsigned stores = 0;
    for (const auto &row : fixtures) try {
        stores += compare(row, false);
        compare(row, true);
    } catch (const std::exception &failure) {
        std::cerr << row.at("name") << ": " << failure.what() << '\n';
        return 1;
    }
    std::cout << fixtures.size() << " exact request-queue returns, " << stores
              << " ordered stores, " << fixtures.size() << " native ordering compositions\n";
}
'''


def source_pins():
    paths = (HEADER, 'src/platform/native_tu15_async_order.hpp', 'src/platform/native_tu15_async_queue_abi.hpp',
             'include/halo2/native_tu15_async_queue_kernel.hpp', 'src/physics/runtime/native_tu15_raw_x87_scope.hpp',
             'src/physics/runtime/physics_world_runtime_internal.hpp', 'src/physics/runtime/physics_contact_runtime_internal.hpp',
             'src/physics/runtime/physics_step_internal.hpp', 'src/physics/runtime/physics_solver_internal.hpp',
             'tools/original_audio_cpu.py', 'tools/validate_native_campaign_menu_local_users_tu15.py',
             'tools/validate_native_campaign_game_exit_tu15.py', 'tools/validate_native_campaign_cache_blocking_read_tu15.py',
             'tools/validate_native_campaign_cache_build_check_tu15.py', 'tools/validate_native_campaign_cache_read_submission_tu15.py',
             str(Path(__file__).resolve().relative_to(ROOT)))
    return {path: hashlib.sha256((ROOT / path).read_bytes()).hexdigest() for path in paths}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = Xbe(NEW_DEFAULT)
    code = _Code(image, '.text')
    authenticate(image, code)
    sources = source_pins()
    with ExitStack() as opened:
        files = [opened.enter_context((ROOT / 'assets/disc/maps' / name).open('rb')) for name, _ in FILE_PINS]
        assert all(hashlib.file_digest(file, 'sha256').hexdigest() == pin for file, (_, pin) in zip(files, FILE_PINS))
        with OriginalAudioCpu(image, scratch / 'original.elf', 0x27f, 0x1f80,
                              extra_declared_regions=[(DESTINATION, 0x1000)]) as cpu:
            queue = initialize_queue(cpu, code)
            rows = []
            for name, profile, pending in case_inputs(files):
                try:
                    rows.append(capture(cpu, image, code, files, queue, name, profile, pending))
                except Exception as failure:
                    failure.add_note(name)
                    raise
        for file in files:
            file.seek(0)
        assert all(hashlib.file_digest(file, 'sha256').hexdigest() == pin for file, (_, pin) in zip(files, FILE_PINS))
    fixture = scratch / 'original-returns.json'
    fixture.write_text(json.dumps(rows, separators=(',', ':')))
    probe = scratch / 'compare.cpp'
    probe.write_text(COMPARE)
    compilers = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        subprocess.run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                        '-Iinclude', '-Isrc', str(probe), '-o', str(binary)], cwd=ROOT, check=True)
        compilers[compiler] = subprocess.check_output([binary, fixture], text=True).strip()
        print(compiler, compilers[compiler], flush=True)
    assert source_pins() == sources
    keys = ('name', 'caller', 'encoded_offset', 'request', 'queue', 'ticket', 'slot', 'links', 'profile', 'comparisons',
            'worker_read', 'original_platform_calls')
    results = [dict({key: row[key] for key in keys}, providers=[
        {key: edge[key] for key in ('site', 'owner', 'frame')} for edge in row['providers']]) for row in rows]
    receipt = dict(passed=True, original_sha256=NEW_PIN, original_source_owners={hex(k): v for k, v in OUTER_SHA.items()},
                   original_instructions_patched=False, original_gameplay_provider_returns_injected=False,
                   original_files=dict(FILE_PINS), source_sha256=sources, compilers=compilers,
                   cases=len(rows), native_order_compositions=len(rows),
                   native_order_comparisons=sum(row['comparisons'] for row in rows),
                   ordered_stores=sum(len(row['stores']) for row in rows),
                   original_provider_frames=sum(len(row['providers']) for row in rows), checks=results,
                   owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(receipt, indent=2) + '\n')


if __name__ == '__main__':
    main()
