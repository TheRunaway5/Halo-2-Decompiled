#!/usr/bin/env python3
"""Compare native cache queue startup against unchanged TU1.5 and host resources."""

import argparse
import ctypes
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import threading

from validate_native_campaign_cache_blocking_read_tu15 import QUEUE, QUEUE_SIZE, put, step, u32, word
from validate_native_campaign_cache_signature_lifecycle_tu15 import FS, set_fs
from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, ROOT, STACK, Xbe, _Code, destinations, frame,
)


HEADER = 'src/campaign/native_campaign_cache_queue_startup_tu15.hpp'
ENTRY, END, CALLER, JOIN = 0x123450, 0x123510, 0x12040, 0x12045
THREAD, THREAD_WORK, THREAD_WAIT = 0x1235f0, 0x123600, 0x12360a
TLS_TABLE, TLS_VALUE = 0x1004100, 0x1004200
STORAGE, DESCRIPTOR = 0x506ba0, 0x50eba0
BODY_SHA = 'bb7aa70d9119f40a6e76ab1975fb5313ca8b58ca1fad3d033498dd879f3bcd5e'
THREAD_SHA = '5705e4b44c5c00ed8004fcd227ac2c5d499484f3f24727f1d64ffc86a9e781f6'
EDGES = {
    0x12349e: (0x2e02ea, 0x1234a3, [0, 0, 0]),
    0x1234ae: (0x2e02ea, 0x1234b3, [0, 0, 0]),
    0x1234c3: (0x2e0269, 0x1234c8, [0, 0, 150, 0]),
    0x1234fd: (0x2dc0b6, 0x123502, [0, 0x4000, THREAD, 0, 0, 0]),
    0x12350a: (0x2dbea6, 0x12350f, None),
}
IMPORTS = {
    0x800000c0: (0x2e0312, 0x41b730, 3, 'mutex'),
    0x800000c1: (0x2e0294, 0x41b728, 4, 'semaphore'),
    0x800000ff: (0x2dc0ef, 0x41b6a4, 10, 'thread'),
    0x800000f6: (0x2dbeb6, 0x41b68c, 3, 'reference'),
    0x8000008f: (0x2dbed8, 0x41b688, 2, 'priority'),
    0x800000fa: (0x2dbee1, 0x41b684, 0, 'dereference'),
}


def authenticate(image, code):
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    assert hashlib.sha256(image.read(ENTRY, END - ENTRY)).hexdigest() == BODY_SHA
    assert hashlib.sha256(image.read(THREAD, 5)).hexdigest() == THREAD_SHA
    assert code.at(CALLER).operands[0].imm == ENTRY and code.at(THREAD).operands[0].imm == THREAD_WORK
    for site, (owner, continuation, _) in EDGES.items():
        op = code.at(site)
        assert op.bytes[0] == 0xe8 and op.operands[0].imm == owner and site + op.size == continuation
    for ordinal, (site, cell, _, _) in IMPORTS.items():
        assert code.at(site).operands[0].mem.disp == cell and u32(image.read(cell, 4)) == ordinal
    assert code.at(THREAD_WAIT).operands[0].imm == 0x2e0478
    assert u32(image.read(0x41b738, 4)) == 0x800000ea
    assert code.at(0x12345d).bytes.hex() == 'f3ab'


def trace_worker(cpu, code, cold_queue, handle):
    cpu.write(QUEUE, cold_queue)
    cpu.prepare(THREAD, STACK, {})
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    regs = cpu.registers()
    instructions = []
    for _ in range(80):
        if regs.rip == 0x800000ea:
            break
        instructions.append(regs.rip)
        regs = step(cpu, regs, code)
    assert THREAD in instructions and THREAD_WORK in instructions and THREAD_WAIT in instructions
    assert regs.rip == 0x800000ea and struct.unpack('<5I', cpu.read(regs.rsp, 20)) == (0x2e0385, handle, 1, 0, 0)
    assert word(cpu, 0x4ef1bc) == 0
    return dict(entry=THREAD, source_body=THREAD_WORK, site=THREAD_WAIT, kernel_target=regs.rip,
                wake_handle=handle, original_instructions=len(instructions))


class HostStartup:
    def __init__(self, cpu, image, code, scratch, seed):
        self.cpu, self.image, self.code, self.scratch = cpu, image, code, scratch
        self.alias = 0xf5a01001 + seed * 0x40
        self.objects = {}
        self.thread = None
        self.worker_handle = 0
        self.thread_reference = 0
        self.worker_wait = None
        self.failure = None
        self.ready = threading.Event()
        self.stop = threading.Event()
        self.provider_frames = []

    def bind(self, value):
        handle = self.alias + len(self.objects)
        self.objects[handle] = value
        return handle

    def create_worker(self):
        cold_queue = self.cpu.read(QUEUE, QUEUE_SIZE)
        wake_handle = word(self.cpu, 0x4ecc30)
        semaphore = self.objects[wake_handle]

        def worker():
            try:
                with OriginalAudioCpu(self.image, self.scratch, 0x27f, 0x1f80) as cpu:
                    self.worker_wait = trace_worker(cpu, self.code, cold_queue, wake_handle)
                    self.ready.set()
                    semaphore.acquire()  # Real native wait. Teardown supplies the only release.
                    assert self.stop.is_set()
            except BaseException as exc:
                self.failure = exc
                self.ready.set()

        self.thread = threading.Thread(target=worker, name='original-cache-worker')
        self.thread.start()
        assert self.ready.wait(10) and self.failure is None and self.thread.is_alive()
        self.worker_handle = self.bind(self.thread)
        self.worker_wait['host_thread_created'] = True
        return self.worker_handle

    def close(self):
        if self.thread is not None:
            self.stop.set()
            self.objects[word(self.cpu, 0x4ecc30)].release()
            self.thread.join(10)
            assert not self.thread.is_alive() and self.failure is None

    def step(self, regs):
        chosen = IMPORTS.get(regs.rip)
        if not chosen:
            return step(self.cpu, regs, self.code)
        at, _, argc, name = chosen
        resume, *args = struct.unpack(f'<{argc + 1}I', self.cpu.read(regs.rsp, 4 * (argc + 1)))
        assert resume == at + self.code.at(at).size
        event = dict(source_site=at, kernel_ordinal=regs.rip, owner=name, arguments=args)
        result = 0
        if name == 'mutex':
            result_out, attributes, owned = args
            assert attributes == owned == 0
            put(self.cpu, result_out, self.bind(threading.RLock()))
        elif name == 'semaphore':
            result_out, attributes, initial, maximum = args
            assert (attributes, initial, maximum) == (0, 0, 150)
            semaphore = threading.BoundedSemaphore(maximum)
            for _ in range(maximum - initial):
                assert semaphore.acquire(blocking=False)
            put(self.cpu, result_out, self.bind(semaphore))
        elif name == 'thread':
            output, extension, stack_bytes, tls_bytes, ident, entry, context, flags, unused, wrapper = args
            assert (extension, stack_bytes, ident, entry, context, flags, unused, wrapper) == (0, 0x4000, 0, THREAD, 0, 0, 0, 0x2dc01e)
            assert tls_bytes == word(self.cpu, 0x56ee18) and word(self.cpu, output) == 0x4000
            put(self.cpu, output, self.create_worker())
        elif name == 'reference':
            handle, kind, output = args
            assert handle == self.worker_handle and self.objects[handle] is self.thread and kind == 0x80000103
            assert self.thread.is_alive() and not self.thread_reference
            self.thread_reference = self.bind(self.thread)
            put(self.cpu, output, self.thread_reference)
        elif name == 'priority':
            reference, increment = args
            assert reference == self.thread_reference and increment == 1 and self.objects[reference] is self.thread
            native_thread = self.thread.native_id
            result = os.sched_getparam(native_thread).sched_priority
            try:
                os.sched_setparam(native_thread, os.sched_param(result + increment))
            except OSError as failure:
                event['host_priority_error'] = failure.errno
            else:
                event['host_priority_error'] = 0
        else:
            assert regs.rcx == self.thread_reference and self.objects.pop(self.thread_reference) is self.thread
            self.thread_reference = 0
        self.provider_frames.append(event)
        regs.rax, regs.rsp, regs.rip = result, regs.rsp + 4 * (argc + 1), resume
        self.cpu.trace(13, 0, ctypes.addressof(regs))
        return regs


def capture(cpu, image, code, scratch, seed):
    lengths = {STACK - 0x400: 0x450, QUEUE: QUEUE_SIZE, STORAGE: 0x8000, DESCRIPTOR: 12, TLS_VALUE + 8: 4}
    for at, size in lengths.items():
        cpu.write(at, bytes(((at + seed * 11 + i) % 251) + 1 for i in range(size)))
    seeds = (0, 0xfffffff1, 0x81234451)
    put(cpu, 0x4ecc34, seeds[seed])
    put(cpu, 0x4ef1c0, seeds[-seed - 1])
    put(cpu, 0x56ee18, seed * 0x40)
    cpu.write(FS, bytes(0x40))
    cpu.write(FS + 0x24, b'\x02')
    put(cpu, FS + 4, TLS_TABLE)
    put(cpu, TLS_TABLE, TLS_VALUE)
    put(cpu, 0x48c920, 0)
    cpu.prepare(CALLER, STACK, dict(zip(REGS, [0x71232300 + seed * 0x219 + index * 0x17 if index != 4 else STACK
                                               for index in range(8)], strict=True)))
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    regs = step(cpu, cpu.registers(), code)
    assert regs.rip == ENTRY and word(cpu, regs.rsp) == JOIN
    before = frame(cpu, regs)

    def snapshot():
        return {at: cpu.read(at, size) for at, size in lengths.items()}

    initial = snapshot()
    calls, sites, stores = [], [], []
    platform = HostStartup(cpu, image, code, scratch / f'worker-{seed}.elf', seed)
    try:
        while regs.rip != JOIN:
            pc = regs.rip
            assert ENTRY <= pc < END and len(sites) < 3600
            sites.append(pc)
            destinations_here = [(regs.rdi, 4)] if pc == 0x12345d else destinations(code.at(pc), regs)
            prior = [(at, size, cpu.read(at, size)) for at, size in destinations_here]
            regs = step(cpu, regs, code)
            stores.extend([pc, at, data.hex(), cpu.read(at, size).hex()] for at, size, data in prior)
            if pc not in EDGES:
                continue
            owner, resume, args = EDGES[pc]
            if args is None:
                args = [platform.worker_handle, 1]
            assert regs.rip == owner
            arguments = cpu.read(regs.rsp, 4 * (len(args) + 1))
            assert struct.unpack(f'<{len(args) + 1}I', arguments) == (resume, *args)
            edge_before, memory_before = frame(cpu, regs), snapshot()
            for _ in range(250):
                if regs.rip == resume:
                    break
                regs = platform.step(regs)
            assert regs.rip == resume
            updated = snapshot()
            calls.append(dict(site=pc, owner=owner, resume=resume, frame=arguments.hex(), before=edge_before,
                              after=frame(cpu, regs), writes=[[at, data.hex()] for at, data in updated.items()
                                                              if memory_before[at] != data]))
        assert regs.rsp == STACK and regs.rax == 1
        assert word(cpu, 0x4ecc24) == platform.worker_handle and word(cpu, 0x4ef1b8) == 0x4ecc38 and not word(cpu, 0x4ef1bc)
        assert word(cpu, 0x4ecc34) == seeds[seed] and word(cpu, 0x4ef1c0) == seeds[-seed - 1]
        assert cpu.read(STORAGE, lengths[STORAGE]) == initial[STORAGE]
        assert struct.unpack('<3I', cpu.read(DESCRIPTOR, 12)) == (0, STORAGE, 0x8000)
        for index in range(150):
            node = 0x4ecc38 + index * 0x40
            words = struct.unpack('<16I', cpu.read(node, 0x40))
            assert words == (0, 0xffffffff, *([0] * 13), 0 if index == 149 else node + 0x40)
        final = snapshot()
        return dict(name=f'startup_{seed}', before=before, after=frame(cpu, regs), calls=calls,
                    stores=stores, sites=sites, worker=platform.worker_wait, kernel_frames=platform.provider_frames,
                    banks=[[at, initial[at].hex(), final[at].hex()] for at in lengths])
    finally:
        platform.close()


COMPARE = COMPARE_PREFIX.replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"',
    '#include "campaign/native_campaign_cache_queue_startup_tu15.hpp"').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;',
    'namespace startup = native_campaign_cache_queue_startup_tu15;') + r'''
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

unsigned compare(const json &fixture) {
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
        const auto &edge = fixture.at("calls").at(next++);
        if (edge.at("owner") != owner || edge.at("site") != site)
            throw std::runtime_error("Cache queue startup owner differs");
        check_frame(child.save(), edge.at("before"), 0xed5u);
        const auto expected = unhex(edge.at("frame"));
        std::vector<std::byte> args(expected.size());
        memory.read(child.gp[4], args);
        if (args != expected) throw std::runtime_error("Cache queue startup service frame differs");
        // Reuse observed original SDK effects here to isolate constructor
        // semantics. The original phase acquired real host objects.
        for (const auto &bank : edge.at("writes")) memory.write(bank.at(0), unhex(bank.at(1)));
        load_frame(child, edge.at("after"));
    };
    startup::start_queue(state, dispatch);
    check_frame(state.save(), fixture.at("after"), 0xed5u);
    if (next != fixture.at("calls").size() || sites != fixture.at("sites") || stores != fixture.at("stores"))
        throw std::runtime_error("Cache queue startup instruction or store order differs");
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(2))) throw std::runtime_error("Cache queue startup final bank differs");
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
    std::cout << fixtures.size() << " physical constructor returns, " << stores << " ordered stores\n";
}
'''


def source_pins():
    paths = (HEADER, 'src/physics/runtime/physics_world_runtime_internal.hpp',
             'src/physics/runtime/physics_contact_runtime_internal.hpp', 'src/physics/runtime/physics_step_internal.hpp',
             'src/physics/runtime/physics_solver_internal.hpp', 'tools/original_audio_cpu.py',
             'tools/validate_native_campaign_menu_local_users_tu15.py', 'tools/validate_native_campaign_game_exit_tu15.py',
             'tools/validate_native_campaign_cache_blocking_read_tu15.py', 'tools/validate_native_campaign_cache_build_check_tu15.py',
             'tools/validate_native_campaign_cache_signature_lifecycle_tu15.py',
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
    with OriginalAudioCpu(image, scratch / 'startup.elf', 0x27f, 0x1f80) as cpu:
        set_fs(cpu)
        rows = [capture(cpu, image, code, scratch, seed) for seed in range(3)]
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
    checks = [dict(name=row['name'], worker=row['worker'], kernel_frames=row['kernel_frames'],
                   sdk_frames=[{key: edge[key] for key in ('site', 'owner', 'resume', 'frame')} for edge in row['calls']])
              for row in rows]
    receipt = dict(passed=True, original_sha256=NEW_PIN, constructor_sha256=BODY_SHA, thread_entry_sha256=THREAD_SHA,
                   original_caller=CALLER, original_caller_return=JOIN, original_instructions_patched=False,
                   original_gameplay_provider_returns_injected=False, source_sha256=sources, compilers=compilers,
                   constructor_returns=len(rows), ordered_stores=sum(len(row['stores']) for row in rows),
                   sdk_frames=sum(len(row['calls']) for row in rows), kernel_frames=sum(len(row['kernel_frames']) for row in rows),
                   physical_worker_first_waits=sum(row['worker'] is not None for row in rows), checks=checks,
                   owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(receipt, indent=2) + '\n')


if __name__ == '__main__':
    main()
