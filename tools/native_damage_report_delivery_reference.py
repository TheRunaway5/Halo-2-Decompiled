#!/usr/bin/env python3
"""Capture the original mode filter, report delivery and first live impulse."""

from dataclasses import dataclass
import struct

import native_damage_report_dispatch_reference as report


setup, contact, impact = report.setup, report.contact, report.impact
engine, attribution = report.engine, report.attribution
ENTRY, CONTINUE, DELIVERY, SIMULATION = 0xda7c6, 0xda7e7, 0xdbb90, 0xb2320
NORMALIZE, IMPULSE_RETURN = 0x30bd0, 0xdbea1
MODE_FILTER = 0xda7d2
BODY_STORES = (0xdbc15, 0xdbc31, 0xdbc39)
SHIELD_STORES = (0xdbd39, 0xdbd55, 0xdbd5d)
RANGES = (
    (ENTRY, CONTINUE, 0xf50, 'cdb3e2e9471db30e850b74f48b81b2618664958de37a0222951dba92f4ba5fef',
     '97d6eb9131b9239d91d979bd02746bc6c80f74594014e66869539327b0cd5d2e'),
    (DELIVERY, 0xdc081, 0xf50, '610df4ff5b8be6aa93eb22474bec3e66a06eb07f1884c8ec128975ba8ec5e490',
     '55b78f4459156a6e58a4ab052fa250dc50dee34f7b226813312d378a5179014a'),
    (SIMULATION, 0xb258e, 0x9450, 'd2a259d8109563be748549168ecb3e0bfddb59403428600de0fbefbef50633cb',
     '195e19f4346ef38fed75cb7d0e981cc57e15e0e07faa41281d7b47242ce94ffe'),
)
LITERALS = ((0x465030, 0x46a0d0), (0x46504c, 0x46a0ec), (0x4650e0, 0x46a180),
            (0x46502c, 0x46a0cc), (0x446df8, 0x44a8a0))


@dataclass(frozen=True)
class Case:
    name: str
    mode: int = 4
    flags: int | None = None
    recent: bool = False
    protect: bool = False
    marine: bool = False


CASES = (
    Case('stock_weapon_mode_four_returns_through_simulation'),
    Case('mode_four_clears_report_bit_zero_and_preserves_other_bits', flags=0x10d),
    Case('ordinary_mode_bit_zero_forces_body_hit', mode=0, flags=1),
    Case('weapon_feedback_adds_and_clamps_body_and_shield_amounts', recent=True),
    Case('shield_protection_blocks_only_shield_feedback', recent=True, protect=True),
    Case('authored_marine_hits_real_impulse_normalizer', marine=True),
)


def select(actual, profile):
    if profile == 'tu15' or actual == NORMALIZE:
        return actual
    for start, end, shift, *_ in RANGES:
        if start <= actual < end:
            return actual - shift
    return actual - 0xf50


def authenticate(image, code, profile):
    report.authenticate(image, code, profile)
    for start, end, _, disc_hash, update_hash in RANGES:
        assert contact.sha(image.read(select(start, profile), end - start)) == (
            update_hash if profile == 'tu15' else disc_hash)
    for pc, target in ((0xda7e2, DELIVERY), (0xdc073, SIMULATION), (0xdbe9c, NORMALIZE)):
        assert code.at(select(pc, profile)).operands[0].imm == select(target, profile)


def capture(cpu, image, code, stock, profile, seed, case, models, donors, difficulty):
    prior = next(row for row in report.CASES if row.unit == 'marine' and row.response == 2) if case.marine else report.CASES[0]
    _, sizes, request, target = report.prepare(cpu, image, code, stock, profile, seed, prior, models, donors, difficulty)
    source = lambda actual: select(actual, profile)
    regs = impact.run_until(cpu, source(ENTRY))
    sp = regs.rsp
    result = sp + 0xb0
    body = contact.word(cpu, sp + 0x18)
    assert regs.rbx == target and regs.rsi == request
    if case.flags is not None:
        cpu.write(result + 4, impact.words(case.flags))
    if case.recent:
        cpu.write(result + 0x44, struct.pack('<2f', .25, .75))
        for offset, amount in ((0xf4, .5), (0xf8, .875), (0xfc, .125), (0x100, .25)):
            cpu.write(body + offset, struct.pack('<f', amount))
        cpu.write(body + 0x108, b'\x07\x09')
        assert not (contact.word(cpu, body + 0x10a) & 0x800)
        if case.protect:
            old = int.from_bytes(cpu.read(body + 0x10a, 2), 'little')
            cpu.write(body + 0x10a, struct.pack('<H', old | 0x800))
    cpu.write(engine.OPTIONS + 0xc, bytes([case.mode]))
    options = engine.PROFILES[profile].options_cell
    assert contact.word(cpu, options) == engine.OPTIONS
    for disc, update in LITERALS:
        address = update if profile == 'tu15' else disc
        assert cpu.read(address, 4) == image.read(address, 4)
        sizes[address] = 4

    before_flags = contact.word(cpu, result + 4)
    initial = {address: cpu.read(address, size) for address, size in sizes.items()}
    before = contact.frame(cpu, regs)
    entries, sites, reads, stores = [], [], [], []
    spans = [(source(start), source(start) + end - start) for start, end, *_ in RANGES]
    boundary = NORMALIZE if case.marine else source(CONTINUE)
    while regs.rip != boundary:
        pc = regs.rip
        assert len(sites) < 250 and any(start <= pc < end for start, end in spans), (case.name, profile, hex(pc))
        if pc == source(DELIVERY):
            assert regs.rdi == result and regs.rsp == sp - 8
            assert cpu.read(regs.rsp, 8) == impact.words(source(CONTINUE), target)
            entries.append((pc, contact.frame(cpu, regs)))
        elif pc == source(SIMULATION):
            assert regs.rsi == result and cpu.read(regs.rsp, 8) == impact.words(source(0xdc078), target)
            entries.append((pc, contact.frame(cpu, regs)))
        op = code.at(pc)
        assert cpu.read(pc, op.size) == op.bytes
        sites.append(pc)
        for address, size in report.read_operands(op, regs):
            assert any(at <= address and address + size <= at + length for at, length in sizes.items()), (
                case.name, profile, hex(pc), hex(address), size)
            reads.append([pc, address, size, cpu.read(address, size).hex()])
        pending = [(address, size, cpu.read(address, size).hex())
                   for address, size in contact.destinations(op, regs)]
        regs = impact.step(cpu, regs, code)
        stores.extend([pc, address, old, cpu.read(address, size).hex()] for address, size, old in pending)

    filter_writes = [row for row in stores if row[0] == source(MODE_FILTER)]
    if case.mode == 4:
        assert filter_writes == [[source(MODE_FILTER), result + 4, impact.words(before_flags).hex(),
                                  impact.words(before_flags & ~1).hex()]]
    else:
        assert not filter_writes
    assert contact.word(cpu, result + 4) == (before_flags & ~1 if case.mode == 4 else before_flags)
    body_writes = [row for row in stores if row[0] in {source(site) for site in BODY_STORES}]
    shield_writes = [row for row in stores if row[0] in {source(site) for site in SHIELD_STORES}]
    impulse = None
    if case.marine:
        assert [pc for pc, _ in entries] == [source(DELIVERY)]
        assert contact.word(cpu, regs.rsp) == source(IMPULSE_RETURN)
        assert all(at in {row[1] for row in shield_writes} for at in (body + 0xfc, body + 0xf4, body + 0x108))
        impulse = dict(entry=NORMALIZE, vector=regs.rax, value=cpu.read(regs.rax, 12).hex(),
                       return_address=source(IMPULSE_RETURN))
    else:
        assert regs.rsp == sp and [pc for pc, _ in entries] == [source(DELIVERY), source(SIMULATION)]
        if case.recent:
            assert cpu.read(body + 0x100, 4) == struct.pack('<f', .5)
            assert cpu.read(body + 0xf8, 4) == struct.pack('<f', 1.0) and cpu.read(body + 0x109, 1) == b'\x00'
            if case.protect:
                assert not shield_writes and cpu.read(body + 0x108, 1) == b'\x07'
            else:
                assert len(shield_writes) == 3
                assert cpu.read(body + 0xfc, 4) == struct.pack('<f', .875)
                assert cpu.read(body + 0xf4, 4) == struct.pack('<f', 1.0) and cpu.read(body + 0x108, 1) == b'\x00'
        elif case.mode == 0:
            assert len(body_writes) == 3 and cpu.read(body + 0x100, 4) == struct.pack('<f', 1.0)
        else:
            assert not (body_writes or shield_writes)

    flags = report.body_stage.force
    return dict(name=case.name, profile=profile, entry=source(ENTRY), exit=regs.rip, flags_mask=flags.FLAGS_DEFINED,
                before=before, after=contact.frame(cpu, regs), reads=reads, stores=stores, sites=sites, entries=entries,
                entry_flags_masks=[flags.FLAGS_NO_AUXILIARY if case.mode == 4 else flags.FLAGS_DEFINED]
                + [flags.FLAGS_NO_AUXILIARY] * (len(entries) - 1), stopped_before_impulse=impulse,
                banks=[[address, raw.hex(), cpu.read(address, len(raw)).hex()] for address, raw in initial.items()])


def capture_all(scratch):
    stock, models = report.local.stock_damage_reference(), setup.authored_models()
    donors, difficulty = report.body_stage.force.ancestor.authored_donors(), report.body_stage.force.authored_difficulty()
    rows = []
    for profile, image in attribution.authenticate().items():
        code = contact._Code(image, '.text')
        authenticate(image, code, profile)
        regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *setup.REGIONS, (0x80513000, 0x2000)]
        path = scratch / f'original-damage-report-delivery-{profile}.elf'
        with contact.OriginalAudioCpu(image, path, 0x27f, 0x1f80, regions, source_bank_bytes=0x20000) as cpu:
            rows.extend(capture(cpu, image, code, stock, profile, seed, case, models, donors, difficulty)
                        for seed, case in enumerate(CASES))
    return rows
