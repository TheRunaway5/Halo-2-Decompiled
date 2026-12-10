#!/usr/bin/env python3
"""Compare the paired native x87 damage sampler against unchanged original IA-32."""

import argparse
import ctypes
from dataclasses import dataclass
import json
import os
from pathlib import Path
import signal
import struct
import subprocess

from inspect_multiplayer import Cache
import validate_native_damage_amount_tu15 as amount


attribution, binding, contact = amount.attribution, amount.binding, amount.contact
impact, local = amount.impact, amount.local
HEADER = 'src/gameplay/units/native_tu15_damage_amount_sampler.hpp'
CAIRO = contact.ROOT / 'assets/disc/maps/01b_spacestation.map'
CAIRO_PIN = '5f79832ce3ae8035e547c5c673008802a4971fbf60551755fcc0553482843ae0'
TABLE, TABLE_FILE = 0x8047c5a8, 0xe5505a8
TAGS = {
    'marine': (0xf1690f35, 0x80769f94, 0xc8, '3ffc805e1782293a08480d7e5bdc8f53b1753aedc5204f58aa7183565d1d0897'),
    'bugger': (0xf1aa0f76, 0x8077f5c0, 0x160, '41ccb093948bed6f55b7facec451a79bcb9bc21604553ae9075a9caa75af9395'),
}
REGIONS = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), (0x8048b000, 0x1000),
           (0x80769000, 0x2000), (0x8077f000, 0x1000)]
DENIED_RNG = 0x9213000
RNG_STORE, X87_STORE = 0xdc0e0, 0xdc107
SOURCES = (HEADER, 'tools/validate_native_damage_amount_sampler_tu15.py', *amount.SOURCES)
LIVE_LANES = (
    struct.pack('<QH', 0x8000000000000000, 0x3fff),
    struct.pack('<QH', 0x8000000000000000, 0xc000),
    struct.pack('<QH', 0, 0x8000),
    struct.pack('<QH', 0xc000000000000123, 0x7fff),
    struct.pack('<QH', 0xb000000000000000, 0x3ffd),
)


@dataclass(frozen=True)
class Case:
    name: str
    tag: str = 'marine'
    seed: int = 0xcd110fe5
    bounds: tuple[int, int] | None = None
    control: int = 0x27f
    top: int = 0
    lanes: int = 0
    sticky: int = 0
    mxcsr: int = 0x1f80
    source: bool = False
    denied: bool = False


CASES = (
    Case('authored_cairo_marine', seed=0x4d110fe5),
    Case('authored_cairo_bugger_live_lanes', 'bugger', seed=0xa5d60fe5, control=0x77f,
         top=6, lanes=5, sticky=0x24, source=True),
    Case('fraction_65535_nearest', bounds=(0, 0x3f800000), control=0x37f, top=2, lanes=2),
    Case('fraction_65535_downwards', bounds=(0, 0x3f800000), control=0x77f, top=5, lanes=1),
    Case('fraction_zero_reversed_bounds', seed=0x25d60fe5, bounds=(0x42000000, 0x41000000)),
    Case('fraction_one_denormal', seed=0x7e9b0fe5, bounds=(1, 0x00800000), control=0x7f, mxcsr=0x1fc0),
    Case('masked_signaling_nan', bounds=(0x7fa12345, 0x7fc45678), top=7, lanes=4),
    Case('masked_infinity_invalid', bounds=(0x7f800000, 0xff800000), top=3, lanes=1),
    Case('hardware_denies_rng_write_after_bound_loads', 'bugger', top=4, lanes=3, denied=True),
)


def cairo_tags():
    cache = Cache(CAIRO)
    try:
        assert contact.sha(cache.data) == CAIRO_PIN and cache.magic == 0x71f2c000
        results = {}
        for kind, (datum, address, size, pin) in TAGS.items():
            tag = cache.tags[datum]
            assert (tag['group'], tag['size'], tag['offset'] + cache.magic) == ('jpt!', size, address)
            payload = cache.data[tag['offset']:tag['offset'] + size]
            assert contact.sha(payload) == pin
            assert struct.unpack_from('<3f', payload, 0x1c) == (20.0, 30.0, 35.0)
            index = (datum & 0xffff) * 16
            row = cache.data[TABLE_FILE + index:TABLE_FILE + index + 16]
            assert row == b'!tpj' + impact.words(datum, address, size)
            results[kind] = (datum, address, payload, TABLE + index, row)
        return results
    finally:
        cache.data.close()
        cache.stream.close()


def frame(cpu, registers):
    result = contact.frame(cpu, registers)
    fx = ctypes.create_string_buffer(512)
    cpu.trace(14, 0, ctypes.addressof(fx))
    top = (result['fp'][1] >> 11) & 7
    tags = fx.raw[4]
    count = tags.bit_count()
    assert tags == sum(1 << ((top + n) & 7) for n in range(count))
    result['lanes'] = [fx.raw[32 + n * 16:42 + n * 16].hex() for n in range(count)]
    result['tag_bits'] = tags
    return result


def set_fp(cpu, case):
    fx = ctypes.create_string_buffer(512)
    cpu.trace(14, 0, ctypes.addressof(fx))
    raw = bytearray(fx.raw)
    struct.pack_into('<HHB', raw, 0, case.control, (case.top << 11) | case.sticky,
                     sum(1 << ((case.top + n) & 7) for n in range(case.lanes)))
    for n, lane in enumerate(LIVE_LANES[:case.lanes]):
        raw[32 + n * 16:42 + n * 16] = lane
    struct.pack_into('<I', raw, 24, case.mxcsr)
    fx = ctypes.create_string_buffer(bytes(raw), 512)
    cpu.trace(15, 0, ctypes.addressof(fx))


def prepare(cpu, image, code, stock, authored, profile, case):
    delta = 0 if profile == 'tu15' else amount.DELTA
    if delta:
        sizes, request = amount.declared_disc_caller(cpu, stock)
    else:
        _, sizes, request, _, _ = amount.dispatcher.prepare(cpu, image, code, stock, 0, amount.dispatcher.CASES[0])
    datum, tag, payload, row_address, row = authored[case.tag]
    tag_table_cell = 0x4eb114 if delta else 0x4f0414
    rng_cell = 0x4ee9d8 if delta else 0x4f3cd8
    rng = DENIED_RNG if case.denied else amount.RNG
    image_operands = (0x465030, 0x4650c0) if delta else (0x46a0d0, 0x46a160)
    values = {tag_table_cell: impact.words(TABLE), tag: payload, row_address: row,
              rng_cell: impact.words(rng), rng: impact.words(case.seed),
              **{address: image.read(address, 4) for address in image_operands}}
    for address, raw in values.items():
        cpu.write(address, raw)
        sizes[address] = len(raw)
    cpu.write(request, impact.words(datum))
    if case.bounds:
        cpu.write(tag + 0x20, impact.words(*case.bounds))
    if case.source:
        cpu.write(request + 0x0c, impact.words(impact.UNIT_DATUM))
    registers = impact.run_until(cpu, amount.ENTRY - delta)
    assert registers.rax == request and registers.rcx == tag + 0x10 and registers.rbx == impact.PARENT_DATUM
    assert cpu.read(registers.rsp, 8) == impact.words(0xda11e - delta, registers.rsp + 0x18)
    set_fp(cpu, case)
    return registers, sizes, rng


def capture(cpu, image, code, stock, authored, profile, case):
    delta = 0 if profile == 'tu15' else amount.DELTA
    registers, sizes, rng = prepare(cpu, image, code, stock, authored, profile, case)
    before = frame(cpu, registers)
    assert before['lanes'] == [lane.hex() for lane in LIVE_LANES[:case.lanes]]
    initial = {address: cpu.read(address, size) for address, size in sizes.items()}
    traces = dict(sites=[], writes=[], reads=[])
    sampler = {}
    exits = (amount.SOURCE - delta, amount.ENGINE - delta)
    while registers.rip not in exits:
        pc = registers.rip
        actual = pc + delta
        assert amount.ENTRY <= actual < amount.SOURCE and actual != 0xdc0f1 and len(traces['sites']) < 54
        if actual in (amount.SAMPLE, amount.SCALE):
            sampler['before' if actual == amount.SAMPLE else 'after'] = frame(cpu, registers)
        op = code.at(pc)
        assert cpu.read(pc, op.size) == op.bytes
        traces['sites'].append(pc)
        if actual == X87_STORE:
            destinations = [(registers.rsp + 8, 4)]
        else:
            traces['reads'].extend([pc, at, size, cpu.read(at, size).hex()]
                                   for at, size in attribution.read_operands(op, registers))
            destinations = contact.destinations(op, registers)
        pending = [(at, size, cpu.read(at, size).hex()) for at, size in destinations]
        if case.denied and actual == RNG_STORE:
            cpu.trace(9)
            _, status = os.waitpid(cpu.pid, 0)
            assert os.WIFSTOPPED(status) and os.WSTOPSIG(status) == signal.SIGSEGV
            registers = cpu.registers()
            assert registers.rip == pc and contact.word(cpu, rng) == case.seed
            break
        registers = impact.step(cpu, registers, code)
        traces['writes'].extend([pc, at, old, cpu.read(at, size).hex()] for at, size, old in pending)
    after = frame(cpu, registers)
    assert 'before' in sampler and ('after' in sampler) != case.denied
    if not case.denied:
        assert contact.word(cpu, rng) == (case.seed * 0x19660d + 0x3c6ef35f) & 0xffffffff
        assert registers.rip == (amount.SOURCE if case.source else amount.ENGINE) - delta
        assert after['lanes'] == before['lanes'] and after['tag_bits'] == before['tag_bits']
    return dict(name=case.name, profile=profile, before=before, after=after, sampler=sampler,
                exit=registers.rip + delta, denied_address=rng if case.denied else None,
                authored_payload_used=case.bounds is None, authored_tag=case.tag, **traces,
                banks=[[address, raw.hex(), cpu.read(address, len(raw)).hex()] for address, raw in initial.items()])


X87_ABI = r'''
SourcePhysicsWorldRuntimeAbi load_dense(const json &frame) {
    auto abi = load(frame);
    for (const auto &lane : frame.at("lanes")) {
        const auto bytes = unhex(lane);
        std::memcpy(&abi.x87[abi.x87_depth++], bytes.data(), bytes.size());
    }
    return abi;
}

void check_dense(const SourcePhysicsWorldRuntimeAbi &abi, const json &frame) {
    check_frame(abi, frame, 0xed5u);
    auto lanes = json::array();
    unsigned tags = 0;
    for (unsigned i = 0; i < abi.x87_depth; ++i) {
        lanes.push_back(hex(std::as_bytes(std::span(&abi.x87[i], 1)).first(10)));
        tags |= 1u << (((abi.x87_status >> 11u) + i) & 7u);
    }
    if (lanes != frame.at("lanes") || tags != frame.at("tag_bits"))
        throw std::runtime_error("Damage sampler x87 register file differs");
}
'''


def native_driver(source):
    owner = binding.owner(source)[0]
    assert owner.count(binding.SAMPLING) == 1
    stage = binding.SAMPLING.split('#if 0', 1)[0]
    assert stage.startswith('Ldb177:\n')
    driver = (amount.driver_source(source)
              .replace('class Memory final', 'struct DeniedRngStore {};\nclass Memory final')
              .replace('    std::uint32_t pc{};', '    std::uint32_t pc{}, denied_address{};')
              .replace('        const auto base = locate(address, bytes.size());\n        std::ranges::copy(bytes,',
                       '        if (address == denied_address) throw DeniedRngStore{};\n'
                       '        const auto base = locate(address, bytes.size());\n        std::ranges::copy(bytes,')
              .replace('Ldb177:\n    sample(s);', 'Ldb177:\n    sample(s, true);\n' +
                       stage.removeprefix('Ldb177:\n') + '    sample(s, false);')
              .replace('void verify_trace(', X87_ABI + '\nvoid verify_trace(')
              .replace('    const auto abi = load(row.at("before"));', '    const auto abi = load_dense(row.at("before"));')
              .replace('    Memory memory;', '    Memory memory;\n    if (!row.at("denied_address").is_null())\n'
                       '        memory.denied_address = row.at("denied_address");'))
    start = driver.index('    bool used_sampler = false;')
    end = driver.index('    verify_trace(sites, expected_sites,', start)
    driver = driver[:start] + r'''
    bool started = false, rejoined = false;
    const auto sampler = [&](auto &input, bool entering) {
        if (entering) {
            started = true;
            check_dense(input.save(), row.at("sampler").at("before"));
        } else {
            rejoined = true;
            check_dense(input.save(), row.at("sampler").at("after"));
        }
    };
    std::uint32_t result;
    try {
        result = run_amount(state, sampler);
    } catch (const DeniedRngStore &) {
        result = 0xdc0e0u;
        const auto expected_pc = update && selected ? result : result - 0xf50u;
        if (memory.pc != expected_pc) throw std::runtime_error("RNG write stopped at a different instruction");
    }
    if (result != row.at("exit") || !started || rejoined == (memory.denied_address != 0))
        throw std::runtime_error("Damage sampler continuation differs");
    check_dense(state.save(), row.at("after"));
''' + driver[end:]
    assert 'if (address == denied_address)' in driver and stage.splitlines()[-1] in driver
    return driver.replace('physical damage amount cases', 'physical native damage sampler cases')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = SOURCES + ('src/physics/runtime/native_tu15_raw_x87_scope.hpp', 'tools/inspect_multiplayer.py')
    if args.production:
        sources += (impact.SPECIALIZER, 'tools/native_frame_misc_replacements.py')
    pins = {name: contact.sha((contact.ROOT / name).read_bytes()) for name in sources}
    checked = (contact.ROOT / binding.UNIT).read_text()
    candidate = binding.install(checked)
    assert (checked == candidate) == args.production
    assert binding.strip(candidate) == binding.strip(checked) and binding.install(candidate) == candidate
    baseline = contact.sha(amount.canonical(candidate).encode())
    assert baseline in amount.QUALIFIED_BASELINES and amount.canonical(candidate) == amount.canonical(checked)
    authored, stock = cairo_tags(), local.stock_damage_reference()
    cases = []
    for profile, image in attribution.authenticate().items():
        code = contact._Code(image, '.text')
        delta = 0 if profile == 'tu15' else amount.DELTA
        amount.authenticate(image, code, profile)
        for pc, opcode in ((0xdc0e2, 'c1e810'), (0xdc0e5, '85c0'), (0xdc0ef, '7d06'),
                           (0xdc0ff, 'd8e1'), (0xdc101, 'deca'), (0xdc105, 'd8c1')):
            assert code.at(pc - delta).bytes.hex() == opcode
        with contact.OriginalAudioCpu(image, scratch / f'original-{profile}.elf', 0x27f, 0x1f80, REGIONS,
                                      read_only_declared_regions=[(DENIED_RNG, 0x1000)]) as cpu:
            cases.extend(capture(cpu, image, code, stock, authored, profile, case) for case in CASES)
    fixture = scratch / 'damage-sampler.json'
    fixture.write_text(json.dumps(cases))
    compared, production = amount.selected_source(candidate, scratch) if args.production else (candidate, None)
    driver = scratch / 'compare-damage-sampler.cpp'
    driver.write_text(native_driver(compared))
    compilers, commands = {}, []
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-Iinclude', '-Isrc', str(driver), '-o', str(binary)]
        subprocess.run(command, cwd=contact.ROOT, check=True)
        compilers[compiler] = subprocess.check_output([binary, fixture], text=True).strip()
        commands.append(command)
        print(compilers[compiler], flush=True)
    assert all(contact.sha((contact.ROOT / name).read_bytes()) == pin for name, pin in pins.items())
    report = dict(passed=True, original_cairo_sha256=CAIRO_PIN, cairo_tags=TAGS, reference_cpu='hardware Linux IA-32',
                  pins=pins, compilers=compilers, commands=commands, production=production,
                  candidate_sha256=contact.sha(candidate.encode()), canonical_baseline_sha256=baseline,
                  original_range_pins=amount.PIN, retained_large_artifacts=[], scratch=str(scratch),
                  rows=[{key: value for key, value in row.items() if key != 'banks'} for row in cases])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
