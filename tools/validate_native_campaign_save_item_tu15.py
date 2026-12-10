#!/usr/bin/env python3
"""Compare FBFC0 and its caller from a genuine physical projectile miss."""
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
    ROOT, Xbe, _Code, NEW_DEFAULT, NEW_PIN, PARENT, STOP, DIAGNOSTIC, NONE, OBSERVER,
    OBJECT_POOL, OBJECT_HEADERS, PLAYER_BODY, ACTOR_UNIT_BODY, WEAPON_BODY, ATTACHMENT_BODY,
    cases as actor_cases,
)
from validate_native_campaign_save_projectile_tu15 import (
    AFTER_PROJECTILE, topology, build_reference, physical, run, digest,
)

ITEM, ITEM_RETURN, NEXT = 0xFBFC0, 0x22CBF1, 0x22CBF5
ITEM_SHA = 'f68d4d1064bea927f95acb672c460fa78d8e184b62e33d2ee41e88081476fae5'
BODIES = (PLAYER_BODY, ACTOR_UNIT_BODY, WEAPON_BODY, ATTACHMENT_BODY)


def add_item_owner(image, description):
    code = _Code(image, '.text')
    sites = sorted(complete_body(code, ITEM).code)
    assert hashlib.sha256(b''.join(bytes(code.at(site).bytes) for site in sites)).hexdigest() == ITEM_SHA
    registers = {name: n for n, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    for site in sites:
        ins = code.at(site)
        accesses = []
        for operand in ins.operands:
            if operand.type != X86_OP_MEM or ins.mnemonic == 'lea':
                continue
            reads = bool(operand.access & CS_AC_READ) or ins.mnemonic == 'cmp'
            writes = bool(operand.access & CS_AC_WRITE) and ins.mnemonic != 'cmp'
            accesses.append(dict(base=registers.get(ins.reg_name(operand.mem.base), -1),
                index=registers.get(ins.reg_name(operand.mem.index), -1), scale=operand.mem.scale,
                displacement=operand.mem.disp & NONE, bytes=operand.size, read=reads, write=writes))
        if ins.mnemonic in ('push', 'call', 'pop', 'ret'):
            pushes = ins.mnemonic in ('push', 'call')
            accesses.append(dict(base=4, index=-1, scale=1, displacement=0xfffffffc if pushes else 0,
                bytes=4, read=not pushes, write=pushes))
        description['sites'].append(dict(instruction=site, bytes=ins.bytes.hex(), operands=accesses))
    description['required_owners'] = {str(NEXT): 'next safety provider'}
    return set(sites)


def item_cases():
    seeds = {row['name']: row for row in actor_cases()}
    inputs = []

    def declare(name, direct, headers, expected, *, limit=None, alias=False, projectile_veto=False):
        row = copy.deepcopy(seeds['1d2580_empty' if direct else '22cb90_empty'])
        row.update(id=len(inputs), name=name, gameplay_entry=ITEM, entry=ITEM if direct else PARENT,
            return_pc=ITEM_RETURN if direct else STOP, expected=expected, projectile_veto=projectile_veto)
        bank = {item['address']: item for item in row['banks']}
        probe_output = ACTOR_UNIT_BODY + 0x12e if alias else DIAGNOSTIC
        if direct:
            top = row['gp'][4]
            stack = bytearray.fromhex(bank[top - 128]['before'])
            struct.pack_into('<II', stack, 128, ITEM_RETURN, probe_output)
            bank[top - 128]['before'] = stack.hex()
        pool = bytearray.fromhex(bank[OBJECT_POOL]['before'])
        struct.pack_into('<I', pool, 0x38, (len(headers) if limit is None else limit) & NONE)
        bank[OBJECT_POOL]['before'] = pool.hex()
        table = bytearray.fromhex(bank[OBJECT_HEADERS]['before'])
        for index, (salt, flags, kind, state) in enumerate(headers):
            body = BODIES[index] if state is not None else 0
            struct.pack_into('<HBBII', table, index * 12, salt, flags, kind, 0xA23D7E11, body)
            if body:
                data = bytearray.fromhex(bank[body]['before'])
                struct.pack_into('<h', data, 0x12e, state)
                bank[body]['before'] = data.hex()
        bank[OBJECT_HEADERS]['before'] = table.hex()
        row['output'] = probe_output
        inputs.append(row)

    fallback = [(0xE19A, 1, 2, -1), (0xDF2B, 1, 3, 1), (0xCF78, 1, 4, 0x7fff)]
    profiles = (
        ('empty', [], None, None), ('negative_horizon', [], None, -1),
        ('salt_zero_ignored', [(0, 1, 2, 7)], None, None),
        ('non_item_kind_ignored', [(0xD3E8, 1, 6, 7)], None, None),
        ('header_bit_required', [(0xD3E8, 0xfe, 2, 7)], None, None),
        ('zero_state_clears', [(0xD3E8, 1, 2, 0)], None, None),
        ('signed_negative_state_clears', [(0xD3E8, 1, 3, -32768)], None, None),
        ('positive_weapon', [(0xD3E8, 0xff, 2, 1)], 0xD3E80000, None),
        ('positive_garbage', [(0xE45F, 1, 4, 0x7fff)], 0xE45F0000, None),
        ('advance_to_first_admitted_item', fallback, 0xDF2B0001, None),
        ('horizon_stops_before_match', fallback, None, 1),
        ('only_zero_and_negative', [(0x7e52, 1, 2, 0), (0xAD13, 3, 3, -5)], None, None),
        ('null_body_stops_before_later_match', [(0x7e52, 1, 2, 0), (0xAD13, 1, 3, None),
            (0xEF25, 1, 4, 1)], None, None),
        ('masked_type_shift', [(0xD3E8, 1, 0x22, 1)], 0xD3E80000, None),
    )
    for name, records, expected, limit in profiles:
        declare(f'direct_{name}', True, records, expected, limit=limit)
        declare(f'caller_{name}', False, records, expected, limit=limit)
    declare('direct_item_output_aliases_selected_state', True, fallback, 0xDF2B0001, alias=True)
    declare('caller_projectile_veto_skips_item', False,
        [(0xC181, 0, 5, 0), (0xE3A4, 1, 2, 1)], None, projectile_veto=True)
    return inputs


def prepare_native_rows(observed, prefixes):
    handoffs = {row['id']: row for row in prefixes}
    rows = []
    for row in observed:
        if row['projectile_veto']:
            continue
        prefix = handoffs.get(row['id'])
        if prefix:
            assert prefix['completed'] and prefix['boundary_gp'][0] == 0
            assert [event['instruction'] for event in prefix['writes'] if event['address'] == DIAGNOSTIC] == [0x22CB93]
            first = dict(gp=prefix['boundary_gp'], fp=prefix['after_fp'], eflags=prefix['returned_eflags'],
                xmm=prefix['returned_xmm'], live_x87=row['live_x87'])
            stores = row['writes'][len(prefix['writes']):]
        else:
            first = dict(gp=row['gp'], fp=row['before_fp'], eflags=row['eflags'], live_x87=row['live_x87'],
                xmm=[[0x6b000000 + row['id'] * 37 + lane * 4 + part for part in range(4)] for lane in range(8)])
            stores = row['writes']
        preimages = {bank['address']: bank['after'] for bank in prefix['banks']} if prefix else {}
        rows.append(dict(name=row['name'], direct=row['entry'] == ITEM, before=first,
            expected_gp=row['boundary_gp'], expected_eflags=row['returned_eflags'], expected_fp=row['after_fp'],
            expected_xmm=row['returned_xmm'], veto=row['expected'] is not None, stores=stores,
            banks=[dict(address=bank['address'], before=preimages.get(bank['address'], bank['before']), after=bank['after'])
                for bank in row['banks']]))
    return rows


def use_abi_comparator(scratch, checker):
    source = checker.read_text()
    for prior, local in (('native_campaign_save_projectile_tu15', 'native_campaign_save_item_tu15'),
        ('native_campaign_save_projectile_stage_tu15', 'native_campaign_save_item_stage_tu15'),
        ('NativeCampaignSaveProjectileStageTu15', 'NativeCampaignSaveItemStageTu15'),
        ('Stage::projectile_veto', 'Stage::item_veto'), ('projectile provider/parent', 'item provider/parent')):
        assert prior in source
        source = source.replace(prior, local)
    path = scratch / 'item-abi-comparator.cpp'
    path.write_text(source)
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    description, owners = topology(image)
    item_sites = add_item_owner(image, description)
    build_reference(image, description, scratch)
    inputs = item_cases()
    prefix_inputs = [copy.deepcopy(row) for row in inputs if row['entry'] == PARENT and not row['projectile_veto']]
    for row in prefix_inputs:
        row['return_pc'] = AFTER_PROJECTILE
    observed = physical(scratch, inputs, 'complete')
    prefixes = physical(scratch, prefix_inputs, 'actual-projectile-miss')
    visited = set()
    for row in observed:
        visited.update(row['executed_sites'])
        stores = [store for store in row['writes'] if store['address'] == row['output']]
        datum = row['expected']
        direct = row['entry'] == ITEM
        if row['projectile_veto']:
            assert row['completed'] and row['callee_entry'] is None
            assert [store['instruction'] for store in stores] == [0x22CB93, 0xFF9DD]
            assert stores[-1]['written'] == '000081c1'
            continue
        assert row['callee_entry']['stack_hex'][8:16] == struct.pack('<I', row['output']).hex()
        if direct:
            assert row['completed'] and (row['boundary_gp'][0] & 255) == int(datum is not None)
        else:
            assert (row['boundary_gp'][0] & 255) == 0
            assert row['completed'] == (datum is not None)
            assert not row['boundary'] or row['boundary']['instruction'] == NEXT
        expected = ([] if direct else [0x22CB93]) + ([] if datum is None else [0xFC02C])
        assert [store['instruction'] for store in stores] == expected, row['name']
        if datum is not None:
            assert stores[-1]['written'] == struct.pack('<I', datum).hex(), row['name']

    source = ROOT / 'src/campaign/ai/native_campaign_save_item_tu15.cpp'
    checker = ROOT / 'tests/native_campaign_save_projectile_tu15_tests.cpp'
    proof = [source, checker, Path(__file__).resolve(), ROOT / 'include/halo2/native_campaign_save_item_tu15.hpp',
        ROOT / 'src/physics/runtime/native_tu15_object_scan.hpp', ROOT / 'include/halo2/native_tu15_object_scan_kernel.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'tools/validate_native_campaign_save_projectile_tu15.py',
        ROOT / 'tools/validate_native_campaign_ai_save_actor_tu15.py', ROOT / 'tools/validate_native_campaign_ai_save_timer_tu15.py', OBSERVER]
    source_hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    comparisons = prepare_native_rows(observed, prefixes)
    fixture = scratch / 'item-comparisons.json'
    fixture.write_text(json.dumps(comparisons))
    local_checker = use_abi_comparator(scratch, checker)
    results = {}
    for label, options in (('optimized', ['-O2']), ('sanitizers', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer'])):
        executable = scratch / f'native-{label}'
        run(['c++', '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', local_checker, source, '-o', executable])
        results[label] = run([executable, fixture])
        print(results[label], flush=True)
    assert source_hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, item_owner_sha256=ITEM_SHA, reference='offline physical unchanged i386',
        original_root_cases=len(observed), projectile_miss_handoffs=len(prefixes), comparisons=len(comparisons),
        original_item_vetoes=sum(row['entry'] == PARENT and row['expected'] is not None for row in observed),
        original_next_provider_handoffs=sum(row['entry'] == PARENT and not row['completed'] for row in observed),
        original_projectile_short_circuit_cases=sum(row['projectile_veto'] for row in observed),
        original_sites={'0xfbfc0': [len(visited.intersection(item_sites)), len(item_sites)],
            '0xbcee0': [len(visited.intersection(owners[0xBCEE0])), len(owners[0xBCEE0])]},
        native_results=results, source_hashes=source_hashes, owned_scratch=str(scratch), retained_large_artifacts=[],
        full_safety_predicate=False, production_binding=False, fault_prefix_claim=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
