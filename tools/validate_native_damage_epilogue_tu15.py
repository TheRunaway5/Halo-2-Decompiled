#!/usr/bin/env python3
"""Compare the installed damage return frame against both original images."""

import argparse
import json
import os
from pathlib import Path
import subprocess

import validate_native_damage_iteration_finish_tu15 as prior


binding, amount, contact, impact = prior.binding, prior.amount, prior.contact, prior.impact
reference, reporting = prior.reference, prior.reporting
setup, report, attribution = reference.setup, reference.report, reference.attribution
ENTRY, END, SHIFT = 0xda81c, 0xda828, 0xf50
ORIGINAL_SHA = 'c3e423cdf8ecca8ef095125df8f82e0d274c3a6ed329a7fae4c2a862b27ca19f'
SOURCES = (binding.EPILOGUE_HEADER, 'tools/validate_native_damage_epilogue_tu15.py', *prior.SOURCES)
CASES = (setup.Case('stock_weapon_last_lane'),
         setup.Case('stock_weapon_after_two_targets', ancestor=True),
         setup.Case('empty_target_list', empty=True))


def capture(cpu, image, code, stock, profile, seed, case, models):
    _, sizes, _ = setup.prepare(cpu, image, code, stock, profile, seed, case, models)
    entry = reference.select(ENTRY, profile)
    regs = impact.run_until(cpu, entry)
    sp = regs.rsp
    restored = [contact.word(cpu, sp + offset) for offset in (0, 4, 8)]
    resume = contact.word(cpu, sp + 0x100)
    initial = {address: cpu.read(address, size) for address, size in sizes.items()}
    before = contact.frame(cpu, regs)
    sites, reads = [], []
    while entry <= regs.rip < entry + END - ENTRY:
        pc = regs.rip
        op = code.at(pc)
        assert len(sites) < 5 and cpu.read(pc, op.size) == op.bytes and not contact.destinations(op, regs)
        sites.append(pc)
        for address, size in attribution.read_operands(op, regs):
            assert any(at <= address and address + size <= at + count for at, count in sizes.items())
            reads.append([pc, address, size, cpu.read(address, size).hex()])
        regs = impact.step(cpu, regs, code)
    assert sites == [entry + offset for offset in (0, 1, 2, 3, 9)]
    assert [row[1] for row in reads] == [sp, sp + 4, sp + 8, sp + 0x100]
    assert regs.rip == resume and regs.rsp == sp + 0x11c
    assert [regs.rdi, regs.rbp, regs.rbx] == restored and regs.rax == before['gp'][0]
    banks = [[address, raw.hex(), cpu.read(address, len(raw)).hex()] for address, raw in initial.items()]
    assert all(old == new for _, old, new in banks)
    return dict(name=case.name, profile=profile, entry=entry, exit=resume,
                flags_mask=report.body_stage.force.FLAGS_DEFINED, before=before, after=contact.frame(cpu, regs),
                reads=reads, stores=[], sites=sites, banks=banks, entries=[], entry_flags_masks=[])


def capture_all(scratch):
    stock, models = report.local.stock_damage_reference(), setup.authored_models()
    rows = []
    for profile, image in attribution.authenticate().items():
        code = contact._Code(image, '.text')
        reference.authenticate(image, code, profile)
        assert contact.sha(image.read(reference.select(ENTRY, profile), END - ENTRY)) == ORIGINAL_SHA
        regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *setup.REGIONS, (0x80513000, 0x2000)]
        path = scratch / f'original-damage-epilogue-{profile}.elf'
        with contact.OriginalAudioCpu(image, path, 0x27f, 0x1f80, regions, source_bank_bytes=0x20000) as cpu:
            rows.extend(capture(cpu, image, code, stock, profile, seed, case, models)
                        for seed, case in enumerate(CASES))
    return rows


def driver_source(source):
    observed = source.split(attribution.OBSERVER[0], 1)[1].split(attribution.OBSERVER[1], 1)[0]
    assert binding.owner(source)[0].count(binding.EPILOGUE) == 1
    active = binding.EPILOGUE.split('#if 0', 1)[0].removeprefix('Ld98cc:\n').removesuffix('    return;\n')
    active = active.replace('    native_tu15_damage_epilogue::', '    return native_tu15_damage_epilogue::', 1)
    prefix = reporting.COMPARE_PREFIX.replace(binding.REPORTING_SETUP_HEADER.removeprefix('src/'),
                                              binding.EPILOGUE_HEADER.removeprefix('src/'))
    tail = reporting.COMPARE_TAIL.replace('run_reporting_setup', 'run_epilogue').replace(
        'damage reporting setup', 'damage epilogue').replace('Damage reporting setup', 'Damage epilogue').replace(
        'across callers and the actual B9390 marking provider', 'across original return frames')
    run = ('\nstd::uint32_t run_epilogue(ObservedDamageState &s) {\n' + active + '}\n\n'
           'std::uint32_t canonical_site(std::uint32_t actual) {\n'
           f'    if (actual >= 0x{ENTRY:x}u && actual < 0x{END:x}u) return actual - 0x{SHIFT:x}u;\n'
           '    throw std::runtime_error("Unmapped original damage epilogue instruction");\n}\n')
    return prefix.replace('@OBSERVATIONS@', observed).replace('@PROVIDERS@', '') + run + tail


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--production', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = SOURCES + ((impact.SPECIALIZER, 'tools/native_frame_misc_replacements.py') if args.production else ())
    pins = {path: contact.sha((contact.ROOT / path).read_bytes()) for path in sources}
    checked = (contact.ROOT / binding.UNIT).read_text()
    candidate = binding.install_epilogue(checked)
    assert (candidate == checked) == args.production
    assert binding.strip(candidate) == binding.strip(checked) and binding.install_epilogue(candidate) == candidate
    preimage = amount.canonical(candidate)
    assert preimage == amount.canonical(checked) and contact.sha(preimage.encode()) in amount.QUALIFIED_BASELINES
    cases = capture_all(scratch)
    fixture = scratch / 'damage-epilogue.json'
    fixture.write_text(json.dumps(cases))
    compared, production = amount.selected_source(candidate, scratch) if args.production else (candidate, None)
    driver = scratch / 'compare-damage-epilogue.cpp'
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
    owner = binding.owner(compared)[0]
    prefix, remainder = owner.split(binding.EPILOGUE, 1)
    archive, tail = remainder.split(binding.REFERENCE_END, 1)
    digest = lambda value: contact.sha(value.encode())
    receipt = dict(passed=True, original_range=(ENTRY, END, SHIFT, ORIGINAL_SHA), compilers=compilers, commands=commands,
                   source_pins=pins, candidate_sha256=digest(candidate), canonical_baseline_sha256=digest(preimage),
                   amount_owner_sha256=digest(amount.binding.owner(compared)[0]), active_prefix_sha256=digest(prefix),
                   archived_epilogue_sha256=digest(archive), unchanged_tail_sha256=digest(tail), production=production,
                   reference_cpu='hardware Linux IA-32', retained_large_artifacts=[], scratch=str(scratch),
                   cases=[{key: value for key, value in row.items() if key != 'banks'} for row in cases])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(receipt, indent=2) + '\n')


if __name__ == '__main__':
    main()
