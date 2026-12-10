#!/usr/bin/env python3
"""Capture the original body damage and model region dispatch."""

import argparse
from dataclasses import dataclass
import json
import os
from pathlib import Path
import struct

import native_damage_force_ancestor_reference as higher
import native_damage_force_reference as force


setup, engine, contact = force.setup, force.engine, force.contact
impact, attribution, local = force.impact, force.attribution, force.local
ENTRY, CONTINUE = 0xda681, 0xda6dd
REGIONS, BODY_DAMAGE, SPILL = 0xda830, 0xdb200, 0xdb570
MODEL, SCALE, DIFFICULTY = force.MODEL, force.SCALE, force.DIFFICULTY
RANGES = (
    (ENTRY, CONTINUE, 0xf50, 'cd481976ba391b475f9aacf259436997c583b5d6048ec46fafbf7d096a08e4c4',
     'cd481976ba391b475f9aacf259436997c583b5d6048ec46fafbf7d096a08e4c4'),
    (REGIONS, 0xdad28, 0xf50, '4c74db70e76f05aee787e133d361a573dd45890eacc3250e970fa2560ef4d840',
     '1d53b56277edd111009a1e848ec16377ce84fe213d55c529f46a8d930094892d'),
    (BODY_DAMAGE, 0xdb566, 0xf50, '178b6782f1082097b03533763cbbf8bb1bbda7809656d8d925e48ec1e8b45ef5',
     '266073b4f15b0dc03681dd4ee8851bc5fe9667849c7e2db86d0bc16cf847b81e'),
    (SPILL, 0xdb65e, 0xf50, '1d0b3f52e44a004b2ed6eba225c027ea5a89dac8812d8b9942eae5cb59673da6',
     'bbcad00fae1647254f1029d917be71eead801c3322a6f9e5a7bcbdf78c8ee5f5'),
) + tuple(next(row for row in force.RANGES if row[0] == address) for address in (MODEL, SCALE, DIFFICULTY))


@dataclass(frozen=True)
class Case:
    name: str
    request_flags: int = 1
    material: int = -1
    guard: str | None = None
    ancestor: str | None = None
    pending: bool = False


CASES = (
    Case('authored_marine_region_list_empty_and_zero_body_damage'),
    Case('high_request_flag_enters_empty_regions_and_signed_material_declines', request_flags=0x100, material=-2),
    Case('request_without_region_flags_still_checks_body_damage', request_flags=0),
    Case('receiver_flag_80_clears_pending_body_damage', request_flags=0, pending=True),
    Case('declared_effect_body_disable_stops_all_damage', guard='effect'),
    Case('declared_nonprimary_lane_declines_before_body_damage', guard='lane', ancestor='chief', request_flags=0),
    Case('authored_marine_ancestor_model_flag_declines_body_damage', guard='model', ancestor='marine', request_flags=0),
    Case('authored_chief_ancestor_checks_body_damage', ancestor='chief', request_flags=0),
)

BRANCHES = {'effect': 0xda689, 'lane': 0xda695, 'model': 0xda69e}


def select(actual, profile):
    if profile == 'tu15':
        return actual
    for start, end, shift, *_ in RANGES:
        if start <= actual < end:
            return actual - shift
    return actual - 0xf50


def authenticate(image, code, profile):
    force.authenticate(image, code, profile)
    for start, end, _, old_pin, new_pin in RANGES:
        assert contact.sha(image.read(select(start, profile), end - start)) == (new_pin if profile == 'tu15' else old_pin)
    for pc, target in ((0xda6bc, REGIONS), (0xda6d4, BODY_DAMAGE), (0xda870, MODEL), (0xdb238, SPILL),
                       (0xdb3fb, SCALE), (0x1f1a4f, DIFFICULTY)):
        assert code.at(select(pc, profile)).operands[0].imm == select(target, profile)
    for pc in BRANCHES.values():
        assert code.at(select(pc, profile)).operands[0].imm == select(CONTINUE, profile)


def prepare(cpu, image, code, stock, profile, seed, case, models, donors, difficulty):
    if case.ancestor:
        prior = next(row for row in higher.CASES if row.target == case.ancestor and not row.primary_bit_six)
        regs, sizes, request = higher.prepare(cpu, image, code, stock, profile, seed, prior, models)
        target, body = setup.ANCESTOR, setup.ANCESTOR_BODY
        donor = setup.DONORS[case.ancestor]
        # The earlier verified Marine ancestor has no eligible shield lane.
        # That case exits at the model guard before inspecting any spill.
    else:
        route = 'bypass' if case.pending else 'active'
        prior = next(row for row in force.CASES if row.shield == route)
        regs, sizes, request, _, _ = force.prepare(cpu, image, code, stock, profile, seed, prior, models,
                                                   donors, difficulty)
        target, body = setup.VICTIM, contact.PARENT
        donor = setup.DONORS['marine']
    sp = regs.rsp
    regs = impact.run_until(cpu, select(ENTRY, profile))
    index = int(case.ancestor is not None)
    assert (regs.rsp, regs.rbp, regs.rdi) == (sp, request, index)
    assert contact.word(cpu, sp + 0x70 + 4 * index) == target
    assert contact.word(cpu, sp + 0x18) == body and contact.word(cpu, body) == donor.tag
    assert contact.word(cpu, sp + 0x38) == donor.info and contact.word(cpu, donor.info) == donor.flags
    assert contact.word(cpu, sp + 0x1c) == index
    mapped_stack = min(at for at, size in sizes.items() if at <= sp < at + size)
    if sp - 0x200 < mapped_stack:
        sizes[sp - 0x200] = mapped_stack - (sp - 0x200)
    upstream_pending = struct.unpack('<f', cpu.read(sp + 0x50, 4))[0]
    assert (upstream_pending > 0) == (case.pending or case.ancestor == 'marine')
    spec = engine.PROFILES[profile]
    setup.mount(cpu, sizes, spec.globals_cell, impact.words(engine.MATG))
    setup.mount(cpu, sizes, engine.MATG + 0xf8, difficulty[0])
    setup.mount(cpu, sizes, engine.DIFFICULTY, difficulty[1])
    for at, bits in ((spec.literals[0], 0x3f800000), (spec.literals[1], 0), (spec.literals[1] + 0x28, 0x41200000)):
        assert image.read(at, 4) == cpu.read(at, 4) == impact.words(bits)
        sizes[at] = 4

    # Supply declared live receiver health and an empty child list at the
    # completed upstream boundary. The actual Marine model has no regions.
    cpu.write(body + 0x10, impact.words(local.NONE))
    cpu.write(body + 0xe4, struct.pack('<f', 80.0))
    cpu.write(body + 0xec, struct.pack('<f', 0.75))
    cpu.write(request + 4, impact.words(case.request_flags))
    cpu.write(request + 0x7c, struct.pack('<h', case.material))
    fields = contact.word(cpu, sp + 0x20)
    if case.guard == 'effect':
        flags = contact.word(cpu, fields + 4)
        cpu.write(fields + 4, impact.words(flags | 0x40))
    elif case.guard == 'lane':
        assert cpu.read(sp + 0x13, 1) == b'\x01'
        cpu.write(sp + 0x13, b'\x00')
    if case.ancestor:
        assert cpu.read(sp + 0x13, 1) == bytes([int(case.guard != 'lane')])
    return regs, sizes, request, fields, body, target, donor


def capture(cpu, image, code, stock, profile, seed, case, models, donors, difficulty):
    regs, sizes, request, fields, body, target, donor = prepare(cpu, image, code, stock, profile, seed,
                                                               case, models, donors, difficulty)
    before = contact.frame(cpu, regs)
    initial = {address: cpu.read(address, size) for address, size in sizes.items()}
    sp, accumulator = regs.rsp, regs.rsp + 0x34
    incoming = cpu.read(accumulator + 0x1c, 4)
    expects_regions = not case.guard and bool(case.request_flags & 0x101)
    spans = [(select(start, profile), select(start, profile) + end - start) for start, end, *_ in RANGES]
    provider_entries = {start for start, _ in spans[1:]}
    entries, entry_flags_masks, sites, reads, stores = [], [], [], [], []

    def source(pc):
        return select(pc, profile)

    while regs.rip != source(CONTINUE):
        pc = regs.rip
        assert len(sites) < 250 and any(start <= pc < end for start, end in spans), (case.name, profile, hex(pc))
        if pc in provider_entries:
            entries.append((pc, contact.frame(cpu, regs)))
            mask = force.FLAGS_NO_AUXILIARY
            if pc in (source(MODEL), source(SPILL)):
                mask = force.FLAGS_AFTER_SHIFT_TWO
            elif pc == source(DIFFICULTY) or (pc == source(BODY_DAMAGE) and expects_regions):
                mask = force.FLAGS_DEFINED
            entry_flags_masks.append(mask)
        if pc == source(REGIONS):
            args = impact.words(source(0xda6c1), request, int.from_bytes(incoming, 'little'), target, accumulator)
            assert cpu.read(regs.rsp, len(args)) == args
        elif pc == source(MODEL):
            assert regs.rcx == target and contact.word(cpu, regs.rsp) == source(0xda875)
        elif pc == source(0xda875):
            assert regs.rax == donor.info
        elif pc == source(BODY_DAMAGE):
            assert regs.rdi == accumulator
            args = impact.words(source(0xda6d9), target, fields, request)
            assert cpu.read(regs.rsp, len(args)) == args
        elif pc == source(SPILL):
            assert (regs.rax, regs.rcx, regs.rbx) == (target, accumulator, fields)
            assert cpu.read(regs.rsp, 8) == impact.words(source(0xdb23d), request)
        elif pc == source(SCALE):
            assert regs.rax == 1 and contact.word(cpu, regs.rsp) == source(0xdb400)
        elif pc == source(DIFFICULTY):
            assert regs.rcx == 1 and cpu.read(regs.rsp, 8) == impact.words(source(0x1f1a54), 1)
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

    assert regs.rsp == sp and regs.rdi == int(case.ancestor is not None)
    expected = []
    if case.guard:
        assert sites[-1] == source(BRANCHES[case.guard]) and not stores
    else:
        if expects_regions:
            expected.extend((REGIONS, MODEL))
            assert source(0xda8c5) in sites and source(0xda8cb) not in sites
            assert source(0xdac63) in sites and source(0xdac70) not in sites
        expected.extend((BODY_DAMAGE, SPILL, SCALE, DIFFICULTY))
        assert source(0xdb24a) in sites and source(0xdb250) not in sites
        assert source(0xdb418) in sites and source(0xdb41a) not in sites
        assert [row[3] for row in stores if row[0] == source(0xdb244)] == ['00000000']
        assert [row for row in stores if row[1] == accumulator + 0x1c] == [
            [source(0xdb55a), accumulator + 0x1c, incoming.hex(), incoming.hex()]]
        assert cpu.read(body + 0xec, 4) == struct.pack('<f', 0.75)
        assert (source(0xdb5a1) in sites) == case.pending
        assert (source(0xdb5d4) in sites) == (case.material < -1)
    assert [pc for pc, _ in entries] == [source(pc) for pc in expected], (case.name, profile, entries)
    return dict(name=case.name, profile=profile, entry=source(ENTRY), exit=regs.rip,
                flags_mask=force.FLAGS_NO_AUXILIARY if case.guard else force.FLAGS_DEFINED,
                before=before, after=contact.frame(cpu, regs), reads=reads, stores=stores, sites=sites, entries=entries,
                entry_flags_masks=entry_flags_masks,
                banks=[[address, raw.hex(), cpu.read(address, len(raw)).hex()] for address, raw in initial.items()])


def capture_all(scratch, cases=CASES):
    stock, models = local.stock_damage_reference(), setup.authored_models()
    donors, difficulty = force.ancestor.authored_donors(), force.authored_difficulty()
    rows = []
    for profile, image in attribution.authenticate().items():
        code = contact._Code(image, '.text')
        authenticate(image, code, profile)
        regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *setup.REGIONS, (0x80513000, 0x2000)]
        path = scratch / f'original-damage-body-{profile}.elf'
        with contact.OriginalAudioCpu(image, path, 0x27f, 0x1f80, regions, source_bank_bytes=0x20000) as cpu:
            rows.extend(capture(cpu, image, code, stock, profile, seed, case, models, donors, difficulty)
                        for seed, case in enumerate(cases))
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    rows = capture_all(scratch)
    (scratch / 'damage-body.json').write_text(json.dumps(rows))
    report = dict(passed=True, original_ranges=RANGES, reference_cpu='hardware Linux IA-32',
                  image_sha256={profile: info[1] for profile, info in attribution.PROFILE.items()},
                  source_sha256=contact.sha(Path(__file__).read_bytes()), scratch=str(scratch), retained_large_artifacts=[],
                  cairo_sha256=setup.CAIRO_PIN,
                  declared_controls=[
                      'Each staged melee frame executes the actual original DA5D7 path before capture begins at DA681.',
                      'Declares healthy receiver vitality, empty children, signed material sentinels, request and guard flags.',
                      'The genuine archived Marine model has an empty region block. The Chief tests skip region processing.',
                  ],
                  cases=[dict(name=row['name'], profile=row['profile'], entry=row['entry'], exit=row['exit'],
                              entries=[entry for entry, _ in row['entries']], flags_mask=row['flags_mask'],
                              entry_flags_masks=row['entry_flags_masks'], instructions=len(row['sites']),
                              reads=len(row['reads']), stores=len(row['stores'])) for row in rows])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(f'{len(rows)} original body damage exits captured', flush=True)


if __name__ == '__main__':
    main()
