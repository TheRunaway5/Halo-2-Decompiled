#!/usr/bin/env python3
"""Compare the real BSP pre-switch object callback with unchanged TU1.5."""

import argparse
import copy
import hashlib
import json
import os
import struct
from pathlib import Path

import validate_native_campaign_map_player_creation_tu15 as foundation
from validate_native_campaign_map_player_creation_tu15 import (
    GAME, INPUTS, NEW_DEFAULT, NEW_PIN, OBSERVER, POOL, RECORDS, ROOT, SP, Xbe,
    _Code, abi, digest, physical, run, words,
)

CALLER, SELECTOR, ENTRY, RET = 0x191e1f, 0x11e8e0, 0xd73a0, 0x11e94d
TABLE, TABLE_BYTES, STATE = 0x44aee8, 0x990, INPUTS + 0x510
OBJ_GLOBAL, BSP_GLOBAL, SCENARIO_GLOBAL = 0x4ecbd0, 0x4ecbf4, 0x4ecc20
SCENARIO, BODIES = INPUTS + 0x700, RECORDS + 0x800
PINS = {
    SELECTOR: 'd7e6535262f502840a6b70045e225701493faf320fa022a39022c13fce3f3b93',
    ENTRY: 'a328f6662e60d5e9fa7312eed1a2aa930a532f38cb5d976b31811a02e096b16d',
    0xbcee0: '9fcd43e1d33e52115795c906d98e290446b60f4037e38fbfb15bed5d675eedbf',
}


def reference(image, scratch):
    foundation.PINS.update(PINS)
    foundation.reference(image, scratch)
    code = _Code(image, '.text')
    ins = code.at(CALLER)
    assert ins.mnemonic == 'call' and ins.operands[0].imm == SELECTOR
    metadata = scratch / 'metadata.json'
    layout = json.loads(metadata.read_text())
    layout['sites'].append(dict(instruction=CALLER, bytes=ins.bytes.hex(), operands=[dict(
        base=4, index=-1, scale=1, displacement=0xfffffffc, bytes=4, read=False, write=True)]))
    metadata.write_text(json.dumps(layout))
    sections = (('.activate_table', TABLE, TABLE_BYTES), ('.activation_globals', 0x4ec000, 0x1000),
        ('.selected_bsp', 0x474000, 0x1000))
    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    link = linker.read_text().rstrip()[:-1]
    with assembly.open('a') as output:
        for section, address, count in sections:
            assert f'0x{address:x}:' not in link
            link += f' {section} 0x{address:x}:{{*({section})}}'
            output.write(f'.section {section},"aw"\n.space 0x{count:x}\n')
    linker.write_text(link + '}\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])


def inputs(image):
    table = image.read(TABLE, TABLE_BYTES)
    assert hashlib.sha256(table).hexdigest() == 'f70578ed70f11062a2ec163cf0dda4529689c5d7bb325b74029adca4810cb635'
    callbacks = [struct.unpack_from('<I', table, slot * 0x24)[0] for slot in range(68)]
    assert [(slot, pointer) for slot, pointer in enumerate(callbacks) if pointer] == [(57, ENTRY)]
    attached, unassociated, eligible = (1, 4, 0x91e10005), (2, 0xff, 0xffffffff), (2, 4, 0xffffffff)
    cases = (
        ('same_callback_ordinal', 0, 0, (), RET, 0xd751a),
        ('same_callback_with_allocated_object', 3, 3, (eligible,), RET, 0xd751a),
        ('cold_empty_pool', -1, 0, (), RET, 0xd750e),
        ('empty_second_bsp', 0, 3, (), RET, 0xd750e),
        ('sparse_unused_header', -1, 0, (None,), RET, 0xd750e),
        ('ordinary_types_are_scanned', -1, 0, ((0, 0xff, 0xffffffff), (4, 0xff, 0xffffffff), (8, 0xff, 0xffffffff)), RET, 0xd74f6),
        ('selected_attached_object', 0, 3, (attached,), RET, 0xd74f6),
        ('selected_unassociated_object', 0, 3, (unassociated,), RET, 0xd74f6),
        ('several_skipped_objects', 0, 3, (None, attached, (0, 0xff, 0xffffffff), unassociated, attached), RET, 0xd74f6),
        ('select_structure_none_with_skipped_objects', 0, -1, (attached, unassociated), RET, 0xd74f6),
        ('admitted_attachment_provider', -1, 0, ((1, 1, 0xffffffff),), 0xd77a0, 0),
        ('active_attachment_provider_after_skips', 3, 2, (attached, None, (1, 0, 0xffffffff)), 0xd77a0, 0),
        ('admitted_structure_test_provider', -1, 0, (eligible,), 0xd7a20, 0),
        ('active_structure_test_provider_after_skips', 0, 3, (attached, unassociated, eligible), 0xd7a20, 0),
    )
    for number, (name, previous, requested, rows, terminal, publish) in enumerate(cases):
        stack = bytearray((i * 31 + number * 17) & 255 for i in range(0x4a0))
        struct.pack_into('<II', stack, 0x420, requested & 0xffffffff, 1)
        scenario = bytearray(0x218)
        struct.pack_into('<I', scenario, 0x210, 4)
        state = struct.pack('<hH', previous, 0x7ace)
        game = bytearray(0x18)
        initial = (0 if requested < 0 else -1)
        struct.pack_into('<h', game, 2, initial)
        raw = bytearray(len(rows) * 12 or 12)
        objects = bytearray(0x1a0 * (len(rows) or 1))
        for index, item in enumerate(rows):
            if item is None:
                continue
            kind, association, ancestor = item
            body = index * 0x1a0
            struct.pack_into('<HBBII', raw, 12 * index, 0x9181 + index, 0, kind, 0, BODIES + body)
            struct.pack_into('<IIII', objects, body + 4, 0x08000080 if index % 2 else 0x80, 0, 0xffffffff, 0xffffffff)
            struct.pack_into('<I', objects, body + 0x14, ancestor)
            struct.pack_into('<h', objects, body + 0x1a, 4)
            objects[body + 0xaa:body + 0xac] = bytes((kind, association))
            objects[body + 0xae] = 0xbd
        pool = bytearray(0x50)
        struct.pack_into('<II', pool, 0x20, 16, 12)
        struct.pack_into('<I', pool, 0x38, len(rows))
        struct.pack_into('<I', pool, 0x44, RECORDS)
        banks = {SP - 0x420: stack, 0x4f3218: words(GAME), GAME: game, TABLE: table,
            SCENARIO_GLOBAL: words(SCENARIO), SCENARIO: scenario, 0x474c24: struct.pack('<h', initial),
            OBJ_GLOBAL: words(POOL), POOL: pool, RECORDS: raw, BODIES: objects, BSP_GLOBAL: words(STATE), STATE: state}
        yield dict(id=number, name=name, requested=requested, previous=previous, publish=publish,
            entry=CALLER, gameplay_entry=ENTRY, return_pc=terminal,
            gp=[0x56aa127d + number * 111 + lane * 93 for lane in range(4)] + [SP, 0xf0a34715, 0x3772b1c4, 0x22921bad],
            eflags=0x202, before_fp=[0x027f | ((number % 4) << 10), number % 64, 0x1f80 | number % 64], live_x87=[],
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())])


def comparisons(image, scratch):
    rows = list(inputs(image))
    starts = {row['id']: row for row in physical(scratch, [dict(row, return_pc=ENTRY)
        for row in copy.deepcopy(rows)], 'actual-bsp-callback-entry')}
    results = []
    try:
        observed = physical(scratch, rows, 'actual-bsp-pre-switch-returns-and-children')
    except AssertionError:
        for row in rows:
            try:
                physical(scratch, [row], f'diagnostic-{row["id"]}')
            except AssertionError as error:
                raise RuntimeError(row['name']) from error
        raise
    for row in observed:
        first = starts[row['id']]
        assert first['completed'] and row['completed']
        assert all(pc in first['executed_sites'] for pc in (CALLER, SELECTOR, 0x11e94a, 0x11e94b))
        starts_by_address = {bank['address']: bank['after'] for bank in first['banks']}
        banks = {bank['address']: bytes.fromhex(bank['after']) for bank in row['banks']}
        if row['publish']:
            assert row['return_pc'] == RET
            assert struct.unpack('<hH', banks[STATE]) == (row['requested'], 0x7ace)
            assert sum(event['instruction'] == row['publish'] for event in row['writes']) == 1
        else:
            assert struct.unpack('<hH', banks[STATE]) == (row['previous'], 0x7ace)
        results.append(dict(name=row['name'], start=abi(first), end=abi(row),
            boundary=0 if row['return_pc'] == RET else row['return_pc'], publish=row['publish'],
            stores=row['writes'][len(first['writes']):],
            banks=[dict(bank, before=starts_by_address[bank['address']]) for bank in row['banks']]))
    return results


DRIVER = foundation.DRIVER.replace(
    'campaign/native_campaign_map_player_creation_tu15.hpp',
    'campaign/native_campaign_bsp_pre_switch_objects_tu15.hpp',
).replace(
    'native_campaign_map_player_creation_tu15::run',
    'native_campaign_bsp_pre_switch_objects_tu15::run',
).replace(
    '{0x14ebe0u,0x14e747u}};',
    '{0xd77a0u,0xd7424u},{0xd7a20u,0xd744bu}};',
).replace('player creation comparisons', 'BSP pre-switch object comparisons')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    proof = (Path(__file__).resolve(), OBSERVER, Path(foundation.__file__).resolve(),
        Path(foundation.participants.__file__).resolve(), *(ROOT / path for path in (
            'src/campaign/native_campaign_bsp_pre_switch_objects_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
            'src/physics/runtime/native_tu15_object_scan.hpp',
            'include/halo2/native_tu15_object_scan_kernel.hpp',
            'tools/validate_native_campaign_ai_save_timer_tu15.py',
            'tools/validate_native_campaign_save_pending_tu15.py')))
    source_hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    reference(image, scratch)
    rows = comparisons(image, scratch)
    data, driver = scratch / 'pre-bsp.json', scratch / 'pre-bsp.cpp'
    data.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        executable = scratch / f'pre-bsp-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, '-o', executable])
        results[label] = run([executable, data])
        print(results[label], flush=True)
    assert source_hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN,
        original_owners={hex(k): v for k, v in PINS.items()}, original_caller='0x11e94b', original_return=hex(RET),
        complete_returns=[row['name'] for row in rows if row['publish']],
        active_boundaries=[dict(case=row['name'], provider=hex(row['boundary'])) for row in rows if row['boundary']],
        ordered_stores=sum(len(row['stores']) for row in rows), source_hashes=source_hashes, native_results=results,
        owned_scratch=str(scratch), retained_large_artifacts=[], world_source_edited=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
