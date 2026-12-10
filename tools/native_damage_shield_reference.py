#!/usr/bin/env python3
"""Capture original post-expansion shield changes and bounded death processing."""

import argparse
from dataclasses import dataclass
import json
import os
from pathlib import Path
import struct

import native_damage_ancestor_amount_reference as ancestor
import native_damage_expansion_reference as expansion


setup, engine, impact, contact = expansion.setup, expansion.engine, expansion.impact, expansion.contact
attribution, local = expansion.attribution, expansion.local
ENTRY, CONTINUE = 0xda55e, 0xda5d7
SHIELD, DEATH, NOTIFY, REP = 0xd8fc0, 0xd8d50, 0xbaba0, 0xd8da2
RANGES = (
    (ENTRY, CONTINUE, 0xf50, 'ae366feb9a9ab217534b6cbf95fecc614ed916e4679f7e07be29791ee220c4ec',
     'ae366feb9a9ab217534b6cbf95fecc614ed916e4679f7e07be29791ee220c4ec'),
    (SHIELD, 0xd903c, 0xf50, '3cf14ae33376b1b5d5a8cb9c47938c557f66db80a4f285974edc60af9ad9510f',
     'ed26903f67357a49b350d63d52dcb7a9f6347c1e93ae21634197fcdfdfee7b66'),
    (DEATH, 0xd8fb2, 0xf50, 'd19fbe3d548aba653e47ae0f88905f268605c4f0a8b8b1d09bbb6f72cb3bd1e5',
     '3352b75a30ba6859a4947b9c5e4800cae9ae3b5a000a38a5b42dc9ef0156db2c'),
    (NOTIFY, 0xbabf6, 0x1140, '0ab4840388e36837efcdca17902c0f59378ec7a37bef6b6782baa881d747f39a',
     'c1db94145cf2b4190992e5984cbf7b4b326fc7bb5a961d0367d7c3f2359f5291'),
)


@dataclass(frozen=True)
class Case:
    name: str
    donor: str = 'marine'
    guard: str | None = None
    flags: int = 1


CASES = (
    Case('authored_marine_expansion_mode4_death'),
    Case('authored_chief_expansion_mode4_death_with_high_request_flags', donor='chief', flags=0xa5a58081),
    Case('declared_model_bit_seven_blocks_expansion', guard='model'),
    Case('declared_receiver_bit_fourteen_blocks_expansion', guard='protected'),
    Case('original_direction_declines_expansion', guard='no_expansion'),
    Case('declared_receiver_already_dead_blocks_expansion', guard='dead'),
)

GUARDS = {'model': 0xda565, 'protected': 0xda57a, 'no_expansion': 0xda57e, 'dead': 0xda585}


def select(actual, profile):
    if profile == 'tu15':
        return actual
    for start, end, shift, *_ in RANGES:
        if start <= actual < end:
            return actual - shift
    return actual - 0xf50


def authenticate(image, code, profile):
    ancestor.authenticate(image, code, profile)
    for start, end, _, old_pin, new_pin in RANGES:
        assert contact.sha(image.read(select(start, profile), end - start)) == (new_pin if profile == 'tu15' else old_pin)
    for pc, target in ((0xda59e, SHIELD), (0xda5c3, DEATH), (0xd8d92, NOTIFY), (0xd8ea3, SHIELD)):
        assert code.at(select(pc, profile)).operands[0].imm == select(target, profile)
    for pc in GUARDS.values():
        assert code.at(select(pc, profile)).operands[0].imm == select(CONTINUE, profile)
    assert code.at(select(REP, profile)).mnemonic == 'rep stosd'


def prepare(cpu, image, code, stock, profile, seed, case, models):
    expands = case.guard != 'no_expansion'
    prior = expansion.Case(case.name, donor=case.donor, direction='positive' if expands else 'zero', expands=expands)
    _, sizes, request = expansion.prepare(cpu, image, code, stock, profile, seed, prior, models)
    regs = impact.run_until(cpu, select(ENTRY, profile))
    sp = regs.rsp
    assert (regs.rbx & 0xff) == int(expands) and regs.rbp == request, (case.name, profile, regs.rbx)
    assert contact.word(cpu, sp + 0x18) == contact.PARENT
    assert contact.word(cpu, sp + 0x1c) == 0 and contact.word(cpu, sp + 0x70) == setup.VICTIM
    assert cpu.read(request + 0x84, 1) == bytes([0xb5 if expands else expansion.RESULT_BYTE])

    model_info = contact.word(cpu, sp + 0x24)
    assert model_info == setup.DONORS[case.donor].info
    assert contact.word(cpu, model_info) == setup.DONORS[case.donor].flags
    if case.guard == 'model':
        cpu.write(model_info, bytes([setup.DONORS[case.donor].flags | 0x80]))

    # These declared runtime fields select the prebroken shield and mode-4
    # death routes while the original expansion supplies BL and the live frame.
    receiver_flags = 0x1008 | {'protected': 0x4000, 'dead': 4}.get(case.guard, 0)
    cpu.write(contact.PARENT + 0x10a, struct.pack('<H', receiver_flags))
    cpu.write(contact.PARENT + 0xd4, impact.words(local.NONE))
    cpu.write(contact.PARENT + 0xec, struct.pack('<ff', 7.25, 13.5))
    cpu.write(request + 4, impact.words(case.flags))
    options_cell = engine.PROFILES[profile].options_cell
    assert contact.word(cpu, options_cell) == engine.OPTIONS
    cpu.write(engine.OPTIONS + 0xc, b'\x04')
    row = impact.OBJECT_ROWS + (setup.VICTIM & 0xffff) * 12
    assert cpu.read(row + 2, 1)[0] & 0x40 == 0
    return regs, sizes, request, receiver_flags


def capture(cpu, image, code, stock, profile, seed, case, models):
    regs, sizes, request, receiver_flags = prepare(cpu, image, code, stock, profile, seed, case, models)
    before = contact.frame(cpu, regs)
    initial = {address: cpu.read(address, size) for address, size in sizes.items()}
    sp = regs.rsp
    saved_flags = contact.word(cpu, sp + 0x64)
    death_sp = sp - 0x14
    repeat_start = death_sp - 0x60 + 0x2c
    death_flags = (case.flags >> 7) ^ 0xff
    death_flags &= 0xffffff01
    spans = [(select(start, profile), select(start, profile) + end - start) for start, end, *_ in RANGES]
    entries, sites, reads, stores = [], [], [], []

    def source(pc):
        return select(pc, profile)

    while regs.rip != source(CONTINUE):
        pc = regs.rip
        assert len(sites) < 200 and any(start <= pc < end for start, end in spans), (case.name, hex(pc))
        if pc == source(SHIELD):
            assert regs.rdi == setup.VICTIM
            expected_return = 0xda5a3 if not entries else 0xd8ea8
            assert contact.word(cpu, regs.rsp) == source(expected_return)
            assert contact.word(cpu, contact.PARENT + 0xf0) == 0
            entries.append((pc, contact.frame(cpu, regs)))
        elif pc == source(DEATH):
            assert regs.rsp == death_sp
            assert cpu.read(regs.rsp, 20) == impact.words(source(0xda5c8), setup.VICTIM, request + 8, death_flags, 0)
            assert contact.word(cpu, contact.PARENT + 0xec) == 0
            entries.append((pc, contact.frame(cpu, regs)))
        elif pc == source(NOTIFY):
            assert regs.rsi == setup.VICTIM and contact.word(cpu, regs.rsp) == source(0xd8d97)
            assert cpu.read(contact.PARENT + 0x10a, 2) == struct.pack('<H', receiver_flags | 4)
            entries.append((pc, contact.frame(cpu, regs)))
        if pc == source(REP):
            assert 1 <= regs.rcx <= 13 and regs.rdi == repeat_start + 4 * (13 - regs.rcx) and regs.rax == 0
        op = code.at(pc)
        assert cpu.read(pc, op.size) == op.bytes
        sites.append(pc)
        operands = [] if pc == source(REP) else attribution.read_operands(op, regs)
        reads.extend([pc, address, size, cpu.read(address, size).hex()] for address, size in operands)
        destinations = [(regs.rdi, 4)] if pc == source(REP) else contact.destinations(op, regs)
        pending = [(address, size, cpu.read(address, size).hex()) for address, size in destinations]
        regs = impact.step(cpu, regs, code)
        stores.extend([pc, address, old, cpu.read(address, size).hex()] for address, size, old in pending)

    assert regs.rsp == sp
    body_sites = (source(0xda596), source(0xda5a6), source(0xd8d8a), source(0xda5d3))
    updates = [row for row in stores if row[0] in body_sites]
    repeat_stores = [row for row in stores if row[0] == source(REP)]
    if case.guard:
        assert sites[-1] == source(GUARDS[case.guard])
        assert not (entries or stores)
        assert cpu.read(contact.PARENT + 0xec, 8) == struct.pack('<ff', 7.25, 13.5)
        assert contact.word(cpu, sp + 0x64) == saved_flags
    else:
        assert [pc for pc, _ in entries] == [source(pc) for pc in (SHIELD, DEATH, NOTIFY, SHIELD)]
        assert [(address, new) for _, address, _, new in repeat_stores] == [
            (repeat_start + 4 * i, '00000000') for i in range(13)]
        assert updates == [
            [body_sites[0], contact.PARENT + 0xf0, struct.pack('<f', 13.5).hex(), '00000000'],
            [body_sites[1], contact.PARENT + 0xec, struct.pack('<f', 7.25).hex(), '00000000'],
            [body_sites[2], contact.PARENT + 0x10a, f'{receiver_flags & 0xff:02x}', f'{(receiver_flags | 4) & 0xff:02x}'],
            [body_sites[3], sp + 0x64, impact.words(saved_flags).hex(), impact.words(saved_flags | 0x41).hex()],
        ]
        assert cpu.read(contact.PARENT + 0x10a, 2) == struct.pack('<H', receiver_flags | 4)
        assert cpu.read(contact.PARENT + 0xec, 8) == bytes(8)
        assert contact.word(cpu, sp + 0x64) == saved_flags | 0x41
    for pc, address, size, _ in reads:
        assert any(at <= address and address + size <= at + length for at, length in sizes.items()), (
            case.name, hex(pc), hex(address), size)
    return dict(name=case.name, profile=profile, entry=source(ENTRY), exit=regs.rip,
                before=before, after=contact.frame(cpu, regs), reads=reads, stores=stores, sites=sites, entries=entries,
                banks=[[address, raw.hex(), cpu.read(address, len(raw)).hex()] for address, raw in initial.items()])


def capture_all(scratch, cases=CASES):
    stock, models = local.stock_damage_reference(), setup.authored_models()
    rows = []
    for profile, image in attribution.authenticate().items():
        code = contact._Code(image, '.text')
        authenticate(image, code, profile)
        regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *setup.REGIONS]
        path = scratch / f'original-damage-shield-{profile}.elf'
        with contact.OriginalAudioCpu(image, path, 0x27f, 0x1f80, regions, source_bank_bytes=0x20000) as cpu:
            rows.extend(capture(cpu, image, code, stock, profile, seed, case, models) for seed, case in enumerate(cases))
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    rows = capture_all(scratch)
    (scratch / 'damage-shield.json').write_text(json.dumps(rows))
    repeat_sites = {select(REP, profile) for profile in attribution.PROFILE}
    report = dict(passed=True, original_ranges=RANGES, reference_cpu='hardware Linux IA-32',
                  image_sha256={profile: info[1] for profile, info in attribution.PROFILE.items()},
                  source_sha256=contact.sha(Path(__file__).read_bytes()), scratch=str(scratch), retained_large_artifacts=[],
                  cairo_sha256=setup.CAIRO_PIN,
                  declared_controls=[
                      'The original expansion computes the selected BL and request result before DA55E.',
                      'The stage fixture selects mode 4, sets the prebroken shield bit, and supplies a NONE child datum.',
                      'Controlled receiver amounts, request flags, model and receiver guard bits vary at DA55E.',
                  ],
                  cases=[dict(name=row['name'], profile=row['profile'], entry=row['entry'], exit=row['exit'],
                              entries=[entry for entry, _ in row['entries']], instructions=len(row['sites']),
                              repeat_writes=sum(pc in repeat_sites for pc, *_ in row['stores']),
                              reads=len(row['reads']), stores=len(row['stores'])) for row in rows])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(f'{len(rows)} original damage shield exits captured', flush=True)


if __name__ == '__main__':
    main()
