#!/usr/bin/env python3
"""Qualify the TU1.5 blocking cache reader with the original queue worker."""

import argparse
from collections import Counter
import ctypes
import hashlib
import json
import mmap
import os
from pathlib import Path
import struct
import subprocess
import threading

from validate_native_campaign_cache_build_check_tu15 import step
from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, ROOT, RETURN,
    STACK, Xbe, _Code, destinations, frame,
)


HEADER = 'src/campaign/native_campaign_cache_blocking_read_tu15.hpp'
ENTRY, END = 0x125870, 0x1258bc
BODY_SHA = 'fdc1981944ce5bd0977f0f83e1361bf0b60a57da57e8c447c2186d5ecfc677a8'
MAP = ROOT / 'assets/disc/maps/00a_introduction.map'
MAP_SHA = '5093e2f8ef7f0df41c11c6621bac5785a36f78a1cff3b8b2bc6c14b561c02a28'
SELECTED_HEADER, TAG_BASE_CELL, BSP_RECORD = 0x556590, 0x55658c, 0x1004000
WORKER_STACK, QUEUE, QUEUE_SIZE = 0x100a000, 0x4ecc24, 0x25a4
MAP_HANDLE_CELL, MAP_HANDLE, ACTIVE_MAP = 0x566ad8, 0x44, 0x569af0
LOCKS = {0x4ecc28: 0x31, 0x4ecc2c: 0x32, 0x4ecc30: 0x33}
CALLERS = {
    'index': (0x1253b2, 0x1253d1, 0x1253d6, 0x1253e0, 0x125483),
    'metadata': (0x12549c, 0x1254d3, 0x1254d8, 0x1254de, 0x1254ed),
    'bsp': (0x1255c0, 0x1255e7, 0x1255ec, 0x1255f4, 0x1256c6),
}
EDGES = {0x125888: (0x1a3b70, 0x12588d, 28), 0x1258a0: (0x2dbf74, 0x1258a5, 4)}
IMPORTS = {
    0x800000ea: (0x2e037f, 0x41b738, 4, 'wait'),
    0x800000dd: (0x2e0348, 0x41b734, 2, 'mutex_release'),
    0x800000de: (0x2e02d0, 0x41b72c, 3, 'signal'),
    0x800000e2: (0x2dc437, 0x41b664, 5, 'seek'),
    0x800000db: (0x2dc1c5, 0x41b6ac, 8, 'read'),
    0x800000ee: (0x2dbf74, 0x41b69c, 0, 'yield'),
}


def u32(data, offset=0):
    return struct.unpack_from('<I', data, offset)[0]


def word(cpu, address):
    return u32(cpu.read(address, 4))


def put(cpu, address, value):
    cpu.write(address, struct.pack('<I', value))


def authenticate(image, code):
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    assert hashlib.sha256(image.read(ENTRY, END - ENTRY)).hexdigest() == BODY_SHA
    edges = [(site, ENTRY, join) for _, site, join, _, _ in CALLERS.values()]
    edges += [(site, owner, join) for site, (owner, join, _) in EDGES.items()]
    for site, owner, join in edges:
        op = code.at(site)
        assert op.mnemonic == 'call' and op.operands[0].imm == owner and site + op.size == join
    for ordinal, (site, cell, _, _) in IMPORTS.items():
        op = code.at(site)
        assert op.mnemonic == 'call' and op.operands[0].mem.disp == cell
        assert u32(image.read(cell, 4)) == ordinal
    assert code.at(0x1258b9).bytes.hex() == 'c20800'


def map_operands(source):
    header = source[:0x800]
    assert u32(header) == 0x68656164 and u32(header, 4) == 8 and u32(header, 8) == len(source)
    assert u32(header, 0x7fc) == 0x666f6f74
    offset, index_bytes, meta_bytes, reservation = struct.unpack_from('<4I', header, 0x10)
    index = u32(source, offset) - 32
    table = u32(source, offset + 8) - (index - offset)
    meta_magic = u32(source, table + 8) - (offset + index_bytes)
    scenario_tag = table + (u32(source, offset + 12) & 0xffff) * 16
    assert u32(source, scenario_tag) == 0x73636e72
    scenario = u32(source, scenario_tag + 8) - meta_magic
    assert u32(source, scenario + 0x210) == 1
    at = u32(source, scenario + 0x214) - meta_magic
    bsp = source[at:at + 0x44]
    assert u32(bsp, 0x10) == 0x73627370
    assert u32(source, u32(bsp) + 0xc) == 0x73627370
    assert index + reservation - meta_bytes == u32(source, table + 8)
    return header, bsp, index, offset, index_bytes, meta_bytes, reservation


class Platform:
    """Support the original worker at its authenticated Xbox kernel imports."""

    def __init__(self, cpu, code, file):
        self.cpu, self.code, self.file = cpu, code, file
        self.counts = Counter()
        self.file_reads = []
        self.semaphores = {handle: threading.Semaphore(int(handle != 0x33)) for handle in LOCKS.values()}

    def step(self, regs):
        if regs.rip not in IMPORTS:
            return step(self.cpu, regs, self.code)
        site, _, argc, operation = IMPORTS[regs.rip]
        ret, *args = struct.unpack(f'<{argc + 1}I', self.cpu.read(regs.rsp, 4 * (argc + 1)))
        assert ret == site + self.code.at(site).size
        self.counts[operation] += 1
        cpu = self.cpu
        result = 0
        if operation == 'wait':
            handle, mode, alertable, timeout = args
            assert (mode, alertable, timeout) == (1, 0, 0)
            assert self.semaphores[handle].acquire(blocking=False)
        elif operation == 'mutex_release':
            handle, mode = args
            assert mode == 0
            self.semaphores[handle].release()
        elif operation == 'signal':
            handle, count, previous = args
            assert handle == 0x33 and count == 1
            self.semaphores[handle].release()
            if previous:
                put(cpu, previous, 0)
        elif operation == 'seek':
            handle, status, position, width, information_class = args
            assert (handle, width, information_class) == (MAP_HANDLE, 8, 0xe)
            offset = struct.unpack('<Q', cpu.read(position, width))[0]
            os.lseek(self.file.fileno(), offset, os.SEEK_SET)
            cpu.write(status, struct.pack('<II', 0, width))
        elif operation == 'read':
            handle, event, notify, context, status, destination, requested, offset_ptr = args
            assert (handle, event, notify, context, offset_ptr) == (MAP_HANDLE, 0, 0, 0, 0)
            offset = os.lseek(self.file.fileno(), 0, os.SEEK_CUR)
            data = os.read(self.file.fileno(), requested)
            if data:
                cpu.write(destination, data)
            elif requested:
                result = 0xc0000011
            cpu.write(status, struct.pack('<II', result, len(data)))
            self.file_reads.append([offset, destination, requested, len(data)])
        elif operation == 'yield':
            os.sched_yield()
        else:
            raise AssertionError(operation)
        regs.rax, regs.rsp, regs.rip = result, regs.rsp + 4 * (argc + 1), ret
        cpu.trace(13, 0, ctypes.addressof(regs))
        return regs

    def complete(self, suspended, completion):
        cpu = self.cpu
        saved_fp = ctypes.create_string_buffer(512)
        cpu.trace(14, 0, ctypes.addressof(saved_fp))
        cpu.prepare(0x123600, WORKER_STACK, {})
        regs = cpu.registers()
        for _ in range(20000):
            if regs.rip == 0x12367c and cpu.read(completion, 1) == b'\x01':
                break
            regs = self.step(regs)
        else:
            raise AssertionError('Original queue worker did not return the completed slot')
        assert word(cpu, 0x4ef1bc) == 0 and word(cpu, 0x4ef1b8) == 0x4ecc38
        cpu.trace(13, 0, ctypes.addressof(suspended))
        cpu.trace(15, 0, ctypes.addressof(saved_fp))


def initialize_queue(cpu, code):
    cpu.prepare(0x123450, STACK, {})
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    regs = cpu.registers()
    while regs.rip != 0x2e02ea:
        regs = step(cpu, regs, code)
    assert word(cpu, 0x4ef1b8) == 0x4ecc38 and word(cpu, 0x4ef1bc) == 0
    for address, handle in LOCKS.items():
        put(cpu, address, handle)
    return cpu.read(QUEUE, QUEUE_SIZE)


def profiles(size, operands):
    _, _, _, offset, index_bytes, meta_bytes, _ = operands
    for route in CALLERS:
        yield route + '_full_immediate', route, 0, None, None
        yield route + '_full_after_wait', route, 3, None, None
        yield route + '_short_after_wait', route, 1, size - 0x200, 0x345
    yield 'direct_zero', 'direct', 1, offset, 0
    yield 'direct_no_bytes_at_eof', 'direct', 2, size, 0x200
    yield 'direct_sector_full', 'direct', 0, offset + index_bytes + meta_bytes - 0x200, 0x200


def setup(cpu, profile, operands, queue):
    name, route, _, alternate_offset, logical = profile
    stock_header, stock_bsp, index, offset, index_bytes, meta_bytes, reservation = operands
    header, bsp = bytearray(stock_header), bytearray(stock_bsp)
    stack_base = STACK - 0x600
    stack = bytearray((i % 251) + 1 for i in range(0x650))
    struct.pack_into('<I', stack, 0x600, RETURN)
    gp = [0x81371500 + i * 0x155 for i in range(8)]
    gp[4] = STACK
    start, call_site, join, good_join, bad_join = CALLERS.get(route, (ENTRY, None, RETURN, None, None))
    if route == 'index':
        if alternate_offset is not None:
            offset, index_bytes = alternate_offset, logical
            struct.pack_into('<2I', header, 0x10, offset, index_bytes)
        gp[7] = destination = index
        requested = (index_bytes + 511) & ~511
    elif route == 'metadata':
        if alternate_offset is not None:
            offset, meta_bytes = alternate_offset - index_bytes, logical
            struct.pack_into('<I', header, 0x10, offset)
            struct.pack_into('<I', header, 0x18, meta_bytes)
        offset += index_bytes
        destination = index + reservation - meta_bytes
        requested = (meta_bytes + 511) & ~511
    elif route == 'bsp':
        if alternate_offset is not None:
            struct.pack_into('<2I', bsp, 0, alternate_offset, logical)
        offset, requested, destination = struct.unpack_from('<3I', bsp)
        requested = (requested + 511) & ~511
        gp[0] = BSP_RECORD
    else:
        offset, requested, destination = alternate_offset, logical, index
        gp[2], gp[6] = destination, requested
        struct.pack_into('<2I', stack, 0x604, 0xffffffff, offset)
    cpu.write(QUEUE, queue)
    put(cpu, MAP_HANDLE_CELL, MAP_HANDLE)
    put(cpu, ACTIVE_MAP, 0)
    put(cpu, SELECTED_HEADER - 4, index)
    cpu.write(SELECTED_HEADER, header)
    cpu.write(BSP_RECORD, bsp)
    cpu.write(stack_base, stack)
    cpu.write(destination, b'\xa5' * max(1, requested))
    cpu.prepare(start, STACK, dict(zip(REGS, gp, strict=True)))
    return (cpu.registers(), stack_base, len(stack), call_site, join, good_join, bad_join,
            offset, requested, destination)


def capture(cpu, code, file, profile, operands, queue):
    platform = Platform(cpu, code, file)
    name, route, waits, _, _ = profile
    (regs, base, size, call_site, join, good_join, bad_join,
     offset, requested, destination) = setup(cpu, profile, operands, queue)
    if call_site:
        for _ in range(30):
            site = regs.rip
            regs = step(cpu, regs, code)
            if regs.rip == ENTRY:
                assert site == call_site
                break
        assert regs.rip == ENTRY
    assert struct.unpack('<3I', cpu.read(regs.rsp, 12)) == (join, 0xffffffff, offset)
    assert (regs.rsi, regs.rdx) == (requested, destination)
    before = frame(cpu, regs)
    stack_before = cpu.read(base, size)
    count, completion = regs.rsp - 4, regs.rsp + 8
    calls, sites, stores = [], [], []
    while regs.rip != join:
        pc = regs.rip
        assert ENTRY <= pc < END and len(sites) < 100
        sites.append(pc)
        pending = [(at, width, cpu.read(at, width)) for at, width in destinations(code.at(pc), regs)]
        regs = step(cpu, regs, code)
        stores.extend([pc, at, old.hex(), cpu.read(at, width).hex()] for at, width, old in pending)
        if pc not in EDGES:
            continue
        owner, resume, frame_size = EDGES[pc]
        assert regs.rip == owner
        args = cpu.read(regs.rsp, frame_size)
        observed = frame(cpu, regs)
        read_index = len(platform.file_reads)
        if owner == 0x1a3b70:
            assert struct.unpack('<7I', args) == (resume, requested, destination, count, completion, 2, 6)
            assert regs.rcx == offset
        else:
            assert u32(args) == resume and cpu.read(completion, 1) == b'\0'
        while regs.rip != resume:
            regs = platform.step(regs)
        if platform.counts['yield'] == waits:
            platform.complete(regs, completion)
        calls.append(dict(site=pc, owner=owner, args=args.hex(), before=observed, after=frame(cpu, regs),
                          stack=cpu.read(base, size).hex(), reads=platform.file_reads[read_index:]))
    transferred = min(requested, max(0, os.fstat(file.fileno()).st_size - offset))
    accepted = requested == transferred
    assert regs.rax & 0xff == int(accepted) and regs.rsp == before['gp'][4] + 12
    assert regs.rcx == transferred and word(cpu, count) == transferred and cpu.read(completion, 1) == b'\x01'
    assert platform.counts['yield'] == waits
    payload = cpu.read(destination, transferred) if transferred else b''
    assert payload == os.pread(file.fileno(), transferred, offset)
    assert sum(read[3] for read in platform.file_reads) == transferred
    assert cpu.read(destination + transferred, max(1, requested) - transferred) == b'\xa5' * (max(1, requested) - transferred)
    after = frame(cpu, regs)
    if call_site:
        next_site = good_join if accepted else bad_join
        while regs.rip != next_site:
            assert join <= regs.rip < join + 12
            regs = step(cpu, regs, code)
    return dict(name=name, route=route, caller=call_site, continuation=regs.rip, requested=requested, offset=offset,
                destination=destination, transferred=transferred, accepted=accepted, waits=waits, before=before,
                after=after, stores=stores, sites=sites, calls=calls, stack_base=base, stack_before=stack_before.hex(),
                stack_after=cpu.read(base, size).hex(), payload=payload.hex(), platform_calls=dict(platform.counts))


COMPARE = COMPARE_PREFIX.replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"',
    '#include "campaign/native_campaign_cache_blocking_read_tu15.hpp"').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;',
    'namespace cache_read = native_campaign_cache_blocking_read_tu15;') + r'''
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

unsigned compare(const json &fixture, std::ifstream &file) {
    const auto base = fixture.at("stack_base").get<std::uint32_t>();
    const auto destination = fixture.at("destination").get<std::uint32_t>();
    const auto requested = fixture.at("requested").get<unsigned>();
    const auto transferred = fixture.at("transferred").get<unsigned>();
    Memory memory;
    memory.banks.emplace(base, unhex(fixture.at("stack_before")));
    memory.banks.emplace(destination, std::vector<std::byte>(std::max(1u, requested), std::byte(0xa5)));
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
    const auto deliver = [&](auto &child, std::uint32_t owner, std::uint32_t site) {
        const auto &edge = fixture.at("calls").at(next++);
        if (edge.at("owner") != owner || edge.at("site") != site)
            throw std::runtime_error("Unexpected blocking read provider");
        check_frame(child.save(), edge.at("before"), 0xec5u);
        const auto expected = unhex(edge.at("args"));
        std::vector<std::byte> args(expected.size());
        memory.read(child.gp[4], args);
        if (args != expected) throw std::runtime_error("Blocking read provider frame differs");

        // These are the effects of the separately executed original services.
        // Re-read the payload from its owned file and check the actual count.
        memory.write(base, unhex(edge.at("stack")));
        for (const auto &read : edge.at("reads")) {
            const auto offset = read.at(0).get<std::uint32_t>();
            const auto buffer = read.at(1).get<std::uint32_t>();
            const auto bytes = read.at(2).get<unsigned>();
            file.clear();
            file.seekg(offset);
            std::vector<std::byte> payload(bytes);
            if (bytes) file.read(reinterpret_cast<char *>(payload.data()), bytes);
            const auto count = bytes ? file.gcount() : 0;
            if (file.bad() || count != read.at(3).get<unsigned>())
                throw std::runtime_error("Owned cache read count differs");
            if (count) memory.write(buffer, std::span(payload).first(count));
        }
        load_frame(child, edge.at("after"));
    };
    cache_read::read_blocking(state, deliver);
    check_frame(state.save(), fixture.at("after"), 0xed5u);
    if (next != fixture.at("calls").size() || sites != fixture.at("sites") || stores != fixture.at("stores"))
        throw std::runtime_error("Blocking read instruction, call or store order differs");
    if (memory.banks.at(base) != unhex(fixture.at("stack_after")))
        throw std::runtime_error("Blocking read stack differs");
    const auto payload = std::span(memory.banks.at(destination));
    if (hex(payload.first(transferred)) != fixture.at("payload").get_ref<const std::string &>() ||
        !std::ranges::all_of(payload.subspan(transferred), [](auto byte) { return byte == std::byte(0xa5); }))
        throw std::runtime_error("Blocking read destination differs");
    return unsigned(stores.size());
}

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    std::ifstream input(argv[1]);
    std::ifstream file(argv[2], std::ios::binary);
    if (!file) return 2;
    const auto fixtures = json::parse(input);
    unsigned stores = 0;
    for (const auto &row : fixtures) try {
        stores += compare(row, file);
    } catch (const std::exception &failure) {
        std::cerr << row.at("name") << ": " << failure.what() << '\n';
        return 1;
    }
    std::cout << fixtures.size() << " physical blocking read returns, " << stores << " ordered stores\n";
}
'''


def source_pins():
    paths = (HEADER, 'src/physics/runtime/physics_world_runtime_internal.hpp',
             'src/physics/runtime/physics_contact_runtime_internal.hpp',
             'src/physics/runtime/physics_step_internal.hpp', 'tools/original_audio_cpu.py',
             'tools/validate_native_campaign_menu_local_users_tu15.py',
             'tools/validate_native_campaign_cache_build_check_tu15.py',
             'tools/validate_native_campaign_game_exit_tu15.py', str(Path(__file__).resolve().relative_to(ROOT)))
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
    with MAP.open('rb') as file, mmap.mmap(file.fileno(), 0, access=mmap.ACCESS_READ) as map_data:
        assert hashlib.sha256(map_data).hexdigest() == MAP_SHA
        operands = map_operands(map_data)
        _, bsp, index, _, _, _, reservation = operands
        assert index <= u32(bsp, 8) and u32(bsp, 8) + u32(bsp, 4) < index + reservation
        with OriginalAudioCpu(image, scratch / 'original.elf', 0x27f, 0x1f80,
                              extra_declared_regions=[(index, reservation + 0x1000)]) as cpu:
            queue = initialize_queue(cpu, code)
            rows = []
            for profile in profiles(len(map_data), operands):
                try:
                    rows.append(capture(cpu, code, file, profile, operands, queue))
                except Exception as failure:
                    failure.add_note(f'While capturing {profile[0]}')
                    raise
        assert hashlib.sha256(map_data).hexdigest() == MAP_SHA

    fixture = scratch / 'original-returns.json'
    fixture.write_text(json.dumps(rows, separators=(',', ':')))
    probe = scratch / 'compare.cpp'
    probe.write_text(COMPARE)
    results = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        subprocess.run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                        '-Iinclude', '-Isrc', str(probe), '-o', str(binary)], cwd=ROOT, check=True)
        results[compiler] = subprocess.check_output([binary, fixture, MAP], text=True).strip()
        print(compiler, results[compiler], flush=True)
    assert source_pins() == sources
    kept = ('name', 'route', 'caller', 'continuation', 'requested', 'offset', 'destination', 'transferred',
            'accepted', 'waits', 'platform_calls')
    checks = [dict({key: row[key] for key in kept}, caller_entry_stack=[row['before']['gp'][4],
                   row['continuation'] if row['caller'] is None else CALLERS[row['route']][2],
                   0xffffffff, row['offset']],
                   service_frames=[dict(site=call['site'], args=call['args'], reads=call['reads']) for call in row['calls']],
                   payload_sha256=hashlib.sha256(bytes.fromhex(row['payload'])).hexdigest()) for row in rows]
    report = dict(passed=True, original_sha256=NEW_PIN, body_sha256=BODY_SHA, source_sha256=sources,
                  original_instructions_patched=False, original_gameplay_provider_returns_injected=False,
                  original_map=str(MAP), map_sha256=MAP_SHA, compilers=results, cases=len(rows), checks=checks,
                  ordered_stores=sum(len(row['stores']) for row in rows),
                  waits=sum(row['waits'] for row in rows), owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
