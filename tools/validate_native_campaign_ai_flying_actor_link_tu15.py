#!/usr/bin/env python3
"""Observe the unchanged 1FE350 flying link update and its native continuation."""

import argparse
import copy
import hashlib
import json
import os
from pathlib import Path
import struct

import validate_native_campaign_ai_flying_static_pose_tu15 as animation


UPDATE = 0x1FE350
ACTOR_LOOP = 0x1FBB80
FLYING_UPDATE = 0x2A57C0
ACTIVE_ARRIVAL = 0x201A20
WAYPOINT = 0x1FF2D1
POST_WAYPOINT = 0x1FF325
PRELUDE = 0x1FF36F
CONTINUATION = 0x1FF60A
TRANSITION = 0x200420
BUSY = 0x113190


def read_word(row, address, phase='before', width=4):
    for bank in row['banks']:
        offset = address - bank['address']
        if 0 <= offset and offset + width <= len(bank[phase]) // 2:
            return int.from_bytes(bytes.fromhex(bank[phase][offset*2:(offset+width)*2]), 'little')
    raise ValueError(f'Unmapped fixture word {address:#x}')


def inputs(image, retain_busy_stack=False):
    p = animation.special.publication
    seeds = (row for row in animation.inputs(image, True, False) if row['entry'] == 0x200D30 and row['action'] == 6)
    rows = []
    for seed in seeds:
        actor, body, graph = p.Scene.row(p.ACTOR), p.search.BODY, p.BASE + 0x5400
        for profile, fp in enumerate(p.FP_PROFILES):
            row = copy.deepcopy(seed)

            def put(address, fmt, *words):
                animation.special.flying.write(row, address, struct.pack('<' + fmt, *words))

            # The live waypoint selects the mode-6 branch. Two endpoints in
            # its registered link differ, and the actor has no link property.
            put(actor+0x54, 'I', 0xFFFFFFFF)
            put(actor+0x450, 'I', 0x06000086)
            put(actor+0x50C, 'B', 1)
            put(actor+0x504, 'H', 1)
            put(actor+0x539, 'bb', 1, 0)
            put(actor+0x53C, 'H', 6)
            put(actor+0x540, 'I', 0x0000FFFF)
            put(actor+0x544, 'H', 0)
            put(actor+0x548, '3fH', .25, .25, -1.5, 0xFFFF)
            put(actor+0x5D0, 'B', 0)
            put(actor+0x264, 'B', 1)
            put(actor+0x290, '3f', 1., 0., 0.)
            put(actor+0x5EC, '3f', 1., .25, -.5)
            put(actor+0x5AC, 'I', 0xFFFFFFFF)
            put(actor+0x634, 'I', 0)
            resource = read_word(row, read_word(row, 0x4ECC18)+0xC8)
            link = p.BASE + 0x5E80
            put(resource+0x3C, 'I', link)
            put(link, 'H', 0)
            put(link+0x10, 'HH', 0, 1)

            put(body+0x3DC, 'B', 0)
            put(body+0x346, 'h', 0)
            put(body+0x36, 'H', 5)
            animation.distinct_pose_inputs(row)
            put(graph+0xC0, 'I', 0x06000086)
            put(graph+0xD4, 'I', 0x11000555)
            put(graph+0x124, 'I', 2)
            put(graph+0x160, '4I', 0x05000049, 0x0001FFFF, 0x0800001E, 0x0000FFFF)

            row['banks'] = [bank for bank in row['banks'] if bank['address'] < p.reference.STACK]
            row.pop('chooser_words')
            identity = image.read(0x474D38, 4)
            timer = p.BASE + 0x5600
            frame = row['gp'][4] - 0x1C0
            row['banks'].extend(dict(address=address, before=raw.hex()) for address, raw in (
                (0x474D38, identity), (int.from_bytes(identity, 'little'), image.read(int.from_bytes(identity, 'little'), 32)),
                (0x449FD4, image.read(0x449FD4, 4)), (0x51DF54, struct.pack('<I', timer)),
                (0x52BE7C, bytes(4)),
                (frame-0x2C, bytes(0x20C)) if retain_busy_stack else (frame, bytes(0x1E0))))
            put(0x474D08, 'I', int.from_bytes(image.read(0x474D08, 4), 'little'))
            put(timer, 'HHII', 0, 30, 0, 40)
            row['banks'].sort(key=lambda bank: bank['address'])
            row['gp'][1] = p.UNIT
            row.update(id=len(rows), name=f'{seed["name"]}_actor_link_{profile}', entry=UPDATE,
                       matrix=p.ACTOR, source=actor+0x5EC,
                       stack_arguments=[actor+0x6D4, actor+0x5D6, actor+0x814, actor+0x5D3, actor+0x5D2],
                       before_fp=list(fp), stop_before_entries=[], terminal_stack_words=0, max_steps=32000,
                       observe_static_pose_top_reset=True, actor_frame=frame, motion_link=link)
            rows.append(row)
    return rows


def physical(scratch, image, continuation=CONTINUATION):
    p = animation.special.publication
    ref = p.reference
    code = ref._Code(image, '.text')
    for site, target in ((0x1FBE4E, UPDATE), (0x1FF320, 0x1FDB80), (0x1FDBA5, BUSY),
                         (0x1FF35A, BUSY), (0x113283, 0xC9590), (0xC9595, 0xC9550), (0x1FF37D, 0x202AB0),
                         (0x1FF3CA, 0x275E90), (0x1FF5EF, 0xE9600), (0x1FF615, 0x218B20),
                         (0x1FF686, 0x279FB0), (0x1FF6DE, TRANSITION)):
        assert code.at(site).operands[0].imm == target
    owners = (UPDATE, 0x1ECD00, 0x1FE1F0, 0x113190, 0xC9590, 0xC9550, 0x275C20, 0x275E90, 0x202AB0,
              0x1FC370, 0x1FDB80, TRANSITION, 0x200310)
    meta = animation.reference_metadata(image, owners, ((UPDATE, 7), (TRANSITION, 2), (0x275E90, 0), (0xE9600, 0), (BUSY, 1)))
    rows = inputs(image)
    if continuation in (UPDATE, WAYPOINT, POST_WAYPOINT):
        for row in rows:
            row['banks'].append(dict(address=0x473990, before=image.read(0x473990, 20).hex()))
            if continuation == UPDATE:
                for address in (0x46A0D0, 0x46A0EC, 0x46A16C, 0x46A510):
                    row['banks'].append(dict(address=address, before=image.read(address, 4).hex()))
            row['banks'].sort(key=lambda bank: bank['address'])
    if continuation == UPDATE:
        fst, = (site for site in meta['sites'] if site['instruction'] == 0x1FE435)
        operand, = fst['operands']
        operand.update(read=False, write=True)
    owned = ref.prepare(image, meta, scratch)
    if continuation == UPDATE:
        complete = ref.physical(owned, rows, 'actor-complete-entry')
        for row in complete:
            assert row['completed'] and row['stopped_at'] == ref.STOP, row['name']
            assert {0x1FE387, 0x1ECD32, 0x1FE435, 0x1FE45A, 0x1FE806, 0x1FE32E,
                    0x1FE967, 0x1FF2D1, 0x1FF320, 0x1FF35A, 0x1FF686, 0x1FFEF9} <= set(row['executed_sites'])
            assert [c['arguments'] for c in row['calls'] if c['entry'] == BUSY] == [[p.UNIT]] * 3
            assert 0x1FE435 in {store['instruction'] for store in row['writes']}
            assert [c['arguments'][1] for c in row['calls'] if c['entry'] == animation.ROOT_SAMPLE] == [0x0001FFFF, 0x0000FFFF]
        return complete, complete
    prefixes = [dict(row, stop_before_entries=[continuation], observe_static_pose_top_reset=False) for row in copy.deepcopy(rows)]
    prefixes = ref.physical(owned, prefixes, 'actor-prefix')
    complete = ref.physical(owned, rows, 'actor-complete')
    cases = []
    for prefix, whole in zip(prefixes, complete, strict=True):
        assert prefix['completed'] and prefix['stopped_at'] == continuation, prefix['name']
        assert whole['completed'] and whole['stopped_at'] == ref.STOP, whole['name']
        if continuation == PRELUDE:
            assert {0x1FF35A, 0x1FF35F, 0x1FF369} <= set(prefix['executed_sites']), prefix['name']
            assert prefix['boundary_gp'][0] & 0xFF == 0 and prefix['boundary_gp'][3] & 0xFF == 0, prefix['name']
        if continuation in (WAYPOINT, POST_WAYPOINT):
            original_sites = set(whole['executed_sites'])
            assert {0x1FF320, 0x1FDBA5, 0x1FDBC1, 0x1FDD10, 0x1FF35A, 0x113220, 0x113262,
                    0x113283, 0xC9595, 0xC958D, 0xC95DA, 0x113693, 0x1FF369} <= original_sites
            assert [c['arguments'] for c in whole['calls'] if c['entry'] == BUSY][-2:] == [[p.UNIT], [p.UNIT]]
        assert {0x1FF686, 0x1FF695, 0x1FF6A1, 0x1FF6DE, 0x1FF7D8, 0x1FFEE8, 0x1FFEF9, 0x27A0F4} <= set(whole['executed_sites']), whole['name']
        assert [call['arguments'][1] for call in whole['calls'] if call['entry'] == animation.ROOT_SAMPLE] == [0x0001FFFF, 0x0000FFFF]
        frame = prefix['actor_frame']
        assert prefix['boundary_gp'][4] == frame
        if continuation == PRELUDE:
            query, = (call for call in whole['calls'] if call['entry'] == 0x275E90)
            assert query['gp'][2:5] == [p.ACTOR, prefix['motion_link'], frame-4], whole['name']
            motion, = (call for call in whole['calls'] if call['entry'] == 0xE9600)
            assert motion['gp'][0] == frame+0x44 and motion['gp'][1] == p.UNIT, whole['name']
        call, = (call for call in whole['calls'] if call['entry'] == TRANSITION)
        assert call['gp'][1] == prefix['motion_link']+0xD and call['arguments'] == [frame+0x14, 0], whole['name']
        stage = copy.deepcopy(prefix)
        stage['banks'] = [dict(address=bank['address'], before=bank['after']) for bank in stage['banks']]
        entry_words = [read_word(stage, frame+i*4) for i in range(3)]
        stage.update(entry=continuation, return_pc=entry_words[0], matrix=entry_words[1], source=entry_words[2],
                     stack_arguments=[], gp=prefix['boundary_gp'], xmm=prefix['boundary_xmm'], eflags=prefix['boundary_eflags'],
                     before_fp=prefix['after_fp'], stop_before_entries=[], observe_static_pose_top_reset=True)
        cases.append(stage)
    observed = ref.physical(owned, cases, 'actor-native-continuation')
    for part, whole in zip(observed, complete, strict=True):
        assert part['completed'] and part['stopped_at'] == whole['stopped_at'], part['name']
        assert all(part[key] == whole[key] for key in ('boundary_gp', 'after_fp')), part['name']
        assert all(a['after'] == b['after'] for a, b in zip(part['banks'], whole['banks'], strict=True)), part['name']
        if continuation in (WAYPOINT, POST_WAYPOINT):
            calls = [call['arguments'] for call in part['calls'] if call['entry'] == BUSY]
            assert calls == [[p.UNIT]] * (2 if continuation == WAYPOINT else 1), part['name']
        frame = part['actor_frame']
        final = dict(banks=[dict(address=bank['address'], before=bank['after']) for bank in part['banks']])
        assert read_word(final, frame+0x1C) != read_word(final, frame+0x34), part['name']
    return observed, complete


def physical_animation_busy(scratch, image):
    p = animation.special.publication
    ref = p.reference
    owners = (UPDATE, 0x1FE1F0, 0x1FDB80, BUSY, 0xC9590, 0xC9550)
    meta = animation.reference_metadata(image, owners)
    owned = ref.prepare(image, meta, scratch)
    rows = inputs(image, retain_busy_stack=True)
    for row in rows:
        row['banks'].append(dict(address=0x473990, before=image.read(0x473990, 20).hex()))
        row['banks'].sort(key=lambda bank: bank['address'])
        row.update(stop_before_entries=[0x1FF35A], observe_static_pose_top_reset=False)
    prefixes = ref.physical(owned, rows, 'actor-busy-call')
    for row in prefixes:
        assert row['completed'] and row['stopped_at'] == 0x1FF35A, row['name']
        gp = row['boundary_gp'][:]
        gp[4] -= 4  # The real CALL pushes its return word.
        row['banks'] = [dict(address=bank['address'], before=bank['after']) for bank in row['banks']]
        assert read_word(row, gp[4]+4) == p.UNIT
        row.update(entry=BUSY, return_pc=ref.STOP, matrix=p.UNIT, source=read_word(row, gp[4]+8),
                   stack_arguments=[], gp=gp, xmm=row['boundary_xmm'], eflags=row['boundary_eflags'],
                   before_fp=row['after_fp'], stop_before_entries=[])
    observed = ref.physical(owned, prefixes, 'actor-animation-busy')
    for row in observed:
        assert row['completed'] and row['stopped_at'] == ref.STOP and row['boundary_gp'][0] & 0xFF == 0
        assert {0x113220, 0x113262, 0x113283, 0xC9595, 0xC958D, 0xC95DA, 0x113693} <= set(row['executed_sites'])
        assert {0x1131CC, 0x1131DB, 0x1131E0, 0x1131E5} <= {store['instruction'] for store in row['writes']}
    return observed


def install_flying_property(row, p, actor, body):
    tag, records = p.BASE+0x400000, p.BASE+0x400200
    row['banks'].append(dict(address=tag, before=bytes(0x400).hex()))

    def put(address, value):
        animation.special.flying.write(row, address, struct.pack('<I', value))

    put(actor+0x54, 0xABCD0002)
    put(read_word(row, 0x4F0414)+2*16+8, tag)
    put(tag+8, 0xFFFFFFFF)
    put(tag+0xE4, 1)
    put(tag+0xE8, records)
    put(records+4, read_word(row, body))


def physical_actor_loop(scratch, image, flying=False, direct_flying=False, properties=False,
                        bound_arrival=False, complete_arrival=False, idle_arrival=False, outside_tracking=False,
                        high_elapsed_alert=False, attached=False):
    p = animation.special.publication
    ref = p.reference
    code = ref._Code(image, '.text')
    for site, target in ((0x1EB86C, ACTOR_LOOP), (0x1FBE4E, UPDATE), (0x1FBDE7, FLYING_UPDATE),
                         (0x2A580F, 0x1ED700), (0x2A586E, 0x1FE1F0), (0x2A58CE, 0xBBE00),
                         (0x1FBC6F, 0x1EA1D0), (0x1FBC93, 0x1ED530)):
        assert code.at(site).operands[0].imm == target
    owners = (ACTOR_LOOP, 0x2A0290, 0x1EA1D0, 0x1ED530, 0x1ECD00, 0x1FB900, 0x1ED370, 0x27C710,
              0x144A60, 0x1201E0, UPDATE, 0x1FE1F0, BUSY, 0xC9590, 0xC9550,
              0x275BA0, 0x275CB0, 0x275C20, 0x275E90, 0x202AB0, 0x1FC370, 0x1FDB80, TRANSITION, 0x200310,
              FLYING_UPDATE, 0x1ED700, 0x2A56A0, ACTIVE_ARRIVAL, 0x2A4FF0, 0x1EBBD0, 0x1FB3C0,
              0x2B3E0, 0x29BFC0, 0x11F7E0, 0x32CCD8, 0x202130, 0x2007D0, 0x11FB40, 0x1FC100, 0x200920,
              0x1B0E10)
    meta = animation.reference_metadata(image, owners,
        ((UPDATE, 7), (FLYING_UPDATE, 9), (0x1FB3C0, 0), (0x1ED530, 1), (0x1ED700, 1), (0x1FE1F0, 0), (0xBBE00, 0)))
    for fst in (site for site in meta['sites'] if site['instruction'] in (0x1FE435, 0x2A590C, 0x1FC031)):
        operand, = fst['operands']
        operand.update(read=False, write=True)
    rows = inputs(image)
    actor, body = p.Scene.row(p.ACTOR), p.search.BODY
    for row in rows:
        def put(address, value, width):
            animation.special.flying.write(row, address, int.to_bytes(value, width, 'little'))

        for offset, value, width in (
                (0x270, 0, 2), (0x229, int(flying), 1), (0x26C, 0xFFFFFFFF, 4), (0x605, 0, 1), (0x456, 0, 1),
                (0x61E, 0, 2), (0x480, 0, 1), (0x41C, 2, 2), (0x420, 0, 2), (0x268, 0, 1), (0x5E8, 0, 2),
                (0x6C0, 8, 1), (0x449, 5, 1), (7, 0, 1), (0x30, 0xFFFFFFFF, 4)):
            put(actor+offset, value, width)
        put(body+0xAA, 0, 1)
        if flying:
            put(actor+0x5D2, 0, 1)
            row['observe_static_pose_top_reset'] = False
        if complete_arrival or idle_arrival:
            install_flying_property(row, p, actor, body)
            put(body+0x212, 0xFF, 1)
            put(actor+0x5D0, int(complete_arrival), 1)
            put(actor+0x538, 0, 1)
            animation.special.flying.write(row, actor+0x290, struct.pack('<3f', 0., 0., 1.))
        row['gp'][0] = p.ACTOR
        row['gp'][4] += 0x48
        row['banks'] = [bank for bank in row['banks'] if bank['address'] < ref.STACK]
        frame = row['actor_frame']
        row['banks'].append(dict(address=frame, before=bytes(row['gp'][4]+0x10-frame).hex()))
        for address, width in ((0x46A0D0, 4), (0x46A0EC, 4), (0x46A16C, 4), (0x46A510, 4), (0x473990, 20)):
            row['banks'].append(dict(address=address, before=image.read(address, width).hex()))
        if bound_arrival or complete_arrival:
            row['banks'].append(dict(address=0x46A0E8, before=image.read(0x46A0E8, 4).hex()))
        row['banks'].sort(key=lambda bank: bank['address'])
        row.update(entry=ACTOR_LOOP, return_pc=ref.STOP, matrix=0, source=0, stack_arguments=[],
                   name=row['name']+'_caller')
    if flying:
        for row in copy.deepcopy(rows):
            animation.special.flying.write(row, actor+0x5EC, bytes(12))
            if complete_arrival or idle_arrival:
                animation.special.flying.write(row, actor+0x298, struct.pack('<f', -1.))
            row.update(name=row['name']+'_zero_direction', zero_direction=True)
            rows.append(row)
        if idle_arrival:
            for row in copy.deepcopy(rows):
                animation.special.flying.write(row, actor+0x5D0, b'\x01')
                animation.special.flying.write(row, actor+0x5D2, b'\x01')
                animation.special.flying.write(row, actor+0x4AC, struct.pack('<H', 6))
                row.update(name=row['name']+'_pending', pending_flying=True)
                rows.append(row)
        for index, row in enumerate(rows):
            row.update(id=index, name=row['name']+'_flying_flag', flying_flag=True)
    if outside_tracking:
        assert flying and not (direct_flying or properties or complete_arrival or idle_arrival)
        rows = active_tracking_inputs(rows, image, p, actor, body)
        if high_elapsed_alert:
            rows = high_elapsed_alert_inputs(rows, actor)
    if attached:
        assert outside_tracking or complete_arrival or idle_arrival
        if outside_tracking:
            rows = [row for row in rows if row['active_tracking'] in ('time_elapsed', 'retain_anchor')]
        rows = attached_flying_inputs(rows, p, body)
    owned = ref.prepare(image, meta, scratch)
    if direct_flying:
        prefixes = ref.physical(owned, [dict(row, stop_before_entries=[FLYING_UPDATE]) for row in rows], 'flying-unit-call')
        for row in prefixes:
            assert row['completed'] and row['stopped_at'] == FLYING_UPDATE
            sp = row['boundary_gp'][4]
            row['banks'] = [dict(address=bank['address'], before=bank['after']) for bank in row['banks']]
            assert read_word(row, sp) == 0x1FBDEC
            assert [read_word(row, sp+i*4) for i in range(1, 10)] == [
                p.ACTOR, p.UNIT, actor+0x5EC, actor+0x6D4, actor+0x5D6, actor+0x814, actor+0x5D3, actor+0x5D2, 0]
            row.update(entry=FLYING_UPDATE, return_pc=ref.STOP, matrix=p.ACTOR, source=p.UNIT,
                       stack_arguments=[read_word(row, sp+i*4) for i in range(3, 10)],
                       gp=row['boundary_gp'], xmm=row['boundary_xmm'], eflags=row['boundary_eflags'],
                       before_fp=row['after_fp'], stop_before_entries=[])
        rows = prefixes
    if properties:
        assert direct_flying
        populated = []
        for seed in rows:
            modes = [(0, 0, False), (1, 0, False), (1, 1, False)]
            if bound_arrival and not seed.get('zero_direction'):
                modes.append((1, 0, True))
            for active, pending, outside in modes:
                row = copy.deepcopy(seed)
                install_flying_property(row, p, actor, body)
                animation.special.flying.write(row, actor+0x5D0, bytes([active]))
                animation.special.flying.write(row, actor+0x5D2, bytes([pending]))
                if outside:
                    animation.special.flying.write(row, actor+0x4CC, struct.pack('<f', .125))
                    animation.special.flying.write(row, actor+0x278, b'\x00')
                    animation.special.flying.write(row, actor+0x229, b'\x00')
                row['banks'].sort(key=lambda bank: bank['address'])
                owner = 0x275E90 if outside else ACTIVE_ARRIVAL if active and not pending and not bound_arrival else 0x2A56A0
                site, words = {0x275E90: (0x2A5A02, 1), ACTIVE_ARRIVAL: (0x2A59CA, 6), 0x2A56A0: (0x2A64E3, 4)}[owner]
                row.update(id=len(populated), name=f'{row["name"]}_property_{active}_{pending}_{outside}',
                           stop_before_entries=[owner], terminal_stack_words=words,
                           property_owner=owner, property_call=site)
                populated.append(row)
        rows = populated
    observed = ref.physical(owned, rows, 'flying-unit' if flying else 'ordinary-biped-actor-loop')
    for row in observed:
        assert row['completed'] and row['stopped_at'] == row.get('property_owner', ref.STOP), row['name']
        sites = set(row['executed_sites'])
        if attached:
            assert {0x2A58CE, 0xBBE35, 0xBBEBC, 0xBBEE8, 0xBBF15} <= sites, row['name']
            assert (0xBBE77 in sites) == row['scaled_parent_point'], row['name']
            assert (0x1FC162 in sites) == outside_tracking and 0x1FC146 not in sites, row['name']
        if outside_tracking:
            assert {0x1FBDE7, 0x2A5A02, 0x2A6058, 0x2A6076, 0x2A634D, 0x2A6568, 0x1FBDEC,
                    0x1FBF12, 0x1FBFA2, 0x1FC061, 0x1FC0A6, 0x1FC0E7} <= sites, row['name']
            assert not ({0x1FBED6, 0x1FBFF7} & sites), row['name']
            if high_elapsed_alert:
                assert {0x1FC027, 0x1FC031, 0x1FC049, 0x1B0E10, 0x1B0EB9, 0x1FC04E} <= sites, row['name']
                stores = [write for write in row['writes'] if 0x1B0E8D <= write['instruction'] <= 0x1B0EAF]
                slot = row['alert_slot']
                if slot is None:
                    assert not stores, row['name']
                else:
                    alert = actor+0x1C4+slot*12
                    assert [write['address']-alert for write in stores] == [0, 8, 4, 10, 6, 2], row['name']
                    assert [read_word(row, alert+offset, 'after', width=2) for offset in range(0, 12, 2)] == [
                        0x81, 3, 1, 0x2F, row['alert_ticks'], 3], row['name']
                assert read_word(row, actor+0x5E8, 'after', width=2) == 0, row['name']
            else:
                assert 0x1FC049 not in sites, row['name']
            variant = row['active_tracking']
            assert (0x1FBF87 in sites) == (variant == 'replace_anchor'), row['name']
            assert (0x1FBF6C in sites) == (variant != 'replace_anchor'), row['name']
            assert (0x1FBFC4 in sites) == (variant in ('time_elapsed', 'counter_wrap')), row['name']
            assert (0x1FBFDE in sites) == (variant == 'counter_wrap'), row['name']
            assert (0x275F46 in sites) == row['cached_position'], row['name']
            if attached:
                assert {0x1FC1B9, 0x1FC1DD, 0x1FC206, 0x1FC21D} <= sites, row['name']
            if not row['cached_position']:
                marker = row['aim_marker_record']
                writes = [store for store in row['writes'] if 0xBAE52 <= store['instruction'] <= 0xBAEB2]
                assert len(writes) == 28 and all(marker <= store['address'] < marker+0x70 for store in writes)
                row['aim_marker_private_writes'] = len(writes)
                row['writes'] = [store for store in row['writes'] if store not in writes]
            if row['horizontal_facing']:
                frame = row['facing_angle_stack']
                writes = [store for store in row['writes'] if 0x11F7E0 <= store['instruction'] <= 0x11F903
                          or 0x32CCD8 <= store['instruction'] <= 0x32CDA2 or store['instruction'] == 0x3320A6]
                assert all(frame-0x34 <= store['address'] < frame-4 for store in writes)
                row['private_angle_writes'] = len(writes)
                row['writes'] = [store for store in row['writes'] if store not in writes]
            continue
        if complete_arrival:
            assert {0x1FBDE7, 0x2A59CA, 0x201B2E, 0x201B47, 0x201C85, 0x2A59F5, 0x2A57AB,
                    0x2A5167, 0x2A5662, 0x2A5697, 0x2A6568, 0x1FBED6, 0x1FB432, 0x1FC0E7} <= sites, row['name']
            continue
        if idle_arrival:
            assert {0x1FBDE7, 0x2A64D2, 0x2A64E3, 0x2A57AB, 0x2A5662, 0x2A5697, 0x2A6568, 0x1FC0E7} <= sites
            assert 0x2A59CA not in sites
            assert (0x2A6507 in sites) == (0x1FBED6 in sites) == row.get('pending_flying', False), row['name']
            if attached:
                assert read_word(row, actor+0x4AC, width=2) == 6, row['name']
            continue
        if properties:
            assert {0x2A580F, 0x1ED759, 0x1ED777, 0x2A586E, 0x2A58CE, 0x2A590C, 0x2A597A,
                    row['property_call']} <= sites and 0x2A596E not in sites, row['name']
            assert row['boundary_gp'][5] == actor
            assert [call['arguments'] for call in row['calls'] if call['entry'] == 0x1ED700] == [[read_word(row, body)]]
            continue
        if flying:
            assert {0x2A580F, 0x1ED700, 0x2A586E, 0x1FE32E, 0x2A58CE, 0xBBE34, 0x2A590C, 0x2A596E, 0x2A6568} <= sites
            assert (0x2A5960 in sites) == row.get('zero_direction', False)
            assert 0x2A597A not in sites and 0x2A6507 not in sites
            if not direct_flying:
                assert {0x1FBC6F, 0x1FBC93, 0x1FBDE7, 0x1FBDEC, 0x1FC0DB, 0x1FC0E7} <= sites
                call, = [call for call in row['calls'] if call['entry'] == FLYING_UPDATE]
                assert call['arguments'] == [p.ACTOR, p.UNIT] + [actor+offset for offset in (
                    0x5EC, 0x6D4, 0x5D6, 0x814, 0x5D3, 0x5D2)] + [0]
                assert call['gp'][4] == row['gp'][4]-0x50
            continue
        assert {0x1FBC6F, 0x1FBC93, 0x1ED553, 0x1FBE4E, 0x1FE435, 0x1FF686, 0x1FFEF9,
                0x1FBE53, 0x1FC0DB, 0x1FC0E7} <= sites and 0x1FBED6 not in sites, row['name']
        call, = [call for call in row['calls'] if call['entry'] == UPDATE]
        assert call['arguments'] == [p.ACTOR] + [actor+offset for offset in (0x5EC, 0x6D4, 0x5D6, 0x814, 0x5D3, 0x5D2)]
        assert call['gp'][4] == row['gp'][4]-0x48
        assert [call['arguments'][1] for call in row['calls'] if call['entry'] == animation.ROOT_SAMPLE] == [0x0001FFFF, 0x0000FFFF]
    return observed


def active_tracking_inputs(seeds, image, p, actor, body):
    rows = []
    for seed in seeds:
        for index, variant in enumerate(('replace_anchor', 'retain_anchor', 'time_elapsed', 'counter_wrap')):
            row = copy.deepcopy(seed)
            install_flying_property(row, p, actor, body)
            upright = row.get('zero_direction', False)
            cached = ((seed['id']+index)&1) == 0

            def put(address, fmt, *values):
                animation.special.flying.write(row, address, struct.pack('<'+fmt, *values))

            put(actor+0x5D0, 'B', 1)
            put(actor+0x538, 'B', 0)
            put(actor+0x44A, 'B', 6)
            put(actor+0x278, 'B', int(cached))
            put(actor+0x654, 'B', int(upright))
            put(actor+0x4CC, 'f', .125)
            put(actor+0x4B4, 'f', .625)
            put(body+0x212, 'B', 0xff)
            put(body+0x3C, 'f', .375)
            property_row = p.BASE+0x400200
            put(property_row+0x14, 'f', .75 if upright else 0.)
            put(property_row+0x1C, 'f', .625)
            put(property_row+0x50, 'f', .375)
            if upright:
                put(actor+0x5EC, '3f', .25, .875, -.375)
                put(actor+0x290, '3f', 0., 0., 1.)
            anchor = [read_word(row, actor+off) for off in (0x238, 0x23c, 0x240)]
            put(actor+0x5DC, '3I', *(anchor if variant != 'replace_anchor' else [0x42C80000, 0, 0]))
            elapsed = variant in ('time_elapsed', 'counter_wrap')
            put(actor+0x5DA, 'H', 5 if elapsed else 2)
            put(actor+0x5B4, 'H', 32 if variant == 'counter_wrap' else 1)
            put(read_word(row, 0x51DF54)+4, 'f', .5 if elapsed else .125)
            constants = [(address, 4) for address in (0x46A0CC, 0x46A0DC, 0x46A0E8, 0x46A11C, 0x46A164,
                0x46AB28, 0x41C4CC, 0x44923C, 0x48D4F4, 0x556554, 0x45695C)] + [(0x46A2A0, 8), (0x46AAB8, 8)]
            for cell in (0x474D08, 0x474D10, 0x474D1C):
                constants.extend(((cell, 4), (struct.unpack('<I', image.read(cell, 4))[0], 12)))
            for address, width in constants:
                if not any(bank['address'] <= address and address+width <= bank['address']+len(bank['before'])//2
                           for bank in row['banks']):
                    row['banks'].append(dict(address=address, before=image.read(address, width).hex()))
            unit_entry = row['gp'][4]-0x50
            if not upright:
                row['facing_angle_stack'] = unit_entry-0x10C
            if not cached:
                marker = unit_entry-0x118
                stack = next(bank for bank in row['banks'] if bank['address'] == row['actor_frame'])
                stack['before'] = stack['before'][(marker-stack['address'])*2:]
                stack['address'] = marker
                row['aim_marker_record'] = marker
            row['banks'].sort(key=lambda bank: bank['address'])
            row.update(id=len(rows), name=f'{row["name"]}_active_tracking_{variant}', active_tracking=variant,
                       cached_position=cached, horizontal_facing=not upright)
            rows.append(row)
    return rows


def high_elapsed_alert_inputs(rows, actor):
    shapes = (
        ('first_vacancy', (None, 0, 1), 0),
        ('second_vacancy', (1, None, 4), 1),
        ('third_vacancy', (5, 0, None), 2),
        ('lowest_priority', (2, 1, 4), 1),
        ('equal_lowest_priority', (2, 1, 1), 1),
        ('equal_limit', (3, 3, 3), None),
        ('above_limit', (7, 4, 6), None),
    )
    for row in rows:
        index = row['id']
        name, priorities, slot = shapes[(index//4+index%4)%len(shapes)]
        ticks = (30, 60, 120)[index%3]
        put = animation.special.flying.write
        put(row, actor+0x5E8, struct.pack('<H', 6+index%4))
        put(row, read_word(row, 0x51DF54)+2, struct.pack('<h', ticks))
        for i, priority in enumerate(priorities):
            record = (-1 if priority is None else 0x22+i, i+3, i+4, i+5, i+6, priority or 0)
            put(row, actor+0x1C4+i*12, struct.pack('<6h', *record))
        row.update(name=f'{row["name"]}_{name}', alert_slot=slot, alert_ticks=ticks, alert_shape=name)
    return rows


def attached_flying_inputs(rows, p, body):
    result = []
    parent_body, parent = p.BASE+0x400800, 0x43210001
    for seed in rows:
        for alternative in (False, True):
            row = copy.deepcopy(seed)
            row['banks'].append(dict(address=parent_body, before=bytes(0x500).hex()))

            def put(address, fmt, *words):
                animation.special.flying.write(row, address, struct.pack('<'+fmt, *words))

            headers = read_word(row, read_word(row, 0x4ECBD0)+0x44)
            put(headers+0xC, 'H', parent >> 16)
            put(headers+0x14, 'I', parent_body)
            node = 2 if alternative else 1
            put(body+0x14, 'Ib', parent, node)
            put(body+0x64, '3f', .375, .625, 1.125)
            put(parent_body+0x116, 'h', 0x400)
            scaled = row.get('horizontal_facing', False) == alternative
            orientation = (0., 0., 1., 1., 0., 0., 0., 1., 0.) if alternative else (0., 1., 0., -1., 0., 0., 0., 0., 1.)
            put(parent_body+0x400+node*0x34, '13f', 1.75 if scaled else 1., *orientation, .125, -.25, .375)
            if alternative:
                put(body+0x70, '3f', .36, -.48, .8)
            row['banks'].sort(key=lambda bank: bank['address'])
            row.update(id=len(result), name=f'{row["name"]}_attached_node_{node}',
                       attachment_node=node, scaled_parent_point=scaled)
            result.append(row)
    return result


def physical_outside_preparation(scratch, image, steering=True, horizontal=True, scaling=False, projection=False,
                                 complete_motion=False):
    p = animation.special.publication
    ref = p.reference
    prefix = scratch/'outside-caller'
    prefix.mkdir()
    cases = physical_actor_loop(prefix, image, True, True, True)
    owners = (FLYING_UPDATE, 0x1ED700, 0x1FE1F0, 0xBBE00, ACTIVE_ARRIVAL, 0x1EBBD0, 0x30BD0, 0x275E90,
              0x2B3E0, 0x29BFC0, 0x2A56A0, 0x2A4FF0, 0x11F7E0, 0x32CCD8, 0x202130, 0x2007D0, 0x11FB40, 0x1FC100)
    meta = animation.reference_metadata(image, owners,
        ((0x275E90, 0), (0x2B3E0, 0), (0x29BFC0, 7), (0x2A56A0, 3), (0x11F7E0, 0), (0x32CCD8, 0),
         (0x202130, 7), (0x2007D0, 3), (0x11FB40, 1), (0x30BD0, 0), (0x1FC100, 3)))
    owned = ref.prepare(image, meta, scratch)
    actor, body = p.Scene.row(p.ACTOR), p.search.BODY
    rows = []
    for seed in (case for case in cases if case['stopped_at'] == ACTIVE_ARRIVAL):
        authored_limit = seed.get('zero_direction', False)
        forms = [(True, False, 0, 'ordinary'), (False, False, 0, 'ordinary')]
        if steering and authored_limit:
            forms.extend(((True, True, 0, 'ordinary'), (False, True, 0, 'ordinary')))
            if projection and seed['before_fp'][0] == 0x27f:
                forms.extend((cached, False, 0, 'inverted_pole') for cached in (True, False))
        if steering and horizontal and not authored_limit and seed['before_fp'][0] == 0x27f:
            forms.extend((cached, False, turn, 'ordinary') for cached in (True, False) for turn in (-1, 1))
            if scaling:
                forms.extend((cached, False, 0, variant) for cached in (True, False)
                             for variant in ('interpolated', 'zero_look', 'direct_displacement'))
            if complete_motion:
                forms.extend((cached, False, 0, 'clamped_history') for cached in (True, False))
        for cached, vertical_cap, turn, scale_variant in forms:
            row = copy.deepcopy(seed)
            target = 0x2A5AC6 if authored_limit else 0x2A5B0A
            row['banks'].extend(dict(address=address, before=image.read(address, width).hex()) for address, width in (
                (0x46A0E8, 4), (0x46A2A0, 8)))

            def put(address, data):
                animation.special.flying.write(row, address, data)

            put(actor+0x278, bytes([int(cached)]))
            put(actor+0x4CC, struct.pack('<f', .125))
            put(actor+0x654, bytes([int(authored_limit)]))
            put(body+0x3C, struct.pack('<f', .375))
            record = p.BASE+0x400200
            put(record+0x14, struct.pack('<f', 2. if vertical_cap else .75 if authored_limit else 0.))
            put(record+0x1C, struct.pack('<f', .625))
            if authored_limit:
                put(actor+0x5EC, struct.pack('<3f', .25, .875, -.375))
                put(actor+0x290, struct.pack('<3f', 0., 0., -1. if scale_variant == 'inverted_pole' else 1.))
            if turn:
                # The final waypoint still takes its outside-radius route.
                # Its requested aim and current heading now produce both turns.
                put(actor+0x4D4, b'\x00')
                put(actor+0x4D8, struct.pack('<3f', .875, turn*.25, .0625))
                put(actor+0x290, struct.pack('<3f', .9375, -turn*.0625, -turn*.34375))
            if steering:
                row['banks'].extend(dict(address=address, before=image.read(address, width).hex()) for address, width in (
                    (0x45695C, 4), (0x46AAB8, 8)))
            horizontal_return = steering and horizontal and not authored_limit
            if scaling:
                put(record+0x50, struct.pack('<f', .375))
                put(actor+0x4B4, struct.pack('<f', .625))
                if scale_variant == 'interpolated':
                    ox, oy = struct.unpack('<2f', struct.pack('<2I', read_word(row, body+0x64), read_word(row, body+0x68)))
                    put(actor+0x510, struct.pack('<2f', ox+.125, oy))
                    put(actor+0x4B0, struct.pack('<f', .25))
                if scale_variant == 'zero_look':
                    put(actor+0x4B0, bytes(4))
                if scale_variant == 'direct_displacement':
                    put(actor+0x4AE, b'\x00')
                if scale_variant == 'clamped_history':
                    put(actor+0x66C, struct.pack('<3f', 2., -2., .5))
                    put(record+0x64, struct.pack('<f', .625))
                if not horizontal_return:
                    row['banks'].append(dict(address=0x46A11C, before=image.read(0x46A11C, 4).hex()))
            if horizontal_return:
                up = struct.unpack('<I', image.read(0x474D10, 4))[0]
                for address, width in ((0x46A0CC, 4), (0x46A0DC, 4), (0x46A11C, 4), (0x46A164, 4), (0x41C4CC, 4),
                                       (0x44923C, 4), (0x48D4F4, 4), (0x556554, 4), (0x474D10, 4), (up, 12)):
                    for bank in row['banks']:
                        if bank['address'] <= address and address+width <= bank['address']+len(bank['before'])//2:
                            break
                    else:
                        row['banks'].append(dict(address=address, before=image.read(address, width).hex()))
                row['facing_angle_stack'] = row['gp'][4]-0x10C
            if projection:
                for cell in (0x474D08, 0x474D10, 0x474D1C):
                    axis = struct.unpack('<I', image.read(cell, 4))[0]
                    for address, width in ((cell, 4), (axis, 12)):
                        if not any(bank['address'] <= address and address+width <= bank['address']+len(bank['before'])//2
                                   for bank in row['banks']):
                            row['banks'].append(dict(address=address, before=image.read(address, width).hex()))
                if complete_motion and not horizontal_return:
                    row['banks'].append(dict(address=0x46A0DC, before=image.read(0x46A0DC, 4).hex()))
            if not cached:
                # Retain the full marker record and enclosing frame. BAD60's
                # stack below its returned record is private to that call.
                marker = row['gp'][4]-0x118
                stack = next(bank for bank in row['banks'] if bank['address'] == row['actor_frame'])
                stack['before'] = stack['before'][(marker-stack['address'])*2:]
                stack['address'] = marker
                row['aim_marker_record'] = marker
            row['banks'].sort(key=lambda bank: bank['address'])
            row.update(id=len(rows), name=f'{row["name"]}_outside_cached_{cached}', stop_before_entries=[target],
                       terminal_stack_words=1, continuation_site=target, cached_position=cached)
            row.pop('property_owner')
            row.pop('property_call')
            if steering:
                row.pop('continuation_site')
                owner, site, words = (0x202130, 0x2A6058, 8) if authored_limit or horizontal_return else (0x2A56A0, 0x2A5FA9, 4)
                if scaling:
                    owner, site, words = 0x2007D0, 0x2A6076, 4
                if projection:
                    owner, site, words = 0x1FC100, 0x2A634D, 4
                if vertical_cap:
                    row['name'] += '_vertical_facing'
                if turn:
                    row['name'] += f'_horizontal_turn_{turn}'
                if scale_variant != 'ordinary':
                    row['name'] += f'_scale_{scale_variant}'
                row.update(stop_before_entries=[owner], terminal_stack_words=words, property_owner=owner,
                           property_call=site, steering_decision=target, vertical_facing=authored_limit,
                           vertical_cap=vertical_cap, horizontal_facing=horizontal_return, horizontal_turn=turn,
                           scaling=scaling, scale_variant=scale_variant)
                if complete_motion:
                    row.update(stop_before_entries=[], terminal_stack_words=0)
                    row.pop('property_owner')
                    row.pop('property_call')
            rows.append(row)
    observed = ref.physical(owned, rows, 'outside-steering')
    for row in observed:
        assert row['completed'] and row['stopped_at'] == (ref.STOP if complete_motion else
            row.get('property_owner', row.get('continuation_site'))), row['name']
        sites = set(row['executed_sites'])
        assert {0x2A5A02, 0x275EAF, 0x2A5A4C, 0x2A5A68, 0x2B3F6, 0x2A5A8A, 0x2A5AB0, 0x2A5AC4} <= sites
        assert (0x275F46 in sites) == row['cached_position']
        assert (0x275F09 in sites) == (not row['cached_position'])
        if not row['cached_position']:
            assert {0x275EC7, 0x275ECF, 0x275ED2, 0x275EE3, 0x275EEA, 0x275EF3, 0x275F10} <= sites
            marker = row['aim_marker_record']
            # The typed marker API publishes its private record as bytes.
            # Keep the consuming 1D2CF0 stores in the ordered comparison.
            marker_stores = [store for store in row['writes'] if 0xBAE52 <= store['instruction'] <= 0xBAEB2]
            assert all(marker <= store['address'] < marker+0x70 for store in marker_stores)
            assert len(marker_stores) == 28, row['name']
            row['aim_marker_private_writes'] = len(marker_stores)
            row['writes'] = [store for store in row['writes'] if store not in marker_stores]
        assert [call['entry'] for call in row['calls'] if call['entry'] in (0x275E90, 0x2B3E0)] == (
            [0x275E90, 0x2B3E0, 0x2B3E0] + ([0x2B3E0] if row.get('vertical_facing') or row.get('horizontal_facing') else []))
        if steering:
            frame = row['gp'][4]-0x98
            controller, = (call for call in row['calls'] if call['entry'] == 0x29BFC0)
            assert controller['arguments'] == [p.ACTOR, p.UNIT, frame+0x14, frame+0x68, frame+0x54, frame+0x38, 0]
            assert {row['steering_decision'], 0x2A5E65, 0x29BFF3, 0x29CAF9, 0x29CB03, 0x2A5E6A, 0x2A5F89} <= sites
            assert 0x29C055 not in sites
            if row['vertical_facing'] or row['horizontal_facing']:
                facing, = (call for call in row['calls'] if call['entry'] == 0x2A56A0)
                assert facing['arguments'] == [p.UNIT, actor+0x290, frame+0x14]
                assert (0x2A5E3A in sites) == row['vertical_cap']
                assert {0x2A57AB, 0x2A5697, 0x2A57B6, 0x2A5FAE, 0x2A601C} <= sites
                spill = [store['written'] for store in row['writes'] if store['instruction'] == 0x2B3F6][-1]
                flags = (int.from_bytes(bytes.fromhex(spill), 'little') & 0xFFFFFF00) | 1
                arguments = [frame+0x80, frame+0x74, frame+0x60, frame+0x58, 0,
                             read_word(row, frame+0x40, 'after'), flags]
                if not scaling:
                    assert row['terminal_stack'] == struct.pack('<8I', 0x2A605D, *arguments).hex(), row['name']
                else:
                    scale, = (call for call in row['calls'] if call['entry'] == 0x202130)
                    assert scale['arguments'] == arguments, row['name']
                    assert {0x2A6058, 0x202169, 0x202290, 0x202659, 0x2A605D, 0x2A6070} <= sites, row['name']
                    assert (0x20247E in sites) == (row['scale_variant'] == 'interpolated'), row['name']
                    assert (0x20242D not in sites) == (row['scale_variant'] in ('zero_look', 'direct_displacement')), row['name']
                    assert (0x202407 in sites) == (row['scale_variant'] == 'direct_displacement'), row['name']
                    speed = read_word(row, frame+0x10, 'after')
                    assert 0 < speed < 0x3F800000, row['name']
                    if not projection:
                        assert row['boundary_xmm'][0][0] == speed, row['name']
                        assert row['terminal_stack'] == struct.pack('<4I', 0x2A607B, frame+0x48, actor+0x290, frame+0x24).hex()
                    else:
                        transform, = (call for call in row['calls'] if call['entry'] == 0x2007D0)
                        assert transform['arguments'] == [frame+0x48, actor+0x290, frame+0x24]
                        assert {0x2007FA, 0x11FB5C, 0x11FBDA, 0x11FD55, 0x20088C, 0x200898, 0x2A607B, 0x2A631C, 0x2A6347} <= sites
                        assert (0x11FC79 in sites) == row['vertical_facing']
                        assert (0x11FC30 in sites) == (row['scale_variant'] == 'inverted_pole')
                        if not complete_motion:
                            assert row['terminal_stack'] == struct.pack('<4I', 0x2A6352, p.UNIT, frame+0x14, frame+0x24).hex()
                        else:
                            publication, = (call for call in row['calls'] if call['entry'] == 0x1FC100)
                            assert publication['arguments'] == [p.UNIT, frame+0x14, frame+0x24]
                            assert {0x2A634D, 0x1FC122, 0x1FC151, 0x1FC21D, 0x1FC35F, 0x2A6352, 0x2A64BC, 0x2A6568} <= sites
                            assert not ({0x1FC162, 0x2A6435, 0x2A64E3} & sites)
                            if row['scale_variant'] == 'clamped_history':
                                assert {0x2A63DB, 0x2A63E6} <= sites
                            assert [read_word(row, actor+offset, 'after') for offset in (0x814, 0x818, 0x81C)] == [
                                read_word(row, frame+offset, 'after') for offset in (0x24, 0x28, 0x2C)]
                if row['horizontal_facing']:
                    assert {0x2A5216, 0x2A5276, 0x2A529E, 0x2A5602, 0x2A5656} <= sites, row['name']
                    assert [call['entry'] for call in row['calls'] if call['entry'] in (0x11F7E0, 0x32CCD8)] == [
                        0x32CCD8, 0x11F7E0, 0x32CCD8, 0x11F7E0, 0x32CCD8]
                    if row['horizontal_turn']:
                        angles = [struct.unpack('<f', bytes.fromhex(store['written']))[0] for store in row['writes']
                                  if store['instruction'] in (0x2A5679, 0x2A5681)]
                        assert 0x2A574E in sites and all(angle*row['horizontal_turn'] > 0 for angle in angles), row['name']
                    private_stores = [store for store in row['writes'] if 0x11F7E0 <= store['instruction'] <= 0x11F903
                                      or 0x32CCD8 <= store['instruction'] <= 0x32CDA2 or store['instruction'] == 0x3320A6]
                    angle_frame = row['facing_angle_stack']
                    assert all(angle_frame-0x34 <= store['address'] < angle_frame-4 for store in private_stores), row['name']
                    row['private_angle_writes'] = len(private_stores)
                    row['writes'] = [store for store in row['writes'] if store not in private_stores]
            else:
                assert row['terminal_stack'] == struct.pack('<4I', 0x2A5FAE, p.UNIT, actor+0x290, frame+0x14).hex()
    return observed


def physical_active_arrival(scratch, image):
    p = animation.special.publication
    ref = p.reference
    code = ref._Code(image, '.text')
    for site, target in ((0x2A59CA, ACTIVE_ARRIVAL), (0x201B2E, 0x30BD0), (0x201B47, 0x1EBBD0)):
        assert code.at(site).operands[0].imm == target
    prefix = scratch/'arrival-caller'
    prefix.mkdir()
    cases = physical_actor_loop(prefix, image, True, True, True)
    meta = animation.reference_metadata(image, (ACTIVE_ARRIVAL, 0x1EBBD0, 0x30BD0))
    owned = ref.prepare(image, meta, scratch)
    actor = p.Scene.row(p.ACTOR)
    rows = []
    for seed in (case for case in cases if case['stopped_at'] == ACTIVE_ARRIVAL):
        for variant in ('short', 'normalized', 'outside', 'without_direction'):
            row = copy.deepcopy(seed)
            row['banks'] = [dict(address=bank['address'], before=bank['after']) for bank in row['banks']]
            row['banks'].append(dict(address=0x46A0E8, before=image.read(0x46A0E8, 4).hex()))

            def put(address, value, width=4):
                animation.special.flying.write(row, address, int.to_bytes(value, width, 'little'))

            if variant in ('normalized', 'outside'):
                animation.special.flying.write(row, actor+0x4D8, struct.pack('<3f', .875, -.25, .0625))
            if variant in ('outside', 'without_direction'):
                put(actor+0x4D4, 0, 1)
            if variant == 'without_direction':
                put(actor+0x4D5, 0, 1)
            if variant == 'outside':
                put(actor+0x4CC, 0x3E000000)
            row['banks'].sort(key=lambda bank: bank['address'])
            gp = row['boundary_gp']
            sp = gp[4]
            arguments = [read_word(row, sp+i*4) for i in range(1, 6)]
            assert read_word(row, sp) == 0x2A59CF
            row.update(id=len(rows), name=f'{row["name"]}_arrival_{variant}', entry=ACTIVE_ARRIVAL,
                       return_pc=ref.STOP, matrix=arguments[0], source=arguments[1], stack_arguments=arguments[2:],
                       gp=gp, xmm=row['boundary_xmm'], eflags=row['boundary_eflags'], before_fp=row['after_fp'],
                       stop_before_entries=[], terminal_stack_words=0, arrival_variant=variant)
            row.pop('property_owner')
            row.pop('property_call')
            rows.append(row)
    observed = ref.physical(owned, rows, 'active-flying-arrival')
    for row in observed:
        assert row['completed'] and row['stopped_at'] == ref.STOP, row['name']
        sites = set(row['executed_sites'])
        assert {0x201B47, 0x1EBBF6, 0x1EBC91, 0x201C00} <= sites, row['name']
        assert (0x201B2E in sites) == (row['arrival_variant'] != 'without_direction'), row['name']
        assert (0x201C1F in sites) == (row['arrival_variant'] == 'without_direction'), row['name']
        assert (0x30C1B in sites) == (row['arrival_variant'] in ('normalized', 'outside')), row['name']
        assert (row['boundary_gp'][0] & 0xFF == 0) == (
            row['arrival_variant'] == 'outside' and not row.get('zero_direction', False)), row['name']
    return observed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    scope = parser.add_mutually_exclusive_group()
    scope.add_argument('--prelude', action='store_true')
    scope.add_argument('--waypoint', action='store_true')
    scope.add_argument('--actor-entry', action='store_true')
    scope.add_argument('--actor-loop', action='store_true')
    scope.add_argument('--flying-unit-loop', action='store_true')
    scope.add_argument('--flying-unit-entry', action='store_true')
    scope.add_argument('--flying-unit-properties', action='store_true')
    scope.add_argument('--active-arrival', action='store_true')
    scope.add_argument('--active-arrival-loop', action='store_true')
    scope.add_argument('--attached-arrival-loop', action='store_true')
    scope.add_argument('--outside-preparation', action='store_true')
    scope.add_argument('--outside-steering', action='store_true')
    scope.add_argument('--outside-scaling', action='store_true')
    scope.add_argument('--outside-projection', action='store_true')
    scope.add_argument('--outside-motion-return', action='store_true')
    scope.add_argument('--outside-actor-tracking', action='store_true')
    scope.add_argument('--outside-actor-alert', action='store_true')
    scope.add_argument('--outside-actor-attached', action='store_true')
    scope.add_argument('--idle-arrival-loop', action='store_true')
    scope.add_argument('--attached-idle-arrival-loop', action='store_true')
    scope.add_argument('--animation-busy', action='store_true')
    args = parser.parse_args()
    p = animation.special.publication
    image = p.Xbe(p.NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == p.NEW_PIN
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    if args.animation_busy:
        rows = whole = physical_animation_busy(scratch, image)
    elif args.active_arrival:
        rows = whole = physical_active_arrival(scratch, image)
    elif args.active_arrival_loop or args.attached_arrival_loop:
        rows = whole = physical_actor_loop(scratch, image, flying=True, complete_arrival=True,
                                          attached=args.attached_arrival_loop)
    elif args.outside_preparation:
        rows = whole = physical_outside_preparation(scratch, image, steering=False)
    elif args.outside_steering:
        rows = whole = physical_outside_preparation(scratch, image)
    elif args.outside_scaling:
        rows = whole = physical_outside_preparation(scratch, image, scaling=True)
    elif args.outside_projection:
        rows = whole = physical_outside_preparation(scratch, image, scaling=True, projection=True)
    elif args.outside_motion_return:
        rows = whole = physical_outside_preparation(scratch, image, scaling=True, projection=True, complete_motion=True)
    elif args.outside_actor_tracking or args.outside_actor_alert or args.outside_actor_attached:
        rows = whole = physical_actor_loop(scratch, image, flying=True, outside_tracking=True,
                                          high_elapsed_alert=args.outside_actor_alert, attached=args.outside_actor_attached)
    elif args.idle_arrival_loop or args.attached_idle_arrival_loop:
        rows = whole = physical_actor_loop(scratch, image, flying=True, idle_arrival=True,
                                          attached=args.attached_idle_arrival_loop)
    elif args.actor_loop:
        rows = whole = physical_actor_loop(scratch, image)
    elif args.flying_unit_loop or args.flying_unit_entry or args.flying_unit_properties:
        rows = whole = physical_actor_loop(scratch, image, True,
            args.flying_unit_entry or args.flying_unit_properties, args.flying_unit_properties)
    else:
        entry = UPDATE if args.actor_entry else WAYPOINT if args.waypoint else PRELUDE if args.prelude else CONTINUATION
        rows, whole = physical(scratch, image, entry)
    fixture = animation.special.navigation.fixture_file(scratch/'actor-link.json', 'flying-special-v1', rows)
    args.output.mkdir(parents=True, exist_ok=True)
    report = dict(original_sha256=p.NEW_PIN, cases=len(rows), whole_owner_returns=len(whole),
                  original_instructions=sum(row['original_instructions'] for row in whole),
                  continuation_entry=hex(rows[0]['entry']), continuation_instructions=sum(row['original_instructions'] for row in rows),
                  fixture_sha256=hashlib.sha256(fixture.read_bytes()).hexdigest(), scratch=str(scratch))
    (args.output/'physical.json').write_text(json.dumps(report, indent=2)+'\n')


if __name__ == '__main__':
    main()
