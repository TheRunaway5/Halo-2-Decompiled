#!/usr/bin/env python3
"""Check five LiveSupport callers against unchanged TU1.5 i386 instruction bodies."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import re
import struct
import subprocess
import sys
import tempfile
from unittest.mock import patch

import capstone
import native_object_component_tick_replacements as tick_binding
import native_object_subtree_replacements as cluster_binding
import native_phantom_island_replacements as island_binding
import oracle_native_campaign_screen_lifecycle_tu15 as common
from research_mp_sandbox_update_functions import Xbe
from validate_native_collection_math_tu15 import ROOT, PIN, SOURCES, fingerprints, physical_original, sha

TEST = 'tests/native_tu15_frame_object_updates_tests.cpp'
PINS = {
    (0xbe74c, 0xbe757): 'dbe56074852d7fba9f1b785dba227383af2cc901b5e135489599ef37545df8c3',
    (0x1dc2d2, 0x1dc2df): '6cd319b2671b0b518387e4c48bcc6c5cf73cdeeec4ee1b8340718bda45b65333',
    (0x1dc34a, 0x1dc357): 'd2d7ae416d4b7d83e523a206e1a9bf737d4a046c72baedb3d996e8ef41ebbd49',
    (0xb9770, 0xb97f4): '431c0f0d7d61fac7462a61fa62bd5bb25f6489c622c0d22c66bcf95cc7fdd0be',
    (0xb7e50, 0xb7e9d): 'ecc763161da7cf16405242ece689fcc116bb41ca9e15560f74a4f42e3d87defb',
    (0xbc190, 0xbc1f7): 'df88335ee9ffef91a59fbb6c982fc023a5d0e5a8ca8b7b36ff0ad1249f903780',
    (0x144bf0, 0x144ca2): '70cf324ebfbc402707aea406b727572e20f05ce229f897701a817af46691878a',
    (0x145560, 0x145671): '3f83cab8ed77025312ffbb1c425a0c5907affa8c5be1f7f771e594601e251686',
    (0x1d6fc1, 0x1d6fcb): '53ed21fbd48b3607b4ddbff20ec9501217cc70bd07970bf1ac840625a316347a',
    (0xbe653, 0xbe66b): 'f82a3baa670baa46288aac46db284d33524c9ca0e5093ad4cebc75dba852c9bf',
    (0x1d9ec0, 0x1d9f06): 'b3b53c9f228fdec8fd89e2b87f2e9f625d1a7a80aaabae8e68a9f394016533cc',
    (0x315c90, 0x315cad): '815e390e6359aa489e0fc3243d95f2ebe4f9f10e4b9c14223d705aa7da26f56a',
}
STACK, DATA, GLOBALS = 0x600fe000, 0x61000000, (0x46a000, 0x4ec000, 0x4dc000)
TOP, ROWS, OBJECT, PARENT, COMPONENT = STACK+0x800, DATA+0x100, DATA+0x260, DATA+0x500, DATA+0xa80
HANDLE = 0x51a80003
VELOCITY, FRAME, MULTIPLE = 0xbe74c, 0x1dc2d2, 0x1dc34a
TICK, CLUSTER = 0x1d6fc1, 0xbe653
ISLAND, BODY = DATA+0xe00, DATA+0x600
BASIC_MODES = ('direct', 'alias', 'network', 'record', 'guard', 'observer', 'after', 'missing', 'readonly',
         'bounds', 'watched', 'serial', 'trace', 'nested', 'changed', 'shadow', 'verify')
PLACEMENT = ('presented','wrong_entry','wrong_component','no_journal','gap_watched')
MODES = BASIC_MODES + PLACEMENT
STRIDE = 188 + 8192 + 20 + 40*28
SPECIAL = (0, 0x80000000, 1, 0x80000001, 0x3f800000, 0x007fffff, 0x00800000, 0x7f800000,
           0xff800000, 0x7f800123, 0xffc05678, 0x7f7fffff)
VELOCITY_WRITES = (0xbe74c,0xbe74e,0xb9775,0xb9785,0xb9790,0xb9799,0xb979e,0xb97a4,0xb97b9,0xb97be,0xb97c4)
FRAME_WRITES = (0x1dc2d9,0x1dc2da,0xbc190,0xbc195,0xbc1a4,0xbc1a8,0xbc1b8,0x144bf8,
                0x144bfc,0x144bfd,0x144bfe,0x144c06,0x144c0b,0x144c11,0x144c54,0x144c5c,0x144c65,
                0x144c6f,0x144c74,0x144c7a,0x144c80,0x144c84,0x144c89,0x144c90,0x144c96,0x144c9d,
                0xbc1e6,0xbc1e9,0x1455cd,0x1455d2,0x145600,0x145605,0x145633,0x145638,0x145661,0x145666,0x14566a)
MULTIPLE_WRITES = (0x1dc34e,0x1dc352)+FRAME_WRITES[2:]
ISLAND_WRITES = (0x1d9ec0,0x1d9ec4,0x1d9ec5,0x1d9ece,0x1d9edc,0x1d9edd,0x315ca8)
TICK_WRITES = (0x1d6fc1,0x1d6fc4)+ISLAND_WRITES
CLUSTER_WRITES = (0xbe653,0xbe661,0xbe664)+ISLAND_WRITES


def digest(data):
    return hashlib.sha256(data).hexdigest()


def island_fixture():
    live = (ROOT/'src/physics/physics_live_support_tu15_generated.cpp').read_text()
    if 'be610' not in cluster_binding.admitted(live) or not tick_binding.replace_object_component_tick(live):
        raise ValueError('Changed component island callers')
    pieces = []
    for file,name in (('physics_phantom_world_tu15_generated.cpp','1d9ec0'),
                      ('runtime/physics_world_runtime_generated.cpp','3121a0')):
        original = (ROOT/'src/physics'/file).read_text()
        installed, entries = island_binding.install(original,original)
        if ('1d9ec0' if name == '1d9ec0' else '315c90') not in entries:
            raise ValueError(f'Changed checked island function {name}')
        if name == '3121a0':
            pieces.append(original[original.index('struct ObservedWorldState :'):
                                   original.index('// END authenticated physics world observation addresses')])
        pieces.append(re.search(rf'^(?:static )?void run_{name}\(\w+ &s\) \{{.*?^\}}',installed,re.M|re.S)[0])
    return '\n'.join(pieces)+'\n'


def matrix_metadata(image, original=common.metadata):
    # MOVHPS m64,xmm has a memory destination. Correct only these four
    # pinned stores when Capstone reports a source operand instead.
    table = original(image)
    expected = {0x1455d2:'0f17402c',0x145605:'0f174020',0x145638:'0f174014',0x145666:'0f174008'}
    for site in table['sites']:
        encoded = expected.pop(site['instruction'],None)
        if encoded:
            if site['bytes'] != encoded or len(site['operands']) != 1 or site['operands'][0]['bytes'] != 8:
                raise ValueError('Changed 145560 MOVHPS destination')
            site['operands'][0].update(read=False,write=True)
    if expected:
        raise ValueError('Incomplete matrix stores')
    return table

def sources():
    files = fingerprints(f'#include "{Path(TEST).name}"\n', __file__)
    world = 'src/physics/physics_live_world_tu15.cpp'
    installation = (ROOT/world).read_text()
    for line in ('#include "physics/runtime/native_tu15_frame_object_updates_scope.hpp"',
                 'std::optional<native_frame_object_updates::Scope> object_updates;',
                 'object_updates.emplace(frame_owner, services(), this, valid_frame_transfer);'):
        if installation.count(line) != 1:
            raise ValueError(f'Missing or duplicate World installation: {line}')
    files[world] = sha(ROOT/world)
    for path in ('tools/observe_native_campaign_ai_vector_math_tu15.cpp',
                 'tools/oracle_native_campaign_screen_lifecycle_tu15.py',
                 'tools/research_mp_sandbox_update_functions.py', 'tools/native_object_subtree_replacements.py',
                 'tools/native_object_motion_tail_replacements.py', 'src/physics/physics_live_support_tu15_generated.cpp',
                 'tools/native_object_component_tick_replacements.py', 'tools/native_phantom_island_replacements.py',
                 'src/physics/runtime/physics_world_runtime_generated.cpp',
                 'src/physics/physics_phantom_world_tu15_generated.cpp',
                 'src/physics/vehicles/physics_vehicle_update_generated.cpp',
                 'src/physics/vehicles/physics_vehicle_motion_generated.cpp'):
        files[path] = sha(ROOT/path)
    return files


def island_inputs(entry, sample, gp, put, alias):
    # Include noncanonical true bytes, empty and negative counts, several
    # inactive bodies and an early true before an unreadable second row.
    count,active = ((1,0),(1,-1),(0,-1),(0xffffffff,-1),(2,1),(4,-1),(3,2),(1,-1),
                    (5,0),(1,-1),(0x80000000,-1),(2,1),(4,3),(7,-1),(1,0),(0x7fffffff,0))[sample%16]
    top = gp[4] - (4 if entry == TICK else 8)
    component = top-8-0x74 if alias == 5 else COMPONENT
    rows = top-12-0x40 if alias == 8 else ROWS
    if entry == TICK:
        gp[7] = component
    else:
        gp[2] = (component-160*(gp[0]&0xffff))&0xffffffff
    if alias == 5:
        gp[1],gp[3] = 1,rows  # ECX and EBX replace the count and the array.
    if alias == 6:
        gp[1] = ISLAND  # The saved ECX replaces the island pointer.
    if alias == 8:
        gp[3] = BODY  # The saved EBX replaces the first body.
    put(component+0x74,0 if alias == 5 else count)
    put(component+0x70,rows)
    for row in range(0 if not 0 < count <= 0x7fffffff else min(count,7)):
        body = top-8-0x44 if alias == 6 else BODY+row*0x50
        island = ISLAND+row*0x30
        if alias == 7:
            island = top-28-0x29  # The inner CALL replaces the activity byte.
        if alias == 9 and row:
            island = top-5-0x29  # The preceding byte result wins.
        put(rows+row*0x60+0x40,body)
        put(body+0x44,0 if sample%16 == 1 else island)
        put(island+0x29,((sample*17+0x80)&255 or 1) if row == active else 0,'B')
    if sample%16 == 15:
        put(rows+0x60+0x40,0xc0000000)
    return component


def cases(image, count):
    fixed = [bytearray(4096) for _ in GLOBALS]
    struct.pack_into('<I', fixed[0], 0xd0, 0x3f800000)
    struct.pack_into('<I', fixed[1], 0xbd0, DATA)
    struct.pack_into('<I', fixed[2], 0x4c, DATA+0xb00)
    rows = []
    decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    decoder.detail = True

    def add(entry, sample, mode='direct', stop=0, gap=0, alias=0):
        rng = random.Random(0x270000*entry + sample)
        stack, data = (bytearray(rng.randbytes(4096)) for _ in range(2))

        def put(at, value, fmt='I'):
            base, bank = (STACK,stack) if at < DATA else (DATA,data)
            struct.pack_into('<'+fmt,bank,at-base,value)

        def word():
            if sample % 5 == 1:
                return rng.choice(SPECIAL)
            if sample % 5 == 2:
                return rng.getrandbits(32)
            return struct.unpack('<I',struct.pack('<f',rng.randrange(-512,513)/32))[0]

        top = TOP + 4*(sample % 4)
        output = top+(0x74 if entry == MULTIPLE else 12)
        obj = top-40-0x64 if alias == 3 else OBJECT
        parent = top-0x300 if alias == 4 else PARENT
        put(DATA+0x44, ROWS)
        put(ROWS+3*12+8, obj)
        put(ROWS+7*12+8, parent)
        put(COMPONENT+8,HANDLE)
        put(top+0x14,obj)
        parented = entry in (FRAME,MULTIPLE) and sample % 2 == 1
        put(obj+0x14,0xb0150007 if parented else 0xffffffff)
        put(obj+0xd4,0x70000002 if mode == 'network' else 0xffffffff)
        index = (sample % 7)-3
        delta = 0x240 if sample & 2 else -0xe0
        if alias == 4:
            index, delta = 0, output-parent
        put(obj+0x18,index,'b')
        put(parent+0x116,delta,'h')
        node = parent + index*52 + delta
        for i in range(9):
            put(obj+0x64+4*i,word())
        if parented:
            for i in range(13):
                put(node+4*i,word())
        # An entity update is a genuine B7E50 child. Exercise its
        # non-publishing, disabled-row and publishing cases.
        put(DATA+0xb08,(3,5,4,4)[sample % 4])
        put(DATA+0xb04,DATA+0xb00-0x2000)
        put(DATA+0xba4,DATA+0xc00)
        put(DATA+0xc54,4 if sample % 4 == 3 else 0,'B')

        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[4] = top
        component = None
        if entry == VELOCITY:
            direction = 0 if mode == 'network' else sample % 4
            gp[0] = HANDLE
            gp[1] = (top+0x28,top+0x28,DATA+0x900,0)[direction]
            gp[7] = (top+0x1c,0,DATA+0x900,0)[direction]
            if alias:
                gp[1] = gp[7] = top-20 if alias == 1 else obj+0x84
            end = 0xbe757
        elif entry in (FRAME,MULTIPLE):
            gp[7] = COMPONENT
            end = 0x1dc357 if entry == MULTIPLE else 0x1dc2df
            if alias == 10:
                # [EDI+8] aliases the output argument. Only the value
                # written by 1DC34E indexes the original object row.
                gp[7] = top-12
                put(top-4,0)
                put(DATA+0x44,ROWS+3*12-12*(output&0xffff))
        else:
            component = island_inputs(entry,sample,gp,put,alias)
            end = 0x1d6fcb if entry == TICK else 0xbe66b
        if stop:
            end = stop
            if mode == 'after':
                op = next(decoder.disasm(image.read(stop,15),stop))
                end = op.operands[0].imm if op.mnemonic == 'call' else stop+op.size
        head = struct.unpack_from('<3I',stack,top-STACK)
        xmm = [[rng.getrandbits(32) for _ in range(4)] for _ in range(8)]
        fp = [(0x7f,0x27f,0x37f)[sample%3] | ((sample % 4)<<10),
              0x4100 | ((sample & 1)<<9) | (sample & 63),
              0x1f80 | (((sample//4)%4)<<13) | (0x8040 if sample & 16 else 0) | (sample & 63)]
        banks = [dict(address=p,before=b.hex()) for p,b in zip((STACK,DATA,*GLOBALS),(stack,data,*fixed))]
        rows.append(dict(id=len(rows), name=f'{entry:x}-{sample}-{mode}-{stop:x}-{alias}', entry=entry, gp=gp,
                         stop_pc=end, stop=stop, gap=gap, mode=mode, parented=parented, sample=sample, component=component,
                         output=output, alias=alias,
                         eflags=0x202 | (rng.getrandbits(12)&0x8d5), before_fp=fp, live_x87=[], xmm=xmm,
                         return_pc=head[0],matrix=head[1],source=head[2],banks=banks,max_steps=5000))

    for entry, writes in ((VELOCITY,VELOCITY_WRITES),(FRAME,FRAME_WRITES),(MULTIPLE,MULTIPLE_WRITES)):
        for sample in range(count):
            add(entry,sample)
            add(entry,sample,'record')
            if entry in (FRAME, MULTIPLE):
                add(entry,sample,'presented')
        if entry in (FRAME, MULTIPLE):
            for mode in PLACEMENT[1:]:
                add(entry,1,mode)
        for mode in BASIC_MODES[9:]:
            add(entry,1,mode)
        for site in writes:
            for mode in ('guard','observer','after'):
                add(entry,0 if entry == VELOCITY else 1,mode,site)
    for sample in range(4):
        add(VELOCITY,sample,'network')
    add(VELOCITY,0,'alias',alias=1)
    add(VELOCITY,0,'alias',alias=2)
    for entry in (FRAME,MULTIPLE):
        add(entry,0,'alias',alias=3)
        add(entry,1,'alias',alias=4)
        add(entry,0,'missing',0x1dc34f if entry == MULTIPLE else 0x1dc2d2,COMPONENT+8)
    add(MULTIPLE,0,'alias',alias=10)
    for entry, accesses in (
            (VELOCITY, ((0xb977c,DATA+0x44),(0xb9786,ROWS+3*12+8),
                        (0xb9791,TOP+0x28),(0xb979b,TOP+0x2c),(0xb97a1,TOP+0x30),
                        (0xb97b1,TOP+0x1c),(0xb97bb,TOP+0x20),(0xb97c1,TOP+0x24),(0xb97dd,OBJECT+0xd4))),
            (FRAME, ((0xbc19c,DATA+0x44),(0xbc1a9,ROWS+3*12+8),(0x144c01,OBJECT+0x70),
                     (0x144c1d,OBJECT+0x80),(0x144c8e,OBJECT+0x64),(0xbc1bd,OBJECT+0x14),
                     (0xbc1d0,ROWS+7*12+8),(0xbc1d4,OBJECT+0x18),(0xbc1d8,PARENT+0x116)))):
        for site, address in accesses:
            add(entry,0 if entry == VELOCITY else 1,'missing',site,address)
            if entry == FRAME:
                add(MULTIPLE,1,'missing',site,address)
    for entry, site, address in ((VELOCITY,0xb9799,OBJECT+0x88),(VELOCITY,0xb97c4,OBJECT+0x9c),
                                 (VELOCITY,0xb9790,TOP-20),(FRAME,0x144bf8,TOP+12),
                                 (FRAME,0x144bfe,TOP-40),(FRAME,0x144c89,TOP+60)):
        for mode in ('missing','readonly'):
            add(entry,0,mode,site,address)
            if entry == FRAME:
                add(MULTIPLE,0,mode,site,address+0x68 if address >= TOP else address)
    for mode in ('missing','readonly'):
        add(MULTIPLE,0,mode,0x1dc34e,TOP-4)
    for entry, writes in ((TICK,TICK_WRITES),(CLUSTER,CLUSTER_WRITES)):
        for sample in range(count):
            add(entry,sample)
            add(entry,sample,'record')
        for mode in BASIC_MODES[9:]:
            if entry != TICK or mode != 'verify':
                add(entry,0,mode)
        for alias in range(5,10):
            add(entry,4 if alias == 9 else 0,'alias',alias=alias)
        for site in (*writes,0x315c9b):
            for mode in ('guard','observer','after'):
                add(entry,int(site == 0x315c9b),mode,site)
        for site, address in ((0x1d9ec1,COMPONENT+0x74),(0x1d9ed1,COMPONENT+0x70),
                              (0x1d9ed4,ROWS+0x40),(0x315c90,BODY+0x44),(0x315ca1,ISLAND+0x29)):
            add(entry,0,'missing',site,address)
        top = TOP-(4 if entry == TICK else 8)
        for site, address in ((entry,TOP-4),(0x1d9ec0,top-8),(0x1d9edd,top-28)):
            for mode in ('missing','readonly'):
                add(entry,0,mode,site,address)
    packet = bytearray().join(fixed)
    for row in rows:
        packet += struct.pack('<48I',row['entry'],MODES.index(row['mode']),row['stop'],row['gap'],
                              *row['gp'],row['eflags'],*row['before_fp'],*sum(row['xmm'],[]))
        for bank in row['banks'][:2]:
            packet += bytes.fromhex(bank['before'])
    return rows,packet

def check(row, original, output, full, controls):
    entry, mode, stop = row['entry'], row['mode'], row['stop']
    name = row['name']
    if not original['completed'] or original['id'] != row['id'] or not original['live_x87_unchanged']:
        raise ValueError(f'{name} original continuation failed')
    if original['boundary_x87']:
        raise ValueError(f'{name} unexpected original x87 data')
    offset = row['id']*STRIDE
    state = struct.unpack_from('<47I',output,offset)
    pc, serial, depth = state[:3]
    island = entry in (TICK,CLUSTER)
    expected = stop or {VELOCITY:0xbe753, FRAME:0xbc1f4, MULTIPLE:0xbc1f4, TICK:0x1d6fcb, CLUSTER:0xbe669}[entry]
    if depth or pc != expected:
        raise ValueError(f'{name} cursor: {pc:x}, expected {expected:x}')
    for key, actual in (('boundary_gp',list(state[3:11])),('boundary_eflags',state[11]),
                        ('after_fp',list(state[12:15])),
                        ('boundary_xmm',[list(state[n:n+4]) for n in range(15,47,4)])):
        expected_field = original[key]
        if key == 'boundary_eflags' and stop in (0xb9785,0xb9786):
            # B9782 SHL EAX,2. Intel Vol. 2B defines no AF after a
            # nonzero shift. Check the port's clear AF, keep both raw
            # values, and still compare all other flags including OF.
            controls['shift_af'].append([name,hex(actual),hex(expected_field)])
            expected_field &= ~0x10
        if expected_field != actual:
            raise ValueError(f'{name} {key} native={actual} original={original[key]}')
    before = {b['address']:bytearray.fromhex(b['before']) for b in row['banks']}
    after = {b['address']:bytes.fromhex(b['after']) for b in original['banks']}
    events = []
    for write in original['writes']:
        at = write['address']
        base, n = at&~4095, at&4095
        old, new = (bytes.fromhex(write[key]) for key in ('before','written'))
        if base not in (STACK,DATA) or before[base][n:n+len(old)] != old:
            raise ValueError(f'{name} unexpected original store at {at:x}')
        before[base][n:n+len(new)] = new
        events.append(struct.pack('<III8s8s',write['instruction'],at,len(new),old,new))
    if before != after or output[offset+188:offset+188+8192] != after[STACK]+after[DATA]:
        raise ValueError(f'{name} changed stack, object or control bytes')
    if serial != len(events)+int(mode == 'observer'):
        raise ValueError(f'{name} write serial {serial} for {len(events)} stores')
    pos = offset+188+8192
    children, nested, count, at, width = struct.unpack_from('<5I',output,pos)
    original_entries = [call['entry'] for call in original['calls']]
    expected_children = int((mode not in ('direct','presented') or entry in controls['disabled']) and
                            stop not in (0xbe74c,0xbe74e,0x1dc2d2,0x1dc2d9,0x1dc2da,0x1dc34e,0x1dc34f,0x1dc352,
                                         0x1d6fc1,0x1d6fc4,0xbe653,0xbe661,0xbe664))
    body_calls = sum(w['instruction'] == 0x1d9edd for w in original['writes'])
    expected_nested = (body_calls - int(mode == 'after' and stop == 0x1d9edd)) if island else int(mode == 'network')
    if children != expected_children or nested != expected_children*expected_nested:
        raise ValueError(f'{name} checked calls {children} nested {nested}, expected {expected_children}/{expected_nested}')
    if not stop:
        if island:
            expected_entries = [0x1d9ec0]+[0x315c90]*body_calls
        else:
            expected_entries = ([0xb9770] + ([0xb7e50] if mode == 'network' else []) if entry == VELOCITY
                                else [0xbc190,0x144bf0] + ([0x145560] if row['parented'] else []))
        if original_entries != expected_entries:
            raise ValueError(f'{name} unexpected original children {original_entries}')
        first = original['calls'][0]
        top = row['gp'][4]
        if island:
            call_top = top-(4 if entry == TICK else 8)
            if first['gp'][4] != call_top-4 or first['gp'][6] != row['component'] or first['arguments']:
                raise ValueError(f'{name} wrong component input')
            for body in original['calls'][1:]:
                if body['gp'][4] != call_top-28 or body['gp'][2] != call_top-5 or body['arguments'] != [call_top-5]:
                    raise ValueError(f'{name} wrong child output pointer')
            if mode == 'direct' and children == 0:
                coverage = controls['island']
                coverage['tick' if entry == TICK else 'cluster'] += 1
                coverage['empty'] += int(body_calls == 0)
                coverage['active'] += int(bool(original['boundary_gp'][0]&255))
                coverage['rows'] += body_calls
                coverage['stores'] += len(events)
        elif first['gp'][4] != top-8 or first['arguments'] != ([0] if entry == VELOCITY else [row['output']]):
            raise ValueError(f'{name} wrong original argument')
        if entry == VELOCITY:
            if any(first['gp'][reg] != row['gp'][reg] for reg in (0,1,7)):
                raise ValueError('Wrong velocity registers')
        elif entry in (FRAME,MULTIPLE) and first['gp'][0] != (row['output'] if row['alias'] == 10 else HANDLE):
            raise ValueError('Wrong object handle')
    if stop:
        writes = full[entry,row['sample']]['writes']
        if original['writes'] != writes[:len(events)]:
            raise ValueError(f'{name} original prefix changed')
    if mode in ('guard','observer'):
        blocked = writes[len(events)]
        if (stop,at,width) != (blocked['instruction'],blocked['address'],len(blocked['written'])//2):
            raise ValueError(f'{name} changed interrupted store')
    if mode in ('record','after'):
        if count != len(events) or output[pos+20:pos+20+28*count] != b''.join(events):
            raise ValueError(f'{name} changed store record')
    controls['records'] += count
    controls['cases'] += 1
    controls['stores'] += len(events)
    controls['direct'] += int(mode == 'direct' and children == 0)
    controls['interrupted'] += int(bool(stop))
    controls['network'] += int(mode == 'network')
    controls['parented'] += int(not stop and row['parented'])
    controls['modes'][mode] = controls['modes'].get(mode,0)+1


def check_counts(totals, count):
    names = {'phantom velocity': VELOCITY, 'component frame': FRAME, 'component island': TICK}
    seen = {}
    for line in totals['counters']:
        match = re.fullmatch(r'Native (phantom velocity|component frame|component island):((?: [a-z]+=[0-9]+)+)',line)
        if not match or match[1] in seen:
            raise ValueError(f'Unexpected object statistics: {line}')
        data = {k:int(v) for k,v in (field.split('=') for field in match[2].split())}
        seen[match[1]] = data
        direct = count if names[match[1]] == VELOCITY else 2*count
        if names[match[1]] == FRAME:
            direct += 2*count
        if data['direct'] != direct or data['calls'] != sum(data[k] for k in ('direct','policy','inputs','writes')):
            raise ValueError(f'Incorrect refusal accounting: {line}')
        if names[match[1]] == VELOCITY:
            stores = 4*count + 4*data['linear'] + 3*data['angular']
            if data['linear'] != 3*count//4 or data['angular'] != count//2 or data['notify'] != 4:
                raise ValueError(f'Incorrect velocity branches: {line}')
        elif names[match[1]] == FRAME:
            stores = 26*data['single'] + 25*data['multiple'] + 11*data['parent']
            if any(data[k] != 2*count for k in ('single','multiple','parent','presented')):
                raise ValueError(f'Incorrect frame branches: {line}')
        else:
            stores = 6*data['tick']+7*data['cluster']-data['empty']+3*data['rows']
            if any(data[key] != value for key,value in totals['island'].items()):
                raise ValueError(f'Incorrect component island branches: {line}')
        if data['stores'] != stores:
            raise ValueError(f'Incorrect typed stores: {line}')
    if set(seen) != {name for name,entry in names.items() if entry not in totals['disabled']}:
        raise ValueError(f'Wrong enabled object transfers: {seen}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe',type=Path,required=True)
    parser.add_argument('--compiler',default='clang++')
    parser.add_argument('--count',type=int,default=96)
    parser.add_argument('--sanitizers',action='store_true')
    parser.add_argument('--all-references',action='store_true',help='Check every switch suppressing a direct entry')
    parser.add_argument('--report',type=Path,required=True)
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Run through tools/run_test.py')
    if not 16 <= args.count <= 192 or args.count % 4:
        parser.error('Use a multiple of four, from 16 through 192')
    if sha(args.xbe) != PIN:
        raise ValueError('Expected the English Xbox TU1.5 executable')
    image = Xbe(args.xbe)
    for (start,end), pin in PINS.items():
        if digest(image.read(start,end-start)) != pin:
            raise ValueError(f'Changed bytes at {start:x}')
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as temp:
        work = Path(temp)
        binary = work/'probe'
        fixture = island_fixture()
        (work/'object_island.inc').write_text(fixture)
        command = [args.compiler,'-std=c++20','-O2','-DHALO2_NATIVE_FRAME_TICK=1','-DNDEBUG',
                   '-fno-fast-math','-ffp-contract=off','-frounding-math','-ffunction-sections',
                   '-fdata-sections','-Wl,--gc-sections','-pthread','-Isrc','-Iinclude','-I'+temp,TEST,*SOURCES,'-o',str(binary)]
        if args.sanitizers:
            command[1:1] = ['-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer']
        rows, packet = cases(image,args.count)
        receipt = dict(passed=False, scratch=temp, command=command, argv=sys.argv, sanitizers=args.sanitizers,
                       island_fixture_sha256=digest(fixture.encode()),
                       source_sha256=sources(), xbe_sha256=PIN, fixture_sha256=digest(packet),
                       pins={hex(start):pin for (start,end),pin in PINS.items()}, modes={}, retained_large_artifacts=[])
        args.report.parent.mkdir(exist_ok=True,parents=True)

        def save():
            args.report.write_text(json.dumps(receipt,indent=2)+'\n')

        save()
        subprocess.run(command,cwd=ROOT,check=True,timeout=240)
        with patch.object(common, 'metadata', matrix_metadata):
            observed,receipt['physical'] = physical_original(image,rows,work,
                entries=(0xbe610,0x1dc270,0xb9770,0xb7e50,0xbc190,0x144bf0,0x145560,0x1d6fb0,0x1d9ec0,0x315c90),
                regions=tuple((base,4096) for base in (STACK,DATA,*GLOBALS)),
                trace_calls=[dict(entry=at,arguments=n,gp=True,xmm=True) for at,n in (
                    (0xb9770,1),(0xb7e50,2),(0xbc190,1),(0x144bf0,0),(0x145560,1),(0x1d9ec0,0),(0x315c90,1))],
                trace_extended=True,capture_boundary_x87=True)
        originals = observed['cases']
        full = {(r['entry'],r['sample']):o for r,o in zip(rows,originals,strict=True) if r['mode'] == 'direct'}
        for entry, expected in ((VELOCITY,VELOCITY_WRITES),(FRAME,FRAME_WRITES),(MULTIPLE,MULTIPLE_WRITES),
                                (TICK,TICK_WRITES),(CLUSTER,CLUSTER_WRITES)):
            actual = tuple(w['instruction'] for w in full[entry,int(entry in (FRAME,MULTIPLE))]['writes'])
            if actual != expected:
                raise ValueError(f'Missing store coverage at {entry:x}: {list(map(hex,actual))}')
        save()
        env = {k:v for k,v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
        env['HALO2_NATIVE_FRAME_TICK_STATS'] = '1'
        switches = {'native': [],'HALO2_REFERENCE_FRAME_PHANTOM_VELOCITY': [VELOCITY],
                    'HALO2_REFERENCE_FRAME_COMPONENT_FRAME': [FRAME,MULTIPLE],
                    'HALO2_REFERENCE_FRAME_COMPONENT_ISLAND': [TICK,CLUSTER],
                    'HALO2_REFERENCE_PHANTOM_ISLAND': [TICK,CLUSTER],
                    'HALO2_REFERENCE_NATIVE_FRAME_TICK': [VELOCITY,FRAME,MULTIPLE,TICK,CLUSTER]}
        if args.all_references:
            # These flags control admission at the five isolated caller
            # boundaries. The checked children retain the same fixture.
            for entries, flags in (
                    ([VELOCITY,FRAME,MULTIPLE,TICK,CLUSTER],('REFERENCE_SOURCE_CALL_WORD_STORES',
                         'REFERENCE_SMALL_MEMORY_TRANSFERS','REFERENCE_SCALAR_VECTOR_READS',
                         'REFERENCE_INSTRUCTION_CALLBACKS','REFERENCE_LITERAL_INSTRUCTIONS','INSTRUCTION_CENSUS')),
                    ([VELOCITY,TICK,CLUSTER],('REFERENCE_OBJECT_SUBTREE','VERIFY_OBJECT_SUBTREE')),
                    ([VELOCITY],('REFERENCE_VEHICLE_POSE_UPDATE',)),
                    ([FRAME,MULTIPLE],('REFERENCE_OBJECT_MOTION_TAIL','VERIFY_OBJECT_MOTION_TAIL',
                              'REFERENCE_VEHICLE_MOTION_UPDATES','REFERENCE_VEHICLE_TRANSFORMS',
                              'REFERENCE_MATRIX_INPUTS','REFERENCE_MATRIX_LEAVES','VERIFY_MATRIX_LEAVES',
                              'REFERENCE_BASIS_MATRIX','VERIFY_BASIS_MATRIX')),
                    ([TICK,CLUSTER],('REFERENCE_BODY_ISLAND_TRANSFER','REFERENCE_OBJECT_COMPONENT_TICK'))):
                switches.update({'HALO2_'+flag:entries for flag in flags})
        for mode,disabled in switches.items():
            result = subprocess.run([binary],input=packet,capture_output=True,timeout=90,
                                    env=env if mode == 'native' else {**env,mode:'1'})
            if result.returncode or len(result.stdout) != len(rows)*STRIDE:
                index = len(result.stdout)//STRIDE
                failed = rows[index]['name'] if index < len(rows) else 'end'
                raise ValueError(f"{failed} {result.stderr.decode()[-2200:]}")
            totals = dict(disabled=disabled,cases=0,direct=0,interrupted=0,network=0,parented=0,stores=0,shift_af=[],
                          island=dict(tick=0,cluster=0,empty=0,active=0,rows=0,stores=0),
                          records=0,modes={},sha256=digest(result.stdout),counters=result.stderr.decode().splitlines())
            receipt['modes'][mode] = totals
            errors = []
            for row, original in zip(rows,originals,strict=True):
                try:
                    check(row,original,result.stdout,full,totals)
                except ValueError as error:
                    errors.append(str(error))
            if errors:
                receipt['differences'] = errors[:96]
                save()
                raise ValueError(f'{mode} {len(errors)} mismatches: {errors[:2]}')
            if totals['direct'] != args.count*(5-len(disabled)) or set(totals['modes']) != set(MODES):
                raise ValueError('Missing typed object transfer coverage')
            check_counts(totals,args.count)
            save()
        receipt['changed'] = [p for p,h in receipt['source_sha256'].items() if sha(ROOT/p) != h]
        receipt['passed'] = not receipt['changed']
        save()
        print(json.dumps(dict(passed=receipt['passed'],cases=len(rows),modes=len(switches),
                              direct=receipt['modes']['native']['direct'],changed=receipt['changed'])))
    return 0 if receipt['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
