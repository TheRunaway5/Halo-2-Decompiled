#!/usr/bin/env python3
"""Compare native 150A60 and the real post-CE650 save caller against TU1.5."""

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
from validate_native_campaign_ai_save_actor_tu15 import TAG_ROWS
from validate_native_campaign_save_player_unit_tu15 import (
    ACTOR_UNIT_BODY, DATUMS, DIAGNOSTIC, INPUTS, NEW_DEFAULT, NEW_PIN, NONE, OBJECT_HEADERS,
    OBJECT_POOL, PARENT, PLAYER_ARRAY, PLAYER_BITS, PLAYER_BODY, PLAYER_ROWS, ROOT, STOP, STRIDE,
    Xbe, _Code, digest, inputs as unit_inputs, physical, reference as base_reference, run,
)

CHECK, RETURN, CALLER, NEXT = 0x150A60, 0x22CC16, 0x22CC0C, 0x22CC1A
VEHICLE_DEF = INPUTS + 0xF200
PINS = {
    CHECK: '61b0d941f76a8bb0b1bc04f1a22fca000654727232f2c684ee3b895413730edd',
    0xE65A0: '74d04c5504bf01ffc8bac9dc89d0062d075c3753d188f09e859ce741b619cdab',
    0xBCF70: '9ef8a6af53e4421d2bee7be9c99fffea37e6c91964a68057334c3633330935a7',
    0xBCDF0: 'dc05250f949e327711a43c5ceb1588e14451b4ade6b8c87a582575e7d1447b05',
}


def reference(image, scratch):
    sites = base_reference(image, scratch)
    path = scratch/'metadata.json'
    description = json.loads(path.read_text())
    description['required_owners'] = {str(NEXT): 'next safety provider'}
    code = _Code(image, '.text')
    registers = {name: index for index, name in enumerate(('eax','ecx','edx','ebx','esp','ebp','esi','edi'))}
    for entry, pin in PINS.items():
        pcs = sites[entry] = sorted(complete_body(code, entry).code)
        assert hashlib.sha256(b''.join(bytes(code.at(pc).bytes) for pc in pcs)).hexdigest() == pin
        if entry == CHECK:
            continue
        for pc in pcs:
            ins = code.at(pc)
            accesses = []
            for operand in ins.operands:
                if operand.type != X86_OP_MEM or ins.mnemonic == 'lea':
                    continue
                reads = bool(operand.access & CS_AC_READ) or ins.mnemonic in ('cmp','test','fld')
                writes = bool(operand.access & CS_AC_WRITE) and ins.mnemonic not in ('cmp','test','fld')
                if ins.mnemonic == 'fistp':
                    reads, writes = False, True
                accesses.append(dict(base=registers.get(ins.reg_name(operand.mem.base), -1),
                    index=registers.get(ins.reg_name(operand.mem.index), -1), scale=operand.mem.scale,
                    displacement=operand.mem.disp & NONE, bytes=operand.size, read=reads, write=writes))
            if ins.mnemonic in ('push','call','pop','ret'):
                pushes = ins.mnemonic in ('push','call')
                accesses.append(dict(base=4, index=-1, scale=1, displacement=0xfffffffc if pushes else 0,
                    bytes=4, read=not pushes, write=pushes))
            description['sites'].append(dict(instruction=pc, bytes=ins.bytes.hex(), operands=accesses))
    path.write_text(json.dumps(description))
    return {key: sites[key] for key in PINS}


def inputs():
    seed = next(row for row in unit_inputs() if row['name'] == 'parent_empty_horizon')
    # (profile, diagnostic store, datum slot) when the original finds a veto.
    profiles = {
        'empty': None, 'negative_highwater': None, 'unit_none': None, 'other_unit_state': None,
        'ready_clear': None, 'state_one_clear': None, 'state_one_veto': (0x150B91, 0),
        'ready_fallback': (0x150B66, 0), 'ready_x87': (0x150B66, 0),
        'ready_x87_short': (0x150B66, 0), 'root_veto': (0x150C04, 0),
        'attached_root_veto': (0x150C04, 0), 'vehicle_model_clear': None,
        'vehicle_count_clear': None, 'vehicle_veto': (0x150BEF, 1),
        'parent_kind_miss': None, 'parent_salt_miss': None,
        'second_bitmap_word': (0x150B91, 1),
    }
    rows = []
    for name, expected in profiles.items():
        for direct in (True, False):
            row = copy.deepcopy(seed)
            blobs = {b['address']: bytearray.fromhex(b['before']) for b in row['banks']}
            blobs[VEHICLE_DEF] = bytearray(0x200)
            player, parent = blobs[PLAYER_BODY], blobs[ACTOR_UNIT_BODY]
            def word(base, offset, value):
                struct.pack_into('<I', blobs[base], offset, value & NONE)
            word(OBJECT_POOL, 0x24, 12)
            for body in (player, parent):
                # The flags consumed by CE650 are at a distinct unit block.
                struct.pack_into('<hI', body, 0x346, 0x370, 0)
            struct.pack_into('<HBBII', blobs[OBJECT_HEADERS], 24, DATUMS[1]>>16, 1, 1, NONE, ACTOR_UNIT_BODY)
            word(ACTOR_UNIT_BODY, 0, 0x81450001)
            word(TAG_ROWS, 0x18, VEHICLE_DEF)
            word(PLAYER_ARRAY, 0x38, 1)
            word(PLAYER_BITS, 0, 1)
            word(PLAYER_ROWS, 0x2c, DATUMS[0])
            if name in ('empty','negative_highwater'):
                word(PLAYER_ARRAY, 0x38, 0 if name == 'empty' else -1)
            if name == 'unit_none':
                word(PLAYER_ROWS, 0x2c, NONE)
            if name.startswith('ready_'):
                player[0xaa] = 0
                player[0xc1] = name in ('ready_clear','ready_fallback')
                player[0x348] = name != 'ready_clear'
                player[0x399] = 0 if name == 'ready_x87_short' else 127
                player[0x3dc] = 1
            if name.startswith('state_one'):
                player[0xaa] = 1
                player[0x34c] = name.endswith('veto')
            if name == 'root_veto':
                word(PLAYER_BODY, 4, 1<<18)
            if name.startswith(('vehicle_', 'parent_', 'attached_')):
                word(PLAYER_BODY, 4, 1<<26)
                word(PLAYER_BODY, 0x14, DATUMS[1])
                word(VEHICLE_DEF, 0x1ec, 0 if name == 'vehicle_model_clear' else 1<<6)
                parent[0x34c] = name != 'vehicle_count_clear'
                if name == 'attached_root_veto':
                    word(ACTOR_UNIT_BODY, 4, 1<<18)
                if name == 'parent_salt_miss':
                    struct.pack_into('<H', blobs[OBJECT_HEADERS], 24, 0xc07a)
                if name == 'parent_kind_miss':
                    blobs[OBJECT_HEADERS][27] = 0
            if name == 'second_bitmap_word':
                word(PLAYER_ARRAY, 0x38, 34)
                word(PLAYER_BITS, 4, 2)
                word(PLAYER_ROWS, 33*STRIDE+0x2c, DATUMS[1])
                parent[0xaa] = parent[0x34c] = 1
            top = row['gp'][4]
            if direct:
                struct.pack_into('<II', blobs[top-128], 128, RETURN, DIAGNOSTIC)
            row.update(id=len(rows), name=('direct_' if direct else 'parent_')+name,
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
    source = ROOT/'src/campaign/ai/native_campaign_save_player_ready_tu15.cpp'
    checker = ROOT/'tests/native_campaign_save_projectile_tu15_tests.cpp'
    proof = [source, checker, Path(__file__).resolve(), ROOT/'include/halo2/native_campaign_save_player_ready_tu15.hpp',
        ROOT/'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT/'src/physics/runtime/native_tu15_unit_ready.hpp',
        ROOT/'src/gameplay/objects/native_tu15_attachment_root.hpp',
        ROOT/'src/gameplay/objects/native_tu15_object_body_raw_frame.hpp',
        ROOT/'tools/validate_native_campaign_save_player_unit_tu15.py',
        ROOT/'tools/observe_native_campaign_ai_awareness_callers_tu15.cpp']
    pins = {str(p.relative_to(ROOT)): digest(p) for p in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    sites = reference(image, scratch)
    rows = inputs()
    prefixes = [copy.deepcopy(row) for row in rows if row['entry'] == PARENT]
    for row in prefixes:
        row['return_pc'] = CALLER
    complete = physical(scratch, rows, 'player-ready-complete')
    joins = physical(scratch, prefixes, 'actual-unit-clear')
    before_parent = {row['id']: row for row in joins}
    assert all(row['completed'] and row['callee_entry'] is None for row in joins)
    native = []
    settle_seconds = image.read(0x46a458,4).hex()
    for row in complete:
        direct = row['entry'] == CHECK
        expected = row['expected']
        assert row['callee_entry']['stack_hex'][:16] == struct.pack('<II', RETURN, DIAGNOSTIC).hex(), row['name']
        if direct:
            assert row['completed'] and (row['boundary_gp'][0] & 255) == int(expected is not None), (
                row['name'], row['completed'], row['boundary_gp'], row['boundary'])
        else:
            assert (row['boundary_gp'][0] & 255) == 0, row['name']
            assert row['completed'] == (expected is not None), row['name']
            assert row['completed'] or row['boundary']['instruction'] == NEXT
        diag = [event for event in row['writes'] if event['address'] == DIAGNOSTIC]
        assert [event['instruction'] for event in diag] == ([] if direct else [0x22CB93]) + ([] if expected is None else [expected[0]]), row['name']
        if expected is not None:
            assert diag[-1]['written'] == struct.pack('<I', DATUMS[expected[1]]).hex()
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
                   for b in row['banks']] + [dict(address=0x46a458,before=settle_seconds,after=settle_seconds)]))
    fixture = scratch/'comparison.json'
    fixture.write_text(json.dumps(native))
    driver = scratch/'driver.cpp'
    driver.write_text(checker.read_text().replace('projectile', 'player_ready').replace('Projectile', 'PlayerReady')
        .replace('        if (direct) {', '        std::cerr << name << "\\n";\n        if (direct) {'))
    outputs = {}
    profiles = (
        ('gcc', 'g++', ['-O2']),
        ('clang', 'clang++', ['-O2']),
        ('gcc-sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer']),
    )
    for label, compiler, flags in profiles:
        program = scratch/label
        run([compiler, '-std=c++20', *flags, '-fno-fast-math', '-ffp-contract=off', '-I', ROOT/'include',
             '-I', ROOT/'src', driver, source, '-o', program])
        outputs[label] = run([program, fixture])
        print(outputs[label], flush=True)
    visited = set().union(*(set(row['executed_sites']) for row in complete))
    assert set(sites[CHECK]) <= visited
    assert pins == {str(p.relative_to(ROOT)): digest(p) for p in proof}
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(dict(passed=True, original_image_sha256=NEW_PIN,
        reference='offline physical unchanged i386', owner_pins=PINS, original_cases=len(complete),
        parent_joins=len(joins), matched_stores=sum(len(row['stores']) for row in native),
        original_sites={hex(entry): [len(set(pcs)&visited), len(pcs)] for entry, pcs in sites.items()},
        native_results=outputs, source_hashes=pins, owned_scratch=str(scratch),
        retained_large_artifacts=[], full_safety_predicate=False, production_binding=False), indent=2)+'\n')


if __name__ == '__main__':
    main()
