#!/usr/bin/env python3
"""Compare native cache path instructions and owned stores against physical TU1.5."""

import argparse
from collections import Counter
from dataclasses import dataclass
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

from validate_native_campaign_cache_header_validation_tu15 import run_until, step
from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE as MENU_COMPARE, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, ROOT, RETURN, STACK,
    Xbe, _Code, destinations, frame,
)


HEADER = 'src/campaign/native_campaign_cache_path_tu15.hpp'
ENTRY, STRIP, PATH_FORMAT, BOUNDED = 0x1a51d0, 0x1a5160, 0xb86f0, 0x32ba80
SPAN, FIND = 0x32b9f0, 0x32ba40
LOOKUP, LOOKUP_CALL, LOOKUP_RESUME = 0x1a4e80, 0x1a4e98, 0x1a4e9d
PATH, DST, DELIMITERS = 0x1005000, 0x1006000, 0x1007000
DEFAULT_FMT, RETAINED_FMT, EXTENSION = 0x46078c, 0x46079c, 0x45cfdc
REGISTRY, SLOT_BYTES, SLOT_COUNT = 0x566ad8, 0x804, 6
BODIES = {
    ENTRY: (0x1a5257, '468ea93b9cd82156c11158f11ee0ff7819f339446f677ca7e757fa4dd61cdca7'),
    STRIP: (0x1a51ce, '7768cb4328f0747f00b3aff5e624738e0414aaa9d05ce565925913668e58cbbc'),
    PATH_FORMAT: (0xb8712, '97226eda102c3b8b6c48a1716cad61cde61a56561a288060bb72f8270c8f503b'),
    BOUNDED: (0x32bad6, 'bd2fae4deb22dd66a2739895433f601327087b38b2fb114d35735cbee035f2e7'),
    SPAN: (0x32ba36, 'f250758db89da8bace57e1367e10641e50922f3a0700fe1b70a6f2e6999f4f70'),
    FIND: (0x32ba80, 'a16dfe25ad12e05a7697f94c0a3001966cf8ff212eb4cfd4156cbfa82b56f9b5'),
}
EXTERNAL = {0x32c0a0: 12, 0x32a4e0: 16, 0x32d258: 16, 0x32d0b1: 12}
LITERALS = {DEFAULT_FMT: b'd:\\maps\\%s.map\0', RETAINED_FMT: b'%s.map\0', EXTENSION: b'.\0'}
FLAG_OPS = frozenset(('add', 'cmp', 'sub', 'or', 'xor', 'test', 'inc', 'dec'))


@dataclass(frozen=True)
class Case:
    name: str
    request: bytes
    expected: bytes | int
    entry: int = ENTRY
    from_lookup: bool = False
    alias: bool = False
    delimiters: bytes = b'.'
    limit: int = 255
    null_output: bool = False


def corpus():
    yield Case('empty', b'', b'd:\\maps\\.map')
    yield Case('normal_leaf_without_slash', b'LOCKOUT', b'd:\\maps\\lockout.map')
    yield Case('original_registry_caller_default', b'd:\\maps\\Midship.debug.MAP',
               b'd:\\maps\\midship.map', from_lookup=True)
    yield Case('original_registry_caller_t', b't:\\DLC\\Relic.MAP',
               b't:\\dlc\\relic.map', from_lookup=True)
    yield Case('original_registry_caller_w', b'w:\\Users\\COAGULATION.MAP',
               b'w:\\users\\coagulation.map', from_lookup=True)
    yield Case('t_exact_short', b't:\\', b't:\\.map')
    yield Case('w_exact_short', b'w:\\', b'w:\\.map')
    yield Case('uppercase_drive', b'T:\\DLC\\Relic.MAP', b'd:\\maps\\relic.map')
    yield Case('t_missing_colon', b'tRail', b'd:\\maps\\trail.map')
    yield Case('w_missing_colon', b'wRail', b'd:\\maps\\wrail.map')
    yield Case('t_missing_backslash', b't:/Maps/Relic', b'd:\\maps\\t:/maps/relic.map')
    yield Case('w_missing_backslash', b'w:/Maps/Relic', b'd:\\maps\\w:/maps/relic.map')
    yield Case('complete_d_drive_shrinks', b'd:\\MAPS\\Ascension.MAP', b'd:\\maps\\ascension.map')
    yield Case('multiple_folders_and_empty_leaf', b'd:\\A\\B\\', b'd:\\maps\\.map')
    yield Case('leading_period', b'.Profile.MAP', b'd:\\maps\\.profile.map')
    yield Case('all_periods', b'...', b'd:\\maps\\....map')
    yield Case('retained_directory_period', b't:\\D.L.C\\Relic.MAP', b't:\\d.map')
    yield Case('literal_percent_in_argument', b'%s-%08X', b'd:\\maps\\%s-%08x.map')
    yield Case('non_ascii_bytes_are_retained', b'Z[{-\x80\xdd\xff', b'd:\\maps\\z[{-\x80\xdd\xff.map')
    yield Case('one_buffer_source_and_destination', b'd:\\MAPS\\Gemini.MAP',
               b'd:\\maps\\gemini.map', alias=True)
    for size in (242, 243, 244, 245, 254, 255, 256, 300):
        name = b'A' * size
        yield Case(f'default_{size}_long', name, (b'd:\\maps\\' + name[:255].lower() + b'.map')[:255])
    for size in (247, 248, 249, 250, 251, 252, 253, 260):
        name = b'w:\\' + b'Z' * size
        yield Case(f'retained_{size}_long', name, (name[:255].lower() + b'.map')[:255])
    yield Case('strip_bound', b'Q' * 256, b'q' * 255, STRIP)
    yield Case('span_empty_set', b'map.name', 0, SPAN, delimiters=b'')
    yield Case('span_many_delimiters', b'\x80A9xb', 3, SPAN, delimiters=b'A\x80-9')
    yield Case('find_missing_byte', b'abc', 0, FIND, delimiters=b'.-\xff')
    yield Case('find_empty_set', b'abc', 0, FIND, delimiters=b'')
    yield Case('find_high_byte', b'abc\xffd', PATH + 3, FIND, delimiters=b'\x80\xff')
    yield Case('bounded_count_only', b'ascension', 21, BOUNDED, null_output=True)
    yield Case('bounded_limit_zero', b'ascension', -1, BOUNDED, limit=0)


def authenticate(image, code):
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    for entry, (end, digest) in BODIES.items():
        assert hashlib.sha256(image.read(entry, end - entry)).hexdigest() == digest
    for address, value in LITERALS.items():
        assert image.read(address, len(value)) == value
    call = code.at(LOOKUP_CALL)
    assert call.mnemonic == 'call' and call.operands[0].imm == ENTRY and call.address + call.size == LOOKUP_RESUME


def setup(cpu, code, case, seed):
    stack = STACK - 4 * (seed % 4)
    source = PATH if case.entry in (SPAN, FIND) or case.alias else PATH + seed % 4
    destination = source if case.alias else DST
    gp = [0xadf48e93 + seed * 0x107c + index * 0x31 for index in range(8)]
    gp[0], gp[3], gp[4], gp[6], gp[7] = source, destination, stack, destination, source
    stack_bytes = bytearray((index + seed * 31) % 255 + 1 for index in range(0x900))
    stack_bytes += struct.pack('<I', RETURN) + bytes(24)
    request = case.request + b'\0' + bytes(15)
    banks = {stack - 0x900: stack_bytes, source: request, **LITERALS}
    if case.alias:
        banks[source] += bytes(0x100 - len(banks[source]))
    else:
        banks[destination] = bytes([0xa5 ^ seed]) * 0x100
    if case.entry in (SPAN, FIND):
        banks[DELIMITERS] = case.delimiters + b'\0'
        struct.pack_into('<2I', stack_bytes, 0x904, source, DELIMITERS)
    elif case.entry == BOUNDED:
        arguments = source + 0x180
        banks[arguments] = struct.pack('<I', source)
        struct.pack_into('<4I', stack_bytes, 0x904, 0 if case.null_output else destination,
                         case.limit, DEFAULT_FMT, arguments)
    if case.from_lookup:
        registry = bytearray(SLOT_COUNT * SLOT_BYTES)
        expected = case.expected.upper() + b'\0'
        offset = 3 * SLOT_BYTES + 0x24
        registry[offset:offset + len(expected)] = expected
        banks[REGISTRY] = registry
    for address, data in banks.items():
        if address not in LITERALS:
            cpu.write(address, bytes(data))
    initial = LOOKUP if case.from_lookup else case.entry
    cpu.prepare(initial, stack, dict(zip(REGS, gp, strict=True)))
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    registers = cpu.registers()
    if case.from_lookup:
        while registers.rip != ENTRY:
            assert LOOKUP <= registers.rip <= LOOKUP_CALL
            registers = step(cpu, registers, code)
        destination = registers.rbx
        assert registers.rdi == source and cpu.read(registers.rsp, 4) == struct.pack('<I', LOOKUP_RESUME)
    return registers, banks, destination


def memory_destinations(op, registers):
    if op.mnemonic == 'bts':
        return [(registers.rsp + (registers.rax >> 5) * 4, 4)]
    return destinations(op, registers)


def capture(cpu, image, code, case, seed):
    registers, banks, destination = setup(cpu, code, case, seed)
    initial_stack = registers.rsp
    stop = LOOKUP_RESUME if case.from_lookup else RETURN
    original_frames = []
    stage_entry, stage_resumes = case.entry, []
    rows, providers = [], Counter()
    while registers.rip != stop:
        initial = frame(cpu, registers)
        starts = {at: cpu.read(at, len(data)) for at, data in banks.items()}
        instructions, stores, edge, last_flags = [], [], None, None
        while registers.rip != stop:
            site = registers.rip
            assert any(entry <= site < end for entry, (end, _) in BODIES.items()), hex(site)
            op = code.at(site)
            instructions.append(site)
            if op.mnemonic in FLAG_OPS:
                last_flags = op.mnemonic
            pending = [(at, width, cpu.read(at, width)) for at, width in memory_destinations(op, registers)]
            registers = step(cpu, registers, code)
            stores.extend([site, at, before.hex(), cpu.read(at, width).hex()] for at, width, before in pending)
            if op.mnemonic == 'call':
                target, resume = op.operands[0].imm, site + op.size
                assert registers.rip == target
                assert cpu.read(registers.rsp, 4) == struct.pack('<I', resume)
                if target not in BODIES:
                    args = cpu.read(registers.rsp, EXTERNAL[target])
                    sample = code.at(target)
                    assert cpu.read(target, sample.size) == image.read(target, sample.size)
                    edge = dict(site=site, target=target, resume=resume, args=args.hex())
                    break
                original_frames.append(resume)
            elif op.mnemonic == 'ret' and original_frames:
                assert registers.rip == original_frames.pop()
        rows.append(dict(name=f'{case.name}_{len(rows)}', entry=stage_entry, resumes=stage_resumes,
                         before=initial, after=frame(cpu, registers), sites=instructions, stores=stores,
                         provider=edge, flag_mask=0xec5 if last_flags in ('or','xor','test') else 0xed5,
                         banks=[[at, data.hex(), cpu.read(at, len(data)).hex()] for at, data in starts.items()]))
        if edge:
            provider_esp = registers.rsp
            registers = run_until(cpu, edge['resume'])
            assert registers.rsp == provider_esp + 4
            providers[hex(edge['target'])] += 1
            stage_entry = None
            stage_resumes = [edge['resume'], *reversed(original_frames)]
    assert not original_frames and registers.rsp == initial_stack + 4
    if isinstance(case.expected, bytes):
        actual = cpu.read(destination, 0x100)
        assert actual.split(b'\0', 1)[0] == case.expected, (case.name, actual, case.expected)
        assert actual[-1] == 0
        if case.entry == ENTRY:
            assert registers.rax == destination
    else:
        assert registers.rax == case.expected & 0xffffffff, (case.name, hex(registers.rax))
    if case.from_lookup:
        registers = run_until(cpu, RETURN)
        assert registers.rax == 3 and registers.rsp == initial_stack + 0x118
    return rows, providers


COMPARE = MENU_COMPARE.split('unsigned compare(', 1)[0].replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"',
    '#include "campaign/native_campaign_cache_path_tu15.hpp"').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;',
    'namespace cache = native_campaign_cache_path_tu15;') + r'''
unsigned compare(const json &fixture) {
    Memory memory;
    for (const auto &bank : fixture.at("banks")) memory.banks.emplace(bank.at(0), unhex(bank.at(1)));
    auto writes = json::array(), instructions = json::array();
    SourcePhysicsContactRecordObserver observer = [&](const auto &store) {
        writes.push_back(json::array({store.instruction, store.address, hex(store.before), hex(store.written)}));
    };
    SourcePhysicsContactRuntimeServices services;
    services.instruction = [&](std::uint32_t site) { instructions.push_back(site); };
    physics_world_runtime_detail::WorldState state{memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
    SourcePhysicsWorldRuntimeAbi abi{};
    const auto &before = fixture.at("before");
    abi.gp = before.at("gp").get<decltype(abi.gp)>();
    abi.eflags = before.at("flags");
    abi.x87_status = before.at("fp")[1];
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{before.at("fp")[0], before.at("fp")[2]};
    const auto xmm = unhex(before.at("xmm"));
    std::memcpy(abi.xmm.data(), xmm.data(), xmm.size());
    state.load(abi);

    const auto &expected = fixture.at("provider");
    const auto dispatch = [&](auto &callee, std::uint32_t owner, std::uint32_t site) {
        if (owner != 0x32c0a0u && owner != 0x32a4e0u && owner != 0x32d258u && owner != 0x32d0b1u) {
            throw std::logic_error("Local owner requires the native dispatcher");
        }
        if (expected.is_null() || site != expected.at("site") || owner != expected.at("target"))
            throw std::runtime_error("Unexpected original cache path provider");
        const auto args = expected.at("args").get<std::string>();
        std::vector<std::byte> frame(args.size() / 2);
        memory.read(callee.gp[4], frame);
        if (hex(frame) != args) throw std::runtime_error("Native cache path provider arguments differ");
        throw ChildBoundary{owner};
    };
    std::function<void(physics_world_runtime_detail::WorldState &, std::uint32_t, std::uint32_t)> route;
    route = [&](auto &callee, std::uint32_t owner, std::uint32_t site) {
        switch (owner) {
        case 0x1a5160u: case 0xb86f0u: case 0x32ba80u: case 0x32b9f0u: case 0x32ba40u:
            cache::CachePath(callee, route).run(owner);
            return;
        default: dispatch(callee, owner, site);
        }
    };
    cache::CachePath path(state, route);
    json stopped;
    try {
        if (!fixture.at("entry").is_null()) path.run(fixture.at("entry"));
        for (const auto &resume : fixture.at("resumes")) path.resume(resume);
    } catch (const ChildBoundary &edge) {
        stopped = edge.owner;
    }
    if (stopped != (expected.is_null() ? json() : expected.at("target")))
        throw std::runtime_error("Native cache path provider stop differs");
    compare_log(instructions, fixture.at("sites"), "Instruction order");
    compare_log(writes, fixture.at("stores"), "Ordered writes");
    check_frame(state.save(), fixture.at("after"), fixture.at("flag_mask"));
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(2)))
            throw std::runtime_error("Native cache path memory differs");
    return unsigned(writes.size());
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream input(argv[1]);
    const auto rows = json::parse(input);
    unsigned stores = 0;
    for (const auto &row : rows) try {
        stores += compare(row);
    } catch (const std::exception &error) {
        std::cerr << row.at("name") << ": " << error.what() << '\n';
        return 1;
    }
    std::cout << rows.size() << " physical cache path stages and " << stores << " ordered stores match\n";
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    files = (HEADER, 'tools/validate_native_campaign_cache_path_tu15.py',
             'tools/validate_native_campaign_cache_header_validation_tu15.py',
             'tools/validate_native_campaign_menu_local_users_tu15.py',
             'tools/validate_native_campaign_game_exit_tu15.py', 'tools/original_audio_cpu.py',
             'src/physics/runtime/physics_step_internal.hpp', 'src/physics/runtime/physics_world_runtime_internal.hpp')
    pins = {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in files}
    image, cases, rows, providers = Xbe(NEW_DEFAULT), list(corpus()), [], Counter()
    code = _Code(image, '.text')
    authenticate(image, code)
    with OriginalAudioCpu(image, scratch / 'original.elf', 0x27f, 0x1f80) as cpu:
        for seed, case in enumerate(cases):
            captured, calls = capture(cpu, image, code, case, seed)
            rows.extend(captured)
            providers.update(calls)
    sites = {site for row in rows for site in row['sites']}
    uncovered = [hex(op.address) for entry, (end, _) in BODIES.items()
                 for op in code.md.disasm(image.read(entry, end-entry), entry) if op.address not in sites]
    source, fixtures = scratch / 'compare.cpp', scratch / 'cases.json'
    source.write_text(COMPARE)
    fixtures.write_text(json.dumps(rows, separators=(',', ':')))
    results, commands = {}, []
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-Iinclude', '-Isrc', str(source), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-omit-frame-pointer'))
        commands.append(command)
        subprocess.run(command, cwd=ROOT, check=True)
        results[compiler] = subprocess.check_output([binary, fixtures], text=True).strip()
        print(results[compiler], flush=True)
    assert all(hashlib.sha256((ROOT / name).read_bytes()).hexdigest() == pin for name, pin in pins.items())
    report = dict(passed=True, original_sha256=NEW_PIN, source_bodies={hex(key): value for key, value in BODIES.items()},
                  physical_cases=len(cases), physical_stages=len(rows), original_provider_returns=providers,
                  original_1a4e98_caller_cases=sum(case.from_lookup for case in cases),
                  literals={hex(at): value.hex() for at, value in LITERALS.items()},
                  original_sites=len(sites), uncovered_sites=uncovered,
                  ordered_owned_stores=sum(len(row['stores']) for row in rows),
                  original_instructions_patched=False, provider_results_supplied=False,
                  source_sha256=pins, address_undefined_sanitizers=args.sanitizers,
                  production_binding_qualified=False, compilers=results, commands=commands,
                  owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
