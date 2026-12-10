#!/usr/bin/env python3
"""Compare native cache queue draining against physically executed TU1.5."""

import argparse
import ctypes
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import threading

from validate_native_campaign_cache_blocking_read_tu15 import (
    LOCKS, MAP, MAP_HANDLE, MAP_SHA, QUEUE, QUEUE_SIZE, WORKER_STACK, initialize_queue, put, step, word,
)
from validate_native_campaign_cache_read_submission_tu15 import DESTINATION, FilePlatform
from validate_native_campaign_cache_request_queue_tu15 import authenticate as authenticate_queue
from validate_native_campaign_cache_queue_startup_tu15 import source_pins as startup_source_pins
from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, ROOT, RETURN, STACK,
    Xbe, _Code, destinations, frame,
)


HEADER = 'src/campaign/native_campaign_cache_queue_drain_tu15.hpp'
DRAIN, SCAN, WORKER = 0x1a3ca0, 0x123510, 0x123600
RANGES = {DRAIN: (0x1a3cfa, '92232fe0a7be80f6c52ab656a1a3aeef57578f3f3cf4e7ee4f5ee23105166cf7'),
          SCAN: (0x12355e, 'b56d14555124585bffede6e20cb44a1182c741544181dcb1acbe6ca1592c4ddd'),
          WORKER: (0x12369e, '8175ce4457a5e21405dca55c6057a203de9d959d94210cc49e8c26db8dd70bbd')}
CALLERS = {'activation': (0x125418, 0x125424, 0x125429), 'retirement': (0x125570, 0x125579, 0x12557e)}
EDGES = {0x12351b: (0x2e0478, 0x123520, 3), 0x123543: (0x2e0342, 0x123548, 2),
         0x123555: (0x2e0342, 0x12355a, 2), 0x1a3ce0: (0x2dbf74, 0x1a3ce5, 1)}
QUEUE_HEAD, FREE_HEAD, ACTIVE, WORKER_CURRENT = 0x4ef1bc, 0x4ef1b8, 0x569af0, 0x51db10
PRODUCER, PRODUCER_STACK, OUTPUTS = 0x1aab20, 0x100d000, 0x1004380
CASES = (
    ('activation_empty', 'activation', (), 0),
    ('retirement_excluded', 'retirement', (0, 1, 7), 0),
    ('activation_first_group', 'activation', (2,), 0),
    ('retirement_last_group', 'retirement', (6,), 0),
    ('activation_multiple_same_group', 'activation', (4, 4), 0),
    ('retirement_match_after_head', 'retirement', (7, 3, 9), 0),
    ('activation_all_cache_groups', 'activation', (2, 3, 4, 5, 6), 0),
    ('retirement_multichunk_after_idle_yield', 'retirement', (5,), 1),
)


def authenticate(image, code):
    authenticate_queue(image, code)
    for owner, (end, pin) in RANGES.items():
        assert hashlib.sha256(image.read(owner, end - owner)).hexdigest() == pin
    calls = [(site, DRAIN, resume) for _, site, resume in CALLERS.values()]
    calls += [(site, owner, resume) for site, (owner, resume, _) in EDGES.items()]
    calls += [(0x1a3cd4, SCAN, 0x1a3cd9), (0x1a3ce5, SCAN, 0x1a3cea), (0x1235f0, WORKER, 0x1235f5)]
    for site, owner, resume in calls:
        op = code.at(site)
        assert op.bytes[0] == 0xe8 and op.operands[0].imm == owner and site + op.size == resume


class DrainPlatform(FilePlatform):
    def __init__(self, cpu, code, file):
        super().__init__(cpu, code, {MAP_HANDLE: file})
        self.semaphores[LOCKS[0x4ecc28]] = threading.BoundedSemaphore(1)
        self.semaphores[LOCKS[0x4ecc2c]] = threading.BoundedSemaphore(1)
        worker = threading.BoundedSemaphore(150)
        for _ in range(150):
            assert worker.acquire(blocking=False)
        self.semaphores[LOCKS[0x4ecc30]] = worker
        self.worker_registers = None
        self.worker_fp = ctypes.create_string_buffer(512)

    def progress(self, suspended):
        cpu = self.cpu
        saved_fp = ctypes.create_string_buffer(512)
        cpu.trace(14, 0, ctypes.addressof(saved_fp))
        if self.worker_registers is None:
            cpu.prepare(0x1235f0, WORKER_STACK, {})
        else:
            cpu.trace(13, 0, ctypes.addressof(self.worker_registers))
            cpu.trace(15, 0, ctypes.addressof(self.worker_fp))
        regs = cpu.registers()
        owner = word(cpu, QUEUE_HEAD)
        for _ in range(1000):
            if regs.rip in (0x12367c, 0x123699):
                join = regs.rip
                regs = self.step(regs)
                assert regs.rip == 0x123602 and word(cpu, WORKER_CURRENT) == owner
                self.worker_registers = regs
                cpu.trace(14, 0, ctypes.addressof(self.worker_fp))
                break
            regs = self.step(regs)
        else:
            raise AssertionError('Original worker did not complete a scheduling pass')
        cpu.trace(13, 0, ctypes.addressof(suspended))
        cpu.trace(15, 0, ctypes.addressof(saved_fp))
        return [owner, join]


def pending_nodes(cpu):
    nodes = []
    cursor = word(cpu, QUEUE_HEAD)
    while cursor:
        assert cursor not in nodes and len(nodes) < 150
        nodes.append(cursor)
        cursor = word(cpu, cursor + 0x3c)
    return nodes


def publish(platform, groups, multichunk):
    cpu = platform.cpu
    requests = []
    for index, group in enumerate(groups):
        slot = word(cpu, FREE_HEAD)
        priority = 20 - index
        offset = 0x1800 + 0x200 * index
        size = 0x40200 if multichunk else 0x200
        destination = DESTINATION + 0x1000 * index
        done = OUTPUTS + 8 * index
        cpu.write(done, b'\xa5' * 8)
        cpu.write(destination, b'\xa5' * size)
        cpu.write(PRODUCER_STACK, struct.pack('<7I', RETURN, MAP_HANDLE, size, offset, group, priority, done + 4))
        cpu.prepare(PRODUCER, PRODUCER_STACK, {'rbx': done, 'rdx': destination})
        regs = cpu.registers()
        for _ in range(800):
            if regs.rip == RETURN:
                break
            regs = platform.step(regs)
        else:
            raise AssertionError('Original publisher did not return')
        assert word(cpu, slot) == priority and word(cpu, slot + 4) == regs.rax
        assert word(cpu, slot + 0x30) == group and word(cpu, slot + 0x34) == 0x1aaa80
        assert cpu.read(done, 1) == b'\0'
        requests.append(dict(slot=slot, priority=priority, group=group, offset=offset, size=size,
                             destination=destination, done=done, ticket=regs.rax))
    assert pending_nodes(cpu) == [row['slot'] for row in requests]
    return requests


def capture(cpu, code, file, queue, name, route, groups, no_progress):
    cpu.write(QUEUE, queue)
    put(cpu, ACTIVE, 3)
    put(cpu, WORKER_CURRENT, 0)
    platform = DrainPlatform(cpu, code, file)
    requests = publish(platform, groups, bool(no_progress))
    start, caller, join = CALLERS[route]
    base = STACK - 0x120
    cpu.write(base, bytes(i % 253 + 1 for i in range(0x150)))
    gp = [0x81562700 + i * 0x135 + len(groups) * 0x110 for i in range(8)]
    gp[4] = STACK
    cpu.prepare(start, STACK, dict(zip(REGS, gp, strict=True)))
    regs = cpu.registers()
    while regs.rip != DRAIN:
        pc = regs.rip
        regs = step(cpu, regs, code)
    assert pc == caller and word(cpu, regs.rsp) == join
    before = frame(cpu, regs)
    ranges = {base: 0x150, QUEUE: QUEUE_SIZE, WORKER_CURRENT: 4, ACTIVE: 4,
              **{request['done']: 8 for request in requests},
              **{request['destination']: request['size'] for request in requests}}

    def snapshot():
        return [cpu.read(at, length).hex() for at, length in ranges.items()]

    initial = snapshot()
    calls, sites, stores, scans, yields = [], [], [], [], []
    while regs.rip != join:
        pc = regs.rip
        assert any(owner <= pc < RANGES[owner][0] for owner in (DRAIN, SCAN)) and len(sites) < 3000
        sites.append(pc)
        if pc == SCAN:
            scans.append([regs.rsi, pending_nodes(cpu)])
        pending = [(at, width, cpu.read(at, width)) for at, width in destinations(code.at(pc), regs)]
        regs = step(cpu, regs, code)
        stores.extend([pc, at, old.hex(), cpu.read(at, width).hex()] for at, width, old in pending)
        if pc in (0x12354b, 0x12355d):
            value = regs.rax & 0xff
            assert value == any(word(cpu, slot + 0x30) == scans[-1][0] for slot in scans[-1][1])
            scans[-1].append(value)
        if pc not in EDGES:
            continue
        owner, resume, argc = EDGES[pc]
        assert regs.rip == owner
        args = struct.unpack(f'<{argc}I', cpu.read(regs.rsp, argc * 4))
        assert args == (resume, LOCKS[0x4ecc2c], 0xffffffff) if argc == 3 else (
            args == (resume, LOCKS[0x4ecc2c]) if argc == 2 else args == (resume,))
        entry, old = frame(cpu, regs), snapshot()
        while regs.rip != resume:
            regs = platform.step(regs)
        if owner == 0x2dbf74:
            assert pending_nodes(cpu)
            yields.append(None if len(yields) < no_progress else platform.progress(regs))
        calls.append(dict(site=pc, owner=owner, args=args, before=entry, after=frame(cpu, regs),
                          writes=[[at, data] for at, previous, data in zip(ranges, old, snapshot(), strict=True)
                                  if previous != data]))

    assert [group for group, _, _ in scans] == sorted(group for group, _, _ in scans)
    assert [group for group, _, found in scans if not found] == [2, 3, 4, 5, 6]
    assert len(yields) == sum(found for _, _, found in scans)
    assert regs.rsp == STACK and regs.rsi == before['gp'][6] and regs.rdi == before['gp'][7]
    after, final = frame(cpu, regs), snapshot()
    remaining = pending_nodes(cpu)
    processed = [request for request in requests if request['slot'] not in remaining]
    assert all(request['group'] < 2 or request['group'] > 6 for request in requests if request['slot'] in remaining)
    assert len(processed) == sum(value is not None and value[1] == 0x12367c for value in yields)
    assert platform.counts['seek'] == platform.counts['read'] == sum(value is not None for value in yields)
    assert [row[0] for row in platform.file_reads] == [MAP_HANDLE] * platform.counts['read']
    for request in requests:
        done, destination, size = request['done'], request['destination'], request['size']
        if request in processed:
            payload = os.pread(file.fileno(), size, request['offset'])
            assert len(payload) == size and cpu.read(destination, size) == payload
            assert cpu.read(done, 1) == b'\x01' and word(cpu, done + 4) == size
            assert word(cpu, request['slot'] + 4) == 0xffffffff
            request['payload_sha256'] = hashlib.sha256(payload).hexdigest()
        else:
            assert cpu.read(destination, size) == b'\xa5' * size
            assert cpu.read(done, 1) == b'\0' and word(cpu, request['slot'] + 4) == request['ticket']
    for address in (0x4ecc28, 0x4ecc2c):
        lock = platform.semaphores[LOCKS[address]]
        assert lock.acquire(blocking=False)
        lock.release()
    worker_semaphore = platform.semaphores[LOCKS[0x4ecc30]]
    for _ in remaining:
        assert worker_semaphore.acquire(blocking=False)
    assert not worker_semaphore.acquire(blocking=False)
    assert word(cpu, ACTIVE) == 3
    regs = step(cpu, regs, code)
    assert word(cpu, ACTIVE) == 0xffffffff
    return dict(name=name, caller=caller, join=join, before=before, after=after, stores=stores, sites=sites,
                requests=requests, remaining=remaining, scans=scans, yields=yields, file_reads=platform.file_reads,
                calls=calls, banks=[[at, old, new] for at, old, new in zip(ranges, initial, final, strict=True)])


COMPARE = COMPARE_PREFIX.replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"', f'#include "{HEADER.removeprefix("src/")}"').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;',
    'namespace queue = native_campaign_cache_queue_drain_tu15;') + r'''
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

void compare_trace(const json &actual, const json &expected, const char *kind) {
    if (actual == expected) return;
    std::size_t i = 0;
    while (i < actual.size() && i < expected.size() && actual[i] == expected[i]) ++i;
    throw std::runtime_error(std::string(kind) + " differ at " + std::to_string(i) +
        " actual " + (i < actual.size() ? actual[i].dump() : "end") +
        " expected " + (i < expected.size() ? expected[i].dump() : "end"));
}

unsigned compare(const json &fixture) {
    Memory memory;
    for (const auto &bank : fixture.at("banks")) memory.banks.emplace(bank.at(0), unhex(bank.at(1)));
    physics_step_detail::FpScope fp({fixture.at("before").at("fp")[0], fixture.at("before").at("fp")[2]});
    auto sites = json::array(), stores = json::array();
    SourcePhysicsContactRecordObserver observer = [&](const auto &store) {
        stores.push_back(json::array({store.instruction, store.address, hex(store.before), hex(store.written)}));
    };
    SourcePhysicsContactRuntimeServices services;
    services.instruction = [&](std::uint32_t site) { sites.push_back(site); };
    physics_world_runtime_detail::WorldState state{memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
    load_frame(state, fixture.at("before"));
    std::size_t calls = 0;
    const auto dispatch = [&](auto &child, std::uint32_t owner, std::uint32_t site) {
        const auto &edge = fixture.at("calls").at(calls++);
        if (edge.at("owner") != owner || edge.at("site") != site)
            throw std::runtime_error("Cache drain platform owner differs");
        check_frame(child.save(), edge.at("before"), 0xec5u);
        const auto arguments = edge.at("args").template get<std::vector<std::uint32_t>>();
        for (std::size_t i = 0; i < arguments.size(); ++i)
            if (physics_step_detail::r(memory, child.gp[4] + i * 4u) != arguments[i])
                throw std::runtime_error("Cache drain platform call frame differs");
        // The physical scheduler phase ran the real original worker and file
        // service. Reapply its captured effects to isolate scan/drain semantics.
        for (const auto &bank : edge.at("writes")) memory.write(bank.at(0), unhex(bank.at(1)));
        load_frame(child, edge.at("after"));
    };
    queue::CacheQueueDrain(state, dispatch).drain();
    check_frame(state.save(), fixture.at("after"), 0xed5u);
    if (calls != fixture.at("calls").size()) throw std::runtime_error("Missing cache drain platform calls");
    compare_trace(sites, fixture.at("sites"), "instructions");
    compare_trace(stores, fixture.at("stores"), "stores");
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(2))) throw std::runtime_error("Cache drain final bank differs");
    return unsigned(stores.size());
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream input(argv[1]);
    const auto fixtures = json::parse(input);
    unsigned stores = 0;
    for (const auto &row : fixtures) try {
        stores += compare(row);
    } catch (const std::exception &failure) {
        std::cerr << row.at("name") << ": " << failure.what() << '\n';
        return 1;
    }
    std::cout << fixtures.size() << " physical caller returns, " << stores << " ordered stores\n";
}
'''


def source_pins():
    pins = startup_source_pins()
    paths = (HEADER, str(Path(__file__).resolve().relative_to(ROOT)),
             'tools/validate_native_campaign_cache_request_queue_tu15.py',
             'tools/validate_native_campaign_cache_read_submission_tu15.py')
    pins.update({name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in paths})
    return pins


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = Xbe(NEW_DEFAULT)
    code = _Code(image, '.text')
    authenticate(image, code)
    sources = source_pins()
    with MAP.open('rb') as file, OriginalAudioCpu(image, scratch / 'original.elf', 0x27f, 0x1f80,
            extra_declared_regions=[(DESTINATION, 0x41000)]) as cpu:
        assert hashlib.file_digest(file, 'sha256').hexdigest() == MAP_SHA
        queue = initialize_queue(cpu, code)
        rows = []
        for case in CASES:
            try:
                rows.append(capture(cpu, code, file, queue, *case))
            except Exception as failure:
                failure.add_note(case[0])
                raise
        file.seek(0)
        assert hashlib.file_digest(file, 'sha256').hexdigest() == MAP_SHA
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
    labels = ('name', 'caller', 'join', 'requests', 'remaining', 'scans', 'yields', 'file_reads')
    checks = [dict({label: row[label] for label in labels},
                   platform_frames=[{label: call[label] for label in ('site', 'owner', 'args')} for call in row['calls']])
              for row in rows]
    receipt = dict(passed=True, original_sha256=NEW_PIN, original_stock_file=str(MAP.relative_to(ROOT)),
                   original_stock_file_sha256=MAP_SHA, original_source_owners={hex(k): v for k, (_, v) in RANGES.items()},
                   original_instructions_patched=False, original_gameplay_provider_returns_injected=False,
                   source_sha256=sources, compilers=compilers, caller_returns=len(rows),
                   original_scan_returns=sum(len(row['scans']) for row in rows),
                   original_published_requests=sum(len(row['requests']) for row in rows),
                   original_worker_passes=sum(item is not None for row in rows for item in row['yields']),
                   original_group_poll_yields=sum(len(row['yields']) for row in rows),
                   original_completed_requests=sum('payload_sha256' in request for row in rows for request in row['requests']),
                   ordered_stores=sum(len(row['stores']) for row in rows), checks=checks,
                   owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(receipt, indent=2) + '\n')


if __name__ == '__main__':
    main()
