#!/usr/bin/env python3
"""Capture original hardware traces from the paired damage amount continuation."""

import argparse
from dataclasses import dataclass
import json
import os
from pathlib import Path
import struct

from inspect_multiplayer import Cache
import validate_native_damage_amount_tu15 as amount


attribution, contact, impact, local = amount.attribution, amount.contact, amount.impact, amount.local
PREFIX = 0xdc1e7
VICTIM = impact.PARENT_DATUM
SOURCE_PLAYER, TARGET_PLAYER = 0xc7960001, 0xae3b0002
ENGINE, OPTIONS, RELATION = (contact.DYNAMIC + offset for offset in (0x26000, 0x27000, 0x2b000))
PLAYER_POOL, PLAYER_ROWS = (contact.DYNAMIC + offset for offset in (0x2d000, 0x2d100))
MATG, DIFFICULTY = 0x80513000, 0x80514c7c
CAIRO = 'assets/disc/maps/01b_spacestation.map'
CAIRO_PIN = '5f79832ce3ae8035e547c5c673008802a4971fbf60551755fcc0553482843ae0'
MATG_PIN = '4d47e926fb7b42db1bd9db3ccd8382b26410858dfd35ac9130e93b30a494d496'

# TU1.5 first/exclusive end, TU1.1 first/exclusive end, and both byte pins.
PAIRED_RANGES = (
    (PREFIX, 0xdc2a9, 0xdb297, 0xdb359,
     'a37b99abd530eaeef91b0c431cee3f6c19544f420400566f6c219cc29b27d7d7',
     'cc4bf27b4fea1647d7c62f678f854707047149156f51b59c9c2e79b44c92200a'),
    (0xda030, 0xda0c9, 0xd90e0, 0xd9179,
     '30b1a4cfc6c7eb04617532492dda39eba8c016c0fca99388664cf40e14d3839f',
     '9f99d1f0922dddb53d995bdeb59e8c18efc89a884331a0120b86039f78a93515'),
    (0xbcdf0, 0xbce4b, 0xbbcb0, 0xbbd0b,
     'dc05250f949e327711a43c5ceb1588e14451b4ade6b8c87a582575e7d1447b05',
     '20cdd1cf45292ef1abaf4b95ed4b0d8d3e7280b244242ac890bbbfe0c93c72ae'),
    (0x160900, 0x160a4a, 0x15f520, 0x15f66a,
     'a3845a44b2f887d081e977f6520691f725c942acc59d0484a1a73175781e9094',
     '615e3c2e6a89b36099a469fea670c610d8fd05aad617c22a0672f12d9433dee6'),
    (0xc1e90, 0xc1eaf, 0x12c740, 0x12c75f,
     'c594aeebe16da725914d723528ff1fd431fdfaa1d9b677f793c0898c75a479a0',
     'c594aeebe16da725914d723528ff1fd431fdfaa1d9b677f793c0898c75a479a0'),
    (0x1f19b0, 0x1f19ca, 0x1ed090, 0x1ed0aa,
     'c80bc042d1dc0d1d4758943a1522c7ef54bf049c503ae14e4c8eba630ad8ce2a',
     '311b6c941647261a0b77d4201e93ffd1f6c33993bdfff9364d7db893c5b817ab'),
    (0x1f1950, 0x1f19ad, 0x1ed030, 0x1ed08d,
     'c1e55f9c44b1b54b9e445e515ab68a866c1213809d795cf1cc85f671007a5d39',
     '794747e789bd52fa5dea71214363c30884ed3429d4fb025e1536977f48dbbcfc'),
    (0x1629d0, 0x1629f4, 0x1615f0, 0x161614,
     '44e5b8cfb2b974a4801b3747cdd583e8e0d17ca60d9f5bed79763c164a12c518',
     'ed7305fe859a01907460faccf60159bfe67750fe939d368f7c45ace97c781f22'),
    (0x160a60, 0x160a81, 0x15f680, 0x15f6a1,
     '65b9c340dbe54b78e9ccbb17377aa28e2edda4bb01c4f92f61336b479448ff2e',
     'f1f377f91e394c604311d2d2ac92323894a45080689ccd251b61867984a63669'),
    (0x25bcc0, 0x25bd10, 0x253f40, 0x253f90,
     '03d27d5aa0a25d1aa2107cbd886dfbeb36199c3edea6c586b6e0973fad98655c',
     '169b444da9a3cd34d7ea9d7372a91b91ce14d201dd8094d6313055852e0e3625'),
    (0x25bc70, 0x25bc82, 0x253f10, 0x253f22,
     'd70c1b4992bce617a84f6507f560c6a98247f5b8e342a3b9aa4367fce3c2d8c6',
     'd70c1b4992bce617a84f6507f560c6a98247f5b8e342a3b9aa4367fce3c2d8c6'),
)
# Shared validator convention: TU1.5 range, TU1.5 minus TU1.1 shift, old and new pins.
RANGES = tuple((new, end, new - old, old_pin, new_pin)
               for new, end, old, _, new_pin, old_pin in PAIRED_RANGES)


@dataclass(frozen=True)
class Case:
    name: str
    designator: int = -1
    campaign: bool = False
    allied: bool = False
    difficulty: int = 3
    engine: bool = False
    target_player: int = local.NONE
    source_player: int = local.NONE
    unit_target: bool = False
    traits: bool = False
    same_team: bool = False


CASES = (
    Case('engine_absent_original_melee'),
    Case('engine_absent_noncampaign_designator', designator=3),
    Case('campaign_no_designator', campaign=True),
    Case('campaign_relationship_bit_set', designator=3, campaign=True, allied=True),
    Case('campaign_relationship_bit_clear', designator=3, campaign=True),
    Case('campaign_negative_designator', designator=-2, campaign=True, difficulty=-2),
    Case('campaign_out_of_range_designator', designator=16, campaign=True, difficulty=7),
    Case('registered_slayer_no_players', engine=True),
    Case('registered_slayer_attacker_none', engine=True, unit_target=True, target_player=TARGET_PLAYER),
    Case('registered_slayer_self', engine=True, unit_target=True,
         target_player=SOURCE_PLAYER, source_player=SOURCE_PLAYER),
)

TRAIT_CASES = (
    Case('registered_slayer_distinct_players', engine=True, unit_target=True,
         target_player=TARGET_PLAYER, source_player=SOURCE_PLAYER, traits=True),
    Case('registered_slayer_same_team', engine=True, unit_target=True,
         target_player=TARGET_PLAYER, source_player=SOURCE_PLAYER, traits=True, same_team=True),
)


@dataclass(frozen=True)
class Profile:
    newer: bool
    engine_cell: int
    engine_table: int
    options_cell: int
    relationship_cell: int
    object_cell: int
    globals_cell: int
    player_cell: int
    constructor: int
    constructor_end: int
    constructor_pin: str
    slayer: int
    vtable: int
    literals: tuple[int, ...]
    strength_table: int

    @property
    def delta(self):
        return 0 if self.newer else amount.DELTA

    def selected(self, actual):
        if self.newer:
            return actual
        for first, end, shift, *_ in RANGES:
            if first <= actual < end:
                return actual - shift
        raise ValueError(f'No paired source address for {actual:#x}')


PROFILES = {
    'disc': Profile(False, 0x4f10b8, 0x566084, 0x4edf18, 0x4fcdc4, 0x4e78d0, 0x4e791c, 0x4f01f4,
                    0x37eb40, 0x37eb96, '7c0be3d5f538629d6e1f495ca8240d9c0b94be44010e4de0607cb92902d44735',
                    0x487188, 0x463b48, (0x465030, 0x465048, 0x46509c, 0x46502c, 0x465090,
                                         0x446548, 0x4650d8), 0x15f66c),
    'tu15': Profile(True, 0x4f63b8, 0x56dfa0, 0x4f3218, 0x5020c4, 0x4ecbd0, 0x4ecc1c, 0x4f54f4,
                    0x3825d0, 0x382626, '17fc20f7da07fc017e7f93c5eabfa337272331bcadf3b720d7ade60d6a285187',
                    0x48c498, 0x468be8, (0x46a0d0, 0x46a0e8, 0x46a13c, 0x46a0cc, 0x46a130,
                                         0x449fd4, 0x46a178), 0x160a4c),
}


def authored_difficulty():
    cache = Cache(contact.ROOT / CAIRO)
    try:
        assert contact.sha(cache.data) == CAIRO_PIN
        tag = cache.tags[0xe1740000]
        assert tag['group'] == 'matg' and tag['name'] == 'globals\\globals'
        start = tag['offset']
        assert start + cache.magic == MATG
        payload = cache.data[start:start + tag['size']]
        assert contact.sha(payload) == MATG_PIN
        header = payload[0xf8:0x100]
        assert header == impact.words(1, DIFFICULTY)
        row = bytes(cache.data[DIFFICULTY - cache.magic:DIFFICULTY - cache.magic + 16])
        assert row == impact.words(0x3dcccccd, 0x3f333333, 0x3f800000, 0x3fc00000)
        return header, row
    finally:
        cache.data.close()
        cache.stream.close()


def authenticate(image, code, profile):
    amount.authenticate(image, code, profile)
    spec = PROFILES[profile]
    assert contact.sha(image.read(spec.constructor, spec.constructor_end - spec.constructor)) == spec.constructor_pin
    for new, new_end, old, old_end, new_pin, old_pin in PAIRED_RANGES:
        first, end, expected = (new, new_end, new_pin) if spec.newer else (old, old_end, old_pin)
        assert contact.sha(image.read(first, end - first)) == expected
    for source, target in ((0xdc200, 0xda030), (0xdc208, 0x160900), (0xdc262, 0xc1e90),
                           (0xdc27b, 0x1f19b0), (0x1f19c8, 0x1f1950)):
        assert code.at(spec.selected(source)).operands[0].imm == spec.selected(target)
    assert spec.vtable == struct.unpack('<I', image.read(spec.slayer, 4))[0]
    for offset, entry in ((0x6c, 0x25bc70), (0x8c, 0x25bcc0)):
        assert image.read(spec.vtable + offset, 4) == impact.words(spec.selected(entry))


def original_registration(cpu, spec):
    stack = amount.action.STACK - 0x80
    cpu.write(stack, impact.words(attribution.RETURN))
    cpu.prepare(spec.constructor, stack, {})
    frame = impact.run_until(cpu, attribution.RETURN)
    assert frame.rsp == stack + 4
    assert contact.word(cpu, spec.engine_table) == 0
    assert contact.word(cpu, spec.engine_table + 8) == spec.slayer


def prepare(cpu, image, code, stock, profile, seed, case, difficulty):
    spec = PROFILES[profile]
    if case.engine:
        original_registration(cpu, spec)

    if spec.newer:
        fixture = next(row for row in local.CASES if row.no_model_damage)
        sizes, _, _, _ = local.prepare(cpu, image, code, stock, seed, fixture)
        # The unmodified D2180/D8C20 call copies the declared cached attribution.
        cpu.write(impact.UNIT + 0xc2, struct.pack('<H', case.designator & 0xffff))
        cpu.write(impact.UNIT + 0xc4, impact.words(case.source_player))
        frame = impact.run_until(cpu, 0xda0d0)
        request = contact.word(cpu, frame.rsp + 4)
    else:
        sizes, request = amount.declared_disc_caller(cpu, stock)
        cpu.write(request + 8, impact.words(case.source_player))
        cpu.write(request + 0x10, struct.pack('<H', case.designator & 0xffff))

    frame = impact.run_until(cpu, amount.ENTRY - spec.delta)
    resume, output = struct.unpack('<2I', cpu.read(frame.rsp, 8))
    assert resume == 0xda11e - spec.delta and output == frame.rsp + 0x18
    assert frame.rax == request and frame.rbx == VICTIM
    assert cpu.read(request + 8, 10) == impact.words(case.source_player, local.NONE) + struct.pack('<H', case.designator & 0xffff)

    options = bytearray(0x188)
    struct.pack_into('<I', options, 8, int(case.campaign))
    struct.pack_into('<h', options, 0x132, case.difficulty)
    if case.traits:
        struct.pack_into('<I', options, 0x184, 0x3000)
    relationship = bytearray(0x20)
    if case.allied:
        bit = case.designator * 16 + 1
        relationship[bit // 8] = 1 << (bit % 8)

    cell = spec.engine_table + (8 if case.engine else 0)
    engine_value = cpu.read(cell, 4)
    assert engine_value == impact.words(spec.slayer if case.engine else 0)
    values = {
        spec.engine_cell: impact.words(ENGINE), ENGINE + 0xc14: impact.words(2 if case.engine else 0),
        cell: engine_value,
        spec.options_cell: impact.words(OPTIONS), OPTIONS: options,
        spec.relationship_cell: impact.words(RELATION), RELATION + 0xc4: relationship,
        spec.globals_cell: impact.words(MATG), MATG + 0xf8: difficulty[0], DIFFICULTY: difficulty[1],
    }
    immutable = {address: image.read(address, 4) for address in spec.literals}

    if case.engine:
        pool = bytearray(cpu.read(amount.action.OBJECT_HEADER, 0x48) if spec.newer else bytes(0x48))
        struct.pack_into('<I', pool, 0x24, 12)
        struct.pack_into('<I', pool, 0x38, 0x40)
        struct.pack_into('<I', pool, 0x44, impact.OBJECT_ROWS)
        rows = bytearray(cpu.read(impact.OBJECT_ROWS, 0x40 * 12) if spec.newer else bytes(0x40 * 12))
        index = (VICTIM & 0xffff) * 12
        kind = 0 if case.unit_target else 2
        struct.pack_into('<HBBII', rows, index, VICTIM >> 16, 3, kind, 0, contact.PARENT)
        size = max(sizes.get(contact.PARENT, 0), 0x140)
        target = bytearray(cpu.read(contact.PARENT, size) if spec.newer else bytes(size))
        target[0xaa] = kind
        struct.pack_into('<I', target, 0x14, local.NONE)
        struct.pack_into('<I', target, 0x13c, case.target_player)
        values.update({spec.object_cell: impact.words(amount.action.OBJECT_HEADER),
                       amount.action.OBJECT_HEADER: pool, impact.OBJECT_ROWS: rows, contact.PARENT: target})
    if case.traits:
        players = bytearray(3 * 0x21c)
        players[0x21c + 0xc0:0x21c + 0xc2] = bytes((1, 2))
        players[2 * 0x21c + 0xc0] = 1 if case.same_team else 2
        values.update({spec.player_cell: impact.words(PLAYER_POOL), PLAYER_POOL + 0x44: impact.words(PLAYER_ROWS),
                       PLAYER_ROWS: players})
        immutable.update({spec.slayer: image.read(spec.slayer, 4),
                          spec.vtable + 0x6c: image.read(spec.vtable + 0x6c, 4),
                          spec.vtable + 0x8c: image.read(spec.vtable + 0x8c, 4),
                          spec.strength_table: image.read(spec.strength_table, 16)})

    for address, data in values.items():
        cpu.write(address, data)
        sizes[address] = len(data)
    for address, data in immutable.items():
        assert cpu.read(address, len(data)) == data
        sizes[address] = len(data)
    frame = impact.run_until(cpu, PREFIX - spec.delta)
    assert frame.rbx == VICTIM and frame.rsi == request
    return frame, sizes, request, output, resume


def check_provider_entry(cpu, regs, spec, case):
    pc = regs.rip
    resume = contact.word(cpu, regs.rsp)
    if pc == spec.selected(0xda030):
        assert regs.rax == VICTIM and resume == spec.selected(0xdc205)
    elif pc == spec.selected(0x160900):
        assert (regs.rax, regs.rcx, resume) == (case.target_player, case.source_player, spec.selected(0xdc20d))
    elif pc == spec.selected(0xc1e90):
        assert regs.rdx == case.designator * 16 + 1
        assert (resume, contact.word(cpu, regs.rsp + 4)) == (spec.selected(0xdc267), RELATION + 0xc4)
    elif pc in (spec.selected(0x1f19b0), spec.selected(0x1f1950)):
        assert (resume, contact.word(cpu, regs.rsp + 4)) == (spec.selected(0xdc280), 0)
    elif pc == spec.selected(0x25bcc0):
        arguments = cpu.read(regs.rsp + 4, 8)
        assert (resume, arguments) in (
            (spec.selected(0x16099b), impact.words(case.source_player, 2)),
            (spec.selected(0x1609bb), impact.words(case.target_player, 3)),
        )
    elif pc == spec.selected(0x25bc70):
        assert resume == spec.selected(0x160a39)
        assert struct.unpack('<H', cpu.read(regs.rsp + 4, 2))[0] == 1
        assert struct.unpack('<H', cpu.read(regs.rsp + 8, 2))[0] == (1 if case.same_team else 2)


def capture(cpu, image, code, stock, profile, seed, case, difficulty=None):
    """Trace the residual and every reached provider until the real DA119 return."""
    spec = PROFILES[profile]
    difficulty = authored_difficulty() if difficulty is None else difficulty
    regs, sizes, request, output, resume = prepare(cpu, image, code, stock, profile, seed, case, difficulty)
    before = contact.frame(cpu, regs)
    initial_amount = contact.word(cpu, regs.rsp + 8)
    initial_banks = {address: cpu.read(address, size) for address, size in sizes.items()}
    spans = [(new, new_end) if spec.newer else (old, old_end) for new, new_end, old, old_end, *_ in PAIRED_RANGES]
    provider_entries = {start for start, _ in spans[1:]}
    entries, sites, reads, stores = [], [], [], []
    while regs.rip != resume:
        pc = regs.rip
        assert len(sites) < 300 and any(first <= pc < end for first, end in spans), (case.name, hex(pc))
        if pc in provider_entries:
            check_provider_entry(cpu, regs, spec, case)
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

    targets = [entry for entry, _ in entries]
    assert (spec.selected(0xda030) in targets) == case.engine
    assert (spec.selected(0x160900) in targets) == case.engine
    query = case.campaign and 0 <= case.designator < 16
    assert (spec.selected(0xc1e90) in targets) == query
    scaled = case.campaign and case.designator != -1 and not case.allied
    assert (spec.selected(0x1f19b0) in targets) == scaled
    assert (spec.selected(0x1f1950) in targets) == scaled
    assert (spec.selected(0x25bcc0) in targets) == case.traits
    assert (spec.selected(0x25bc70) in targets) == case.traits
    assert [row[0] for row in stores if row[1] == output] == ([0xdc288 - spec.delta] if scaled else [])
    assert [row[0] for row in stores if row[1] == request + 0x68] == ([0xdc223 - spec.delta] if case.same_team else [])
    # The comparison can load all the bytes read by the original fragment.
    for pc, address, size, _ in reads:
        assert any(at <= address and address + size <= at + length for at, length in sizes.items()), (
            case.name, hex(pc), hex(address), size)
    after = contact.frame(cpu, regs)
    assert after['gp'][4] == before['gp'][4] + 20
    assert cpu.read(output, 1) == bytes([int(scaled)])
    expected_scale = 1.0
    if scaled:
        selected = max(0, min(case.difficulty, 3))
        expected_scale = struct.unpack_from('<f', difficulty[1], selected * 4)[0]
    if case.traits:
        expected_scale = 0.0 if case.same_team else 0.375
    amount_float = struct.unpack('<f', impact.words(initial_amount))[0]
    assert after['xmm'][:8] == struct.pack('<f', amount_float * expected_scale).hex(), (case.name, after['xmm'][:8])
    return dict(name=case.name, profile=profile, before=before, after=after,
                sites=sites, reads=reads, stores=stores, entries=entries, exit=resume,
                output=output, request=request, initial_amount=initial_amount,
                banks=[[address, raw.hex(), cpu.read(address, len(raw)).hex()]
                       for address, raw in initial_banks.items()])


def capture_all(scratch, cases=CASES):
    stock = local.stock_damage_reference()
    difficulty = authored_difficulty()
    rows = []
    for profile, image in attribution.authenticate().items():
        code = contact._Code(image, '.text')
        authenticate(image, code, profile)
        regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), (MATG, 0x2000)]
        with contact.OriginalAudioCpu(image, scratch / f'original-engine-amount-{profile}.elf',
                                      0x27f, 0x1f80, regions) as cpu:
            rows.extend(capture(cpu, image, code, stock, profile, seed, case, difficulty)
                        for seed, case in enumerate(cases))
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--include-player-traits', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    rows = capture_all(scratch, CASES + TRAIT_CASES if args.include_player_traits else CASES)
    (scratch / 'damage-engine-amount.json').write_text(json.dumps(rows))
    report = dict(passed=True, original_ranges=RANGES, reference_cpu='hardware Linux IA-32',
                  image_sha256={profile: info[1] for profile, info in attribution.PROFILE.items()},
                  cairo_cache_sha256=CAIRO_PIN, matg_sha256=MATG_PIN, scratch=str(scratch),
                  source_sha256=contact.sha(Path(__file__).read_bytes()), retained_large_artifacts=[],
                  cases=[dict(name=row['name'], profile=row['profile'], exit=row['exit'],
                              entries=[entry for entry, _ in row['entries']],
                              instructions=len(row['sites']), reads=len(row['reads']), stores=len(row['stores']))
                         for row in rows])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(f'{len(rows)} original damage amount returns captured through the selected providers', flush=True)


if __name__ == '__main__':
    main()
