#!/usr/bin/env python3
"""Qualify the production native locale loader with original TU1.5 instructions."""

import argparse
from contextlib import ExitStack
import ctypes
import errno
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

from capstone import Cs, CS_ARCH_X86, CS_MODE_32
from validate_native_campaign_cache_blocking_read_tu15 import IMPORTS, QUEUE, QUEUE_SIZE, initialize_queue, put, step, u32, word
from validate_native_campaign_cache_read_progress_tu15 import (
    LAST_ERROR, RTL_END, RTL_ENTRY, RTL_ORDINAL, TLS_INDEX, TLS_POINTERS, TLS_VALUE,
    authenticate as authenticate_worker,
)
from validate_native_campaign_cache_read_submission_tu15 import FilePlatform
from validate_native_campaign_cache_signature_lifecycle_tu15 import FS, KERNEL_BASE, kernel_bytes, set_fs
from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, ROOT, STACK, Xbe, _Code, destinations, frame,
)


HEADER = 'src/campaign/native_campaign_locale_loader_tu15.hpp'
BINDING = 'src/gameplay/world/source_teleporter_tu15_generated.cpp'
ENTRY, END, CALLER, JOIN = 0x1a9df0, 0x1a9edb, 0x191a84, 0x191a89
BODY_SHA = '5d07b3a613a54ad2ba04a5aaac582c267d95f61ea37bba49edb4d10fdaacf969'
PROTECT_SHA = 'e1373d78e4b44d00d16a2fbe07ae78e8cc6f44b7c881ee40a035bbb516f4d58f'
EDGES = {0x1a9e3b: (0x2db4ca, 0x1a9e40, 4), 0x1a9e5f: (0x125870, 0x1a9e64, 3),
         0x1a9eab: (0x2db4ca, 0x1a9eb0, 4), 0x1a9ecd: (0x125870, 0x1a9ed2, 3)}
LOCALE, MATG = 0x1005000, 0x4ecc1c
PARTITION, LOWER, UPPER = 0x4f2cf0, 0x4f2cfc, 0x4f2d10
REGISTRY, ACTIVE, RECORD_SIZE = 0x566ad8, 0x569af0, 0x804
LOCAL, SHARED = 0x701, 0x702
PHYSICAL, RAM, ROOM, TRAMPOLINE = 0x55e0000, 0x855e0000, 0x20000, 0x3000120
ACCESS_VIOLATION = 0xc0000005
PREPARED = 'assets/imported/mcc-7fde0eefc11d4530beed3cb109781361/halo2/h2_maps_win64_dx11/'
FILES = {
    'stock_intro': ('assets/disc/maps/00a_introduction.map', '5093e2f8ef7f0df41c11c6621bac5785a36f78a1cff3b8b2bc6c14b561c02a28'),
    'stock_07b': ('assets/disc/maps/07b_forerunnership.map', '90453a9e631875d271c67b60f96bd02a96b5b0e80fa74f295fff35576ab7de8a'),
    'prepared_07b': (PREPARED + '07b_forerunnership.map', '96fda820e61091c1dca5a0d85b234becfb7b618b25977f33ce683f0f15ad5495'),
    'prepared_shared': (PREPARED + 'shared.map', '29ef461fcde6b9866e73ff6fa679ab668054964d8e9c7f4722c70ecf82a3d99f'),
    'prepared_lockout': (PREPARED + 'lockout.map', '8141212c439bbf559963ae9c4323d573fa4f8d3d44bc99d5923d509358a9d6ee'),
}


def authenticate(image, code, kernel):
    authenticate_worker(image, code, kernel)
    assert hashlib.sha256(image.read(ENTRY, END - ENTRY)).hexdigest() == BODY_SHA
    assert hashlib.sha256(image.read(0x2db4ca, 13)).hexdigest() == PROTECT_SHA
    assert code.at(0x2db4d1).operands[0].mem.disp == 0x41b648 and u32(image.read(0x41b648, 4)) == 0x800000b6
    for site, (owner, resume, _) in ((CALLER, (ENTRY, JOIN, 1)), *EDGES.items()):
        op = code.at(site)
        assert op.bytes[0] == 0xe8 and op.operands[0].imm == owner and site + op.size == resume


def authored_locale(file):
    def read(at, length):
        data = os.pread(file.fileno(), length, at)
        assert len(data) == length
        return data

    def get(at):
        return u32(read(at, 4))

    version = get(4)
    assert get(0) == 0x68656164 and get(8) == os.fstat(file.fileno()).st_size
    assert version == 8 or version == 13 and not (read(28, 1)[0] & 1)
    index = get(0x10)
    table = get(index + 8) - (get(index) - 32 - index)
    datum = get(index + 16)
    row = table + (datum & 0xffff) * 16
    assert get(row) == 0x6d617467 and get(row + 4) == datum
    metadata = get(720) - index if version == 13 else get(table + 8) - (index + get(0x14))
    address = get(row + 8)
    return datum, read(address - metadata + 0x188, 0x1c) if address else None


class LocalePlatform(FilePlatform):
    def __init__(self, cpu, code, files, kernel):
        super().__init__(cpu, code, files)
        self.kernel = kernel
        self.kernel_decoder = Cs(CS_ARCH_X86, CS_MODE_32)
        self.protections = []
        self.failed_reads = []
        cpu.write(TRAMPOLINE, bytes.fromhex('cd80cc'))

    def step(self, regs):
        cpu = self.cpu
        if regs.rip == 0x800000b6:
            resume, address, size, access = struct.unpack('<4I', cpu.read(regs.rsp, 16))
            assert access == 4 and size and size % 4096 == address % 4096 == 0
            assert RAM <= address < address + size <= RAM + ROOM
            host = cpu.registers()
            host.rip, host.rax, host.rbx, host.rcx, host.rdx = TRAMPOLINE, 125, address, size, 3
            cpu.trace(13, 0, ctypes.addressof(host))  # host i386 mprotect, followed by INT3
            cpu.trace(7)
            outcome = cpu.wait_stop()
            assert outcome.rip == TRAMPOLINE + 3 and outcome.rax == 0
            self.protections.append([resume, address, size, access])
            regs.rip, regs.rsp = resume, regs.rsp + 16
            cpu.trace(13, 0, ctypes.addressof(regs))
            return regs
        if regs.rip == RTL_ORDINAL:
            assert struct.unpack('<2I', cpu.read(regs.rsp, 8)) == (0x2dbc8e, ACCESS_VIOLATION)
            regs.rip = RTL_ENTRY
            cpu.trace(13, 0, ctypes.addressof(regs))
            return regs
        if RTL_ENTRY <= regs.rip < RTL_END:
            offset = regs.rip - KERNEL_BASE
            op = next(self.kernel_decoder.disasm(self.kernel[offset:offset + 15], regs.rip, count=1))
            assert cpu.read(op.address, op.size) == op.bytes
            cpu.trace(9)
            return cpu.wait_stop()
        if regs.rip == 0x800000db:
            resume, handle, event, apc, context, status, buffer, count, position = struct.unpack('<9I', cpu.read(regs.rsp, 36))
            if not buffer and count:
                host = ctypes.CDLL(None, use_errno=True)
                host.read.argtypes = ctypes.c_int, ctypes.c_void_p, ctypes.c_size_t
                host.read.restype = ctypes.c_ssize_t
                assert resume == 0x2dc1cb and (event, apc, context, position) == (0, 0, 0, 0)
                assert host.read(self.files[handle].fileno(), None, count) == -1 and ctypes.get_errno() == errno.EFAULT
                cpu.write(status, struct.pack('<II', ACCESS_VIOLATION, 0))
                self.failed_reads.append([handle, buffer, count, ACCESS_VIOLATION])
                regs.rax, regs.rip, regs.rsp = ACCESS_VIOLATION, resume, regs.rsp + 36
                cpu.trace(13, 0, ctypes.addressof(regs))
                return regs
        return super().step(regs)


def provider(platform, regs, owner, resume):
    cpu = platform.cpu
    count = regs.rsp - 4
    completion = regs.rsp + 8
    for _ in range(1000):
        if regs.rip == resume:
            return regs, word(cpu, count) if owner == 0x125870 else None
        regs = platform.step(regs)
        if owner == 0x125870 and regs.rip == 0x1258a5:
            platform.complete(regs, completion)
    raise AssertionError(f'Original provider {owner:x} did not return at {resume:x}')


def capture(cpu, code, kernel, queue, files, name, source, bounds, zero):
    selected = 2 + len(name) % 4
    local = files['prepared_lockout'] if source == 'prepared_shared' else files[source]
    datum, authored = authored_locale(files[source])
    assert authored is not None
    if source == 'prepared_shared':
        assert authored_locale(local) == (datum, None)
    wire = bytearray(authored)
    if zero:
        struct.pack_into('<2I', wire, 8, 0, 0)
    counts = struct.unpack_from('<4I', wire, 8)
    sizes = (counts[0] * 8, counts[1])
    offsets = counts[2:]
    low, high = bounds
    cpu.write(QUEUE, queue)
    cpu.write(LOCALE, wire)
    cpu.write(RAM, b'\xa6' * ROOM)
    for i in range(5):
        put(cpu, LOWER + i * 4, low if i == min(selected, 4) else PHYSICAL + i * 0x1000)
        put(cpu, UPPER + i * 4, high if i == min(selected, 4) else PHYSICAL + ROOM - i * 0x1000)
    physical_slot = min(selected, 4)
    put(cpu, PARTITION, physical_slot)
    put(cpu, MATG, LOCALE - 0x188)
    put(cpu, ACTIVE, selected)
    put(cpu, REGISTRY, SHARED)
    put(cpu, REGISTRY + selected * RECORD_SIZE, LOCAL)
    put(cpu, TLS_INDEX, 0)
    put(cpu, FS + 4, TLS_POINTERS)
    cpu.write(FS + 0x24, b'\x02')
    put(cpu, TLS_POINTERS, TLS_VALUE)
    put(cpu, LAST_ERROR, 0)
    stack_base = STACK - 0x180
    cpu.write(stack_base, bytes(i % 253 + 1 for i in range(0x1c0)))
    gp = [0x91213500 + i * 0x135 for i in range(8)]
    gp[0], gp[4] = 0, STACK  # English input to the actual 191A77 caller prelude.
    cpu.prepare(0x191a77, STACK, dict(zip(REGS, gp, strict=True)))
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    regs = cpu.registers()
    while regs.rip != ENTRY:
        regs = step(cpu, regs, code)
    assert regs.rdi == LOCALE and word(cpu, regs.rsp) == JOIN
    platform = LocalePlatform(cpu, code, {LOCAL: local, SHARED: files['prepared_shared']}, kernel)
    sizes_by_bank = {stack_base: 0x1c0, PARTITION: 0x38, LOCALE: 0x1c, QUEUE: QUEUE_SIZE, 0x51db10: 4,
                     RAM: ROOM, LAST_ERROR: 4}

    def snapshot():
        return {at: cpu.read(at, length) for at, length in sizes_by_bank.items()}

    before, initial = frame(cpu, regs), snapshot()
    calls, sites, stores, reads = [], [], [], []
    while regs.rip != JOIN:
        pc = regs.rip
        assert ENTRY <= pc < END and len(sites) < 100
        sites.append(pc)
        prior = [(at, width, cpu.read(at, width)) for at, width in destinations(code.at(pc), regs)]
        regs = step(cpu, regs, code)
        stores.extend([pc, at, old.hex(), cpu.read(at, width).hex()] for at, width, old in prior)
        if pc not in EDGES:
            continue
        owner, resume, words = EDGES[pc]
        assert regs.rip == owner
        args = struct.unpack(f'<{words}I', cpu.read(regs.rsp, words * 4))
        assert args[0] == resume
        dest = regs.rdx
        if owner == 0x125870:
            row = len(reads)
            assert args[1:] == (0xffffffff, offsets[row]) and regs.rsi == (sizes[row] + 511) & ~511
            assert word(cpu, LOCALE + row * 4) == dest
        edge, old = frame(cpu, regs), snapshot()
        regs, transferred = provider(platform, regs, owner, resume)
        final = snapshot()
        calls.append(dict(site=pc, owner=owner, args=args, before=edge, after=frame(cpu, regs),
                          changes=[[at, data.hex()] for at, data in final.items() if old[at] != data]))
        if owner == 0x125870:
            requested = edge['gp'][6]
            if dest:
                encoded = offsets[row]
                file = files['prepared_shared'] if encoded >> 30 == 2 else local
                data = os.pread(file.fileno(), requested, encoded & 0x3fffffff)
                assert len(data) == transferred == requested and cpu.read(dest, requested) == data
            else:
                assert transferred == 0
                data = b''
            assert regs.rax & 0xff == int(requested == transferred)
            reads.append(dict(site=pc, requested=requested, offset=offsets[row], destination=dest, transferred=transferred,
                              success=regs.rax & 0xff, sha256=hashlib.sha256(data).hexdigest()))

    assert len(reads) == 2 and regs.rsp == STACK and regs.rax & 0xff == 1 and cpu.read(LOCALE + 0x18, 1) == b'\x01'
    assert [getattr(regs, REGS[i]) for i in (3, 5, 6)] == [before['gp'][i] for i in (3, 5, 6)]
    assert [record['site'] for record in calls if record['owner'] == 0x125870] == [0x1a9e5f, 0x1a9ecd]
    assert len(platform.file_reads) + len(platform.failed_reads) == 2
    final = snapshot()
    return dict(name=name, source=source, before=before, after=frame(cpu, regs), calls=calls, stores=stores, sites=sites,
                reads=reads, protections=platform.protections, io=platform.file_reads, failures=platform.failed_reads,
                banks=[[at, data.hex(), final[at].hex()] for at, data in initial.items()])


COMPARE = COMPARE_PREFIX.replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"', '#include "halo2/source_teleporter_tu15.hpp"').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;', '') + r'''
void load_frame(SourcePhysicsWorldRuntimeAbi &abi, const json &data) {
    abi.gp = data.at("gp").get<decltype(abi.gp)>();
    abi.eflags = data.at("flags");
    abi.fs_base = 0x1004000u;
    abi.x87_status = data.at("fp")[1];
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{data.at("fp")[0], data.at("fp")[2]};
    const auto xmm = unhex(data.at("xmm"));
    std::memcpy(abi.xmm.data(), xmm.data(), xmm.size());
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
    auto sites = json::array(), stores = json::array();
    SourcePhysicsContactRecordObserver observer = [&](const auto &store) {
        stores.push_back(json::array({store.instruction, store.address, hex(store.before), hex(store.written)}));
    };
    SourcePhysicsContactRuntimeServices services;
    services.instruction = [&](std::uint32_t site) { sites.push_back(site); };
    std::size_t calls = 0;
    services.required_owner = [&](auto &bank, const auto &call, auto &abi, const auto &) {
        const auto &edge = fixture.at("calls").at(calls++);
        if (call.tail || call.target != edge.at("owner") || call.instruction != edge.at("site") || &bank != &memory)
            throw std::runtime_error("Native locale provider identity differs");
        check_frame(abi, edge.at("before"), 0xec5u);
        const auto args = edge.at("args").get<std::vector<std::uint32_t>>();
        for (std::size_t i = 0; i < args.size(); ++i)
            if (physics_step_detail::r(bank, abi.gp[4] + 4u * i) != args[i])
                throw std::runtime_error("Native locale provider stack differs");
        for (const auto &range : edge.at("changes")) memory.write(range.at(0), unhex(range.at(1)));
        load_frame(abi, edge.at("after"));
    };
    SourcePhysicsWorldRuntimeAbi abi{};
    load_frame(abi, fixture.at("before"));
    if (!source_teleporter_tu15_owns_entry(0x1a9df0u)) throw std::runtime_error("Locale production owner missing");
    source_run_teleporter_tu15(memory, 0x1a9df0u, abi, *abi.floating_point, services, observer);
    check_frame(abi, fixture.at("after"), 0xed5u);
    if (calls != fixture.at("calls").size()) throw std::runtime_error("Native locale omitted a provider");
    compare_trace(sites, fixture.at("sites"), "instructions");
    compare_trace(stores, fixture.at("stores"), "stores");
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(2))) throw std::runtime_error("Native locale final bank differs");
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
    std::cout << fixtures.size() << " original caller returns, " << stores << " ordered stores\n";
}
'''


def source_pins():
    paths = (HEADER, BINDING, str(Path(__file__).resolve().relative_to(ROOT)), 'tools/specialize_native_operands.py',
             'tools/generate_teleporter_runtime_tu15.py', 'tools/native_frame_misc_replacements.py',
             'tools/original_audio_cpu.py', 'tools/validate_native_campaign_cache_blocking_read_tu15.py',
             'tools/validate_native_campaign_cache_read_progress_tu15.py', 'tools/validate_native_campaign_cache_read_submission_tu15.py',
             'tools/validate_native_campaign_menu_local_users_tu15.py', 'tools/validate_native_campaign_game_exit_tu15.py',
             'tools/validate_native_campaign_cache_signature_lifecycle_tu15.py', 'src/physics/runtime/physics_world_runtime_internal.hpp',
             'src/physics/runtime/physics_contact_runtime_internal.hpp', 'src/physics/runtime/physics_step_internal.hpp',
             'src/physics/runtime/physics_solver_internal.hpp')
    return {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in paths}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = Xbe(NEW_DEFAULT)
    code = _Code(image, '.text')
    kernel = kernel_bytes(image)
    authenticate(image, code, kernel)
    sources = source_pins()
    profiles = [(kind, kind, (PHYSICAL, PHYSICAL + ROOM), False)
                for kind in ('stock_intro', 'stock_07b', 'prepared_07b', 'prepared_shared')]
    profiles += [('insufficient_string_pages', 'stock_intro', (PHYSICAL, PHYSICAL + 0x3000), False),
                 ('insufficient_index_and_string_pages', 'stock_intro', (PHYSICAL, PHYSICAL), False),
                 ('upper_range_reaches_zero', 'stock_intro', (0, 0x3000), False),
                 ('zero_length_reads_and_noop_protection', 'stock_intro', (PHYSICAL, PHYSICAL + ROOM), True)]
    with ExitStack() as opened:
        files = {name: opened.enter_context((ROOT / path).open('rb')) for name, (path, _) in FILES.items()}
        assert all(hashlib.file_digest(files[name], 'sha256').hexdigest() == pin for name, (_, pin) in FILES.items())
        with OriginalAudioCpu(image, scratch / 'original.elf', 0x27f, 0x1f80,
                              extra_declared_regions=[(RAM, ROOM), (KERNEL_BASE, len(kernel))]) as cpu:
            cpu.write(KERNEL_BASE, kernel)
            set_fs(cpu)
            queue = initialize_queue(cpu, code)
            rows = []
            for profile in profiles:
                try:
                    rows.append(capture(cpu, code, kernel, queue, files, *profile))
                except Exception as failure:
                    failure.add_note(profile[0])
                    raise
        for name, (_, pin) in FILES.items():
            files[name].seek(0)
            assert hashlib.file_digest(files[name], 'sha256').hexdigest() == pin

    fixture = scratch / 'original-returns.json'
    fixture.write_text(json.dumps(rows, separators=(',', ':')))
    probe = scratch / 'compare.cpp'
    probe.write_text(COMPARE)
    bound = scratch / Path(BINDING).name
    subprocess.run(['python3', '-B', 'tools/specialize_native_operands.py', '--source', BINDING, '--output', str(bound)],
                   cwd=ROOT, check=True)
    output = bound.read_text()
    assert 'native_campaign_locale_loader_tu15::LocaleLoader(s,provider).run();' in output
    assert 'L1a9e40:' not in output
    compilers = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-Iinclude', '-Isrc', str(probe), str(bound), '-pthread', '-o', str(binary)]
        subprocess.run(command, cwd=ROOT, check=True)
        compilers[compiler] = dict(command=command, output=subprocess.check_output([binary, fixture], text=True).strip())
        print(compiler, compilers[compiler]['output'], flush=True)
    assert source_pins() == sources
    checks = [dict({key: row[key] for key in ('name', 'source', 'reads', 'protections', 'io', 'failures')},
                   call_frames=[{key: call[key] for key in ('site', 'owner', 'args')} for call in row['calls']]) for row in rows]
    receipt = dict(passed=True, original_sha256=NEW_PIN, original_body_sha256=BODY_SHA, original_caller=CALLER,
                   original_join=JOIN, original_instructions_patched=False, original_gameplay_provider_returns_injected=False,
                   original_file_pins=FILES, source_sha256=sources, compilers=compilers, caller_returns=len(rows),
                   ordered_stores=sum(len(row['stores']) for row in rows),
                   original_protection_calls=sum(len(row['protections']) for row in rows),
                   original_read_returns=sum(len(row['reads']) for row in rows),
                   specialized_binding_sha256=hashlib.sha256(bound.read_bytes()).hexdigest(), checks=checks,
                   owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(receipt, indent=2) + '\n')


if __name__ == '__main__':
    main()
