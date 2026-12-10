#!/usr/bin/env python3
"""Capture original damage-loop continuation and the active death prefix."""

from dataclasses import dataclass

import native_damage_report_delivery_reference as delivery


report, setup, contact, impact = delivery.report, delivery.setup, delivery.contact, delivery.impact
engine, attribution = delivery.engine, delivery.attribution
ENTRY, EPILOGUE, BACKEDGE = 0xda7e7, 0xda81c, 0xda1b2
DEATH, ACTIVE_PARENT, CONNECTED_PARENT, NOTIFY, DISCONNECT = 0xba570, 0xbbd10, 0xbbd50, 0xbaba0, 0xc10c0
MARK_HEADER = 0xba5b5
RANGES = (
    (ENTRY, EPILOGUE, 0xf50, '0a7aa8327ddc4bea38f41f9b225b673656e971a08f6bbdd5a48e3a58440c21ac',
     '324499c5589d06294cd73c0cbf073c3a596621454bd8e35f6dda20e914d746eb'),
    (DEATH, 0xba62d, 0x1140, '2029152d7637510d538a189ddad868226b967f4858547a7d979d1574ce95d3cd',
     'f210d141cd4b1997e9848e5c80ec48dd121a39324c8261bbda2576a7d03808d4'),
    (ACTIVE_PARENT, 0xbbd48, 0x1140, '04bdf3fab99bd21018cb2257bebf90b7d5fa7b85471e69747d17371d34f8ad47',
     '0cc0fcd414ab5fc455ce186978c61b396c9e80606930c0eb5d077cac0347552a'),
    (CONNECTED_PARENT, 0xbbd92, 0x1140, '352a2000e935f95edd8fd81a30e30f1adbda75ac1b9d22525368d9b2b16f44e4',
     '2fb9b8daaa31e32c4d50fb6bc9bb639093026648e5cdbf47f3cced0c8092ee6f'),
    (NOTIFY, 0xbabf6, 0x1140, '0ab4840388e36837efcdca17902c0f59378ec7a37bef6b6782baa881d747f39a',
     'c1db94145cf2b4190992e5984cbf7b4b326fc7bb5a961d0367d7c3f2359f5291'),
)


@dataclass(frozen=True)
class Case:
    name: str
    ancestor: bool = False
    carry: int | None = None
    death: bool = False
    mode: int = 4
    marked: bool = False


CASES = (
    Case('stock_weapon_finishes_last_lane'),
    Case('authored_no_model_ancestor_returns_to_next_lane', ancestor=True),
    Case('backedge_preserves_declared_quiet_nan_carry', ancestor=True, carry=0x7fc055aa),
    Case('mode_four_suppresses_the_declared_death_bit', death=True),
    Case('ordinary_mode_enters_real_death_and_marks_object', death=True, mode=0),
    Case('premarked_object_skips_connection_query_and_reaches_disconnect', death=True, mode=0, marked=True),
)


def select(actual, profile):
    if profile == 'tu15':
        return actual
    if actual == DISCONNECT:
        return 0xbff80
    for start, end, shift, *_ in RANGES:
        if start <= actual < end:
            return actual - shift
    return actual - 0xf50


def authenticate(image, code, profile):
    delivery.authenticate(image, code, profile)
    for start, end, _, disc_hash, update_hash in RANGES:
        assert contact.sha(image.read(select(start, profile), end - start)) == (
            update_hash if profile == 'tu15' else disc_hash)
    for pc, target in ((0xda7ec, 0xda800), (0xda7f8, 0xda800), (0xda7fb, DEATH), (0xda815, BACKEDGE),
                       (0xba593, ACTIVE_PARENT), (0xba59e, CONNECTED_PARENT), (0xba5b9, NOTIFY), (0xba5d4, DISCONNECT)):
        assert code.at(select(pc, profile)).operands[0].imm == select(target, profile)


def capture(cpu, image, code, stock, profile, seed, case, models):
    prior = setup.Case(case.name, ancestor=case.ancestor)
    _, sizes, request = setup.prepare(cpu, image, code, stock, profile, seed, prior, models)
    source = lambda actual: select(actual, profile)
    regs = impact.run_until(cpu, source(ENTRY))
    sp = regs.rsp
    index = int(case.ancestor)
    target = setup.ANCESTOR if index else setup.VICTIM
    row = report.reporting.object_row(target)
    assert regs.rbp == request and regs.rbx == target and contact.word(cpu, sp + 0x1c) == index
    assert not contact.word(cpu, sp + 0x64) & 4
    if case.carry is not None:
        cpu.write(sp + 0x50, impact.words(case.carry))
    if case.death:
        flags = contact.word(cpu, sp + 0x64)
        cpu.write(sp + 0x64, impact.words(flags | 4))
    if case.marked:
        header = cpu.read(row + 2, 1)[0]
        assert not header & 0x10
        cpu.write(row + 2, bytes([header | 0x10]))
    cpu.write(engine.OPTIONS + 0xc, bytes([case.mode]))
    active = case.death and case.mode != 4
    boundary = source(DISCONNECT if active else BACKEDGE if case.ancestor else EPILOGUE)
    payload = cpu.read(sp + 0x50, 4)
    saved_esi = contact.word(cpu, sp)
    header = cpu.read(row + 2, 1)
    initial = {address: cpu.read(address, size) for address, size in sizes.items()}
    before = contact.frame(cpu, regs)
    entries, sites, reads, stores = [], [], [], []
    spans = [(source(start), source(start) + end - start) for start, end, *_ in RANGES]
    providers = {start for start, _ in spans[1:]}
    while regs.rip != boundary:
        pc = regs.rip
        assert len(sites) < 120 and any(start <= pc < end for start, end in spans), (case.name, profile, hex(pc))
        if pc in providers:
            entries.append((pc, contact.frame(cpu, regs)))
        if pc == source(DEATH):
            assert regs.rsp == sp - 8 and cpu.read(regs.rsp, 8) == impact.words(source(0xda800), target)
        elif pc == source(ACTIVE_PARENT):
            assert regs.rcx == target and contact.word(cpu, regs.rsp) == source(0xba598)
        elif pc == source(CONNECTED_PARENT):
            assert regs.rax == target and contact.word(cpu, regs.rsp) == source(0xba5a3)
        elif pc == source(NOTIFY):
            assert regs.rsi == target and contact.word(cpu, regs.rsp) == source(0xba5be)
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

    disconnect = None
    if active:
        expected = (DEATH, ACTIVE_PARENT, NOTIFY) if case.marked else (DEATH, ACTIVE_PARENT, CONNECTED_PARENT, NOTIFY)
        assert [pc for pc, _ in entries] == [source(pc) for pc in expected]
        assert regs.rdi == target and contact.word(cpu, regs.rsp) == source(0xba5d9)
        expected_mark = bytes([header[0] | 0x10])
        assert [row for row in stores if row[0] == source(MARK_HEADER)] == [
            [source(MARK_HEADER), row + 2, header.hex(), expected_mark.hex()]]
        disconnect = dict(entry=boundary, datum=target, return_address=source(0xba5d9))
    else:
        count = (index - 1) & 0xffffffff
        assert not entries and regs.rsp == sp + (0 if case.ancestor else 4) and regs.rax == count
        assert [store[0] for store in stores] == [source(0xda80b), source(0xda811)]
        assert cpu.read(sp + 0x28, 4) == payload and contact.word(cpu, sp + 0x1c) == count
        if not case.ancestor:
            assert regs.rsi == saved_esi
    flags = report.body_stage.force
    return dict(name=case.name, profile=profile, entry=source(ENTRY), exit=regs.rip,
                flags_mask=flags.FLAGS_NO_AUXILIARY if active else flags.FLAGS_DEFINED,
                before=before, after=contact.frame(cpu, regs), reads=reads, stores=stores, sites=sites, entries=entries,
                entry_flags_masks=[flags.FLAGS_DEFINED] + [flags.FLAGS_NO_AUXILIARY] * (len(entries) - 1) if active else [],
                stopped_before_disconnect=disconnect,
                banks=[[address, raw.hex(), cpu.read(address, len(raw)).hex()] for address, raw in initial.items()])


def capture_all(scratch):
    stock, models = report.local.stock_damage_reference(), setup.authored_models()
    rows = []
    for profile, image in attribution.authenticate().items():
        code = contact._Code(image, '.text')
        authenticate(image, code, profile)
        regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *setup.REGIONS, (0x80513000, 0x2000)]
        path = scratch / f'original-damage-iteration-finish-{profile}.elf'
        with contact.OriginalAudioCpu(image, path, 0x27f, 0x1f80, regions, source_bank_bytes=0x20000) as cpu:
            rows.extend(capture(cpu, image, code, stock, profile, seed, case, models)
                        for seed, case in enumerate(CASES))
    return rows
