#!/usr/bin/env python3
"""Qualify the argument-zero save actor filter against the unchanged physical caller."""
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
from validate_native_campaign_ai_save_timer_tu15 import (
    ROOT, Xbe, _Code, NEW_DEFAULT, NEW_PIN, STACK, SP, STOP, PARENT, NEXT,
    TIMER_BINDING, CLOCK_BINDING, DIAGNOSTIC, INPUTS, OBSERVER, digest, run, physical,
    metadata as timer_metadata,
)

ACTOR = 0x1D2580
ACTOR_RETURN = 0x22CBB1
AFTER_NO_ACTOR = 0x22CBD9
OWNER_PINS = {
    ACTOR: 'ca8533ad4af8543f1863c4f83dd36d41a6fbe84b0678241db61cba79cc0904fa',
    0xBBE00: '989a1003d1c8708863adda48cb700b92fa1ae0ccc5e2f1afe3004e1ffd74e3cf',
    0x1EA1D0: 'b5905375d7625474b88f838e2bbbba4204167d70569a2666e617e58045514421',
    0x1ED530: 'c0dd82abb4ebd90fb741c84bfbb540bf983517d3e698c9f7bb7522ab083fc204',
    0x267450: '83211d8455a68448d973d6d1db6a2de31809c57bbddf7dced56fd85ed428fe6f',
}

GLOBAL_PROPERTIES, GLOBAL_GROUPS, GLOBAL_QUERIES = 0x50EEF0, 0x50EEF4, 0x50EEEC
GLOBAL_ACTORS, GLOBAL_OBJECTS, GLOBAL_TAGS = 0x5020C8, 0x4ECBD0, 0x4F0414
CLOCK, TIMER_DATA, PROPERTY_POOL, BITMAP = (INPUTS + offset for offset in (0, 0x100, 0x200, 0x300))
PROPERTY_ROWS, GROUP_POOL, GROUP_ROWS = (INPUTS + offset for offset in (0x1000, 0x2200, 0x2300))
ACTOR_POOL, ACTOR_ROWS, OBJECT_POOL, OBJECT_HEADERS = (INPUTS + offset for offset in (0x2700, 0x3000, 0x5000, 0x5100))
PLAYER_BODY, ACTOR_UNIT_BODY, WEAPON_BODY, ATTACHMENT_BODY = (INPUTS + offset for offset in (0x6000, 0x7000, 0x8000, 0x9000))
QUERY_POOL, QUERY_ROWS, TAG_ROWS = (INPUTS + offset for offset in (0xA000, 0xA100, 0xB000))
CHARACTER, WEAPON_BLOCK, UNIT_DEFINITION = (INPUTS + offset for offset in (0xC000, 0xD000, 0xE000))
CHARACTER_PARENT = CHARACTER + 0x300
NONE = 0xFFFFFFFF


def metadata(image):
    result = timer_metadata(image)
    result['required_owners'] = {str(AFTER_NO_ACTOR): 'next safety provider'}
    groups = {}
    code = _Code(image, '.text')
    registers = {name: n for n, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    for entry, pin in OWNER_PINS.items():
        pcs = sorted(complete_body(code, entry).code)
        groups[entry] = pcs
        assert hashlib.sha256(b''.join(bytes(code.at(pc).bytes) for pc in pcs)).hexdigest() == pin
        for position in pcs:
            ins = code.at(position)
            operands = []
            for operand in ins.operands:
                if operand.type != X86_OP_MEM or ins.mnemonic == 'lea':
                    continue
                read = bool(operand.access & CS_AC_READ)
                write = bool(operand.access & CS_AC_WRITE)
                if ins.mnemonic in ('fistp', 'fstp'):
                    read, write = False, True
                if ins.mnemonic in ('fld', 'fsub', 'test', 'cmp', 'comiss'):
                    read, write = True, False
                operands.append(dict(base=registers.get(ins.reg_name(operand.mem.base), -1),
                    index=registers.get(ins.reg_name(operand.mem.index), -1), scale=operand.mem.scale,
                    displacement=operand.mem.disp & NONE, bytes=operand.size, read=read, write=write))
            if ins.mnemonic in ('push', 'call', 'pop', 'ret'):
                pushes = ins.mnemonic in ('push', 'call')
                operands.append(dict(base=4, index=-1, scale=1, displacement=0xFFFFFFFC if pushes else 0,
                    bytes=4, read=not pushes, write=pushes))
            result['sites'].append(dict(instruction=position, bytes=ins.bytes.hex(), operands=operands))
    return result, groups


def build_reference(image, description, scratch):
    original = image.section('.text')
    (scratch / 'text.bin').write_bytes(image.section_bytes(original))
    (scratch / 'metadata.json').write_text(json.dumps(description))
    cold_ranges = {address & ~4095 for address in (TIMER_BINDING, CLOCK_BINDING, DIAGNOSTIC,
        GLOBAL_PROPERTIES, GLOBAL_GROUPS, GLOBAL_QUERIES, GLOBAL_ACTORS, GLOBAL_OBJECTS, GLOBAL_TAGS)}
    ranges = {f'cold_{n}': (address, 4096) for n, address in enumerate(sorted(cold_ranges))}
    ranges.update(inputs=(INPUTS, 0x10000), stack=(STACK, 65536))
    constants = image.read(0x46A000, 4096)
    (scratch / 'constants.bin').write_bytes(constants)
    assembly = f'.code32\n.section .original,"ax"\n.incbin "{scratch / "text.bin"}"\n'
    assembly += ''.join(f'.section .{name},"aw"\n.space {size}\n' for name, (_, size) in ranges.items())
    assembly += f'.section .constants,"a"\n.incbin "{scratch / "constants.bin"}"\n'
    assembly += '.section .stop,"ax"\nint3\n.section .bridge,"ax"\n.globl _start\n_start:\nfninit\nint3\njmp _start\n'
    layout = f'ENTRY(_start)\nSECTIONS {{.original 0x{original.va:x}:{{*(.original)}} '
    layout += ''.join(f'.{name} 0x{address:x}:{{*(.{name})}} ' for name, (address, _) in ranges.items())
    layout += f'.constants 0x46a000:{{*(.constants)}} .stop 0x{STOP:x}:{{*(.stop)}} .bridge 0x70000000:{{*(.bridge)}}}}\n'
    (scratch / 'original.s').write_text(assembly)
    (scratch / 'link.ld').write_text(layout)
    run(['as', '--32', scratch / 'original.s', '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', scratch / 'link.ld', scratch / 'original.o', '-o', scratch / 'reference'])
    run(['c++', '-std=c++20', '-O2', OBSERVER, '-o', scratch / 'observer'])
    return constants


def cases():
    rows = []

    def append(name, entry, expected, *, occupied=(0,), high_water=None, group_flags=(1, 1), player=0x92340005,
        actor_active=True, actor_body_flag=True, unit_flags=0, authored_distance=0.0, target=(0.5, 0.5, 0.5),
        second_target=None, position=(0.0, 0.0, 0.0), kind=0, focus=True, query_tick=None, now=100, rate=30,
        weapon_block=None, unit_available=True, attached=False, attachment_scale=1.0, secondary_weapon=False,
        character_inherited=False, weapon_matches=True):
        number = len(rows)
        unit_datums = (0xE5450002, 0xCE720005) if unit_available else (NONE, NONE)
        blobs = {address: bytearray(size) for address, size in ((CLOCK, 12), (TIMER_DATA, 4),
            (PROPERTY_POOL, 0x4c), (BITMAP, 8), (PROPERTY_ROWS, 0x800), (GROUP_POOL, 0x4c), (GROUP_ROWS, 0xC4),
            (ACTOR_POOL, 0x4c), (ACTOR_ROWS, 2 * 0x888), (OBJECT_POOL, 0x4c), (OBJECT_HEADERS, 80),
            (PLAYER_BODY, 0x400), (ACTOR_UNIT_BODY, 0x300), (WEAPON_BODY, 0x200), (ATTACHMENT_BODY, 0x300),
            (QUERY_POOL, 0x4c), (QUERY_ROWS, 0x124), (TAG_ROWS, 0x80), (CHARACTER, 0x110), (CHARACTER_PARENT, 0x110),
            (WEAPON_BLOCK, 0xcc), (UNIT_DEFINITION, 0xc0))}
        bindings = {TIMER_BINDING: TIMER_DATA, CLOCK_BINDING: CLOCK, DIAGNOSTIC: 0xE1CCDDEE,
            GLOBAL_PROPERTIES: PROPERTY_POOL, GLOBAL_GROUPS: GROUP_POOL, GLOBAL_QUERIES: QUERY_POOL,
            GLOBAL_ACTORS: ACTOR_POOL, GLOBAL_OBJECTS: OBJECT_POOL, GLOBAL_TAGS: TAG_ROWS}
        blobs.update({address: bytearray(struct.pack('<I', value)) for address, value in bindings.items()})
        sp = SP - (number % 4) * 4
        blobs[sp - 128] = bytearray((number * 7 + n * 13 + 0x35) & 255 for n in range(144))

        def put(base, offset, format, value):
            struct.pack_into('<' + format, blobs[base], offset, value)

        def word(base, offset, value):
            put(base, offset, 'I', value & NONE)

        def point(base, offset, xyz):
            struct.pack_into('<fff', blobs[base], offset, *xyz)

        def backing(pool, records):
            word(pool, 0x44, records)

        word(sp - 128, 128, STOP if entry == PARENT else ACTOR_RETURN)
        word(sp - 128, 132, 0)
        word(TIMER_DATA, 0, NONE)
        word(CLOCK, 8, now)
        put(CLOCK, 2, 'h', rate)
        for pool, items in ((PROPERTY_POOL, PROPERTY_ROWS), (GROUP_POOL, GROUP_ROWS), (ACTOR_POOL, ACTOR_ROWS),
            (OBJECT_POOL, OBJECT_HEADERS), (QUERY_POOL, QUERY_ROWS)):
            backing(pool, items)
        word(PROPERTY_POOL, 0x24, 0x3C)
        word(PROPERTY_POOL, 0x38, high_water if high_water is not None else max(occupied, default=-1) + 1)
        word(PROPERTY_POOL, 0x48, BITMAP)
        for offset, slot in enumerate(occupied):
            word(BITMAP, (slot // 32) * 4, struct.unpack_from('<I', blobs[BITMAP], (slot // 32) * 4)[0] | (1 << (slot % 32)))
            property_offset, actor_offset = slot * 0x3C, offset * 0x888
            actor_datum, property_salt = 0xDB450000 | offset, 0xD6B5 + slot
            put(PROPERTY_ROWS, property_offset, 'H', property_salt)
            word(PROPERTY_ROWS, property_offset + 4, actor_datum)
            word(PROPERTY_ROWS, property_offset + 8, 0xC6780000)
            word(PROPERTY_ROWS, property_offset + 0x14, NONE if query_tick is None else 0x9A0C0000)
            word(PROPERTY_ROWS, property_offset + 0x20, 0xAB680004 if offset and second_target is not None else 0xAB680001)
            put(PROPERTY_ROWS, property_offset + 0x24, 'h', kind)
            put(PROPERTY_ROWS, property_offset + 0x28, 'f', authored_distance)
            put(ACTOR_ROWS, actor_offset + 7, 'B', actor_body_flag)
            put(ACTOR_ROWS, actor_offset + 9, 'B', actor_active)
            word(ACTOR_ROWS, actor_offset + 0x18, unit_datums[offset])
            word(ACTOR_ROWS, actor_offset + 0x54, 0xE5930002 if weapon_block is not None else NONE)
            point(ACTOR_ROWS, actor_offset + 0x238, position)
            put(ACTOR_ROWS, actor_offset + 0x268, 'B', secondary_weapon)
            word(ACTOR_ROWS, actor_offset + 0x274, 0xCE720005 if secondary_weapon else NONE)
            word(ACTOR_ROWS, actor_offset + 0x338, ((property_salt << 16) | slot) if focus else (slot | 0xD7550000))
        word(GROUP_ROWS, 8, 0xAB680001)
        put(GROUP_ROWS, 0x25, 'B', group_flags[0])
        put(GROUP_ROWS, 0x23, 'B', group_flags[1])
        for index, body in enumerate((PLAYER_BODY, ACTOR_UNIT_BODY, WEAPON_BODY, ATTACHMENT_BODY, ACTOR_UNIT_BODY), 1):
            word(OBJECT_HEADERS, index * 12 + 8, body)
        word(PLAYER_BODY, 0x13C, player)
        word(PLAYER_BODY, 0x14, NONE if not attached else 0x92510004)
        point(PLAYER_BODY, 0x64, target)
        word(ATTACHMENT_BODY, 0x14, NONE)
        if second_target is not None:
            point(ATTACHMENT_BODY, 0x64, second_target)
        put(ATTACHMENT_BODY, 0x116, 'h', 0x150)
        put(ATTACHMENT_BODY, 0x150, 'f', attachment_scale)
        for offset, xyz in ((0x154, (1.0, 0.0, 0.0)), (0x160, (0.0, 1.0, 0.0)), (0x16C, (0.0, 0.0, 1.0)), (0x178, (1.0, 0.0, 0.0))):
            point(ATTACHMENT_BODY, offset, xyz)
        word(ACTOR_UNIT_BODY, 0, 0xDE450003)
        put(ACTOR_UNIT_BODY, 0x212, 'b', -1 if weapon_block is None else 0)
        word(ACTOR_UNIT_BODY, 0x218, 0xFE740003)
        word(WEAPON_BODY, 0, 0xD6F00001)
        word(UNIT_DEFINITION, 0xBC, unit_flags)
        word(TAG_ROWS, 0x28, CHARACTER)
        word(TAG_ROWS, 0x38, UNIT_DEFINITION)
        word(TAG_ROWS, 0x48, CHARACTER_PARENT)
        word(CHARACTER, 8, 0xBA990004 if character_inherited else NONE)
        word(CHARACTER_PARENT, 8, NONE)
        character_table = CHARACTER_PARENT if character_inherited else CHARACTER
        word(character_table, 0xCC, 1)
        word(character_table, 0xD0, WEAPON_BLOCK)
        word(WEAPON_BLOCK, 0, 4)
        word(WEAPON_BLOCK, 8, 0xD6F00001 if weapon_matches else 0xA1D50006)
        put(WEAPON_BLOCK, 0xC, 'f', weapon_block if weapon_block is not None else 0.0)
        word(QUERY_ROWS, 0x80, NONE if query_tick is None else query_tick)

        gp = [0x63210073 + number * 1109 + k * 2329 for k in range(8)]
        gp[4] = sp
        fp = [0x7f | ((0, 2, 3)[number % 3] << 8) | (number % 4 << 10),
            ((number % 8) << 11) | ((number * 0x100) & 0x4700) | (number * 3 % 64),
            0x1f80 | (number % 4 << 13) | (number * 7 % 64)]
        live = [struct.pack('<QH', 0x8000000000000000 + (k << 58), 0x3FFF + k).hex() for k in range(number % 4)]
        rows.append(dict(id=number, name=name, entry=entry, gameplay_entry=ACTOR, return_pc=STOP if entry == PARENT else ACTOR_RETURN,
            expected_actor=NONE if expected is None else 0xDB450000 | expected,
            expected_diagnostic=NONE if expected is None else unit_datums[expected],
            gp=gp, eflags=0x202, before_fp=fp, live_x87=live,
            banks=[dict(address=address, before=values.hex()) for address, values in sorted(blobs.items())]))

    for entry in (ACTOR, PARENT):
        for name, expected, values in (
            ('empty', None, dict(occupied=())), ('unoccupied', None, dict(occupied=(), high_water=33)),
            ('first_group_flag', None, dict(group_flags=(0, 1))), ('second_group_flag', None, dict(group_flags=(1, 0))),
            ('group_without_player', None, dict(player=NONE)), ('inhibited_actor', None, dict(actor_active=False)),
            ('source_unit_excludes_far_perception', None, dict(actor_body_flag=False, unit_flags=1 << 19, authored_distance=4.01)),
            ('unit_distance_includes_equality', 0, dict(actor_body_flag=False, unit_flags=1 << 19, authored_distance=4.0)),
            ('near_any_focus', 0, dict(focus=False)), ('near_from_z', 0, dict(target=(0.0, 0.0, -3.5))),
            ('near_mixed_components', None, dict(target=(3.0, 2.0, 2.0), focus=False)),
            ('distance_four_is_exclusive', None, dict(target=(4.0, 0.0, 0.0))),
            ('distance_four_focused_kind_one', 0, dict(target=(4.0, 0.0, 0.0), kind=1)),
            ('focused_kind_one_within_fifteen', 0, dict(target=(14.999, 0.0, 0.0), kind=1)),
            ('focused_kind_two_equal_fifteen', None, dict(target=(15.0, 0.0, 0.0), kind=2)),
            ('focused_salted_mismatch', None, dict(target=(5.0, 0.0, 0.0), kind=2, focus=False)),
            ('authored_weapon_range', 0, dict(target=(20.0, 0.0, 0.0), kind=2, weapon_block=20.0)),
            ('authored_range_equality', None, dict(target=(25.0, 0.0, 0.0), kind=1, weapon_block=20.0)),
            ('authored_range_below_default', 0, dict(target=(14.0, 0.0, 0.0), kind=1, weapon_block=6.0)),
            ('inherited_weapon_range', 0, dict(target=(18.0, 0.0, 0.0), kind=2, weapon_block=20.0, character_inherited=True)),
            ('weapon_definition_mismatch', None, dict(target=(18.0, 0.0, 0.0), kind=2, weapon_block=20.0, weapon_matches=False)),
            ('secondary_unit_weapon_range', 0, dict(target=(18.0, 0.0, 0.0), kind=2, weapon_block=20.0, secondary_weapon=True)),
            ('unordered_weapon_range', None, dict(target=(14.0, 0.0, 0.0), kind=2, weapon_block=float('nan'))),
            ('unordered_target_separation', None, dict(target=(float('nan'), 0.0, 0.0), kind=2)),
            ('early_tracking_without_focus', 0, dict(target=(8.0, 0.0, 0.0), query_tick=11, focus=False)),
            ('early_tracking_equal_age', None, dict(target=(8.0, 0.0, 0.0), query_tick=10, focus=False)),
            ('early_tracking_equal_range', None, dict(target=(12.0, 0.0, 0.0), query_tick=11, focus=False)),
            ('late_tracking_via_all_children', 0, dict(target=(8.0, 0.0, 0.0), kind=3, query_tick=0, weapon_block=20.0)),
            ('late_tracking_equal_age', None, dict(target=(8.0, 0.0, 0.0), kind=4, query_tick=-50)),
            ('late_tracking_missing_stamp_allowed', 0, dict(target=(8.0, 0.0, 0.0), kind=4, query_tick=-1)),
            ('late_tracking_equal_range', None, dict(target=(12.0, 0.0, 0.0), kind=3, query_tick=0)),
            ('late_tracking_none', None, dict(target=(6.0, 0.0, 0.0), kind=3)),
            ('early_signed_tick_wrap', 0, dict(target=(8.0, 0.0, 0.0), query_tick=0x7ffffff0, now=0x80000002, focus=False)),
            ('negative_rate', None, dict(target=(8.0, 0.0, 0.0), query_tick=11, focus=False, rate=-30)),
            ('bitmap_second_word', 0, dict(occupied=(33,))),
            ('first_admitted_not_nearest', 0, dict(occupied=(3, 33), target=(3.0, 0.0, 0.0), second_target=(0.5, 0.0, 0.0))),
            ('next_admitted_after_first_skips', 1, dict(occupied=(3, 33), target=(7.0, 0.0, 0.0), second_target=(0.5, 0.0, 0.0))),
            ('admitted_actor_without_unit', 0, dict(unit_available=False)),
            ('attached_target_transform', 0, dict(attached=True, target=(1.0, 0.0, 0.0))),
            ('scaled_attached_target_transform', 0, dict(attached=True, attachment_scale=2.0, target=(1.0, 0.0, 0.0))),
        ):
            append(f'{entry:x}_{name}', entry, expected, **values)
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    description, owners = metadata(image)
    constants = build_reference(image, description, scratch)
    original_cases = cases()
    rows = physical(scratch, original_cases, 'complete')
    prefix_inputs = [copy.deepcopy(row) for row in original_cases if row['entry'] == PARENT]
    for row in prefix_inputs:
        row['return_pc'] = NEXT
    prefixes = {row['id']: row for row in physical(scratch, prefix_inputs, 'timer-cleared')}
    assert all(row['completed'] for row in prefixes.values())
    visited = set()
    for row in rows:
        actual = row['boundary_gp'][0]
        if row['entry'] == ACTOR:
            assert row['completed'] and actual == row['expected_actor'], (row['name'], actual, row['expected_actor'])
        else:
            has_actor = row['expected_actor'] != NONE
            assert row['completed'] == has_actor, (row['name'], row['boundary'])
            assert not has_actor or (actual & 255) == 0
            stores = [event for event in row['writes'] if event['address'] == DIAGNOSTIC]
            assert [event['instruction'] for event in stores] == ([0x22CB93, 0x22CBD0] if has_actor else [0x22CB93])
            assert int.from_bytes(bytes.fromhex(stores[-1]['written']), 'little') == row['expected_diagnostic']
            assert has_actor or row['boundary']['instruction'] == AFTER_NO_ACTOR
            assert row['callee_entry']['stack_hex'][8:16] == '00000000'
        visited.update(row['executed_sites'])
    assert set(owners[ACTOR]).difference(visited) == {0x1D26EC, 0x1D26F1, 0x1D26F4, 0x1D26F6, 0x1D26FE, 0x1D2704, 0x1D270A}

    candidate = ROOT / 'src/campaign/ai/native_campaign_ai_save_actor_tu15.cpp'
    candidates = [candidate, *(candidate.with_name(name) for name in (
        'native_campaign_ai_save_timer_tu15.cpp', 'native_campaign_ai_save_actor_frame_tu15.cpp',
        'native_campaign_object_world_point_tu15.cpp', 'native_campaign_ai_perception_policy_tu15.cpp',
        'native_campaign_ai_perception_refs_tu15.cpp')),
        ROOT / 'src/gameplay/weapons/native_weapon_effect_dispatch_tu15.cpp']
    checker = ROOT / 'tests/native_campaign_ai_save_actor_tu15_tests.cpp'
    header = ROOT / 'include/halo2/native_campaign_ai_save_actor_tu15.hpp'
    proof_paths = [*candidates, checker, header, Path(__file__).resolve(), OBSERVER,
        ROOT / 'tools/validate_native_campaign_ai_save_timer_tu15.py',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'src/physics/runtime/native_tu15_raw_x87_scope.hpp',
        ROOT / 'src/physics/runtime/physics_contact_runtime_internal.hpp',
        ROOT / 'src/physics/runtime/physics_world_runtime_internal.hpp',
        ROOT / 'include/halo2/native_weapon_effect_dispatch_tu15.hpp',
        ROOT / 'src/gameplay/weapons/native_weapon_effect_origin_tu15_internal.hpp',
        ROOT / 'include/halo2/detail/native_tu15_arithmetic_environment.hpp',
        ROOT / 'include/halo2/detail/physics_scalar_memory.hpp']
    source_hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof_paths}
    fixture = scratch / 'inputs.json'
    fixture.write_text(json.dumps(dict(constants=constants.hex(), cases=rows,
        prefixes={str(key): value for key, value in prefixes.items()})))
    outputs = {}
    for label, options in (('optimized', ['-O2']), ('sanitizers', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer'])):
        executable = scratch / f'native-{label}'
        run(['c++', '-std=c++20', *options, '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-fno-fast-math',
            '-ffp-contract=off', '-frounding-math', '-I', ROOT / 'include', '-I', ROOT / 'src', checker, *candidates, '-o', executable])
        outputs[label] = run([executable, fixture])
        print(outputs[label], flush=True)
    assert source_hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof_paths}
    report = dict(passed=True, physical=True, pinned_image_sha256=NEW_PIN, owner_sha256=OWNER_PINS,
        cases=len(rows), actor_calls=sum(row['entry'] == ACTOR for row in rows),
        parent_veto_returns=sum(row['entry'] == PARENT and row['completed'] for row in rows),
        parent_no_actor_prefixes=sum(row['entry'] == PARENT and not row['completed'] for row in rows),
        original_timer_handoffs=len(prefixes),
        original_sites={hex(entry): [len(visited.intersection(sites)), len(sites)] for entry, sites in owners.items()},
        candidate_scope='typed and raw argument-zero actor selection and complete immediate caller stage',
        native_results=outputs, source_hashes=source_hashes,
        owned_scratch=str(scratch), retained_large_artifacts=[], full_safety_predicate=False, production_binding=False,
        arbitrary_fault_prefix_claim=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
