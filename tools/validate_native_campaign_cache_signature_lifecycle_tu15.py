#!/usr/bin/env python3
"""Compare native campaign signature lifecycles with unchanged TU1.5 on x86."""

import argparse
import hashlib
import hmac
import json
import os
from pathlib import Path
import struct
import subprocess

from validate_native_campaign_cache_header_validation_tu15 import run_until, step
from validate_native_campaign_cache_sha1_tu15 import (
    CODE_PIN, DATA_PIN, EDGES as KERNEL_EDGES, KERNEL, KERNEL_BASE,
)
from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, RETURN, ROOT,
    STACK, Xbe, _Code, destinations, frame,
)


HEADER = 'src/campaign/native_campaign_cache_signature_lifecycle_tu15.hpp'
SDK = 'src/campaign/native_campaign_cache_signature_sdk_tu15.hpp'
SOURCES = (HEADER, SDK, 'src/campaign/native_campaign_cache_sha1_tu15.hpp',
           'src/physics/runtime/physics_world_runtime_internal.hpp',
           'src/physics/runtime/physics_contact_runtime_internal.hpp',
           'tools/validate_native_campaign_cache_signature_lifecycle_tu15.py',
           'tools/validate_native_campaign_cache_sha1_tu15.py',
           'tools/validate_native_campaign_menu_local_users_tu15.py',
           'tools/validate_native_campaign_cache_header_validation_tu15.py',
           'tools/original_audio_cpu.py')
HEAP, HEAP_BYTES, CREATE_HEAP = 0x9000000, 0x10000, 0x2de2ea
FS, PARAMETERS, DIRECTORY, KEYS = 0x1004000, 0x1005000, 0x1006000, 0x1007000
DIGEST, PAYLOAD = 0x1007500, 0x1007700
TAG = 0x24830000
ALLOCATE, FREE, SHA_INIT, SHA_UPDATE, SHA_FINAL = 0x2de70e, 0x2dee89, 0x2e1010, 0x2e100a, 0x2e1004
EDGES = {0x2db434: (ALLOCATE, 0x2db439, 4), 0x2db448: (FREE, 0x2db44d, 4),
         0x2e0736: (SHA_INIT, 0x2e073b, 2), 0x2e0524: (SHA_INIT, 0x2e0529, 2),
         0x2e0532: (SHA_UPDATE, 0x2e0537, 4), 0x2e076d: (SHA_FINAL, 0x2e0772, 3),
         0x2e058c: (SHA_FINAL, 0x2e0591, 3), 0x2e0592: (SHA_INIT, 0x2e0597, 2),
         0x2e059e: (SHA_UPDATE, 0x2e05a3, 4), 0x2e05a7: (SHA_FINAL, 0x2e05ac, 3),
         0x2e060d: (SHA_UPDATE, 0x2e0612, 4), 0x2e05ed: (0x2e0fe2, 0x2e05f2, 6)}
RANGES = {
    (0x12280, 0x12303): 'a5bb253a647e905f8f4d16052b9ae390dd777897ad0ab0c88c5baf6b7c366f31',
    (0x2da8b0, 0x2da96a): '2e4e15e957fe670e36961591ef9c4b79d9ed59ed1e741621348325fbca49dce0',
    (0x2db41f, 0x2db45a): '43908090d5761b77840e9e125d26e2e830871ecb67613ffecfb79200efc4e8e5',
    (0x2dbb98, 0x2dbbef): '09cf1b3316b0d9d88cf92be688e41eef4109b6460a982d842ad05ce574c0e32d',
    (0x2dbc56, 0x2dbc84): '17f6c5af2cbd85b83a5db7f1b7531695368941fd284d17853303468394ee397e',
    (0x2dbc2e, 0x2dbc56): 'c8b8152e011ef54410357c603e8cec86e0744ed2b8fb75896d21a1c348eb70df',
    (0x2e04d9, 0x2e0540): 'd2ac0f8c35ad6a7f4abc63dd080363b209277c8bca7747ae7fb990c5fb69b91b',
    (0x2e0540, 0x2e0627): 'b342bb7e0f3b017c3ce7c806a3aeed02cdc0bd4655db50cc2a42698589c736a1',
    (0x2e0627, 0x2e06a7): 'd4da6bdbced6bc4846ef702891827ed8ad911515ddb4996c9da7ed5912983844',
    (0x2e06a7, 0x2e0709): 'eb6600809f87b8c7dda9069f8ba6048d7894416648fba761e88b7671e9138d61',
    (0x2e0709, 0x2e073f): '6b3ca54192e2811fd0b385a7b7a862d8cc06b932e483360fbcd4bec42145165b',
    (0x2e07a4, 0x2e07e5): '1cb7b909a71b9a4347daa89df79571bd549902c6d979388caa11b9cf4409dfe8',
    (0x2e0fe2, 0x2e1004): 'b0e9c2e22145695c43b8c204508d1a11d1cbd3837cfedc8fbc8bbf63ae36a4ea',
    (0x3d3b03, 0x3d3c3d): 'f9371e12491b1a359c2ed30c3f5e1f31cbf9439fb9d0f8dc5b49ba9722208909',
}
REPEATS = {0x2e04f9: 4, 0x2e0506: 4, 0x2e050d: 1,
           0x2e055e: 4, 0x2e056b: 4, 0x2e0572: 1}


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def words(*values):
    return struct.pack(f'<{len(values)}I', *values)


def set_fs(cpu):
    setup, descriptor = 0x3000080, 0x1002000
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    cpu.write(descriptor, words(0xffffffff, FS, 0xfffff, 0x51))
    cpu.write(setup, bytes.fromhex('b8f3000000bb') + words(descriptor) +
              bytes.fromhex('cd808b0bc1e10383c9038ee1cc'))
    cpu.prepare(setup, STACK, {})
    cpu.trace(7)
    registers = cpu.wait_stop()
    assert registers.rax == 0 and registers.fs_base == FS
    cpu.initial.fs, cpu.initial.fs_base = registers.fs, FS


def kernel_bytes(image):
    text = (KERNEL / 'early-kernel-section-0.bin').read_bytes()
    data = (KERNEL / 'early-kernel-section-1.bin').read_bytes()
    assert sha(text) == CODE_PIN and sha(data) == DATA_PIN
    kernel = bytearray(0x2c000)
    kernel[0x2c0:0x2c0 + len(text)] = text
    kernel[0x25900:0x25900 + len(data)] = data
    export_start, = struct.unpack_from('<I', kernel, 0x2dc)
    for thunk, (ordinal, cell, export, dispatch, jump, body) in KERNEL_EDGES.items():
        assert image.read(thunk, 6) == b'\xff\x25' + words(cell)
        assert image.read(cell, 4) == words(0x80000000 | ordinal)
        assert struct.unpack_from('<I', kernel, export_start + 4 * (ordinal - 1))[0] + KERNEL_BASE == export
        assert kernel[export - KERNEL_BASE:export - KERNEL_BASE + 6] == b'\xff\x25' + words(dispatch)
        assert kernel[dispatch - KERNEL_BASE:dispatch - KERNEL_BASE + 4] == words(jump)
        assert kernel[jump - KERNEL_BASE:jump - KERNEL_BASE + 5] == b'\xe9' + words(body - jump - 5)
    return kernel


def key_provenance(image, kernel):
    certificate, = struct.unpack_from('<I', image.data, 0x118)
    assert certificate == 0x10184
    assert struct.unpack_from('<I', image.data, certificate - image.base)[0] == 0x1ec
    expected_exports = {323: 0x8003b008, 325: 0x8003b118, 353: 0x8003b128, 354: 0x8003b018}
    table, = struct.unpack_from('<I', kernel, 0x2dc)
    for ordinal, address in expected_exports.items():
        assert struct.unpack_from('<I', kernel, table + 4 * (ordinal - 1))[0] + KERNEL_BASE == address
    for cell, ordinal in ((0x41b6c8, 323), (0x41b744, 325), (0x41b748, 354)):
        assert image.read(cell, 4) == words(0x80000000 | ordinal)
    assert image.read(0x2e101c, 6) == b'\xff\x25' + words(0x41b6f0)
    assert image.read(0x41b6f0, 4) == words(0x80000018)
    assert image.read(0x41b610, 4) == words(0x8000012d)
    start = 0x8002ed4b - KERNEL_BASE
    end = 0x8002edc9 - KERNEL_BASE
    digest = sha(kernel[start:end])
    assert digest == '6a2adb0d0166ed6c8c19863a1f6c5ef6246b38dcf01394c54a9925db8e27329d'
    assert image.read(0x46dd80, 4) == words(0x3d3c1a)
    assert image.read(0x48c92c, 12) == bytes(12)
    return dict(certificate=certificate, public_title_range=[0x1018c, 0x10190],
                public_alternate_title_range=[0x101e0, 0x10220],
                certificate_lan_input=[0x10234, 0x10244],
                certificate_signature_input=[0x10244, 0x10254],
                certificate_alternate_signature_input=[0x10254, 0x10354],
                kernel_export_addresses=expected_exports, kernel_derivation=[0x8002ed4b, 0x8002edc9, digest],
                keyed_nonvolatile_provider=dict(call=0x2e05ed, owner=0x2e0fe2, ordinal=24, index=0xffff,
                                                  result_key_offset=0x36),
                type_8_installer=dict(initializer_slot=0x46dd80, owner=0x3d3c1a,
                                      callback_cells=[0x48c92c, 0x48c930, 0x48c934],
                                      callback_targets=[0x3d3b03, 0x3d3b5c, 0x3d3b97]))


def capture_type8_installation(cpu, image, code):
    slot, cell, start, end = 0x46dd80, 0x48c92c, 0x2dbbca, 0x2dbbde
    installer, installer_end = 0x3d3c1a, 0x3d3c3b
    online = _Code(image, 'XONLINE')
    assert cpu.read(cell, 12) == bytes(12)
    cpu.prepare(start, STACK, {'rsi': slot, 'rdi': slot + 4})
    registers = cpu.registers()
    trace, stores = [], []
    for _ in range(32):
        pc = registers.rip
        if pc == end:
            break
        trace.append(pc)
        if installer <= pc < installer_end:
            if pc == installer:
                assert cpu.read(registers.rsp, 4) == words(0x2dbbd7)
            stores_here = destinations(online.at(pc), registers)
            registers = step(cpu, registers, online)
            stores.extend([pc, address, struct.unpack('<I', cpu.read(address, size))[0]]
                          for address, size in stores_here)
        else:
            assert start <= pc < end
            registers = step(cpu, registers, code)
    assert registers.rip == end and registers.rsp == STACK and registers.rax == 0
    assert stores == [[0x3d3c1a, cell, 0x3d3b03], [0x3d3c24, cell + 4, 0x3d3b5c],
                      [0x3d3c2e, cell + 8, 0x3d3b97]]
    return dict(hardware_table_walker=[start, end], indirect_call=0x2dbbd5, return_site=0x2dbbd7,
                initial_cells_zero=True, stores=stores, trace=trace)


def invoke(cpu, entry, *arguments):
    cpu.write(STACK, words(RETURN, *arguments))
    cpu.prepare(entry, STACK, {})
    result = run_until(cpu, RETURN)
    assert result.rsp == STACK + 4 * (len(arguments) + 1)
    return result.rax


def bootstrap_heap(cpu, code):
    cpu.write(HEAP, bytes(HEAP_BYTES))
    cpu.write(FS, words(0xffffffff, 0x1007200) + bytes(0x18) + words(0x1007800, 0, 0))
    cpu.write(0x1007200, words(0x1007300))
    cpu.write(0x1007300, words(0, 0, 0x9861432c))
    cpu.write(0x48c920, words(0))
    # Creator receives already-committed pages, a no-lock fixed heap and the
    # real parameter layout. The optional grow callback must never execute.
    cpu.write(PARAMETERS, words(0x30, 0, 0, 0, 0, 0, 0, HEAP_BYTES, HEAP_BYTES, 0x2dd524, 0, 0))
    cpu.write(STACK, words(RETURN, 1, HEAP, HEAP_BYTES, HEAP_BYTES, 0, PARAMETERS))
    cpu.prepare(CREATE_HEAP, STACK, {})
    registers = cpu.registers()
    for _ in range(4096):
        if registers.rip == RETURN:
            break
        assert registers.rip != 0x2dd524
        registers = step(cpu, registers, code)
    assert registers.rip == RETURN and registers.rax == HEAP and registers.rsp == STACK + 28
    cpu.write(0x56ee28, words(registers.rax))


def prepare(cpu, code, case, seed):
    _, entry, kind, directory_mode, condition = case
    bootstrap_heap(cpu, code)
    directory = bytearray(0x9c)
    directory_id, requested = 0x52414948, 0x4f583248
    for i in range(16):
        struct.pack_into('<I', directory, 0x5c + i * 4, requested + 1 + i)
    if directory_mode == 'default':
        directory_id = requested
    elif directory_mode == 'table':
        struct.pack_into('<I', directory, 0x5c + 4 * 13, requested)
    elif directory_mode == 'terminator':
        struct.pack_into('<I', directory, 0x5c + 4 * 7, 0)
    struct.pack_into('<I', directory, 8, directory_id)
    cpu.write(0x10118, words(DIRECTORY))
    cpu.write(DIRECTORY, directory)
    # The full-table miss can resolve index16. Preserve the original adjacent
    # alternate/current export layout for this case so it names current key.
    current_key, alternate_keys = (KEYS + 0x100, KEYS) if directory_mode == 'full' else (KEYS, KEYS + 0x10)
    cpu.write(0x41b744, words(current_key, alternate_keys))
    # Deterministic caller-owned keys keep real certificate/console secrets
    # out of the tests while the private heap and hash engines execute fully.
    keys = bytes((i * 7 + seed) % 256 for i in range(0x120))
    console_key = bytes(16) if condition in ('no_digest', 'eeprom_boundary') else bytes(range(16))
    cpu.write(KEYS, keys + console_key)
    cpu.write(0x41b6c8, words(KEYS + 0x120))
    payload = bytes((i * 41 + (i >> 2)) % 256 for i in range(189))
    cpu.write(PAYLOAD, payload)
    expected = None
    if condition in ('exhausted', 'provider_exhausted'):
        assert HEAP < invoke(cpu, 0x12280, 0xf970, TAG) < HEAP + HEAP_BYTES
    if entry == 0x12280:
        args = (0x7c, TAG)
    elif entry == 0x122c0:
        allocated = invoke(cpu, 0x12280, 0x7c, TAG) if condition == 'release' else 0
        assert condition != 'release' or HEAP < allocated < HEAP + HEAP_BYTES
        args = (allocated, TAG)
    elif entry == 0x2e07e5:
        args = (kind,)
    elif entry in (0x2e0847, 0x2e06a7):
        allocated = invoke(cpu, 0x2e07a4, kind, requested)
        assert HEAP < allocated < HEAP + HEAP_BYTES
        if kind <= 1:
            key_offset = 14 * 0x10 if directory_mode == 'table' else 0
            assert cpu.read(allocated, 8) == words(kind, KEYS + key_offset)
            assert invoke(cpu, 0x2e07f9, allocated, PAYLOAD, len(payload)) == 0
            expected = hmac.digest(keys[key_offset:key_offset + 0x10], payload, 'sha1')
            if kind == 1:
                expected = hmac.digest(console_key, expected, 'sha1')
        else:
            assert cpu.read(allocated, 8) == words(2, 0)
            expected = hashlib.sha1(b'').digest()
        expected = expected + b'\xa7' * 12 if condition == 'digest' else b'\xa7' * 32
        args = (allocated, 0 if condition == 'no_digest' else DIGEST)
    elif entry == 0x2e0709:
        args = ()
    else:
        args = (kind, requested)
    stack = STACK - (seed % 4) * 4
    bases = {stack - 0x800: 0x840, HEAP: HEAP_BYTES, FS: 0x30, 0x10118: 4,
             0x1007200: 4, 0x1007300: 12, 0x48c920: 4, 0x41b744: 8,
             DIRECTORY: len(directory), KEYS: 0x130, DIGEST: 0x20, PAYLOAD: len(payload),
             0x41b6c8: 4, 0x56ee28: 4}
    prefix = bytes((i * 3 + seed * 11) % 255 + 1 for i in range(0x800))
    cpu.write(stack - 0x800, prefix + words(RETURN, *args).ljust(0x40, b'\xa5'))
    cpu.write(DIGEST, b'\xa7' * 0x20)
    if seed % 2:
        cpu.write(FS + 0x24, b'\x02')
    gp = [0x8fb6da17 + seed * 0x13 + i * 0x117 for i in range(8)]
    gp[4] = stack
    cpu.prepare(entry, stack, dict(zip(REGS, gp, strict=True)))
    return bases, expected


def capture(cpu, code, case, seed):
    name, entry, _, directory_mode, condition = case
    ranges, expected = prepare(cpu, code, case, seed)
    initial = {address: cpu.read(address, n) for address, n in ranges.items()}
    registers = cpu.registers()
    before = frame(cpu, registers)
    sites, writes, edges, private_stack = [], [], [], {}
    for _ in range(1024):
        pc = registers.rip
        if pc == RETURN:
            break
        if not sites or sites[-1] != pc or pc not in REPEATS:
            sites.append(pc)
        if pc in REPEATS:
            targets = [(registers.rdi, REPEATS[pc])] if registers.rcx else []
        else:
            targets = destinations(code.at(pc), registers)
        stores = [(at, n, cpu.read(at, n).hex()) for at, n in targets]
        registers = step(cpu, registers, code)
        writes.extend([pc, at, old, cpu.read(at, n).hex()] for at, n, old in stores)
        if pc not in EDGES:
            continue
        target, resume, width = EDGES[pc]
        args = cpu.read(registers.rsp, width * 4)
        assert registers.rip == target and struct.unpack_from('<I', args)[0] == resume
        edge = dict(site=pc, target=target, args=args.hex(), before=frame(cpu, registers))
        edges.append(edge)
        if target == 0x2e0fe2:
            assert condition == 'eeprom_boundary'
            _, index, metadata, data, length, result_length = struct.unpack('<6I', args)
            assert index == 0xffff and length == 0x100
            assert (metadata, data, result_length) == (registers.rbp - 4, registers.rbp - 0x108, registers.rbp - 8)
            break
        before_provider = {address: cpu.read(address, n) for address, n in ranges.items()}
        provider_sp = registers.rsp
        registers = run_until(cpu, resume)
        edge['returned'] = frame(cpu, registers)
        changed_banks = [[address, current.hex()] for address, n in ranges.items()
                         if (current := cpu.read(address, n)) != before_provider[address]]
        if target in KERNEL_EDGES:
            # The SHA service does not publish its own dead stack. Keep the
            # exact caller-owned frame/context comparisons across the import.
            sites.append(target)
            stack = next(iter(ranges))
            scratch = [stack + i for i, (a, b) in enumerate(zip(before_provider[stack], cpu.read(stack, ranges[stack])))
                       if a != b and stack + i < provider_sp]
            for address in scratch:
                private_stack.setdefault(address, len(writes))
            edge['native_sha'] = True
        else:
            edge['banks'] = changed_banks
        if target == ALLOCATE:
            assert (registers.rax == 0) == (condition in ('exhausted', 'provider_exhausted'))
        elif target == FREE:
            assert registers.rax & 0xff
    else:
        raise AssertionError('Signature route failed to reach its return or import boundary')
    assert registers.rip == (0x2e0fe2 if condition == 'eeprom_boundary' else RETURN)
    if condition in ('exhausted', 'unsupported', 'unknown_key'):
        wanted = {'exhausted': 8, 'unsupported': 0x32, 'unknown_key': 5}[condition]
        assert registers.rip == RETURN and registers.rax == 0xffffffff
        assert cpu.read(0x1007308, 4) == words(wanted)
    if expected is not None and condition != 'eeprom_boundary':
        assert registers.rax == 0
        assert cpu.read(DIGEST, len(expected)) == expected
    if directory_mode == 'full':
        assert HEAP < registers.rax < HEAP + HEAP_BYTES
        assert cpu.read(registers.rax + 4, 4) == words(KEYS + 0x100)
    row = dict(name=name, entry=entry, before=before, after=frame(cpu, registers),
               private_stack=sorted(private_stack.items()),
               sites=sites, stores=writes, edges=edges,
               banks=[[address, value.hex(), cpu.read(address, len(value)).hex()]
                      for address, value in initial.items()])
    if condition == 'eeprom_boundary':
        wrapper_frame = struct.unpack('<6I', bytes.fromhex(edges[-1]['args']))
        r = run_until(cpu, 0x2e101c)
        handoff = struct.unpack('<6I', cpu.read(r.rsp, 24))
        assert handoff == (0x2e0ff9, *wrapper_frame[1:]) and r.rsp == r.rbp - 24
        row['eeprom_import'] = dict(thunk=0x2e101c, target=0x80000018, return_site=handoff[0],
                                    arguments=handoff[1:], executed_provider=False)
    return row


COMPARE = COMPARE_PREFIX.replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"',
    '#include "campaign/native_campaign_cache_signature_lifecycle_tu15.hpp"\n'
    '#include "campaign/native_campaign_cache_signature_sdk_tu15.hpp"\n'
    '#include "campaign/native_campaign_cache_sha1_tu15.hpp"').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;',
    'namespace lifecycle = native_campaign_cache_signature_lifecycle_tu15;') + r'''
SourcePhysicsWorldRuntimeAbi load_frame(const json &before) {
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.fs_base = 0x1004000;
    abi.gp = before.at("gp").get<decltype(abi.gp)>();
    abi.eflags = before.at("flags");
    abi.x87_status = before.at("fp")[1];
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{before.at("fp")[0], before.at("fp")[2]};
    const auto xmm = unhex(before.at("xmm"));
    std::memcpy(abi.xmm.data(), xmm.data(), xmm.size());
    return abi;
}

std::size_t compare(const json &fixture) {
    Memory memory;
    for (const auto &bank : fixture.at("banks")) memory.banks.emplace(bank.at(0), unhex(bank.at(1)));
    auto writes = json::array(), instructions = json::array();
    SourcePhysicsContactRecordObserver observer = [&](const auto &store) {
        writes.push_back(json::array({store.instruction, store.address, hex(store.before), hex(store.written)}));
    };
    SourcePhysicsContactRuntimeServices services;
    services.instruction = [&](std::uint32_t site) { instructions.push_back(site); };
    using State = physics_world_runtime_detail::WorldState;
    State state{memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(load_frame(fixture.at("before")));
    const auto &edges = fixture.at("edges");
    std::size_t index = 0;
    const auto dispatch = [&](auto &self, State &child, std::uint32_t owner, std::uint32_t site) -> void {
        auto required = [&](auto &nested, auto target, auto from) { self(self, nested, target, from); };
        if (owner == 0x2e07a4 && site == 0x2e07f1) {
            lifecycle::SignatureLifecycle(child, required).begin_request();
            return;
        }
        if (owner == 0x2e0759 && site == 0x2e0873) {
            native_campaign_cache_signature_sdk_tu15::SignatureSdk(child, required).close_sha1();
            return;
        }
        if (owner == 0x2e06a7 && site == 0x2e087f) {
            lifecycle::SignatureLifecycle(child, required).close_keyed();
            return;
        }
        if (owner == 0x122c0 && site == 0x2e0778) {
            lifecycle::SignatureLifecycle(child, required).free_tagged();
            return;
        }
        const auto &edge = edges.at(index++);
        if (site != edge.at("site") || owner != edge.at("target"))
            throw std::runtime_error("Different signature provider");
        const auto args = edge.at("args").get<std::string>();
        std::vector<std::byte> arguments(args.size() / 2);
        memory.read(child.gp[4], arguments);
        if (hex(arguments) != args) throw std::runtime_error("Different signature provider frame");
        check_frame(child.save(), edge.at("before"), 0xed5);
        if (!edge.contains("returned")) throw ChildBoundary{owner};
        if (edge.contains("native_sha")) {
            if (!native_campaign_cache_sha1_tu15::run(child, owner))
                throw std::runtime_error("Missing native SHA service");
            check_frame(child.save(), edge.at("returned"), 0xed5);
            return;
        }
        // Record/replay only the real original process-heap provider at its
        // verified frame. No signature body or synthetic result is replayed.
        for (const auto &bank : edge.at("banks")) memory.banks.at(bank.at(0)) = unhex(bank.at(1));
        child.load(load_frame(edge.at("returned")));
    };
    auto provider = [&](auto &child, auto owner, auto site) { dispatch(dispatch, child, owner, site); };
    lifecycle::SignatureLifecycle controller(state, provider);
    try {
        switch (fixture.at("entry").get<unsigned>()) {
        case 0x12280: controller.allocate_tagged(); break;
        case 0x122c0: controller.free_tagged(); break;
        case 0x2e0709: controller.begin_sha1(); break;
        case 0x2e07a4: controller.begin_request(); break;
        case 0x2e06a7: controller.close_keyed(); break;
        case 0x2e07e5: native_campaign_cache_signature_sdk_tu15::SignatureSdk(state, provider).begin(); break;
        case 0x2e0847: native_campaign_cache_signature_sdk_tu15::SignatureSdk(state, provider).close(); break;
        default: throw std::runtime_error("Unexpected test entry");
        }
    } catch (const ChildBoundary &edge) {
        if (edge.owner != 0x2e0fe2) throw std::runtime_error("Unexpected import boundary");
    }
    if (index != edges.size()) throw std::runtime_error("Different signature provider count");
    if (instructions != fixture.at("sites")) {
        const auto &expected = fixture.at("sites");
        for (std::size_t i = 0; i < std::min(expected.size(), instructions.size()); ++i)
            if (expected.at(i) != instructions.at(i))
                throw std::runtime_error("Instruction mismatch " + std::to_string(i) + " expected " +
                                         expected.at(i).dump() + " observed " + instructions.at(i).dump());
        throw std::runtime_error("Different instruction count");
    }
    const auto excluded = fixture.at("private_stack").get<std::map<std::uint32_t, std::size_t>>();
    const auto &expected_writes = fixture.at("stores");
    if (writes.size() != expected_writes.size()) throw std::runtime_error("Different signature store count");
    for (std::size_t index = 0; index < writes.size(); ++index) {
        const auto &actual = writes.at(index);
        auto expected = expected_writes.at(index);
        if (actual != expected) {
            const auto address = expected.at(1).get<std::uint32_t>();
            const auto actual_before = actual.at(2).get<std::string>();
            auto expected_before = expected.at(2).get<std::string>();
            for (std::size_t i = 0; i < expected_before.size() / 2; ++i) {
                const auto found = excluded.find(address + i);
                if (found != excluded.end() && found->second <= index)
                    expected_before.replace(i * 2, 2, actual_before, i * 2, 2);
            }
            expected.at(2) = expected_before;
            if (actual != expected)
                throw std::runtime_error("Different signature store trace at " + std::to_string(index) +
                                         " expected " + expected.dump() + " observed " + actual.dump());
        }
    }
    check_frame(state.save(), fixture.at("after"), 0xed5);
    for (const auto &bank : fixture.at("banks")) {
        const auto address = bank.at(0).get<std::uint32_t>();
        const auto &actual = memory.banks.at(address);
        auto expected = unhex(bank.at(2));
        for (const auto &[at, after_store] : excluded)
            if (at >= address && at - address < actual.size()) expected[at - address] = actual[at - address];
        if (actual != expected) throw std::runtime_error("Different signature bank bytes at " + std::to_string(address));
    }
    return writes.size();
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream stream(argv[1]);
    const auto rows = json::parse(stream);
    std::size_t stores = 0;
    for (const auto &row : rows) try {
        stores += compare(row);
    } catch (const std::exception &error) {
        std::cerr << row.at("name") << ": " << error.what() << '\n';
        return 1;
    }
    std::cout << rows.size() << " original physical signature routes and " << stores << " ordered stores match\n";
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = {path: sha((ROOT / path).read_bytes()) for path in SOURCES}
    image = Xbe(NEW_DEFAULT)
    assert sha(image.data) == NEW_PIN
    for (start, end), expected in RANGES.items():
        assert sha(image.read(start, end - start)) == expected
    code = _Code(image, '.text')
    cases = (
        ('tag_allocation', 0x12280, 0, 'default', 'allocated'),
        ('tag_allocation_exhausted', 0x12280, 0, 'default', 'provider_exhausted'),
        ('tag_release', 0x122c0, 0, 'default', 'release'),
        ('tag_null_release', 0x122c0, 0, 'default', 'null'),
        ('direct_sha1', 0x2e0709, 0, 'default', 'allocated'),
        ('direct_sha1_exhausted', 0x2e0709, 0, 'default', 'exhausted'),
        ('kind_2', 0x2e07a4, 2, 'default', 'allocated'),
        ('loader_kind_4', 0x2e07e5, 4, 'default', 'allocated'),
        ('loader_kind_4_exhausted', 0x2e07e5, 4, 'default', 'exhausted'),
        ('kind_0_default_key', 0x2e07a4, 0, 'default', 'allocated'),
        ('kind_1_table_key', 0x2e07a4, 1, 'table', 'allocated'),
        ('kind_0_terminated_table', 0x2e07a4, 0, 'terminator', 'unknown_key'),
        ('kind_1_after_table', 0x2e07a4, 1, 'full', 'allocated'),
        ('kind_0_exhausted', 0x2e07a4, 0, 'default', 'exhausted'),
        ('unrecognized_kind', 0x2e07a4, 3, 'default', 'unsupported'),
        ('unrecognized_large_kind', 0x2e07a4, 0xffffffff, 'default', 'unsupported'),
        ('close_and_digest', 0x2e0847, 4, 'default', 'digest'),
        ('close_without_digest', 0x2e0847, 4, 'default', 'no_digest'),
        ('close_keyed_current_title', 0x2e0847, 0, 'default', 'digest'),
        ('close_keyed_alternate_title', 0x2e06a7, 0, 'table', 'digest'),
        ('close_keyed_console', 0x2e0847, 1, 'default', 'digest'),
        ('close_keyed_console_alternate', 0x2e06a7, 1, 'table', 'digest'),
        ('close_keyed_without_digest', 0x2e0847, 0, 'default', 'no_digest'),
        ('close_keyed_console_without_digest', 0x2e0847, 1, 'default', 'no_digest'),
        ('close_keyed_console_eeprom_boundary', 0x2e0847, 1, 'default', 'eeprom_boundary'),
    )
    rows = []
    with OriginalAudioCpu(image, scratch / 'signature-original.elf', 0x27f, 0x1f80,
                          [(HEAP, HEAP_BYTES), (KERNEL_BASE, 0x2c000)]) as cpu:
        set_fs(cpu)
        kernel = kernel_bytes(image)
        provenance = key_provenance(image, kernel)
        cpu.write(KERNEL_BASE, kernel)
        for _, cell, export, *_ in KERNEL_EDGES.values():
            cpu.write(cell, words(export))
        provenance['type_8_installer'].update(capture_type8_installation(cpu, image, code))
        for seed, case in enumerate(cases):
            rows.append(capture(cpu, code, case, seed))
    fixture = scratch / 'signature-original-cases.json'
    fixture.write_text(json.dumps(rows))
    native = scratch / 'signature-native.cpp'
    native.write_text(COMPARE)
    commands, results = [], {}
    for compiler in ('g++', 'clang++'):
        executable = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-Iinclude', '-Isrc', str(native), '-o', str(executable)]
        subprocess.run(command, cwd=ROOT, check=True)
        results[compiler] = subprocess.check_output([executable, fixture], text=True).strip()
        commands.append(command)
        print(results[compiler], flush=True)
    assert all(sha((ROOT / path).read_bytes()) == expected for path, expected in sources.items())
    report = dict(passed=True, original_sha256=NEW_PIN, original_machine='Linux x86_64 hardware IA32 mode',
                  original_heap_creator=CREATE_HEAP, original_provider_return_values=True,
                  original_kernel_sha256=[CODE_PIN, DATA_PIN],
                  key_provenance=provenance,
                  original_bodies={f'{start:x}-{end:x}': pin for (start, end), pin in RANGES.items()},
                  cases=[dict(name=row['name'], sites=len(row['sites']), stores=len(row['stores']),
                              providers=[{key: edge[key] for key in ('site', 'target', 'args')}
                                         | (dict(eax=edge['returned']['gp'][0]) if 'returned' in edge else {})
                                         for edge in row['edges']])
                         | ({'eeprom_import': row['eeprom_import']} if 'eeprom_import' in row else {}) for row in rows],
                  native_sha256=sha(native.read_bytes()), compiler_commands=commands, compilers=results,
                  sources=sources, scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
