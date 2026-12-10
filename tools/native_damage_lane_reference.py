"""Capture the paired model lane, amount gates, and genuine counter calls."""

import argparse
from dataclasses import dataclass
import json
import os
from pathlib import Path
import struct

import native_damage_vitality_setup_reference as setup


contact, impact, attribution, local = setup.contact, setup.impact, setup.attribution, setup.local
engine = setup.engine
ENTRY, VITALITY, REPORT = 0xda271, 0xda427, 0xda777
COUNTER = 0x15f7d0
RANGES = (
    (ENTRY, VITALITY, 0xf50,
     '51188d531055690ca7b883cc91350116fe2ec46d8987ee313faf7020890fd37f',
     '58393a9f2ac6de4e9b17fc347053493adaa9b4d4faaa111aaa572cdaaeece415'),
    (COUNTER, 0x15f8af, 0x13e0,
     '59b7b5c7f78520c1d72d3c939d7aa79e01094f1a4139cecf9ddeb31a9ac878a3',
     '0574c39102b1f8a9628ce784279017259e76f93c081589eb9a8a23b1da5a2083'),
)
SOURCE_PLAYER = 0xb6560001
VICTIM_PLAYER = 0xaaa90002
PLAYER_POOL = contact.DYNAMIC + 0x2d000
PLAYER_ROWS = PLAYER_POOL + 0x100
EVENT = 0x0123
SHIELD = 0x41480000


@dataclass(frozen=True)
class Case:
    name: str
    donor: str | None = 'marine'
    positive: bool = True
    lane: int | None = None
    variant: int | None = None
    amount: int | None = None
    secondary: int = 0
    request_gate: int = 0
    shield: bool = False
    section: int | None = None
    flag_section: bool = False
    changed_model: bool = False
    event: str | None = None


CASES = (
    Case('original_melee_without_damage_model', donor=None, positive=False),
    Case('authored_smg_zero_info', donor='smg', positive=False),
    Case('authored_marine_default_lane_and_section'),
    Case('authored_chief_default_lane_and_section', donor='chief'),
    Case('marine_authored_part_and_collision_material', lane=7, variant=0),
    Case('chief_authored_part_and_collision_material', donor='chief', lane=6, variant=1),
    Case('lane_at_authored_count', lane=53),
    Case('negative_section_guard', section=-1),
    Case('section_at_authored_count', section=3),
    Case('model_disappears_before_section_lookup', positive=False, changed_model=True),
    Case('zero_damage_final_report', positive=False, amount=0),
    Case('zero_damage_preserves_shield_material', donor='chief', positive=False, amount=0, shield=True),
    Case('stock_section_selection_with_declared_flag', donor='chief', positive=False,
         amount=0, shield=True, flag_section=True, variant=0),
    Case('zero_damage_admitted_by_request_byte', amount=0, request_gate=1),
    Case('zero_damage_admitted_by_secondary_amount', amount=0, secondary=0x3f400000),
    Case('negative_damage_and_no_secondary_amount', positive=False, amount=0xbf800000, shield=True),
    Case('unordered_comparisons_leave_no_effect', positive=False, amount=0x7fc12345),
    Case('counter_event_without_attacker_player', event='absent_attacker'),
    Case('counter_event_for_nonunit', donor='smg', positive=False, event='nonunit'),
    Case('counter_event_without_victim_player', event='absent_victim'),
    Case('counter_event_executes_original_provider_no_engine', event='resolves_both_players'),
)


def select(actual, profile):
    if profile == 'tu15':
        return actual
    for start, end, shift, *_ in RANGES:
        if start <= actual < end:
            return actual - shift
    return actual - 0xf50


def verify_source(image, code, profile):
    setup.authenticate(image, code, profile)
    for start, end, _, old_pin, new_pin in RANGES:
        assert contact.sha(image.read(select(start, profile), end - start)) == (new_pin if profile == 'tu15' else old_pin)
    for site, target in ((0xda2a4, COUNTER), (0xda2bb, REPORT), (0xda2cb, REPORT),
                         (0xda410, VITALITY), (0xda417, VITALITY), (0xda421, REPORT)):
        assert code.at(select(site, profile)).operands[0].imm == select(target, profile)


def prepare(cpu, image, code, stock, profile, seed, case, models):
    stock_case = setup.Case(case.name, donor=case.donor)
    _, sizes, request = setup.prepare(cpu, image, code, stock, profile, seed, stock_case, models)
    frame = impact.run_until(cpu, select(ENTRY, profile))
    assert frame.rbp == request and frame.rdx == contact.PARENT
    sp = frame.rsp
    assert contact.word(cpu, sp + 0x70) == setup.VICTIM

    def word(address, value, width=4):
        cpu.write(address, value.to_bytes(width, 'little', signed=value < 0))

    if case.lane is not None:
        word(sp + 0x110, case.lane, 2)
    if case.variant is not None:
        assert contact.word(cpu, sp + 0x10c) == setup.VICTIM
        word(sp + 0x118, case.variant, 2)
    if case.amount is not None:
        word(sp + 0x28, case.amount)
        word(request + 0x68, case.request_gate, 1)
        word(request + 0x58, case.secondary)
    if case.shield:
        word(contact.PARENT + 0xf0, SHIELD)
    if case.donor in ('marine', 'chief'):
        donor = setup.DONORS[case.donor]
        assert contact.word(cpu, sp + 0x24) == donor.info
        if case.section is not None:
            word(donor.info + 8, case.section, 2)
        if case.flag_section:
            count, rows = struct.unpack('<II', cpu.read(donor.info + 0xbc, 8))
            mdl_ptr = models[case.donor][1][0]
            variant_table = contact.word(cpu, mdl_ptr + 0x5c)
            section = struct.unpack('<h', cpu.read(variant_table + 20 * case.variant + 6, 2))[0]
            assert 0 <= section < count
            flags = rows + 56 * section + 4
            word(flags, contact.word(cpu, flags) | 0x100)
        if case.changed_model:
            word(models[case.donor][0][0] + 0x38, local.NONE)

    if case.event:
        word(request + 0x7e, EVENT, 2)
        if case.event != 'absent_attacker':
            word(request + 8, SOURCE_PLAYER)
        if case.event == 'resolves_both_players':
            word(contact.PARENT + 0x13c, VICTIM_PLAYER)
            definition = bytearray(0x48)
            struct.pack_into('<I', definition, 0x24, 0x21c)
            struct.pack_into('<I', definition, 0x38, 3)
            struct.pack_into('<I', definition, 0x44, PLAYER_ROWS)
            rows = bytearray(3 * 0x21c)
            struct.pack_into('<H', rows, (SOURCE_PLAYER & 0xffff) * 0x21c, SOURCE_PLAYER >> 16)
            struct.pack_into('<H', rows, (VICTIM_PLAYER & 0xffff) * 0x21c, VICTIM_PLAYER >> 16)
            setup.mount(cpu, sizes, engine.PROFILES[profile].player_cell, impact.words(PLAYER_POOL))
            setup.mount(cpu, sizes, PLAYER_POOL, definition)
            setup.mount(cpu, sizes, PLAYER_ROWS, rows)
    return frame, sizes, request


def capture(cpu, image, code, stock, profile, seed, case, models):
    regs, sizes, request = prepare(cpu, image, code, stock, profile, seed, case, models)
    before = contact.frame(cpu, regs)
    initial = {address: cpu.read(address, size) for address, size in sizes.items()}
    expected = select(VITALITY if case.positive else REPORT, profile)
    spans = [(select(start, profile), select(start, profile) + end - start) for start, end, *_ in RANGES]
    entries, sites, reads, stores = [], [], [], []
    while regs.rip not in (select(VITALITY, profile), select(REPORT, profile)):
        pc = regs.rip
        assert len(sites) < 140 and any(start <= pc < end for start, end in spans), (case.name, hex(pc))
        if pc == select(COUNTER, profile):
            assert regs.rax == VICTIM_PLAYER
            assert cpu.read(regs.rsp, 12) == impact.words(select(0xda2a9, profile), SOURCE_PLAYER, EVENT)
            entries.append((pc, contact.frame(cpu, regs)))
        op = code.at(pc)
        assert cpu.read(pc, op.size) == op.bytes
        sites.append(pc)
        reads.extend([pc, address, size, cpu.read(address, size).hex()]
                     for address, size in attribution.read_operands(op, regs))
        pending = [(address, size, cpu.read(address, size).hex())
                   for address, size in contact.destinations(op, regs)]
        regs = impact.step(cpu, regs, code)
        stores.extend([pc, address, old, cpu.read(address, size).hex()] for address, size, old in pending)

    assert regs.rip == expected and regs.rsp == before['gp'][4], (case.name, hex(regs.rip), hex(expected))
    assert bool(entries) == (case.event == 'resolves_both_players')
    if case.event:
        assert cpu.read(request + 0x7e, 2) == (b'\xff\xff' if entries else struct.pack('<H', EVENT))
    if case.variant is not None:
        assert select(0xda346, profile) in sites and not select(0xda35d, profile) in sites
    if case.lane == 7 or case.lane == 6:
        assert cpu.read(regs.rsp + 0x3c, 2) == b'\x01\x00'
    if case.shield:
        shield_published = case.amount == 0 and not case.flag_section
        assert (select(0xda40a, profile) in sites) == shield_published
        if shield_published:
            assert contact.word(cpu, request + 0x78) == SHIELD
    if case.flag_section:
        assert cpu.read(regs.rsp + 0x17, 1) == b'\x01'
    after = contact.frame(cpu, regs)
    if case.name == 'unordered_comparisons_leave_no_effect':
        assert after['fp'][2] & 1
    for _, address, size, _ in reads:
        assert any(base <= address and address + size <= base + len(raw) for base, raw in initial.items()), (
            case.name, hex(address), size)
    return dict(name=case.name, profile=profile, entry=select(ENTRY, profile), exit=regs.rip,
                before=before, after=after, reads=reads, stores=stores, sites=sites, entries=entries,
                banks=[[base, raw.hex(), cpu.read(base, len(raw)).hex()] for base, raw in initial.items()])


def capture_all(scratch, cases=CASES):
    stock = local.stock_damage_reference()
    models = setup.authored_models()
    rows = []
    for profile, image in attribution.authenticate().items():
        code = contact._Code(image, '.text')
        verify_source(image, code, profile)
        regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *setup.REGIONS]
        with contact.OriginalAudioCpu(image, scratch / f'original-damage-lane-{profile}.elf',
                                      0x27f, 0x1f80, regions, source_bank_bytes=0x20000) as cpu:
            rows.extend(capture(cpu, image, code, stock, profile, seed, case, models) for seed, case in enumerate(cases))
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    rows = capture_all(scratch)
    report = dict(passed=True, original_ranges=RANGES, reference_cpu='hardware Linux IA-32', scratch=str(scratch),
                  cases=[dict(name=r['name'], profile=r['profile'], exit=r['exit'], instructions=len(r['sites']),
                              reads=len(r['reads']), stores=len(r['stores'])) for r in rows])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(f'{len(rows)} original model lane and amount exits', flush=True)


if __name__ == '__main__':
    main()
