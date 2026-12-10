#!/usr/bin/env python3
"""Capture the original nonprimary shield lane on a real ancestor frame."""

import argparse
from dataclasses import dataclass
import json
import os
from pathlib import Path
import struct
import subprocess

import native_damage_force_reference as force


setup, engine, contact = force.setup, force.engine, force.contact
impact, attribution, local = force.impact, force.attribution, force.local
ENTRY, CONTINUE, RANGES = force.ENTRY, force.CONTINUE, force.RANGES
SHIELD_DAMAGE = force.SHIELD_DAMAGE
select = force.select


@dataclass(frozen=True)
class Case:
    name: str
    primary: str
    target: str
    final_gate: int
    primary_bit_six: bool = False


CASES = (
    Case('chief_ancestor_passes_both_shield_lanes', 'marine', 'chief', 0xda62e),
    Case('primary_model_disables_nonprimary_shield_lane', 'marine', 'chief', 0xda617, primary_bit_six=True),
    Case('marine_ancestor_model_disables_nonprimary_shield_lane', 'chief', 'marine', 0xda61c),
)


def prepare(cpu, image, code, stock, profile, seed, case, models):
    prior = setup.Case(case.name, donor=case.primary, ancestor=True)
    _, sizes, request = setup.prepare(cpu, image, code, stock, profile, seed, prior, models)
    primary, model = setup.DONORS[case.primary], setup.DONORS[case.target]
    assert contact.word(cpu, primary.info) == primary.flags
    if case.primary_bit_six:
        cpu.write(primary.info, bytes([primary.flags | 0x40]))
    for datum, (address, raw, payload) in zip((model.tag, model.model), models[case.target], strict=True):
        setup.mount(cpu, sizes, impact.TAGS + (datum & 0xffff) * 0x10, raw)
        setup.mount(cpu, sizes, address, payload)

    body = setup.ANCESTOR_BODY
    cpu.write(body, impact.words(model.tag))
    cpu.write(body + 0xaa, bytes(1))
    row = impact.OBJECT_ROWS + (setup.ANCESTOR & 0xffff) * 12
    cpu.write(row + 3, bytes(1))
    cpu.write(body + 0xe8, struct.pack('<f', 80.0))
    cpu.write(body + 0xf0, struct.pack('<f', 0.75))
    cpu.write(body + 0x10a, b'\x18')
    cpu.write(body + 0xd4, impact.words(local.NONE))

    regs = impact.run_until(cpu, select(ENTRY, profile))
    sp = regs.rsp
    assert regs.rbp == request and regs.rdi == 1 and regs.rsi == model.info
    assert cpu.read(sp + 0x16, 1) == bytes([int(not case.primary_bit_six)])
    assert contact.word(cpu, regs.rsi) == model.flags
    assert contact.word(cpu, sp + 0x18) == body and contact.word(cpu, sp + 0x1c) == 1
    assert contact.word(cpu, sp + 0x38) == model.info
    assert cpu.read(sp + 0x70, 8) == impact.words(setup.VICTIM, setup.ANCESTOR)
    assert contact.word(cpu, body) == model.tag
    assert cpu.read(request + 4, 1) == b'\x00'
    cpu.write(engine.OPTIONS + 0xc, b'\x04')
    zero = engine.PROFILES[profile].literals[1]
    assert cpu.read(zero, 4) == image.read(zero, 4) == bytes(4)
    sizes[zero] = 4
    return regs, sizes, request


def capture(cpu, image, code, stock, profile, seed, case, models):
    regs, sizes, request = prepare(cpu, image, code, stock, profile, seed, case, models)
    before = contact.frame(cpu, regs)
    initial = {address: cpu.read(address, size) for address, size in sizes.items()}
    sp = regs.rsp
    amount = cpu.read(sp + 0x50, 4)
    assert struct.unpack('<f', amount)[0] > 0.0
    spans = [(select(start, profile), select(start, profile) + end - start) for start, end, *_ in RANGES[:2]]
    entries, sites, reads, stores = [], [], [], []

    def source(pc):
        return select(pc, profile)

    while regs.rip != source(CONTINUE):
        pc = regs.rip
        assert len(sites) < 100 and any(start <= pc < end for start, end in spans), (case.name, profile, hex(pc))
        if pc == source(SHIELD_DAMAGE):
            expected = impact.words(source(0xda633), setup.ANCESTOR, contact.word(cpu, sp + 0x20), request, sp + 0x34)
            assert cpu.read(regs.rsp, len(expected)) == expected
            assert contact.word(cpu, setup.ANCESTOR_BODY) == setup.DONORS[case.target].tag
            entries.append((pc, contact.frame(cpu, regs)))
        op = code.at(pc)
        assert cpu.read(pc, op.size) == op.bytes
        sites.append(pc)
        for address, size in attribution.read_operands(op, regs):
            assert any(at <= address and address + size <= at + length for at, length in sizes.items()), (
                case.name, profile, hex(pc), hex(address), size)
            reads.append([pc, address, size, cpu.read(address, size).hex()])
        pending = [(address, size, cpu.read(address, size).hex())
                   for address, size in contact.destinations(op, regs)]
        regs = impact.step(cpu, regs, code)
        stores.extend([pc, address, old, cpu.read(address, size).hex()] for address, size, old in pending)

    assert regs.rsp == sp and regs.rdi == 1
    gates = {source(site) for site in (0xda617, 0xda61c, 0xda62e)}
    assert [pc for pc in sites if pc in gates][-1] == source(case.final_gate)
    applied = case.final_gate == 0xda62e
    assert [pc for pc, _ in entries] == ([source(SHIELD_DAMAGE)] if applied else [])
    if applied:
        assert [write for write in stores if write[1] == sp + 0x50] == [
            [source(0xdb9c3), sp + 0x50, amount.hex(), '00000000']]
    else:
        assert not stores and cpu.read(sp + 0x50, 4) == amount
    return dict(name=case.name, profile=profile, entry=source(ENTRY), exit=regs.rip, flags_mask=force.FLAGS_DEFINED,
                before=before, after=contact.frame(cpu, regs), reads=reads, stores=stores, sites=sites, entries=entries,
                entry_flags_masks=[force.FLAGS_NO_AUXILIARY for _ in entries],
                banks=[[address, raw.hex(), cpu.read(address, len(raw)).hex()] for address, raw in initial.items()])


def capture_all(scratch, cases=CASES):
    stock, models = local.stock_damage_reference(), setup.authored_models()
    rows = []
    for profile, image in attribution.authenticate().items():
        code = contact._Code(image, '.text')
        force.authenticate(image, code, profile)
        regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *setup.REGIONS]
        path = scratch / f'original-damage-force-ancestor-{profile}.elf'
        with contact.OriginalAudioCpu(image, path, 0x27f, 0x1f80, regions, source_bank_bytes=0x20000) as cpu:
            rows.extend(capture(cpu, image, code, stock, profile, seed, case, models) for seed, case in enumerate(cases))
    return rows


def verify_installed(scratch, fixture):
    import validate_native_damage_vitality_dispatch_tu15 as validator

    binding, amount = validator.binding, validator.amount
    helper = Path(__file__).resolve().relative_to(contact.ROOT).as_posix()
    sources = (helper, binding.UNIT, impact.SPECIALIZER, 'tools/native_frame_misc_replacements.py',
               *validator.SOURCES)
    pins = {path: contact.sha((contact.ROOT / path).read_bytes()) for path in dict.fromkeys(sources)}
    checked = (contact.ROOT / binding.UNIT).read_text()
    assert binding.install_vitality_dispatch(checked) == checked
    canonical = amount.canonical(checked)
    assert contact.sha(canonical.encode()) in amount.QUALIFIED_BASELINES
    support = (contact.ROOT / validator.support_path).read_text()
    compared, production = amount.selected_source(checked, scratch)
    driver = scratch / 'compare-damage-force-ancestor.cpp'
    driver.write_text(validator.driver_source(compared, support))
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
    return dict(compilers=compilers, commands=commands, source_pins=pins, production=production,
                driver_sha256=contact.sha(driver.read_bytes()), provider_sha256=validator.provider_sections(compared, support)[1],
                canonical_baseline_sha256=contact.sha(canonical.encode()))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    rows = capture_all(scratch)
    fixture = scratch / 'damage-force-ancestor.json'
    fixture.write_text(json.dumps(rows))
    report = dict(passed=True, original_ranges=RANGES, reference_cpu='hardware Linux IA-32',
                  image_sha256={profile: info[1] for profile, info in attribution.PROFILE.items()},
                  source_sha256=contact.sha(Path(__file__).read_bytes()), scratch=str(scratch), retained_large_artifacts=[],
                  cairo_sha256=setup.CAIRO_PIN,
                  declared_controls=[
                      'The original prefix processes a declared parent relation between archived Cairo tag identities.',
                      'One rejection case selects primary model bit six before the original lane flag is computed.',
                      'Mode 4 and prebroken receiver shield flags bound the actual callback to the verified route.',
                  ],
                  cases=[dict(name=row['name'], profile=row['profile'], entry=row['entry'], exit=row['exit'],
                              entries=[entry for entry, _ in row['entries']], flags_mask=row['flags_mask'],
                              entry_flags_masks=row['entry_flags_masks'], instructions=len(row['sites']),
                              reads=len(row['reads']), stores=len(row['stores'])) for row in rows])
    if args.production:
        report.update(verify_installed(scratch, fixture))
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(f'{len(rows)} original nonprimary shield lane exits captured', flush=True)


if __name__ == '__main__':
    main()
