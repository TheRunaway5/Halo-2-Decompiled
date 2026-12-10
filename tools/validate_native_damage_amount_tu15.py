#!/usr/bin/env python3
"""Compare paired damage amount entry and scale with unchanged physical i386."""

import argparse
import ctypes
from dataclasses import dataclass
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

from fix_damage_delivery_observation_tu15 import QUALIFIED_BASELINES, canonical
from generate_physics_live_support_tu15 import complete_body
import native_damage_amount_replacements as binding
import validate_native_damage_attribution_tu15 as attribution
import validate_native_melee_local_damage_tu15 as local
import validate_native_object_damage_entry_tu15 as dispatcher


contact, impact, action = local.contact, local.impact, local.action
ENTRY, SAMPLE, SCALE, SOURCE, ENGINE = (0xdc0b0, 0xdc0c7, 0xdc113, 0xdc145, 0xdc1e7)
DELTA = 0xf50
TAG, RNG = contact.DYNAMIC + 0x28000, contact.DYNAMIC + 0x2e000
SOURCES = (binding.HEADER, binding.UNIT, 'tools/native_damage_amount_replacements.py',
           'tools/validate_native_damage_amount_tu15.py', 'tools/fix_damage_delivery_observation_tu15.py',
           'tools/validate_native_damage_attribution_tu15.py', 'tools/validate_native_object_damage_entry_tu15.py',
           *local.SOURCE_PINS)
PIN = {
    'disc': ('66b40562ca68c63e10d7473e2b2708f7708ae26b698f73895f362a6c63bf07a8',
             '6c09f15159d0ba4b414d3a030575e35f2946e9972a9c7cba2610a39eb31b9422',
             '7cec9d668457abd36719f1ce1b406212415db3decded11fdf399c93052424f46'),
    'tu15': ('66b40562ca68c63e10d7473e2b2708f7708ae26b698f73895f362a6c63bf07a8',
             '9aac840e2d2daad8aaf39a12d217a8d00bb5df9a8c2ec1b20124c43903020d6f',
             '33864db5b8716fed0b3a4bb44efea9158023e206830af310a9819571c50d0fcd'),
}


@dataclass(frozen=True)
class Case:
    name: str
    bounds: tuple[int, int] | None = None
    fraction: int | None = None
    scale: int | None = None
    source: bool = False
    sample: bool = False
    mxcsr: int = 0x1f80
    control_word: int = 0x27f
    minimum: int | None = None


CASES = (
    Case('stock_fixed_strike_amount'),
    Case('fixed_with_attacker_lookup', fraction=0x3f000000, scale=0x3fc00000, source=True),
    Case('equal_signed_zero', (0x80000000, 0), fraction=0x3f800000, minimum=0x80000000),
    Case('equal_denormal_daz_round_down', (1, 1), fraction=0x3eaaaaab, mxcsr=0x3fc0),
    Case('weighted_fixed_sse_round_up', fraction=0x3eaaaaab, scale=0x3e800001, mxcsr=0x5f80),
    Case('genuine_sample_and_shared_scale', (0x41200000, 0x42480000), fraction=0x3f000000, sample=True),
    Case('sample_reversed_bounds_then_attacker', (0x42480000, 0x41200000), source=True, sample=True,
         control_word=0xa7f),
    Case('unordered_sample_and_nan_operand_order', (0x7fc12345, 0x7fc78765), fraction=0x3f800000,
         minimum=0x7fc56789, sample=True),
)


def declared_disc_caller(cpu, stock):
    stack = action.STACK - 0x280
    request, tag_table = contact.DYNAMIC + 0x2a000, impact.TAGS
    data = bytearray(0x88)
    struct.pack_into('<5I', data, 0, stock.datum, 1, local.NONE, local.NONE, 0xffff)
    struct.pack_into('<2f', data, 0x54, 127.0 / 255.0, 1.0)
    struct.pack_into('<f', data, 0x5c, 1.0)
    values = {request: bytes(data), TAG: stock.damage, 0x4eb114: impact.words(tag_table),
              tag_table + (stock.datum & 0xffff) * 16 + 8: impact.words(TAG),
              stack - 0x200: bytes(0x200) + impact.words(0x3000000, request, impact.PARENT_DATUM,
                                                        local.NONE, local.NONE, local.NONE, 0)}
    for address, raw in values.items():
        cpu.write(address, raw)
    cpu.prepare(0xd9180, stack, {})
    return {address: len(raw) for address, raw in values.items()}, request


def prepare(cpu, image, code, stock, profile, seed, case):
    delta = 0 if profile == 'tu15' else DELTA
    if delta:
        sizes, request = declared_disc_caller(cpu, stock)
    else:
        _, sizes, request, _, _ = dispatcher.prepare(cpu, image, code, stock, seed, dispatcher.CASES[0])
    registers = impact.run_until(cpu, ENTRY - delta)
    resume, output = struct.unpack('<2I', cpu.read(registers.rsp, 8))
    assert resume == 0xda11e - delta and output == registers.rsp + 0x18
    assert registers.rax == request and registers.rcx == TAG + 0x10 and registers.rbx == impact.PARENT_DATUM
    assert cpu.read(output, 1) == bytes(1)
    if case.bounds:
        cpu.write(TAG + 0x20, impact.words(*case.bounds))
    if case.minimum is not None:
        cpu.write(TAG + 0x1c, impact.words(case.minimum))
    if case.fraction is not None:
        cpu.write(request + 0x54, impact.words(case.fraction))
    if case.scale is not None:
        cpu.write(request + 0x5c, impact.words(case.scale))
    if case.source:
        cpu.write(request + 0xc, impact.words(impact.UNIT_DATUM))

    rng_cell = 0x4ee9d8 if delta else 0x4f3cd8
    static = (0x465030, 0x465028, 0x4650c0) if delta else (0x46a0d0, 0x46a0c8, 0x46a160)
    seed_word = (0x18af01c5 + seed * 0x87a3) & 0xffffffff
    values = {rng_cell: impact.words(RNG), RNG: impact.words(seed_word),
              **{address: image.read(address, 4) for address in static}}
    for address, raw in values.items():
        cpu.write(address, raw)
        sizes[address] = len(raw)
    fp = ctypes.create_string_buffer(512)
    cpu.trace(14, 0, ctypes.addressof(fp))
    context = bytearray(fp.raw)
    struct.pack_into('<H', context, 0, case.control_word)
    struct.pack_into('<I', context, 24, case.mxcsr)
    fp = ctypes.create_string_buffer(bytes(context), 512)
    cpu.trace(15, 0, ctypes.addressof(fp))
    return registers, sizes, seed_word


def capture(cpu, image, code, stock, profile, seed, case):
    delta = 0 if profile == 'tu15' else DELTA
    registers, sizes, seed_word = prepare(cpu, image, code, stock, profile, seed, case)
    before = contact.frame(cpu, registers)
    banks = {address: cpu.read(address, size) for address, size in sizes.items()}
    traces = dict(sites=[], writes=[], reads=[])
    sampler = None
    exits = (SOURCE - delta, ENGINE - delta)
    while registers.rip not in exits:
        pc = registers.rip
        if pc == SAMPLE - delta:
            edge_banks = {address: cpu.read(address, size) for address, size in sizes.items()}
            sampler = dict(before=contact.frame(cpu, registers))
            registers = impact.run_until(cpu, SCALE - delta)
            sampler['after'] = contact.frame(cpu, registers)
            sampler['banks'] = [[address, raw.hex()] for address, size in sizes.items()
                                if (raw := cpu.read(address, size)) != edge_banks[address]]
            assert contact.word(cpu, RNG) == (seed_word * 0x19660d + 0x3c6ef35f) & 0xffffffff
            continue
        assert ENTRY <= pc + delta < SAMPLE or SCALE <= pc + delta < SOURCE, (case.name, hex(pc))
        assert len(traces['sites']) < 30
        op = code.at(pc)
        traces['sites'].append(pc)
        traces['reads'].extend([pc, address, size, cpu.read(address, size).hex()]
                               for address, size in attribution.read_operands(op, registers))
        pending = [(address, size, cpu.read(address, size).hex()) for address, size in contact.destinations(op, registers)]
        registers = impact.step(cpu, registers, code)
        traces['writes'].extend([pc, address, old, cpu.read(address, size).hex()] for address, size, old in pending)
    assert (sampler is not None) == case.sample
    assert registers.rip == (SOURCE if case.source else ENGINE) - delta
    if not case.sample:
        assert contact.word(cpu, RNG) == seed_word
    return dict(name=case.name, profile=profile, before=before, after=contact.frame(cpu, registers),
                exit=registers.rip + delta, amount=cpu.read(registers.rsp + 8, 4).hex(), sampler=sampler, **traces,
                banks=[[address, value.hex(), cpu.read(address, len(value)).hex()] for address, value in banks.items()])


COMPARE = attribution.COMPARE.split('@OBSERVATIONS@', 1)[0].replace(
    attribution.binding.HEADER.removeprefix('src/'), binding.HEADER.removeprefix('src/')) + r'''
@OBSERVATIONS@
@ARITHMETIC@

template<class Sampler>
std::uint32_t run_amount(ObservedDamageState &s, Sampler sample) {
@ENTRY@
Ldb177:
    sample(s);
@SCALE@
    return 0xdc145u;
Ldb297:
    return 0xdc1e7u;
}

void verify_trace(const json &actual, const json &expected, const char *label) {
    if (actual == expected) return;
    std::size_t index = 0;
    while (index < actual.size() && index < expected.size() && actual[index] == expected[index]) ++index;
    throw std::runtime_error(std::string(label) + " differs at " + std::to_string(index) +
        " expected " + (index < expected.size() ? expected[index].dump() : "end") +
        " actual " + (index < actual.size() ? actual[index].dump() : "end"));
}

void compare(const json &row, bool selected) {
    Memory memory;
    for (const auto &bank : row.at("banks")) memory.banks.emplace(bank.at(0), unhex(bank.at(1)));
    const bool update = row.at("profile") == "tu15";
    const auto image = update ? SourcePhysicsContactImage::TitleUpdate15 : SourcePhysicsContactImage::MapPack11;
    const auto delta = update && !selected ? 0xf50u : 0u;
    auto stores = json::array(), sites = json::array();
    auto expected_sites = row.at("sites"), expected_writes = row.at("writes"), expected_reads = row.at("reads");
    for (auto &site : expected_sites) site = site.get<std::uint32_t>() - delta;
    for (auto &store : expected_writes) store[0] = store[0].get<std::uint32_t>() - delta;
    for (auto &read : expected_reads) {
        read[0] = read[0].get<std::uint32_t>() - delta;
        memory.observed_reads.push_back(read[0]);
    }
    SourcePhysicsContactRecordObserver observe = [&](const auto &store) {
        stores.push_back(json::array({store.instruction, store.address, hex(store.before), hex(store.written)}));
    };
    SourcePhysicsContactRuntimeServices services;
    services.instruction = [&](auto pc) { memory.pc = pc; sites.push_back(pc); };
    const auto abi = load(row.at("before"));
    FpScope fp(*abi.floating_point);
    ObservedDamageState state{memory, observe, services, image};
    state.selected_observation_pcs = selected;
    state.load(abi);
    bool used_sampler = false;
    const auto sampler = [&](auto &value) {
        const auto &expected = row.at("sampler");
        if (used_sampler || expected.is_null()) throw std::runtime_error("Unexpected sampled-bounds branch");
        used_sampler = true;
        check_frame(value.save(), expected.at("before"), 0xed5u);
        // The focused entry/scale comparison uses state measured from the
        // unchanged physical sampler at its rejoin boundary.
        for (const auto &bank : expected.at("banks")) memory.banks.at(bank.at(0)) = unhex(bank.at(1));
        value.load(load(expected.at("after")));
    };
    if (run_amount(state, sampler) != row.at("exit") || used_sampler == row.at("sampler").is_null())
        throw std::runtime_error("Damage amount continuation differs");
    check_frame(state.save(), row.at("after"), 0xed5u);
    verify_trace(sites, expected_sites, "damage amount instructions");
    verify_trace(stores, expected_writes, "damage amount stores");
    verify_trace(memory.reads, expected_reads, "damage amount reads");
    for (const auto &bank : row.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(2))) throw std::runtime_error("Damage amount memory differs");
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream stream(argv[1]);
    const auto rows = json::parse(stream);
    std::size_t writes = 0, reads = 0;
    for (const auto &row : rows) try {
        compare(row, false);
        compare(row, true);
        writes += row.at("writes").size();
        reads += row.at("reads").size();
    } catch (const std::exception &error) {
        std::cerr << row.at("profile") << '/' << row.at("name") << ": " << error.what() << '\n';
        return 1;
    }
    std::cout << rows.size() << " physical damage amount cases, " << writes << " writes and " << reads <<
              " reads match in both observer modes\n";
}
'''


def authenticate(image, code, profile):
    shift = 0 if profile == 'tu15' else DELTA
    for (start, end), pin in zip(((ENTRY, SAMPLE), (SAMPLE, SCALE), (SCALE, SOURCE)), PIN[profile], strict=True):
        assert contact.sha(image.read(start - shift, end - start)) == pin
    assert code.at(0xda119 - shift).operands[0].imm == ENTRY - shift
    for site, target in ((0xdc0c3, SAMPLE), (0xdc0c5, SCALE), (0xdc13f, ENGINE)):
        assert code.at(site - shift).operands[0].imm == target - shift
    complete = complete_body(code, ENTRY - shift)
    for pc in complete.code:
        operation = code.at(pc)
        if pc + shift >= SOURCE and operation.mnemonic.startswith('j') and operation.operands[0].type == 2:
            assert not ENTRY <= operation.operands[0].imm + shift < SOURCE


def selected_source(candidate, scratch, specializer=None):
    output = scratch / Path(binding.UNIT).name
    command = [sys.executable, impact.SPECIALIZER]
    if specializer is not None:
        bootstrap = ('import sys; from pathlib import Path; copy=sys.argv.pop(1); real=sys.argv.pop(1); '
                     'sys.path.insert(0,str(Path(real).parent)); '
                     'exec(compile(Path(copy).read_bytes(),real,"exec"),{"__name__":"__main__","__file__":real})')
        command = [sys.executable, '-B', '-c', bootstrap, str(specializer), impact.SPECIALIZER]
    command.extend(('--source', binding.UNIT, '--output', str(output)))
    subprocess.run(command, cwd=contact.ROOT, check=True, stdout=subprocess.DEVNULL)
    source = output.read_text()
    receipt = json.loads(output.with_suffix('.operands.json').read_text())
    assert receipt['canonical_sha256'] == contact.sha(candidate.encode())
    assert receipt['specialized_sha256'] == contact.sha(source.encode())
    assert source.count(binding.INCLUDE) == 1 and source.count('case 0xdb160u:run_db160(s);break;') == 1
    owner = binding.owner(source)[0]
    sampler = (owner.split(binding.SAMPLING, 1)[1].split(binding.REFERENCE_END, 1)[0]
               if binding.SAMPLING in owner else owner[owner.index(binding.SAMPLER_START):owner.index(binding.SCALE)])
    tail = owner.split(binding.SCALE, 1)[1].split(binding.REFERENCE_END, 1)[1]
    prior_attribution = attribution.binding.owner(source)[0]
    return source, dict(specialized_sha256=receipt['specialized_sha256'],
                        selected_sampler_sha256=contact.sha(sampler.encode()),
                        selected_continuation_sha256=contact.sha(tail.encode()),
                        selected_attribution_sha256=contact.sha(prior_attribution.encode()), command=command)


def driver_source(source):
    observed = source.split(attribution.OBSERVER[0], 1)[1].split(attribution.OBSERVER[1], 1)[0]
    arithmetic = source.split('// Preserve original operand order,', 1)[1].split('std::uint32_t selected(', 1)[0]
    arithmetic = arithmetic[arithmetic.index('__m128 damage_addss('):]
    owner = binding.owner(source)[0]
    assert owner.count(binding.ENTRY) == owner.count(binding.SCALE) == 1
    return (COMPARE.replace('@OBSERVATIONS@', observed).replace('@ARITHMETIC@', arithmetic)
            .replace('@ENTRY@', binding.ENTRY.split('#if 0', 1)[0])
            .replace('@SCALE@', binding.SCALE.split('#if 0', 1)[0]))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = SOURCES + ((impact.SPECIALIZER, 'tools/native_frame_misc_replacements.py') if args.production else ())
    pins = {name: contact.sha((contact.ROOT / name).read_bytes()) for name in sources}
    checked = (contact.ROOT / binding.UNIT).read_text()
    candidate = binding.install(checked)
    assert (checked == candidate) == args.production
    baseline = binding.strip(candidate)
    assert binding.install(baseline) == candidate
    baseline_pin = contact.sha(canonical(baseline).encode())
    images, cases = attribution.authenticate(), []
    stock = local.stock_damage_reference()
    for profile, image in images.items():
        code = contact._Code(image, '.text')
        authenticate(image, code, profile)
        with contact.OriginalAudioCpu(image, scratch / f'original-{profile}.elf', 0x27f, 0x1f80,
                                      [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000)]) as cpu:
            cases.extend(capture(cpu, image, code, stock, profile, seed, case) for seed, case in enumerate(CASES))
    fixture = scratch / 'damage-amount.json'
    fixture.write_text(json.dumps(cases))
    compared, production = selected_source(candidate, scratch) if args.production else (candidate, None)
    driver = scratch / 'compare-damage-amount.cpp'
    driver.write_text(driver_source(compared))
    compilers, commands = {}, []
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-Iinclude', '-Isrc', str(driver), '-o', str(binary)]
        subprocess.run(command, cwd=contact.ROOT, check=True)
        compilers[compiler] = subprocess.check_output([binary, fixture], text=True).strip()
        commands.append(command)
        print(compilers[compiler], flush=True)
    assert baseline_pin in QUALIFIED_BASELINES and contact.sha(canonical(candidate).encode()) == baseline_pin
    assert all(contact.sha((contact.ROOT / name).read_bytes()) == pin for name, pin in pins.items())
    _, _, sampler, _, tail = binding.amount_parts(binding.owner(baseline)[0])
    report = dict(passed=True, source_pins=pins, compilers=compilers, commands=commands, production=production,
                  image_sha256={name: values[1] for name, values in attribution.PROFILE.items()},
                  original_range_pins=PIN, previous_canonical_baseline_sha256=baseline_pin,
                  native_candidate_sha256=contact.sha(candidate.encode()), reference_cpu='hardware Linux IA-32',
                  retained_sampler_sha256=contact.sha(sampler.encode()), retained_tail_sha256=contact.sha(tail.encode()),
                  scratch=str(scratch), retained_large_artifacts=[],
                  rows=[{key: value for key, value in row.items() if key != 'banks'} for row in cases])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
