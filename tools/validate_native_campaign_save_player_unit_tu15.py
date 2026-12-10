#!/usr/bin/env python3
"""Compare the native 1509D0 save check and its genuine 22CC1A continuation."""

import argparse
import copy
import hashlib
import json
import os
import struct
from pathlib import Path

from capstone import CS_AC_READ, CS_AC_WRITE
from capstone.x86_const import X86_OP_MEM
from generate_physics_live_support_tu15 import complete_body
from validate_native_campaign_ai_save_actor_tu15 import PLAYER_BODY, ACTOR_UNIT_BODY, INPUTS
from validate_native_campaign_save_projectile_tu15 import (
    DIAGNOSTIC, NEW_DEFAULT, NEW_PIN, NONE, OBJECT_HEADERS, OBJECT_POOL, PARENT, ROOT, STOP,
    Xbe, _Code, actor_cases, build_reference, digest, physical, run, topology,
)

CHECK, RETURN, CALLER, NEXT = 0x1509D0, 0x22CC24, 0x22CC1A, 0x22CC28
PLAYER_SLOT, CUE_SLOT = 0x4F54F4, 0x4F720C
PLAYER_ARRAY, PLAYER_BITS, CUES = INPUTS + 0xF000, INPUTS + 0xF050, INPUTS + 0xF060
PLAYER_ROWS, STRIDE = INPUTS + 0xE200, 0x50
DATUMS = (0x81340001, 0xD87A0002)
OWNERS = {
    CHECK: '2cf4c986e6777d862a6bb963b4d668f5b394ccdab0110dbb761c9d9ca68fb467',
    0xFBFC0: 'f68d4d1064bea927f95acb672c460fa78d8e184b62e33d2ee41e88081476fae5',
    0x17A760: '9d6e2130a179585c9ddbfc7a921f9bce5b9970bf537fae7cea49da7d4d017263',
    0x16EA60: '1853d7c6f39e4d5567be1e7e4fbb5f40728ad85c4b4aada10a5c91c6be6015c0',
    0xCE650: '58f3f0e6dc7e0cb3f045e83514f5e16fbab00b3d496855a85b479e00d83b8212',
    0x150A60: '61b0d941f76a8bb0b1bc04f1a22fca000654727232f2c684ee3b895413730edd',
}


def reference(image, scratch):
    description, _ = topology(image)
    description['required_owners'] = {str(NEXT): 'next safety provider'}
    code = _Code(image, '.text')
    registers = {name: index for index, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    sites = {}
    for entry, pin in OWNERS.items():
        pcs = sites[entry] = sorted(complete_body(code, entry).code)
        assert hashlib.sha256(b''.join(bytes(code.at(pc).bytes) for pc in pcs)).hexdigest() == pin
        for pc in pcs:
            ins = code.at(pc)
            accesses = []
            for operand in ins.operands:
                if operand.type != X86_OP_MEM or ins.mnemonic == 'lea':
                    continue
                reads = bool(operand.access & CS_AC_READ) or ins.mnemonic in ('cmp', 'test', 'ucomiss', 'comiss')
                writes = bool(operand.access & CS_AC_WRITE) and ins.mnemonic not in ('cmp', 'test')
                accesses.append(dict(base=registers.get(ins.reg_name(operand.mem.base), -1),
                    index=registers.get(ins.reg_name(operand.mem.index), -1), scale=operand.mem.scale,
                    displacement=operand.mem.disp & NONE, bytes=operand.size, read=reads, write=writes))
            if ins.mnemonic in ('push', 'call', 'pop', 'ret'):
                pushes = ins.mnemonic in ('push', 'call')
                accesses.append(dict(base=4, index=-1, scale=1, displacement=0xfffffffc if pushes else 0,
                    bytes=4, read=not pushes, write=pushes))
            description['sites'].append(dict(instruction=pc, bytes=ins.bytes.hex(), operands=accesses))
    build_reference(image, description, scratch)
    assembly, layout = scratch/'original.s', scratch/'link.ld'
    sections = {
        '.save_players': PLAYER_SLOT & ~4095,
        '.save_cues': CUE_SLOT & ~4095,
    }
    for section, address in sections.items():
        text = layout.read_text()
        assert f'0x{address:x}:' not in text
        layout.write_text(text.rstrip()[:-1] + f' {section} 0x{address:x}:{{*({section})}} }}\n')
        with assembly.open('a') as stream:
            stream.write(f'.section {section},"aw"\n.space 4096\n')
    run(['as', '--32', assembly, '-o', scratch/'original.o'])
    run(['ld', '-melf_i386', '-T', layout, scratch/'original.o', '-o', scratch/'reference'])
    return sites


def inputs():
    seed = next(row for row in actor_cases() if row['name'] == '22cb90_empty')
    profiles = [
        ('empty_horizon', 0, {}, (8, 8), None),
        ('negative_horizon', -1, {}, (8, 8), None),
        ('none_and_clear', 4, {1: NONE, 3: DATUMS[0]}, (0, 8), None),
        ('ignores_other_flags', 4, {3: DATUMS[0]}, (0xf7, 8), None),
        ('first_salted_unit', 2, {0: DATUMS[0], 1: DATUMS[1]}, (8, 8), DATUMS[0]),
        ('second_unit', 4, {0: DATUMS[0], 3: DATUMS[1]}, (0, 8), DATUMS[1]),
        ('second_bitmap_word', 34, {6: NONE, 33: DATUMS[1]}, (8, 0xa8), DATUMS[1]),
        ('past_high_water', 33, {33: DATUMS[1]}, (8, 8), None),
    ]
    rows = []
    for name, high_water, occupied, bits, expected in profiles:
        for direct in (True, False):
            row = copy.deepcopy(seed)
            serial = len(rows)
            blobs = {bank['address']: bytearray.fromhex(bank['before']) for bank in row['banks']}
            blobs.update({PLAYER_SLOT: bytearray(4), CUE_SLOT: bytearray(4), PLAYER_ARRAY: bytearray(0x4c),
                PLAYER_BITS: bytearray(8), CUES: bytearray(0x4c), PLAYER_ROWS: bytearray(40*STRIDE)})
            def word(base, offset, value):
                struct.pack_into('<I', blobs[base], offset, value & NONE)
            word(PLAYER_SLOT, 0, PLAYER_ARRAY)
            word(CUE_SLOT, 0, CUES)
            word(PLAYER_ARRAY, 0x24, STRIDE)
            word(PLAYER_ARRAY, 0x38, high_water)
            word(PLAYER_ARRAY, 0x44, PLAYER_ROWS)
            word(PLAYER_ARRAY, 0x48, PLAYER_BITS)
            bitmap = sum(1 << index for index in occupied)
            struct.pack_into('<Q', blobs[PLAYER_BITS], 0, bitmap)
            for index in range(40):
                word(PLAYER_ROWS, index*STRIDE + 0x2c, occupied.get(index, NONE))
            for index, (body, bit) in enumerate(zip((PLAYER_BODY, ACTOR_UNIT_BODY), bits), 1):
                blobs[body].extend(bytes(max(0, 0x400-len(blobs[body]))))
                # Independent original tests select active biped records.
                struct.pack_into('<HBBII', blobs[OBJECT_HEADERS], index*12,
                    DATUMS[index-1]>>16, 1, 0, NONE, body)
                word(body, 4, 0)
                word(body, 0x14, NONE)
                word(body, 0x68, NONE)
                blobs[body][0xaa] = 2
                blobs[body][0x10a] = bit
                struct.pack_into('<H', blobs[body], 0x12a, 0)
                struct.pack_into('<H', blobs[body], 0x346, 0)
            word(OBJECT_POOL, 0x38, 3)
            blobs[OBJECT_HEADERS][:12] = bytes(12)
            top = row['gp'][4]
            if direct:
                struct.pack_into('<II', blobs[top-128], 128, RETURN, DIAGNOSTIC)
            row.update(id=serial, name=('direct_' if direct else 'parent_')+name,
                entry=CHECK if direct else PARENT, return_pc=RETURN if direct else STOP,
                gameplay_entry=CHECK, expected=expected,
                banks=[dict(address=p, before=v.hex()) for p, v in sorted(blobs.items())])
            rows.append(row)
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    source = ROOT/'src/campaign/ai/native_campaign_save_player_unit_tu15.cpp'
    checker = ROOT/'tests/native_campaign_save_projectile_tu15_tests.cpp'
    proof = [source, checker, Path(__file__).resolve(), ROOT/'include/halo2/native_campaign_save_player_unit_tu15.hpp',
        ROOT/'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT/'src/physics/runtime/physics_world_runtime_internal.hpp',
        ROOT/'src/physics/runtime/physics_contact_runtime_internal.hpp',
        ROOT/'tools/validate_native_campaign_save_projectile_tu15.py',
        ROOT/'tools/validate_native_campaign_ai_save_actor_tu15.py',
        ROOT/'tools/observe_native_campaign_ai_awareness_callers_tu15.cpp']
    pins = {str(p.relative_to(ROOT)): digest(p) for p in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    sites = reference(Xbe(NEW_DEFAULT), scratch)
    rows = inputs()
    prefixes = [copy.deepcopy(row) for row in rows if row['entry'] == PARENT]
    for row in prefixes:
        row['return_pc'] = CALLER
    complete = physical(scratch, rows, 'player-unit-complete')
    comparison = physical(scratch, prefixes, 'actual-parent-join')
    before_parent = {row['id']: row for row in comparison}
    assert all(row['completed'] and row['callee_entry'] is None for row in comparison)
    native = []
    for row in complete:
        direct = row['entry'] == CHECK
        expected = row['expected']
        assert row['callee_entry']['stack_hex'][:16] == struct.pack('<II', RETURN, DIAGNOSTIC).hex(), row['name']
        if direct:
            assert row['completed'] and (row['boundary_gp'][0] & 255) == int(expected is not None)
        else:
            assert (row['boundary_gp'][0] & 255) == 0
            assert row['completed'] == (expected is not None), row['name']
            assert row['completed'] or row['boundary']['instruction'] == NEXT
        diag = [event for event in row['writes'] if event['address'] == DIAGNOSTIC]
        assert [event['instruction'] for event in diag] == ([] if direct else [0x22CB93]) + ([] if expected is None else [0x150A56])
        if expected is not None:
            assert diag[-1]['written'] == struct.pack('<I', expected).hex()
        prefix = before_parent.get(row['id'])
        if prefix:
            before = dict(gp=prefix['boundary_gp'], fp=prefix['after_fp'], eflags=prefix['returned_eflags'],
                xmm=prefix['returned_xmm'], live_x87=row['live_x87'])
        else:
            before = dict(gp=row['gp'], fp=row['before_fp'], eflags=row['eflags'], live_x87=row['live_x87'],
                xmm=[[0x6b000000 + row['id']*37 + lane*4 + part for part in range(4)] for lane in range(8)])
        preimages = {b['address']: b['after'] for b in prefix['banks']} if prefix else {}
        native.append(dict(name=row['name'], direct=direct, before=before,
            expected_gp=row['boundary_gp'], expected_eflags=row['returned_eflags'], expected_fp=row['after_fp'],
            expected_xmm=row['returned_xmm'], veto=expected is not None,
            stores=row['writes'][len(prefix['writes']):] if prefix else row['writes'],
            banks=[dict(address=b['address'], before=preimages.get(b['address'], b['before']), after=b['after'])
                   for b in row['banks']]))
    fixture = scratch/'comparison.json'
    fixture.write_text(json.dumps(native))
    driver = scratch/'driver.cpp'
    driver.write_text(checker.read_text().replace('projectile', 'player_unit').replace('Projectile', 'PlayerUnit')
        .replace('const auto flags = direct ? ~0u : ~0x10u;', 'const auto flags = ~0x10u;'))
    outputs = {}
    for compiler in ('g++', 'clang++'):
        program = scratch/compiler
        run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-I', ROOT/'include',
             '-I', ROOT/'src', driver, source, '-o', program])
        outputs[compiler] = run([program, fixture])
        print(outputs[compiler], flush=True)
    visited = set().union(*(set(row['executed_sites']) for row in complete))
    assert set(sites[CHECK]) <= visited
    assert pins == {str(p.relative_to(ROOT)): digest(p) for p in proof}
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(dict(passed=True, original_image_sha256=NEW_PIN,
        reference='offline physical unchanged i386', owner_pins=OWNERS, original_cases=len(complete),
        parent_joins=len(prefixes), matched_stores=sum(len(row['stores']) for row in native),
        original_sites={hex(entry): [len(set(pcs)&visited), len(pcs)] for entry, pcs in sites.items()},
        native_results=outputs, source_hashes=pins, owned_scratch=str(scratch),
        retained_large_artifacts=[], full_safety_predicate=False, production_binding=False), indent=2)+'\n')


if __name__ == '__main__':
    main()
