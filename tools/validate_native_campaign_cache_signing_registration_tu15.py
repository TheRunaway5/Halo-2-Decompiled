#!/usr/bin/env python3
"""Compare the native TU1.5 signing-table publisher against unchanged i386."""

import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

from validate_native_campaign_cache_header_validation_tu15 import step
from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, ROOT, RETURN, STACK,
    Xbe, _Code, destinations, frame,
)
from validate_native_campaign_cache_signing_path_tu15 import BUILTIN, BUILTIN_SHA, ENABLED, LOCALE, REGISTERED, ROW_SIZE


HEADER = 'src/campaign/native_campaign_cache_signing_registration_tu15.hpp'
ENTRY, END, REP = 0x21b770, 0x21b7b0, 0x21b789
CALLER, CALL, RESUME = 0x197212, 0x197214, 0x197219
PAYLOAD, COUNT, EXTENT = 0x1004000, 0x579, 0x579 * 4
BODY_SHA = 'cf07049c8a08391e53a8c8315be2dfc8d9d51087725ad4d76f0ae8bcbdd7abb2'
COLD_BANK_SHA = '5a97ccef41a7a3fb39fad6783c8f9abb1fad682ff765300437a86d244901a33b'
COLD_LOCALE_SHA = 'df3f619804a92fdb4057192dc43dd748ea778adc52bc498ce80524c014b81119'


def authenticate(image, code):
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    assert hashlib.sha256(image.read(ENTRY, END - ENTRY)).hexdigest() == BODY_SHA
    assert code.at(CALLER).bytes.hex() == '8bc6'
    assert code.at(CALL).bytes.hex() == 'e857450800' and code.at(CALL).operands[0].imm == ENTRY
    assert code.at(REP).bytes.hex() == 'f3a5'
    assert code.at(0x197209).operands[0].imm == 0x19e010
    assert hashlib.sha256(image.read(BUILTIN, 13 * ROW_SIZE)).hexdigest() == BUILTIN_SHA
    assert image.read(REGISTERED, EXTENT + 1) == bytes(EXTENT + 1)
    assert hashlib.sha256(image.read(REGISTERED, EXTENT + 1)).hexdigest() == COLD_BANK_SHA
    assert image.read(LOCALE, 4) == bytes(4)
    assert hashlib.sha256(image.read(LOCALE, 4)).hexdigest() == COLD_LOCALE_SHA


def capture(cpu, code, count, reverse, from_caller, seed):
    stack = STACK - 4 * (seed % 4)
    source = 0 if count is None else PAYLOAD + seed % 4
    gp = [0x8cc419e1 + seed * 0xa3 + i * 0x135 for i in range(8)]
    gp[0], gp[4], gp[6] = (0xc8b3da1f if from_caller else source), stack, source
    pattern = lambda size: bytes((i + seed * 37) % 255 + 1 for i in range(size))
    lower = EXTENT - 4 if reverse else 0
    prior = bytearray(pattern(lower + EXTENT + 8))
    prior[lower + EXTENT] = seed % 2
    banks = {stack - 0x40: pattern(0x40) + struct.pack('<I', RETURN) + pattern(12),
             REGISTERED - lower: bytes(prior)}
    if source:
        raw = bytearray(pattern(lower + EXTENT + 8))
        struct.pack_into('<i', raw, lower, count)
        banks[source - lower] = bytes(raw)
    for address, data in banks.items():
        cpu.write(address, data)
    initial = dict(zip(REGS, gp, strict=True))
    initial['eflags'] = 0xed7 if reverse else 0x202
    cpu.prepare(CALLER if from_caller else ENTRY, stack, initial)
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    registers = cpu.registers()
    stop = RESUME if from_caller else RETURN
    if from_caller:
        registers = step(cpu, registers, code)
        assert registers.rip == CALL and registers.rax == source
        registers = step(cpu, registers, code)
        assert registers.rip == ENTRY and cpu.read(registers.rsp, 4) == struct.pack('<I', stop)
    before = frame(cpu, registers)
    starts = {at: cpu.read(at, len(data)) for at, data in banks.items()}
    sites, stores, iterations = [], [], 0
    while registers.rip != stop:
        pc = registers.rip
        assert ENTRY <= pc < END and iterations < COUNT + 24
        if not sites or sites[-1] != pc:
            sites.append(pc)
        addresses = [(registers.rdi, 4)] if pc == REP else destinations(code.at(pc), registers)
        pending = [(at, width, cpu.read(at, width)) for at, width in addresses]
        registers = step(cpu, registers, code)
        stores.extend([pc, at, old.hex(), cpu.read(at, width).hex()] for at, width, old in pending)
        iterations += 1
    published = count is not None and count > 0
    assert (registers.rax & 0xff) == int(published) and registers.rsp == before['gp'][4] + 4
    if published:
        start = 0 if reverse else lower
        prior[start:start + EXTENT] = raw[start:start + EXTENT]
        struct.pack_into('<I', prior, lower, min(20, count))
        prior[lower + EXTENT] = 1
    assert sum(store[0] == REP for store in stores) == (COUNT if published else 0)
    assert cpu.read(REGISTERED - lower, len(prior)) == prior
    assert not source or cpu.read(source - lower, len(raw)) == raw
    return dict(name=f'{count}_{"reverse" if reverse else "forward"}_{seed}', before=before,
                after=frame(cpu, registers), sites=sites, stores=stores, from_caller=from_caller,
                reverse=reverse, published=published, flag_mask=0xec5 if count is None else 0xed5,
                banks=[[at, data.hex(), cpu.read(at, len(data)).hex()] for at, data in starts.items()])


COMPARE = COMPARE_PREFIX.replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"',
    '#include "campaign/native_campaign_cache_signing_registration_tu15.hpp"').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;',
    'namespace signing = native_campaign_cache_signing_registration_tu15;') + r'''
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
    signing::publish_signing_registration(state);
    if (instructions != fixture.at("sites") || writes != fixture.at("stores"))
        throw std::runtime_error("Signing-table publication instruction or store observations differ");
    check_frame(state.save(), fixture.at("after"), fixture.at("flag_mask"));
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(2)))
            throw std::runtime_error("Signing-table publication retained bank differs");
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
    std::cout << rows.size() << " physical signing registrations and " << stores << " ordered stores match\n";
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    files = (
        HEADER, 'tools/validate_native_campaign_cache_signing_registration_tu15.py',
        'tools/validate_native_campaign_cache_signing_path_tu15.py',
        'tools/validate_native_campaign_cache_header_validation_tu15.py',
        'tools/validate_native_campaign_menu_local_users_tu15.py', 'tools/validate_native_campaign_game_exit_tu15.py',
        'tools/original_audio_cpu.py', 'src/physics/runtime/physics_step_internal.hpp',
        'src/physics/runtime/physics_world_runtime_internal.hpp',
    )
    pins = {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in files}
    image = Xbe(NEW_DEFAULT)
    code = _Code(image, '.text')
    authenticate(image, code)
    counts = (None, -0x80000000, -1, 0, 1, 19, 20, 21, 0x7fffffff)
    cases = [(count, reverse, from_caller) for count in counts for reverse in (False, True)
             for from_caller in (False, True) if not reverse or not from_caller]
    with OriginalAudioCpu(image, scratch / 'original.elf', 0x27f, 0x1f80) as cpu:
        rows = [capture(cpu, code, count, reverse, from_caller, seed)
                for seed, (count, reverse, from_caller) in enumerate(cases)]
    reached = {pc for row in rows for pc in row['sites']}
    assert reached == {op.address for op in code.md.disasm(image.read(ENTRY, END - ENTRY), ENTRY)
                       if op.mnemonic != 'int3'}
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
    report = dict(passed=True, original_sha256=NEW_PIN, original_body=[ENTRY, END], original_body_sha256=BODY_SHA,
                  actual_caller=[CALL, ENTRY, RESUME], actual_caller_frames=sum(row['from_caller'] for row in rows),
                  caller_input_provider_edge=[0x197209, 0x19e010], caller_input_provider_executed=False,
                  physical_returns=len(rows), direction_cases=Counter('reverse' if row['reverse'] else 'forward' for row in rows),
                  published_tables=sum(row['published'] for row in rows), executable_sites=[hex(pc) for pc in sorted(reached)],
                  ordered_stores=sum(len(row['stores']) for row in rows), original_cold_image_rows=[
                      dict(address=BUILTIN, size=13 * ROW_SIZE, section='.rdata', sha256=BUILTIN_SHA),
                      dict(address=REGISTERED, size=EXTENT + 1, section='.data', sha256=COLD_BANK_SHA),
                      dict(address=LOCALE, size=4, section='.data', sha256=COLD_LOCALE_SHA)],
                  source_sha256=pins, address_undefined_sanitizers=args.sanitizers, compilers=compilers, commands=commands,
                  production_binding_qualified=False, original_instructions_patched=False,
                  owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
