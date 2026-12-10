#!/usr/bin/env python3
"""Compare TU1.5 queued read progress with real original host file outcomes."""

import argparse
import ctypes
from dataclasses import dataclass
import errno
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

from capstone import Cs, CS_ARCH_X86, CS_MODE_32
from validate_native_campaign_cache_blocking_read_tu15 import (
    IMPORTS, MAP, MAP_SHA, QUEUE, QUEUE_SIZE, Platform, authenticate as authenticate_blocking,
    initialize_queue, put, step, u32, word,
)
from validate_native_campaign_cache_signature_lifecycle_tu15 import FS, KERNEL_BASE, kernel_bytes, set_fs
from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, ROOT, RETURN,
    STACK, Xbe, _Code, destinations, frame,
)


HEADER = 'src/campaign/native_campaign_cache_read_progress_tu15.hpp'
ENTRY, END, WORKER, WORKER_CALL, WORKER_JOIN = 0x1aaa80, 0x1aab19, 0x123600, 0x123639, 0x12363c
CHUNK_LIMIT, SLOTS, FREE, PENDING, SEQUENCE = 0x47b148, 0x4ecc38, 0x4ef1b8, 0x4ef1bc, 0x4ecc34
ENQUEUE, WORKER_SEEN = 0x1aab20, 0x51db10
HANDLE, OUTPUTS, DESTINATION = 0x670, 0x1004600, 0x4000000
PUBLISHER_STACK, COMPETING_DESTINATION = 0x100d000, DESTINATION + 0x90000
UNLINK, UNLINK_SITE, UNLINK_JOIN, UNLINK_WAIT = 0x1233f0, 0x12364f, 0x123654, 0x1233f8
TLS_POINTERS, TLS_VALUE, LAST_ERROR, TLS_INDEX = 0x1004200, 0x1004300, 0x1004308, 0x48c920
RTL_CALL, RTL_ORDINAL, RTL_ENTRY, RTL_END = 0x2dbc88, 0x8000012d, 0x80023653, 0x80023723
STATUS_INVALID_HANDLE, STATUS_EOF = 0xc0000008, 0xc0000011
OWNERS = {
    ENTRY: (END, '579fb4394c1a6f1e916fedebe10aaea7acdd872f470d24ae7fdece4abb00fc7c'),
    WORKER: (0x12369e, '8175ce4457a5e21405dca55c6057a203de9d959d94210cc49e8c26db8dd70bbd'),
    0x1233f0: (0x123448, 'ad13105df7209331999269d20fac58256b85e00f7c16144b95e7dd1f3296d67c'),
}
EDGES = {0x1aaab8: (0x2dc378, 0x1aaabd, 20), 0x1aaad6: (0x2dc131, 0x1aaadb, 24)}
WORKER_EDGES = {
    0x12360a: (0x2e0478, 0x12360f, 12), 0x123618: (0x2e0478, 0x12361d, 12),
    0x12362a: (0x2e0342, 0x12362f, 8), UNLINK_WAIT: (0x2e0478, 0x1233fd, 12),
    0x12341c: (0x2e0342, 0x123421, 8), 0x123442: (0x2e0342, 0x123447, 8),
    0x12365d: (0x2e0478, 0x123662, 12), 0x123677: (0x2e0342, 0x12367c, 8),
    0x123694: (0x2e02c4, 0x123699, 16),
}


@dataclass(frozen=True)
class Case:
    name: str
    position: int
    total: int
    has_count: bool = True
    failure: str = ''
    sequence: int = 0
    competing_priorities: tuple[int, ...] = ()


def authenticate(image, code, kernel):
    authenticate_blocking(image, code)
    for owner, (end, pin) in OWNERS.items():
        assert hashlib.sha256(image.read(owner, end - owner)).hexdigest() == pin
    assert code.at(WORKER_CALL).bytes.hex() == 'ff5634'
    assert code.at(UNLINK_SITE).operands[0].imm == UNLINK and UNLINK_SITE + code.at(UNLINK_SITE).size == UNLINK_JOIN
    for site, (owner, resume, _) in (EDGES | WORKER_EDGES).items():
        op = code.at(site)
        assert op.bytes[0] == 0xe8 and op.operands[0].imm == owner and site + op.size == resume
    assert u32(image.read(0x41b610, 4)) == RTL_ORDINAL
    assert code.at(RTL_CALL).operands[0].mem.disp == 0x41b610
    assert KERNEL_BASE + u32(kernel, u32(kernel, 0x2dc) + (301 - 1) * 4) == RTL_ENTRY
    assert hashlib.sha256(kernel[RTL_ENTRY - KERNEL_BASE:RTL_END - KERNEL_BASE]).hexdigest() == (
        '9473f53e951680c531d3e341264567df38def483706d340f709d0c9e99ad1a26')
    limit = u32(image.read(CHUNK_LIMIT, 4))
    assert limit == 0x40000
    return limit


class FileWorker(Platform):
    def __init__(self, cpu, code, file, kernel, failure):
        super().__init__(cpu, code, file)
        self.kernel = kernel
        self.kernel_decoder = Cs(CS_ARCH_X86, CS_MODE_32)
        self.failure = failure
        self.events = []
        self.credits = 0

    def step(self, regs):
        if regs.rip == RTL_ORDINAL:
            assert struct.unpack('<II', self.cpu.read(regs.rsp, 8)) == (0x2dbc8e, STATUS_INVALID_HANDLE)
            self.counts['rtl_status_conversion'] += 1
            regs.rip = RTL_ENTRY
            self.cpu.trace(13, 0, ctypes.addressof(regs))
            return regs
        if RTL_ENTRY <= regs.rip < RTL_END:
            offset = regs.rip - KERNEL_BASE
            op = next(self.kernel_decoder.disasm(bytes(self.kernel[offset:offset + 15]), regs.rip, count=1))
            assert self.cpu.read(op.address, op.size) == op.bytes
            self.cpu.trace(9)
            return self.cpu.wait_stop()
        imported = IMPORTS.get(regs.rip)
        if imported is None:
            return super().step(regs)
        pc, _, argc, operation = imported
        if operation == 'wait':
            on_worker = word(self.cpu, regs.rsp + 4) == 0x33
            result = super().step(regs)
            if on_worker:
                assert self.credits > 0
                self.credits -= 1
            return result
        if operation not in ('seek', 'read', 'signal'):
            return super().step(regs)
        resume, *args = struct.unpack(f'<{argc + 1}I', self.cpu.read(regs.rsp, 4 * (argc + 1)))
        assert resume == pc + self.code.at(pc).size
        self.counts[operation] += 1
        if operation == 'signal':
            handle, count, previous = args
            assert handle == 0x33 and count == 1
            self.semaphores[handle].release()
            if previous:
                put(self.cpu, previous, self.credits)
            self.credits += count
            regs.rax, regs.rsp, regs.rip = 0, regs.rsp + 4 * (argc + 1), resume
            self.cpu.trace(13, 0, ctypes.addressof(regs))
            return regs
        status = 0
        closed = self.failure == operation
        fd = -1 if closed else self.file.fileno()
        if operation == 'seek':
            handle, output, position, width, information_class = args
            assert (handle, width, information_class) == (HANDLE, 8, 0xe)
            offset = struct.unpack('<Q', self.cpu.read(position, width))[0]
            try:
                assert os.lseek(fd, offset, os.SEEK_SET) == offset
            except OSError as fault:
                assert closed and fault.errno == errno.EBADF
                status = STATUS_INVALID_HANDLE
            else:
                assert not closed
                self.cpu.write(output, struct.pack('<II', 0, width))
            event = dict(operation=operation, offset=offset, error=errno.EBADF if closed else 0, status=status)
        else:
            handle, event, notify, context, output, buffer, requested, explicit_offset = args
            assert (handle, event, notify, context, explicit_offset) == (HANDLE, 0, 0, 0, 0)
            offset = os.lseek(self.file.fileno(), 0, os.SEEK_CUR)
            try:
                payload = os.read(fd, requested)
            except OSError as fault:
                assert closed and fault.errno == errno.EBADF
                payload, status = b'', STATUS_INVALID_HANDLE
            else:
                assert not closed
                if payload:
                    self.cpu.write(buffer, payload)
                elif requested:
                    status = STATUS_EOF
            self.cpu.write(output, struct.pack('<II', status, len(payload)))
            event = dict(operation=operation, offset=offset, error=errno.EBADF if closed else 0, status=status,
                         buffer=buffer, requested=requested, bytes=len(payload))
        self.events.append(event)
        regs.rax, regs.rsp, regs.rip = status, regs.rsp + 4 * (argc + 1), resume
        self.cpu.trace(13, 0, ctypes.addressof(regs))
        return regs


def run_until(platform, regs, stop, budget=1600):
    for _ in range(budget):
        if regs.rip == stop:
            return regs
        regs = platform.step(regs)
    raise AssertionError(f'Original execution did not reach {stop:x} from {regs.rip:x}')


def cases(file, limit):
    length = os.fstat(file.fileno()).st_size
    index_header = os.pread(file.fileno(), 0x800, 0)
    metadata = u32(index_header, 0x10) + u32(index_header, 0x14)
    yield Case('zero_with_count', metadata, 0)
    yield Case('zero_without_count', metadata, 0, False)
    yield Case('one_sector', metadata, 0x200)
    yield Case('below_limit', metadata, limit - 1)
    yield Case('exact_limit', metadata, limit)
    yield Case('two_chunks', metadata, limit + 0x200)
    yield Case('three_chunks_without_count', metadata, 2 * limit + 0x1ff, False)
    yield Case('short_at_eof', length - 0x200, 0x400)
    yield Case('short_second_chunk', length - limit - 0x200, limit + 0x400)
    yield Case('empty_at_eof', length, 0x200)
    yield Case('invalid_seek', metadata, 0x200, failure='seek')
    yield Case('invalid_read_after_seek', metadata, 0x200, failure='read')
    yield Case('valid_seek_low_sentinel', 0xffffffff, 0x200)
    yield Case('head_with_successor', metadata, 0x200, sequence=0x22, competing_priorities=(2,))
    yield Case('non_head_next', metadata, 0x200, sequence=0xffffff, competing_priorities=(9, 3))
    yield Case('non_head_middle', metadata, 0x200, sequence=0xffffffff, competing_priorities=(10, 8, 5, 2))
    yield Case('non_head_tail', metadata, 0x200, sequence=0x800000, competing_priorities=(9, 8, 7))


def activate(cpu, platform, queue, case, seed):
    cpu.write(QUEUE, queue)
    put(cpu, SEQUENCE, case.sequence)
    put(cpu, WORKER_SEEN, 0)
    put(cpu, LAST_ERROR, 0xabc01000 + seed)
    put(cpu, TLS_INDEX, 0)
    cpu.write(FS, bytes(0x40))
    put(cpu, FS + 4, TLS_POINTERS)
    cpu.write(FS + 0x24, b'\x02')
    put(cpu, TLS_POINTERS, TLS_VALUE)
    cpu.write(OUTPUTS, b'\xa5' * 0x80)
    cpu.write(DESTINATION, b'\xa5' * max(1, case.total))
    cpu.write(STACK - 0x600, bytes([seed + 1]) * 0x650)
    cpu.write(STACK, struct.pack('<7I', RETURN, HANDLE, case.total, case.position, 2, 6,
                                OUTPUTS + 4 if case.has_count else 0))
    cpu.prepare(ENQUEUE, STACK, {'rbx': OUTPUTS, 'rdx': DESTINATION})
    regs = run_until(platform, cpu.registers(), RETURN)
    assert word(cpu, PENDING) == SLOTS and cpu.read(OUTPUTS, 1) == b'\0'
    assert regs.rax == word(cpu, SLOTS + 4) == (case.sequence << 8 & 0xffffffff)
    cpu.prepare(WORKER, STACK - 0x200, {})
    return cpu.registers()


def enqueue_competing(cpu, platform, suspended, case):
    saved_fp = ctypes.create_string_buffer(512)
    cpu.trace(14, 0, ctypes.addressof(saved_fp))
    assert cpu.read(OUTPUTS, 1) == b'\1'
    tickets = {}
    for index, priority in enumerate(case.competing_priorities, 1):
        output = OUTPUTS + index * 8
        destination = COMPETING_DESTINATION + index * 0x200
        slot = SLOTS + index * 0x40
        cpu.write(PUBLISHER_STACK, struct.pack('<7I', RETURN, HANDLE, 0x200, case.position, 3, priority, output + 4))
        cpu.prepare(ENQUEUE, PUBLISHER_STACK, {'rbx': output, 'rdx': destination})
        regs = run_until(platform, cpu.registers(), RETURN)
        tickets[slot] = regs.rax
        assert regs.rax == word(cpu, slot + 4) and cpu.read(output, 1) == b'\0'
        assert word(cpu, slot) == priority
    cpu.trace(13, 0, ctypes.addressof(suspended))
    cpu.trace(15, 0, ctypes.addressof(saved_fp))
    return tickets


def capture_callback(cpu, code, platform, regs, case, number, limit):
    assert regs.rip == ENTRY and struct.unpack('<2I', cpu.read(regs.rsp, 8)) == (WORKER_JOIN, SLOTS + 8)
    payload = SLOTS + 8
    before = frame(cpu, regs)
    initial_position, initial_progress = word(cpu, payload + 12), word(cpu, payload + 20)
    transfer = min(case.total - initial_progress, limit)
    area = max(1, transfer)
    ranges = {STACK - 0x600: 0x650, SLOTS: 0x40, OUTPUTS: 8, LAST_ERROR: 4, CHUNK_LIMIT: 4,
              DESTINATION + initial_progress: area}

    def snapshot():
        return [cpu.read(at, size).hex() for at, size in ranges.items()]

    initial = snapshot()
    edges, stores, sites = [], [], []
    while regs.rip != WORKER_JOIN:
        pc = regs.rip
        assert ENTRY <= pc < END and len(sites) < 80
        sites.append(pc)
        writes = [(at, size, cpu.read(at, size)) for at, size in destinations(code.at(pc), regs)]
        regs = step(cpu, regs, code)
        stores.extend([pc, at, before.hex(), cpu.read(at, size).hex()] for at, size, before in writes)
        if pc not in EDGES:
            continue
        owner, resume, width = EDGES[pc]
        assert regs.rip == owner
        arguments = cpu.read(regs.rsp, width)
        submitted = struct.unpack(f'<{width // 4}I', arguments)
        if owner == 0x2dc378:
            assert submitted == (resume, HANDLE, initial_position, before['gp'][4] - 4, 0)
            assert word(cpu, submitted[3]) == 0
        else:
            assert submitted == (resume, HANDLE, DESTINATION + initial_progress, transfer, before['gp'][4] + 4, 0)
        observed, previous, events = frame(cpu, regs), snapshot(), len(platform.events)
        regs = run_until(platform, regs, resume)
        updated = snapshot()
        io = platform.events[events:]
        assert len(io) == 1
        edges.append(dict(site=pc, owner=owner, arguments=arguments.hex(), before=observed, after=frame(cpu, regs),
                          io=io[0], writes=[[at, new] for at, old, new in zip(ranges, previous, updated, strict=True)
                                            if old != new and at != DESTINATION + initial_progress]))
    completed = len(edges) == 2
    assert completed == (case.failure != 'seek' and initial_position != 0xffffffff)
    transferred = edges[1]['io']['bytes'] if completed else 0
    assert regs.rsp == before['gp'][4] + 8
    assert regs.rax == int(initial_progress + transferred == case.total or transferred < transfer)
    assert word(cpu, payload + 20) == initial_progress + transferred
    assert word(cpu, payload + 12) == (initial_position + transferred) & 0xffffffff
    if case.has_count:
        assert word(cpu, OUTPUTS + 4) == (initial_progress + transferred if completed else 0xa5a5a5a5)
    assert cpu.read(OUTPUTS, 1) == b'\0'
    last_error = word(cpu, LAST_ERROR)
    if case.failure:
        assert last_error == 6
    if initial_position == 0xffffffff:
        assert last_error == 0 and not completed
    final = snapshot()
    row = dict(name=f'{case.name}/{number}', callback_site=WORKER_CALL, callback_result=regs.rax,
               position=initial_position, initial_progress=initial_progress, chunk=transfer, transferred=transferred,
               last_error=last_error, before=before, after=frame(cpu, regs), edges=edges, stores=stores, sites=sites,
               banks=[[at, old, new] for at, old, new in zip(ranges, initial, final, strict=True)])
    return regs, row


def capture_pass(cpu, code, platform, regs, case, number, limit):
    assert regs.rip == (0x123602 if number else WORKER)
    before = frame(cpu, regs)
    initial_progress = word(cpu, SLOTS + 0x1c)
    transfer_area = max(1, min(case.total - initial_progress, limit))
    ranges = {STACK - 0x600: 0x650, QUEUE: QUEUE_SIZE, OUTPUTS: 0x80, LAST_ERROR: 4, CHUNK_LIMIT: 4,
              WORKER_SEEN: 4, DESTINATION + initial_progress: transfer_area}

    def snapshot():
        return [cpu.read(at, size).hex() for at, size in ranges.items()]

    initial = snapshot()
    edges, stores, sites = [], [], []
    live_ticket = word(cpu, SLOTS + 4)
    competing_tickets = {}

    def advance(regs, target):
        while regs.rip != target:
            pc = regs.rip
            assert (WORKER <= pc < OWNERS[WORKER][0] or UNLINK <= pc < OWNERS[UNLINK][0]) and len(sites) < 200
            sites.append(pc)
            writes = [(at, size, cpu.read(at, size)) for at, size in destinations(code.at(pc), regs)]
            regs = step(cpu, regs, code)
            stores.extend([pc, at, old.hex(), cpu.read(at, size).hex()] for at, size, old in writes)
            if pc == UNLINK_SITE:
                assert regs.rip == UNLINK and regs.rsi == SLOTS and word(cpu, regs.rsp) == UNLINK_JOIN
            if pc not in WORKER_EDGES:
                continue
            owner, resume, size = WORKER_EDGES[pc]
            assert regs.rip == owner
            arguments = cpu.read(regs.rsp, size)
            assert u32(arguments) == resume
            observed, previous = frame(cpu, regs), snapshot()
            if pc == UNLINK_WAIT and case.competing_priorities:
                assert word(cpu, regs.rsp + 4) == word(cpu, 0x4ecc2c)
                assert word(cpu, SLOTS + 4) == live_ticket
                competing_tickets.update(enqueue_competing(cpu, platform, regs, case))
            regs = run_until(platform, regs, resume)
            updated = snapshot()
            edges.append(dict(site=pc, owner=owner, arguments=arguments.hex(), before=observed, after=frame(cpu, regs),
                              writes=[[at, new] for at, old, new in zip(ranges, previous, updated, strict=True)
                                      if old != new]))
        return regs

    regs = advance(regs, ENTRY)
    assert regs.rsi == SLOTS and word(cpu, WORKER_SEEN) == SLOTS
    regs, callback = capture_callback(cpu, code, platform, regs, case, number, limit)
    edges.extend(callback['edges'])
    stores.extend(callback['stores'])
    sites.extend(callback['sites'])
    terminal = bool(regs.rax)
    join = 0x12367c if terminal else 0x123699
    regs = advance(regs, join)
    retired_site = None
    published = []
    if terminal:
        assert cpu.read(OUTPUTS, 1) == b'\x01' and word(cpu, FREE) == SLOTS
        assert word(cpu, SLOTS + 4) == 0xffffffff
        cursor = word(cpu, PENDING)
        for slot in sorted(competing_tickets, key=lambda at: word(cpu, at), reverse=True):
            assert cursor == slot and word(cpu, slot + 4) == competing_tickets[slot]
            published.append([slot, competing_tickets[slot]])
            cursor = word(cpu, slot + 0x3c)
        assert cursor == 0 and platform.credits == len(published)
        invalidations = [site for site, at, _, written in stores if at == SLOTS + 4 and written == 'ffffffff']
        expected_site = 0x123435 if any(priority > 6 for priority in case.competing_priorities) else 0x12340f
        assert invalidations == [expected_site]
        retired_site = invalidations[0]
        traversal = max(0, sum(priority > 6 for priority in case.competing_priorities) - 1)
        assert sites.count(0x123427) == traversal
    else:
        assert cpu.read(OUTPUTS, 1) == b'\0' and word(cpu, PENDING) == SLOTS and word(cpu, FREE) != SLOTS
        assert word(cpu, SLOTS + 4) == live_ticket and platform.credits == 1
    callback['original_worker_join'] = join
    worker = dict(name=callback['name'], initial=not number, join=join, edges=edges, stores=stores, sites=sites,
                  initial_ticket=live_ticket, ticket_invalidation=retired_site, remaining_queue=published,
                  traversed_predecessors=sites.count(0x123427),
                  before=before, after=frame(cpu, regs),
                  banks=[[at, old, new] for at, old, new in zip(ranges, initial, snapshot(), strict=True)])
    return regs, callback, worker


def capture_case(cpu, code, file, kernel, queue, case, seed, limit):
    platform = FileWorker(cpu, code, file, kernel, case.failure)
    regs = activate(cpu, platform, queue, case, seed)
    callbacks, workers = [], []
    for number in range(4):
        regs, callback, worker = capture_pass(cpu, code, platform, regs, case, number, limit)
        callbacks.append(callback)
        workers.append(worker)
        if regs.rip == 0x12367c:
            return callbacks, workers
        regs = platform.step(regs)
    raise AssertionError(f'Original worker did not finish {case.name}')


COMPARE = COMPARE_PREFIX.replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"',
    '#include "campaign/native_campaign_cache_read_progress_tu15.hpp"\n'
    '#include <cerrno>\n#include <fcntl.h>\n#include <unistd.h>').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;',
    'namespace progress = native_campaign_cache_read_progress_tu15;') + r'''
void load_frame(physics_world_runtime_detail::WorldState &state, const json &data) {
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = data.at("gp").get<decltype(abi.gp)>();
    abi.eflags = data.at("flags");
    abi.fs_base = 0x1004000u;
    abi.x87_status = data.at("fp")[1];
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{data.at("fp")[0], data.at("fp")[2]};
    const auto xmm = unhex(data.at("xmm"));
    std::memcpy(abi.xmm.data(), xmm.data(), xmm.size());
    state.load(abi);
}

void file_operation(int file, const json &io, Memory &memory) {
    const auto expected_error = io.at("error").get<int>();
    const int descriptor = expected_error ? -1 : file;
    const auto position = io.at("offset").get<off_t>();
    if (io.at("operation") == "seek") {
        const auto moved = ::lseek(descriptor, position, SEEK_SET);
        if (expected_error ? moved != -1 || errno != expected_error : moved != position)
            throw std::runtime_error("Native test seek outcome differs");
        return;
    }
    if (::lseek(file, 0, SEEK_CUR) != position) throw std::runtime_error("Native test read lost its file position");
    const auto requested = io.at("requested").get<unsigned>();
    std::vector<std::byte> payload(std::max(requested, 1u));
    const auto count = ::read(descriptor, payload.data(), requested);
    if (expected_error ? count != -1 || errno != expected_error : count != io.at("bytes").get<ssize_t>())
        throw std::runtime_error("Native test read outcome differs");
    if (count > 0) memory.write(io.at("buffer"), std::span(payload).first(count));
}

unsigned compare(const json &fixture, int file) {
    Memory memory;
    for (const auto &bank : fixture.at("banks")) memory.banks.emplace(bank.at(0), unhex(bank.at(1)));
    physics_step_detail::FpScope fp({fixture.at("before").at("fp")[0], fixture.at("before").at("fp")[2]});
    auto stores = json::array(), sites = json::array();
    SourcePhysicsContactRecordObserver observer = [&](const auto &store) {
        stores.push_back(json::array({store.instruction, store.address, hex(store.before), hex(store.written)}));
    };
    SourcePhysicsContactRuntimeServices services;
    services.instruction = [&](std::uint32_t site) { sites.push_back(site); };
    physics_world_runtime_detail::WorldState state{memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
    load_frame(state, fixture.at("before"));
    std::size_t next = 0;
    const auto dispatch = [&](auto &child, std::uint32_t owner, std::uint32_t site) {
        const auto &edge = fixture.at("edges").at(next++);
        if (edge.at("owner") != owner || edge.at("site") != site)
            throw std::runtime_error("Read progress provider differs");
        check_frame(child.save(), edge.at("before"), 0xec5u);
        const auto expected = unhex(edge.at("arguments"));
        std::vector<std::byte> args(expected.size());
        memory.read(child.gp[4], args);
        if (args != expected) throw std::runtime_error("Read progress provider frame differs");
        if (edge.contains("io")) file_operation(file, edge.at("io"), memory);
        // Preserve the original SDK call's recorded register/scratch effects.
        // File data and OS outcomes above came from the owned native file.
        for (const auto &bank : edge.at("writes")) memory.write(bank.at(0), unhex(bank.at(1)));
        load_frame(child, edge.at("after"));
    };
    if (fixture.contains("initial")) {
        const auto join = progress::ReadWorkerPass(state, dispatch).run(fixture.at("initial"));
        if (join != fixture.at("join")) throw std::runtime_error("Read worker join differs");
    } else {
        progress::ReadProgress(state, dispatch).run();
    }
    check_frame(state.save(), fixture.at("after"), 0xec5u);
    if (next != fixture.at("edges").size() || sites != fixture.at("sites") || stores != fixture.at("stores"))
        throw std::runtime_error("Read progress execution/store order differs");
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(2))) throw std::runtime_error("Read progress final bank differs");
    return unsigned(stores.size());
}

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    std::ifstream input(argv[1]);
    const auto fixtures = json::parse(input);
    const int file = ::open(argv[2], O_RDONLY | O_CLOEXEC);
    if (file == -1) return 2;
    unsigned stores = 0, composed_stores = 0;
    for (const auto *name : {"callbacks", "workers"})
        for (const auto &row : fixtures.at(name)) try {
            const auto compared = compare(row, file);
            if (row.contains("initial")) composed_stores += compared;
            else stores += compared;
        } catch (const std::exception &failure) {
            std::cerr << name << " " << row.at("name") << ": " << failure.what() << '\n';
            ::close(file);
            return 1;
        }
    ::close(file);
    std::cout << fixtures.at("callbacks").size() << " physical read-progress returns, " << stores << " callback stores, "
              << fixtures.at("workers").size() << " composed worker passes, " << composed_stores << " worker and callback stores\n";
}
'''


def source_pins():
    paths = (HEADER, 'src/physics/runtime/physics_world_runtime_internal.hpp',
             'src/physics/runtime/physics_contact_runtime_internal.hpp', 'src/physics/runtime/physics_step_internal.hpp',
             'src/physics/runtime/physics_solver_internal.hpp', 'tools/original_audio_cpu.py',
             'tools/validate_native_campaign_menu_local_users_tu15.py', 'tools/validate_native_campaign_game_exit_tu15.py',
             'tools/validate_native_campaign_cache_blocking_read_tu15.py', 'tools/validate_native_campaign_cache_build_check_tu15.py',
             'tools/validate_native_campaign_cache_signature_lifecycle_tu15.py',
             'tools/validate_native_campaign_cache_sha1_tu15.py', str(Path(__file__).resolve().relative_to(ROOT)))
    return {path: hashlib.sha256((ROOT / path).read_bytes()).hexdigest() for path in paths}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = Xbe(NEW_DEFAULT)
    code = _Code(image, '.text')
    kernel = kernel_bytes(image)
    limit = authenticate(image, code, kernel)
    sources = source_pins()
    with MAP.open('rb') as file:
        assert hashlib.file_digest(file, 'sha256').hexdigest() == MAP_SHA
        with OriginalAudioCpu(image, scratch / 'original.elf', 0x27f, 0x1f80, extra_declared_regions=[
                (DESTINATION, 0x92000), (KERNEL_BASE, len(kernel))]) as cpu:
            cpu.write(KERNEL_BASE, kernel)
            set_fs(cpu)
            queue = initialize_queue(cpu, code)
            rows, workers = [], []
            for seed, case in enumerate(cases(file, limit)):
                try:
                    callbacks, passes = capture_case(cpu, code, file, kernel, queue, case, seed, limit)
                    rows.extend(callbacks)
                    workers.extend(passes)
                except Exception as failure:
                    failure.add_note(case.name)
                    raise
        file.seek(0)
        assert hashlib.file_digest(file, 'sha256').hexdigest() == MAP_SHA

    fixture = scratch / 'original-returns.json'
    fixture.write_text(json.dumps(dict(callbacks=rows, workers=workers), separators=(',', ':')))
    probe = scratch / 'compare.cpp'
    probe.write_text(COMPARE)
    compilers = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        subprocess.run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                        '-Iinclude', '-Isrc', str(probe), '-o', str(binary)], cwd=ROOT, check=True)
        compilers[compiler] = subprocess.check_output([binary, fixture, MAP], text=True).strip()
        print(compiler, compilers[compiler], flush=True)
    assert source_pins() == sources
    keys = ('name', 'callback_site', 'callback_result', 'position', 'initial_progress', 'chunk', 'transferred',
            'last_error', 'original_worker_join')
    service_fields = ('site', 'owner', 'arguments', 'io')
    worker_fields = ('initial_ticket', 'ticket_invalidation', 'remaining_queue', 'traversed_predecessors')
    checks = [dict({key: row[key] for key in keys}, service_frames=[
        {key: edge[key] for key in service_fields} for edge in row['edges']], worker_service_frames=[
        {key: edge[key] for key in service_fields if key in edge} for edge in worker['edges'] if 'io' not in edge],
        worker_unlink={key: worker[key] for key in worker_fields} if worker['ticket_invalidation'] else None)
        for row, worker in zip(rows, workers, strict=True)]
    receipt = dict(passed=True, original_sha256=NEW_PIN, original_source_owners={hex(k): v[1] for k, v in OWNERS.items()},
                   original_instructions_patched=False, original_gameplay_provider_returns_injected=False,
                   original_file=str(MAP), original_file_sha256=MAP_SHA, source_sha256=sources, compilers=compilers,
                   callback_returns=len(rows), ordered_stores=sum(len(row['stores']) for row in rows),
                   terminated=sum(row['callback_result'] for row in rows),
                   rescheduled=sum(not row['callback_result'] for row in rows),
                   provider_frames=sum(len(row['edges']) for row in rows),
                   worker_passes=len(workers), worker_and_callback_stores=sum(len(row['stores']) for row in workers),
                   head_unlinks=sum(row['ticket_invalidation'] == 0x12340f for row in workers),
                   non_head_unlinks=sum(row['ticket_invalidation'] == 0x123435 for row in workers),
                   composed_provider_frames=sum(len(row['edges']) for row in workers), checks=checks,
                   owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(receipt, indent=2) + '\n')


if __name__ == '__main__':
    main()
