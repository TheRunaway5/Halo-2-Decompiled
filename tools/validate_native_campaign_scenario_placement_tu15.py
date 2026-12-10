#!/usr/bin/env python3
"""Compare the native automatic placement scan and predicate on original i386."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

from generate_physics_live_support_tu15 import complete_body
from original_audio_cpu import OriginalAudioCpu
from validate_native_campaign_bsp_activation_tu15 import ROOT, REGS, frame, words, write_addresses
from validate_native_campaign_map_load_tu15 import NEW_DEFAULT, NEW_PIN, Xbe, _Code
from validate_native_campaign_save_pending_tu15 import CPP


ENTRY, PARENT, TABLE = 0xD7AA0, 0x191DFE, 0x474B90
SCENARIO, OBJECTS, STACK = 0x1001000, 0x1004000, 0x100F800
HEADER = 'src/campaign/native_campaign_scenario_placement_tu15.hpp'


def fixtures(image):
    table = image.read(TABLE, 13 * 4)
    definitions = {pointer: image.read(pointer, 16) for pointer in struct.unpack('<13I', table)}
    types = [struct.unpack_from('<3h', definitions[pointer], 0xa) for pointer in struct.unpack('<13I', table)]
    valid = [(n, placed, stride) for n, (placed, palette, stride) in enumerate(types)
             if placed >= 0 and palette >= 0 and stride > 0]
    scenario_bytes = max(max(placed, palette)+8 for placed, palette, _ in types if placed >= 0 and palette >= 0)
    first = valid[0]
    profiles = [('empty', None, 0, 0, 1, 0, 0), ('negative_count', first, -1, 0, 1, 0, 0)]
    profiles += [(f'disabled_placement_type_{n}', (n, placed, stride), 1, 7, 1, 0, 0)
                 for n, placed, stride in valid]
    profiles += [('retained_two_disabled_rows', first, 2, 7, 1, 0, 0),
                 ('named_factory', first, 1, 7, 0, 0x12340000, 0xc1120),
                 ('existing_lookup', first, 1, 7, 0, 0x80000180, 0xc1790),
                 ('unlabeled_empty_palette', first, 1, 0xffff, 0, 0, 0)]
    for seed, (name, selected, count, label, flags, suppress, required) in enumerate(profiles):
        scenario = bytearray(scenario_bytes)
        banks = {SCENARIO: scenario, 0x4ecc20: words(SCENARIO),
                 STACK-0x150: bytes((i*9+seed*41)&255 for i in range(0x150)) + words(suppress)}
        if selected:
            _, placed, stride = selected
            scenario[placed:placed+8] = words(count, OBJECTS)
            records = bytearray((max(0, count) + 1) * stride)
            for n in range(max(count, 0)):
                struct.pack_into('<HB', records, n*stride+2, label, flags)
            banks[OBJECTS] = records
        gp = [0x45a83214 + i*0x9467 + seed*0x314 for i in range(8)]
        gp[4] = STACK
        yield name, gp, banks, {TABLE: table, **definitions}, required
    palette_rows, tag_rows, definition, model = 0x1006000, 0x1007000, 0x1008000, 0x1009000
    profiles = (
        ('unlabeled_missing_index', -1, 0, 1, 0, 0, 0xffff, 0),
        ('unlabeled_negative_index', -2, 0, 1, 0, 1, 0xffff, 0),
        ('unlabeled_large_index', 2, 0, 1, 0, 2, 0xffff, 0),
        ('unlabeled_negative_kind', 0, -1, 1, 0, 3, 0xffff, 0),
        ('unlabeled_large_kind', 0, 13, 1, 2, 0, 0xffff, 0),
        ('unlabeled_first_palette', 0, 0, 1, 1, 0, 0xffff, 0),
        ('unlabeled_last_palette', 1, 0, 2, 1, 0, 0x13, 0),
        ('unlabeled_non_mask_type', 0, 5, 1, 1, 0, 0x13, 0),
        ('unlabeled_scenery_missing_definition', 0, 6, 1, 1, 0, 0x13, 0),
        ('unlabeled_scenery_absent_model', 0, 6, 1, 1, 0, 0x13, 1),
        ('unlabeled_scenery_zero_model_rows', 0, 6, 1, 1, 0, 0x13, 2),
        ('unlabeled_scenery_live_model_rows', 0, 6, 1, 1, 0, 0x13, 3),
    )
    for seed, (name, index, kind, count, rule, mode, active, scenery) in enumerate(profiles):
        scenario = bytearray(scenario_bytes)
        _, placed, stride = first
        scenario[placed:placed + 8] = words(1, OBJECTS)
        if 0 <= kind < len(types) and types[kind][1] >= 0:
            palette = types[kind][1]
            scenario[palette:palette + 8] = words(count, palette_rows)
        records = bytearray(stride * 2)
        struct.pack_into('<hHB', records, 0, index, 0xffff, 1)
        struct.pack_into('<HbBB', records, 0x2c, active, kind, rule, mode)
        entries = bytearray(80)
        struct.pack_into('<I', entries, 4, 0xABCD0001 if scenery or kind == 6 else 0x17570000)
        struct.pack_into('<I', entries, 44, 0x34560000)
        tags = bytearray(48)
        if scenery:
            struct.pack_into('<I', tags, 24, definition)
            struct.pack_into('<I', tags, 40, model)
        object_definition = bytes(0x38) + words(0xFEDC0002 if scenery > 1 else -1)
        model_definition = bytes(0x60) + words(9 if scenery == 3 else 0)
        banks = {SCENARIO: scenario, 0x4ecc20: words(SCENARIO), OBJECTS: records, palette_rows: entries,
                 0x4f0414: words(tag_rows), tag_rows: tags, definition: object_definition, model: model_definition,
                 STACK-0x150: bytes((i*13+seed*39)&255 for i in range(0x150)) + words(0)}
        gp = [0x68bc82c7 + i*0x53bd + seed*0x519 for i in range(8)]
        gp[4] = STACK
        yield name, gp, banks, {TABLE: table, **definitions}, 0


def physical(cpu, image, code, sites, fixture):
    name, gp, banks, static_banks, required = fixture
    for address, contents in banks.items():
        cpu.write(address, contents)
    for address, contents in static_banks.items():
        assert cpu.read(address, len(contents)) == contents
    cpu.prepare(PARENT, STACK, dict(zip(REGS, gp, strict=True)))
    cpu.trace(9)
    regs = cpu.wait_stop()
    assert regs.rip == ENTRY and cpu.read(regs.rsp, 4) == words(PARENT+5)
    initial = frame(cpu, regs)
    before = {address: cpu.read(address, len(contents)) for address, contents in {**banks, **static_banks}.items()}
    stores, instructions, handoff = [], [], None
    for _ in range(2400):
        pc = regs.rip
        if pc == (required or PARENT+5):
            break
        assert pc in sites, (name, hex(pc))
        ins = code.at(pc)
        assert cpu.read(pc, ins.size) == image.read(pc, ins.size)
        instructions.append(pc)
        writes = [(at, n, cpu.read(at, n)) for at, n in write_addresses(ins, regs)]
        cpu.trace(9)
        regs = cpu.wait_stop()
        stores.extend(dict(instruction=pc, address=at, before=old.hex(), written=cpu.read(at, n).hex())
                      for at, n, old in writes)
        if regs.rip == required:
            assert ins.mnemonic == 'call'
            handoff = [pc, required]
    else:
        raise RuntimeError(f'Original placement case {name} did not reach its boundary')
    return dict(name=name, start=initial, end=frame(cpu, regs), instructions=instructions, handoff=handoff,
        writes=stores, banks=[dict(address=address, before=base.hex(), after=cpu.read(address, len(base)).hex())
                             for address, base in sorted(before.items())])


DRIVER = (CPP[:CPP.index('int main(')]
          .replace('halo2/native_campaign_save_pending_tu15.hpp', 'campaign/native_campaign_scenario_placement_tu15.hpp')
          .replace('"pending save extent"', '"placement extent at " + std::to_string(at) + " from " + std::to_string(bank->first)')) + r'''
int main(int argc, char **argv) try {
    if (argc != 2) return 2;
    std::ifstream input(argv[1]);
    const auto rows = Json::parse(input);
    for (const auto &row : rows) try {
        Memory memory;
        for (const auto &bank : row.at("banks"))
            memory.banks.emplace(bank.at("address"), bytes(bank.at("before")));
        SourcePhysicsWorldRuntimeAbi abi{};
        load(abi, row.at("start"));
        std::vector<SourcePhysicsContactRecordStore> stores;
        std::vector<std::uint32_t> instructions;
        SourcePhysicsWorldRuntimeServices services;
        services.instruction = [&](auto pc) { instructions.push_back(pc); };
        services.required_owner = [&](auto &, const auto &call, auto &, const auto &) {
            check(!call.tail && Json::array({call.instruction, call.target}) == row.at("handoff"),
                  "actual source dependency");
            throw SoundBoundary{};
        };
        bool interrupted = false;
        try {
            native_campaign_scenario_placement_tu15::run(memory, abi, *abi.floating_point, services,
                [&](const auto &store) { stores.push_back(store); });
        } catch (const SoundBoundary &) { interrupted = true; }
        check(interrupted == !row.at("handoff").is_null(), "original completion or handoff");
        compare(abi, row.at("end"));
        check(Json(instructions) == row.at("instructions"), "ordered instructions");
        check(stores.size() == row.at("writes").size(), "store count");
        for (std::size_t n = 0; n < stores.size(); ++n)
            check(equal(stores[n], decode(row.at("writes")[n])), "ordered store " + std::to_string(n));
        for (const auto &bank : row.at("banks"))
            check(memory.banks.at(bank.at("address")) == bytes(bank.at("after")), "retained bank");
    } catch (const std::exception &error) {
        throw std::runtime_error(row.at("name").get<std::string>() + ": " + error.what());
    }
    std::cout << rows.size() << " native automatic placement comparisons matched\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = Xbe(NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    code = _Code(image, '.text')
    assert code.at(PARENT).mnemonic == 'call' and code.at(PARENT).operands[0].imm == ENTRY
    entries = (ENTRY, 0xd7f30, 0xd7de0, 0xd7ed0, 0xd7fb0)
    sites = set().union(*(complete_body(code, entry).code for entry in entries))
    paths = (HEADER, 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
             'src/campaign/native_campaign_bsp_object_retirement_tu15.hpp',
             'tools/original_audio_cpu.py', 'tools/validate_native_campaign_scenario_placement_tu15.py',
             'tools/validate_native_campaign_bsp_activation_tu15.py')

    def hashes():
        return {name: hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in paths}

    pins = hashes()
    with OriginalAudioCpu(image, scratch/'original.elf', 0x027f, 0x1f80) as cpu:
        cpu.trace(6, cpu.debug_offset+7*8, 0)
        rows = [physical(cpu, image, code, sites, fixture) for fixture in fixtures(image)]
    fixture, driver = scratch/'placement.json', scratch/'compare.cpp'
    fixture.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for name, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        binary = scratch/name
        subprocess.run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                        '-Iinclude', '-Isrc', str(driver), '-o', str(binary)], cwd=ROOT, check=True)
        results[name] = subprocess.check_output([str(binary), str(fixture)], text=True).strip()
        print(results[name], flush=True)
    assert pins == hashes()
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(dict(passed=True, native_results=results, original_image_sha256=NEW_PIN,
        cases=len(rows), complete_returns=sum(row['handoff'] is None for row in rows),
        handoffs={row['name']: [hex(at) for at in row['handoff']] for row in rows if row['handoff']},
        ordered_stores=sum(len(row['writes']) for row in rows),
        original_instructions=sum(len(row['instructions']) for row in rows),
        source_hashes=pins, owned_scratch=str(scratch), retained_large_artifacts=[]), indent=2) + '\n')


if __name__ == '__main__':
    main()
