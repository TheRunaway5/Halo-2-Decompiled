#!/usr/bin/env python3
"""Capture original cached attribution publication and its real team queries."""

import argparse
from dataclasses import dataclass
import json
import os
from pathlib import Path
import struct

import native_damage_lane_reference as lane


setup, engine = lane.setup, lane.engine
contact, impact, attribution, local = lane.contact, lane.impact, lane.attribution, lane.local
ENTRY, CONTINUE, TEAM = 0xda427, 0xda4a2, 0x1e7810
TEAM_RETURN, RELATION, MEMBERSHIP, SLAYER = 0xda499, 0xc1e90, 0x160a60, 0x25bc70
OWNER_OBJECT, OWNER_PLAYER = 0xfb33000a, 0xe8aa0001
RANGES = (
    (ENTRY, CONTINUE, 0xf50, '97482125fa34b3354ef6a1cc71430433ef28b283fb829906d1008d09c0336d40',
     'cb5dbba3a5cc2ca6076a31280817cdf3a2a3bf164dfb29e228b348c261ad4726'),
    (TEAM, 0x1e787d, 0x48c0, 'bb37d71edc6e8998bda50927f2be9faef54388abef83248079d76e2b4d5f48ee',
     'bab08e8bf22ddd8779e4988b314eb094994e417e11edc1f184b6aa11a60fab39'),
) + tuple(row for row in engine.RANGES if row[0] in {RELATION, MEMBERSHIP, SLAYER})


@dataclass(frozen=True)
class Case:
    name: str
    donor: str = 'marine'
    mode: int = 0
    victim: int = 3
    source: int = 1
    unit: bool = True
    allied: bool = False
    amount_marker: bool = False
    source_flags: int = 1


CASES = (
    Case('marine_original_melee_source_none', source=-1),
    Case('chief_matching_non_campaign_teams', donor='chief', source=3, allied=True),
    Case('marine_different_non_campaign_teams'),
    Case('chief_campaign_relationship_bit_set', donor='chief', mode=1, allied=True),
    Case('marine_campaign_relationship_bit_clear', mode=1),
    Case('marine_campaign_last_relationship_bit', mode=1, victim=15, source=15, allied=True),
    Case('chief_campaign_negative_victim', donor='chief', mode=1, victim=-2),
    Case('marine_campaign_source_at_limit', mode=1, source=16),
    Case('marine_campaign_victim_none', mode=1, victim=-1),
    Case('chief_declared_nonunit_receiver', donor='chief', unit=False),
    Case('marine_declared_amount_marker_and_request_flags', source=3, allied=True, amount_marker=True,
         source_flags=0x80000105),
    Case('chief_registered_slayer_matching_teams', donor='chief', mode=2, source=3, allied=True),
    Case('marine_registered_slayer_different_teams', mode=2),
)


def select(actual, profile):
    if profile == 'tu15':
        return actual
    for start, end, shift, *_ in RANGES:
        if start <= actual < end:
            return actual - shift
    return actual - 0xf50


def authenticate(image, code, profile):
    lane.verify_source(image, code, profile)
    engine.authenticate(image, code, profile)
    for start, end, _, old_pin, new_pin in RANGES:
        assert contact.sha(image.read(select(start, profile), end - start)) == (new_pin if profile == 'tu15' else old_pin)
    for pc, target in ((0xda473, CONTINUE), (0xda489, CONTINUE), (0xda494, TEAM), (0xda49b, CONTINUE),
                       (0x1e785a, RELATION), (0x1e786d, MEMBERSHIP)):
        assert code.at(select(pc, profile)).operands[0].imm == select(target, profile)


def prepare(cpu, image, code, stock, profile, seed, case, models):
    spec = engine.PROFILES[profile]
    if case.mode == 2:
        engine.original_registration(cpu, spec)
    _, sizes, request = lane.prepare(cpu, image, code, stock, profile, seed, lane.Case(case.name, donor=case.donor), models)
    regs = impact.run_until(cpu, select(ENTRY, profile))
    assert regs.rbp == request
    assert contact.word(cpu, regs.rsp + 0x18) == contact.PARENT
    assert contact.word(cpu, regs.rsp + 0x30) == (setup.VICTIM & 0xffff) * 12
    saved_info = contact.word(cpu, regs.rsp + 0x24)
    assert saved_info == setup.DONORS[case.donor].info

    # Vary only the attribution, game relationship and receiver fields at the
    # actual vitality seam. The original prefix produced the model and packet.
    assert cpu.read(request + 8, 10) == impact.words(local.NONE, local.NONE) + b'\xff\xff'
    if case.source != -1:
        cpu.write(request + 8, impact.words(OWNER_PLAYER, OWNER_OBJECT) + struct.pack('<h', case.source))
    cpu.write(request + 4, impact.words(case.source_flags))
    cpu.write(contact.PARENT + 0x138, struct.pack('<h', case.victim))
    if not case.unit:
        cpu.write(contact.PARENT + 0xaa, b'\x02')
    if case.amount_marker:
        cpu.write(regs.rsp + 0x14, b'\x81')
    assert cpu.read(regs.rsp + 0x14, 1) == bytes([0x81 if case.amount_marker else 0])
    cpu.write(engine.OPTIONS + 8, impact.words(case.mode))

    if case.mode == 1:
        bits = bytearray(32)
        if case.allied:
            bit = case.victim * 16 + case.source
            bits[bit // 8] = 1 << (bit % 8)
        setup.mount(cpu, sizes, spec.relationship_cell, impact.words(engine.RELATION))
        setup.mount(cpu, sizes, engine.RELATION + 0xc4, bits)
    if case.mode == 2:
        cpu.write(engine.ENGINE + 0xc14, impact.words(2))
        assert contact.word(cpu, spec.engine_table + 8) == spec.slayer
        for cell in (spec.engine_table + 8, spec.slayer, spec.vtable + 0x6c):
            sizes[cell] = 4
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
        assert len(sites) < 120 and any(start <= pc < end for start, end in spans), (case.name, hex(pc))
        if pc in provider_entries:
            entries.append((pc, contact.frame(cpu, regs)))
        if pc == source(TEAM):
            assert regs.rcx == (contact.PARENT & 0xffff0000) | (case.victim & 0xffff)
            assert regs.rsi == (before['gp'][6] & 0xffff0000) | (case.source & 0xffff)
            assert contact.word(cpu, regs.rsp) == source(TEAM_RETURN)
        elif pc == source(RELATION):
            assert regs.rdx == case.victim * 16 + case.source
            assert cpu.read(regs.rsp, 8) == impact.words(source(0x1e785f), engine.RELATION + 0xc4)
        elif pc in (source(MEMBERSHIP), source(SLAYER)):
            resume, team, other = struct.unpack('<III', cpu.read(regs.rsp, 12))
            assert resume == source(0x1e7872) and ((team & 0xffff), (other & 0xffff)) == (case.victim, case.source)
        elif pc == source(TEAM_RETURN):
            assert (regs.rax & 0xff) == int(not case.allied)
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
    payload = cpu.read(request + 8, 10)
    assert cpu.read(contact.PARENT + 0xc2, 10) == payload[8:] + payload[:8]
    expected_providers = []
    if case.source != -1 and case.unit:
        expected_providers.append(source(TEAM))
        if case.mode == 1 and 0 <= case.victim < 16 and 0 <= case.source < 16:
            expected_providers.append(source(RELATION))
        if case.mode == 2:
            expected_providers.extend((source(MEMBERSHIP), source(SLAYER)))
    assert [entry for entry, _ in entries] == expected_providers
    expected_writes = [source(pc) for pc in (0xda43e, 0xda447, 0xda454)]
    if case.amount_marker:
        expected_writes.append(source(0xda466))
    if case.allied:
        expected_writes.append(source(0xda49d))
    assert [pc for pc, address, *_ in stores if address in (contact.PARENT + 0xc8, contact.PARENT + 0xc4,
                                                          contact.PARENT + 0xc2, sp + 0x64)] == expected_writes
    assert contact.word(cpu, sp + 0x64) == 0x200 | (0x20 if case.amount_marker else 0) | (0x10 if case.allied else 0)
    assert regs.rbx == ((case.source_flags >> 2) & ~0xfe)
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
        with contact.OriginalAudioCpu(image, scratch / f'original-attribution-publish-{profile}.elf',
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
    (scratch / 'damage-attribution-publish.json').write_text(json.dumps(rows))
    report = dict(passed=True, original_ranges=RANGES, reference_cpu='hardware Linux IA-32',
                  image_sha256={profile: info[1] for profile, info in attribution.PROFILE.items()},
                  source_sha256=contact.sha(Path(__file__).read_bytes()), scratch=str(scratch), retained_large_artifacts=[],
                  cases=[dict(name=row['name'], profile=row['profile'], entry=row['entry'], exit=row['exit'],
                              entries=[entry for entry, _ in row['entries']], instructions=len(row['sites']),
                              reads=len(row['reads']), stores=len(row['stores'])) for row in rows])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(f'{len(rows)} original attribution publications captured through the selected providers', flush=True)


if __name__ == '__main__':
    main()
