#!/usr/bin/env python3
"""Physically qualify the positive cinematic clone call frames and native BAF10 marker/pose frontier."""

import argparse
import hashlib
import json
import os
import struct
import subprocess
from pathlib import Path

from capstone import CS_AC_READ, CS_AC_WRITE
from capstone.x86_const import X86_OP_MEM

from generate_physics_live_support_tu15 import complete_body
from oracle_native_campaign_object_markers_tu15 import prepare as prepare_image
from validate_native_campaign_ai_save_actor_tu15 import NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, STOP, Xbe, _Code, digest, physical, run
from validate_native_cinematic_clone_weapon_tu15 import (
    MccCache, PREPARED, PREPARED_MAP_PIN, STEAM, SOURCE_MAP_PIN, authored_map, placement_constants,
)

SELECTED, PLACEMENT, FACTORY = 0x13f020, 0xb9960, 0xb9b70
POST_BIRTH, ATTACH, CHILD_TRANSFORM, BASIS = 0x13f03c, 0xbaf10, 0xbb300, 0xbb200
POSITION, PERPENDICULAR, NODE_REBUILD = 0xb9460, 0x11fa50, 0xbf050
LINK, POST_LINK = 0xbb3e0, 0xbb1e5
DEFERRED_WAKE, POST_LINK_REBUILD, COLLECT_MEMORY, PLACE_CONNECTED, NETWORK_CHANGED = 0xbbbc0, 0xbb80d, 0x1496f0, 0xc0f60, 0xb7e50
POST_ATTACH, SCALE, POST_SCALE = 0x13f059, 0xb96b0, 0x13f06a
INTERPOLATE = 0xbc380
POOL, HEADERS, PARENT, CHILD, TAGS = 0x1000100, 0x1000200, 0x1001000, 0x1002000, 0x1003000
PARENT_HANDLE, CHILD_HANDLE, PARENT_MARKER = 0xa7310001, 0xce390002, 0x0a0007ad
PARENT_DEF, CHILD_DEF, MODEL, RENDER, GROUPS, MARKERS, COUNTER = (0x1000000 + offset for offset in
    (0x4000, 0x5000, 0x6000, 0x7000, 0x8000, 0x9000, 0xa000))
CHILD_MODEL, CHILD_RENDER, CHILD_GROUPS, CHILD_MARKERS = MODEL + 0x100, RENDER + 0x100, GROUPS + 0x200, MARKERS + 0x400
PARENT_MARKER_RETURN, CHILD_MARKER_RETURN = 0xbaf6e, 0xbaf80
NONE = 0xffffffff


def render_marker_groups(cache, render_tag):
    render = cache.tags[render_tag]
    assert render['group'] == 'mode'
    groups = []
    for group in cache.block(render['offset'] + 0x58, 0xc):
        rows = [cache.data[at:at + 0x24].hex() for at in cache.block(group + 4, 0x24)]
        groups.append(dict(id=hex(cache.u32(group)), rows=rows))
    return groups


def authored_marker(row):
    cache = MccCache(Path(row['path']))
    try:
        name_input, marker_input, child_input = row['calls'][0]['inputs'][1:]
        name_index = int(name_input['value'], 16) & 0xffff
        marker = int(marker_input['value'], 16)
        assert int(child_input['value'], 16) == 0
        scenario = cache.tags[cache.u32(cache.index + 12)]['offset']
        name = list(cache.block(scenario + 0x48, 0x24))[name_index]
        kind, placement = struct.unpack_from('<hh', cache.data, name + 0x20)
        assert kind == 0 and cache.string(name, 32) == name_input['text']
        biped = list(cache.block(scenario + 0x60, 0x54))[placement]
        palette = list(cache.block(scenario + 0x68, 0x28))[cache.u16(biped)]
        biped_tag = cache.u32(palette + 4)
        model_tag = cache.u32(cache.tags[biped_tag]['offset'] + 0x38)
        render_tag = cache.u32(cache.tags[model_tag]['offset'] + 4)
        render = cache.tags[render_tag]['offset']
        groups = render_marker_groups(cache, render_tag)
        (group_index, group), = ((index, group) for index, group in enumerate(groups) if int(group['id'], 16) == marker)
        marker_hex, = group['rows']
        marker_bytes = bytes.fromhex(marker_hex)
        nodes = cache.u32(render + 0x48)
        assert marker_bytes[:3] == bytes((255, 255, 20)) and nodes == 33 and len(groups) == 15
        weapon_tag = int(row['first_starting_profile'][0]['definition'], 16)
        weapon_model_tag = cache.u32(cache.tags[weapon_tag]['offset'] + 0x38)
        weapon_render_tag = cache.u32(cache.tags[weapon_model_tag]['offset'] + 4)
        weapon_nodes = cache.u32(cache.tags[weapon_render_tag]['offset'] + 0x48)
        weapon_groups = render_marker_groups(cache, weapon_render_tag)
        assert weapon_nodes == 5 and len(weapon_groups) == 8 and all(group['id'] != '0x0' for group in weapon_groups)
        return dict(name_index=name_index, biped_placement=placement, biped_tag=hex(biped_tag),
            model_tag=hex(model_tag), render_tag=hex(render_tag), marker_group_index=group_index,
            marker_id=hex(marker), marker_node=marker_bytes[2], render_node_count=nodes,
            marker_bytes=marker_hex, marker_groups=groups,
            child_model=dict(weapon_tag=hex(weapon_tag), model_tag=hex(weapon_model_tag),
                render_tag=hex(weapon_render_tag), render_node_count=weapon_nodes, marker_groups=weapon_groups))
    finally:
        cache.close()


def reference(image, scratch):
    code = _Code(image, '.text')
    registers = {register: index for index, register in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    entries = (0x13ed30, PLACEMENT, 0xbcdf0, ATTACH, 0xb9330, 0xbacd0, 0xbad60, 0x144090, 0x1e11b0, 0x1e1200, 0x144910,
        0x145560, SCALE, BASIS, 0x30bd0, POSITION, PERPENDICULAR, 0x1cd620, LINK, DEFERRED_WAKE, 0xbbd50, 0xbcfb0, 0xb9390,
        0xbda50, 0xbe7e0, NETWORK_CHANGED)
    owners = {entry: sorted(complete_body(code, entry).code) for entry in entries}
    sites = []
    for site in sorted(set().union(*owners.values())):
        ins = code.at(site)
        operands = []
        for op in ins.operands:
            if op.type != X86_OP_MEM or ins.mnemonic == 'lea':
                continue
            reads, writes = bool(op.access & CS_AC_READ), bool(op.access & CS_AC_WRITE)
            if ins.mnemonic in ('cmp', 'test', 'comiss', 'ucomiss'):
                reads, writes = True, False
            if ins.mnemonic in ('fistp', 'fst', 'fstp') or bytes(ins.bytes).startswith(b'\x0f\x17'):
                reads, writes = False, True
            operands.append(dict(base=registers.get(ins.reg_name(op.mem.base), -1),
                index=registers.get(ins.reg_name(op.mem.index), -1), scale=op.mem.scale,
                displacement=op.mem.disp & NONE, bytes=op.size, read=reads, write=writes))
        if ins.mnemonic in ('push', 'call', 'pop', 'ret'):
            pushes = ins.mnemonic in ('push', 'call')
            operands.append(dict(base=4, index=-1, scale=1, displacement=0xfffffffc if pushes else 0,
                bytes=4, read=not pushes, write=pushes))
        sites.append(dict(instruction=site, bytes=ins.bytes.hex(), operands=operands))
    owned = prepare_image(image, dict(sites=sites, stop=STOP, required_owners={}), scratch)
    observer = owned / 'clone-attach-observer.cpp'
    code_text = OBSERVER.read_text()
    fault = 'if(WSTOPSIG(status)==SIGSEGV){'
    assert code_text.count(fault) == 1
    observer.write_text(code_text.replace('if(ptrace(PTRACE_TRACEME,0,nullptr,nullptr)<0)_exit(126);',
        'if(ptrace(PTRACE_TRACEME,0,nullptr,nullptr)<0){perror("Original PTRACE_TRACEME");_exit(126);}')
        .replace('execl(argv[1],argv[1],nullptr);_exit(127);', 'execl(argv[1],argv[1],nullptr);perror("Original exec");_exit(127);')
        .replace(fault, fault + '''
       std::cerr << c.at("name") << " original fault at " << std::hex << pc << '\\n';
    '''))
    run(['c++', '-std=c++20', '-O2', observer, '-o', owned / 'observer'])
    pins = {hex(entry): hashlib.sha256(b''.join(bytes(code.at(site).bytes) for site in group)).hexdigest()
        for entry, group in owners.items()}
    return owned, owners, pins


def cases(image, selected_weapon=0xf7341501, marker_data=None):
    rows = []

    def append(name, mode, *, marker=0, authored=False, mirrored=False, parked=False, counted=False,
            size=1., old_size=0.5, allocation=True, rounding=0, degenerate=None,
            link_gate=None, attachment_node=0, link_old_head=NONE, reconnect=False,
            connected=False, wake_limit=None, asleep_parent=True, parent_salt=None, parent_kind=0,
            interpolation=False, cache_marker=False, wake_tree_flags=None, network_mode=None, network_active=False):
        serial = len(rows)
        sp = SP - 4 * (serial % 4)
        stack = sp - 1024
        stack_bytes = 1536 if mode == 'refresh_scale' else 1280
        blobs = {stack: bytearray((serial * 9 + index * 37 + 25) & 255 for index in range(stack_bytes)),
            0x1000000: bytearray(0xf000 if cache_marker or network_mode is not None else 0xb000), 0x4ecbd0: bytearray(4),
            0x4f0414: bytearray(4), 0x4eabc4: bytearray(4),
            0x46a000: bytearray(image.read(0x46a000, 4096)), 0x474c24: bytearray(2)}

        def put(address, value, form='I'):
            width = struct.calcsize('<' + form)
            for base, data in blobs.items():
                if base <= address and address + width <= base + len(data):
                    struct.pack_into('<' + form, data, address - base, value)
                    return
            raise AssertionError(hex(address))

        for address, value in ((0x4ecbd0, POOL), (POOL + 0x44, HEADERS), (0x4f0414, TAGS),
                (HEADERS + 12 + 8, PARENT), (HEADERS + 24 + 8, CHILD), (0x4eabc4, COUNTER),
                (PARENT, 0xb1180003), (CHILD, 0xf9130004), (PARENT + 4, 0x400 if mirrored else 0),
                (CHILD + 4, 0x4000 if counted else 0), (TAGS + 3 * 16 + 8, PARENT_DEF), (TAGS + 4 * 16 + 8, CHILD_DEF),
                (PARENT_DEF + 0x38, 0xb7030005 if authored else NONE), (CHILD_DEF + 0x38, NONE),
                (TAGS + 5 * 16 + 8, MODEL), (TAGS + 6 * 16 + 8, RENDER), (MODEL + 4, 0xe7030006),
                (RENDER + 0x58, 1), (RENDER + 0x5c, GROUPS), (GROUPS, PARENT_MARKER), (GROUPS + 4, 1),
                (GROUPS + 8, MARKERS), (sp + 0xe8, STOP), (sp + 0xec, PARENT_HANDLE),
                (sp + 0xf0, PARENT_MARKER), (sp + 0xf4, marker)):
            put(address, value)
        put(HEADERS + 24 + 2, 0x85 if parked else 0, 'B')
        put(HEADERS + 24 + 3, 2, 'B')
        put(COUNTER + 4, 17, 'H')
        put(MARKERS, 0xff, 'B')
        for offset, value in enumerate((2.0, -0.25, 1.5, 0., 0., 0., 1., 1.)):
            put(MARKERS + 4 + offset * 4, value, 'f')
        for body, angle in ((PARENT, 1.0), (CHILD, -1.0)):
            for offset in (0xc, 0x10, 0x14, 0xb4, 0xd4):
                put(body + offset, NONE)
            put(body + 0x114, 0x34, 'H')
            put(body + 0x116, 0x200, 'H')
            put(body + 0x11a, 0x300, 'H')
            put(body + 0x112, 0xffff, 'H')
            put(body + 0xa0, old_size, 'f')
            forward = (0., 0., 0.) if body == PARENT and degenerate == 'forward' else (0., angle, 0.)
            up = forward if body == PARENT and degenerate == 'up' else (0., 0., 1.)
            row = (size, *forward, -angle, 0., 0., *up, 3.25, -2., 0.125)
            for index, value in enumerate(row):
                put(body + 0x200 + index * 4, value, 'f')
            for offset, value in ((0x70, 1.), (0x84, 1.)):
                put(body + offset, value, 'f')
        if network_mode is not None:
            blobs[0x4dc04c] = bytearray(4)
            session, state, entities = 0x100a200, 0x100b000, 0x100e000
            for address, value in ((0x4dc04c, session), (session + 4, state), (session + 8, network_mode),
                    (state + 0x20a4, entities), (CHILD + 0xd4, 0xb6320001), (state + 0x20dc, 0x100)):
                put(address, value)
            put(entities + 0x4c, 4 if network_active else 0, 'B')
        if cache_marker:
            assert authored and marker == 0 and marker_data is not None
            biped_tag = int(marker_data['biped_tag'], 16)
            # Keep the original tag indices in the test bank. This call only
            # reads the six published tag rows, starting with chief's biped.
            tags = TAGS - (biped_tag & 0xffff) * 16
            put(0x4f0414, tags)

            def mount_model(body, definition, definition_tag, model, render, groups, markers, data):
                model_tag, render_tag = (int(data[key], 16) for key in ('model_tag', 'render_tag'))
                for tag, at in ((definition_tag, definition), (model_tag, model), (render_tag, render)):
                    put(tags + (tag & 0xffff) * 16 + 8, at)
                put(body, definition_tag)
                put(body + 0x114, data['render_node_count'] * 0x34, 'H')
                put(definition + 0x38, model_tag)
                put(model + 4, render_tag)
                put(render + 0x48, data['render_node_count'])
                put(render + 0x58, len(data['marker_groups']))
                put(render + 0x5c, groups)
                next_marker = markers
                for index, group in enumerate(data['marker_groups']):
                    group_at = groups + index * 0xc
                    put(group_at, int(group['id'], 16))
                    put(group_at + 4, len(group['rows']))
                    put(group_at + 8, next_marker)
                    for row in group['rows']:
                        for byte in bytes.fromhex(row):
                            put(next_marker, byte, 'B')
                            next_marker += 1
                assert next_marker <= markers + 0x400

            mount_model(PARENT, PARENT_DEF, biped_tag, MODEL, RENDER, GROUPS, MARKERS, marker_data)
            child = marker_data['child_model']
            assert int(child['weapon_tag'], 16) == selected_weapon
            mount_model(CHILD, CHILD_DEF, selected_weapon, CHILD_MODEL, CHILD_RENDER, CHILD_GROUPS, CHILD_MARKERS, child)
            marker_node = marker_data['marker_node']
            for index, value in enumerate((1., 0., 1., 0., -1., 0., 0., 0., 0., 1., 8.0, -3., 0.5)):
                put(PARENT + 0x200 + marker_node * 0x34 + index * 4, value, 'f')
        if mode in ('link', 'local_basis', 'local_position'):
            put(sp, POST_LINK)
            put(sp + 4, PARENT_HANDLE)
            put(sp + 8, CHILD_HANDLE)
            put(sp + 0xc, attachment_node)
            put(0x474c24, 0x5634, 'H')
            put(PARENT + 0x10, link_old_head)
            for index, value in enumerate((4., -13., 0.75, 0., 1., 0., 0., 0., 1.)):
                put(CHILD + 0x64 + index * 4, value, 'f')
            if attachment_node:
                for index, value in enumerate((size, 1., 0., 0., 0., 1., 0., 0., 0., 1., 100.125, -3., 0.125)):
                    put(PARENT + 0x200 + attachment_node * 0x34 + index * 4, value, 'f')
            if reconnect:
                put(CHILD + 4, 0x80)
            if link_gate == 'attached':
                put(CHILD + 0x14, PARENT_HANDLE)
            if link_gate == 'cycle':
                put(PARENT + 0x14, CHILD_HANDLE)
            if link_gate == 'restricted':
                put(CHILD + 0xaa, 2, 'B')
                put(CHILD + 0x12c, 1, 'B')
                put(CHILD + 0x154, NONE)
        gp = [0x62100011 + slot * 343 + serial * 19 for slot in range(8)]
        gp[0], gp[4], gp[6], gp[7] = (CHILD_HANDLE if allocation else NONE), sp, CHILD_HANDLE, PARENT_HANDLE
        if mode == 'placement':
            for address, data in placement_constants(image).items():
                if not any(base <= address and address + len(data) <= base + len(bank) for base, bank in blobs.items()):
                    blobs[address] = bytearray(data)
            gp[0] = selected_weapon
            put(POOL + 0x24, 12)
            put(POOL + 0x38, 3)
            put(HEADERS + 12, PARENT_HANDLE >> 16 if parent_salt is None else parent_salt, 'H')
            put(HEADERS + 12 + 3, parent_kind, 'B')
            put(PARENT + 0xaa, parent_kind, 'B')
            put(PARENT + 0xc0, 4, 'B')
            put(PARENT + 0x138, 0xff82, 'H')
            put(PARENT + 0x13c, 0xca100013)
        if interpolation:
            put(CHILD + 0x112, 0x400, 'H')
        if mode in ('wake', 'refresh', 'refresh_scale'):
            put(PARENT + 0x10, CHILD_HANDLE)
            put(CHILD + 0x14, PARENT_HANDLE)
            put(HEADERS + 12 + 4, 0xffff, 'H')
            put(HEADERS + 12 + 2, (0 if asleep_parent else 2) | (0x40 if wake_limit == 'connected' else 0), 'B')
            put(HEADERS + 24 + 2, 0x80, 'B')
            put(CHILD + 0xc1, 0x40, 'B')
            if connected:
                put(CHILD + 0xb4, 0x9b320003)
                put(CHILD + 0xc0, 0x40, 'B')
                if mode == 'wake':
                    put(HEADERS + 24 + 3, 1, 'B')
            if mode == 'wake':
                put(sp, 0xbb7ec)
                put(sp + 4, CHILD_HANDLE)
                put(sp + 0x80, PARENT_HANDLE)
                gp[2] = gp[2] & 0xffffff00 | 1
            else:
                put(sp + 0x13, int(wake_tree_flags is not None), 'B')
                put(sp + 0x74, POST_LINK)
                put(sp + 0x78, PARENT_HANDLE)
                gp[3] = HEADERS + 24 + 2
                gp[5] = CHILD
                if wake_tree_flags is not None:
                    sibling, sibling_body = 0xb7920003, PARENT + 0x800
                    put(HEADERS + 12 + 2, wake_tree_flags, 'B')
                    put(HEADERS + 12 + 3, 0, 'B')
                    put(HEADERS + 36 + 3, 1, 'B')
                    put(HEADERS + 36 + 8, sibling_body)
                    put(CHILD + 0xc, sibling)
                    put(sibling_body + 0xc, NONE)
                    put(sibling_body + 0x10, NONE)
                    put(sibling_body + 0x14, PARENT_HANDLE)
                if mode == 'refresh_scale':
                    put(sp + 0x88, CHILD_HANDLE)
                    put(sp + 0x1cc, POST_ATTACH)
        entry, stop = {
            'placement': (SELECTED, FACTORY),
            'birth': (POST_BIRTH, ATTACH if allocation else STOP),
            'markers': (POST_BIRTH, BASIS if marker in (0, NONE) else CHILD_TRANSFORM),
            'marker_parent_return': (POST_BIRTH, PARENT_MARKER_RETURN),
            'marker_child_return': (POST_BIRTH, CHILD_MARKER_RETURN),
            'basis': (POST_BIRTH, PERPENDICULAR if degenerate == 'up' else POSITION),
            'basis_perpendicular': (POST_BIRTH, POSITION),
            'position': (POST_BIRTH, NODE_REBUILD),
            'link': (LINK, POST_LINK if link_gate else BASIS),
            'local_basis': (LINK, POSITION), 'local_position': (LINK, NODE_REBUILD),
            'wake': (DEFERRED_WAKE, PLACE_CONNECTED if wake_limit == 'connected' else NODE_REBUILD),
            'refresh': (POST_LINK_REBUILD, POST_LINK if connected else COLLECT_MEMORY),
            'refresh_scale': (POST_LINK_REBUILD, SCALE),
            'scale': (POST_ATTACH, SCALE), 'scale_store': (POST_ATTACH, NODE_REBUILD),
            'scale_raw': (POST_ATTACH, INTERPOLATE if interpolation else NODE_REBUILD),
            'finish': (POST_SCALE, STOP),
        }[mode]
        rows.append(dict(id=serial, name=name, mode=mode, expected_stop=stop, entry=entry,
            wake_tree_flags=wake_tree_flags, network_mode=network_mode, network_active=network_active,
            gameplay_entry=LINK if mode in ('link', 'local_basis', 'local_position') else ATTACH,
            return_pc=stop, gp=gp, eflags=0x202, before_fp=[0x27f | rounding << 10, ((serial % 8) << 11) | 0x20,
            0x1f80 | rounding << 13 | serial], live_x87=[struct.pack('<QH', 0x8000000000000000, 0x3fff).hex()] * (serial % 3),
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(blobs.items())]))

    append('factory_return_none', 'birth', allocation=False)
    append('factory_return_new_weapon', 'birth')
    append('factory_return_named_child_marker', 'birth', marker=0x080003fa)
    append('empty_child_default_markers', 'markers')
    append('none_child_default_markers', 'markers', marker=NONE, size=0.5, rounding=1)
    append('chief_right_hand', 'markers', authored=True)
    append('chief_right_hand_scaled', 'markers', authored=True, size=0.5, rounding=2)
    append('chief_right_hand_mirrored', 'markers', authored=True, size=1.5, mirrored=True, rounding=3)
    append('parked_weapon', 'markers', parked=True)
    append('counted_parked_weapon', 'markers', parked=True, counted=True, authored=True)
    append('named_child_entry', 'markers', marker=0x080003fa, authored=True)
    append('chief_right_hand_normalized', 'basis', authored=True)
    append('chief_right_hand_normalized_scaled', 'basis', authored=True, size=0.5, rounding=2)
    append('zero_forward_retains_weapons_basis', 'basis', degenerate='forward')
    append('parallel_up_requires_perpendicular_owner', 'basis', degenerate='up')
    append('parallel_up_executes_perpendicular_and_prepares_relocation', 'basis_perpendicular', degenerate='up')
    append('chief_right_hand_relocation', 'position', authored=True)
    append('chief_right_hand_mirrored_relocation', 'position', authored=True, size=1.5, mirrored=True, rounding=3)
    append('zero_forward_relocation', 'position', degenerate='forward')
    append('link_unattached_child_to_parent_root_node', 'link')
    append('link_next_to_existing_sibling_at_scaled_parent_node', 'link', size=.5, attachment_node=1,
        link_old_head=0xc1310003, rounding=2)
    append('link_parked_counted_child', 'link', parked=True, counted=True, rounding=1)
    append('link_clears_reconnect_flag_with_inactive_owner', 'link', reconnect=True, rounding=3)
    append('link_rejects_already_attached_child', 'link', link_gate='attached')
    append('link_rejects_parent_cycle', 'link', link_gate='cycle')
    append('link_rejects_incompatible_type_specific_parent', 'link', link_gate='restricted')
    append('link_normalizes_parent_local_basis_at_root_node', 'local_basis')
    append('link_normalizes_parent_local_basis_at_scaled_node', 'local_basis', attachment_node=1, size=.5, rounding=1)
    append('link_relocates_parent_local_pose_at_root_node', 'local_position')
    append('link_relocates_parent_local_pose_at_scaled_node', 'local_position', attachment_node=1, size=1.5, rounding=3)
    append('link_deferred_wake_of_weapon', 'wake')
    append('link_deferred_wake_of_connected_physics_type', 'wake', connected=True, rounding=1)
    append('link_deferred_wake_publishes_networked_weapon', 'wake', network_mode=4, network_active=True)
    append('link_deferred_wake_of_weapon_with_connected_root', 'wake', wake_limit='connected')
    append('link_post_rebuild_wakes_parent_and_child_then_returns', 'refresh', connected=True, rounding=2)
    append('link_post_rebuild_leaves_awake_parent_and_wakes_child_then_returns', 'refresh', connected=True, asleep_parent=False)
    append('link_post_rebuild_wakes_unmarked_tree', 'refresh', connected=True, wake_tree_flags=0)
    append('link_post_rebuild_marks_active_tree_moved', 'refresh', connected=True, wake_tree_flags=1, rounding=1)
    append('link_post_rebuild_resolves_indirect_tree', 'refresh', connected=True, wake_tree_flags=0x81, rounding=2)
    append('link_post_rebuild_preserves_already_moved_tree', 'refresh', connected=True, wake_tree_flags=5, rounding=3)
    append('link_post_rebuild_needs_new_physics_component', 'refresh')
    append('link_post_rebuild_returns_from_baf10_and_calls_scale', 'refresh_scale', connected=True, rounding=3)
    append('link_deferred_wake_skips_inactive_network_entity', 'wake', network_mode=4)
    append('link_deferred_wake_skips_nonpublishing_network_mode', 'wake', network_mode=5, network_active=True)
    append('link_deferred_wake_skips_local_network_mode', 'wake', network_mode=0, network_active=True)
    append('relocation_publishes_network_position_and_orientation', 'position', authored=True,
        network_mode=4, network_active=True)
    append('attachment_return_scale_entry', 'scale')
    append('attachment_return_scale_phase', 'scale_store', old_size=0.25)
    append('scale_return', 'finish')
    append('forerunnership_selected_carbine_valid_parent_factory_call', 'placement', authored=True)
    append('selected_carbine_non_biped_parent_factory_call', 'placement', parent_kind=4, rounding=1)
    append('selected_carbine_rejects_stale_parent_in_placement', 'placement', parent_salt=0xa732, rounding=2)
    append('selected_carbine_raw_scale_to_node_rebuild', 'scale_raw', old_size=0.25)
    append('selected_carbine_raw_scale_to_interpolation', 'scale_raw', old_size=0.75, interpolation=True)
    if marker_data is not None:
        append('forerunnership_authored_right_hand_marker_to_rebuild', 'position', authored=True, cache_marker=True)
        append('forerunnership_authored_right_hand_marker_return', 'marker_parent_return', authored=True, cache_marker=True)
        append('forerunnership_authored_carbine_empty_marker_return', 'marker_child_return', authored=True, cache_marker=True)
    return rows


def prepare_comparisons(observed):
    for row in observed:
        assert row['completed'] and row['live_x87_unchanged']
        stores = row['writes']
        if row['mode'] == 'placement':
            assert stores[-1]['instruction'] == 0x13f037
            assert sum(event['instruction'] == 0xb997e for event in stores) == 0x31
            assert any(event['instruction'] == 0xb99d3 for event in stores)
        if row['mode'] == 'markers':
            calls = [event['instruction'] for event in stores if event['instruction'] in (0xbaf69, 0xbaf7b)]
            assert calls == [0xbaf69, 0xbaf7b]
            assert any(event['instruction'] == (0xbb1b2 if row['expected_stop'] == BASIS else 0xbaf96) for event in stores)
        if row['mode'] in ('marker_parent_return', 'marker_child_return'):
            calls = [event['instruction'] for event in stores if event['instruction'] in (0xbaf69, 0xbaf7b, 0xbadff, 0xbae18)]
            assert calls[:3] == [0xbaf69, 0xbadff, 0xbae18]
            assert [event['written'] for event in stores if event['instruction'] == 0x1e129a] == ['1400']
            fallback = [event['written'] for event in stores if event['instruction'] == 0xbae52]
            if row['mode'] == 'marker_parent_return':
                assert calls[3:] == [] and not fallback
            else:
                assert calls[3:] == [0xbaf7b, 0xbadff, 0xbae18] and fallback == ['0000']
                assert 0x1e11bf in row['executed_sites'] and 0x1e1209 in row['executed_sites']
        if row['mode'] == 'scale_store':
            row['expected_scale_gp'] = row['boundary_gp']
        if row['mode'] == 'scale_raw':
            assert [event['instruction'] for event in stores if event['address'] == CHILD + 0xa0] == [0xb96ea]
            assert stores[-1]['instruction'] == (0xb9708 if row['expected_stop'] == INTERPOLATE else 0xb9757)
        if row['mode'] in ('basis', 'basis_perpendicular', 'position', 'local_basis', 'local_position'):
            assert sum(event['instruction'] == 0x30bf1 for event in stores) == (1 if row['name'].startswith('zero_forward') else 2)
        if row['mode'] in ('position', 'local_position'):
            assert [event['instruction'] for event in stores if CHILD + 0x64 <= event['address'] < CHILD + 0x88] == [
                0xb94f7, 0xb94fc, 0xb9502, 0xb9530, 0xb9535, 0xb953b, 0xb9547, 0xb954c, 0xb9552]
            assert any(event['instruction'] == 0xb958a for event in stores)
            assert stores[-1]['instruction'] == 0xb959c
        if row['mode'] in ('link', 'local_basis', 'local_position'):
            hierarchy = [0xbb53a, 0xbb545, 0xbb558, 0xbb55f, 0xbb562, 0xbb56a, 0xbb56d, 0xbb578]
            published = [event['instruction'] for event in stores if event['instruction'] in hierarchy]
            if row['expected_stop'] != POST_LINK:
                assert published == hierarchy
                if row['mode'] == 'link':
                    assert stores[-1]['instruction'] == 0xbb7bd
                if row['mode'] == 'local_basis':
                    assert stores[-1]['instruction'] == 0xbb7df
            else:
                assert not published and len(stores) == 4
        if row['mode'] == 'wake':
            assert stores[-1]['instruction'] == {NODE_REBUILD: 0xbb808, PLACE_CONNECTED: 0xbb802}[row['expected_stop']]
            assert any(event['instruction'] == 0xbbc56 for event in stores) == ('physics_type' not in row['name'])
        if row['network_mode'] is not None:
            calls = [0xbbc7c] if row['mode'] == 'wake' else [0xb951a, 0xb956a]
            assert [event['instruction'] for event in stores if event['instruction'] in calls] == calls
            mask_writes = [event for event in stores if event['instruction'] == 0xb7e97]
            assert len(mask_writes) == (len(calls) if row['network_mode'] == 4 and row['network_active'] else 0)
            assert all(event['address'] == 0x100d0dc for event in mask_writes)
        if row['mode'] in ('refresh', 'refresh_scale'):
            assert [event['instruction'] for event in stores if event['instruction'] in (0xbb814, 0xbb87f, 0xbb886)] == [
                0xbb814, 0xbb87f, 0xbb886]
            assert any(event['instruction'] == 0xbb894 for event in stores) == (row['expected_stop'] == COLLECT_MEMORY)
        if row['wake_tree_flags'] is not None:
            wake = not row['wake_tree_flags'] & 4
            assert any(event['instruction'] == 0xbb876 for event in stores) == wake
            assert sum(event['instruction'] == 0xbe837 for event in stores) == (2 if wake else 0)
            assert any(event['instruction'] == 0xbda93 for event in stores) == (wake and bool(row['wake_tree_flags'] & 1))
            assert any(event['instruction'] == 0xbda74 for event in stores) == bool(row['wake_tree_flags'] & 0x80)
        if row['mode'] in ('placement', 'markers', 'position', 'local_position', 'scale_store', 'wake') or (row['mode'] == 'link' and row['expected_stop'] == BASIS):
            row['flags_mask'] = 0xffffffef  # TEST leaves AF undefined.
        else:
            row['flags_mask'] = NONE
    return observed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    authored = [authored_map(STEAM, SOURCE_MAP_PIN), authored_map(PREPARED, PREPARED_MAP_PIN)]
    assert authored[0]['calls'] == authored[1]['calls']
    for row in authored:
        row['parent_model_marker'] = authored_marker(row)
    assert authored[0]['parent_model_marker'] == authored[1]['parent_model_marker']
    selected_weapon = int(authored[1]['first_starting_profile'][0]['definition'], 16)
    sources = [ROOT / path for path in (
        'src/campaign/scripting/native_campaign_cinematic_clone_attachment_tu15.cpp',
        'src/campaign/scripting/native_campaign_cinematic_clone_basis_tu15.cpp',
        'src/campaign/scripting/native_campaign_cinematic_clone_position_tu15.cpp',
        'src/campaign/scripting/native_campaign_cinematic_clone_link_tu15.cpp',
        'src/campaign/scripting/native_campaign_cinematic_clone_wake_tu15.cpp',
        'src/campaign/scripting/native_campaign_cinematic_clone_bind_tu15.cpp',
        'src/gameplay/weapons/native_weapon_effect_dispatch_tu15.cpp',
        'src/rendering/native_tu15_object_scale.cpp',
        'tests/native_campaign_cinematic_clone_attachment_tu15_tests.cpp',
    )]
    proof = [*sources, Path(__file__).resolve(), OBSERVER,
        ROOT / 'include/halo2/native_campaign_cinematic_clone_attachment_tu15.hpp',
        ROOT / 'include/halo2/native_campaign_cinematic_clone_basis_tu15.hpp',
        ROOT / 'include/halo2/native_campaign_cinematic_clone_position_tu15.hpp',
        ROOT / 'include/halo2/native_campaign_cinematic_clone_link_tu15.hpp',
        ROOT / 'include/halo2/native_campaign_cinematic_clone_marker_tu15.hpp',
        ROOT / 'include/halo2/native_campaign_cinematic_clone_wake_tu15.hpp',
        ROOT / 'include/halo2/native_campaign_cinematic_clone_bind_tu15.hpp',
        ROOT / 'src/campaign/scripting/native_campaign_cinematic_clone_internal_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'src/gameplay/weapons/native_weapon_marker_matrix_tu15_internal.hpp',
        ROOT / 'src/gameplay/weapons/native_weapon_marker_matrix_kernel_tu15_internal.hpp',
        ROOT / 'src/gameplay/weapons/native_weapon_marker_lookup_tu15_internal.hpp',
        ROOT / 'src/gameplay/weapons/native_weapon_marker_emission_tu15_internal.hpp',
        ROOT / 'src/gameplay/weapons/native_weapon_marker_emit_kernel_tu15_internal.hpp',
        ROOT / 'src/gameplay/weapons/native_weapon_marker_math_tu15_internal.hpp',
        ROOT / 'src/physics/runtime/native_tu15_affine_inverse.hpp',
        ROOT / 'src/physics/runtime/native_tu15_cluster_notify.hpp',
        ROOT / 'src/physics/runtime/native_tu15_entity_dirty_frame.hpp',
        ROOT / 'src/physics/runtime/native_tu15_object_motion_update.hpp',
        ROOT / 'src/physics/runtime/native_tu15_perpendicular.hpp',
        ROOT / 'src/physics/runtime/native_tu15_root_flag.hpp',
        ROOT / 'src/gameplay/objects/native_tu15_wake_chain.hpp',
        ROOT / 'src/gameplay/objects/native_tu15_wake_children.hpp',
        ROOT / 'src/gameplay/objects/native_tu15_wake_tree.hpp',
        ROOT / 'src/gameplay/objects/native_tu15_wake_tree_systems.hpp',
        ROOT / 'src/gameplay/objects/native_tu15_placement_request.hpp',
        ROOT / 'src/gameplay/objects/native_tu15_object_body_source_frame.hpp',
        ROOT / 'tools/validate_native_cinematic_clone_weapon_tu15.py',
        ROOT / 'include/halo2/native_tu15_affine_inverse_kernel.hpp']
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    owned, owners, pins = reference(image, scratch)
    observed = prepare_comparisons(physical(owned, cases(image, selected_weapon, authored[1]['parent_model_marker']),
        'clone-attachment-frontier'))
    fixture = scratch / 'clone-attachment-comparisons.json'
    fixture.write_text(json.dumps(observed))
    outputs = {}
    for profile, options in (('optimized', ['-O2']),
            ('sanitizers', ['-O1', '-fsanitize=address,undefined', '-fno-sanitize=vptr', '-fno-omit-frame-pointer'])):
        binary = scratch / f'native-{profile}'
        subprocess.run(['c++', '-std=c++20', *options, '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
            '-fno-fast-math', '-ffp-contract=off', '-frounding-math', '-I', ROOT / 'include', '-I', ROOT / 'src',
            *sources, '-o', binary], check=True, timeout=900)
        outputs[profile] = run([binary, fixture])
        print(outputs[profile], flush=True)
    changed = [str(path.relative_to(ROOT)) for path in proof if hashes[str(path.relative_to(ROOT))] != digest(path)]
    assert not changed, f'Qualification inputs changed during the run: {changed}'
    visited = set().union(*(set(row['executed_sites']) for row in observed))
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_owners=pins,
        original_sites={hex(entry): [len(visited.intersection(code)), len(code)] for entry, code in owners.items()},
        authored_forerunnership=authored, selected_placement_entry=hex(SELECTED), factory_callsite=hex(0x13f037),
        physical_cases=[dict(name=row['name'], stop=hex(row['expected_stop']), instructions=row['original_instructions'])
            for row in observed],
        marker_returns=[dict(name=row['name'], continuation=hex(row['expected_stop']),
            registers=row['boundary_gp'], flags=row['returned_eflags'], floating_point=row['after_fp'],
            ordered_writes=len(row['writes'])) for row in observed if row['mode'] in ('marker_parent_return', 'marker_child_return')],
        native_results=outputs, source_hashes=hashes, production_binding=False,
        original_factory_executed=False, original_full_attachment_executed=False,
        retained_large_artifacts=[], owned_scratch=str(scratch))
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
