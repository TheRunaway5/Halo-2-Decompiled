#!/usr/bin/env python3
"""Compare the live Marine impulse continuation and its real normalizer."""

import argparse
import json
import os
from pathlib import Path
import subprocess

import native_damage_impulse_delivery_replacements as continuation
import native_damage_report_impulse_replacements as impulse
import validate_native_damage_report_delivery_tu15 as delivery


binding, amount, contact, impact = delivery.binding, delivery.amount, delivery.contact, delivery.impact
reference, reporting = delivery.reference, delivery.reporting
report, setup, attribution = reference.report, reference.setup, reference.attribution
engine = delivery.engine
ENTRY, END, NORMALIZE, NORMALIZE_END = 0xdbea1, 0xdbef1, 0x30bd0, 0x30c3d
FIRST_CALL, SECOND_CALL = 0xdbe9c, 0xdbeec
VEHICLE = 'src/physics/vehicles/physics_vehicle_motion_generated.cpp'
NORMALIZER = 'src/campaign/ai/native_campaign_ai_vector_math_tu15.cpp'
SOURCES = (impulse.HEADER, 'tools/native_damage_report_impulse_replacements.py',
           'tools/validate_native_damage_report_impulse_tu15.py', VEHICLE, NORMALIZER,
           'src/physics/runtime/native_tu15_normalize_vector_bridge.hpp',
           'src/physics/runtime/physics_contact_runtime_internal.hpp', *delivery.SOURCES)
RANGES = ((ENTRY, END, '2584c868cb221d840c79f3a77505a03bcd9fc0ee5d43f8a0e0984b5ad7b6978d',
            '568302ba39967b57724228d05125f17bfab5371a72c8224f72470dec482a2b69'),
           (NORMALIZE, NORMALIZE_END, 'b37405beb8df0116f2642540987dd86ccdcc3e99bddc9d721e31c4cee626e251',
            '4f4c2d45c01d134bfeb13a241868b18f6448b804f7af06c285206cd9c3a94db9'))
CASES = (('authored_marine_impulse', None), ('zero_strength', 0), ('negative_strength', 0xbf000000),
         ('quiet_nan_strength', 0x7fc055aa))


def capture(cpu, image, code, stock, profile, seed, name, strength, models, donors, difficulty):
    physical = reference.capture(cpu, image, code, stock, profile, seed, reference.CASES[-1], models, donors, difficulty)
    first = physical['stopped_before_impulse']
    source = lambda actual: reference.select(actual, profile)
    assert first['entry'] == NORMALIZE and first['return_address'] == source(ENTRY)
    regs = impact.run_until(cpu, source(ENTRY))
    sp = regs.rsp
    vector = sp + 0x18
    assert regs.rax == first['vector'] == vector
    first_output = cpu.read(vector, 12).hex()
    if strength is not None:
        cpu.write(sp + 0x10, impact.words(strength))

    slots = [(at, len(bytes.fromhex(raw))) for at, _, raw in physical['banks']]
    lift = 0x456918 if profile == 'tu15' else 0x452000
    assert cpu.read(lift, 4) == image.read(lift, 4) == bytes.fromhex('9a99993e')
    slots.append((lift, 4))
    initial = {address: cpu.read(address, size) for address, size in slots}
    before = contact.frame(cpu, regs)
    entries, sites, reads, stores = [], [], [], []
    second = None
    while regs.rip != source(END):
        pc = regs.rip
        assert len(sites) < 90 and (source(ENTRY) <= pc < source(END) or NORMALIZE <= pc < NORMALIZE_END)
        if pc == NORMALIZE:
            assert regs.rax == vector and regs.rsp == sp - 4 and contact.word(cpu, regs.rsp) == source(END)
            entries.append((pc, contact.frame(cpu, regs)))
            second = dict(vector=vector, input=cpu.read(vector, 12).hex(), return_address=source(END))
        op = code.at(pc)
        reads.extend([pc, address, size, cpu.read(address, size).hex()]
                     for address, size in report.read_operands(op, regs) if op.mnemonic != 'fst')
        pending = [(address, size, cpu.read(address, size).hex()) for address, size in contact.destinations(op, regs)]
        if pc == 0x30bf1:
            assert op.mnemonic == 'fst'
            pending = [(regs.rsp, 4, cpu.read(regs.rsp, 4).hex())]
        sites.append(pc)
        regs = impact.step(cpu, regs, code)
        stores.extend([pc, address, old, cpu.read(address, size).hex()] for address, size, old in pending)

    assert len(entries) == 1 and second is not None and regs.rsp == sp
    second['output'] = cpu.read(vector, 12).hex()
    assert [row[0] for row in stores] == [source(actual) for actual in
        (0xdbeb1, 0xdbec1, 0xdbee0, 0xdbee6, SECOND_CALL)] + [0x30bd0, 0x30bf1, 0x30c1b, 0x30c2c, 0x30c31]
    after = contact.frame(cpu, regs)
    flags = report.body_stage.force.FLAGS_DEFINED
    banks = [[address, raw.hex(), cpu.read(address, len(raw)).hex()] for address, raw in initial.items()]
    return dict(name=name, profile=profile, entry=source(ENTRY), exit=regs.rip, flags_mask=flags,
                before=before, after=after, sites=sites, reads=reads, stores=stores, banks=banks, entries=entries,
                entry_flags_masks=[flags], first_normalize=dict(first, output=first_output), second_normalize=second)


def capture_all(scratch):
    stock, models = report.local.stock_damage_reference(), setup.authored_models()
    donors = report.body_stage.force.ancestor.authored_donors()
    difficulty = report.body_stage.force.authored_difficulty()
    rows = []
    for profile, image in attribution.authenticate().items():
        code = contact._Code(image, '.text')
        reference.authenticate(image, code, profile)
        for start, end, disc, update in RANGES:
            assert contact.sha(image.read(reference.select(start, profile), end - start)) == (
                update if profile == 'tu15' else disc)
        for site in (FIRST_CALL, SECOND_CALL):
            assert code.at(reference.select(site, profile)).operands[0].imm == NORMALIZE
        regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *setup.REGIONS, (0x80513000, 0x2000)]
        path = scratch / f'original-damage-report-impulse-{profile}.elf'
        with contact.OriginalAudioCpu(image, path, 0x27f, 0x1f80, regions, source_bank_bytes=0x20000) as cpu:
            rows.extend(capture(cpu, image, code, stock, profile, seed, name, strength, models, donors, difficulty)
                        for seed, (name, strength) in enumerate(CASES))
    return rows


def driver_source(source, vehicle):
    observed = source.split(attribution.OBSERVER[0], 1)[1].split(attribution.OBSERVER[1], 1)[0]
    dispatch = engine.source_line(source, 'static void dispatch(ObservedDamageState &s,')
    assert '0x30bd0u' not in dispatch and dispatch.endswith('s.required(site,target,tail);}')
    assert source.count(impulse.WRAPPER) == 1
    helpers = (engine.source_line(source, 'std::uint32_t selected('), engine.function(source, '__m128 damage_mulss('),
               engine.function(source, '__m128 damage_addss('))
    raw = engine.function(vehicle, 'static void run_30bd0(MotionState &s) {')
    provider = raw.replace('MotionState &s', 'WorldState &s', 1)
    route = r'''
void dispatch(ObservedDamageState &state, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail || target != 0x30bd0u || site != 0xdaf9cu)
        throw std::runtime_error("Unexpected source impulse edge");
    state.required(site, target, tail);
}
'''
    active = impulse.WRAPPER.split('#if 0', 1)[0]
    run = '''
std::uint32_t run_impulse(ObservedDamageState &s) {
    const bool update = s.image == SourcePhysicsContactImage::TitleUpdate15;
''' + active + '''    return update ? 0xdbef1u : 0xdafa1u;
}

std::uint32_t canonical_site(std::uint32_t actual) {
    if (actual >= 0xdbea1u && actual < 0xdbef1u) return actual - 0xf50u;
    if (actual >= 0x30bd0u && actual < 0x30c3du) return actual;
    throw std::runtime_error("Unmapped original report impulse instruction");
}
'''
    prefix = reporting.COMPARE_PREFIX.replace(binding.REPORTING_SETUP_HEADER.removeprefix('src/'),
                                              impulse.HEADER.removeprefix('src/')).replace('private:\n    std::uint32_t locate', r'''
    std::optional<std::span<const std::byte>> try_read_view(
        std::uint32_t address, std::size_t size) const noexcept override {
        auto it = banks.upper_bound(address);
        if (it == banks.begin()) return std::nullopt;
        --it;
        const auto start = address - it->first;
        if (std::uint64_t(start) + size > it->second.size()) return std::nullopt;
        return std::span(it->second).subspan(start, size);
    }
    std::optional<std::span<const std::byte>> try_write_extent(
        std::uint32_t address, std::size_t size) const noexcept override {
        return try_read_view(address, size);
    }

private:
    std::uint32_t locate''')
    guarded = r'''
void compare_guarded_normalizer(const json &row) {
    Memory memory;
    for (const auto &bank : row.at("banks")) memory.banks.emplace(bank[0], unhex(bank[1]));
    SourcePhysicsContactRuntimeServices services;
    NativeTu15NormalizeStats stats;
    services.normalize_vector_30bd0_stats = &stats;
    services.required_owner = [](auto &, const auto &, auto &, const auto &) {
        throw std::runtime_error("Numerical fast path declined genuine Marine frame");
    };
    services.normalize_vector_30bd0_guarded = [&](auto &m, auto vector, auto sp, const auto &observe, auto constants)
        -> std::optional<NativeTu15NormalizeOutcome> {
        if (&m != &memory || vector != row.at("second_normalize").at("vector") ||
            constants.epsilon != 0x46a0ecu || constants.one != 0x46a0d0u)
            throw std::runtime_error("Wrong source span or constant bank for the native normalizer");
        const auto result = native_tu15_normalize_vector_30bd0_resident(m, vector, observe, constants);
        physics_step_detail::w(m, observe, 0x30bf1u, sp - 4u, 4u, result.magnitude_bits);
        return result;
    };
    const auto abi = load(row.at("before"));
    FpScope fp(*abi.floating_point);
    SourcePhysicsContactRecordObserver no_observer;
    ObservedDamageState state{memory, no_observer, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    if (run_impulse(state) != row.at("exit") || stats.attempts != 1 || stats.admitted != 1)
        throw std::runtime_error("Native normalization admission or return differs");
    check_frame(state.save(), row.at("after"), row.at("flags_mask"));
    for (const auto &bank : row.at("banks"))
        if (memory.banks.at(bank[0]) != unhex(bank[2])) throw std::runtime_error("Native normalization memory differs");
}
'''
    tail = reporting.COMPARE_TAIL.replace('run_reporting_setup', 'run_impulse').replace(
        'damage reporting setup', 'damage report impulse').replace('Damage reporting setup', 'Damage report impulse').replace(
        'across callers and the actual B9390 marking provider', 'through the actual second normalizer').replace(
        '    const auto continuation = run_impulse(state);', r'''
    services.required_owner = [&](auto &memory, const auto &, auto &frame, const auto &observer) {
        WorldState provider{memory, observer, services, image};
        provider.load(frame);
        run_30bd0(provider);
        frame = provider.save();
    };
    const auto continuation = run_impulse(state);''').replace('int main(int argc', guarded + '\nint main(int argc').replace(
        '        compare(row, true);', '        compare(row, true);\n'
        '        if (row.at("profile") == "tu15") compare_guarded_normalizer(row);').replace(
        'through the actual second normalizer\\n', 'through the second normalizer, including four guarded TU1.5 calls\\n')
    return (prefix.replace('@OBSERVATIONS@', observed).replace('@PROVIDERS@', '\n\n'.join((*helpers, provider, route)))
            + run + tail), contact.sha(raw.encode())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = SOURCES + ((impact.SPECIALIZER, 'tools/native_frame_misc_replacements.py') if args.production else ())
    pins = {path: contact.sha((contact.ROOT / path).read_bytes()) for path in sources}
    checked = (contact.ROOT / binding.UNIT).read_text()
    through_normalizer = continuation.strip(checked)
    candidate = impulse.install(through_normalizer)
    assert (candidate == through_normalizer) == args.production
    baseline = impulse.strip(candidate)
    assert baseline == impulse.strip(through_normalizer) and impulse.install(baseline) == candidate
    if args.production:
        candidate = checked
    preimage = amount.canonical(baseline)
    assert contact.sha(preimage.encode()) in amount.QUALIFIED_BASELINES
    rows = capture_all(scratch)
    fixture = scratch / 'damage-report-impulse.json'
    fixture.write_text(json.dumps(rows))
    compared, production = amount.selected_source(candidate, scratch) if args.production else (candidate, None)
    vehicle = (contact.ROOT / VEHICLE).read_text()
    driver = scratch / 'compare-damage-report-impulse.cpp'
    implementation, provider_sha = driver_source(compared, vehicle)
    driver.write_text(implementation)
    compilers, commands = {}, []
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-Iinclude', '-Isrc', str(driver), NORMALIZER, '-o', str(binary)]
        subprocess.run(command, cwd=contact.ROOT, check=True)
        compilers[compiler] = subprocess.check_output([binary, fixture], text=True).strip()
        commands.append(command)
        print(compilers[compiler], flush=True)

    assert all(contact.sha((contact.ROOT / path).read_bytes()) == pin for path, pin in pins.items())
    owner = engine.function(continuation.strip(compared, check_raw=False),
                            'static void run_dac40(ObservedDamageState &s) {')
    before, rest = owner.split(impulse.WRAPPER, 1)
    archive, after = rest.split(impulse.REFERENCE_END, 1)
    digest = lambda value: contact.sha(value.encode())
    receipt = dict(passed=True, original_ranges=RANGES, compilers=compilers, commands=commands, source_pins=pins,
                   candidate_sha256=digest(candidate), canonical_baseline_sha256=digest(preimage),
                   raw_owner_sha256=digest(before + archive + after), preceding_report_sha256=digest(before),
                   archived_impulse_sha256=digest(archive), untreated_continuation_sha256=digest(after),
                   paired_normalizer_source_sha256=provider_sha,
                   native_tu15_normalizer_scope='Guarded bridge and real resident arithmetic on owned test extents',
                   production=production,
                   reference_cpu='hardware Linux IA-32', retained_large_artifacts=[], scratch=str(scratch),
                   cases=[{key: value for key, value in row.items() if key != 'banks'} for row in rows])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(receipt, indent=2) + '\n')


if __name__ == '__main__':
    main()
