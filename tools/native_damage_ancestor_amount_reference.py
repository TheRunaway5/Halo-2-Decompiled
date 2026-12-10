#!/usr/bin/env python3
"""Capture the paired original damage ancestor amount and seat-transfer lookup."""

import argparse
from dataclasses import dataclass
import json
import os
from pathlib import Path
import struct

from inspect_multiplayer import Cache
import native_damage_expansion_reference as expansion


setup, impact, contact = expansion.setup, expansion.impact, expansion.contact
attribution, local = expansion.attribution, expansion.local
ENTRY, CONTINUE, ANCESTOR_AMOUNT = 0xda538, 0xda55e, 0xde780
MODEL = setup.MODEL
RANGES = (
    (ENTRY, CONTINUE, 0xf50, '4687b9018d75e09d5f6ded26533a6b9435d403ada8ac0d323201b9790ef448b2',
     '4687b9018d75e09d5f6ded26533a6b9435d403ada8ac0d323201b9790ef448b2'),
    (ANCESTOR_AMOUNT, 0xde860, 0xf50, 'f1581c79a8759c1bf5c297cef7a99fcc0a197f64b446acf21397cd3a8c8c3890',
     '62d30478be9de19bbc79895dda4baa51fd5a3184e20d6097b320cc649783063f'),
    setup.RANGES[1],
)
WARTHOG, WARTHOG_MODEL = 0xfdc91b91, 0xfdca1b92
BOARDING, SMG_BULLET = 0xe76205ec, 0xe2d90164
MODEL_INFO, SEATS, TRANSFER_ROWS = 0x80a18494, 0x80a16970, 0x80a1956c

DONORS = {
    WARTHOG: ('vehi', 0x80a163d4, 0xedc, '734b175ab7660a0c576cdd80acc228b40bcb7934b7ec3b5658e67f7e42026498'),
    WARTHOG_MODEL: ('hlmt', 0x80a172b0, 0x2b84, '6ed5475c9dddd70fc9f29aff09d9c83b0e3c79492b8cca0a7bcc59fdf02346be'),
    BOARDING: ('jpt!', 0x806ead78, 0x160, 'daa33eb407f0ab1b13e1a9e9a1ee696bbdc27bdff8f7e5be7652372d0fb2a491'),
    SMG_BULLET: ('jpt!', 0x8066c690, 0x1f0, '07319f3cef976f765bc5959f3cdcaf619454644832b06c7b094c72f055ce183c'),
}


@dataclass(frozen=True)
class Case:
    name: str
    ancestor: bool = True
    gate: str | None = None
    seat: int = 0
    effect: int | None = None


CASES = (
    Case('original_unparented_melee_keeps_saved_amount', ancestor=False),
    Case('declared_negative_count_keeps_saved_amount', ancestor=False, gate='negative_count'),
    Case('declared_parent_with_no_damage_info_uses_one', gate='no_model'),
    Case('declared_child_outside_unit_kinds_uses_one', gate='child_kind'),
    Case('declared_parent_outside_unit_kinds_uses_one', gate='parent_kind'),
    Case('declared_damage_flag_disables_transfer', gate='effect_flag'),
    Case('declared_unassigned_child_seat_uses_one', seat=-1),
    Case('declared_empty_transfer_table_uses_one', gate='empty_transfers'),
    Case('declared_unmatched_seat_key_uses_one', gate='unmatched'),
    Case('authored_melee_zero_transfer_from_warthog_driver'),
    Case('authored_boarding_damage_warthog_driver_transfer', effect=BOARDING),
    Case('authored_smg_damage_warthog_passenger_transfer', seat=1, effect=SMG_BULLET),
    Case('authored_smg_damage_warthog_final_seat_transfer', seat=5, effect=SMG_BULLET),
)


def select(actual, profile):
    if profile == 'tu15':
        return actual
    for start, end, shift, *_ in RANGES:
        if start <= actual < end:
            return actual - shift
    return actual - 0xf50


def authenticate(image, code, profile):
    expansion.authenticate(image, code, profile)
    for start, end, _, old_pin, new_pin in RANGES:
        assert contact.sha(image.read(select(start, profile), end - start)) == (new_pin if profile == 'tu15' else old_pin)
    for pc, target in ((0xda54d, ANCESTOR_AMOUNT), (0xde7c4, MODEL)):
        assert code.at(select(pc, profile)).operands[0].imm == select(target, profile)


def authored_donors():
    cache = Cache(contact.ROOT / setup.CAIRO)
    try:
        assert contact.sha(cache.data) == setup.CAIRO_PIN
        header = cache.u(0x10)
        table = cache.u(header + 8) - (cache.u(header) - (header + 32))
        donors = {}
        for datum, (group, address, size, pin) in DONORS.items():
            definition = cache.tags[datum]
            offset = definition['offset']
            assert (definition['group'], offset + cache.magic, definition['size']) == (group, address, size)
            row = table + (datum & 0xffff) * 0x10
            raw = bytes(cache.data[row:row + 0x10])
            payload = bytes(cache.data[offset:offset + size])
            assert raw[4:] == impact.words(datum, address, size)
            assert contact.sha(payload) == pin
            donors[datum] = (address, raw, payload)
        vehicle, _, definition = donors[WARTHOG]
        model, _, fields = donors[WARTHOG_MODEL]
        assert struct.unpack_from('<I', definition, 0x38) == (WARTHOG_MODEL,)
        assert struct.unpack_from('<II', definition, 0x1c8) == (6, SEATS)
        assert struct.unpack_from('<II', fields, 0x60) == (1, MODEL_INFO)
        assert struct.unpack_from('<II', fields, MODEL_INFO - model + 0xd8) == (6, TRANSFER_ROWS)
        for seat in range(6):
            key = struct.unpack_from('<I', definition, SEATS - vehicle + seat * 0xb0 + 4)[0]
            row_key, factor = struct.unpack_from('<II', fields, TRANSFER_ROWS - model + seat * 0x14)
            assert key == row_key and factor == (0x3f4ccccd if seat < 2 else 0x3f800000)
        for datum, flags, factor in ((BOARDING, 9, 0x3f800000), (SMG_BULLET, 0, 0x3f400000)):
            payload = donors[datum][2]
            assert struct.unpack_from('<I', payload, 0x14) == (flags,)
            assert struct.unpack_from('<I', payload, 0x44) == (factor,)
        return donors
    finally:
        cache.data.close()
        cache.stream.close()


def prepare(cpu, image, code, stock, profile, seed, case, models, donors):
    prior = expansion.Case(case.name, direction='zero')
    _, sizes, request = expansion.prepare(cpu, image, code, stock, profile, seed, prior, models)
    regs = impact.run_until(cpu, select(ENTRY, profile))
    sp = regs.rsp
    assert regs.rbp == request and regs.rdi == 0
    assert contact.word(cpu, sp + 0x2c) == 1 and contact.word(cpu, sp + 0x70) == setup.VICTIM
    assert contact.word(cpu, request) == stock.datum
    one = 0x46a0d0 if profile == 'tu15' else 0x465030
    assert cpu.read(one, 4) == image.read(one, 4) == impact.words(0x3f800000)
    sizes[one] = 4
    if case.gate == 'negative_count':
        cpu.write(sp + 0x2c, impact.words(local.NONE))
    if not case.ancestor:
        return regs, sizes, request, None

    # The archived tags and damage rows remain immutable except in the explicitly
    # named rejection controls. The rider topology is introduced at this entry.
    cpu.write(sp + 0x2c, impact.words(2))
    cpu.write(sp + 0x74, impact.words(setup.ANCESTOR))
    cpu.write(contact.PARENT + 0x14, impact.words(setup.ANCESTOR))
    cpu.write(contact.PARENT + 0xaa, bytes([2 if case.gate == 'child_kind' else 0]))
    setup.mount(cpu, sizes, contact.PARENT + 0x1fc, struct.pack('<h', case.seat))
    parent_kind = 2 if case.gate == 'parent_kind' else 1
    parent = setup.stock_target(stock, local.NONE)
    parent[0xaa] = parent_kind
    if case.gate != 'no_model':
        struct.pack_into('<I', parent, 0, WARTHOG)
    setup.mount(cpu, sizes, setup.ANCESTOR_BODY, parent)
    row = impact.OBJECT_ROWS + (setup.ANCESTOR & 0xffff) * 12
    cpu.write(row, struct.pack('<HBBII', setup.ANCESTOR >> 16, 3, parent_kind, 0, setup.ANCESTOR_BODY))
    for datum in (WARTHOG, WARTHOG_MODEL, case.effect):
        if datum is None:
            continue
        address, raw, payload = donors[datum]
        setup.mount(cpu, sizes, impact.TAGS + (datum & 0xffff) * 0x10, raw)
        setup.mount(cpu, sizes, address, payload)
    if case.effect is not None:
        cpu.write(request, impact.words(case.effect))
        effect = donors[case.effect][0]
    else:
        effect_row = impact.TAGS + (stock.datum & 0xffff) * 0x10
        effect = contact.word(cpu, effect_row + 8)
        assert contact.word(cpu, effect + 0x44) == 0
    if case.gate == 'effect_flag':
        value = contact.word(cpu, effect + 0x14)
        cpu.write(effect + 0x14, impact.words(value | 0x2000))
    elif case.gate == 'empty_transfers':
        cpu.write(MODEL_INFO + 0xd8, impact.words(0))
    elif case.gate == 'unmatched':
        cpu.write(SEATS + case.seat * 0xb0 + 4, impact.words(local.NONE))
    return regs, sizes, request, effect


def float32(value):
    return struct.unpack('<f', struct.pack('<f', value))[0]


def capture(cpu, image, code, stock, profile, seed, case, models, donors):
    regs, sizes, request, effect = prepare(cpu, image, code, stock, profile, seed, case, models, donors)
    before = contact.frame(cpu, regs)
    initial = {address: cpu.read(address, size) for address, size in sizes.items()}
    sp = regs.rsp
    spans = [(select(start, profile), select(start, profile) + end - start) for start, end, *_ in RANGES]
    entries, sites, reads, stores = [], [], [], []

    def source(pc):
        return select(pc, profile)

    while regs.rip != source(CONTINUE):
        pc = regs.rip
        assert len(sites) < 180 and any(start <= pc < end for start, end in spans), (case.name, hex(pc))
        if pc == source(ANCESTOR_AMOUNT):
            assert (regs.rax, regs.rcx, regs.rdx) == (setup.VICTIM, setup.ANCESTOR, request)
            assert contact.word(cpu, regs.rsp) == source(0xda552)
            entries.append((pc, contact.frame(cpu, regs)))
        elif pc == source(MODEL):
            assert regs.rcx == setup.ANCESTOR and contact.word(cpu, regs.rsp) == source(0xde7c9)
            entries.append((pc, contact.frame(cpu, regs)))
        elif pc == source(0xde7c9):
            assert regs.rax == (0 if case.gate == 'no_model' else MODEL_INFO)
        op = code.at(pc)
        assert cpu.read(pc, op.size) == op.bytes
        sites.append(pc)
        reads.extend([pc, address, size, cpu.read(address, size).hex()]
                     for address, size in attribution.read_operands(op, regs))
        pending = [(address, size, cpu.read(address, size).hex())
                   for address, size in contact.destinations(op, regs)]
        regs = impact.step(cpu, regs, code)
        stores.extend([pc, address, old, cpu.read(address, size).hex()] for address, size, old in pending)

    assert regs.rsp == sp
    assert [pc for pc, _ in entries] == ([source(ANCESTOR_AMOUNT), source(MODEL)] if case.ancestor else [])
    writes = [pc for pc, address, *_ in stores if address == sp + 0x50]
    assert writes == ([source(0xda558)] if case.ancestor else [])
    multiply_reached = source(0xde856) in sites
    assert multiply_reached == (case.ancestor and case.gate is None and case.seat >= 0), (
        case.name, profile, [hex(pc) for pc in sites], reads[-16:])
    if case.ancestor:
        factor = 1.0
        if multiply_reached:
            scale = struct.unpack('<f', cpu.read(effect + 0x44, 4))[0]
            coefficient = struct.unpack('<f', cpu.read(TRANSFER_ROWS + case.seat * 0x14 + 4, 4))[0]
            factor = float32(coefficient * scale)
        amount = struct.unpack('<f', cpu.read(sp + 0x28, 4))[0]
        assert amount > 0.0
        assert cpu.read(sp + 0x50, 4) == struct.pack('<f', factor * amount), (case.name, amount, factor)
    for pc, address, size, _ in reads:
        assert any(at <= address and address + size <= at + length for at, length in sizes.items()), (
            case.name, hex(pc), hex(address), size)
    return dict(name=case.name, profile=profile, entry=source(ENTRY), exit=regs.rip,
                before=before, after=contact.frame(cpu, regs), reads=reads, stores=stores, sites=sites, entries=entries,
                banks=[[address, raw.hex(), cpu.read(address, len(raw)).hex()] for address, raw in initial.items()])


def capture_all(scratch, cases=CASES):
    stock, models, donors = local.stock_damage_reference(), setup.authored_models(), authored_donors()
    rows = []
    for profile, image in attribution.authenticate().items():
        code = contact._Code(image, '.text')
        authenticate(image, code, profile)
        regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *setup.REGIONS,
                   (0x80a16000, 0x4000), (0x806ea000, 0x1000), (0x8066c000, 0x1000)]
        path = scratch / f'original-damage-ancestor-amount-{profile}.elf'
        with contact.OriginalAudioCpu(image, path, 0x27f, 0x1f80, regions, source_bank_bytes=0x30000) as cpu:
            rows.extend(capture(cpu, image, code, stock, profile, seed, case, models, donors)
                        for seed, case in enumerate(cases))
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    rows = capture_all(scratch)
    (scratch / 'damage-ancestor-amount.json').write_text(json.dumps(rows))
    report = dict(passed=True, original_ranges=RANGES, reference_cpu='hardware Linux IA-32',
                  image_sha256={profile: info[1] for profile, info in attribution.PROFILE.items()},
                  source_sha256=contact.sha(Path(__file__).read_bytes()), scratch=str(scratch), retained_large_artifacts=[],
                  cairo_sha256=setup.CAIRO_PIN, authored_donors=DONORS,
                  declared_controls=[
                      'Positive ancestry cases introduce rider topology at DA538 after the physical melee prefix.',
                      'Named rejection cases control count, type, flag, seat, transfer table, or seat key.',
                      'Boarding and SMG cases substitute their intact archived Cairo damage datum at DA538.',
                  ],
                  cases=[dict(name=row['name'], profile=row['profile'], entry=row['entry'], exit=row['exit'],
                              entries=[entry for entry, _ in row['entries']], instructions=len(row['sites']),
                              reads=len(row['reads']), stores=len(row['stores'])) for row in rows])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(f'{len(rows)} original damage ancestor amount exits captured', flush=True)


if __name__ == '__main__':
    main()
