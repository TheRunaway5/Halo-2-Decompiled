#!/usr/bin/env python3
"""Compare checkpoint prepare and the clone's shared native physics maintenance."""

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
from validate_native_campaign_checkpoint_copy_tu15 import (
    CALLBACKS, INPUTS, NEW_DEFAULT, NEW_PIN, OBSERVER, PREPARE_RETURN, ROOT, SP, Xbe, _Code,
    WRITER_CALLER, abi, digest, physical, reference as checkpoint_reference, run, words,
)
from validate_native_campaign_save_pending_tu15 import CPP

ENTRY, RESUME = CALLBACKS[0], 0x1cc0f0
PRESSURE, CONTROL, CLEAR, WORLD_STEP, COLLIDE = 0x1496f0, 0x32b3d6, 0x32b3c5, 0x31b1a0, 0x319d50
INTEGRATE, COLLISION_LISTENERS, ISLAND_COLLISION = 0x319f90, 0x3228c0, 0x321e50
ADDED_ACTIONS, DEACTIVATE_ACTION_ISLAND, BASE_DESTRUCTOR = 0x316e90, 0x316cd0, 0x2e4d60
PRESSURE_LEVEL, POOL_USAGE, PRESSURE_TRIM, PRESSURE_RECLAIM = 0x149ad0, 0x2335b0, 0x1cd130, 0x1ccbe0
CACHE_RANGE, DESTROY, DIRTY, REF_DESTROY = 0x283450, 0x1d7ca0, 0x282c10, 0x2f7a20
CLONE_PRESSURE = (0xbb894, 0xbb8a5, 0x1cc2b9, 0x1cc2c9)
CLONE_DIRTY = (0xbb8a0, 0x1cc2c4)
REF_VTABLE, REF_RESERVED = 0x41ccdc, 0x80061010
BASE_REF_VTABLE = 0x41d850
HV_POOL, HV_CLOCK, HV_EMERGENCY = 0x60000000, INPUTS + 0xd80, INPUTS + 0xdc0
BANK = INPUTS + 0x20000
POOL, HEADERS, OBJECT, COLLISION_CONSTANTS, MANAGER, COUNT, REFERENCES, BODY, COMPONENTS, COMPONENT_DATA = (
    INPUTS + 0x140 * slot for slot in range(10))
PRIMARY, SECONDARY = BANK, BANK + 0x1800
WORLD, ISLAND_ROWS, PROFILER = BANK + 0x3100, BANK + 0x3480, BANK + 0x3500
ACTION_QUEUE, ACTION_ISLAND, FIRST_ACTION = BANK + 0x3580, BANK + 0x3600, BANK + 0x3700
PINS = {
    0x1cb6b0: '322f2b95c0c027caecd98d8d4bc4cd39a09a5f6dff3d2357ac86b104be70c433',
    0x282010: '1622d543cdb3e65cd2175d52a5fd3cc277ad498623eb96005b8d9a6e6c7a37ad',
    PRESSURE: '03e7ee2420621c63b4cc6fd982c900e657a34ac6c4e428053fb11c3388132252',
    PRESSURE_LEVEL: 'afebc0d28267027b9862eda5fda1d3ee30afc3995de570e5bd97dc5159965788',
    POOL_USAGE: 'bd0424f7a91fb044f77c72c574b304baa6edaec14f13bd8cbb47f65e95697133',
    0x16e600: '3c7ce3362fe90c9cd6c20fe9421dd34f2c5ef2245c93a22ba12a409c5acdeba3',
    CONTROL: 'a9dfa85ed8cb8af603ab280641ee9e8c689b5128b05c36f377dadc8ebde567a3',
    CLEAR: '47f907d14b512be7e44340bd604f04cd981c20209fab05722e66fa0b03c5cf84',
    CACHE_RANGE: '9b3af784e16418a17b8d1e403632553129cdcb1ddc771c618ed116b70b089197',
    DIRTY: '7cc674ac875aa7ae2872e9ae1a5722d4ecac626c010d63c529ff73624c0aaa70',
    WORLD_STEP: '99c8df81206d8db14c51e2087c9c8bd5c5b211219897d1b3a49f531bbee787ed',
    COLLIDE: 'd234df2b54692de451b54728042a31a9014b45f8625052911e47653342166c89',
    COLLISION_LISTENERS: '391116bd7891f29cdbdf4271416fb32d67ca7c57bec651a8a18fb42f936b8cad',
    INTEGRATE: '171f7b34a5031654ba74c7d29deabc9a959f7e53814b84871c5d5418d5b28dd1',
    ADDED_ACTIONS: '47fdb58e77bd99870682488fd626855edc745953c626ec80fd6b55492972b92f',
    BASE_DESTRUCTOR: 'e598d0c3ba86d917b177d7adde0556aa99bc355543c57aee0a3e50b684dd7e99',
    0x322820: 'cc89c1efea9d34a32231002d2acc943d424ce5a9365a34185fe691ae8165dd7e',
    0x3161f0: '9107d0afff035a7f6d24fc474ee1928e2f3e4c5dfea37a5285b22d5b1b196336',
    0x31d400: 'ae3f4619b0413d70d3004b9131c3752153074e45725be13b9a148978895e359e',
}


def reference(image, scratch):
    pins = checkpoint_reference(image, scratch)
    metadata = scratch / 'metadata.json'
    layout = json.loads(metadata.read_text())
    layout['required_owners'] = {}
    code = _Code(image, '.text')
    registers = {name: i for i, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    repeats = []
    for entry in tuple(PINS) + (0x32a4e0, 0x32b26c, 0x32b2fe, 0x32b38c, 0x22cdc0):
        sites = sorted(complete_body(code, entry).code)
        pin = hashlib.sha256(b''.join(bytes(code.at(pc).bytes) for pc in sites)).hexdigest()
        assert entry not in PINS or pin == PINS[entry]
        pins[hex(entry)] = pin
        for pc in sites:
            ins = code.at(pc)
            operands = []
            if ins.mnemonic.startswith('rep '):
                repeats.append(pc)
            for op in ins.operands:
                if op.type != X86_OP_MEM or ins.mnemonic == 'lea':
                    continue
                comparison = ins.mnemonic in ('cmp', 'test')
                reads = bool(op.access & CS_AC_READ) or comparison
                writes = bool(op.access & CS_AC_WRITE) and not comparison
                if ins.mnemonic in ('fnstcw', 'fnstsw', 'stmxcsr', 'fstp'):
                    reads, writes = False, True
                operands.append(dict(base=registers.get(ins.reg_name(op.mem.base), -1),
                    index=registers.get(ins.reg_name(op.mem.index), -1), scale=op.mem.scale,
                    displacement=op.mem.disp & 0xffffffff, bytes=op.size, read=reads, write=writes))
            if ins.mnemonic in ('push', 'call', 'pop', 'ret', 'leave'):
                pushes = ins.mnemonic in ('push', 'call')
                operands.append(dict(base=5 if ins.mnemonic == 'leave' else 4, index=-1, scale=1,
                    displacement=0xfffffffc if pushes else 0, bytes=4, read=not pushes, write=pushes))
            layout['sites'].append(dict(instruction=pc, bytes=ins.bytes.hex(), operands=operands))
    call = code.at(0x1cb8bf)
    assert call.mnemonic == 'call' and call.operands[0].imm == CLEAR
    for sites, target in ((CLONE_PRESSURE, PRESSURE), (CLONE_DIRTY, DIRTY)):
        for site in sites:
            caller = code.at(site)
            assert caller.mnemonic == 'call' and caller.size == 5 and caller.operands[0].imm == target
            layout['sites'].append(dict(instruction=site, bytes=caller.bytes.hex(), operands=[
                dict(base=4, index=-1, scale=1, displacement=0xfffffffc, bytes=4, read=False, write=True)]))
    metadata.write_text(json.dumps(layout))
    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    assert image.read(REF_VTABLE, 4) == words(REF_DESTROY)
    assert image.read(BASE_REF_VTABLE, 4) == words(BASE_DESTRUCTOR)
    for section, address, length in (('.checkpoint_pools', BANK, 0x4000),
            ('.step_inverse', 0x4500b8, 4), ('.step_seconds', 0x46a18c, 4),
            ('.reference_vtable', REF_VTABLE, 4), ('.base_reference_vtable', BASE_REF_VTABLE, 4),
            ('.cache_range', 0x556000, 0x1000),
            ('.object_dirty', 0x56d000, 0x1000), ('.pressure_state', 0x486000, 0x1000),
            ('.havok_pool_prefix', HV_POOL, 0x1000),
            ('.havok_pool_counters', HV_POOL + 0xf0000, 0x1000),
            ('.primary_ceiling', 0x456910, 4), ('.pressure_constants', 0x46a134, 20),
            ('.havok_profiler', 0x48c000, 0x1000)):
        source = linker.read_text()
        assert f'0x{address:x}:' not in source
        linker.write_text(source.rstrip()[:-1] + f' {section} 0x{address:x}:{{*({section})}} }}\n')
        with assembly.open('a') as output:
            if length < 0x1000:
                data = ','.join(str(value) for value in image.read(address, length))
                output.write(f'.section {section},"a"\n.byte {data}\n')
            else:
                output.write(f'.section {section},"aw"\n.space {length}\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])
    observer = OBSERVER.read_text()
    anchor = 'for(const auto&o:it->second.at("operands")){'
    assert observer.count(anchor) == 1
    zero_repeat = ' || '.join(f'pc==0x{pc:x}u' for pc in repeats)
    source = scratch / 'checkpoint-physics-observer.cpp'
    observer = observer.replace(anchor, anchor + f'if(({zero_repeat})&&!std::uint32_t(regs.rcx))continue;')
    observations = 'J reads=J::array(),writes=J::array(),boundary=nullptr;'
    stepping = 'check(WSTOPSIG(status)==SIGTRAP,"Unexpected original AI awareness stop");'
    result = 'result.push_back(J{{"id",c.at("id")},'
    control_invariant = 'if(finished)check(fp.cwd==entry_fp.cwd,'
    assert all(observer.count(needle) == 1 for needle in (observations, stepping, result, control_invariant))
    observer = observer.replace(control_invariant, 'if(finished&&!c.value("source_resets_control",false))check(fp.cwd==entry_fp.cwd,')
    observer = observer.replace(observations, observations + ' J timestamps=J::array();')
    observer = observer.replace(stepping, stepping + '''
    if(pc==0x319d6cu||pc==0x319e71u||pc==0x319ebbu||pc==0x319f3du||pc==0x319f76u) {
        user_regs_struct time{};request(PTRACE_GETREGS,child.pid,nullptr,&time);
        timestamps.push_back(J::array({pc,(std::uint64_t(std::uint32_t(time.rdx))<<32)|std::uint32_t(time.rax)}));
    }''')
    source.write_text(observer.replace(result, result + '{"timestamps",timestamps},'))
    run(['c++', '-std=c++20', '-O2', source, '-o', scratch / 'observer'])
    return pins


def pool_data(image, address, name_pointer, stride, flags, occupied, serial):
    name = image.read(name_pointer, 32).split(b'\0', 1)[0]
    assert name in (b'impacts', b'impact arrarys')
    capacity, rows = 32, address + 0x4c
    length = 0x50 + capacity * stride
    contents = bytearray(length)
    contents[:len(name)] = name
    bitmap = (1 | 1 << 12 | 1 << 31) if occupied else 0
    struct.pack_into('<II', contents, 0x20, capacity, stride)
    contents[0x29], contents[0x2a] = 1, flags
    struct.pack_into('<6I', contents, 0x34, 16 if occupied else 0, capacity if occupied else 0,
        bitmap.bit_count(), 0x9132, rows, address + length - 4)
    for index in range(0x4c, length - 4):
        contents[index] = (serial * 19 + index * 7) & 255
    for index in range(capacity):
        struct.pack_into('<H', contents, 0x4c + index * stride, 0x8009 + index if bitmap & (1 << index) else 0)
    struct.pack_into('<I', contents, length - 4, bitmap)
    return contents


def make_cases(image):
    profiles = (
        ('healthy_no_primary_pool', INTEGRATE, 0, 0, 1, 0, False, 0),
        ('healthy_primary_level_zero', INTEGRATE, 0, 0, 1, 0, False, 0),
        ('healthy_primary_level_one', INTEGRATE, 0, 2, 1, 1, False, 0),
        ('pressure_level_two', PRESSURE_RECLAIM, 0, 0, 1, 0, False, 0),
        ('pressure_level_three_allocated', PRESSURE_TRIM, 0, 0, 1, 0, False, 0),
        ('pressure_level_three_emergency', PRESSURE_TRIM, 0, 0, 1, 0, False, 0),
        ('empty_owns_gate', INTEGRATE, 1, 0, 3, 0, False, 0),
        ('sparse_negative_gate', INTEGRATE, 2, 0, -3, 0, False, 0),
        ('held_reference', INTEGRATE, 1, 4, 1, 0, False, 0),
        ('last_reference_reserved', INTEGRATE, 1, 1, 1, 0, False, 0),
        ('last_reference_unreserved', REF_DESTROY, 1, 1, 1, 0, False, 0),
        ('active_without_component', INTEGRATE, 1, 0, 1, 1, False, 0),
        ('active_component', DESTROY, 1, 0, 2, 1, True, 0),
        ('dirty_object_disabled', INTEGRATE, 1, 0, 2, 0x41, False, 0),
        ('dirty_object_reentrant', INTEGRATE, 1, 0, 2, 0x41, False, 1),
        ('empty_world_step', INTEGRATE, 1, 0, 0, 0, False, 0),
        ('held_reference_world_step', INTEGRATE, 1, 2, 3, 1, False, 0),
        ('profiled_world_step', INTEGRATE, 1, 2, 3, 1, False, 0),
        ('populated_world_island', ISLAND_COLLISION, 1, 2, 3, 1, False, 0),
        ('registered_collision_listener', COLLISION_LISTENERS, 1, 2, 3, 1, False, 0),
        ('complete_quiescent_no_objects', PREPARE_RETURN, 0, 0, 0, 0, False, 0),
        ('complete_populated_objects', PREPARE_RETURN, 0, 2, 3, 1, False, 0),
        ('complete_last_reference_reserved', PREPARE_RETURN, 0, 1, 2, 0, False, 0),
        ('complete_dirty_inactive', PREPARE_RETURN, 0, 0, 3, 0x41, False, 0),
    )
    rows = []
    for name, target, busy, refs, gate, active, owned_component, dirty in profiles:
        serial = len(rows)
        object_data = bytearray(0xc8)
        object_data[0xc0] = active
        struct.pack_into('<I', object_data, 0xb4, 0xd1830000 if owned_component else 0xffffffff)
        header = struct.pack('<HBBII', 0xa121 if active else 0, 0, 1, 0, OBJECT)
        pool = bytearray(0x4c)
        struct.pack_into('<I', pool, 0x38, int(bool(active) or name.startswith('sparse')))
        struct.pack_into('<I', pool, 0x44, HEADERS)
        world = bytearray(0x240)
        struct.pack_into('<i', world, 0x24, gate)
        struct.pack_into('<I', world, 0xcc, COLLISION_CONSTANTS)
        struct.pack_into('<if', world, 0x17c, (-15, 1, 31, -40)[serial % 4], (0.125, 0.4, -1.6, 0.75)[serial % 4])
        if target == ISLAND_COLLISION:
            struct.pack_into('<II', world, 8, ISLAND_ROWS, 1)
            struct.pack_into('<I', world, 0xc4, ISLAND_ROWS + 0x30)
        if target == COLLISION_LISTENERS:
            struct.pack_into('<II', world, 0x90, ISLAND_ROWS, 1)
        if target == INTEGRATE:
            struct.pack_into('<I', world, 0x118, 1)
        manager = bytearray(0x18)
        struct.pack_into('<4I', manager, 8, REFERENCES, int(bool(refs)), 0, 0xffffffff)
        component_pool = bytearray(0x4c)
        struct.pack_into('<I', component_pool, 0x3c, int(owned_component))
        struct.pack_into('<I', component_pool, 0x44, COMPONENT_DATA)
        reference_address = REF_RESERVED if name.endswith('_reserved') else BODY
        banks = {0x4ecbd0: words(POOL), 0x52be48: words(WORLD), 0x52be44: words(COUNT),
            0x52d880: words(MANAGER), 0x52be5c: words(COMPONENTS if owned_component else 0),
            0x48b873: bytes((busy,)), 0x56dfcc: bytes((dirty,)), 0x556588: b'\x01', 0x5565ac: words(0x20),
            POOL: pool, HEADERS: header, OBJECT: object_data, WORLD: world,
            COLLISION_CONSTANTS: words(0x3f800000, 0x42690000, 0x3f000000, 0xc0400000),
            0x48c974: words(PROFILER, PROFILER + (0x24 if name == 'profiled_world_step' else 0)),
            PROFILER: bytes([0xcc]) * 0x24, ISLAND_ROWS: words(ISLAND_ROWS + 0x14),
            MANAGER: manager, REFERENCES: words(reference_address),
            reference_address: struct.pack('<IHH', REF_VTABLE, 0, refs),
            COUNT: words(int(bool(active))), COMPONENTS: component_pool,
            COMPONENT_DATA: words(0, 0, 0xa1210000), SP - 512: seed_stack(serial)}
        if not busy:
            primary = name in {'healthy_primary_level_zero', 'healthy_primary_level_one',
                'pressure_level_two', 'pressure_level_three_allocated'}
            emergency = name.endswith('_emergency')
            banks.update({0x486058: words(100), 0x48606c: words(HV_POOL if primary else 0,
                HV_EMERGENCY if emergency else 0, 0), 0x51df54: words(HV_CLOCK),
                HV_CLOCK: words(0, 0, 105), HV_EMERGENCY: words(*([0] * 8), 1)})
            if primary:
                counters = bytearray(0x90)
                total = {'healthy_primary_level_zero': 1024, 'healthy_primary_level_one': 42000,
                    'pressure_level_two': 48000, 'pressure_level_three_allocated': 132}[name]
                struct.pack_into('<I', counters, 0x44, total)
                struct.pack_into('<I', counters, 0, 100 if target == PRESSURE_TRIM else 0)
                banks[HV_POOL + 0x6c] = words(*([16] * 16))
                banks[HV_POOL + 0xf0340] = counters
        if target == PREPARE_RETURN:
            occupied = name != 'complete_quiescent_no_objects'
            banks.update({0x52d68c: words(PRIMARY), 0x52d690: words(SECONDARY), 0x48b870: b'\x01',
                0x48b864: words(serial), PRIMARY: pool_data(image, PRIMARY, 0x4638a4, 0xa0, 4, occupied, serial),
                SECONDARY: pool_data(image, SECONDARY, 0x463894, 0x40, 4, occupied, serial)})
        row = make_row(serial, name, WRITER_CALLER, target, banks, mode='prepare')
        row['before_fp'][0] = (0x027f, 0x0e7f, 0x007f, 0x067f)[serial % 4]
        row['source_resets_control'] = target == PREPARE_RETURN
        rows.append(row)
    rows.extend(queued_cases(rows))
    for occupied, poison, depth in ((True, 0, 0), (True, 1, 3), (True, 2, 0xffffffff), (False, 0, 1)):
        serial = len(rows)
        stack = seed_stack(serial)
        stack[512:528] = words(0x71550100 | serial, 0xa673243c, PREPARE_RETURN, 0)
        banks = {0x52d68c: words(PRIMARY), 0x52d690: words(SECONDARY), 0x48b870: b'\x01',
            0x48b864: words(depth), SP - 512: stack,
            PRIMARY: pool_data(image, PRIMARY, 0x4638a4, 0xa0, 4 | (8 if poison & 1 else 0), occupied, serial),
            SECONDARY: pool_data(image, SECONDARY, 0x463894, 0x40, 4 | (8 if poison & 2 else 0), occupied, serial)}
        rows.append(make_row(serial, f'reset_both_{occupied}_{poison}', RESUME, PREPARE_RETURN,
            banks, mode='resume'))
    for status in (0, 1, 0x21, 0x463f, 0x0441):
        serial = len(rows)
        stack = seed_stack(serial)
        row = make_row(serial, f'clear_status_{status:x}', 0x1cb8bf, 0x1cb8c4,
            {SP - 512: stack}, mode='clear')
        row['before_fp'][1] = status
        rows.append(row)
    return rows


def queued_cases(rows):
    base = next(row for row in rows if row['name'] == 'complete_populated_objects')
    variants = (
        ('queued_held_and_wrap', ((2, False), (0, False), (0xffff, False)), None, PREPARE_RETURN),
        ('queued_reserved_last_reference', ((1, False),), REF_RESERVED, PREPARE_RETURN),
        ('queued_base_destructor', ((1, False),), None, PREPARE_RETURN),
        ('queued_inactive_island', ((4, True), (2, False)), None, PREPARE_RETURN),
        ('queued_negative_count', (), None, PREPARE_RETURN),
        ('queued_active_island', ((3, True),), None, DEACTIVATE_ACTION_ISLAND),
        ('queued_foreign_destructor', ((1, False),), None, REF_DESTROY),
    )
    result = []
    for name, actions, reserved, target in variants:
        row = copy.deepcopy(base)
        banks = {bank['address']: bytearray.fromhex(bank['before']) for bank in row['banks']}
        bodies = [FIRST_ACTION + index * 0x80 if not reserved else reserved for index in range(len(actions))]
        count = len(actions) if actions else 0xffffffff
        struct.pack_into('<II', banks[WORLD], 0x108, ACTION_QUEUE if actions else 0, count)
        if actions:
            banks[ACTION_QUEUE] = words(*bodies)
        for address, (refs, has_island) in zip(bodies, actions, strict=True):
            body = bytearray(0x50)
            struct.pack_into('<I', body, 0, REF_VTABLE if target == REF_DESTROY else BASE_REF_VTABLE)
            struct.pack_into('<H', body, 6, refs)
            if has_island:
                struct.pack_into('<I', body, 0x44, ACTION_ISLAND)
                island = bytearray(0x40)
                island[0x29] = int(target == DEACTIVATE_ACTION_ISLAND)
                banks[ACTION_ISLAND] = island
            banks[address] = body
        row.update(id=len(rows) + len(result), name=name, return_pc=target,
            source_resets_control=target == PREPARE_RETURN, queued_actions=list(zip(bodies, (refs for refs, _ in actions))),
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())])
        result.append(row)
    return result


def seed_stack(serial):
    return bytearray((n * 7 + serial * 19) & 255 for n in range(540))


def make_row(serial, name, entry, target, banks, *, mode):
    return dict(id=serial, name=name, entry=entry, gameplay_entry={'resume': RESUME, 'clear': CLEAR,
        'prepare': ENTRY}[mode], return_pc=target,
        gp=[0xa9246037, 0x91fd241b, 0x48eb12a5, 0x86723900, SP, 0x71d0c005, 0x2f8028ba, 0xba042806],
        eflags=0x202, before_fp=[0x027f, 0, 0x1fa0], live_x87=[], mode=mode,
        banks=[dict(address=address, before=bytes(contents).hex()) for address, contents in sorted(banks.items())])


def comparison_rows(image, scratch, inputs):
    def capture(picks, target, label):
        return {row['id']: row for row in physical(scratch,
            [dict(row, return_pc=target) for row in copy.deepcopy(picks)], label)}
    entry = capture([row for row in inputs if row['mode'] == 'prepare'], ENTRY, 'actual-first-prepare-callback')
    entry.update(capture([row for row in inputs if row['mode'] == 'clear'], CLEAR, 'actual-checkpoint-clear-entry'))
    observed = physical(scratch, copy.deepcopy(inputs), 'original-checkpoint-physics-boundaries')
    results = []
    for row in observed:
        first = entry.get(row['id'])
        initial = abi(first) if first else dict(gp=row['gp'], fp=row['before_fp'], eflags=row['eflags'],
            xmm=[[0x6b000000 + row['id'] * 37 + n * 4 + k for k in range(4)] for n in range(8)])
        assert row['completed'] and (first is None or first['completed'])
        banks = {bank['address']: dict(bank) for bank in row['banks']}
        writes = row['writes']
        if first:
            for bank in first['banks']:
                banks[bank['address']]['before'] = bank['after']
            writes = writes[len(first['writes']):]
            assert writes[0]['instruction'] == (CLEAR if row['mode'] == 'clear' else ENTRY)
        else:
            assert [store['instruction'] for store in writes if store['instruction'] in (0x1cc0f6, 0x1cc101)] == [
                0x1cc0f6, 0x1cc101]
            assert len([store for store in writes if store['instruction'] == 0x16e669]) == 64
            assert [store['instruction'] for store in writes[-2:]] == [0x1cc106, 0x1cc125]
        full_callback = row['return_pc'] == PREPARE_RETURN and row['mode'] == 'prepare'
        if full_callback or row['return_pc'] in (INTEGRATE, COLLISION_LISTENERS, ISLAND_COLLISION):
            assert all(pc in row['executed_sites'] for pc in (CONTROL, 0x1cb8a5, WORLD_STEP, 0x31b1a9, COLLIDE))
        if full_callback or row['return_pc'] == INTEGRATE:
            assert 0x319f8d in row['executed_sites'] and 0x322940 in row['executed_sites']
        if full_callback:
            assert all(pc in row['executed_sites'] for pc in (INTEGRATE, 0x31a24f, 0x3228b4,
                0x3161f0, 0x31d400, 0x1cb8aa, 0x1cb8bf, CLEAR, 0x1cc0f6, 0x1cc101, 0x1cc12b))
            assert bytes.fromhex(banks[0x48b870]['after']) == b'\0'
            assert row['after_fp'][0] == 0x027f
            assert len([store for store in writes if store['instruction'] == 0x16e669]) == 64
        assert [pc for pc, _ in row['timestamps']] == ([0x319d6c, 0x319f3d, 0x319f76]
            if row['name'] == 'profiled_world_step' else [])
        if 'last_reference_' in row['name']:
            assert CACHE_RANGE in row['executed_sites']
            assert (0x282047 in row['executed_sites']) == row['name'].endswith('_reserved')
        if row['name'].startswith('dirty_object_'):
            assert DIRTY in row['executed_sites'] and 0x282fc9 in row['executed_sites']
        if row['name'].startswith(('healthy', 'pressure_level')):
            assert PRESSURE_LEVEL in row['executed_sites']
            assert (0x149897 in row['executed_sites']) == row['name'].startswith('healthy')
            assert (POOL_USAGE in row['executed_sites']) == (row['name'] in {
                'healthy_primary_level_zero', 'healthy_primary_level_one', 'pressure_level_two'})
        if row['name'].startswith('queued_'):
            assert all(pc in row['executed_sites'] for pc in (0x31a04f, ADDED_ACTIONS))
            if full_callback:
                assert [store['instruction'] for store in writes if store['address'] == WORLD + 0x10c] == [
                    0x316efd, 0x31a05a]
                for address, count in row['queued_actions']:
                    actual = struct.unpack_from('<H', bytes.fromhex(banks[address]['after']), 6)[0]
                    assert actual == (1 if address == REF_RESERVED else (count - 1) & 0xffff)
                assert (BASE_DESTRUCTOR in row['executed_sites']) == (row['name'] == 'queued_base_destructor')
            if row['name'] == 'queued_active_island':
                assert 0x316ebb in row['executed_sites'] and 0x316ec9 not in row['executed_sites']
            if row['name'] == 'queued_foreign_destructor':
                assert 0x316eef in row['executed_sites'] and 0x316efd not in row['executed_sites']
        for address, length in ((0x46a18c, 4), (0x4500b8, 4), (REF_VTABLE, 4), (BASE_REF_VTABLE, 4),
                (0x456910, 4), (0x46a134, 20)):
            raw = image.read(address, length).hex()
            banks[address] = dict(address=address, before=raw, after=raw)
        results.append(dict(name=row['name'], start=initial, end=abi(row), mode=row['mode'],
            target=row['return_pc'] if row['mode'] == 'prepare' and not full_callback else None,
            full_callback=full_callback, writes=writes,
            timestamps=row['timestamps'], banks=list(banks.values())))
    return results


def clone_maintenance_rows(image, scratch, inputs):
    profiles = {row['name']: row for row in inputs}
    cases = []
    for sites, target, names in (
        (CLONE_PRESSURE, PRESSURE, ('healthy_no_primary_pool', 'healthy_primary_level_zero',
                                  'healthy_primary_level_one', 'empty_owns_gate')),
        (CLONE_DIRTY, DIRTY, ('dirty_object_disabled', 'dirty_object_reentrant')),
    ):
        for site in sites:
            for name in names:
                cases.append(dict(copy.deepcopy(profiles[name]), id=len(cases), mode='clone', entry=site,
                                  gameplay_entry=site, return_pc=target, name=f'clone_{site:x}_{name}'))
    entries = physical(scratch, copy.deepcopy(cases), 'actual-clone-physics-entry-frames')
    returns = physical(scratch, [dict(row, return_pc=row['entry'] + 5) for row in copy.deepcopy(cases)],
                       'actual-clone-physics-returns')
    results = []
    for spec, entry, end in zip(cases, entries, returns, strict=True):
        assert entry['completed'] and end['completed']
        stack_frame = entry['writes'][-1]
        assert (stack_frame['instruction'], stack_frame['address'], stack_frame['written']) == (
            spec['entry'], entry['boundary_gp'][4], words(spec['entry'] + 5).hex()), stack_frame
        assert (0x149897 if spec['return_pc'] == PRESSURE else 0x282fc9) in end['executed_sites']
        before = {bank['address']: bank['after'] for bank in entry['banks']}
        stack = bytes.fromhex(before[SP - 512])
        assert stack[508:512] == words(spec['entry'] + 5)
        banks = [dict(bank, before=before[bank['address']]) for bank in end['banks']]
        for address, length in ((0x456910, 4), (0x46a134, 20)):
            raw = image.read(address, length).hex()
            banks.append(dict(address=address, before=raw, after=raw))
        results.append(dict(name=spec['name'], start=abi(entry), end=abi(end), mode='clone',
            call_site=spec['entry'], callee=spec['return_pc'], target=None, full_callback=False,
            writes=end['writes'][len(entry['writes']):], timestamps=[], banks=banks))
    return results


DRIVER = CPP[:CPP.index('int main(')].replace(
    'native_campaign_save_pending_tu15.hpp', 'native_campaign_checkpoint_prepare_physics_tu15.hpp') + r'''
#include "campaign/ai/native_campaign_checkpoint_fp_tu15.hpp"
int main(int argc,char **argv) try {
    if (argc!=2) return 2;
    std::ifstream input(argv[1]);
    const auto rows=Json::parse(input);
    for (const auto &row:rows) try {
        Memory memory;
        for(const auto &bank:row.at("banks"))
            memory.banks.emplace(bank.at("address"),bytes(bank.at("before")));
        SourcePhysicsWorldRuntimeAbi state{};
        load(state,row.at("start"));
        std::vector<SourcePhysicsContactRecordStore> stores;
        const SourcePhysicsContactRecordObserver observe=[&](const auto &store){stores.push_back(store);};
        bool boundary=false;
        std::uint32_t pc{};
        unsigned stamp=0;
        struct Child {};
        SourcePhysicsWorldRuntimeServices services;
        services.instruction=[&](auto at){pc=at;};
        services.timestamp_counter=[&] {
            const auto &sample=row.at("timestamps").at(stamp++);
            check(sample[0]==pc,"physical profiler timestamp site");
            return sample[1].get<std::uint64_t>();
        };
        services.required_owner=[&](auto &,auto call,auto &,const auto &){
            const auto target=row.at("target").get<std::uint32_t>();
            const std::map<std::uint32_t,std::uint32_t> sites{{0x319f90u,0x31b1b1u},
                {0x3228c0u,0x319f55u},{0x321e50u,0x319e4eu},
                {0x1d7ca0u,0x1cb79du},{0x2f7a20u,0x282055u},{0x1cd130u,0x149738u},{0x1ccbe0u,0x1497a8u},
                {0x316cd0u,0x316ebbu}};
            const auto instruction = row.at("name") == "queued_foreign_destructor" ? 0x316eefu : sites.at(target);
            check(!call.tail && call.target==target && call.instruction==instruction,"actual physics child");
            throw Child{};
        };
        try {
            if (row.at("mode") == "clone") {
                const SourcePhysicsContactRuntimeCall call{row.at("call_site"), row.at("callee"), false};
                const auto return_word = halo2::physics_step_detail::r(memory, state.gp[4], 4u);
                check(return_word == call.instruction + 5u, "clone captured frame " + std::to_string(return_word) +
                    " for " + std::to_string(call.instruction) + " at " + std::to_string(state.gp[4]));
                check(!native_tu15_clone_object_physics_maintenance(memory,
                    {call.instruction, call.target, true}, state, *state.floating_point, services, observe),
                    "refuse tail entry");
                if (call.target == 0x282c10u) {
                    auto &active = memory.banks.at(0x56dfccu).at(0);
                    auto &busy = memory.banks.at(0x48b873u).at(0);
                    const auto original_active = active;
                    const auto original_busy = busy;
                    active = std::byte{1};
                    busy = std::byte{0};
                    check(!native_tu15_clone_object_physics_maintenance(memory, call, state,
                        *state.floating_point, services, observe) && stores.empty(), "keep active dirty owner");
                    active = original_active;
                    busy = original_busy;
                }
                check(native_tu15_clone_object_physics_maintenance(
                    memory, call, state, *state.floating_point, services, observe), "admit original clone caller");
            } else if (row.at("mode") == "resume")
                native_campaign_checkpoint_resume_prepare_physics_tu15(memory,state,*state.floating_point,services,observe);
            else if (row.at("mode") == "clear") {
                using namespace halo2::native_campaign_ai_behavior_score_detail;
                FpScope controls(*state.floating_point);
                Frame frame(memory,observe,services,SourcePhysicsContactImage::TitleUpdate15);
                frame.load(state);
                native_campaign_checkpoint_fp_tu15::clear(frame,0x1cb8c4u);
                state=frame.save();
            }
            else native_campaign_checkpoint_prepare_physics_tu15(memory,state,*state.floating_point,services,observe);
        } catch (const Child &) { boundary=true; }
        check(boundary==!row.at("target").is_null(),"physics handoff");
        check(stamp==row.at("timestamps").size(),"preserved actual profiler reads");
        compare(state,row.at("end"));
        const auto &written=row.at("writes");
        check(stores.size()==written.size(),"store count " + std::to_string(stores.size()) +
            " expected " + std::to_string(written.size()));
        for(std::size_t i=0;i<stores.size();++i)
            check(equal(stores[i],decode(written[i])),"ordered store " + std::to_string(i) + " wanted " +
                written[i].dump() + " got PC " + std::to_string(stores[i].instruction));
        for(const auto &bank:row.at("banks"))
            check(memory.banks.at(bank.at("address"))==bytes(bank.at("after")),"retained bank");
    } catch(const std::exception &error) {
        throw std::runtime_error(row.at("name").get<std::string>()+": "+error.what());
    }
    std::cout << rows.size() << " native checkpoint physics prepare routes matched.\n";
    return 0;
} catch(const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    source = ROOT / 'src/campaign/ai/native_campaign_checkpoint_prepare_physics_tu15.cpp'
    proof = (source, OBSERVER, Path(__file__).resolve(),
        ROOT / 'include/halo2/native_campaign_checkpoint_prepare_physics_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_checkpoint_fp_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_checkpoint_collision_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_checkpoint_integration_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_checkpoint_queued_actions_tu15.hpp',
        ROOT / 'src/physics/runtime/native_tu15_raw_x87_scope.hpp',
        ROOT / 'src/campaign/ai/native_campaign_checkpoint_pressure_tu15.hpp',
        ROOT / 'src/physics/runtime/native_tu15_world_pressure_2335b0.hpp',
        ROOT / 'src/physics/runtime/native_tu15_pool_pressure_metric.hpp',
        ROOT / 'src/physics/runtime/native_tu15_wake_world_frame.hpp',
        ROOT / 'include/halo2/detail/native_tu15_cache_reference_range.hpp',
        ROOT / 'src/physics/runtime/native_tu15_live_support_leaves.hpp',
        ROOT / 'src/physics/runtime/native_tu15_live_support_systems.hpp',
        ROOT / 'src/physics/runtime/native_tu15_object_scan.hpp',
        ROOT / 'include/halo2/native_tu15_object_scan_kernel.hpp',
        ROOT / 'tools/validate_native_campaign_checkpoint_copy_tu15.py',
        ROOT / 'tools/validate_native_campaign_save_pending_tu15.py',
        ROOT / 'tools/validate_native_campaign_ai_save_timer_tu15.py')
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    owners = reference(image, scratch)
    cases = make_cases(image)
    rows = comparison_rows(image, scratch, cases)
    clone_rows = clone_maintenance_rows(image, scratch, cases)
    rows.extend(clone_rows)
    fixture, driver = scratch / 'checkpoint-physics.json', scratch / 'checkpoint-physics.cpp'
    fixture.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        executable = scratch / f'prepare-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, source, '-o', executable])
        results[label] = run([executable, fixture])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_owners=owners,
        matched_first_callback_handoffs=[dict(case=row['name'], target=hex(row['target'])) for row in rows if row['target']],
        matched_both_pool_reset_returns=sum(row['mode'] == 'resume' for row in rows),
        matched_native_crt_control=sum(row['target'] in (INTEGRATE, COLLISION_LISTENERS, ISLAND_COLLISION)
            or row['full_callback'] for row in rows),
        matched_native_crt_clear=sum(row['mode'] == 'clear' for row in rows),
        matched_world_collision_returns=[row['name'] for row in rows if row['target'] == INTEGRATE or row['full_callback']],
        matched_full_callback_returns=[row['name'] for row in rows if row['full_callback']],
        matched_queued_action_returns=[row['name'] for row in rows if row['full_callback']
            and row['name'].startswith('queued_')],
        matched_profiler_timestamps=sum(len(row['timestamps']) for row in rows),
        matched_pressure_returns=[row['name'] for row in rows if row['name'].startswith('healthy')],
        matched_clone_maintenance_returns=[row['name'] for row in clone_rows],
        ordered_stores=sum(len(row['writes']) for row in rows), native_results=results, source_hashes=pins,
        owned_scratch=str(scratch), all_callback_branches=False, production_binding=False, retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
