#!/usr/bin/env python3
"""Compare original post-normalizer impulse selection and the paired biped call."""

import argparse
import ctypes
import json
import os
from pathlib import Path
import subprocess

import native_damage_impulse_delivery_replacements as binding
import validate_native_damage_report_impulse_tu15 as prior


amount, contact, impact = prior.amount, prior.contact, prior.impact
report, reference, setup, attribution = prior.report, prior.reference, prior.setup, prior.attribution
engine, reporting = prior.engine, prior.reporting
UNIT = prior.binding.UNIT
WEAPON = 'src/gameplay/weapons/native_weapon_effect_dispatch_tu15.cpp'
SOURCES = (binding.HEADER, 'tools/native_damage_impulse_delivery_replacements.py',
           'tools/validate_native_damage_impulse_delivery_tu15.py', WEAPON,
           'src/gameplay/weapons/native_weapon_effect_origin_tu15_internal.hpp', *prior.SOURCES)
ENTRY, SELECTED, SKIP, RETURN = 0xdbef1, 0xdbfad, 0xdbfcc, 0xdbfbc
BIPED, ORIGIN, ORIGIN_RETURN, DELIVERY = 0xe0b70, 0xbbe00, 0xe0e19, 0xb98b0
RANGES = (
    (ENTRY, 0xdbf53, 0xf50, 'c05a4a235d64681d5b931bcae7013908b68df9d8fc9acd5369a2dbb4c24fecd0',
     'e6c00545614ed2157cfd9cda84e84c961a96ca455b1565b79c646d17ae257197'),
    (SELECTED, RETURN, 0xf50, '9b09b2ccc4667fb3c32f7a8ab20577d4b1490024d8a7ed16f71fe05cf0da6e5b',
     'ed21c7a425b8f3e31a961220f5c1861a44e552ade570fbf02a5a026aad310993'),
    (BIPED, 0xe0f1e, 0xf20, 'a6aadaff5576e1e82b53c2be0105594535786953f47fb3950a85e30b8c433f4f',
     '237f08fe7aa8aff54751bb7584ef02d123e0f8ad73a976d7f962276071130780'),
    (ORIGIN, 0xbbf1d, 0x1140, 'eeaf7aaabc0c75f5191cf1c3a710d2ff4094a4b33903259e8beb08422d87d148',
     '989a1003d1c8708863adda48cb700b92fa1ae0ccc5e2f1afe3004e1ffd74e3cf'),
)
CASES = ('authored_marine', 'damage_impulse_below_threshold', 'object_type_outside_dispatch', 'definition_excludes_impulse')


def select(actual, profile):
    if profile == 'tu15':
        return actual
    if actual == DELIVERY:
        return 0xb8770
    for start, end, shift, *_ in RANGES:
        if start <= actual < end:
            return actual - shift
    return actual - 0xf50


def compact_extents(accesses):
    spans = []
    for start, end in sorted(accesses):
        if spans and start <= spans[-1][1]:
            spans[-1] = spans[-1][0], max(spans[-1][1], end)
        else:
            spans.append((start, end))
    return spans


def capture(cpu, image, code, stock, profile, seed, case, models, donors, difficulty):
    upstream = prior.capture(cpu, image, code, stock, profile, seed, case, None, models, donors, difficulty)
    source = lambda actual: select(actual, profile)
    regs = cpu.registers()
    sp = regs.rsp
    assert regs.rip == source(ENTRY) and regs.rsi < 13
    if case == 'damage_impulse_below_threshold':
        cpu.write(sp + 0x10, impact.words(0x3e800000))
        regs.rbx |= 1
        cpu.trace(13, 0, ctypes.addressof(regs))
    elif case == 'object_type_outside_dispatch':
        regs.rsi = 13
        cpu.trace(13, 0, ctypes.addressof(regs))
    elif case == 'definition_excludes_impulse':
        tag = contact.word(cpu, contact.PARENT)
        definition = contact.word(cpu, impact.TAGS + (tag & 0xffff) * 16 + 8)
        flag = contact.word(cpu, definition + 0xbc)
        assert not flag & (1 << 20)
        cpu.write(definition + 0xbc, impact.words(flag | (1 << 20)))

    expected = source(DELIVERY if case == 'authored_marine' else RETURN if case == 'definition_excludes_impulse' else SKIP)
    spans = [(source(start), source(start) + end - start) for start, end, *_ in RANGES]
    flags = report.body_stage.force
    before = contact.frame(cpu, regs)
    entries, entry_masks, sites, reads, stores = [], [], [], [], []
    origin = None
    while regs.rip != expected:
        pc = regs.rip
        assert len(sites) < 200 and any(start <= pc < end for start, end in spans), (case, profile, hex(pc), hex(expected))
        if pc in (source(BIPED), source(ORIGIN)):
            entries.append((pc, contact.frame(cpu, regs)))
            entry_masks.append(flags.FLAGS_NO_AUXILIARY)
        if pc == source(BIPED):
            return_word, datum, vector = (contact.word(cpu, regs.rsp + 4 * n) for n in range(3))
            assert return_word == source(RETURN) and datum == setup.VICTIM and vector == sp + 0x24
        if pc == source(ORIGIN):
            assert regs.rax == setup.VICTIM and contact.word(cpu, regs.rsp) == source(ORIGIN_RETURN)
            origin = dict(before=contact.frame(cpu, regs), return_address=contact.word(cpu, regs.rsp), location=regs.rsi)
        if origin and pc == origin['return_address']:
            origin.update(after=contact.frame(cpu, regs), value=cpu.read(origin['location'], 12).hex())
        op = code.at(pc)
        sites.append(pc)
        reads.extend([pc, address, width, cpu.read(address, width).hex()] for address, width in report.read_operands(op, regs))
        pending = [(address, width, cpu.read(address, width).hex()) for address, width in contact.destinations(op, regs)]
        regs = impact.step(cpu, regs, code)
        stores.extend([pc, address, old, cpu.read(address, width).hex()] for address, width, old in pending)

    handoff = None
    if case == 'authored_marine':
        assert origin and origin['value'] == '000000000000000000000000'
        returned = 0xe0e3e if profile == 'tu15' else 0xdff1e
        words = [contact.word(cpu, regs.rsp + n * 4) for n in range(6)]
        assert words[:4] == [returned, setup.VICTIM, 0xffffffff, origin['location']]
        assert words[4] in (0, origin['location'] - 0xc) and words[5] in (0, origin['location'] + 0xc)
        assert words[4] or words[5]
        handoff = dict(owner=expected, words=words, linear=cpu.read(words[4], 12).hex() if words[4] else None,
                       angular=cpu.read(words[5], 12).hex() if words[5] else None)
    else:
        assert not origin and regs.rsp == sp
    after = contact.frame(cpu, regs)
    accesses = [(address, address + width) for _, address, width, _ in reads]
    accesses.extend((address, address + len(bytes.fromhex(old))) for _, address, old, _ in stores)
    extents = compact_extents(accesses)
    final = {start: cpu.read(start, end - start) for start, end in extents}
    for _, address, old, _ in reversed(stores):
        cpu.write(address, bytes.fromhex(old))
    banks = [[start, cpu.read(start, end - start).hex(), final[start].hex()] for start, end in extents]
    return dict(name=case, profile=profile, entry=source(ENTRY), exit=expected, before=before, after=after,
                flags_mask=flags.FLAGS_NO_AUXILIARY if case != 'object_type_outside_dispatch' else flags.FLAGS_DEFINED,
                sites=sites, reads=reads, stores=stores, banks=banks, entries=entries, entry_flags_masks=entry_masks,
                origin=origin, handoff=handoff, preceding_second_normalize=upstream['second_normalize'])


def capture_all(scratch):
    stock, models = report.local.stock_damage_reference(), setup.authored_models()
    donors = report.body_stage.force.ancestor.authored_donors()
    difficulty = report.body_stage.force.authored_difficulty()
    rows = []
    for profile, image in attribution.authenticate().items():
        code = contact._Code(image, '.text')
        reference.authenticate(image, code, profile)
        for start, end, _, disc, update in RANGES:
            assert contact.sha(image.read(select(start, profile), end - start)) == (update if profile == 'tu15' else disc)
        for pc, target in ((0xdbfb7, BIPED), (0xe0e14, ORIGIN), (0xe0e39, DELIVERY)):
            assert code.at(select(pc, profile)).operands[0].imm == select(target, profile)
        regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *setup.REGIONS, (0x80513000, 0x2000)]
        elf = scratch / f'original-damage-impulse-delivery-{profile}.elf'
        with contact.OriginalAudioCpu(image, elf, 0x27f, 0x1f80, regions, source_bank_bytes=0x20000) as cpu:
            rows.extend(capture(cpu, image, code, stock, profile, seed, case, models, donors, difficulty)
                        for seed, case in enumerate(CASES))
    return rows


def driver_source(source):
    observed = source.split(attribution.OBSERVER[0], 1)[1].split(attribution.OBSERVER[1], 1)[0]
    dispatch_wrapper = binding.installed_wrapper(source, binding.DISPATCH)
    biped_wrapper = binding.installed_wrapper(source, binding.BIPED)
    origin = engine.function(source, 'static void run_bacc0(ObservedDamageState &s) {')
    biped = engine.function(source, 'static void run_dfc50(ObservedDamageState &s) {')
    report_owner = engine.function(source, 'static void run_dac40(ObservedDamageState &s) {')
    assert biped.count(biped_wrapper) == report_owner.count(dispatch_wrapper) == 1
    resume = 'if(s.services.instruction){s.services.instruction(damage_observation_pc(0xdb06cu,0xdbfbcu,s));}'
    caller = report_owner[report_owner.index('Ldb05d: '):report_owner.index(resume)]
    helpers = (engine.source_line(source, 'std::uint32_t selected('),
               engine.source_line(source, 'std::uint32_t canonical_branch('),
               engine.function(source, 'std::uint32_t sign_extend('),
               engine.function(source, '__m128 damage_mulss('), engine.function(source, '__m128 damage_addss('))
    route = r'''
struct Handoff { std::uint32_t target; };
void dispatch(ObservedDamageState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (!tail && site == 0xdff19u && target == selected(0xb8770u, s.image)) throw Handoff{target};
    throw std::runtime_error("Unqualified impulse callback");
}
'''
    active = dispatch_wrapper.split(binding.REFERENCE_START, 1)[0]
    run = '''
std::uint32_t run_impulse_delivery(ObservedDamageState &s) {
    const bool update = s.image == SourcePhysicsContactImage::TitleUpdate15;
    try {
''' + active + caller + '''    return update ? 0xdbfbcu : 0xdb06cu;
    } catch (const Handoff &next) {
        return next.target;
    }
Ldb07c:
    return update ? 0xdbfccu : 0xdb07cu;
Ldb003: Ldb039: Ldb048: Ldb06e:
    throw std::runtime_error("Unqualified object class in this impulse fixture");
}

std::uint32_t canonical_site(std::uint32_t actual) {
'''
    for start, end, shift, *_ in RANGES:
        run += f'    if (actual >= 0x{start:x}u && actual < 0x{end:x}u) return actual - 0x{shift:x}u;\n'
    run += '    throw std::runtime_error("Unmapped original impulse delivery instruction");\n}\n'
    run += r'''
void remove_writer_observer_preimage(json &reads, bool selected) {
    const auto site = selected ? 0xe0c85u : 0xdfd65u;
    const auto first = std::ranges::find_if(reads, [&](const auto &read) { return read.at(0) == site; });
    if (first == reads.end()) return;
    const auto duplicate = std::next(first);
    if (duplicate == reads.end() || *first != *duplicate)
        throw std::runtime_error("Missing established RMW observer preimage");
    reads.erase(duplicate);
}

void check_native_origin(const json &row) {
    const auto &expected = row.at("origin");
    if (row.at("profile") != "tu15" || expected.is_null()) return;
    Memory memory;
    for (const auto &bank : row.at("banks")) memory.banks.emplace(bank[0], unhex(bank[1]));
    for (const auto &store : row.at("stores")) {
        if (store.at(0) == 0xbbe24u) break;
        memory.write(store.at(1), unhex(store.at(3)));
    }
    auto abi = load(expected.at("before"));
    FpScope fp(*abi.floating_point);
    SourcePhysicsContactRuntimeServices services;
    if (!native_weapon_effect_origin_tu15_bridge(memory, abi, services, {}, false))
        throw std::runtime_error("The authentic E0B70 origin extent failed quiet native admission");
    check_frame(abi, expected.at("after"), 3781);
    std::array<std::byte, 12> origin{};
    for (unsigned offset = 0; offset < origin.size(); offset += 4)
        memory.read(expected.at("location").get<std::uint32_t>() + offset, std::span(origin).subspan(offset, 4));
    if (hex(origin) != expected.at("value").get<std::string>()) throw std::runtime_error("Native biped origin differs");
}
'''
    prefix = reporting.COMPARE_PREFIX.replace(prior.binding.REPORTING_SETUP_HEADER.removeprefix('src/'),
                                              binding.HEADER.removeprefix('src/'))
    prefix = '#include "halo2/native_weapon_effect_dispatch_tu15.hpp"\n' + prefix
    tail = reporting.COMPARE_TAIL.replace('run_reporting_setup', 'run_impulse_delivery').replace(
        'damage reporting setup', 'impulse delivery').replace('Damage reporting setup', 'Impulse delivery').replace(
        'across callers and the actual B9390 marking provider', 'with the paired origin owner and biped delivery boundary').replace(
        '    if (entry_index != entries.size())', '    remove_writer_observer_preimage(memory.reads, update && selected);\n'
        '    if (entry_index != entries.size())').replace('        compare(row, true);',
                                                          '        compare(row, true);\n        check_native_origin(row);')
    return prefix.replace('@OBSERVATIONS@', observed).replace('@PROVIDERS@', '\n'.join((*helpers, route, origin, biped))) + run + tail


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = SOURCES + ((impact.SPECIALIZER, 'tools/native_frame_misc_replacements.py') if args.production else ())
    pins = {path: contact.sha((contact.ROOT / path).read_bytes()) for path in sources}
    checked = (contact.ROOT / UNIT).read_text()
    candidate = binding.install(checked)
    assert (candidate == checked) == args.production
    assert binding.strip(candidate) == binding.strip(checked) and binding.install(binding.strip(candidate)) == candidate
    preimage = amount.canonical(binding.strip(candidate))
    assert contact.sha(preimage.encode()) in amount.QUALIFIED_BASELINES
    rows = capture_all(scratch)
    fixture = scratch / 'impulse-delivery.json'
    fixture.write_text(json.dumps(rows))
    compared, production = amount.selected_source(candidate, scratch) if args.production else (candidate, None)
    driver = scratch / 'compare-impulse-delivery.cpp'
    driver.write_text(driver_source(compared))
    compilers, commands = {}, []
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-Iinclude', '-Isrc',
                   str(driver), WEAPON, '-o', str(binary)]
        subprocess.run(command, cwd=contact.ROOT, check=True)
        compilers[compiler] = subprocess.check_output([binary, fixture], text=True).strip()
        commands.append(command)
        print(compilers[compiler], flush=True)

    assert all(contact.sha((contact.ROOT / path).read_bytes()) == pin for path, pin in pins.items())
    restored = binding.strip(compared, check_raw=False)
    digest = lambda text: contact.sha(text.encode())
    original = {name: digest(engine.function(restored, f'static void run_{name}(ObservedDamageState &s) {{'))
                for name in ('bacc0', 'dac40', 'dfc50')}
    receipt = dict(passed=True, compilers=compilers, commands=commands, source_pins=pins,
                   candidate_sha256=digest(candidate), canonical_baseline_sha256=digest(preimage),
                   original_owner_sha256=original, original_ranges=RANGES, production=production,
                   reference_cpu='hardware Linux IA-32', retained_large_artifacts=[], scratch=str(scratch),
                   cases=[{key: val for key, val in row.items() if key != 'banks'} for row in rows])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(receipt, indent=2) + '\n')


if __name__ == '__main__':
    main()
