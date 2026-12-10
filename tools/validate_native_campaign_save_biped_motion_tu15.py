#!/usr/bin/env python3
"""Compare native F9FC0 and the save predicate's actual 22CC4A call on physical x86."""
import argparse
import copy
import hashlib
import json
import math
import os
import struct
from pathlib import Path

from capstone import CS_AC_READ, CS_AC_WRITE
from capstone.x86_const import X86_OP_MEM

from generate_physics_live_support_tu15 import complete_body
from validate_native_campaign_ai_save_actor_tu15 import (
    ROOT, Xbe, _Code, NEW_DEFAULT, NEW_PIN, PARENT, STOP, DIAGNOSTIC, NONE, OBSERVER, INPUTS,
    OBJECT_POOL, OBJECT_HEADERS, PLAYER_BODY, ACTOR_UNIT_BODY, WEAPON_BODY, ATTACHMENT_BODY,
)
from validate_native_campaign_save_player_unit_tu15 import (
    PLAYER_ARRAY, PLAYER_BITS, PLAYER_ROWS, STRIDE, DATUMS, inputs as player_inputs,
    reference as player_reference,
)
from validate_native_campaign_save_projectile_tu15 import physical, run, digest

CHECK, RETURN, JOIN, NEXT = 0xF9FC0, 0x22CC4F, 0x22CC45, 0x22CC53
OWNER_SHA = '0b58a2f61438cc9a846e7b99e3cf96c193f702e5d9e6f25ad3fd5b0280419d32'
SESSION, GAME = 0x4F54F0, 0x4F3218
SESSION_DATA, GAME_DATA = INPUTS + 0xA800, INPUTS + 0xA880
GAME_FLAG = GAME_DATA + 0x1121
LIMITS = {0x4500B8: bytes.fromhex('0000c842'), 0x46A0D0: bytes.fromhex('0000803f')}
BIPED_DATUM = 0xE5DB0003


def reference(image, scratch):
    player_reference(image, scratch)
    metadata = scratch / 'metadata.json'
    layout = json.loads(metadata.read_text())
    layout['required_owners'] = {str(NEXT): 'next campaign save provider at FA200'}
    code = _Code(image, '.text')
    sites = sorted(complete_body(code, CHECK).code)
    assert hashlib.sha256(b''.join(bytes(code.at(site).bytes) for site in sites)).hexdigest() == OWNER_SHA
    registers = {name: index for index, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    for site in sites:
        ins = code.at(site)
        operands = []
        for operand in ins.operands:
            if operand.type != X86_OP_MEM or ins.mnemonic == 'lea':
                continue
            reads = bool(operand.access & CS_AC_READ) or ins.mnemonic in ('cmp', 'test', 'comiss')
            writes = bool(operand.access & CS_AC_WRITE) and ins.mnemonic not in ('cmp', 'test', 'comiss')
            operands.append(dict(base=registers.get(ins.reg_name(operand.mem.base), -1),
                index=registers.get(ins.reg_name(operand.mem.index), -1), scale=operand.mem.scale,
                displacement=operand.mem.disp & NONE, bytes=operand.size, read=reads, write=writes))
        if ins.mnemonic in ('push', 'call', 'pop', 'ret'):
            pushes = ins.mnemonic in ('push', 'call')
            operands.append(dict(base=4, index=-1, scale=1, displacement=0xfffffffc if pushes else 0,
                bytes=4, read=not pushes, write=pushes))
        layout['sites'].append(dict(instruction=site, bytes=ins.bytes.hex(), operands=operands))
    metadata.write_text(json.dumps(layout))

    constants = scratch / 'motion-constants.bin'
    constants.write_bytes(image.read(0x450000, 4096))
    for address, expected in LIMITS.items():
        assert image.read(address, 4) == expected
    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    for section, address, declaration in (
        ('.save_motion_constants', 0x450000, f'"a"\n.incbin "{constants}"'),
        ('.save_game_state', GAME & ~4095, '"aw"\n.space 4096'),
    ):
        text = linker.read_text()
        assert f'0x{address:x}:' not in text
        linker.write_text(text.rstrip()[:-1] + f' {section} 0x{address:x}:{{*({section})}} }}\n')
        with assembly.open('a') as output:
            output.write(f'.section {section},{declaration}\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])
    return set(sites)


def biped(index=3, *, salt=0xE5DB, flags=0, kind=1, point=(1.0, 2.0, 2.0), speed=(1.0, 0.0, 0.0), null=False):
    return index, salt, flags, kind, point, speed, null


def cases():
    seed = next(row for row in player_inputs() if row['name'] == 'parent_none_and_clear')
    rows = []

    def declare(name, direct, expected, *, candidates=(biped(),), players={0: DATUMS[0]},
        player_positions=((0.0, 0.0, 0.0), (10.0, 0.0, 0.0)), parents=(NONE, NONE),
        horizon=None, object_horizon=None, alias=False, prefix_veto=None):
        row = copy.deepcopy(seed)
        number = len(rows)
        blobs = {bank['address']: bytearray.fromhex(bank['before']) for bank in row['banks']}

        def word(base, offset, value):
            struct.pack_into('<I', blobs[base], offset, value & NONE)

        def vec(base, offset, value):
            struct.pack_into('<3f', blobs[base], offset, *value)

        for address, size in ((SESSION, 4), (GAME, 4), (SESSION_DATA, 0x10), (GAME_FLAG, 1)):
            blobs[address] = bytearray(size)
        word(SESSION, 0, SESSION_DATA)
        word(GAME, 0, GAME_DATA)
        if prefix_veto == 'session':
            blobs[SESSION_DATA][5] = 7
        if prefix_veto == 'game':
            blobs[GAME_FLAG][0] = 9
        word(PLAYER_ARRAY, 0x38, max(players, default=-1) + 1 if horizon is None else horizon)
        struct.pack_into('<Q', blobs[PLAYER_BITS], 0, sum(1 << index for index in players))
        for index in range(40):
            word(PLAYER_ROWS, index * STRIDE + 0x2c, players.get(index, NONE))
        for body, parent, point in zip((PLAYER_BODY, ACTOR_UNIT_BODY), parents, player_positions):
            word(body, 0x14, parent)
            vec(body, 0x30, point)
            blobs[body][0x10a] = 0
        if prefix_veto == 'player_unit':
            blobs[PLAYER_BODY][0x10a] = 8
        last = max((entry[0] for entry in candidates), default=2) + 1
        word(OBJECT_POOL, 0x38, last if object_horizon is None else object_horizon)
        for index, salt, flags, kind, point, speed, null in candidates:
            address = WEAPON_BODY if index == 3 else ATTACHMENT_BODY
            struct.pack_into('<HBBII', blobs[OBJECT_HEADERS], index * 12, salt, flags, kind, NONE, 0 if null else address)
            vec(address, 0x30, point)
            vec(address, 0x88, speed)
        top = row['gp'][4]
        saved_stack = blobs.pop(top - 128)
        stack = blobs[top - 448] = bytearray((index * 13 + 0x21 + number * 3) & 255 for index in range(464))
        stack[-len(saved_stack):] = saved_stack
        output = WEAPON_BODY + 0x88 if alias else DIAGNOSTIC
        if direct:
            struct.pack_into('<II', stack, 448, RETURN, output)
        rounding = number % 4
        row.update(id=number, name=('direct_' if direct else 'parent_') + name,
            entry=CHECK if direct else PARENT, return_pc=RETURN if direct else STOP, gameplay_entry=CHECK,
            expected=expected, output=output, prefix_veto=prefix_veto,
            before_fp=[0x027f | rounding << 10, (number % 8) << 11, 0x1f80 | rounding << 13 | number % 64],
            live_x87=[struct.pack('<QH', 0x8000000000000000 + (lane << 58), 0x3fff + lane).hex()
                for lane in range(number % 4)],
            banks=[dict(address=address, before=body.hex()) for address, body in sorted(blobs.items())])
        rows.append(row)

    ordinary = (
        ('no_players', None, dict(players={})),
        ('negative_player_horizon', None, dict(horizon=-1)),
        ('empty_subject_slots', None, dict(players={1: NONE, 33: NONE})),
        ('no_bipeds', None, dict(candidates=())),
        ('ordered_near_speed_limit', BIPED_DATUM, dict()),
        ('strict_distance_limit', None, dict(candidates=(biped(point=(6.0, 0.0, 8.0)),))),
        ('inside_range', BIPED_DATUM, dict(candidates=(biped(point=(6.0, 0.0, 7.9), speed=(0.8, 0.6, 0.1)),))),
        ('outside_range', None, dict(candidates=(biped(point=(6.0, 0.0, 8.1), speed=(3.0, 0.0, 0.0)),))),
        ('below_speed_limit', None, dict(candidates=(biped(speed=(0.5, 0.5, 0.5)),))),
        ('negative_speed_at_limit', BIPED_DATUM, dict(candidates=(biped(speed=(0.0, -1.0, 0.0)),))),
        ('infinite_speed', BIPED_DATUM, dict(candidates=(biped(speed=(0.0, 0.0, math.inf)),))),
        ('unordered_speed', None, dict(candidates=(biped(speed=(math.nan, 0.0, 0.0)),))),
        ('unordered_position', None, dict(candidates=(biped(point=(0.0, math.nan, 0.0)),))),
        ('later_biped_selected', 0xBBD40004, dict(candidates=(biped(speed=(0.5, 0.0, 0.0)), biped(4, salt=0xBBD4)))),
        ('first_biped_wins', BIPED_DATUM, dict(candidates=(biped(), biped(4, salt=0xBBD4)))),
        ('nullptr_body_stops_before_second', None, dict(candidates=(biped(null=True), biped(4, salt=0xBBD4)))),
        ('zero_salt_skipped', 0xBBD40004, dict(candidates=(biped(salt=0), biped(4, salt=0xBBD4)))),
        ('masked_type_and_flags', BIPED_DATUM, dict(candidates=(biped(kind=0x21, flags=0x80),))),
        ('horizon_excludes_biped', None, dict(object_horizon=3)),
        ('second_player_within_range', BIPED_DATUM, dict(players={1: DATUMS[0], 33: DATUMS[1]},
            candidates=(biped(point=(10.0, 0.0, 1.0)),))),
        ('player_horizon_excludes_second_bitmap', None, dict(players={1: DATUMS[0], 33: DATUMS[1]}, horizon=33,
            candidates=(biped(point=(10.0, 0.0, 1.0)),))),
        ('capacity_16_excludes_next_occupied_slot', None, dict(
            players={i: DATUMS[0] if i < 16 else DATUMS[1] for i in range(17)},
            candidates=(biped(point=(12.0, 0.0, 0.0)),))),
        ('capacity_16_includes_last_slot', BIPED_DATUM, dict(
            players={i: DATUMS[0] if i < 15 else DATUMS[1] for i in range(16)},
            candidates=(biped(point=(12.0, 0.0, 0.0)),))),
    )
    for direct in (True, False):
        for name, result, parameters in ordinary:
            declare(name, direct, result, **parameters)
    declare('attached_player_omitted', True, None, parents=(BIPED_DATUM, NONE))
    declare('other_attached_player_omitted', True, None, parents=(0xA7770004, NONE))
    declare('second_unattached_player_used', True, BIPED_DATUM,
        players={0: DATUMS[0], 7: DATUMS[1]}, parents=(BIPED_DATUM, NONE))
    declare('diagnostic_aliases_selected_speed', True, BIPED_DATUM, alias=True)
    for label in ('player_unit', 'session', 'game'):
        declare('earlier_' + label + '_veto', False, None, prefix_veto=label)
    return rows


def comparisons(complete, joins):
    native = []
    for row in complete:
        direct = row['entry'] == CHECK
        expected = row['expected']
        output = row['output']
        diag = [event for event in row['writes'] if event['address'] == output]
        if row['prefix_veto']:
            assert row['completed'] and row['callee_entry'] is None
            assert [event['instruction'] for event in diag] == (
                [0x22CB93, 0x150A56] if row['prefix_veto'] == 'player_unit' else [0x22CB93])
            continue
        assert row['callee_entry']['stack_hex'][:16] == struct.pack('<II', RETURN, output).hex(), row['name']
        assert (row['boundary_gp'][0] & 255) == int(direct and expected is not None), row['name']
        assert row['completed'] == (direct or expected is not None), row['name']
        assert row['completed'] or row['boundary']['instruction'] == NEXT
        assert [event['instruction'] for event in diag] == (
            ([] if direct else [0x22CB93]) + ([] if expected is None else [0xFA1E1])), row['name']
        if expected is not None:
            assert diag[-1]['written'] == struct.pack('<I', expected).hex()
        prefix = joins.get(row['id'])
        if prefix:
            assert prefix['completed'] and prefix['callee_entry'] is None
            assert {0x17A760, 0xCE650, 0x150A60, 0x1509D0, 0x22CC43}.issubset(prefix['executed_sites'])
            before = dict(gp=prefix['boundary_gp'], fp=prefix['after_fp'], eflags=prefix['returned_eflags'],
                xmm=prefix['returned_xmm'], live_x87=row['live_x87'])
        else:
            before = dict(gp=row['gp'], fp=row['before_fp'], eflags=row['eflags'], live_x87=row['live_x87'],
                xmm=[[0x6b000000 + row['id'] * 37 + lane * 4 + part for part in range(4)] for lane in range(8)])
        preimages = {bank['address']: bank['after'] for bank in prefix['banks']} if prefix else {}
        native.append(dict(name=row['name'], direct=direct, before=before,
            expected_gp=row['boundary_gp'], expected_eflags=row['returned_eflags'],
            expected_fp=row['after_fp'], expected_xmm=row['returned_xmm'], veto=expected is not None,
            datum=expected, stores=row['writes'][len(prefix['writes']) if prefix else 0:],
            banks=[dict(address=bank['address'], before=preimages.get(bank['address'], bank['before']), after=bank['after'])
                for bank in row['banks']] + [dict(address=address, before=value.hex(), after=value.hex())
                    for address, value in LIMITS.items()]))
    return native


def checker_source(scratch, checker):
    driver = scratch / 'biped-motion-comparator.cpp'
    source = checker.read_text().replace('projectile', 'biped_motion').replace('Projectile', 'BipedMotion')
    source = source.replace('Stage::biped_motion_veto', 'Stage::moving_biped_veto')
    anchor = '        std::vector<SourcePhysicsContactRecordStore> stores;'
    assert source.count(anchor) == 1
    source = source.replace(anchor, '''
        auto typed_fp = NativeTu15PhysicsFrameFp{controls.x87_control_word, std::uint16_t(abi.x87_status), controls.mxcsr};
        const auto datum = native_campaign_save_biped_motion_datum_tu15(memory, typed_fp);
        const auto &expected_datum = row.at("datum");
        check(expected_datum.is_null() ? !datum : datum == expected_datum.get<std::uint32_t>(), "typed salted datum");
        const auto &typed_out = row.at("expected_fp");
        check(typed_fp.control_word == typed_out[0] && typed_fp.status == typed_out[1] &&
            typed_fp.mxcsr == typed_out[2], "typed retained FP");
        for (const auto &bank : row.at("banks"))
            check(memory.banks.at(bank.at("address")) == decode(bank.at("before")), "typed read-only state");
''' + anchor)
    driver.write_text(source)
    return driver


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    source = ROOT / 'src/campaign/ai/native_campaign_save_biped_motion_tu15.cpp'
    checker = ROOT / 'tests/native_campaign_save_projectile_tu15_tests.cpp'
    iterator = ROOT / 'src/core/native_tu15_data_array_iteration.cpp'
    proof = [source, checker, iterator, Path(__file__).resolve(), OBSERVER,
        ROOT / 'include/halo2/native_campaign_save_biped_motion_tu15.hpp',
        ROOT / 'include/halo2/native_tu15_data_array_iteration.hpp',
        ROOT / 'include/halo2/native_tu15_object_scan_kernel.hpp',
        ROOT / 'src/physics/runtime/native_tu15_object_scan.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'tools/validate_native_campaign_save_player_unit_tu15.py',
        ROOT / 'tools/validate_native_campaign_save_projectile_tu15.py',
        ROOT / 'tools/validate_native_campaign_ai_save_actor_tu15.py',
        ROOT / 'tools/validate_native_campaign_ai_save_timer_tu15.py']
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    sites = reference(Xbe(NEW_DEFAULT), scratch)
    rows = cases()
    prefixes = [copy.deepcopy(row) for row in rows if row['entry'] == PARENT and not row['prefix_veto']]
    for row in prefixes:
        row['return_pc'] = JOIN
    complete = physical(scratch, rows, 'biped-motion-complete')
    assert all(row['prefix_veto'] or row['callee_entry'] is not None for row in complete), [
        row['name'] for row in complete if not row['prefix_veto'] and row['callee_entry'] is None]
    before = {row['id']: row for row in physical(scratch, prefixes, 'actual-save-predicate-join')}
    visited = set().union(*(row['executed_sites'] for row in complete))
    assert sites.issubset(visited), [hex(site) for site in sorted(sites - visited)]
    compared = comparisons(complete, before)
    fixture = scratch / 'biped-motion-comparisons.json'
    fixture.write_text(json.dumps(compared))
    driver = checker_source(scratch, checker)
    results = {}
    for name, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer'])):
        executable = scratch / f'native-{name}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, source, iterator, '-o', executable])
        results[name] = run([executable, fixture])
        print(results[name], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, biped_motion_owner_sha256=OWNER_SHA,
        reference='offline physical unchanged i386', original_biped_motion_sites=len(sites),
        raw_cases=len(compared), typed_cases=len(compared), root_prefix_handoffs=len(before),
        earlier_vetoes=sum(bool(row['prefix_veto']) for row in complete),
        original_biped_motion_vetoes=sum(row['entry'] == PARENT and row['expected'] is not None for row in complete),
        original_next_provider_handoffs=sum(row['entry'] == PARENT and not row['completed'] for row in complete),
        ordered_stores=sum(len(row['stores']) for row in compared), native_results=results,
        original_scalar_operands={hex(address): value.hex() for address, value in LIMITS.items()},
        source_hashes=pins, owned_scratch=str(scratch), retained_large_artifacts=[],
        production_binding=False, full_safety_predicate=False, fault_prefix_claim=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
