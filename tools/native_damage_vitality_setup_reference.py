#!/usr/bin/env python3
"""Capture the paired original damage model and per-target setup on IA-32."""

import argparse
from dataclasses import dataclass
import json
import os
from pathlib import Path
import struct

from inspect_multiplayer import Cache
import native_damage_engine_amount_reference as engine


amount, attribution, contact, impact, local = engine.amount, engine.attribution, engine.contact, engine.impact, engine.local
PREFIX, BACKEDGE, CONTINUE, EMPTY = 0xda179, 0xda1b2, 0xda271, 0xda81c
MODEL, MODEL_RETURN, REPEAT = 0xd80a0, 0xda180, 0xda24c
VICTIM = impact.PARENT_DATUM
ANCESTOR, ANCESTOR_BODY = 0x992a0020, contact.DYNAMIC + 0x2c000
STOCK_DEFINITION = contact.DYNAMIC + 0x29000
RANGES = (
    (PREFIX, CONTINUE, 0xf50, 'e56a15d666a64a71009cae970c38d093fd18e43ec1f0a54ef409252bb0830d44',
     'cebbe42299743be04e84027a9bae85359574aa05d81a958fb73cc2433ad15b40'),
    (MODEL, 0xd80f2, 0xf40, '375205b9059947c7cc78370e99e8659714d2cd4a998ac0cff5970ee5ced2b892',
     '0f6e2ed0fed84ed96f4d82b7a7f68275e8d4ba6c84fa0d1903d9b0a7f271787a'),
)
EMPTY_PIN = 'c3e423cdf8ecca8ef095125df8f82e0d274c3a6ed329a7fae4c2a862b27ca19f'
CAIRO = engine.CAIRO
CAIRO_PIN = engine.CAIRO_PIN


@dataclass(frozen=True)
class Donor:
    tag: int
    model: int
    group: str
    info: int
    flags: int
    tag_pin: str
    model_pin: str


DONORS = {
    'smg': Donor(0xe1c2004d, 0xe1c3004e, 'weap', 0, 0,
                 '1ec1dd435af9d82b898d012e52cf70567b63171594f92a855eee0a53cf5bf2c7',
                 'e22ed773c8d4363fa80f50f15ed40635f8a28da38566e82463973d15f2ef159c'),
    'marine': Donor(0xeb580925, 0xeb590926, 'bipd', 0x8072dbfc, 0,
                    '5df2bfc4955895c57b29ff1f2696442b2cde3d4820badf09895fb547bdc7f6f4',
                    'e5b5e66148f4d758e1190b5aa53c08da94363e647dbd6eae979db29a6256e255'),
    'chief': Donor(0xfb66192e, 0xfb67192f, 'bipd', 0x80970484, 3,
                   '0a387362dbdb9e9846ac42dd7236aa02c8053f7bd24430165bdf80c6b60158f1',
                   '11497cab280b92d03aa42b4af309d175049820ee5a53d4a946965e2ca547e350'),
}
REGIONS = ((0x80625000, 0x2000), (0x8072b000, 0x5000), (0x8096f000, 0x3000))


@dataclass(frozen=True)
class Case:
    name: str
    donor: str | None = None
    empty: bool = False
    ancestor: bool = False
    backedge: bool = False
    count: int | None = None
    flags: int | None = None


CASES = (
    Case('original_melee_no_model'),
    Case('empty_target_list_original_exit', empty=True),
    Case('authored_smg_model_with_zero_damage_info', donor='smg'),
    Case('authored_marine_damage_info', donor='marine'),
    Case('authored_master_chief_high_model_index', donor='chief'),
    Case('declared_negative_damage_info_count', donor='marine', count=-1),
    Case('declared_damage_info_bit_four', donor='marine', flags=0x10),
    Case('declared_damage_info_bit_six', donor='marine', flags=0x40),
    Case('first_ancestor_prepares_its_own_model_record', donor='marine', ancestor=True),
    Case('returning_ancestor_reaches_original_backedge', donor='marine', ancestor=True, backedge=True),
)


def source_address(actual, profile):
    if profile == 'tu15':
        return actual
    for first, end, delta, *_ in RANGES:
        if first <= actual < end:
            return actual - delta
    return actual - amount.DELTA


def authored_models():
    cache = Cache(contact.ROOT / CAIRO)
    try:
        assert contact.sha(cache.data) == CAIRO_PIN
        header = cache.u(0x10)
        tag_table = cache.u(header + 8) - (cache.u(header) - (header + 32))

        def read(datum, group, pin):
            definition = cache.tags[datum]
            assert definition['group'] == group
            start, length = definition['offset'], definition['size']
            row = tag_table + (datum & 0xffff) * 0x10
            raw = bytes(cache.data[row:row + 0x10])
            payload = bytes(cache.data[start:start + length])
            address = start + cache.magic
            assert raw[4:] == impact.words(datum, address, length)
            assert contact.sha(payload) == pin
            return address, raw, payload

        rows = {}
        for name, donor in DONORS.items():
            definition = read(donor.tag, donor.group, donor.tag_pin)
            model = read(donor.model, 'hlmt', donor.model_pin)
            assert struct.unpack_from('<I', definition[2], 0x38)[0] == donor.model
            assert struct.unpack_from('<II', model[2], 0x60) == (int(donor.info != 0), donor.info)
            if donor.info:
                assert struct.unpack_from('<I', model[2], donor.info - model[0])[0] == donor.flags
            rows[name] = (definition, model)
        return rows
    finally:
        cache.data.close()
        cache.stream.close()


def authenticate(image, code, profile):
    amount.authenticate(image, code, profile)
    for start, end, shift, disc_pin, tu15_pin in RANGES:
        actual = start if profile == 'tu15' else start - shift
        assert contact.sha(image.read(actual, end - start)) == (tu15_pin if profile == 'tu15' else disc_pin)
    empty = source_address(EMPTY, profile)
    assert contact.sha(image.read(empty, 0xc)) == EMPTY_PIN
    for pc, target in ((0xda17b, MODEL), (0xda1a9, EMPTY), (0xda1b8, 0xda1c0), (0xda815, BACKEDGE)):
        assert code.at(source_address(pc, profile)).operands[0].imm == source_address(target, profile)


def mount(cpu, sizes, address, data):
    cpu.write(address, data)
    sizes[address] = len(data)


def stock_target(stock, parent):
    body = bytearray(0x1d0)
    struct.pack_into('<I', body, 0, int(stock.target['datum'], 16))
    struct.pack_into('<I', body, 0x14, parent)
    body[0xaa] = 2
    struct.pack_into('<I', body, 0xb4, local.NONE)
    struct.pack_into('<I', body, 0x13c, local.NONE)
    return body


def prepare(cpu, image, code, stock, profile, seed, case, models):
    spec = engine.PROFILES[profile]
    flags = 0 if case.ancestor or case.empty else 1
    target = local.NONE if case.empty else VICTIM
    if spec.newer:
        fixture = next(row for row in local.CASES if row.no_model_damage)
        sizes, _, _, _ = local.prepare(cpu, image, code, stock, seed, fixture)
        regs = impact.run_until(cpu, 0xda0d0)
        original = cpu.read(regs.rsp, 0x1c)
        assert struct.unpack('<7I', original) == (0xd22fe, contact.word(cpu, regs.rsp + 4), VICTIM,
                                                  local.NONE, local.NONE, local.NONE, 0)
        request = contact.word(cpu, regs.rsp + 4)
    else:
        sizes, request = amount.declared_disc_caller(cpu, stock)
        regs = cpu.registers()
    assert contact.word(cpu, request) == stock.datum
    cpu.write(request + 4, impact.words(flags))
    cpu.write(regs.rsp + 8, impact.words(target))

    # The declared object records retain the original source identities and
    # stock metadata. The staged prefix has no engine or campaign modifier.
    tag_cell = 0x4f0414 if spec.newer else 0x4eb114
    values = {
        spec.engine_cell: impact.words(engine.ENGINE), engine.ENGINE + 0xc14: impact.words(0),
        spec.engine_table: impact.words(0), spec.options_cell: impact.words(engine.OPTIONS),
        engine.OPTIONS: bytes(0x10), tag_cell: impact.words(impact.TAGS),
        spec.object_cell: impact.words(amount.action.OBJECT_HEADER),
        impact.TAGS + (int(stock.target['datum'], 16) & 0xffff) * 0x10 + 8: impact.words(STOCK_DEFINITION),
        STOCK_DEFINITION: stock.target_definition,
    }
    pool = bytearray(cpu.read(amount.action.OBJECT_HEADER, 0x48) if spec.newer else bytes(0x48))
    struct.pack_into('<I', pool, 0x44, impact.OBJECT_ROWS)
    rows = bytearray(cpu.read(impact.OBJECT_ROWS, 0x40 * 12) if spec.newer else bytes(0x40 * 12))
    victim = stock_target(stock, ANCESTOR if case.ancestor else local.NONE)
    if case.donor:
        donor = DONORS[case.donor]
        for datum, (address, raw, payload) in zip((donor.tag, donor.model), models[case.donor], strict=True):
            values[impact.TAGS + (datum & 0xffff) * 0x10] = raw
            values[address] = payload
        model_base = models[case.donor][1][0]
        model_payload = bytearray(values[model_base])
        if case.count is not None:
            struct.pack_into('<i', model_payload, 0x60, case.count)
        if case.flags is not None:
            struct.pack_into('<I', model_payload, donor.info - model_base, case.flags)
        values[model_base] = model_payload
        struct.pack_into('<I', victim, 0, donor.tag)
        victim[0xaa] = 0 if donor.group == 'bipd' else 2
    struct.pack_into('<HBBII', rows, (VICTIM & 0xffff) * 12, VICTIM >> 16, 3, victim[0xaa], 0, contact.PARENT)
    if case.ancestor:
        struct.pack_into('<HBBII', rows, (ANCESTOR & 0xffff) * 12, ANCESTOR >> 16, 3, 2, 0, ANCESTOR_BODY)
        values[ANCESTOR_BODY] = stock_target(stock, local.NONE)
    values.update({amount.action.OBJECT_HEADER: pool, impact.OBJECT_ROWS: rows, contact.PARENT: victim})
    for address, raw in values.items():
        mount(cpu, sizes, address, raw)

    entry = BACKEDGE if case.backedge else PREFIX
    frame = impact.run_until(cpu, source_address(entry, profile))
    if case.backedge:
        assert contact.word(cpu, frame.rsp + 0x1c) == 0
        assert contact.word(cpu, frame.rsp + 0x70) == VICTIM
    else:
        assert frame.rbx == target
        assert frame.rdi == (0 if case.empty else 2 if case.ancestor else 1)
    return frame, sizes, request


def capture(cpu, image, code, stock, profile, seed, case, models=None):
    """Capture lookup and setup up to the live counter phase or empty epilogue."""
    models = authored_models() if models is None else models
    regs, sizes, request = prepare(cpu, image, code, stock, profile, seed, case, models)
    entry = regs.rip
    expected_exit = source_address(EMPTY if case.empty else CONTINUE, profile)
    selected = lambda pc: source_address(pc, profile)
    before = contact.frame(cpu, regs)
    initial = {address: cpu.read(address, size) for address, size in sizes.items()}
    ranges = [(selected(start), selected(start) + end - start) for start, end, *_ in RANGES]
    entries, sites, reads, stores = [], [], [], []
    model_result = None
    while regs.rip != expected_exit:
        pc = regs.rip
        assert len(sites) < 110 and any(start <= pc < end for start, end in ranges), (case.name, hex(pc))
        if pc == selected(MODEL):
            assert regs.rcx == (local.NONE if case.empty else VICTIM)
            assert contact.word(cpu, regs.rsp) == selected(MODEL_RETURN)
            entries.append((pc, contact.frame(cpu, regs)))
        elif pc == selected(MODEL_RETURN):
            model_result = regs.rax
        op = code.at(pc)
        assert cpu.read(pc, op.size) == op.bytes
        sites.append(pc)
        operands = [] if pc == selected(REPEAT) else attribution.read_operands(op, regs)
        reads.extend([pc, address, size, cpu.read(address, size).hex()] for address, size in operands)
        destinations = [(regs.rdi, 4)] if pc == selected(REPEAT) else contact.destinations(op, regs)
        pending = [(address, size, cpu.read(address, size).hex()) for address, size in destinations]
        regs = impact.step(cpu, regs, code)
        stores.extend([pc, address, old, cpu.read(address, size).hex()] for address, size, old in pending)

    initial_model = 0 if not case.donor or case.count is not None else DONORS[case.donor].info
    after = contact.frame(cpu, regs)
    assert len(entries) == int(not case.backedge)
    assert model_result == (None if case.backedge else initial_model)
    if not case.empty:
        prepared_model = 0 if case.ancestor and not case.backedge else initial_model
        assert contact.word(cpu, regs.rsp + 0x24) == prepared_model
        assert contact.word(cpu, regs.rsp + 0x18) == (ANCESTOR_BODY if case.ancestor and not case.backedge else contact.PARENT)
        assert contact.word(cpu, regs.rsp + 0x64) == (0 if case.ancestor and not case.backedge else 0x200)
        clears = [row for row in stores if row[0] == selected(REPEAT)]
        assert [(row[1], row[3]) for row in clears] == [(regs.rsp + 0x34 + 4 * i, '00000000') for i in range(13)]
    if initial_model and not case.backedge:
        flags = DONORS[case.donor].flags if case.flags is None else case.flags
        for offset, bit in ((0xf, 0x10), (0x12, 0x40)):
            assert cpu.read(before['gp'][4] + offset, 1) == bytes([int((flags & bit) == 0)])
    for pc, address, size, _ in reads:
        assert any(at <= address and address + size <= at + length for at, length in sizes.items()), (
            case.name, hex(pc), hex(address), size)
    return dict(name=case.name, profile=profile, entry=entry, exit=regs.rip, before=before, after=after,
                sites=sites, reads=reads, stores=stores, entries=entries, model_result=model_result, request=request,
                banks=[[address, raw.hex(), cpu.read(address, len(raw)).hex()] for address, raw in initial.items()])


def capture_all(scratch, cases=CASES):
    stock = local.stock_damage_reference()
    models = authored_models()
    rows = []
    for profile, image in attribution.authenticate().items():
        code = contact._Code(image, '.text')
        authenticate(image, code, profile)
        regions = [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000), *REGIONS]
        with contact.OriginalAudioCpu(image, scratch / f'original-vitality-setup-{profile}.elf',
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
    (scratch / 'damage-vitality-setup.json').write_text(json.dumps(rows))
    report = dict(passed=True, original_ranges=RANGES, reference_cpu='hardware Linux IA-32',
                  image_sha256={profile: info[1] for profile, info in attribution.PROFILE.items()},
                  cairo_cache_sha256=CAIRO_PIN, scratch=str(scratch), retained_large_artifacts=[],
                  source_sha256=contact.sha(Path(__file__).read_bytes()),
                  cases=[dict(name=row['name'], profile=row['profile'], entry=row['entry'], exit=row['exit'],
                              model_result=row['model_result'], instructions=len(row['sites']),
                              reads=len(row['reads']), stores=len(row['stores'])) for row in rows])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(f'{len(rows)} original model/vitality setup exits captured', flush=True)


if __name__ == '__main__':
    main()
