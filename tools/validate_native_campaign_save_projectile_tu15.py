#!/usr/bin/env python3
"""Physical FF9A0 object scan and the actual 22CBD9 caller after actor miss."""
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
from validate_native_campaign_ai_save_actor_tu15 import (
    ROOT, Xbe, _Code, NEW_DEFAULT, NEW_PIN, STOP, PARENT, DIAGNOSTIC, NONE,
    OBJECT_POOL, OBJECT_HEADERS, metadata, build_reference, cases as actor_cases,
    run, digest, physical,
)

PROJECTILE, PROJECTILE_RETURN = 0xFF9A0, 0x22CBE3
AFTER_ACTOR, AFTER_PROJECTILE = 0x22CBD9, 0x22CBE7
OWNERS = {
    PROJECTILE: 'e8781c058072fd93e6efcbce9e293a912626022f23fc183c784136d1c617d0b8',
    0xBCEE0: '9fcd43e1d33e52115795c906d98e290446b60f4037e38fbfb15bed5d675eedbf',
}


def topology(image):
    result, _ = metadata(image)
    result['required_owners'] = {str(AFTER_PROJECTILE): 'next safety provider'}
    code = _Code(image, '.text')
    registers = {name: n for n, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    owners = {}
    for entry, pin in OWNERS.items():
        sites = sorted(complete_body(code, entry).code)
        owners[entry] = sites
        assert hashlib.sha256(b''.join(bytes(code.at(site).bytes) for site in sites)).hexdigest() == pin
        for site in sites:
            ins = code.at(site)
            accesses = []
            for operand in ins.operands:
                if operand.type != X86_OP_MEM or ins.mnemonic == 'lea':
                    continue
                reads = bool(operand.access & CS_AC_READ) or ins.mnemonic in ('cmp', 'test')
                writes = bool(operand.access & CS_AC_WRITE) and ins.mnemonic not in ('cmp', 'test')
                accesses.append(dict(base=registers.get(ins.reg_name(operand.mem.base), -1),
                    index=registers.get(ins.reg_name(operand.mem.index), -1), scale=operand.mem.scale,
                    displacement=operand.mem.disp & NONE, bytes=operand.size, read=reads, write=writes))
            if ins.mnemonic in ('push', 'call', 'pop', 'ret'):
                pushes = ins.mnemonic in ('push', 'call')
                accesses.append(dict(base=4, index=-1, scale=1, displacement=0xfffffffc if pushes else 0,
                    bytes=4, read=not pushes, write=pushes))
            result['sites'].append(dict(instruction=site, bytes=ins.bytes.hex(), operands=accesses))
    return result, owners


def cases():
    seeds = {row['name']: row for row in actor_cases()}
    rows = []

    def declare(name, seed, direct, headers, expected, alias=False, limit=None, actor_veto=False):
        row = copy.deepcopy(seeds[seed])
        serial = len(rows)
        row.update(id=serial, name=name, gameplay_entry=PROJECTILE, entry=PROJECTILE if direct else PARENT,
            return_pc=PROJECTILE_RETURN if direct else STOP, actor_veto=actor_veto, expected_projectile=expected)
        top = row['gp'][4]
        bank = {item['address']: item for item in row['banks']}
        probe_output = OBJECT_HEADERS + 2 * 12 + 8 if alias else DIAGNOSTIC
        if direct:
            stack = bytearray.fromhex(bank[top - 128]['before'])
            struct.pack_into('<II', stack, 128, PROJECTILE_RETURN, probe_output)
            bank[top - 128]['before'] = stack.hex()
        backing = bytearray.fromhex(bank[OBJECT_POOL]['before'])
        struct.pack_into('<I', backing, 0x38, (len(headers) if limit is None else limit) & NONE)
        bank[OBJECT_POOL]['before'] = backing.hex()
        table = bytearray.fromhex(bank[OBJECT_HEADERS]['before'])
        for index, (salt, flags, kind, body) in enumerate(headers):
            struct.pack_into('<HBBII', table, 12 * index, salt, flags, kind, 0xA3A3A3A3, body)
        bank[OBJECT_HEADERS]['before'] = table.hex()
        row['output'] = probe_output
        rows.append(row)

    rows_with_hit = [(0, 0xff, 5, 0x9ABC0000), (0xFD32, 0x7f, 7, 0x96840000),
        (0xCE11, 0, 5, 0xFA120000), (0xD5F0, 0x25, 5, 0x00481040)]
    cases = [
        ('empty_horizon', [], None, None),
        ('signed_negative_horizon', [], None, -1),
        ('empty_generation_does_not_count', [(0, 0xFE, 5, 0xCA113F00)], None, None),
        ('unselected_type', [(0xE101, 0x03, 4, 0xCA113F00)], None, None),
        ('first_valid_salted_projectile', rows_with_hit, 0xCE110002, None),
        ('stale_first_projectile_blocks_later_one', [(0xB123, 0, 5, 0), (0xD900, 0, 5, 0xD0100000)], None, None),
        ('type_shift_mask', [(0xE999, 0xff, 0x25, 5)], 0xE9990000, None),
        ('entry_beyond_horizon', rows_with_hit, None, 2),
        ('unrestricted_flags', [(0x0003, 0, 5, 0x00900130)], 0x00030000, None),
    ]
    for label, records, expected, limit in cases:
        declare(f'direct_{label}', '1d2580_empty', True, records, expected, limit=limit)
        declare(f'caller_{label}', '22cb90_empty', False, records, expected, limit=limit)
    declare('direct_output_aliases_matched_body', '1d2580_empty', True, rows_with_hit, 0xCE110002, alias=True)

    # These two keep the exact structural object records for live BBE00.
    # Slot 0 is outside the original player/body owners and supplies projectile presence.
    declare('caller_inhibited_actor_then_projectile', '22cb90_inhibited_actor', False,
        [(0xF567, 0, 5, 0xCC01F100)], 0xF5670000)
    declare('caller_actor_veto_short_circuits_projectiles', '22cb90_near_any_focus', False,
        [(0xF567, 0, 5, 0xCC01F100)], None, actor_veto=True)
    return rows


def native_rows(rows, prefixes):
    callbacks = {row['id']: row for row in prefixes}
    cases = []
    for row in rows:
        if row['actor_veto']:
            continue
        prefix = callbacks.get(row['id'])
        if prefix:
            assert prefix['completed'] and prefix['boundary_gp'][0] == NONE
            assert [store['instruction'] for store in prefix['writes'] if store['address'] == DIAGNOSTIC] == [0x22CB93]
            before = dict(gp=prefix['boundary_gp'], fp=prefix['after_fp'], eflags=prefix['returned_eflags'],
                xmm=prefix['returned_xmm'], live_x87=row['live_x87'])
            ordered_stores = row['writes'][len(prefix['writes']):]
        else:
            before = dict(gp=row['gp'], fp=row['before_fp'], eflags=row['eflags'], live_x87=row['live_x87'],
                xmm=[[0x6b000000 + row['id'] * 37 + lane * 4 + part for part in range(4)] for lane in range(8)])
            ordered_stores = row['writes']
        preimages = {bank['address']: bank['after'] for bank in prefix['banks']} if prefix else {}
        cases.append(dict(name=row['name'], direct=row['entry'] == PROJECTILE, before=before,
            expected_gp=row['boundary_gp'], expected_eflags=row['returned_eflags'], expected_fp=row['after_fp'],
            expected_xmm=row['returned_xmm'], veto=row['expected_projectile'] is not None, stores=ordered_stores,
            banks=[dict(address=bank['address'], before=preimages.get(bank['address'], bank['before']), after=bank['after'])
                for bank in row['banks']]))
    return cases


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    description, owners = topology(image)
    build_reference(image, description, scratch)
    inputs = cases()
    prefix_inputs = [copy.deepcopy(row) for row in inputs if row['entry'] == PARENT and not row['actor_veto']]
    for row in prefix_inputs:
        row['return_pc'] = AFTER_ACTOR
    observed = physical(scratch, inputs, 'complete')
    prefixes = physical(scratch, prefix_inputs, 'actual-actor-miss')
    visited = set()
    for row in observed:
        visited.update(row['executed_sites'])
        diag = [store for store in row['writes'] if store['address'] == row['output']]
        datum = row['expected_projectile']
        direct = row['entry'] == PROJECTILE
        if row['actor_veto']:
            assert row['completed'] and row['callee_entry'] is None
            assert [store['instruction'] for store in diag] == [0x22CB93, 0x22CBD0]
            assert diag[-1]['written'] == '020045e5'
            continue
        assert row['callee_entry']['stack_hex'][8:16] == struct.pack('<I', row['output']).hex()
        if direct:
            assert row['completed'] and (row['boundary_gp'][0] & 255) == int(datum is not None)
        else:
            assert (row['boundary_gp'][0] & 255) == 0
            assert row['completed'] == (datum is not None)
            assert not row['boundary'] or row['boundary']['instruction'] == AFTER_PROJECTILE
        expected = ([] if direct else [0x22CB93]) + ([] if datum is None else [0xFF9DD])
        assert [store['instruction'] for store in diag] == expected, row['name']
        if datum is not None:
            assert diag[-1]['written'] == struct.pack('<I', datum).hex(), row['name']

    source = ROOT / 'src/campaign/ai/native_campaign_save_projectile_tu15.cpp'
    checker = ROOT / 'tests/native_campaign_save_projectile_tu15_tests.cpp'
    proof = [source, checker, Path(__file__).resolve(), ROOT / 'include/halo2/native_campaign_save_projectile_tu15.hpp',
        ROOT / 'src/physics/runtime/native_tu15_object_scan.hpp', ROOT / 'include/halo2/native_tu15_object_scan_kernel.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'tools/validate_native_campaign_ai_save_actor_tu15.py', ROOT / 'tools/validate_native_campaign_ai_save_timer_tu15.py',
        ROOT / 'tools/observe_native_campaign_ai_awareness_callers_tu15.cpp']
    source_hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    comparisons = native_rows(observed, prefixes)
    fixture = scratch / 'projectile-comparisons.json'
    fixture.write_text(json.dumps(comparisons))
    results = {}
    for label, options in (('optimized', ['-O2']), ('sanitizers', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer'])):
        executable = scratch / f'native-{label}'
        run(['c++', '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', checker, source, '-o', executable])
        results[label] = run([executable, fixture])
        print(results[label], flush=True)
    assert source_hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, owner_pins=OWNERS, reference='offline physical unchanged i386',
        original_root_cases=len(observed), physical_handoffs=len(prefixes), comparisons=len(comparisons),
        original_projectile_vetoes=sum(row['entry'] == PARENT and row['expected_projectile'] is not None for row in observed),
        original_next_provider_handoffs=sum(row['entry'] == PARENT and not row['completed'] for row in observed),
        original_actor_short_circuit_cases=sum(row['actor_veto'] for row in observed),
        original_sites={hex(entry): [len(visited.intersection(sites)), len(sites)] for entry, sites in owners.items()},
        native_results=results, source_hashes=source_hashes, owned_scratch=str(scratch), retained_large_artifacts=[],
        full_safety_predicate=False, production_binding=False, fault_prefix_claim=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
