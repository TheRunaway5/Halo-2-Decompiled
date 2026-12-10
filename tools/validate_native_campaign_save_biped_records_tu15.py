#!/usr/bin/env python3
"""Compare native FA200 and the complete final campaign save predicate return."""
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
    ROOT, Xbe, _Code, NEW_DEFAULT, NEW_PIN, PARENT, STOP, DIAGNOSTIC, OBSERVER,
    OBJECT_HEADERS, PLAYER_BODY, WEAPON_BODY, ATTACHMENT_BODY,
)
from validate_native_campaign_save_biped_motion_tu15 import (
    BIPED_DATUM, LIMITS, cases as motion_cases, reference as motion_reference,
    checker_source as motion_checker,
)
from validate_native_campaign_save_projectile_tu15 import physical, run, digest

CHECK, RETURN, JOIN = 0xFA200, 0x22CC5D, 0x22CC53
OWNER_SHA = '8194e51be4ba94b3a38689b421f41666453894537df5e171f4f1fd92698fd378'
RECORD_START = 0x170


def reference(image, scratch):
    motion_reference(image, scratch)
    metadata = scratch / 'metadata.json'
    layout = json.loads(metadata.read_text())
    layout['required_owners'] = {}
    code = _Code(image, '.text')
    sites = sorted(complete_body(code, CHECK).code)
    assert hashlib.sha256(b''.join(bytes(code.at(pc).bytes) for pc in sites)).hexdigest() == OWNER_SHA
    registers = {name: index for index, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    for pc in sites:
        ins = code.at(pc)
        operands = []
        for operand in ins.operands:
            if operand.type != X86_OP_MEM or ins.mnemonic == 'lea':
                continue
            reads = bool(operand.access & CS_AC_READ) or ins.mnemonic in ('cmp', 'test', 'comiss')
            writes = bool(operand.access & CS_AC_WRITE) and ins.mnemonic not in ('cmp', 'test', 'comiss')
            operands.append(dict(base=registers.get(ins.reg_name(operand.mem.base), -1),
                index=registers.get(ins.reg_name(operand.mem.index), -1), scale=operand.mem.scale,
                displacement=operand.mem.disp & 0xffffffff, bytes=operand.size, read=reads, write=writes))
        if ins.mnemonic in ('push', 'call', 'pop', 'ret'):
            pushes = ins.mnemonic in ('push', 'call')
            operands.append(dict(base=4, index=-1, scale=1, displacement=0xfffffffc if pushes else 0,
                bytes=4, read=not pushes, write=pushes))
        layout['sites'].append(dict(instruction=pc, bytes=ins.bytes.hex(), operands=operands))
    metadata.write_text(json.dumps(layout))
    return set(sites)


def cases():
    seeds = {row['name']: row for row in motion_cases()}
    result = []

    def add(label, direct, baseline, expected, *, records=(8,), second=(8,), mode=4,
        record_bytes=None, negative_offset=False, own_attachment=False, alias=False, motion_veto=False):
        prefix = 'direct_' if direct else 'parent_'
        row = copy.deepcopy(seeds[prefix + baseline])
        number = len(result)
        blobs = {bank['address']: bytearray.fromhex(bank['before']) for bank in row['banks']}
        body = WEAPON_BODY
        offset = RECORD_START
        if negative_offset:
            body += 0x40
            offset = -0x10
            struct.pack_into('<I', blobs[OBJECT_HEADERS], 3 * 12 + 8, body)
            blobs[WEAPON_BODY][:0] = bytearray(0x40)
        for address, values in ((WEAPON_BODY, records), (ATTACHMENT_BODY, second)):
            base = body - WEAPON_BODY if address == WEAPON_BODY else 0
            start = offset if address == WEAPON_BODY else RECORD_START
            byte_count = record_bytes if record_bytes is not None and address == WEAPON_BODY else len(values) * 8
            bank = blobs[address]
            bank[base + 0x10a] = mode if address == WEAPON_BODY else 4
            struct.pack_into('<hh', bank, base + 0x120, byte_count, start)
            if not motion_veto:
                struct.pack_into('<3f', bank, base + 0x88, 0.0, 0.0, 0.0)
            for index, word in enumerate(values):
                struct.pack_into('<H', bank, base + start + index * 8 + 4, word)
        if own_attachment:
            struct.pack_into('<I', blobs[PLAYER_BODY], 0x14, BIPED_DATUM)
        output = body + offset + 4 if alias else DIAGNOSTIC
        if direct:
            top = row['gp'][4]
            struct.pack_into('<II', blobs[top - 448], 448, RETURN, output)
        rounding = number % 4
        row.update(id=number, name=prefix + label, gameplay_entry=CHECK, entry=CHECK if direct else PARENT,
            return_pc=RETURN if direct else STOP, output=output, expected=expected,
            prefix_veto='motion' if motion_veto else None,
            before_fp=[0x027f | rounding << 10, (number % 8) << 11, 0x1f80 | rounding << 13 | number % 64],
            live_x87=[struct.pack('<QH', 0x8000000000000000 + (lane << 58), 0x3fff + lane).hex()
                      for lane in range(number % 4)],
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(blobs.items())])
        result.append(row)

    profiles = (
        ('no_players', 'no_players', None, {}),
        ('negative_player_horizon', 'negative_player_horizon', None, {}),
        ('sparse_none_units', 'empty_subject_slots', None, {}),
        ('no_bipeds', 'no_bipeds', None, {}),
        ('strict_distance_limit', 'strict_distance_limit', None, {}),
        ('beyond_distance_limit', 'outside_range', None, {}),
        ('unordered_position', 'unordered_position', None, {}),
        ('first_record', 'ordered_near_speed_limit', BIPED_DATUM, {}),
        ('near_xyz', 'inside_range', BIPED_DATUM, {}),
        ('mode_bit_2_clear', 'ordered_near_speed_limit', None, dict(mode=0xfb)),
        ('zero_count', 'ordered_near_speed_limit', None, dict(records=())),
        ('truncated_count', 'ordered_near_speed_limit', None, dict(record_bytes=7)),
        ('count_rounds_down', 'ordered_near_speed_limit', None, dict(records=(7, 8), record_bytes=15)),
        ('low_three_bits_clear', 'ordered_near_speed_limit', None, dict(records=(0, 7, 3))),
        ('first_qualifying_record', 'ordered_near_speed_limit', BIPED_DATUM, dict(records=(7, 0x8000, 8))),
        ('signed_byte_length_has_logical_shift', 'ordered_near_speed_limit', BIPED_DATUM, dict(record_bytes=-1)),
        ('signed_record_offset', 'ordered_near_speed_limit', BIPED_DATUM, dict(negative_offset=True)),
        ('first_biped_order', 'first_biped_wins', BIPED_DATUM, {}),
        ('later_biped_order', 'first_biped_wins', 0xBBD40004, dict(records=(0, 7))),
        ('matching_null_stops_iteration', 'nullptr_body_stops_before_second', None, {}),
        ('zero_salt_skips', 'zero_salt_skipped', 0xBBD40004, {}),
        ('masked_type_and_unrestricted_flags', 'masked_type_and_flags', BIPED_DATUM, {}),
        ('second_player_bitmap_word', 'second_player_within_range', BIPED_DATUM, {}),
        ('later_player_beyond_horizon', 'player_horizon_excludes_second_bitmap', None, {}),
        ('last_of_sixteen_players', 'capacity_16_includes_last_slot', BIPED_DATUM, {}),
    )
    for direct in (True, False):
        for label, baseline, expected, args in profiles:
            add(label, direct, baseline, expected, **args)
    add('candidate_is_own_attachment', True, 'ordered_near_speed_limit', None, own_attachment=True)
    add('different_attachment_is_admitted', True, 'other_attached_player_omitted', BIPED_DATUM)
    add('attachment_skip_then_second_player', True, 'second_unattached_player_used', BIPED_DATUM)
    add('diagnostic_aliases_record_word', True, 'ordered_near_speed_limit', BIPED_DATUM, alias=True)
    add('prior_motion_veto_bypasses_final_guard', False, 'ordered_near_speed_limit', None, motion_veto=True)
    return result


def native_rows(complete, joins):
    result = []
    for row in complete:
        direct = row['entry'] == CHECK
        expected = row['expected']
        diag = [event for event in row['writes'] if event['address'] == row['output']]
        assert row['completed'], row['name']
        if row['prefix_veto']:
            assert row['callee_entry'] is None and (row['boundary_gp'][0] & 255) == 0
            assert [event['instruction'] for event in diag] == [0x22CB93, 0xFA1E1]
            continue
        assert row['callee_entry']['stack_hex'][:16] == struct.pack('<II', RETURN, row['output']).hex(), row['name']
        assert (row['boundary_gp'][0] & 255) == int((expected is not None) == direct), row['name']
        assert [event['instruction'] for event in diag] == (
            ([] if direct else [0x22CB93]) + ([] if expected is None else [0xFA417])), row['name']
        if expected is not None:
            assert diag[-1]['written'] == struct.pack('<I', expected).hex(), row['name']
        prefix = joins.get(row['id'])
        if prefix:
            assert prefix['completed'] and prefix['callee_entry'] is None
            assert {0x17A760, 0xCE650, 0x150A60, 0x1509D0, 0xF9FC0, 0x22CC51}.issubset(prefix['executed_sites'])
            assert prefix['boundary_gp'][3] & 255 == 1 and prefix['boundary_gp'][0] & 255 == 0
            before = dict(gp=prefix['boundary_gp'], fp=prefix['after_fp'], eflags=prefix['returned_eflags'],
                xmm=prefix['returned_xmm'], live_x87=row['live_x87'])
        else:
            before = dict(gp=row['gp'], fp=row['before_fp'], eflags=row['eflags'], live_x87=row['live_x87'],
                xmm=[[0x6b000000 + row['id'] * 37 + lane * 4 + part for part in range(4)] for lane in range(8)])
        preimages = {bank['address']: bank['after'] for bank in prefix['banks']} if prefix else {}
        result.append(dict(name=row['name'], direct=direct, before=before,
            expected_gp=row['boundary_gp'], expected_eflags=row['returned_eflags'],
            expected_fp=row['after_fp'], expected_xmm=row['returned_xmm'], veto=expected is not None,
            datum=expected, stores=row['writes'][len(prefix['writes']) if prefix else 0:],
            banks=[dict(address=bank['address'], before=preimages.get(bank['address'], bank['before']), after=bank['after'])
                for bank in row['banks']] + [dict(address=address, before=value.hex(), after=value.hex())
                    for address, value in LIMITS.items()]))
    return result


def comparator(scratch, checker):
    source = motion_checker(scratch, checker).read_text()
    source = source.replace('biped_motion', 'biped_records').replace('BipedMotion', 'BipedRecords')
    source = source.replace('Stage::moving_biped_veto', 'Stage::biped_record_veto')
    driver = scratch / 'biped-records-comparator.cpp'
    driver.write_text(source)
    return driver


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    source = ROOT / 'src/campaign/ai/native_campaign_save_biped_records_tu15.cpp'
    checker = ROOT / 'tests/native_campaign_save_projectile_tu15_tests.cpp'
    iterator = ROOT / 'src/core/native_tu15_data_array_iteration.cpp'
    proof = [source, checker, iterator, Path(__file__).resolve(), OBSERVER,
        ROOT / 'include/halo2/native_campaign_save_biped_records_tu15.hpp',
        ROOT / 'include/halo2/native_tu15_data_array_iteration.hpp',
        ROOT / 'include/halo2/native_tu15_object_scan_kernel.hpp',
        ROOT / 'src/physics/runtime/native_tu15_object_scan.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'tools/validate_native_campaign_save_biped_motion_tu15.py',
        ROOT / 'tools/validate_native_campaign_save_player_unit_tu15.py',
        ROOT / 'tools/validate_native_campaign_save_projectile_tu15.py',
        ROOT / 'tools/validate_native_campaign_ai_save_actor_tu15.py',
        ROOT / 'tools/validate_native_campaign_ai_save_timer_tu15.py']
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    sites = reference(Xbe(NEW_DEFAULT), scratch)
    rows = cases()
    complete = physical(scratch, rows, 'biped-records-complete')
    assert all(row['prefix_veto'] or row['callee_entry'] is not None for row in complete), [
        row['name'] for row in complete if not row['prefix_veto'] and row['callee_entry'] is None]
    prefixes = [copy.deepcopy(row) for row in rows if row['entry'] == PARENT and not row['prefix_veto']]
    for row in prefixes:
        row['return_pc'] = JOIN
    joins = {row['id']: row for row in physical(scratch, prefixes, 'actual-final-guard-join')}
    visited = set().union(*(row['executed_sites'] for row in complete))
    assert sites.issubset(visited), [hex(site) for site in sorted(sites - visited)]
    compared = native_rows(complete, joins)
    fixture = scratch / 'biped-records-comparisons.json'
    fixture.write_text(json.dumps(compared))
    driver = comparator(scratch, checker)
    results = {}
    for name, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer'])):
        executable = scratch / f'native-{name}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, source, iterator, '-o', executable])
        results[name] = run([executable, fixture])
        print(results[name], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, biped_records_owner_sha256=OWNER_SHA,
        reference='offline physical unchanged i386', original_biped_records_sites=len(sites),
        raw_cases=len(compared), typed_cases=len(compared), genuine_final_guard_caller_frames=len(joins),
        original_parent_veto_returns=sum(row['entry'] == PARENT and row['expected'] is not None for row in complete),
        original_parent_safe_returns=sum(row['entry'] == PARENT and row['expected'] is None and not row['prefix_veto']
            for row in complete), original_prior_motion_vetoes=sum(bool(row['prefix_veto']) for row in complete),
        ordered_stores=sum(len(row['stores']) for row in compared), native_results=results,
        source_hashes=pins, owned_scratch=str(scratch), retained_large_artifacts=[],
        production_binding=False, native_full_safety_predicate_composed=False, fault_prefix_claim=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
