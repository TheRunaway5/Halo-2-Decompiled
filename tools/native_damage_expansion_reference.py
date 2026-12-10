#!/usr/bin/env python3
"""Capture original damage expansion, direction checks, and repeat team query."""

import argparse
from dataclasses import dataclass
import json
import os
from pathlib import Path
import struct

import native_damage_attribution_publish_reference as published


setup, engine = published.setup, published.engine
contact, impact, attribution, local = published.contact, published.impact, published.attribution, published.local
ENTRY, CONTINUE, DIRECTION, ANIMATION = 0xda4a2, 0xda538, 0xce4f0, 0x111d10
LOOKUP, TEAM, BITMAP = 0xbcdf0, published.TEAM, published.RELATION
COMPONENT_OFFSET = -0x80
ANIMATION_MODE = 0x06000084
RESULT_BYTE = 0x75
RANGES = (
    (ENTRY, CONTINUE, 0xf50, 'ec0fdcaf7cdcab233b3e94d50357cd2e51a981fe7332f6c1526cf52699ea5e3f',
     '3d06993349db7dd9332a0f9ce89008b2f1dd5a2b72bc087f8df4ed44c44755b9'),
    (DIRECTION, 0xce59c, 0x1090, 'c8b3b4bcedbadbf8a8d542e5678d0c52ee49cf474d5bb9ac76cc3332a1b32a38',
     'e516d88ea20cf67dd102387a000b3c425b51e41a604947bb3447d1d2af44db15'),
    (ANIMATION, 0x111d61, 0xf20, '95ee425875741d4c14177709f93c32a113f14589f8d503620119971901385e45',
     'b73fabaa54bbd36726ea73df8da4e5730d5f6418806e64df6bba820cb6cacdee'),
    next(row for row in engine.RANGES if row[0] == LOOKUP),
) + published.RANGES[1:]


@dataclass(frozen=True)
class Case:
    name: str
    donor: str = 'marine'
    direction: str = 'positive'
    gate: str | None = None
    mode: int = 0
    source: int = 1
    victim: int = 3
    ally: bool = False
    prior_ally: bool = False
    expands: bool = False
    flags: int = 1


CASES = (
    Case('declared_noninitial_ancestor_stops', gate='ancestor'),
    Case('declared_parented_receiver_stops', gate='parent'),
    Case('request_flag_200_stops', gate='flag', flags=0x201),
    Case('declared_nonlethal_side_effect_stops', gate='side_effect'),
    Case('checked_object_stale_salt_declines', direction='stale'),
    Case('checked_vehicle_declines_before_animation', direction='vehicle'),
    Case('biped_definition_bit_declines', direction='definition_bit'),
    Case('real_zero_direction_dot_declines', donor='chief', direction='zero'),
    Case('real_negative_direction_dot_declines', direction='negative'),
    Case('noncampaign_hostile_direction_expands', expands=True),
    Case('noncampaign_same_team_declines', source=3, ally=True),
    Case('chief_animation_mode_ignores_negative_dot', donor='chief', direction='mode_word',
         expands=True, flags=0x80000101),
    Case('receiver_protection_declines_after_direction', donor='chief', gate='protected'),
    Case('campaign_reverse_only_relationship_declines', mode=1, ally=True),
    Case('campaign_original_order_only_relationship_expands', mode=1, prior_ally=True, expands=True),
    Case('registered_slayer_same_team_declines', mode=2, source=3, ally=True),
    Case('registered_slayer_hostile_expands', donor='chief', mode=2, expands=True),
)


def select(actual, profile):
    if profile == 'tu15':
        return actual
    for start, end, shift, *_ in RANGES:
        if start <= actual < end:
            return actual - shift
    return actual - 0xf50


def authenticate(image, code, profile):
    published.authenticate(image, code, profile)
    for start, end, _, old_pin, new_pin in RANGES:
        assert contact.sha(image.read(select(start, profile), end - start)) == (new_pin if profile == 'tu15' else old_pin)
    for pc, target in ((0xda4d7, DIRECTION), (0xce4fc, LOOKUP), (0xce52a, ANIMATION), (0xda51b, TEAM)):
        assert code.at(select(pc, profile)).operands[0].imm == select(target, profile)


def prepare(cpu, image, code, stock, profile, seed, case, models):
    prior = published.Case(case.name, donor=case.donor, source=case.source, victim=case.victim,
                           mode=case.mode, allied=case.prior_ally, source_flags=case.flags)
    _, sizes, request = published.prepare(cpu, image, code, stock, profile, seed, prior, models)
    regs = impact.run_until(cpu, select(ENTRY, profile))
    sp = regs.rsp
    assert regs.rbp == request and contact.word(cpu, sp + 0x18) == contact.PARENT
    assert contact.word(cpu, sp + 0x1c) == 0 and contact.word(cpu, contact.PARENT + 0x14) == local.NONE
    damage_fields = contact.word(cpu, sp + 0x20)
    # The ordinary authored Lockout melee effect already selects this gate.
    assert cpu.read(damage_fields, 2) == b'\x02\x00'
    zero = 0x46a0e8 if profile == 'tu15' else 0x465048
    assert cpu.read(zero, 4) == image.read(zero, 4) == bytes(4)
    sizes[zero] = 4

    object_pool = setup.amount.action.OBJECT_HEADER
    cpu.write(object_pool + 0x24, impact.words(12))
    cpu.write(object_pool + 0x38, impact.words(0x40))
    header = impact.OBJECT_ROWS + (setup.VICTIM & 0xffff) * 12
    if case.direction == 'stale':
        cpu.write(header, struct.pack('<H', (setup.VICTIM >> 16) ^ 1))
    elif case.direction == 'vehicle':
        cpu.write(header + 3, b'\x01')
        cpu.write(contact.PARENT + 0xaa, b'\x01')
    elif case.direction == 'definition_bit':
        definition = models[case.donor][0][0]
        cpu.write(definition + 0xbe, bytes([cpu.read(definition + 0xbe, 1)[0] | 1]))

    if case.gate == 'ancestor':
        cpu.write(sp + 0x1c, impact.words(1))
    elif case.gate == 'parent':
        cpu.write(contact.PARENT + 0x14, impact.words(setup.ANCESTOR))
    elif case.gate == 'side_effect':
        cpu.write(damage_fields, b'\x00\x00')
    elif case.gate == 'protected':
        cpu.write(contact.PARENT + 0x10a, b'\x80')

    # A signed component offset and declared vectors exercise the actual
    # animation field lookup and scalar dot without a supplied child return.
    animation = bytearray(-COMPONENT_OFFSET)
    struct.pack_into('<I', animation, 0x68, local.NONE)
    if case.direction == 'mode_word':
        struct.pack_into('<I', animation, 0x68, 0xa9340001)
        struct.pack_into('<I', animation, 0, 0x8c230000)
        struct.pack_into('<I', animation, 0x70, ANIMATION_MODE)
        struct.pack_into('<I', animation, 0x7c, 0x03000023)
    setup.mount(cpu, sizes, contact.PARENT + COMPONENT_OFFSET, animation)
    cpu.write(contact.PARENT + 0x12a, struct.pack('<h', COMPONENT_OFFSET))
    cpu.write(contact.PARENT + 0x18c, struct.pack('<ff', 0.5, 1.0))
    direction = {'zero': (2.0, -1.0), 'negative': (-2.0, 0.0), 'mode_word': (-2.0, 0.0)}.get(case.direction, (2.0, 0.5))
    cpu.write(request + 0x3c, struct.pack('<ff', *direction))
    cpu.write(request + 0x84, bytes([RESULT_BYTE]))
    if case.mode == 1:
        bitmap = bytearray(cpu.read(engine.RELATION + 0xc4, 32))
        if case.ally:
            bit = case.source * 16 + case.victim
            bitmap[bit // 8] |= 1 << (bit % 8)
        cpu.write(engine.RELATION + 0xc4, bitmap)
    return regs, sizes, request


def capture(cpu, image, code, stock, profile, seed, case, models):
    regs, sizes, request = prepare(cpu, image, code, stock, profile, seed, case, models)
    before = contact.frame(cpu, regs)
    initial = {address: cpu.read(address, size) for address, size in sizes.items()}
    sp = regs.rsp
    spans = [(select(start, profile), select(start, profile) + end - start) for start, end, *_ in RANGES]
    provider_entries = {start for start, _ in spans[1:]}
    entries, sites, reads, stores = [], [], [], []

    def source(pc):
        return select(pc, profile)

    while regs.rip != source(CONTINUE):
        pc = regs.rip
        assert len(sites) < 240 and any(start <= pc < end for start, end in spans), (case.name, hex(pc))
        if pc in provider_entries:
            entries.append((pc, contact.frame(cpu, regs)))
        if pc == source(DIRECTION):
            assert cpu.read(regs.rsp, 12) == impact.words(source(0xda4dc), setup.VICTIM, request + 0x3c)
        elif pc == source(LOOKUP):
            assert regs.rax == setup.VICTIM and cpu.read(regs.rsp, 8) == impact.words(source(0xce501), 3)
        elif pc == source(ANIMATION):
            assert regs.rax == setup.VICTIM and (regs.rsi, regs.rdx) == (sp - 8, sp - 16)
            assert contact.word(cpu, regs.rsp) == source(0xce52f)
        elif pc == source(TEAM):
            assert ((regs.rcx & 0xffff), (regs.rsi & 0xffff)) == (case.source, case.victim)
            assert contact.word(cpu, regs.rsp) == source(0xda520)
        elif pc == source(BITMAP):
            assert regs.rdx == case.source * 16 + case.victim
        elif pc == source(0xda520):
            assert (regs.rax & 0xff) == int(not case.ally)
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
    uses_direction = case.gate in (None, 'protected')
    uses_animation = uses_direction and case.direction not in ('stale', 'vehicle')
    uses_team = case.gate is None and case.direction in ('positive', 'mode_word')
    expected = []
    if uses_direction:
        expected.extend((source(DIRECTION), source(LOOKUP)))
    if uses_animation:
        expected.append(source(ANIMATION))
    if uses_team:
        expected.append(source(TEAM))
        if case.mode == 1:
            expected.append(source(BITMAP))
        elif case.mode == 2:
            expected.extend((source(published.MEMBERSHIP), source(published.SLAYER)))
    assert [entry for entry, _ in entries] == expected, (case.name, entries)
    assert [pc for pc, address, *_ in stores if address == request + 0x84] == ([source(0xda532)] if case.expands else [])
    assert cpu.read(request + 0x84, 1) == bytes([(RESULT_BYTE & 0x3f) | 0x80 if case.expands else RESULT_BYTE])
    assert regs.rbx == ((before['gp'][3] & ~0xff) | 1 if case.expands else before['gp'][3])
    for pc, address, size, _ in reads:
        assert any(at <= address and address + size <= at + length for at, length in sizes.items()), (
            case.name, hex(pc), hex(address), size)
    return dict(name=case.name, profile=profile, entry=source(ENTRY), exit=regs.rip,
                before=before, after=contact.frame(cpu, regs), reads=reads, stores=stores, sites=sites, entries=entries,
                banks=[[address, raw.hex(), cpu.read(address, len(raw)).hex()] for address, raw in initial.items()])


def capture_all(scratch, cases=CASES):
    stock = local.stock_damage_reference()
    models = setup.authored_models()
    rows = []
    for profile, image in attribution.authenticate().items():
        code = contact._Code(image, '.text')
        authenticate(image, code, profile)
        regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *setup.REGIONS]
        with contact.OriginalAudioCpu(image, scratch / f'original-damage-expansion-{profile}.elf',
                                      0x27f, 0x1f80, regions, source_bank_bytes=0x20000) as cpu:
            rows.extend(capture(cpu, image, code, stock, profile, seed, case, models)
                        for seed, case in enumerate(cases))
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    rows = capture_all(scratch)
    (scratch / 'damage-expansion.json').write_text(json.dumps(rows))
    report = dict(passed=True, original_ranges=RANGES, reference_cpu='hardware Linux IA-32',
                  image_sha256={profile: info[1] for profile, info in attribution.PROFILE.items()},
                  source_sha256=contact.sha(Path(__file__).read_bytes()), scratch=str(scratch), retained_large_artifacts=[],
                  cases=[dict(name=row['name'], profile=row['profile'], entry=row['entry'], exit=row['exit'],
                              entries=[entry for entry, _ in row['entries']], instructions=len(row['sites']),
                              reads=len(row['reads']), stores=len(row['stores'])) for row in rows])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(f'{len(rows)} original damage expansion exits captured', flush=True)


if __name__ == '__main__':
    main()
