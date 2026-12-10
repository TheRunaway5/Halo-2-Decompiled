#!/usr/bin/env python3
"""Compare TU1.5 signing-path lookup and lowercase through their original providers."""

import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

from validate_native_campaign_cache_header_validation_tu15 import run_until, step
from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, ROOT, RETURN, STACK,
    Xbe, _Code, destinations, frame,
)

PATH_HEADER = 'src/campaign/native_campaign_cache_signing_path_tu15.hpp'
LOWER_HEADER = 'src/campaign/native_campaign_cache_ascii_lowercase_tu15.hpp'
LOOKUP, LOWER, FACTORY = 0x21b7b0, 0x32b946, 0x21b770
BUILTIN, REGISTERED, ENABLED, ROW_SIZE = 0x453c28, 0x52beb0, 0x52d494, 0x118
PATH, FACTORY_INPUT, LOCALE, LOCALE_TABLE_POINTER = 0x1004000, 0x1006000, 0x48d508, 0x46e8e4
SPANS = {
    LOOKUP: (0x21b830, 'a8e7f6191307b0ad4205c07eff0ed48822d9d93ac51f07bb843dcb1300c9b6e0'),
    LOWER: (0x32b98d, '01a92e7b87d772dc8c6a30d1cef03313f7b125e3ba721cd5df4556d38b4c407c'),
    FACTORY: (LOOKUP, 'cf07049c8a08391e53a8c8315be2dfc8d9d51087725ad4d76f0ae8bcbdd7abb2'),
    0x32f02c: (0x32f05c, 'dc15060762ea94896e03479c6dc6f0c8756b015312233f16c0d7f942fc917f00'),
}
BUILTIN_SHA = '4685f115032de4dfe3d87d9ec0686e69c44970f4ef7e31dc936acd39a049a428'
EDGES = {0x21b7d7: (0x11f2f0, 0x21b7dc, 4), 0x21b7fb: (0x11f2f0, 0x21b800, 4),
         0x32b981: (0x32f02c, 0x32b986, 12)}
CALLERS = {0x21b502: (LOOKUP, 0x21b507), 0x21b555: (LOOKUP, 0x21b55a),
           0x11f2fc: (LOWER, 0x11f301), 0x11f309: (LOWER, 0x11f30e),
           0x11f330: (LOWER, 0x11f335), 0x11f33d: (LOWER, 0x11f342)}
STAGES = {LOOKUP: 'lookup', 0x21b7dc: 'registered', 0x21b800: 'builtin',
          LOWER: 'lower', 0x32b986: 'locale'}


def authenticate(image, code):
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    for start, (end, digest) in SPANS.items():
        assert hashlib.sha256(image.read(start, end - start)).hexdigest() == digest
    assert hashlib.sha256(image.read(BUILTIN, 13 * ROW_SIZE)).hexdigest() == BUILTIN_SHA
    for site, (target, resume, *_) in {**EDGES, **CALLERS}.items():
        op = code.at(site)
        assert op.mnemonic == 'call' and op.operands[0].imm == target and site + op.size == resume
    assert image.read(LOCALE, 4) == bytes(4)
    assert image.read(LOCALE_TABLE_POINTER, 4) == struct.pack('<I', 0x41fc4a)


def setup(cpu, code, seed, argument, entry, caller, extra):
    stack = STACK - 4 * (seed % 4)
    gp = [0x8cc419e1 + seed * 0xa3 + i * 0x135 for i in range(8)]
    gp[4] = stack
    pattern = bytes((i + seed * 7) % 255 + 1 for i in range(0x100))
    words = [argument] if caller else [RETURN, argument]
    banks = {stack - 0x100: pattern + struct.pack(f'<{len(words)}I', *words) + pattern[:0x20], **extra}
    for address, raw in banks.items():
        cpu.write(address, raw)
    cpu.prepare(caller or entry, stack, dict(zip(REGS, gp, strict=True)))
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    registers = cpu.registers()
    if caller:
        registers = step(cpu, registers, code)
        assert registers.rip == entry
    return registers, banks, CALLERS[caller][1] if caller else RETURN


def capture(cpu, code, name, registers, banks, stop):
    rows, providers = [], []
    expected_return_size = 8 if registers.rip == LOOKUP else 4
    entry_stack = registers.rsp
    while registers.rip != stop:
        stage = STAGES[registers.rip]
        before = frame(cpu, registers)
        starts = {at: cpu.read(at, len(raw)) for at, raw in banks.items()}
        sites, stores, edge = [], [], None
        while registers.rip != stop:
            pc = registers.rip
            assert len(sites) < 30
            sites.append(pc)
            pending = [(at, n, cpu.read(at, n)) for at, n in destinations(code.at(pc), registers)]
            registers = step(cpu, registers, code)
            stores.extend([pc, at, old.hex(), cpu.read(at, n).hex()] for at, n, old in pending)
            if pc in EDGES:
                target, resume, width = EDGES[pc]
                args = cpu.read(registers.rsp, width)
                assert registers.rip == target and struct.unpack_from('<I', args)[0] == resume
                edge = dict(site=pc, target=target, resume=resume, args=args.hex())
                break
        flag_ops = [code.at(pc).mnemonic for pc in sites
                    if code.at(pc).mnemonic in ('test', 'xor', 'add', 'cmp', 'inc')]
        undefined_af = not flag_ops or flag_ops[-1] in ('test', 'xor')
        rows.append(dict(name=f'{name}_{len(rows)}_{stage}', stage=stage, before=before,
                         after=frame(cpu, registers), sites=sites, stores=stores, edge=edge,
                         flag_mask=0xec5 if undefined_af else 0xed5,
                         banks=[[at, raw.hex(), cpu.read(at, len(raw)).hex()] for at, raw in starts.items()]))
        if edge is None:
            break
        if target == 0x11f2f0:
            assert registers.rcx == PATH
            begin, end = (REGISTERED + 4, ENABLED) if pc == 0x21b7d7 else (BUILTIN, BUILTIN + 13 * ROW_SIZE)
            assert begin <= registers.rax < end and (registers.rax - begin) % ROW_SIZE == 0
        else:
            assert struct.unpack_from('<I', args, 8)[0] == 1
        provider_stack = registers.rsp
        registers = run_until(cpu, resume)
        assert registers.rsp == provider_stack + 4
        providers.append((pc, target))
    assert registers.rsp == entry_stack + expected_return_size
    return rows, providers, registers.rax & 0xffffffff


def registered_input(rows, input_count):
    raw = bytearray(ENABLED - REGISTERED)
    struct.pack_into('<i', raw, 0, input_count)
    for i, path in enumerate(rows):
        start = 4 + i * ROW_SIZE
        raw[start:start + len(path)] = path
    return raw


def actual_registered_factory(cpu, rows, input_count):
    raw = registered_input(rows, input_count)
    cpu.write(FACTORY_INPUT, raw)
    cpu.write(STACK, struct.pack('<I', RETURN))
    cpu.write(REGISTERED, bytes(len(raw) + 1))
    cpu.prepare(FACTORY, STACK, {'rax': FACTORY_INPUT})
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    registers = run_until(cpu, RETURN)
    assert registers.rax & 0xff == 1
    struct.pack_into('<I', raw, 0, min(20, input_count))
    assert cpu.read(REGISTERED, len(raw) + 1) == bytes(raw) + b'\1'
    return cpu.read(REGISTERED, len(raw) + 1)


def lookup_cases(cpu, image):
    constants = image.read(BUILTIN, 13 * ROW_SIZE)
    builtins = [constants[i:i + ROW_SIZE].split(b'\0', 1)[0] for i in range(0, len(constants), ROW_SIZE)]
    custom = [f'fixture\\custom\\{i}'.encode() for i in range(20)]
    disabled = bytes(registered_input(custom, 20)) + b'\0'
    empty = bytes(registered_input((), 0)) + b'\1'
    negative = bytes(registered_input((), -1)) + b'\1'
    for i, path in enumerate(builtins):
        yield f'builtin_{i}', path.upper(), disabled, False, 0, True, 0x21b502 if i % 2 else 0
    yield 'closed_registered', custom[5], disabled, False, 0, False, 0x21b555
    yield 'enabled_empty', builtins[0], empty, False, 0, True, 0x21b555
    yield 'enabled_negative', builtins[0], negative, False, 0, True, 0
    yield 'miss', b'scenarios\\solo\\00a_introduction\\00a_introduction', disabled, False, 0, False, 0x21b502
    yield 'empty_name', b'', disabled, False, 0, False, 0
    for i, (path, match) in enumerate(((custom[0].upper(), True), (custom[-1].upper(), True),
                                       (builtins[-1], True), (b'absent', False))):
        factory = actual_registered_factory(cpu, custom, 21 if i & 1 else 20)
        yield f'factory_{i}', path, factory, True, 0, match, 0x21b555 if i & 1 else 0x21b502
    yield 'active_locale_exact', builtins[0], empty, False, 1, True, 0
    yield 'active_locale_case', builtins[0].upper(), empty, False, 1, False, 0


COMPARE = COMPARE_PREFIX.replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"',
    '#include "campaign/native_campaign_cache_signing_path_tu15.hpp"\n#include "campaign/native_campaign_cache_ascii_lowercase_tu15.hpp"').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;',
    'namespace path = native_campaign_cache_signing_path_tu15;\nnamespace lower = native_campaign_cache_ascii_lowercase_tu15;') + r'''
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

    const auto &edge = fixture.at("edge");
    const auto dispatch = [&](auto &child, std::uint32_t owner, std::uint32_t site) {
        if (edge.is_null() || site != edge.at("site") || owner != edge.at("target"))
            throw std::runtime_error("Native signing path selected a different provider");
        const auto args = edge.at("args").get<std::string>();
        std::vector<std::byte> frame(args.size() / 2);
        memory.read(child.gp[4], frame);
        if (hex(frame) != args) throw std::runtime_error("Native signing path provider frame differs");
        throw ChildBoundary{owner};
    };
    path::SigningPathLookup lookup(state, dispatch);
    lower::AsciiLowercase lowercase(state, dispatch);
    json reached;
    try {
        if (fixture.at("stage") == "lookup") lookup.run();
        else if (fixture.at("stage") == "registered") lookup.continue_after_registered_comparison();
        else if (fixture.at("stage") == "builtin") lookup.continue_after_builtin_comparison();
        else if (fixture.at("stage") == "lower") lowercase.run();
        else if (fixture.at("stage") == "locale") lowercase.continue_after_classifier();
        else throw std::runtime_error("Unrecognized cache signing continuation");
    } catch (const ChildBoundary &call) {
        reached = call.owner;
    }
    if (reached != (edge.is_null() ? json() : edge.at("target")) ||
        instructions != fixture.at("sites") || writes != fixture.at("stores"))
        throw std::runtime_error("Cache signing provider, instruction, or store observations differ");
    check_frame(state.save(), fixture.at("after"), fixture.at("flag_mask"));
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(2)))
            throw std::runtime_error("Cache signing final bank differs");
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
    std::cout << rows.size() << " physical signing-path and lowercase stages and " << stores << " ordered stores match\n";
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    files = (
        PATH_HEADER, LOWER_HEADER, 'tools/validate_native_campaign_cache_signing_path_tu15.py',
        'tools/validate_native_campaign_cache_header_validation_tu15.py',
        'tools/validate_native_campaign_menu_local_users_tu15.py', 'tools/validate_native_campaign_game_exit_tu15.py',
        'tools/original_audio_cpu.py', 'src/physics/runtime/physics_step_internal.hpp',
        'src/physics/runtime/physics_world_runtime_internal.hpp',
    )
    pins = {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in files}
    image = Xbe(NEW_DEFAULT)
    code = _Code(image, '.text')
    authenticate(image, code)
    rows, provider_calls, caller_runs = [], [], Counter()
    factories = path_count = lower_count = 0
    with OriginalAudioCpu(image, scratch / 'original.elf', 0x27f, 0x1f80) as cpu:
        for i, (name, path, registered, factory, locale, matched, caller) in enumerate(lookup_cases(cpu, image)):
            banks = {PATH: path + bytes(1), LOCALE: struct.pack('<I', locale)}
            if not factory:
                banks[REGISTERED] = registered
            registers, inputs, stop = setup(cpu, code, i, PATH, LOOKUP, caller, banks)
            inputs[REGISTERED] = registered
            inputs[BUILTIN] = image.read(BUILTIN, 13 * ROW_SIZE)
            captured, calls, result = capture(cpu, code, name, registers, inputs, stop)
            assert (result & 0xff) == int(matched)
            rows.extend(captured)
            provider_calls.extend(calls)
            path_count += 1
            factories += bool(factory)
            if caller:
                caller_runs[hex(caller)] += 1
        lower_callers = (0, 0x11f2fc, 0x11f309, 0x11f330, 0x11f33d)
        values = (0, 0x40, 0x41, 0x5a, 0x5b, 0x61, 0x7f, 0x80, 0xff, 0x100, 0x4141, 0xff80, 0xffff)
        for locale in (0, 1, 0x80000000):
            for i, char in enumerate(values):
                caller = lower_callers[i % len(lower_callers)]
                current = char | ((0x7420 + i) << 16)
                banks = {LOCALE: struct.pack('<I', locale)}
                registers, inputs, stop = setup(cpu, code, i, current, LOWER, caller, banks)
                captured, calls, result = capture(cpu, code, f'lower_{locale:08x}_{char:04x}', registers, inputs, stop)
                assert result == (char + 0x20 if locale == 0 and 0x41 <= char <= 0x5a else char)
                rows.extend(captured)
                provider_calls.extend(calls)
                lower_count += 1
                if caller:
                    caller_runs[hex(caller)] += 1
    coverage = {}
    for entry in (LOOKUP, LOWER):
        end = SPANS[entry][0]
        reached = {pc for row in rows for pc in row['sites'] if entry <= pc < end}
        assert reached == {op.address for op in code.md.disasm(image.read(entry, end - entry), entry)
                           if op.mnemonic != 'int3'}
        coverage[hex(entry)] = [hex(pc) for pc in sorted(reached)]
    source, fixtures = scratch / 'compare.cpp', scratch / 'cases.json'
    source.write_text(COMPARE)
    fixtures.write_text(json.dumps(rows, separators=(',', ':')))
    compilers, commands = {}, []
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-Iinclude', '-Isrc', str(source), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-omit-frame-pointer'))
        commands.append(command)
        subprocess.run(command, cwd=ROOT, check=True)
        compilers[compiler] = subprocess.check_output([binary, fixtures], text=True).strip()
        print(compilers[compiler], flush=True)
    assert all(hashlib.sha256((ROOT / name).read_bytes()).hexdigest() == pin for name, pin in pins.items())
    report = dict(passed=True, original_sha256=NEW_PIN, original_body_spans=SPANS,
                  physical_stages=len(rows), original_lookup_returns=path_count, original_lowercase_returns=lower_count,
                  real_registered_factory_returns=factories, original_builtin_rows=13, builtin_table_sha256=BUILTIN_SHA,
                  caller_runs=caller_runs, original_provider_edges=EDGES,
                  original_provider_returns=Counter(hex(site) for site, _ in provider_calls),
                  ordered_stores=sum(len(row['stores']) for row in rows), executable_sites=coverage,
                  source_sha256=pins, address_undefined_sanitizers=args.sanitizers,
                  compilers=compilers, commands=commands, production_binding_qualified=False,
                  original_instructions_patched=False, observed_original_provider_results_injected=False,
                  owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
