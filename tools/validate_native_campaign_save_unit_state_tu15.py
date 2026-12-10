#!/usr/bin/env python3
"""Compare native CE650 with physical TU1.5 through the actual effect-miss caller."""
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
)
from validate_native_campaign_save_effect_tu15 import (
    authored_radii, cases as effect_cases, reference as effect_reference,
)
from validate_native_campaign_save_item_tu15 import use_abi_comparator as item_abi_comparator
from validate_native_campaign_save_projectile_tu15 import physical, run, digest

CHECK, RETURN, JOIN, NEXT = 0xCE650, 0x22CC08, 0x22CBFE, 0x22CC0C
FLAGS_STORE, MODEL_STORE = 0xCE775, 0xCE763
MODEL_A, MODEL_B = 0x0C000043, 0x0D000042
OWNER_SHA = '58f3f0e6dc7e0cb3f045e83514f5e16fbab00b3d496855a85b479e00d83b8212'
BODIES = (PLAYER_BODY, ACTOR_UNIT_BODY, WEAPON_BODY, ATTACHMENT_BODY)
DATA_OFFSET = 0x60


def reference(image, scratch):
    effect_reference(image, scratch)
    path = scratch / 'metadata.json'
    layout = json.loads(path.read_text())
    layout['required_owners'] = {str(NEXT): 'next campaign save provider at 150A60'}
    code = _Code(image, '.text')
    sites = sorted(complete_body(code, CHECK).code)
    assert hashlib.sha256(b''.join(bytes(code.at(site).bytes) for site in sites)).hexdigest() == OWNER_SHA
    registers = {name: n for n, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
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
            accesses.append(dict(base=4, index=-1, scale=1, displacement=0xFFFFFFFC if pushes else 0,
                bytes=4, read=not pushes, write=pushes))
        layout['sites'].append(dict(instruction=site, bytes=ins.bytes.hex(), operands=accesses))
    path.write_text(json.dumps(layout))
    return set(sites)


def record(salt=0xD376, kind=1, flags=1, **unit):
    return salt, kind, flags, unit


def cases():
    radii = authored_radii()['effects']
    seeds = {row['name']: row for row in effect_cases(radii)}
    rows = []

    def declare(name, direct, records, expected=None, site=None, *, limit=None, alias=False, effect_veto=False):
        seed = 'parent_authored_hammer_impact_inside' if effect_veto else 'parent_empty'
        row = copy.deepcopy(seeds[seed])
        case_id = len(rows)
        blobs = {bank['address']: bytearray.fromhex(bank['before']) for bank in row['banks']}
        top = row['gp'][4]
        output = PLAYER_BODY + DATA_OFFSET + 0x36c if alias else DIAGNOSTIC
        if direct:
            struct.pack_into('<II', blobs[top - 128], 128, RETURN, output)
        struct.pack_into('<I', blobs[OBJECT_POOL], 0x38, (len(records) if limit is None else limit) & NONE)
        for index, (salt, kind, flags, unit) in enumerate(records):
            body = BODIES[index]
            struct.pack_into('<HBBII', blobs[OBJECT_HEADERS], index * 12,
                salt, flags, kind, 0xA143A5C3, 0 if unit is None else body + DATA_OFFSET)
            if unit is None:
                continue
            data = blobs[body]
            data.extend(bytes(max(0, 0x500 - len(data))))
            mode = unit.get('mode_offset', 0x130)
            model = unit.get('model_offset', 0x1e0)
            dynamic = unit.get('dynamic_offset', 0x368)
            for offset, value in ((0x33e, mode), (0x12a, model), (0x346, dynamic)):
                struct.pack_into('<h', data, DATA_OFFSET + offset, value)
            struct.pack_into('<B', data, DATA_OFFSET + mode, unit.get('mode_flags', 0))
            struct.pack_into('<I', data, DATA_OFFSET + dynamic + 4, unit.get('unit_flags', 0))
            struct.pack_into('<I', data, DATA_OFFSET + model, unit.get('model_root', 0x8123E417))
            struct.pack_into('<H', data, DATA_OFFSET + model + 6, unit.get('model_index', 7))
            struct.pack_into('<I', data, DATA_OFFSET + model + 0x68, unit.get('model_datum', 0xEDF30013))
            struct.pack_into('<B', data, DATA_OFFSET + model + 0x6c, unit.get('model_flags', 0))
            struct.pack_into('<I', data, DATA_OFFSET + model + 0x7c, unit.get('selector', 0x8A045193))
        rounded = case_id % 4
        row.update(id=case_id, name=('direct_' if direct else 'parent_') + name, gameplay_entry=CHECK,
            entry=CHECK if direct else PARENT, return_pc=RETURN if direct else STOP,
            expected=expected, store_site=site, output=output, effect_veto=effect_veto,
            before_fp=[0x027f | (rounded << 10), (case_id % 8) << 11, 0x1f80 | (rounded << 13) | case_id % 64],
            live_x87=[struct.pack('<QH', 0x8000000000000000 + (lane << 58), 0x3fff + lane).hex()
                for lane in range(case_id % 4)],
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(blobs.items())])
        rows.append(row)

    profiles = (
        ('empty', (), None, None),
        ('negative_horizon', (), None, None),
        ('all_headers_rejected', (record(salt=0), record(kind=3), record(flags=0xfe)), None, None),
        ('match_null_body', ((0xD376, 1, 1, None), record(unit_flags=1 << 22)), None, None),
        ('clear_ordinary', (record(),), None, None),
        ('irrelevant_unit_bits', (record(unit_flags=0xB3Bfffff),), None, None),
        ('unit_bit_22_biped', (record(kind=0, unit_flags=1 << 22),), 0xD3760000, FLAGS_STORE),
        ('unit_bit_26_vehicle', (record(kind=1, unit_flags=1 << 26),), 0xD3760000, FLAGS_STORE),
        ('unit_bit_27_masked_kind', (record(kind=0x21, unit_flags=1 << 27),), 0xD3760000, FLAGS_STORE),
        ('first_unit_bit_precedes_model', (record(unit_flags=(1 << 22) | (1 << 26) | (1 << 27),
            selector=MODEL_A),), 0xD3760000, FLAGS_STORE),
        ('model_datum_sentinel', (record(selector=MODEL_A, model_datum=NONE),), None, None),
        ('model_root_sentinel', (record(selector=MODEL_A, model_root=NONE),), None, None),
        ('model_index_sentinel', (record(selector=MODEL_A, model_index=0xffff),), None, None),
        ('bit_veto_with_invalid_model', (record(selector=MODEL_A, model_root=NONE, unit_flags=1 << 26),),
            0xD3760000, FLAGS_STORE),
        ('first_model_selector', (record(selector=MODEL_A),), 0xD3760000, MODEL_STORE),
        ('second_model_selector', (record(selector=MODEL_B, kind=0),), 0xD3760000, MODEL_STORE),
        ('first_model_mode_bit_2', (record(selector=MODEL_A, mode_flags=0xf4),), None, None),
        ('second_model_flag_bit_0', (record(selector=MODEL_B, model_flags=0x81),), None, None),
        ('model_unrelated_bits', (record(selector=MODEL_A, mode_flags=0xfb, model_flags=0xfe),),
            0xD3760000, MODEL_STORE),
        ('nonmatching_model_selector', (record(selector=0x0D000043),), None, None),
        ('signed_mode_offset', (record(selector=MODEL_A, mode_offset=-0x24),), 0xD3760000, MODEL_STORE),
        ('signed_dynamic_offset', (record(dynamic_offset=-0x30, unit_flags=1 << 27),), 0xD3760000, FLAGS_STORE),
        ('ordered_first_veto', (record(salt=0xB9CA, selector=MODEL_A, mode_flags=4),
            record(salt=0xE523, flags=0xfe, unit_flags=1 << 22),
            record(salt=0x9123, kind=0, selector=MODEL_B), record(salt=0xB123, unit_flags=1 << 26)),
            0x91230002, MODEL_STORE),
        ('advance_then_flag_veto', (record(salt=0xE543, model_index=0xffff, selector=MODEL_A),
            record(salt=0x7291, flags=0xf1, unit_flags=1 << 26)), 0x72910001, FLAGS_STORE),
        ('advance_then_end', (record(selector=MODEL_B, mode_flags=4), record()),
            None, None),
        ('nonnull_before_null', (record(), (0xFF73, 0, 1, None), record(unit_flags=1 << 26)),
            None, None),
        ('horizon_before_later_veto', (record(), record(unit_flags=1 << 22)), None, None),
    )
    for direct in (True, False):
        for name, records, expected, site in profiles:
            limit = -1 if name == 'negative_horizon' else 1 if name == 'horizon_before_later_veto' else None
            declare(name, direct, records, expected, site, limit=limit)
    declare('diagnostic_aliases_selected_dynamic_flags', True,
        (record(unit_flags=1 << 27),), 0xD3760000, FLAGS_STORE, alias=True)
    declare('effect_veto_skips_unit', False, (record(unit_flags=1 << 22),), effect_veto=True)
    return rows


def comparisons(observed, prefixes):
    result = []
    for row in observed:
        direct = row['entry'] == CHECK
        output = row['output']
        stores = [event for event in row['writes'] if event['address'] == output]
        if row['effect_veto']:
            assert row['completed'] and row['callee_entry'] is None
            assert [event['instruction'] for event in stores] == [0x22CB93]
            continue
        hit = row['expected'] is not None
        assert row['callee_entry']['stack_hex'][:16] == struct.pack('<II', RETURN, output).hex()
        assert (row['boundary_gp'][0] & 255) == int(direct and hit), row['name']
        assert row['completed'] == (direct or hit), row['name']
        assert row['completed'] or row['boundary']['instruction'] == NEXT, row['name']
        assert [event['instruction'] for event in stores] == (
            ([] if direct else [0x22CB93]) + ([row['store_site']] if hit else [])), row['name']
        if hit:
            assert stores[-1]['written'] == struct.pack('<I', row['expected']).hex()
        prefix = prefixes.get(row['id'])
        if prefix:
            assert prefix['completed'] and prefix['callee_entry'] is None
            assert (prefix['boundary_gp'][0] & 255) == 0
            assert 0x17A760 in prefix['executed_sites'] and 0x22CBFC in prefix['executed_sites']
            before = dict(gp=prefix['boundary_gp'], fp=prefix['after_fp'], eflags=prefix['returned_eflags'],
                xmm=prefix['returned_xmm'], live_x87=row['live_x87'])
        else:
            before = dict(gp=row['gp'], fp=row['before_fp'], eflags=row['eflags'], live_x87=row['live_x87'],
                xmm=[[0x6b000000 + row['id'] * 37 + lane * 4 + part for part in range(4)] for lane in range(8)])
        preimages = {bank['address']: bank['after'] for bank in prefix['banks']} if prefix else {}
        result.append(dict(name=row['name'], direct=direct, veto=hit, before=before,
            expected_gp=row['boundary_gp'], expected_eflags=row['returned_eflags'],
            expected_fp=row['after_fp'], expected_xmm=row['returned_xmm'],
            stores=row['writes'][len(prefix['writes']) if prefix else 0:],
            banks=[dict(address=bank['address'], before=preimages.get(bank['address'], bank['before']), after=bank['after'])
                for bank in row['banks']]))
    return result


def abi_comparator(scratch, checker):
    source = item_abi_comparator(scratch, checker).read_text()
    for prior, local in (('native_campaign_save_item_tu15', 'native_campaign_save_unit_state_tu15'),
        ('native_campaign_save_item_stage_tu15', 'native_campaign_save_unit_state_stage_tu15'),
        ('NativeCampaignSaveItemStageTu15', 'NativeCampaignSaveUnitStateStageTu15'),
        ('Stage::item_veto', 'Stage::unit_state_veto'), ('item provider/parent', 'unit-state provider/parent')):
        assert prior in source
        source = source.replace(prior, local)
    path = scratch / 'unit-state-abi-comparator.cpp'
    path.write_text(source)
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    source = ROOT / 'src/campaign/ai/native_campaign_save_unit_state_tu15.cpp'
    checker = ROOT / 'tests/native_campaign_save_projectile_tu15_tests.cpp'
    proof = [source, checker, Path(__file__).resolve(), ROOT / 'include/halo2/native_campaign_save_unit_state_tu15.hpp',
        ROOT / 'src/physics/runtime/native_tu15_object_scan.hpp', ROOT / 'include/halo2/native_tu15_object_scan_kernel.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'tools/validate_native_campaign_save_effect_tu15.py', ROOT / 'tools/validate_native_campaign_save_item_tu15.py',
        ROOT / 'tools/validate_native_campaign_save_projectile_tu15.py', ROOT / 'tools/validate_native_campaign_ai_save_actor_tu15.py',
        ROOT / 'tools/validate_native_campaign_ai_save_timer_tu15.py', OBSERVER]
    source_hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    sites = reference(image, scratch)
    inputs = cases()
    prefix_inputs = [copy.deepcopy(row) for row in inputs if row['entry'] == PARENT and not row['effect_veto']]
    for row in prefix_inputs:
        row['return_pc'] = JOIN
    observed = physical(scratch, inputs, 'complete')
    prefixes = {row['id']: row for row in physical(scratch, prefix_inputs, 'actual-effect-miss')}
    visited = set().union(*(row['executed_sites'] for row in observed))
    assert sites.issubset(visited), [hex(site) for site in sorted(sites - visited)]
    rows = comparisons(observed, prefixes)
    fixture = scratch / 'unit-state-comparisons.json'
    fixture.write_text(json.dumps(rows))
    local_checker = abi_comparator(scratch, checker)
    native_results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer'])):
        executable = scratch / f'native-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', local_checker, source, '-o', executable])
        native_results[label] = run([executable, fixture])
        print(native_results[label], flush=True)
    assert source_hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, reference='offline physical unchanged i386', original_image_sha256=NEW_PIN,
        unit_state_owner_sha256=OWNER_SHA, original_unit_state_sites=len(sites),
        direct_cases=sum(row['direct'] for row in rows), effect_miss_handoffs=len(prefixes),
        classic_effect_short_circuit_cases=sum(row['effect_veto'] for row in observed),
        original_unit_vetoes=sum(row['entry'] == PARENT and row['expected'] is not None for row in observed),
        original_next_provider_handoffs=sum(row['entry'] == PARENT and not row['completed'] for row in observed),
        ordered_stores=sum(len(row['stores']) for row in rows), native_results=native_results,
        source_hashes=source_hashes, owned_scratch=str(scratch), retained_large_artifacts=[],
        full_safety_predicate=False, production_binding=False, fault_prefix_claim=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
