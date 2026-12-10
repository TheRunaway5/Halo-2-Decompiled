#!/usr/bin/env python3
"""Capture original shield damage and vehicle passenger propagation."""

import argparse
from dataclasses import dataclass
import json
import os
from pathlib import Path
import struct

from inspect_multiplayer import Cache
import native_damage_shield_reference as shield


ancestor, setup, engine = shield.ancestor, shield.setup, shield.engine
contact, impact, attribution, local = shield.contact, shield.impact, shield.attribution, shield.local
ENTRY, CONTINUE = 0xda5d7, 0xda681
SHIELD_DAMAGE, PASSENGERS = 0xdb660, 0xdd760
CAPACITY, MATERIAL, SCALE, DIFFICULTY = 0xd82d0, 0x18b480, 0x1f19d0, 0x1f1950
MODEL, NEXT_PASSENGER, COPY = setup.MODEL, 0xd2b00, 0xdd7d9
RANGES = (
    (ENTRY, CONTINUE, 0xf50, 'a0a6640ee581e025b1d13f0ceabbb16d71c44443d4536d7da61f62f6c884c319',
     '43d68de44c6a93517039b67ee07aec1a127ed1839bef36f7699a09379dbd6e1a'),
    (SHIELD_DAMAGE, 0xdb9d2, 0xf50, 'b9d58c9586514cc04229d9d2b20fa876ed01a4c2b3e31ae23ddf30f757f0db02',
     '09200c04a53a2fdec951da4497cd0888d87873b07432ae33a74c14669ab9cc15'),
    (PASSENGERS, 0xdda03, 0xf50, '94273d3d35371c5fa39a539cbd0c4855b44bd8f187c44be75306527aa38a7f55',
     'dd5fb37527ec852e71692fc99c65caa7fdc91695cd2da7d04ce3fc387923ddbf'),
    (CAPACITY, 0xd8327, 0xf50, 'b35e4d0c7a7c86bff05443a0668cedcf2685bf2d08355dab9028e9e62b227f5d',
     '4b9c419e0e95a4a9b3de0213354876be93a982557b3ec2b0b0835c720f602c69'),
    (MATERIAL, 0x18b4b9, 0x13c0, '47975917d038fc9b247656973b4af9dba5a5e5fd2d7dc5a41e61d1b83ef62a79',
     '297a91ed4e36dcabb225ce4c02907c42ebd64da7202ae8ea44123989ba842c82'),
    (SCALE, 0x1f1a57, 0x4920, '1f72290e312316f5fbc83d3820e5062eab3d997df351c3e496eb1c9621015f32',
     '06d1d05fa222fd180d33213b5372798ddc5e8e46a0eb0bf5708eb02d6c6be8fc'),
    next(row for row in engine.RANGES if row[0] == DIFFICULTY),
    setup.RANGES[1],
    (NEXT_PASSENGER, 0xd2b5c, 0x1090, '92fa1aa4cd24b0244c1530f9d7652259454ad1562c9332afeb30df384a21b4c4',
     'd1fb51a4c7e1bde5d7e2d5aef3ee0216a1b75a12b5b416b01a5ad42f1d8895d7'),
)
DIFFICULTY_PIN = '4b31576ce4e8689486a479024755f4c1e8a79a66d0b40439f636e0da0042cde4'


@dataclass(frozen=True)
class Case:
    name: str
    guard: str | None = None
    shield: str | None = None
    vehicle: bool = False
    passenger: bool = False


CASES = (
    Case('authored_melee_reduces_shield', shield='active'),
    Case('authored_melee_depletes_shield_and_spills_damage', shield='spill'),
    Case('declared_shield_bit_four_clears_pending_damage', shield='blocked'),
    Case('declared_shield_bit_seven_preserves_pending_damage', shield='bypass'),
    Case('request_flag_skips_shield_damage', guard='request'),
    Case('effect_flag_skips_shield_damage', guard='effect'),
    Case('conditional_request_skips_shield_damage', guard='conditional'),
    Case('zero_capacity_skips_shield_damage', guard='zero'),
    Case('unordered_capacity_skips_shield_damage', guard='nan'),
    Case('nonvehicle_declines_passenger_propagation', guard='class'),
    Case('vehicle_missing_model_declines_passenger_propagation', guard='model', vehicle=True),
    Case('model_flags_decline_passenger_propagation', guard='model_flags', vehicle=True),
    Case('authored_warthog_empty_child_list', vehicle=True),
    Case('authored_warthog_ignores_unassigned_passenger', vehicle=True, passenger=True),
)

BRANCHES = {'request': 0xda5db, 'effect': 0xda5e7, 'conditional': 0xda5f6, 'zero': 0xda60b, 'nan': 0xda60b,
            'class': 0xda659, 'model': 0xda665, 'model_flags': 0xda674}
FLAGS_DEFINED = 0xed5
FLAGS_NO_AUXILIARY = FLAGS_DEFINED & ~0x10
FLAGS_AFTER_SHIFT_TWO = FLAGS_NO_AUXILIARY & ~0x800


def select(actual, profile):
    if profile == 'tu15':
        return actual
    for start, end, shift, *_ in RANGES:
        if start <= actual < end:
            return actual - shift
    return actual - 0xf50


def authenticate(image, code, profile):
    shield.authenticate(image, code, profile)
    for start, end, _, old_pin, new_pin in RANGES:
        assert contact.sha(image.read(select(start, profile), end - start)) == (new_pin if profile == 'tu15' else old_pin)
    for pc, target in ((0xda62e, SHIELD_DAMAGE), (0xda67c, PASSENGERS), (0xdb70e, CAPACITY), (0xdb751, MATERIAL),
                       (0xd831b, SCALE), (0x1f1a4f, DIFFICULTY), (0xdd7af, MODEL),
                       (0xdd815, NEXT_PASSENGER), (0xdd966, NEXT_PASSENGER)):
        assert code.at(select(pc, profile)).operands[0].imm == select(target, profile)
    assert code.at(select(COPY, profile)).mnemonic == 'rep movsd'


def authored_difficulty():
    header, beginning = engine.authored_difficulty()
    cache = Cache(contact.ROOT / setup.CAIRO)
    try:
        address = engine.DIFFICULTY - cache.magic
        values = bytes(cache.data[address:address + 0x30])
        assert values.startswith(beginning) and contact.sha(values) == DIFFICULTY_PIN
        assert struct.unpack_from('<f', values, 0x24) == (1.0,)
        return header, values
    finally:
        cache.data.close()
        cache.stream.close()


def prepare(cpu, image, code, stock, profile, seed, case, models, donors, difficulty):
    prior = next(case for case in shield.CASES if case.guard == 'no_expansion')
    regs, sizes, request, _ = shield.prepare(cpu, image, code, stock, profile, seed, prior, models)
    sp = regs.rsp
    spec = engine.PROFILES[profile]
    body = contact.PARENT
    row = impact.OBJECT_ROWS + (setup.VICTIM & 0xffff) * 12
    if case.vehicle:
        for datum in (ancestor.WARTHOG, ancestor.WARTHOG_MODEL):
            address, raw, payload = donors[datum]
            setup.mount(cpu, sizes, impact.TAGS + (datum & 0xffff) * 0x10, raw)
            setup.mount(cpu, sizes, address, payload)
        cpu.write(body, impact.words(ancestor.WARTHOG))
        cpu.write(body + 0xaa, b'\x01')
        cpu.write(row + 3, b'\x01')
        cpu.write(sp + 0x24, impact.words(ancestor.MODEL_INFO))
        info = 0 if case.guard == 'model' else ancestor.MODEL_INFO
        cpu.write(sp + 0x38, impact.words(info))
        cpu.write(body + 0x10, impact.words(setup.ANCESTOR if case.passenger else local.NONE))
        if case.passenger:
            child = bytearray(0x200)
            struct.pack_into('<I', child, 0, setup.DONORS['marine'].tag)
            struct.pack_into('<I', child, 0xc, local.NONE)
            struct.pack_into('<I', child, 0x14, setup.VICTIM)
            struct.pack_into('<h', child, 0x1fc, -1)
            setup.mount(cpu, sizes, setup.ANCESTOR_BODY, child)
            child_row = impact.OBJECT_ROWS + (setup.ANCESTOR & 0xffff) * 12
            cpu.write(child_row, struct.pack('<HBBII', setup.ANCESTOR >> 16, 3, 0, 0, setup.ANCESTOR_BODY))

    regs = impact.run_until(cpu, select(ENTRY, profile))
    assert regs.rsp == sp and regs.rbp == request and regs.rdi == 0
    assert regs.rsi == (ancestor.MODEL_INFO if case.vehicle else setup.DONORS['marine'].info)
    assert contact.word(cpu, sp + 0x70) == setup.VICTIM
    setup.mount(cpu, sizes, spec.globals_cell, impact.words(engine.MATG))
    setup.mount(cpu, sizes, engine.MATG + 0xf8, difficulty[0])
    setup.mount(cpu, sizes, engine.DIFFICULTY, difficulty[1])
    one, zero, epsilon = spec.literals[0], spec.literals[1], spec.literals[1] + 4
    for at, bits in ((one, 0x3f800000), (zero, 0), (epsilon, 0x38d1b717)):
        assert image.read(at, 4) == cpu.read(at, 4) == impact.words(bits)
        sizes[at] = 4

    mode = 0 if case.vehicle or case.guard == 'class' else 4
    cpu.write(engine.OPTIONS + 0xc, bytes([mode]))
    flags = 1 | (0x20 if case.vehicle or case.guard in ('request', 'class') else 0)
    if case.guard == 'model_flags':
        flags |= 0x1000
        assert contact.word(cpu, ancestor.MODEL_INFO) == 0
    cpu.write(request + 4, impact.words(flags))
    damage_fields = contact.word(cpu, sp + 0x20)
    assert cpu.read(damage_fields + 2, 2) == b'\x06\x00'
    if case.guard == 'effect':
        value = contact.word(cpu, damage_fields + 4)
        cpu.write(damage_fields + 4, impact.words(value | 0x200))
    elif case.guard == 'conditional':
        cpu.write(sp + 0x17, b'\x01')
        assert cpu.read(request + 0x68, 1) == b'\x00'

    capacity = {'zero': 0.0, 'nan': float('nan')}.get(case.guard, 80.0)
    current = {'active': 1.0, 'spill': 0.25, 'blocked': -0.5, 'bypass': 0.5}.get(case.shield, 1.0)
    cpu.write(body + 0xe8, struct.pack('<f', capacity))
    cpu.write(body + 0xf0, struct.pack('<f', current))
    cpu.write(body + 0x104, b'\xff\x7f')
    cpu.write(body + 0x12c, impact.words(local.NONE))
    flags = 0x1008 | {'blocked': 0x10, 'bypass': 0x80}.get(case.shield, 0)
    cpu.write(body + 0x10a, struct.pack('<H', flags))
    return regs, sizes, request, damage_fields, current


def capture(cpu, image, code, stock, profile, seed, case, models, donors, difficulty):
    regs, sizes, request, damage_fields, current = prepare(cpu, image, code, stock, profile, seed, case, models,
                                                           donors, difficulty)
    before = contact.frame(cpu, regs)
    initial = {address: cpu.read(address, size) for address, size in sizes.items()}
    sp, accumulator = regs.rsp, regs.rsp + 0x34
    input_amount = struct.unpack('<f', cpu.read(accumulator + 0x1c, 4))[0]
    assert input_amount > 0.0
    body = contact.PARENT
    passenger_sp = sp - 0xc
    copy_start = passenger_sp - 0xbc + 0x34
    spans = [(select(start, profile), select(start, profile) + end - start) for start, end, *_ in RANGES]
    provider_entries = {start for start, _ in spans[1:]}
    entries, sites, reads, stores, entry_flags_masks = [], [], [], [], []

    def source(pc):
        return select(pc, profile)

    while regs.rip != source(CONTINUE):
        pc = regs.rip
        assert len(sites) < 370 and any(start <= pc < end for start, end in spans), (case.name, profile, hex(pc))
        if pc in provider_entries:
            entries.append((pc, contact.frame(cpu, regs)))
            if pc == source(MODEL):
                mask = FLAGS_AFTER_SHIFT_TWO
            elif pc in {source(site) for site in (SHIELD_DAMAGE, SCALE, MATERIAL, PASSENGERS)}:
                mask = FLAGS_NO_AUXILIARY
            elif pc == source(NEXT_PASSENGER) and len(entries) == 3:
                mask = FLAGS_NO_AUXILIARY
            else:
                mask = FLAGS_DEFINED
            entry_flags_masks.append(mask)
        if pc == source(SHIELD_DAMAGE):
            assert cpu.read(regs.rsp, 20) == impact.words(source(0xda633), setup.VICTIM, damage_fields,
                                                        request, accumulator)
        elif pc == source(PASSENGERS):
            assert regs.rsp == passenger_sp
            assert cpu.read(regs.rsp, 12) == impact.words(source(CONTINUE), request, setup.VICTIM)
        elif pc == source(CAPACITY):
            assert regs.rax == setup.VICTIM and contact.word(cpu, regs.rsp) == source(0xdb713)
        elif pc == source(MATERIAL):
            assert cpu.read(regs.rsp, 8) == impact.words(source(0xdb756), 0xffff)
        elif pc == source(MODEL):
            assert regs.rcx == setup.VICTIM and contact.word(cpu, regs.rsp) == source(0xdd7b4)
        elif pc == source(NEXT_PASSENGER):
            assert regs.rsi == passenger_sp - 0xbc + 0x24
            expected = 0xdd81a if len(entries) == 3 else 0xdd96b
            assert contact.word(cpu, regs.rsp) == source(expected)
        elif pc == source(COPY):
            copied = 0x22 - regs.rcx
            assert 0 <= copied < 0x22
            assert (regs.rsi, regs.rdi) == (request + 4 * copied, copy_start + 4 * copied)
        op = code.at(pc)
        assert cpu.read(pc, op.size) == op.bytes
        sites.append(pc)
        operands = [(regs.rsi, 4)] if pc == source(COPY) else attribution.read_operands(op, regs)
        for address, size in operands:
            assert any(at <= address and address + size <= at + length for at, length in sizes.items()), (
                case.name, profile, hex(pc), hex(address), size)
            reads.append([pc, address, size, cpu.read(address, size).hex()])
        destinations = [(regs.rdi, 4)] if pc == source(COPY) else contact.destinations(op, regs)
        pending = [(address, size, cpu.read(address, size).hex()) for address, size in destinations]
        regs = impact.step(cpu, regs, code)
        stores.extend([pc, address, old, cpu.read(address, size).hex()] for address, size, old in pending)

    assert regs.rsp == sp
    expected = []
    if case.guard:
        branch = source(BRANCHES[case.guard])
        assert branch in sites and not stores, (case.name, profile, sites)
    elif case.shield:
        expected = [SHIELD_DAMAGE]
        expected_current = max(current, 0.0)
        expected_amount = 0.0 if case.shield == 'blocked' else input_amount
        if case.shield in ('active', 'spill'):
            expected.extend((CAPACITY, SCALE, DIFFICULTY, MATERIAL))
            normalized = ancestor.float32(ancestor.float32(1.0 / 80.0) * input_amount)
            remaining = ancestor.float32(current - normalized)
            expected_current = max(0.0, remaining)
            expected_amount = ancestor.float32(-remaining * 80.0) if remaining < 0.0 else 0.0
            assert cpu.read(accumulator + 0x20, 4) == struct.pack('<f', normalized)
        assert cpu.read(body + 0xf0, 4) == struct.pack('<f', expected_current), (case.name, profile)
        assert cpu.read(accumulator + 0x1c, 4) == struct.pack('<f', expected_amount), (case.name, profile)
    elif case.vehicle:
        expected = [PASSENGERS, MODEL, NEXT_PASSENGER]
        if case.passenger:
            expected.append(NEXT_PASSENGER)
            assert source(0xdd882) in sites and source(0xdd95d) not in sites
        copies = [row for row in stores if row[0] == source(COPY)]
        assert [(address, new) for _, address, _, new in copies] == [
            (copy_start + 4 * i, cpu.read(request + 4 * i, 4).hex()) for i in range(0x22)]
        original_flags = contact.word(cpu, request + 4)
        assert contact.word(cpu, copy_start + 4) == original_flags | 0x200

    assert [pc for pc, _ in entries] == [source(pc) for pc in expected], (case.name, profile, entries)
    mask = FLAGS_NO_AUXILIARY if case.guard in ('class', 'model', 'model_flags') else FLAGS_DEFINED
    return dict(name=case.name, profile=profile, entry=source(ENTRY), exit=regs.rip, flags_mask=mask,
                before=before, after=contact.frame(cpu, regs), reads=reads, stores=stores, sites=sites, entries=entries,
                entry_flags_masks=entry_flags_masks,
                banks=[[address, raw.hex(), cpu.read(address, len(raw)).hex()] for address, raw in initial.items()])


def capture_all(scratch, cases=CASES):
    stock, models, donors = local.stock_damage_reference(), setup.authored_models(), ancestor.authored_donors()
    difficulty = authored_difficulty()
    rows = []
    for profile, image in attribution.authenticate().items():
        code = contact._Code(image, '.text')
        authenticate(image, code, profile)
        regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *setup.REGIONS,
                   (0x80513000, 0x2000), (0x80a16000, 0x4000)]
        path = scratch / f'original-damage-force-{profile}.elf'
        with contact.OriginalAudioCpu(image, path, 0x27f, 0x1f80, regions, source_bank_bytes=0x30000) as cpu:
            rows.extend(capture(cpu, image, code, stock, profile, seed, case, models, donors, difficulty)
                        for seed, case in enumerate(cases))
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    rows = capture_all(scratch)
    (scratch / 'damage-force.json').write_text(json.dumps(rows))
    copy_sites = {select(COPY, profile) for profile in attribution.PROFILE}
    report = dict(passed=True, original_ranges=RANGES, reference_cpu='hardware Linux IA-32',
                  image_sha256={profile: info[1] for profile, info in attribution.PROFILE.items()},
                  source_sha256=contact.sha(Path(__file__).read_bytes()), scratch=str(scratch), retained_large_artifacts=[],
                  cairo_sha256=setup.CAIRO_PIN, difficulty_slice_sha256=DIFFICULTY_PIN,
                  declared_controls=[
                      'The original staged Lockout melee supplies the incoming frame and pending amount.',
                      'Receiver shield values, timer sentinel, absent actor, runtime flags, and section gates are declared.',
                      'Vehicle cases use authentic Cairo Warthog tags with declared empty or unassigned child topology.',
                  ],
                  cases=[dict(name=row['name'], profile=row['profile'], entry=row['entry'], exit=row['exit'],
                              entries=[entry for entry, _ in row['entries']], flags_mask=row['flags_mask'],
                              entry_flags_masks=row['entry_flags_masks'], instructions=len(row['sites']),
                              copy_writes=sum(pc in copy_sites for pc, *_ in row['stores']),
                              reads=len(row['reads']), stores=len(row['stores'])) for row in rows])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(f'{len(rows)} original damage force exits captured', flush=True)


if __name__ == '__main__':
    main()
