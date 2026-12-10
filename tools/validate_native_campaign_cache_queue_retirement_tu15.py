#!/usr/bin/env python3
"""Compare native cache queue retirement through the original teardown caller."""

import argparse
import ctypes
import hashlib
import json
import mmap
import os
from pathlib import Path
import struct
import subprocess

from validate_native_campaign_cache_blocking_read_tu15 import QUEUE, QUEUE_SIZE, put, step, word
from validate_native_campaign_cache_queue_startup_tu15 import (
    CALLER as STARTUP_CALLER, JOIN as STARTUP_JOIN, TLS_TABLE, TLS_VALUE, HostStartup,
    authenticate as authenticate_startup, source_pins as startup_pins,
)
from validate_native_campaign_cache_signature_lifecycle_tu15 import FS, set_fs
from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, ROOT, RETURN, STACK,
    Xbe, _Code, destinations, frame,
)


HEADER = 'src/campaign/native_campaign_cache_queue_retirement_tu15.hpp'
ENTRY, END, CALLER, JOIN = 0x12080, 0x12130, 0x121d7, 0x121dc
CLOSE, CLOSE_END = 0x120d0, 0x120fe
CLOSE_CALLS = (0x120d6, 0x120e2, 0x120ee, 0x120f9)
HANDLE_CELLS = (0x4ecc24, 0x4ecc30, 0x4ecc2c, 0x4ecc28)
HANDLE_NAMES = ('worker', 'semaphore', 'pending_mutex', 'free_mutex')
BODY_SHA = '7ac2f9f20405fc69274656445eb3e3d3e37ecd6fb3163e11fe0be9cec183e1b0'
CLOSE_SHA = 'c4d741f440b931d9442f77a3161e919bcf143a20db988e5bf2f20bdd6a110cd5'
SDK_SHA = '5f50c0a895dc69ab117b548228ec4384feaf53d19bb98f2984bed5ea0c800f20'
PROVIDERS = {
    0x12091: (0x21bb00, 0x12096, 1), 0x120a4: (0x128110, 0x120a9, 1), 0x120a9: (0x127430, 0x120ae, 1),
    0x120ae: (0x141a0, 0x120b3, 1), 0x120b3: (0x125e20, 0x120b8, 1), 0x120b8: (0x143c90, 0x120bd, 1),
    0x120bd: (0x1435a0, 0x120c2, 1), 0x120d6: (0x2dbe2a, 0x120db, 2), 0x120e2: (0x2dbe2a, 0x120e7, 2),
    0x120ee: (0x2dbe2a, 0x120f3, 2), 0x120f9: (0x2dbe2a, 0x120fe, 2), 0x12110: (0x33b3da, 0x12115, 4),
}
IMPORTS = {
    0x800000bb: (0x2dbe2e, 0x41b624, 1), 0x800000b8: (0x33b3bf, 0x41b6d4, 5),
    0x800000c7: (0x33b3fb, 0x41b6d0, 3), 0x8000012d: (0x2dbc88, 0x41b610, 1),
}
PAGES, PAGE_EXTENT = 0x4000000, 0x80000
STALE_HANDLE = 0xc0000008


def authenticate(image, code):
    authenticate_startup(image, code)
    assert hashlib.sha256(image.read(ENTRY, END - ENTRY)).hexdigest() == BODY_SHA
    assert hashlib.sha256(image.read(CLOSE, CLOSE_END - CLOSE)).hexdigest() == CLOSE_SHA
    assert hashlib.sha256(image.read(0x2dbe2a, 0x1e)).hexdigest() == SDK_SHA
    calls = [(CALLER, ENTRY, JOIN), *((site, owner, join) for site, (owner, join, _) in PROVIDERS.items())]
    for site, owner, join in calls:
        op = code.at(site)
        assert op.bytes[0] == 0xe8 and op.operands[0].imm == owner and site + op.size == join
    for ordinal, (site, cell, _) in IMPORTS.items():
        assert code.at(site).operands[0].mem.disp == cell and word_image(image, cell) == ordinal
    assert code.at(0x1266d6).bytes.hex() == 'c60530044f0001'


def word_image(image, address):
    return struct.unpack('<I', image.read(address, 4))[0]


class HostTeardown(HostStartup):
    def __init__(self, cpu, image, code, scratch, seed):
        super().__init__(cpu, image, code, scratch, seed)
        self.next_page = PAGES
        self.pages = {}
        self.retirements = []
        self.joined = False

    def stop_idle_worker(self):
        assert self.worker_wait is not None and self.worker_wait['site'] == 0x12360a
        assert word(self.cpu, 0x4ef1bc) == 0
        super().close()
        self.joined = True

    def close(self):
        if self.thread is not None and not self.joined:
            self.stop_idle_worker()
        for native in self.pages.values():
            native.close()
        self.pages.clear()

    def step(self, regs):
        if regs.rip not in IMPORTS:
            return super().step(regs)
        ordinal = regs.rip
        site, _, argc = IMPORTS[ordinal]
        join, *args = struct.unpack(f'<{argc + 1}I', self.cpu.read(regs.rsp, 4 * (argc + 1)))
        assert join == site + self.code.at(site).size
        result = 0
        if ordinal == 0x800000b8:
            base, zero_bits, size, allocation, protection = args
            assert word(self.cpu, base) == zero_bits == 0 and protection == 4
            flags = (0x1000, 0x101000)
            assert allocation in flags
            page_len = (word(self.cpu, size) + 0xfff) & ~0xfff
            token = self.next_page
            self.next_page += page_len
            assert page_len > 0 and self.next_page <= PAGES + PAGE_EXTENT
            native = mmap.mmap(-1, page_len)
            self.pages[token] = native
            self.cpu.write(token, native[:])
            put(self.cpu, base, token)
            put(self.cpu, size, page_len)
            self.retirements.append(dict(kind='allocate', token=token, bytes=page_len, flags=allocation))
        elif ordinal == 0x800000c7:
            base, size, operation = args
            assert word(self.cpu, size) == 0 and operation == 0x8000
            token = word(self.cpu, base)
            native = self.pages.pop(token)
            page_len = len(native)
            native.close()
            self.retirements.append(dict(kind='free', token=token, bytes=page_len, flags=operation))
        elif ordinal == 0x800000bb:
            handle, = args
            assert self.joined and not self.thread.is_alive()
            if self.objects.pop(handle, None) is None:
                result = STALE_HANDLE
            self.retirements.append(dict(kind='close', handle=handle, status=result))
        else:
            assert args == [STALE_HANDLE]
            result = 6  # RtlNtStatusToDosError maps invalid handle to ERROR_INVALID_HANDLE.
        regs.rax, regs.rsp, regs.rip = result, regs.rsp + 4 * (argc + 1), join
        self.cpu.trace(13, 0, ctypes.addressof(regs))
        return regs


def original_up_to(platform, entry, join, bound):
    cpu = platform.cpu
    put(cpu, STACK, RETURN)
    cpu.prepare(entry, STACK, {})
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    regs = cpu.registers()
    for _ in range(bound):
        if regs.rip == join:
            return regs
        regs = platform.step(regs)
    raise AssertionError(f'Original {entry:x} did not reach {join:x}')


def capture(cpu, image, code, scratch, seed, backing, stale, active_prefix):
    set_fs(cpu)
    cpu.write(FS, bytes(0x40))
    cpu.write(FS + 0x24, b'\x02')
    put(cpu, FS + 4, TLS_TABLE)
    put(cpu, TLS_TABLE, TLS_VALUE)
    put(cpu, 0x48c920, 0)
    cpu.write(0x4ef1f0, bytes(i % 251 + 1 for i in range(0x1220)))
    base = STACK - 0x600
    ranges = {base: 0x640, QUEUE: QUEUE_SIZE, 0x4ef1f0: 0x1220, 0x4f0430: 1,
              0x50ebb0: 1, 0x4f2c44: 4, 0x4c2aa0: 0x12, 0x52dfd0: 4,
              0x51dafc: 16, TLS_VALUE + 8: 4}
    platform = HostTeardown(cpu, image, code, scratch / f'worker-{seed}.elf', seed)
    try:
        if backing:
            original_up_to(platform, 0x12008, 0x12025, 300)
        arena_backing = word(cpu, 0x51db00)
        assert bool(arena_backing) == backing and (not backing or arena_backing in platform.pages)
        if not active_prefix:
            status = original_up_to(platform, 0x1e0f0, RETURN, 40000)
            assert status.rax & 0xff == 1 and word(cpu, 0x52dfd0) in platform.pages

        original_up_to(platform, STARTUP_CALLER, STARTUP_JOIN, 4500)
        handles = [word(cpu, cell) for cell in HANDLE_CELLS]
        assert len(set(handles)) == 4 and set(handles) == set(platform.objects)
        platform.stop_idle_worker()
        if stale:
            put(cpu, STACK + 4, handles[2])
            status = original_up_to(platform, 0x2dbe2a, RETURN, 80)
            assert status.rax == 1 and handles[2] not in platform.objects
        kernel_start = len(platform.retirements)

        if active_prefix:
            # Enter the authenticated source write setting the active save
            # subsystem marker. Its other runtime owners remain unmounted.
            original_up_to(platform, 0x1266d6, 0x1266dd, 4)
            cpu.write(0x50ebb0, b'\xa5')
        cpu.write(base, bytes((i + seed * 37) % 253 + 1 for i in range(ranges[base])))
        gp = [0xa0813500 + i * 0x341 + seed * 0x29 for i in range(8)]
        gp[4] = STACK
        cpu.prepare(CALLER, STACK, dict(zip(REGS, gp, strict=True)))
        regs = step(cpu, cpu.registers(), code)
        assert regs.rip == ENTRY and word(cpu, regs.rsp) == JOIN
        before = frame(cpu, regs)

        def snapshot():
            return [cpu.read(at, length).hex() for at, length in ranges.items()]

        initial = snapshot()
        sites, stores, calls = [], [], []
        close_before = close_after = None
        close_sites = close_stores = close_calls = None
        while regs.rip != JOIN:
            pc = regs.rip
            assert ENTRY <= pc < END and len(sites) < 2000
            if pc == CLOSE:
                close_before = frame(cpu, regs), snapshot()
                close_sites, close_stores, close_calls = len(sites), len(stores), len(calls)
            if pc == CLOSE_END:
                close_after = dict(before=close_before[0], after=frame(cpu, regs), stores=stores[close_stores:],
                                   sites=sites[close_sites:], calls=calls[close_calls:], banks=[
                                       [at, data, expected] for at, data, expected in zip(ranges, close_before[1], snapshot(), strict=True)])
            sites.append(pc)
            writes = [(regs.rdi, 4)] if pc in (0x120a2, 0x120ce) else destinations(code.at(pc), regs)
            prior = [(at, size, cpu.read(at, size)) for at, size in writes]
            regs = step(cpu, regs, code)
            stores.extend([pc, at, old.hex(), cpu.read(at, size).hex()] for at, size, old in prior)
            if pc not in PROVIDERS:
                continue
            owner, resume, argc = PROVIDERS[pc]
            assert regs.rip == owner
            args = struct.unpack(f'<{argc}I', cpu.read(regs.rsp, argc * 4))
            assert args[0] == resume
            if pc in CLOSE_CALLS:
                assert args[1] == handles[CLOSE_CALLS.index(pc)]
            if pc == 0x12110:
                assert args[1:] == (arena_backing, 0, 0x8000)
            entry, old = frame(cpu, regs), snapshot()
            call = dict(site=pc, owner=owner, args=args, before=entry)
            calls.append(call)
            if active_prefix:
                assert pc == 0x12091 and cpu.read(0x50ebb0, 1) == b'\0'
                call['stop'] = True
                break
            for _ in range(3000):
                if regs.rip == resume:
                    break
                regs = platform.step(regs)
            assert regs.rip == resume
            call.update(after=frame(cpu, regs), writes=[[at, data] for at, previous, data in
                        zip(ranges, old, snapshot(), strict=True) if previous != data])

        kernel = platform.retirements[kernel_start:]
        if not active_prefix:
            assert regs.rsp == STACK and regs.rdi == gp[7]
            assert [event['handle'] for event in kernel if event['kind'] == 'close'] == handles
            assert [event['status'] for event in kernel if event['kind'] == 'close'] == [0, 0, STALE_HANDLE if stale else 0, 0]
            assert [word(cpu, cell) for cell in HANDLE_CELLS] == handles
            assert not platform.objects and not platform.pages and word(cpu, 0x52dfd0) == 0
            assert cpu.read(0x4ef1f0, 0x1220) == bytes(0x1220)
            assert cpu.read(0x51dafc, 16) == bytes(16)
            assert word(cpu, TLS_VALUE + 8) == (6 if stale else 0)
        after, final = frame(cpu, regs), snapshot()
        return dict(name=f'teardown_{seed}', active_prefix=active_prefix, handle_order=dict(zip(HANDLE_NAMES, handles, strict=True)),
                    original_worker=platform.worker_wait, kernel=kernel, before=before, after=after, calls=calls,
                    stores=stores, sites=sites, close_span=close_after,
                    banks=[[at, old, new] for at, old, new in zip(ranges, initial, final, strict=True)])
    finally:
        platform.close()


COMPARE = COMPARE_PREFIX.replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"', f'#include "{HEADER.removeprefix("src/")}"').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;',
    'namespace queue = native_campaign_cache_queue_retirement_tu15;') + r'''
struct ProviderBoundary {};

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

void compare_trace(const json &actual, const json &expected, const char *kind) {
    if (actual == expected) return;
    std::size_t i = 0;
    while (i < actual.size() && i < expected.size() && actual[i] == expected[i]) ++i;
    throw std::runtime_error(std::string(kind) + " differ at " + std::to_string(i) +
        " actual " + (i < actual.size() ? actual[i].dump() : "end") +
        " expected " + (i < expected.size() ? expected[i].dump() : "end"));
}

unsigned compare(const json &fixture, bool close_span, bool expected_boundary) {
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
            throw std::runtime_error("Queue teardown provider differs");
        check_frame(child.save(), edge.at("before"), 0xec5u);
        const auto args = edge.at("args").template get<std::vector<std::uint32_t>>();
        for (std::size_t i = 0; i < args.size(); ++i)
            if (physics_step_detail::r(memory, child.gp[4] + i * 4u) != args[i])
                throw std::runtime_error("Queue teardown platform call frame differs");
        if (edge.value("stop", false)) throw ProviderBoundary{};
        for (const auto &bank : edge.at("writes")) memory.write(bank.at(0), unhex(bank.at(1)));
        load_frame(child, edge.at("after"));
    };
    bool stopped = false;
    try {
        queue::CacheQueueRetirement owner(state, dispatch);
        if (close_span) owner.close_queue_handles();
        else owner.run();
    } catch (ProviderBoundary) {
        stopped = true;
    }
    if (stopped != expected_boundary) throw std::runtime_error("Queue teardown boundary differs");
    check_frame(state.save(), fixture.at("after"), 0xed5u);
    if (calls != fixture.at("calls").size()) throw std::runtime_error("Queue teardown missing providers");
    compare_trace(sites, fixture.at("sites"), "instructions");
    compare_trace(stores, fixture.at("stores"), "stores");
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(2))) throw std::runtime_error("Queue teardown final bank differs");
    return unsigned(stores.size());
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream input(argv[1]);
    const auto fixtures = json::parse(input);
    unsigned returns = 0, boundaries = 0, stores = 0;
    for (const auto &row : fixtures) try {
        const bool prefix = row.at("active_prefix");
        stores += compare(row, false, prefix);
        if (prefix) ++boundaries;
        else {
            compare(row.at("close_span"), true, false);
            ++returns;
        }
    } catch (const std::exception &failure) {
        std::cerr << row.at("name") << ": " << failure.what() << '\n';
        return 1;
    }
    std::cout << returns << " physical caller returns and standalone close spans, "
              << boundaries << " authentic active-save boundary, " << stores << " ordered stores\n";
}
'''


def source_pins():
    pins = startup_pins()
    for name in (HEADER, str(Path(__file__).resolve().relative_to(ROOT))):
        pins[name] = hashlib.sha256((ROOT / name).read_bytes()).hexdigest()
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
    rows = []
    for seed, profile in enumerate(((False, False, False), (True, False, False), (True, True, False), (False, False, True))):
        with OriginalAudioCpu(image, scratch / f'original-{seed}.elf', 0x27f, 0x1f80,
                              extra_declared_regions=[(PAGES, PAGE_EXTENT)]) as cpu:
            try:
                rows.append(capture(cpu, image, code, scratch, seed, *profile))
            except Exception as failure:
                failure.add_note(f'teardown profile {seed} {profile}')
                raise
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
    checks = [dict({key: row[key] for key in ('name', 'active_prefix', 'handle_order', 'original_worker', 'kernel')},
                   provider_frames=[{key: call[key] for key in ('site', 'owner', 'args')} for call in row['calls']]) for row in rows]
    receipt = dict(passed=True, original_sha256=NEW_PIN, original_owner_sha256=BODY_SHA, close_span_sha256=CLOSE_SHA,
                   close_sdk_sha256=SDK_SHA, original_caller=CALLER, original_caller_return=JOIN,
                   original_instructions_patched=False, original_gameplay_provider_returns_injected=False,
                   source_sha256=sources, compilers=compilers,
                   original_caller_returns=sum(not row['active_prefix'] for row in rows),
                   qualified_close_spans=sum(row['close_span'] is not None for row in rows),
                   close_calls=sum(len(row['close_span']['calls']) for row in rows if row['close_span'] is not None),
                   ordered_stores=sum(len(row['stores']) for row in rows), checks=checks,
                   owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(receipt, indent=2) + '\n')


if __name__ == '__main__':
    main()
