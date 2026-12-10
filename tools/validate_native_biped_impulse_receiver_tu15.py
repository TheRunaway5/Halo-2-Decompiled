#!/usr/bin/env python3
"""Compare the composed Marine impulse caller and native receiver frames."""

import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

import native_biped_attached_impulse_replacements as attached
import native_biped_impulse_component_replacements as component
import native_biped_impulse_selection_replacements as selection
import native_biped_impulse_body_replacements as body
import native_biped_impulse_mass_replacements as mass
import native_biped_impulse_receiver_replacements as binding
import validate_native_damage_impulse_delivery_tu15 as caller


amount, contact, impact, engine = caller.amount, caller.contact, caller.impact, caller.engine
report, reference, setup, attribution = caller.report, caller.reference, caller.setup, caller.attribution
WORLD = 'src/physics/physics_live_world_tu15.cpp'
SOURCES = (binding.UNIT, binding.HEADER, attached.HEADER, component.HEADER, selection.HEADER, body.HEADER, mass.HEADER,
           body.ACTIVATION_KEYS, WORLD, 'cmake/DeathCycle.cmake',
           'tools/generate_death_cycle_runtime_tu15.py', 'tools/native_biped_impulse_receiver_replacements.py',
           'tools/validate_native_biped_impulse_receiver_tu15.py', *caller.SOURCES)
PARENT, CHILD, ATTACHED, END = 0xb98b0, 0x1cd7f0, 0xbcfb0, caller.RETURN
RANGES = (
    (PARENT, 0xb98e4, 0x1140, 'aee7563d12be3673ac88bac426e28b7f5d4fc6ac354708d57f33233008b029fc',
     'b38d20332815cad4fe3783c9983376fe6375d96080766557468ae78cb084c50a'),
    (0xb994b, 0xb9951, 0x1140, 'cb221bf5312852b246413c3c138795e2d1c7ac1c7825a4aa0215d3aaf0201bf2',
     'cb221bf5312852b246413c3c138795e2d1c7ac1c7825a4aa0215d3aaf0201bf2'),
    (CHILD, 0x1cd82b, 0x5270, 'acc2d6fb552261c5bf6053602dd65ee76341e09c8fd0c3cb07bcda71c4fb38bb',
     '89887641eb99ab06843c8c9a0cd56b3df14d0f39361883787f6dc58d4df348c4'),
    (0x1cdb48, 0x1cdb54, 0x5270, '16ed3849870936a0cc53b72c82e8f110a111f95c398f8302ad2e0c95bec09be0',
     '16ed3849870936a0cc53b72c82e8f110a111f95c398f8302ad2e0c95bec09be0'),
    (0x1cd82b, 0x1cd833, 0x5270, '08be69ae43d2fa9dd79644b3ef1c47b366fe82f4b9002c1bdf64f070c4aee100',
     'e94bf02e610aebf18508245b577fe8fe52894cefec23bcc1421b6ac3cb514f36'),
)


def select(actual, profile):
    if profile == 'tu15':
        return actual
    for begin, end, shift, *_ in RANGES:
        if begin <= actual < end:
            return actual - shift
    return caller.select(actual, profile)


def capture(cpu, image, code, stock, profile, seed, attached, models, donors, difficulty):
    name = 'declared_attached_dependency' if attached else f'authored_marine_return_{seed}'
    caller.prior.capture(cpu, image, code, stock, profile, seed, name, None, models, donors, difficulty)
    source = lambda pc: select(pc, profile)
    regs = cpu.registers()
    sp = regs.rsp
    assert regs.rip == source(caller.ENTRY)
    object_table = 0x4ecbd0 if profile == 'tu15' else 0x4e78d0
    pool = contact.word(cpu, object_table)
    rows = contact.word(cpu, pool + 0x44)
    receiver = contact.word(cpu, rows + (setup.VICTIM & 0xffff) * 12 + 8)
    assert receiver
    assert contact.word(cpu, receiver + 0xb4) == 0xffffffff
    mutation = None
    if attached:
        selected = contact.word(cpu, rows + (impact.UNIT_DATUM & 0xffff) * 12 + 8)
        assert selected and selected != receiver
        mutation = [receiver + 0xb4, impact.words(impact.UNIT_DATUM).hex()]

    final_pc = ATTACHED if attached else source(END)
    watched = (caller.BIPED, caller.ORIGIN, PARENT, CHILD)
    spans = [(source(start), source(start) + end - start) for start, end, *_ in (*RANGES, *caller.RANGES)]
    flags = report.body_stage.force
    before = contact.frame(cpu, regs)
    entries, sites, reads, stores, handoffs = [], [], [], [], {}
    origin = None
    while regs.rip != final_pc:
        pc = regs.rip
        assert len(sites) < 260 and any(start <= pc < end for start, end in spans), (name, profile, hex(pc))
        if pc in [source(site) for site in watched]:
            entries.append((pc, contact.frame(cpu, regs)))
        if pc == source(caller.ORIGIN):
            assert regs.rax == setup.VICTIM and contact.word(cpu, regs.rsp) == source(caller.ORIGIN_RETURN)
            origin = dict(before=contact.frame(cpu, regs), location=regs.rsi, return_address=source(caller.ORIGIN_RETURN))
        elif origin and pc == origin['return_address']:
            origin.update(after=contact.frame(cpu, regs), value=cpu.read(origin['location'], 12).hex())
        elif pc == source(PARENT):
            words = [contact.word(cpu, regs.rsp + offset) for offset in range(0, 24, 4)]
            assert words[:4] == [source(0xe0e3e), setup.VICTIM, 0xffffffff, origin['location']]
            handoffs['parent'] = dict(entry=pc, stack=regs.rsp, words=words)
        elif pc == source(CHILD):
            words = [contact.word(cpu, regs.rsp + offset) for offset in range(0, 36, 4)]
            parent = handoffs['parent']
            parent_sp = parent['stack']
            assert words == [source(0xb98e0), *parent['words'][1:], parent_sp + 0x14, parent_sp - 0x18, parent_sp - 0xc]
            handoffs['child'] = dict(entry=pc, stack=regs.rsp, words=words)
            if mutation:
                cpu.write(mutation[0], bytes.fromhex(mutation[1]))
        elif pc == source(0xb98e0):
            assert regs.rax & 0xff == 0 and regs.rsp == handoffs['parent']['stack'] - 0x18
        op = code.at(pc)
        sites.append(pc)
        reads.extend([pc, address, width, cpu.read(address, width).hex()] for address, width in report.read_operands(op, regs))
        pending = [(address, width, cpu.read(address, width).hex()) for address, width in contact.destinations(op, regs)]
        regs = impact.step(cpu, regs, code)
        stores.extend([pc, address, old, cpu.read(address, width).hex()] for address, width, old in pending)

    assert [pc for pc, _ in entries] == list(map(source, watched))
    if attached:
        assert regs.rcx == setup.VICTIM and contact.word(cpu, regs.rsp) == 0x1cd833
        handoffs['attached'] = dict(entry=regs.rip, resume=0x1cd833, dependency=impact.UNIT_DATUM)
    else:
        assert regs.rsp == sp and origin['value'] == '000000000000000000000000'
        assert any(site == source(0x1cdb51) for site in sites) and any(site == source(0xb994e) for site in sites)
        handoffs['composed_parent_return'] = final_pc
    after = contact.frame(cpu, regs)
    accesses = [(address, address + width) for _, address, width, _ in reads]
    accesses.extend((address, address + len(bytes.fromhex(old))) for _, address, old, _ in stores)
    extents = caller.compact_extents(accesses)
    final = {start: cpu.read(start, end - start) for start, end in extents}
    for _, address, old, _ in reversed(stores):
        cpu.write(address, bytes.fromhex(old))
    if mutation:
        cpu.write(mutation[0], impact.words(0xffffffff))
    banks = [[start, cpu.read(start, end - start).hex(), final[start].hex()] for start, end in extents]
    return dict(name=name, profile=profile, entry=source(caller.ENTRY), exit=final_pc, before=before, after=after,
                flags_mask=flags.FLAGS_DEFINED, sites=sites, reads=reads, stores=stores, banks=banks,
                entries=entries, entry_flags_masks=[flags.FLAGS_NO_AUXILIARY] * len(entries), origin=origin,
                handoffs=handoffs, declared_mutation_at_child=mutation)


def capture_all(scratch):
    stock, models = report.local.stock_damage_reference(), setup.authored_models()
    donors, difficulty = report.body_stage.force.ancestor.authored_donors(), report.body_stage.force.authored_difficulty()
    rows = []
    for profile, image in attribution.authenticate().items():
        code = contact._Code(image, '.text')
        reference.authenticate(image, code, profile)
        for start, end, _, old, new in (*RANGES, *caller.RANGES):
            assert contact.sha(image.read(select(start, profile), end - start)) == (new if profile == 'tu15' else old)
        for site, target in ((0xe0e39, PARENT), (0xb98db, CHILD)):
            assert code.at(select(site, profile)).operands[0].imm == select(target, profile)
        assert code.at(select(0x1cd82e, profile)).operands[0].imm == (ATTACHED if profile == 'tu15' else 0xbbe70)
        regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *setup.REGIONS, (0x80513000, 0x2000)]
        elf = scratch / f'original-biped-impulse-receiver-{profile}.elf'
        with contact.OriginalAudioCpu(image, elf, 0x27f, 0x1f80, regions, source_bank_bytes=0x20000) as cpu:
            rows.extend(capture(cpu, image, code, stock, profile, seed, False, models, donors, difficulty)
                        for seed in (0, 1))
            if profile == 'tu15':
                rows.append(capture(cpu, image, code, stock, profile, 0, True, models, donors, difficulty))
    return rows


def qualify_route(death, world):
    entries = engine.source_line(death, 'bool source_death_cycle_runtime_tu15_owns_entry(')
    assert all(f'case 0x{entry:x}u:' in entries and f'case 0x{entry:x}u:run_{entry:x}(s);break;' in death
               for entry in (PARENT, CHILD))
    assert world.index('if(source_death_cycle_runtime_tu15_owns_entry(c.target))') < world.rindex(
        'source_run_physics_live_support_tu15(m,c.target,a,fp,services(),o);return;')
    assert 'source_run_death_cycle_runtime_tu15(m,c.target,a,fp,services(),o);return;' in world
    assert 'target_sources(halo2_systems PRIVATE ' + binding.UNIT in Path('cmake/DeathCycle.cmake').read_text()


def driver_source(damage, death):
    driver = caller.driver_source(damage)
    driver = '#include "' + binding.HEADER.removeprefix('src/') + '"\n' + driver
    for extension in (attached, component, selection, body, mass):
        if extension.INCLUDE in death:
            driver = extension.INCLUDE + driver
    parent = engine.function(death, 'static void run_b98b0(WorldState &s) {')
    child = engine.function(death, 'static void run_1cd7f0(WorldState &s) {')
    assert all(block.bound + binding.REFERENCE in parent + child for block in binding.SLICES)
    selected = engine.source_line(death, 'std::uint32_t selected(').replace('selected(', 'selected_in_death_cycle(', 1)
    bodies = '\n\n'.join(body.replace('WorldState &s', 'ObservedDamageState &s', 1).replace(
        'selected(', 'selected_in_death_cycle(') for body in (child, parent))
    # These existing attached continuations are outside this comparison.
    later = ('1d9f10', '186ad0', '1d9410', '1d9360')
    declines = '\n'.join(f'void run_{key}(ObservedDamageState &) {{ throw std::runtime_error("Unreached {key}"); }}'
                         for key in later)
    entry = '''
static void run_b98b0(ObservedDamageState &s);
'''
    original = '    if (!tail && site == 0xdff19u && target == selected(0xb8770u, s.image)) throw Handoff{target};'
    updated = '''    if (!tail && ((site == 0xdff19u && target == selected(0xb8770u, s.image)) ||
                   (site == 0x1cd82eu && target == 0xbcfb0u))) {
        s.required(site, target, false);
        return;
    }'''
    assert driver.count(original) == 1
    driver = driver.replace('struct Handoff', entry + '\nstruct Handoff', 1).replace(original, updated, 1)
    driver = driver.replace('static void run_bacc0(ObservedDamageState &s) {',
                            '\n' + selected + '\n' + declines + '\n' + bodies +
                            '\n\nstatic void run_bacc0(ObservedDamageState &s) {', 1)
    spans = '\n'.join(f'    if (actual >= 0x{start:x}u && actual < 0x{end:x}u) return actual;'
                      for start, end, *_ in RANGES)
    driver = driver.replace('std::uint32_t canonical_site(std::uint32_t actual) {',
                            'std::uint32_t canonical_site(std::uint32_t actual) {\n' + spans, 1)
    driver = driver.replace('    services.instruction = [&](auto site) {\n', '''    services.instruction = [&](auto site) {
        const auto &mutation = row.at("declared_mutation_at_child");
        if (site == 0x1cd7f0u && !mutation.is_null()) memory.write(mutation.at(0), unhex(mutation.at(1)));
''', 1)
    driver = driver.replace('    std::size_t entry_index = 0;',
                            '    auto *observed_state = &state;\n    std::size_t entry_index = 0;', 1)
    driver = driver.replace('check_frame(state.save(), entries[entry_index][1]',
                            'check_frame(observed_state->save(), entries[entry_index][1]', 1)
    driver = driver.replace('    const auto continuation = run_impulse_delivery(state);', '''
    services.required_owner = [&](auto &bank, const auto &call, auto &abi, const auto &observer) {
        if (!call.tail && call.instruction == 0x1cd82eu && call.target == 0xbcfb0u) throw Handoff{call.target};
        if (call.tail || call.instruction != 0xdff19u || call.target != ::selected(0xb8770u, image))
            throw std::runtime_error("Unexpected DeathCycle owner dispatch");
        ObservedDamageState nested{bank, observer, services, image};
        nested.load(abi);
        observed_state = &nested;
        try { run_b98b0(nested); }
        catch (...) { observed_state = &state; abi = nested.save(); throw; }
        observed_state = &state;
        abi = nested.save();
    };
    const auto continuation = run_impulse_delivery(state);''', 1)
    return driver.replace('with the paired origin owner and biped delivery boundary',
                          'through composed biped returns and the attached dependency handoff')


def selected_death_cycle(source, scratch):
    destination = scratch / Path(binding.UNIT).name
    command = [sys.executable, impact.SPECIALIZER, '--source', binding.UNIT, '--output', str(destination)]
    subprocess.run(command, cwd=contact.ROOT, check=True, stdout=subprocess.DEVNULL)
    selected = destination.read_text()
    manifest = json.loads(destination.with_suffix('.operands.json').read_text())
    assert manifest['canonical_sha256'] == contact.sha(source.encode())
    assert manifest['specialized_sha256'] == contact.sha(selected.encode())
    return selected, dict(canonical_sha256=manifest['canonical_sha256'],
                          specialized_sha256=manifest['specialized_sha256'], command=command)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = SOURCES + ((impact.SPECIALIZER, 'tools/native_frame_misc_replacements.py') if args.production else ())
    pins = {path: contact.sha((contact.ROOT / path).read_bytes()) for path in sources}
    installed = Path(binding.UNIT).read_text()
    death = binding.install(installed)
    assert (death == installed) == args.production and binding.strip(death) == binding.strip(installed)
    qualify_route(death, Path(WORLD).read_text())
    damage = Path(caller.UNIT).read_text()
    damage, production = amount.selected_source(damage, scratch) if args.production else (damage, None)
    receiver, receiver_production = selected_death_cycle(death, scratch) if args.production else (death, None)
    rows = capture_all(scratch)
    fixture = scratch / 'biped-impulse-receiver.json'
    fixture.write_text(json.dumps(rows))
    driver = scratch / 'compare-biped-impulse-receiver.cpp'
    driver.write_text(driver_source(damage, receiver))
    compilers, commands = {}, []
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-Iinclude', '-Isrc',
                   str(driver), caller.WEAPON, body.ACTIVATION_KEYS, '-o', str(binary)]
        subprocess.run(command, cwd=contact.ROOT, check=True)
        compilers[compiler] = subprocess.check_output([binary, fixture], text=True).strip()
        commands.append(command)
        print(compilers[compiler], flush=True)

    mutable_inputs = (WORLD, impact.SPECIALIZER, 'tools/native_frame_misc_replacements.py')
    assert all(contact.sha((contact.ROOT / path).read_bytes()) == pin for path, pin in pins.items()
               if path not in mutable_inputs)
    qualify_route(death, Path(WORLD).read_text())
    receipt = dict(passed=True, compilers=compilers, commands=commands, source_pins=pins, production_damage=production,
                   production_receiver=receiver_production,
                   death_cycle_sha256=contact.sha(death.encode()), original_death_cycle_sha256=contact.sha(binding.strip(death).encode()),
                   original_ranges=RANGES, nested_pc_domain='actual selected image PCs inside the receiver owner',
                   original_cpu='hardware Linux IA-32', scratch=str(scratch), retained_large_artifacts=[],
                   cases=[{key: val for key, val in row.items() if key != 'banks'} for row in rows])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(receipt, indent=2) + '\n')


if __name__ == '__main__':
    main()
