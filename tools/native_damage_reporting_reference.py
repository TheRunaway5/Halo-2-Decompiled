#!/usr/bin/env python3
"""Capture the original melee reporting setup and object damage marking."""

from dataclasses import dataclass
import struct

import native_damage_body_reference as body_stage


setup, engine, contact = body_stage.setup, body_stage.engine, body_stage.contact
impact, attribution, local = body_stage.impact, body_stage.attribution, body_stage.local
ENTRY, CONTINUE, MARK_DAMAGED = 0xda6dd, 0xda777, 0xb9390
EPSILON_BITS = 0x38d1b717
EPSILON = struct.unpack('<f', struct.pack('<I', EPSILON_BITS))[0]
RANGES = (
    (ENTRY, CONTINUE, 0xf50, '42cf69df7fcbbf41d7d7947556d0a35c40291279fd1cd1e3dd60d381af475dfb',
     'cf42f02277c0fbedd17382cfbb35dacce31f1e96db6e71261ec2e1e0f1a324fa'),
    (MARK_DAMAGED, 0xb93dc, 0x1140, '92377d7b68a87d62e3a939b748f49ae675b62f0e2e138b14ea8816a87972f5a9',
     'd7a6abe1e18377db886f7f01f66e828c751bbced0d37d55e3286d70daf0a00ca'),
)


@dataclass(frozen=True)
class Case:
    name: str
    report: str | None
    amounts: tuple[float, float, float] | None = None
    health: float | None = None
    latch: bool = False
    marked: bool = False
    parent: bool = False


CASES = (
    Case('authored_marine_shield_report_after_original_body_stage', 'shield', marked=True),
    Case('existing_report_latch_skips_positive_amounts', None, (.5, .75, 1.0), latch=True),
    Case('epsilon_and_nonpositive_amounts_do_not_report', None, (EPSILON, -0.0, -1.0)),
    Case('unordered_amounts_do_not_report', None, (float('nan'), -1.0, 0.0)),
    Case('second_amount_reports_health_and_marks_parent_chain', 'body', (0.0, .75, .5), health=.25, parent=True),
    Case('third_amount_reports_health_clamped_to_one', 'body', (0.0, .25, .75), health=1.5),
    Case('tie_uses_health_clamped_to_zero', 'body', (.75, .25, .75), health=-.125),
    Case('marked_datum_keeps_flags_but_publishes_report', 'shield', (.75, .25, .5), marked=True),
)


def select(actual, profile):
    if profile == 'tu15':
        return actual
    for start, end, shift, *_ in RANGES:
        if start <= actual < end:
            return actual - shift
    return actual - 0xf50


def authenticate(image, code, profile):
    body_stage.authenticate(image, code, profile)
    for start, end, _, disc_hash, update_hash in RANGES:
        assert contact.sha(image.read(select(start, profile), end - start)) == (
            update_hash if profile == 'tu15' else disc_hash)
    for pc, target in ((0xda6e3, CONTINUE), (0xda710, CONTINUE), (0xda76d, MARK_DAMAGED)):
        assert code.at(select(pc, profile)).operands[0].imm == select(target, profile)


def object_row(datum):
    return impact.OBJECT_ROWS + (datum & 0xffff) * 12


def prepare(cpu, image, code, stock, profile, seed, case, models, donors, difficulty):
    prior = body_stage.CASES[0]
    regs, sizes, request, _, body, target, donor = body_stage.prepare(
        cpu, image, code, stock, profile, seed, prior, models, donors, difficulty)
    sp = regs.rsp
    regs = impact.run_until(cpu, select(ENTRY, profile))
    assert (regs.rsp, regs.rbp, regs.rdi) == (sp, request, 0)
    assert contact.word(cpu, sp + 0x70) == target and contact.word(cpu, sp + 0x18) == body
    assert contact.word(cpu, sp + 0x38) == donor.info
    epsilon = engine.PROFILES[profile].literals[1] + 4
    assert image.read(epsilon, 4) == cpu.read(epsilon, 4) == impact.words(EPSILON_BITS)
    sizes[epsilon] = 4
    assert cpu.read(sp + 0x15, 1) == b'\x00'
    if case.latch:
        cpu.write(sp + 0x15, b'\x01')
    if case.amounts is not None:
        cpu.write(sp + 0x54, struct.pack('<3f', *case.amounts))
        cpu.write(request + 0x78, impact.words(0x3d000000))
        cpu.write(request + 0x7c, struct.pack('<h', -2))
    if case.health is not None:
        cpu.write(body + 0xec, struct.pack('<f', case.health))

    mark_rows = [object_row(target)]
    row_flag = cpu.read(mark_rows[0] + 2, 1)[0]
    if case.amounts is not None:
        cpu.write(mark_rows[0] + 2, bytes([(row_flag & ~2) | (2 if case.marked else 0)]))
    else:
        assert bool(row_flag & 2) == case.marked
    if case.parent:
        parent = bytearray(0x200)
        struct.pack_into('<I', parent, 0, setup.DONORS['chief'].tag)
        struct.pack_into('<I', parent, 0x14, local.NONE)
        setup.mount(cpu, sizes, setup.ANCESTOR_BODY, parent)
        mark_rows.append(object_row(setup.ANCESTOR))
        cpu.write(mark_rows[-1], struct.pack('<HBBII', setup.ANCESTOR >> 16, 1, 0, 0, setup.ANCESTOR_BODY))
        cpu.write(body + 0x14, impact.words(setup.ANCESTOR))
    elif case.amounts is not None:
        cpu.write(body + 0x14, impact.words(local.NONE))
    else:
        assert contact.word(cpu, body + 0x14) == local.NONE
    return regs, sizes, request, body, target, donor, mark_rows


def capture(cpu, image, code, stock, profile, seed, case, models, donors, difficulty):
    regs, sizes, request, body, target, donor, mark_rows = prepare(
        cpu, image, code, stock, profile, seed, case, models, donors, difficulty)
    before = contact.frame(cpu, regs)
    initial = {address: cpu.read(address, size) for address, size in sizes.items()}
    sp = regs.rsp
    before_request = cpu.read(request + 0x78, 6)
    row_flags = [cpu.read(row + 2, 1) for row in mark_rows]
    entries, sites, reads, stores = [], [], [], []
    source = lambda actual: select(actual, profile)
    spans = [(source(start), source(start) + end - start) for start, end, *_ in RANGES]
    while regs.rip != source(CONTINUE):
        pc = regs.rip
        assert len(sites) < 100 and any(start <= pc < end for start, end in spans), (case.name, profile, hex(pc))
        if pc == source(MARK_DAMAGED):
            assert regs.rax == target and regs.rsp == sp - 4
            assert contact.word(cpu, regs.rsp) == source(0xda772)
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

    after = contact.frame(cpu, regs)
    assert regs.rsp == sp and regs.rdi == 0
    if case.report is None:
        assert not (entries or stores)
        assert sites[-1] == source(0xda6e3 if case.latch else 0xda710)
        assert cpu.read(request + 0x78, 6) == before_request
        if case.name == 'unordered_amounts_do_not_report':
            assert (before['fp'][2] & 1) == 0 and (after['fp'][2] & 1) == 1
    else:
        assert [pc for pc, _ in entries] == [source(MARK_DAMAGED)]
        values = [row for row in stores if row[1] in (request + 0x78, request + 0x7c)]
        if case.report == 'shield':
            assert values == [
                [source(0xda731), request + 0x7c, before_request[4:].hex(), cpu.read(donor.info + 0xcc, 2).hex()],
                [source(0xda73b), request + 0x78, before_request[:4].hex(), cpu.read(body + 0xf0, 4).hex()],
            ]
        else:
            expected = struct.pack('<f', min(1.0, max(0.0, case.health))).hex()
            assert values == [[source(0xda764), request + 0x78, before_request[:4].hex(), expected]]
            assert cpu.read(request + 0x7c, 2) == before_request[4:]
        marked = [row for row in stores if row[0] == source(0xb93c8)]
        expected = [] if case.marked else [
            [source(0xb93c8), row + 2, flag.hex(), bytes([flag[0] | 2]).hex()]
            for row, flag in zip(mark_rows, row_flags, strict=True)]
        assert marked == expected and stores[-1] == [source(0xda772), sp + 0x15, '00', '01']

    mask = body_stage.force.FLAGS_NO_AUXILIARY if case.latch or case.marked else body_stage.force.FLAGS_DEFINED
    return dict(name=case.name, profile=profile, entry=source(ENTRY), exit=regs.rip, flags_mask=mask,
                before=before, after=after, reads=reads, stores=stores, sites=sites, entries=entries,
                entry_flags_masks=[body_stage.force.FLAGS_DEFINED] * len(entries),
                banks=[[address, raw.hex(), cpu.read(address, len(raw)).hex()] for address, raw in initial.items()])


def capture_all(scratch, cases=CASES):
    stock, models = local.stock_damage_reference(), setup.authored_models()
    donors, difficulty = body_stage.force.ancestor.authored_donors(), body_stage.force.authored_difficulty()
    rows = []
    for profile, image in attribution.authenticate().items():
        code = contact._Code(image, '.text')
        authenticate(image, code, profile)
        regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *setup.REGIONS, (0x80513000, 0x2000)]
        path = scratch / f'original-damage-reporting-{profile}.elf'
        with contact.OriginalAudioCpu(image, path, 0x27f, 0x1f80, regions, source_bank_bytes=0x20000) as cpu:
            rows.extend(capture(cpu, image, code, stock, profile, seed, case, models, donors, difficulty)
                        for seed, case in enumerate(cases))
    return rows
