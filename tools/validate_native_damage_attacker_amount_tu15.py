#!/usr/bin/env python3
"""Compare the paired attacker modifier and its real provider bodies on IA-32."""

import argparse
from dataclasses import dataclass
import json
import os
from pathlib import Path
import re
import struct
import subprocess

import validate_native_damage_amount_tu15 as amount


binding, attribution = amount.binding, amount.attribution
contact, local, impact = amount.contact, amount.local, amount.impact
PREFIX = 0xdc145
LOOKUP, ACTOR = 0xbcdf0, 0x1d06f0
LOOKUP_RETURN, ACTOR_RETURN = 0xdc14d, 0xdc18d
END = 0xdc1e7
RANGES = (
    (PREFIX, END, 0xf50, '8ed451e89046412da8601efd95e4f1615b5908c59447428c8ea61806470b7617',
     '5161a01581b3915a14176742ef9aa3b4f45ba8e60a4d1bb170ec8198899a6601'),
    (LOOKUP, 0xbce4b, 0x1140, '20cdd1cf45292ef1abaf4b95ed4b0d8d3e7280b244242ac890bbbfe0c93c72ae',
     'dc05250f949e327711a43c5ceb1588e14451b4ade6b8c87a582575e7d1447b05'),
    (ACTOR, 0x1d0746, 0x48c0, 'ca026823a727d71844cc9f6974f5edc8d9f6148eac3cb38e18babc2936eb3fa5',
     '4d07f9e1df584b47fd662c32f4e433c74fa2713272eac43e5212991b0cbb6c04'),
)
SOURCE = impact.UNIT_DATUM
VICTIM = impact.PARENT_DATUM
CONTROLLER = 0xc4210020
ACTOR_DATUM = 0x93470001
OBJECT_POOL, ROWS = contact.DYNAMIC + 0x2b000, contact.DYNAMIC + 0x2b100
SOURCE_UNIT, REDIRECT, TARGET_UNIT = (contact.DYNAMIC + k for k in (0x2b800, 0x2bc00, 0x2c000))
OPTIONS, ACTOR_POOL, ACTOR_ROWS = (contact.DYNAMIC + k for k in (0x2c800, 0x2d000, 0x2e000))
ACTOR_SCALE = ACTOR_ROWS + 0x888 + 0x7c0
SOURCES = (binding.ATTACKER_HEADER, 'tools/validate_native_damage_attacker_amount_tu15.py', *amount.SOURCES)


@dataclass(frozen=True)
class Case:
    name: str
    salt_matches: bool = True
    source_type: int = 0
    source_admitted: bool = True
    controller: bool = False
    actor: bool = False
    event_bit: bool = False
    actor_scale: int = 0x3fc00000
    actor_store: bool = False
    campaign: bool = False
    target_type: int = 0
    target_high_bit: bool = True
    controlling_team: int = 3
    suppress: bool = False
    in_range: bool = True


CASES = (
    Case('real_melee_request_and_unit_lookup'),
    Case('stale_source_salt', salt_matches=False, source_admitted=False),
    Case('source_type_outside_mask', source_type=2, source_admitted=False),
    Case('source_index_outside_count', in_range=False, source_admitted=False),
    Case('actor_pool_read_even_when_event_bit_clear', actor=True),
    Case('positive_actor_scale', actor=True, event_bit=True, actor_store=True),
    Case('zero_actor_scale', actor=True, event_bit=True, actor_scale=0),
    Case('negative_actor_scale', actor=True, event_bit=True, actor_scale=0xbf800000),
    Case('unordered_actor_scale', actor=True, event_bit=True, actor_scale=0x7fc12345),
    Case('controller_actor_scale', controller=True, actor=True, event_bit=True, actor_store=True),
    Case('campaign_zeroes_after_scaling', actor=True, event_bit=True, actor_store=True, campaign=True, suppress=True),
    Case('campaign_team_one_keeps_scaled_damage', controller=True, actor=True, event_bit=True, actor_store=True,
         campaign=True, target_type=1, controlling_team=1),
    Case('campaign_nonunit_victim', campaign=True, target_type=2),
    Case('campaign_victim_high_bit_clear', campaign=True, target_high_bit=False),
    Case('campaign_type_shift_wraps', campaign=True, target_type=33, suppress=True),
    Case('controller_team_overrides_source_team', controller=True, campaign=True, controlling_team=7, suppress=True),
)


def prepare(cpu, image, code, stock, profile, seed, case):
    delta = 0 if profile == 'tu15' else amount.DELTA
    if delta:
        sizes, request = amount.declared_disc_caller(cpu, stock)
        cpu.write(request + 0xc, impact.words(SOURCE))
    else:
        melee = next(row for row in local.CASES if row.no_model_damage)
        sizes, _, _, _ = local.prepare(cpu, image, code, stock, seed, melee)
        # The untouched D2180 attribution call copies this object's cached
        # source datum into +0C of the real melee request.
        cpu.write(impact.UNIT + 0xc8, impact.words(SOURCE))
        frame = impact.run_until(cpu, 0xda0d0)
        request = contact.word(cpu, frame.rsp + 4)
    registers = impact.run_until(cpu, amount.ENTRY - delta)
    assert registers.rax == request and registers.rbx == VICTIM
    assert cpu.read(registers.rsp, 8) == impact.words(0xda11e - delta, registers.rsp + 0x18)
    assert contact.word(cpu, request + 0xc) == SOURCE
    if case.event_bit:
        cpu.write(request + 4, impact.words(contact.word(cpu, request + 4) | 8))
    slot_rows = bytearray(0x40 * 12)

    def header(datum, physical, kind, salt_matches=True):
        index = (datum & 0xffff) * 12
        struct.pack_into('<H', slot_rows, index, (datum >> 16) ^ (not salt_matches))
        slot_rows[index + 3] = kind
        struct.pack_into('<I', slot_rows, index + 8, physical)

    header(SOURCE, SOURCE_UNIT, case.source_type, case.salt_matches)
    header(CONTROLLER, REDIRECT, 1)
    header(VICTIM, TARGET_UNIT, case.target_type)
    pool = bytearray(0x48)
    struct.pack_into('<I', pool, 0x24, 12)
    struct.pack_into('<I', pool, 0x38, 0x40 if case.in_range else SOURCE & 0xffff)
    struct.pack_into('<I', pool, 0x44, ROWS)

    def unit(controller, actor, team):
        body = bytearray(0x250)
        struct.pack_into('<I', body, 0x24c, CONTROLLER if controller else local.NONE)
        struct.pack_into('<I', body, 0x12c, ACTOR_DATUM if actor else local.NONE)
        struct.pack_into('<H', body, 0x138, team)
        return body

    target = bytearray(0x138)
    target[0xaa] = case.target_type
    struct.pack_into('<I', target, 0x134, 0x80000000 if case.target_high_bit else 0)
    options = 0x4edf18 if delta else 0x4f3218
    objects = 0x4e78d0 if delta else 0x4ecbd0
    actors = 0x4fcdc8 if delta else 0x5020c8
    zero = 0x465048 if delta else 0x46a0e8
    one = 0x465030 if delta else 0x46a0d0
    values = {
        objects: impact.words(OBJECT_POOL), OBJECT_POOL: pool, ROWS: slot_rows,
        SOURCE_UNIT: unit(case.controller, case.actor and not case.controller, 1 if case.controller else case.controlling_team),
        REDIRECT: unit(False, case.actor and case.controller, case.controlling_team), TARGET_UNIT: target,
        options: impact.words(OPTIONS), OPTIONS: impact.words(0, 0, int(case.campaign)),
        actors: impact.words(ACTOR_POOL), ACTOR_POOL + 0x44: impact.words(ACTOR_ROWS),
        ACTOR_SCALE: impact.words(case.actor_scale), zero: image.read(zero, 4), one: image.read(one, 4),
    }
    for address, raw in values.items():
        cpu.write(address, raw)
        sizes[address] = len(raw)
    registers = impact.run_until(cpu, PREFIX - delta)
    assert registers.rax == SOURCE and registers.rsi == request
    return registers, sizes, request


def capture(cpu, image, code, stock, profile, seed, case):
    delta = 0 if profile == 'tu15' else amount.DELTA
    lookup = LOOKUP if not delta else LOOKUP - 0x1140
    actor = ACTOR if not delta else ACTOR - 0x48c0
    ranges = [(start - (shift if delta else 0), end - (shift if delta else 0))
              for start, end, shift, *_ in RANGES]
    registers, sizes, request = prepare(cpu, image, code, stock, profile, seed, case)
    before = contact.frame(cpu, registers)
    initial = {address: cpu.read(address, size) for address, size in sizes.items()}
    amount_slot = registers.rsp + 8
    initial_amount = contact.word(cpu, amount_slot)
    entries, sites, reads, stores = [], [], [], []
    while registers.rip != END - delta:
        pc = registers.rip
        assert any(start <= pc < end for start, end in ranges) and len(sites) < 122
        if pc in (lookup, actor):
            entries.append((pc, contact.frame(cpu, registers)))
            if pc == lookup:
                assert registers.rax == SOURCE
                assert cpu.read(registers.rsp, 8) == impact.words(LOOKUP_RETURN - delta, 3)
            else:
                assert registers.rcx == ACTOR_DATUM and registers.rdx == amount_slot
                assert cpu.read(registers.rsp, 8) == impact.words(ACTOR_RETURN - delta, request)
        op = code.at(pc)
        sites.append(pc)
        reads.extend([pc, address, size, cpu.read(address, size).hex()]
                     for address, size in attribution.read_operands(op, registers))
        pending = [(address, size, cpu.read(address, size).hex())
                   for address, size in contact.destinations(op, registers)]
        registers = impact.step(cpu, registers, code)
        stores.extend([pc, address, old, cpu.read(address, size).hex()] for address, size, old in pending)
        if registers.rip == LOOKUP_RETURN - delta:
            assert registers.rax == (SOURCE_UNIT if case.source_admitted else 0)
    assert [entry for entry, _ in entries] == ([lookup, actor] if case.actor else [lookup])
    amount_writes = [row[0] for row in stores if row[1] == amount_slot]
    expected = ([0x1d073d - (0x48c0 if delta else 0)] if case.actor_store else [])
    expected += ([0xdc1dc - delta] if case.suppress else [])
    assert amount_writes == expected, (case.name, amount_writes, expected)
    final_amount = contact.word(cpu, amount_slot)
    if case.suppress:
        assert final_amount == 0
    elif not case.actor_store:
        assert final_amount == initial_amount
    else:
        unpack_float = lambda word: struct.unpack('<f', impact.words(word))[0]
        scaled = unpack_float(initial_amount) * unpack_float(case.actor_scale)
        assert final_amount == struct.unpack('<I', struct.pack('<f', scaled))[0]
    if case.name == 'unordered_actor_scale':
        assert contact.frame(cpu, registers)['fp'][2] & 1
    return dict(name=case.name, profile=profile, before=before, after=contact.frame(cpu, registers),
                initial_amount=initial_amount, final_amount=final_amount, entries=entries,
                sites=sites, reads=reads, stores=stores,
                banks=[[address, raw.hex(), cpu.read(address, len(raw)).hex()] for address, raw in initial.items()])


COMPARE = attribution.COMPARE.split('@OBSERVATIONS@', 1)[0].replace(
    attribution.binding.HEADER.removeprefix('src/'), binding.ATTACKER_HEADER.removeprefix('src/')) + r'''
using namespace physics_world_runtime_detail;
@OBSERVATIONS@
@PROVIDERS@

void run_amount(ObservedDamageState &s) {
@ATTACKER@
}

std::uint32_t canonical_site(std::uint32_t actual) {
    if (actual >= 0x1d06f0u && actual < 0x1d0746u) return actual - 0x48c0u;
    if (actual >= 0xbcdf0u && actual < 0xbce4bu) return actual - 0x1140u;
    return actual - 0xf50u;
}

void verify_trace(const json &actual, const json &expected, const char *what) {
    if (actual == expected) return;
    std::size_t at = 0;
    while (at < actual.size() && at < expected.size() && actual[at] == expected[at]) ++at;
    throw std::runtime_error(std::string(what) + " differs at " + std::to_string(at) +
        " expected " + (at < expected.size() ? expected[at].dump() : "end") +
        " actual " + (at < actual.size() ? actual[at].dump() : "end"));
}

void compare(const json &row, bool selected) {
    Memory memory;
    for (const auto &bank : row.at("banks")) memory.banks.emplace(bank[0], unhex(bank[1]));
    const bool update = row.at("profile") == "tu15";
    auto sites = json::array(), stores = json::array();
    auto expected_sites = row.at("sites"), expected_reads = row.at("reads"), expected_stores = row.at("stores");
    const auto translate = [&](const json &site) {
        const auto pc = site.get<std::uint32_t>();
        return update && !selected ? canonical_site(pc) : pc;
    };
    for (auto &site : expected_sites) site = translate(site);
    for (auto &store : expected_stores) store[0] = translate(store[0]);
    for (auto &read : expected_reads) {
        read[0] = translate(read[0]);
        memory.observed_reads.push_back(read[0]);
    }
    SourcePhysicsContactRecordObserver observe = [&](const auto &store) {
        stores.push_back(json::array({store.instruction, store.address, hex(store.before), hex(store.written)}));
    };
    SourcePhysicsContactRuntimeServices services;
    const auto abi = load(row.at("before"));
    FpScope fp(*abi.floating_point);
    const auto image = update ? SourcePhysicsContactImage::TitleUpdate15 : SourcePhysicsContactImage::MapPack11;
    ObservedDamageState state{memory, observe, services, image};
    state.selected_observation_pcs = selected;
    state.load(abi);
    std::size_t entry_index = 0;
    const auto &entries = row.at("entries");
    services.instruction = [&](auto site) {
        memory.pc = site;
        sites.push_back(site);
        if (entry_index < entries.size() && site == translate(entries[entry_index][0])) {
            check_frame(state.save(), entries[entry_index][1], 0xed5u);
            ++entry_index;
        }
    };
    run_amount(state);
    if (entry_index != entries.size()) throw std::runtime_error("Missing original attacker provider entry");
    check_frame(state.save(), row.at("after"), 0xed5u);
    verify_trace(sites, expected_sites, "attacker instructions");
    verify_trace(stores, expected_stores, "attacker writes");
    verify_trace(memory.reads, expected_reads, "attacker reads");
    for (const auto &bank : row.at("banks"))
        if (memory.banks.at(bank[0]) != unhex(bank[2])) throw std::runtime_error("Attacker memory differs");
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream stream(argv[1]);
    const auto rows = json::parse(stream);
    std::size_t stores = 0, reads = 0;
    for (const auto &row : rows) try {
        compare(row, false);
        compare(row, true);
        stores += row.at("stores").size();
        reads += row.at("reads").size();
    } catch (const std::exception &error) {
        std::cerr << row.at("profile") << '/' << row.at("name") << ": " << error.what() << '\n';
        return 1;
    }
    std::cout << rows.size() << " physical attacker modifier cases, " << stores << " writes and " << reads <<
              " reads match across callers and both provider bodies\n";
}
'''


def authenticate(image, code, profile):
    delta = 0 if profile == 'tu15' else amount.DELTA
    amount.authenticate(image, code, profile)
    for start, end, shift, disc_pin, tu15_pin in RANGES:
        assert contact.sha(image.read(start - (shift if delta else 0), end - start)) == (disc_pin if delta else tu15_pin)
    assert code.at(0xdc148 - delta).operands[0].imm == LOOKUP - (0x1140 if delta else 0)
    assert code.at(0xdc188 - delta).operands[0].imm == ACTOR - (0x48c0 if delta else 0)
    for pc in amount.complete_body(code, amount.ENTRY - delta).code:
        op = code.at(pc)
        if pc + delta >= END and op.mnemonic.startswith('j') and op.operands[0].type == 2:
            assert not PREFIX <= op.operands[0].imm + delta < END


def provider_sections(source):
    def function(pattern):
        found = re.search(r'^' + pattern + r'.*?^\}', source, re.S | re.M)
        assert found, pattern
        return found[0]

    selected = re.search(r'^std::uint32_t selected\([^\n]+$', source, re.M)
    assert selected
    helpers = (selected[0], function(r'std::uint32_t sign_extend\('), function(r'__m128 damage_mulss\('))
    providers = tuple(function(r'static void run_' + entry + r'\(ObservedDamageState &s\) \{')
                      for entry in ('bbcb0', '1cbe30'))
    return '\n'.join((*helpers, *providers)), [contact.sha(provider.encode()) for provider in providers]


def driver_source(source):
    observed = source.split(attribution.OBSERVER[0], 1)[1].split(attribution.OBSERVER[1], 1)[0]
    owner = binding.owner(source)[0]
    assert owner.count(binding.ATTACKER) == 1
    active = binding.ATTACKER.split('#if 0', 1)[0]
    providers, _ = provider_sections(source)
    return (COMPARE.replace('@OBSERVATIONS@', observed).replace('@PROVIDERS@', providers)
            .replace('@ATTACKER@', active))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = SOURCES + ((impact.SPECIALIZER, 'tools/native_frame_misc_replacements.py') if args.production else ())
    pins = {path: contact.sha((contact.ROOT / path).read_bytes()) for path in sources}
    checked = (contact.ROOT / binding.UNIT).read_text()
    candidate = binding.install(checked)
    assert (candidate == checked) == args.production
    assert binding.strip(candidate) == binding.strip(checked) and binding.install(candidate) == candidate
    preimage = amount.canonical(candidate)
    assert preimage == amount.canonical(checked) and contact.sha(preimage.encode()) in amount.QUALIFIED_BASELINES
    cases, stock = [], local.stock_damage_reference()
    for profile, image in attribution.authenticate().items():
        code = contact._Code(image, '.text')
        authenticate(image, code, profile)
        with contact.OriginalAudioCpu(image, scratch / f'original-{profile}.elf', 0x27f, 0x1f80,
                                      [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000)]) as cpu:
            cases.extend(capture(cpu, image, code, stock, profile, n, case) for n, case in enumerate(CASES))
    fixture = scratch / 'attacker-amount.json'
    fixture.write_text(json.dumps(cases))
    compared, production = amount.selected_source(candidate, scratch) if args.production else (candidate, None)
    driver = scratch / 'compare-attacker-amount.cpp'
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
    assert all(contact.sha((contact.ROOT / path).read_bytes()) == pin for path, pin in pins.items())
    _, provider_pins = provider_sections(compared)
    bound = binding.owner(compared)[0]
    residual = binding.ATTACKER_END + bound.split(binding.ATTACKER_END, 1)[1]
    report = dict(passed=True, compiled_providers={'bbcb0':provider_pins[0], '1cbe30':provider_pins[1]},
                  original_ranges=RANGES, compilers=compilers, commands=commands, source_pins=pins,
                  candidate_sha256=contact.sha(candidate.encode()), canonical_baseline_sha256=contact.sha(preimage.encode()),
                  active_amount_sha256=contact.sha(bound.split(binding.ATTACKER, 1)[0].encode()),
                  retained_engine_sha256=contact.sha(residual.encode()), production=production,
                  reference_cpu='hardware Linux IA-32', retained_large_artifacts=[], scratch=str(scratch),
                  cases=[{key:value for key,value in row.items() if key != 'banks'} for row in cases])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
