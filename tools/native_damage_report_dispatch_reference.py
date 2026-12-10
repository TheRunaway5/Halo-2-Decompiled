#!/usr/bin/env python3
"""Capture original damage-report construction through the real unit response."""

from dataclasses import dataclass
import struct

import native_damage_reporting_reference as reporting


setup, contact, impact = reporting.setup, reporting.contact, reporting.impact
attribution, local = reporting.attribution, reporting.local
body_stage, engine = reporting.body_stage, reporting.engine
ENTRY, CONTINUE, CONSTRUCT = 0xda7ab, 0xda7c6, 0xdb9e0
UNIT, RESPONSE, THRESHOLDS = 0xcc350, 0xcbc50, 0xcbb90
READ_MODIFY_WRITE = (0xdbac8, 0xdbad5, 0xdbae3, 0xdbaef, 0xdbafc, 0xdbb04,
                     0xdbb12, 0xdbb1a, 0xdbb2a, 0xdbb32, 0xdbb47)
RANGES = (
    (ENTRY, CONTINUE, 0xf50, '9dd7784ff5ce0172d8dfd4993b923a2ba7faa9505c24dd1f9df94d0be1996fea',
     '9dd7784ff5ce0172d8dfd4993b923a2ba7faa9505c24dd1f9df94d0be1996fea'),
    (CONSTRUCT, 0xdbb8a, 0xf50, '25284195038148a587de6a08deff2e5d8bafa93fa9449a6d932c1343f447551c',
     'e28d5cbbba27b32eeefb6085d8eab696fcffcee3d94c5cdfafa783d24ffb1498'),
    (UNIT, 0xcc58e, 0x1180, 'a6b784e7b1c109b3172a2c04987600721f6b2770d204f835a425bf0877ba232d',
     'd109a94b7a62e41cb021196fc5729fe2644afba4e2c72786c1df3e344a3550cb'),
    (RESPONSE, 0xcbd74, 0x1180, '047cff577816b80fe6bfb423b9bfffafb631ec554fc28c00395d52d5244121a1',
     '8b01e5a767ff6b54233467c2c9fb9dad84098aac214cda9a8c5f1655dda530b3'),
    (THRESHOLDS, 0xcbc4b, 0x1180, 'cc243a5663913a4a0fff03745b1f69f718ab37ad9920adf2c7d59c850affa16e',
     'f6afa40f90475f29ecb4f09d659adbb61b724d386ffb3b8ad72f167e12cbb88b'),
)


@dataclass(frozen=True)
class Case:
    name: str
    unit: str | None = None
    response: int = 0
    alternate: bool = False
    suppress: bool = False
    shield_only: bool = False


CASES = (
    Case('authored_turret_weapon_returns_without_type_callback'),
    Case('weapon_copies_alternate_vector_and_padded_owner', alternate=True),
    Case('authored_marine_suppresses_response_in_real_unit_callback', unit='marine', suppress=True),
    Case('authored_marine_selects_ordinary_response', unit='marine', response=2),
    Case('declared_shield_only_amount_selects_first_response', unit='marine', response=1, shield_only=True),
    Case('authored_chief_in_second_lane_reaches_real_unit_callback', unit='chief', suppress=True),
)


def select(actual, profile):
    if profile == 'tu15':
        return actual
    for start, end, shift, *_ in RANGES:
        if start <= actual < end:
            return actual - shift
    return actual - 0xf50


def authenticate(image, code, profile):
    reporting.authenticate(image, code, profile)
    for start, end, _, disc_hash, update_hash in RANGES:
        assert contact.sha(image.read(select(start, profile), end - start)) == (
            update_hash if profile == 'tu15' else disc_hash)
    for pc, target in ((0xda7c1, CONSTRUCT), (0xdbb67, UNIT), (0xcc578, RESPONSE), (0xcbd06, THRESHOLDS)):
        assert code.at(select(pc, profile)).operands[0].imm == select(target, profile)


def prepare(cpu, image, code, stock, profile, seed, case, models, donors, difficulty):
    if case.unit == 'marine':
        _, sizes, request, _, _, _, _ = reporting.prepare(
            cpu, image, code, stock, profile, seed, reporting.CASES[0], models, donors, difficulty)
    elif case.unit == 'chief':
        prior = next(row for row in body_stage.CASES if row.ancestor == 'chief' and row.guard is None)
        _, sizes, request, _, _, _, _ = body_stage.prepare(
            cpu, image, code, stock, profile, seed, prior, models, donors, difficulty)
    else:
        _, sizes, request = setup.prepare(cpu, image, code, stock, profile, seed, setup.Case(case.name), models)

    regs = impact.run_until(cpu, select(ENTRY, profile))
    sp = regs.rsp
    index = int(case.unit == 'chief')
    target = setup.ANCESTOR if index else setup.VICTIM
    body = contact.word(cpu, sp + 0x18)
    assert regs.rbp == request and contact.word(cpu, sp + 0x1c) == index
    assert contact.word(cpu, sp + 0x70 + 4 * index) == target
    if case.unit:
        assert contact.word(cpu, body) == setup.DONORS[case.unit].tag
        # Declare the full live unit storage beyond the earlier bounded body.
        resident = setup.ANCESTOR_BODY
        raw = bytearray(0x440)
        raw[:0x1d0] = cpu.read(body, 0x1d0)
        struct.pack_into('<I', raw, 0x12c, local.NONE)
        setup.mount(cpu, sizes, resident, raw)
        cpu.write(reporting.object_row(target) + 8, impact.words(resident))
        cpu.write(sp + 0x18, impact.words(resident))
        if case.suppress:
            cpu.write(request + 4, impact.words(contact.word(cpu, request + 4) | 0x10))
        if case.shield_only:
            cpu.write(sp + 0x54, struct.pack('<f', .25))
            cpu.write(sp + 0x5c, bytes(4))
            fields = contact.word(cpu, sp + 0x20)
            effect_flags = contact.word(cpu, fields + 4)
            assert effect_flags & 0x4000
            cpu.write(fields + 4, impact.words(effect_flags & ~0x4000))
    elif case.alternate:
        cpu.write(request + 4, impact.words(0x2090))
        cpu.write(request + 8, impact.words(0xffffffff, 0xffffffff, 0xabcdffff))
        cpu.write(request + 0x3c, struct.pack('<3f', .25, -.5, 1.0))
        cpu.write(request + 0x48, struct.pack('<3f', -1.0, .5, -.25))
        cpu.write(request + 0x54, struct.pack('<f', .25))
        cpu.write(request + 0x5c, struct.pack('<f', 1.5))
        cpu.write(request + 0x84, b'\x5a')
        cpu.write(sp + 0x4c, struct.pack('<f', .125))
        cpu.write(sp + 0x64, impact.words(0x2dd))

    zero = engine.PROFILES[profile].literals[1]
    assert image.read(zero, 4) == cpu.read(zero, 4) == bytes(4)
    sizes[zero] = 4
    if case.unit:
        ten = zero + 0x28
        assert image.read(ten, 4) == cpu.read(ten, 4) == struct.pack('<f', 10.0)
        sizes[ten] = 4
    mapped_stack = min(at for at, size in sizes.items() if at <= sp < at + size)
    low = sp - 0x140
    if low < mapped_stack:
        sizes[low] = mapped_stack - low
    return regs, sizes, request, target


def read_operands(op, regs):
    reads = attribution.read_operands(op, regs)
    if op.mnemonic == 'test' and not reads:
        for operand in op.operands:
            if operand.type == attribution.X86_OP_MEM:
                mem = operand.mem
                base = getattr(regs, attribution.ALIAS[op.reg_name(mem.base)]) if mem.base else 0
                index = getattr(regs, attribution.ALIAS[op.reg_name(mem.index)]) if mem.index else 0
                reads.append(((base + index * mem.scale + mem.disp) & 0xffffffff, operand.size))
    return reads


def capture(cpu, image, code, stock, profile, seed, case, models, donors, difficulty):
    regs, sizes, request, target = prepare(cpu, image, code, stock, profile, seed, case, models, donors, difficulty)
    source = lambda actual: select(actual, profile)
    before = contact.frame(cpu, regs)
    initial = {address: cpu.read(address, size) for address, size in sizes.items()}
    sp = regs.rsp
    report, accumulator = sp + 0xb0, sp + 0x34
    raw_report = cpu.read(report, 0x54)
    request_flags = contact.word(cpu, request + 4)
    accumulator_flags = contact.word(cpu, accumulator + 0x30)
    report_direction = cpu.read(request + (0x48 if request_flags & 1 else 0x3c), 12)
    owner = cpu.read(request + 8, 12)
    origin = cpu.read(request + 0x30, 12)
    flags = body_stage.force
    entries, entry_flags_masks, sites, reads, stores = [], [], [], [], []
    spans = [(source(start), source(start) + end - start) for start, end, *_ in RANGES]
    providers = {start for start, _ in spans[1:]}
    while regs.rip != source(CONTINUE):
        pc = regs.rip
        assert len(sites) < 400 and any(start <= pc < end for start, end in spans), (case.name, profile, hex(pc))
        if pc in providers:
            entries.append((pc, contact.frame(cpu, regs)))
            entry_flags_masks.append(flags.FLAGS_NO_AUXILIARY if pc in (source(UNIT), source(THRESHOLDS))
                                     else flags.FLAGS_DEFINED)
        if pc == source(CONSTRUCT):
            assert (regs.rax, regs.rsi, regs.rdi) == (report, request, accumulator)
            assert cpu.read(regs.rsp, 8) == impact.words(source(CONTINUE), target)
        elif pc == source(UNIT):
            assert cpu.read(regs.rsp, 20) == impact.words(source(0xdbb6c), target, accumulator_flags, request, report)
        elif pc == source(RESPONSE):
            assert regs.rax == target and contact.word(cpu, regs.rsp) == source(0xcc57d)
        elif pc == source(THRESHOLDS):
            assert regs.rax == target and contact.word(cpu, regs.rsp) == source(0xcbd0b)
        op = code.at(pc)
        assert cpu.read(pc, op.size) == op.bytes
        sites.append(pc)
        for address, size in read_operands(op, regs):
            assert any(at <= address and address + size <= at + length for at, length in sizes.items()), (
                case.name, profile, hex(pc), hex(address), size)
            reads.append([pc, address, size, cpu.read(address, size).hex()])
        pending = [(address, size, cpu.read(address, size).hex())
                   for address, size in contact.destinations(op, regs)]
        regs = impact.step(cpu, regs, code)
        stores.extend([pc, address, old, cpu.read(address, size).hex()] for address, size, old in pending)

    assert regs.rsp == sp and regs.rbx == target and regs.rsi == request and regs.rdi == accumulator
    expected = [CONSTRUCT]
    if case.unit:
        expected.append(UNIT)
        if not case.suppress:
            expected.extend((RESPONSE, THRESHOLDS))
    assert [pc for pc, _ in entries] == [source(pc) for pc in expected]
    final = cpu.read(report, 0x54)
    assert final[0] == cpu.read(request + 0x84, 1)[0]
    assert final[1:4] == raw_report[1:4] and final[0x42:0x44] == raw_report[0x42:0x44]
    assert final[0x0c:0x18] == owner and final[0x18:0x24] == report_direction and final[0x24:0x30] == origin
    assert final[0x08:0x0c] == cpu.read(request, 4)
    assert final[0x44:0x48] == cpu.read(accumulator + 0x28, 4) and final[0x48:0x4c] == cpu.read(accumulator + 0x20, 4)
    assert contact.word(cpu, report + 0x50) == case.response, (case.name, profile, final.hex())
    if case.alternate:
        assert final[0x34:0x38] == struct.pack('<f', .375)
        missing = [hex(site) for site in READ_MODIFY_WRITE if site != 0xdbaef and source(site) not in sites]
        assert not missing, missing
    mask = flags.FLAGS_DEFINED if case.unit else flags.FLAGS_NO_AUXILIARY
    return dict(name=case.name, profile=profile, entry=source(ENTRY), exit=regs.rip, flags_mask=mask,
                before=before, after=contact.frame(cpu, regs), reads=reads, stores=stores, sites=sites,
                entries=entries, entry_flags_masks=entry_flags_masks, report=final.hex(),
                banks=[[address, raw.hex(), cpu.read(address, len(raw)).hex()] for address, raw in initial.items()])


def capture_all(scratch):
    stock, models = local.stock_damage_reference(), setup.authored_models()
    donors, difficulty = body_stage.force.ancestor.authored_donors(), body_stage.force.authored_difficulty()
    rows = []
    for profile, image in attribution.authenticate().items():
        code = contact._Code(image, '.text')
        authenticate(image, code, profile)
        regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *setup.REGIONS, (0x80513000, 0x2000)]
        path = scratch / f'original-damage-report-dispatch-{profile}.elf'
        with contact.OriginalAudioCpu(image, path, 0x27f, 0x1f80, regions, source_bank_bytes=0x20000) as cpu:
            rows.extend(capture(cpu, image, code, stock, profile, seed, case, models, donors, difficulty)
                        for seed, case in enumerate(CASES))
    return rows
