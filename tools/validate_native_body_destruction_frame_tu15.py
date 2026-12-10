#!/usr/bin/env python3
"""Compare native deferred-body teardown up to its original motion destructor."""

import argparse
from collections import Counter
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import struct
import subprocess
from tempfile import TemporaryDirectory

from generate_physics_live_support_tu15 import complete_body
import native_body_destruction_replacements as production_binding
import native_body_deletion_listener_inputs_tu15 as listener_inputs
import native_havok_base_lock_inputs_tu15 as lock_inputs
import native_havok_primary_pool_inputs_tu15 as pool_inputs
from oracle_smg_firing_1_1 import Xbe, _Code
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN
from specialize_native_operands import specialize
from validate_native_vehicle_motion_prologue_tu15 import compare, original_execution
from validate_native_vehicle_wheel_offset_20e414 import ROOT, run


BODY_OWNERS = (0x31b610, 0x31b4b0)
ENTITY_OWNERS = (0x315fa0, 0x315400, 0xb4150, 0x31fd50)
RELEASE_OWNERS = (0x149e00, 0x233420)
POLICY_OWNERS = (0x1d9c80, 0x31e7f0)
SHAPE_OWNERS = (0x2e6000, 0x2e5cb0)
COLLECTION_SHAPE_OWNERS = (0x1cb060, 0x2e87d0, 0x1f3690, 0x306470)
COMPOUND_SHAPE_OWNERS = (0x1f3770, 0x1f37a0)
MOTION_WRAPPERS = (0x3235c0, 0x324870)
MOTION_DESTRUCTORS = (0x2f7a10, 0x3248a0)
OWNERS = (BODY_OWNERS + MOTION_WRAPPERS + ENTITY_OWNERS + RELEASE_OWNERS + POLICY_OWNERS + SHAPE_OWNERS +
          COLLECTION_SHAPE_OWNERS + COMPOUND_SHAPE_OWNERS + (listener_inputs.ENTRY,) + lock_inputs.ENTRY_POINTS)
TABLES = (0x41e458, 0x41e4d8, 0x41f360, 0x41f2e0, 0x41f1e0, 0x41f260)
TYPE_GETTERS = (0x31d520, 0x31e2f0, 0x2e8cf0, 0x31dd70, 0x31edf0, 0x31ede0)
ATTACHED_MOTION = 0x3161f0
FIXTURE = ROOT / 'tests/native_tu15_body_destruction_frame_tests.cpp'
PHANTOM_WORLD = ROOT / 'src/physics/physics_phantom_world_tu15_generated.cpp'
WORLD = ROOT / 'src/physics/runtime/physics_world_runtime_generated.cpp'
LIVE_SUPPORT = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'


def generate(image):
    for motion, (vtable, owner) in enumerate(zip(TABLES, TYPE_GETTERS, strict=True), 2):
        if image.read(owner, 6) != bytes((0xb8, motion, 0, 0, 0, 0xc3)) or struct.unpack('<I', image.read(vtable + 24, 4))[0] != owner:
            raise ValueError(f'TU1.5 motion type method {owner:x} differs')
    if image.read(ATTACHED_MOTION, 7) != bytes.fromhex('8b81c0000000c3'):
        raise ValueError('TU1.5 attached-motion owner differs')
    randoms = random.Random(0x31b610)
    caller, stack, body, thread = 0x100f000, 0x60000800, 0x60011000, 0x60024000
    cases = []
    for index in range(96):
        direct_motion = index >= 72
        entry = (MOTION_WRAPPERS if direct_motion else BODY_OWNERS)[index % 2]
        release = index // 2 % 2
        table = TABLES[index // 2 % len(TABLES)]
        embedded = 0x60012000
        nested = 0x60013000 if table in TABLES[-2:] and index // 12 % 2 else 0
        nested_table = TABLES[0] if index // 24 % 2 else TABLES[-1]
        tables = {address: image.read(address, 32) for address in (table, nested_table)}
        stop = 0x149e00 if not direct_motion or release else caller
        abi = dict(gp=[randoms.getrandbits(32) for _ in range(8)],
                   eflags=0x202 | (randoms.getrandbits(12) & 0xcd5), mxcsr=0x1f80 | (index % 4 << 13),
                   x87_control_word=0x27f | (index % 4 << 10), x87_status=0, x87_tag=0xffff, x87_values=[],
                   xmm_words=[[randoms.getrandbits(32) for _ in range(4)] for _ in range(8)], fs_base=thread + index % 16)
        abi['gp'][1] = embedded if direct_motion else body
        abi['gp'][4] = stack + index % 16
        banks = {stack & ~0xfff: bytearray(4096), body: bytearray(4096),
                 embedded: bytearray(4096), thread: bytearray(4096)} | tables
        struct.pack_into('<II', banks[stack & ~0xfff], abi['gp'][4] & 0xfff, caller,
                         (randoms.getrandbits(32) & ~1) | release)
        struct.pack_into('<I', banks[body], 0, 0x41e3c0)
        struct.pack_into('<I', banks[body], 0x3c, embedded)
        struct.pack_into('<I', banks[embedded], 0, table)
        struct.pack_into('<H', banks[embedded], 4, index % 32 + 0x80)
        struct.pack_into('<I', banks[embedded], 0xc0, nested)
        struct.pack_into('<I', banks[thread], abi['fs_base'] - thread, randoms.getrandbits(32))
        if nested:
            banks[nested] = bytearray(4096)
            struct.pack_into('<I', banks[nested], 0, nested_table)
            struct.pack_into('<H', banks[nested], 4, index % 32 + 0xc0)
        vtable = image.read(0x486080, 4)
        banks[0x486080] = vtable
        banks[0x48c938] = struct.pack('<I', 0x486080)
        banks[struct.unpack('<I', vtable)[0] + 20] = struct.pack('<I', 0x149e00)
        if image.read(struct.unpack('<I', vtable)[0] + 20, 4) != struct.pack('<I', 0x149e00):
            raise ValueError('TU1.5 motion release allocator owner differs')
        cases.append(dict(id=index, entry=entry, exit_entry=stop, return_address=caller, entry_abi=abi,
                          initial_banks=[dict(address=address, hex=raw.hex()) for address, raw in sorted(banks.items())]))
    return cases


def entity_fixtures(image, first_id):
    randoms = random.Random(0x315fa0)
    caller, stack, body, thread = 0x100f000, 0x60000800, 0x60011000, 0x60024000
    reserved, policy, shape = 0x80061000, 0x6003a000, 0x6003b000
    listeners, callback_records = 0x60060000, 0x60061000
    native_default, gameplay_listener = 0x41c354, 0x466c70
    if (image.read(native_default + 4, 4) != struct.pack('<I', 0x2e4d60) or
            image.read(gameplay_listener + 4, 4) != struct.pack('<I', 0x2815f0) or
            image.read(0x461970, 4) != struct.pack('<I', 0x1d9c80)):
        raise ValueError('Original entity callback tables differ')
    globals_data = {0x556588: bytes(1), 0x5565ac: bytes(4), 0x48c938: struct.pack('<I', 0x486080),
                    0x486080: image.read(0x486080, 4), 0x45f4e0: image.read(0x45f4e0, 4),
                    native_default: image.read(native_default, 12), gameplay_listener: image.read(gameplay_listener, 12),
                    0x461970: image.read(0x461970, 4), 0x41c3d0: image.read(0x41c3d0, 4)}
    result = []
    for index in range(120):
        entry = ENTITY_OWNERS[index % len(ENTITY_OWNERS)]
        mode = index // len(ENTITY_OWNERS)
        stop = caller
        abi = dict(gp=[randoms.getrandbits(32) for _ in range(8)],
                   eflags=0x202 | (randoms.getrandbits(12) & 0xcd5), mxcsr=0x1f80 | (index % 4 << 13),
                   x87_control_word=0x27f | (mode % 4 << 10), x87_status=0, x87_tag=0xffff, x87_values=[],
                   xmm_words=[[randoms.getrandbits(32) for _ in range(4)] for _ in range(8)], fs_base=thread + index % 16)
        abi['gp'][1] = body
        abi['gp'][4] = stack + index % 16
        retained = globals_data | {stack & ~0xfff: bytearray(4096), body: bytearray(4096),
                                   thread: bytearray(4096), reserved: bytearray(4096), policy: bytearray(4096),
                                   shape: bytearray(4096), listeners: bytearray(4096), callback_records: bytearray(4096)}
        struct.pack_into('<II', retained[stack & ~0xfff], abi['gp'][4] & 0xfff, caller, body)
        struct.pack_into('<I', retained[thread], abi['fs_base'] - thread, randoms.getrandbits(32))
        struct.pack_into('<H', retained[reserved], 6, 1)
        struct.pack_into('<IH', retained[policy], 0, 0x461970, 0x70)
        struct.pack_into('<IH', retained[shape], 0, 0x41c3d0, 0x80)
        struct.pack_into('<H', retained[policy], 6, 1 if mode == 9 else 2 + mode % 4)
        struct.pack_into('<H', retained[shape], 6, 1 if mode == 11 else 2 + mode % 4)
        struct.pack_into('<H', retained[body], 4, 0xa0 | (0x8000 if mode >= 26 else 0))
        struct.pack_into('<I', retained[body], 0x54, (0, policy, reserved)[mode % 3] if mode != 9 else policy)
        struct.pack_into('<I', retained[body], 0xc, (0, shape, reserved)[(mode // 3) % 3] if mode != 11 else shape)
        struct.pack_into('<I', retained[body], 0x38, (0x80000000, 0, 0x40000003)[mode % 3])
        for j, offset in enumerate((0x94, 0x88, 0x7c, 0x70, 0x60)):
            # Declared null arrays with both owned and borrowed capacity bits.
            struct.pack_into('<I', retained[body], offset + 8, 0x80000000 if (mode + j) % 3 == 0 else (mode + j))
        for j, offset in enumerate((0x7c, 0x88, 0x94)):
            count = (-1, 0, 3)[(mode + j) % 3]
            if count > 0:
                if mode == 23:
                    slot = gameplay_listener
                    stop = 0x2815f0 if j == 0 and entry in (0x315fa0, 0x31fd50) else stop
                else:
                    slot = native_default
                struct.pack_into('<III', retained[listeners], j*16, callback_records+j*16, 0, callback_records+j*16)
                struct.pack_into('<I', retained[callback_records], j*16 + (8 if j else 0), slot)
                struct.pack_into('<III', retained[body], offset, listeners+j*16, count, 0x80000003)
            else:
                struct.pack_into('<i', retained[body], offset+4, count)
        if mode == 9 and entry == 0x315fa0:
            stop = 0x1d9c80
        elif mode == 11 and entry in (0x315fa0, 0x315400):
            stop = struct.unpack('<I', image.read(0x41c3d0, 4))[0]
        elif mode >= 26 and entry != 0x31fd50:
            stop = 0x2e12a0
        result.append(dict(id=first_id+index, entry=entry, exit_entry=stop, return_address=caller, entry_abi=abi,
                           initial_banks=[dict(address=address, hex=raw.hex()) for address, raw in sorted(retained.items())]))
    return result


def fixed_heap_inputs(initialized, image):
    globals_page = 0x486000
    state = initialized | {globals_page: bytearray(initialized[globals_page]),
                           0x232000: image.read(0x232000, 4096)}
    # The early original selector chooses the fixed heap's virtual table.
    struct.pack_into('<I', state[globals_page], 0x64, 1)
    return state


def owned_body_fixtures(args, scratch, image, code, first_id, initialized, *, fixed_heap=False):
    allocate = pool_inputs.ALLOCATE
    pool_allocate = pool_inputs.POOL_ALLOCATE
    heap = pool_inputs.HEAP
    thread = 0x60024000
    capacities = (1, 2, 128, 129, 256, 512)
    allocation_owners = (allocate, pool_allocate)
    classes = (0x28, 0x29, 0x12)
    if fixed_heap:
        initialized = fixed_heap_inputs(initialized, image)
        allocation_owners = (allocate, 0x232d00, 0x232ad0, 0x232d30)
        classes += (0x12,)
    bindings = [(initialized, []) for _ in capacities]
    for phase, memory_class in enumerate(classes):
        requested = [(0xa0, 0xd0, capacity*4, 32)[phase] for capacity in capacities]
        before = [pool_inputs.fixture(i, allocate, state, (requested[i], memory_class), pool_inputs.ALLOCATOR)
                  for i, (state, _) in enumerate(bindings)]
        allocated = pool_inputs.hardware(scratch / f'body-allocate-{phase}', args.xbe, code, before,
                                         allocation_owners, (allocate,))
        for i, row in enumerate(allocated):
            _, previous = bindings[i]
            address = row['exit']['gp'][0]
            if not heap <= address or address + requested[i] > heap + len(initialized[heap]) or address in previous:
                raise ValueError(f'Original Havok block {i}/{phase} was not allocated inside the initialized heap')
            if fixed_heap and (0x232ad0 not in row['instructions'] or not heap + 0x30 <= address < heap + 0x15030):
                raise ValueError(f'Original Havok block {i}/{phase} missed the fixed heap')
            bindings[i] = pool_inputs.retained(row), previous + [address]
    all_blocks = []
    for i, (state, blocks) in enumerate(bindings):
        body, motion, array = blocks[:3]
        bank = state[heap]
        table = TABLES[i]
        start = body - heap
        struct.pack_into('<IHH', bank, start, 0x41e3c0, 0xa0, 1)
        struct.pack_into('<IHH', bank, motion - heap, table, 0xd0, 1)
        struct.pack_into('<I', bank, start+0x3c, motion)
        for offset in (0x60, 0x70, 0x7c, 0x88, 0x94, 0x30):
            struct.pack_into('<III', bank, start+offset, 0, 0, 0x80000000)
        struct.pack_into('<III', bank, start+0x94, array, 0, capacities[i])
        state[table] = image.read(table, 32)
        state[thread] = bytearray(4096)
        struct.pack_into('<I', state[thread], i, 0xffffffff)
        fixed_state = {}
        if fixed_heap:
            survivor = blocks[3]
            payload = bytes(range(32))
            bank[survivor - heap:survivor - heap + len(payload)] = payload
            fixed_state = dict(fixed_heap_releases=3, fixed_heap_survivor=survivor, fixed_heap_payload=payload.hex())
        row = pool_inputs.fixture(first_id+i, 0x31b610, state, (1,), body)
        row['entry_abi']['fs_base'] = thread+i
        row.update(fixed_state)
        all_blocks.append(row)
    return all_blocks, [count*4 for count in capacities]


SECONDARY_HEAP_BASE = 0x10002000
SECONDARY_HEAP_ADDRESS = pool_inputs.HEAP + 0x105410


def boot_secondary_heap(args, directory, image, code, states):
    globals_page = 0x51d000
    init_requests = []
    for index, seed in enumerate(states):
        state = seed | {0x486000: bytearray(seed[0x486000]), SECONDARY_HEAP_BASE: bytes(0x46000)}
        state[globals_page] = bytearray(image.read(globals_page, 4096))
        struct.pack_into('<I', state[globals_page], 0xf44, SECONDARY_HEAP_BASE)
        # The stock secondary constructor runs after the primary-pool selector.
        struct.pack_into('<I', state[0x486000], 0x64, 2)
        init_requests.append(pool_inputs.fixture(index, 0x149680, state))
    initialized = pool_inputs.hardware(directory, args.xbe, code, init_requests, (0x149680,))
    before = [pool_inputs.retained(row) for row in initialized]
    for state in before:
        expected = ((0x486070, SECONDARY_HEAP_ADDRESS), (SECONDARY_HEAP_ADDRESS, 0x46393c),
                    (SECONDARY_HEAP_ADDRESS + 0x18, SECONDARY_HEAP_BASE))
        if any(pool_inputs.read_word(address, state) != value for address, value in expected):
            raise ValueError('Original secondary heap boot did not publish its allocator and backing region')
    return before


def secondary_array_body_fixtures(args, scratch, image, code, fixed_seeds):
    sizes = (0x2004, 0x3000, 0x10000)
    secondary_base = SECONDARY_HEAP_BASE
    stack_page = pool_inputs.STACK & ~0xfff
    seeds = fixed_seeds[:len(sizes)]
    states = [{bank['address']: bytearray.fromhex(bank['hex']) for bank in seed['initial_banks']} for seed in seeds]
    before = boot_secondary_heap(args, scratch / 'secondary-heap-boot', image, code, states)
    blocks = [[] for _ in seeds]
    allocate = pool_inputs.ALLOCATE
    owners = (allocate, pool_inputs.POOL_ALLOCATE, 0x232d00, 0x232ad0, 0x232d30)
    for phase, widths in enumerate((sizes, (0x2010,) * len(seeds))):
        requests = [pool_inputs.fixture(i, allocate, state, (width, 0x12), pool_inputs.ALLOCATOR)
                    for i, (state, width) in enumerate(zip(before, widths, strict=True))]
        allocated = pool_inputs.hardware(scratch / f'secondary-heap-allocate-{phase}', args.xbe, code,
                                         requests, owners, (allocate,))
        for i, row in enumerate(allocated):
            address = row['exit']['gp'][0]
            if ({0x23340c, 0x149dcd, 0x232d00} - set(row['instructions']) or
                    not secondary_base <= address <= secondary_base + 0x452e8 - widths[i]):
                raise ValueError('Original oversized array missed primary rejection and secondary allocation')
            blocks[i].append(address)
        before = [pool_inputs.retained(row) for row in allocated]
    results = []
    for i, (seed, state) in enumerate(zip(seeds, before, strict=True)):
        stack = next(bank['hex'] for bank in seed['initial_banks'] if bank['address'] == stack_page)
        state[stack_page] = bytearray.fromhex(stack)
        body = seed['entry_abi']['gp'][1]
        array, survivor = blocks[i]
        struct.pack_into('<III', state[pool_inputs.HEAP], body - pool_inputs.HEAP + 0x94, array, 0, sizes[i] // 4)
        payload = bytes(range(32))
        offset = survivor - secondary_base
        state[secondary_base][offset:offset + len(payload)] = payload
        results.append(seed | dict(id=len(fixed_seeds) + i, fixed_heap_releases=2,
                                   secondary_heap_releases=1, secondary_heap=SECONDARY_HEAP_ADDRESS,
                                   secondary_heap_survivor=survivor, secondary_heap_payload=payload.hex(),
                                   initial_banks=[dict(address=address, hex=raw.hex())
                                                  for address, raw in sorted(state.items())]))
    return results, list(sizes)


def lock_name_fixtures(args, scratch, code, heaps):
    names = (('fixed', 37), ('primary', 128), ('secondary', 0x2004))
    allocate = lock_inputs.RAW_ALLOCATE
    owners = (allocate, lock_inputs.TAGGED_ALLOCATE, pool_inputs.POOL_ALLOCATE, 0x232aa0, 0x232ad0, 0x232d30)
    requests = [pool_inputs.fixture(i, allocate, heaps[heap], (size, 0x11), pool_inputs.ALLOCATOR)
                for i, (heap, size) in enumerate(names)]
    previous = pool_inputs.hardware(scratch / 'old-lock-names', args.xbe, code, requests, owners, (allocate,))
    fixtures = []
    for index, ((heap, size), old) in enumerate(zip(names, previous, strict=True)):
        for replacing in (False, True):
            retained, obj, _ = lock_inputs.declare_registry(
                index, pool_inputs.retained(old) if replacing else heaps[heap], replacing,
                old['exit']['gp'][0] if replacing else 0, 2)
            letters = b'ABCDEFGHIJKLMNOPQRSTUVWXYZ'
            name = (letters * (size // len(letters) + 1))[:size - 1] + b'\0'
            strings = retained[lock_inputs.STRINGS]
            strings[0xc0:0xc0 + len(name)] = name
            fixture = pool_inputs.fixture(len(fixtures), lock_inputs.LOCK, retained, (lock_inputs.STRINGS + 0xc0,), obj)
            fixtures.append(fixture | dict(lock_heap=heap, replacing=replacing, expected_text=name.hex(),
                                           raw_heap_releases=int(replacing and heap != 'primary')))
    return fixtures


def lock_table_growth_fixtures(args, scratch, code, heaps):
    capacities = (('fixed', 8), ('primary', 16), ('secondary', 2048))
    allocate = pool_inputs.ALLOCATE
    owners = (allocate, pool_inputs.POOL_ALLOCATE, 0x232d00, 0x232ad0, 0x232d30)
    requests = [pool_inputs.fixture(i, allocate, heaps[heap], (capacity * 8, 0x12), pool_inputs.ALLOCATOR)
                for i, (heap, capacity) in enumerate(capacities)]
    allocated = pool_inputs.hardware(scratch / 'old-owned-tables', args.xbe, code, requests, owners, (allocate,))
    fixtures = []
    for i, ((heap, capacity), row) in enumerate(zip(capacities, allocated, strict=True)):
        old_table = row['exit']['gp'][0]
        expected = {0x232d00} if heap == 'fixed' else {pool_inputs.POOL_ALLOCATE}
        secondary = heap == 'secondary'
        if secondary:
            expected |= {0x149dcd, 0x23340c, 0x232d00}
        if expected - set(row['instructions']) or not old_table:
            raise ValueError('Original World registry did not allocate its old table')
        count = capacity // 2
        banks, obj, _ = lock_inputs.declare_registry(i, pool_inputs.retained(row), False, 0, 0 if secondary else count)
        table = banks.pop(lock_inputs.TABLE)[:capacity * 8]
        base = SECONDARY_HEAP_BASE if secondary else pool_inputs.HEAP
        if secondary:
            table = bytearray(capacity * 8)
            for index in range(count):
                key = 0x61100000 + index * 16
                slot = lock_inputs.hash_slot(key, capacity - 1)
                struct.pack_into('<I', table, slot * 4, key)
                struct.pack_into('<I', table, (capacity + slot) * 4, lock_inputs.STRINGS + (index % 4) * 0x20)
        offset = old_table - base
        if not 0 <= offset <= len(banks[base]) - len(table):
            raise ValueError('Original registry table lies outside the boot-owned heap')
        banks[base][offset:offset + len(table)] = table
        struct.pack_into('<III', banks[lock_inputs.REGISTRY_OBJECT], 8, old_table, count, capacity - 1)
        fixture = pool_inputs.fixture(i, lock_inputs.LOCK, banks, (lock_inputs.STRINGS + 0xc0,), obj)
        fixtures.append(fixture | dict(lock_heap='primary' if secondary else heap, lock_table_heap=heap,
                                       old_lock_capacity=capacity, old_table=old_table,
                                       expected_text=b'new original registry name\0'.hex()))
    return fixtures


def fixed_lock_policy_fixtures(args, scratch, image, code, initialized):
    sizes = (0x50, 0x104, 0x214)
    state = fixed_heap_inputs(initialized, image)
    heap = pool_inputs.HEAP
    allocate = pool_inputs.ALLOCATE
    stages = ((allocate, sizes, 0x26, 0x232d00),
              (lock_inputs.RAW_ALLOCATE, (19, 21, 31), 0x11, 0x232aa0),
              (allocate, (32,) * len(sizes), 0x12, 0x232d00))
    states = [state] * len(sizes)
    blocks = [[] for _ in sizes]
    for phase, (entry, widths, memory_class, child) in enumerate(stages):
        seeds = [pool_inputs.fixture(i, entry, state, (width, memory_class), pool_inputs.ALLOCATOR)
                 for i, (state, width) in enumerate(zip(states, widths, strict=True))]
        allocated = pool_inputs.hardware(scratch / f'policy-storage-{phase}', args.xbe, code, seeds,
                                         (entry, child, 0x232ad0, 0x232d30), (entry,))
        states = [pool_inputs.retained(row) for row in allocated]
        for i, row in enumerate(allocated):
            address = row['exit']['gp'][0]
            if child not in row['instructions'] or not heap + 0x30 <= address < heap + 0x15030 or address in blocks[i]:
                raise ValueError('Original policy storage missed the fixed-heap allocator')
            blocks[i].append(address)
    fixtures = []
    for i, (state, (policy, name, survivor)) in enumerate(zip(states, blocks, strict=True)):
        bank = state[heap]
        struct.pack_into('<IHH', bank, policy - heap, 0x461970, sizes[i] | 0x8000, 1)
        bank[name - heap:name - heap + 8] = b'TU1.5\0\0\0'
        payload = bytes(range(32))
        bank[survivor - heap:survivor - heap + len(payload)] = payload
        state, _, _ = lock_inputs.declare_registry(i, state, True, name, i + 1, object_address=policy)
        row = pool_inputs.fixture(i, POLICY_OWNERS[0], state, (1,), policy)
        fixtures.append(row | dict(fixed_heap_releases=1, raw_heap_releases=1,
                                   fixed_heap_survivor=survivor, fixed_heap_payload=payload.hex(),
                                   surviving_lock_entries=i + 1))
    return fixtures


def fixed_transform_shape_fixtures(args, scratch, image, code, initialized, first_id):
    sizes = (0x50, 0x80, 0x228)
    allocate = pool_inputs.ALLOCATE
    state = fixed_heap_inputs(initialized, image)
    requests = [pool_inputs.fixture(i, allocate, state, (size, 0x22), pool_inputs.ALLOCATOR)
                for i, size in enumerate(sizes)]
    allocated = pool_inputs.hardware(scratch / 'fixed-shape-storage', args.xbe, code, requests,
                                     (allocate, 0x232d00, 0x232ad0, 0x232d30), (allocate,))
    fixtures = []
    for i, row in enumerate(allocated):
        shape = row['exit']['gp'][0]
        heap = pool_inputs.HEAP
        if 0x232ad0 not in row['instructions'] or not heap + 0x30 <= shape < heap + 0x15030:
            raise ValueError('Original transform shape allocation did not use the fixed heap')
        child = 0x80061000 if i == 1 else 0x600a0000
        thread = 0x60024000
        state, _, _ = lock_inputs.declare_registry(i, pool_inputs.retained(row), False, 0, 2, object_address=shape)
        state |= {thread: struct.pack('<I', 0xffffffff),
                  child: struct.pack('<IHH', 0x41d95c, 0, 3 if i == 0 else 1),
                  0x41d95c: image.read(0x41d95c, 4), 0x556588: bytes(1), 0x5565ac: bytes(4)}
        offset = shape - heap
        struct.pack_into('<IHH', state[heap], offset, 0x41c3d0, sizes[i], 1)
        struct.pack_into('<I', state[heap], offset + 0x30, child)
        fixture = pool_inputs.fixture(first_id + i, SHAPE_OWNERS[0], state, (1,), shape)
        fixture['entry_abi']['fs_base'] = thread
        fixtures.append(fixture | dict(fixed_heap_releases=1, shape_child=child, child_references=2 - i))
    return fixtures


def policy_fixtures(args, scratch, image, code, initialized, first_id):
    tables = (0x461970, 0x41eb6c)
    for table, entry in zip(tables, POLICY_OWNERS, strict=True):
        if image.read(table, 4) != struct.pack('<I', entry):
            raise ValueError('Original Havok policy vtable differs')
    sizes = (0x50, 0x78, 0x104, 0x214) * 4
    requests = [pool_inputs.fixture(i, pool_inputs.ALLOCATE, initialized, (size, 0x26), pool_inputs.ALLOCATOR)
                for i, size in enumerate(sizes)]
    bodies = pool_inputs.hardware(scratch / 'policy-storage', args.xbe, code, requests,
                                  (pool_inputs.ALLOCATE, pool_inputs.POOL_ALLOCATE), (pool_inputs.ALLOCATE,))
    requests = [pool_inputs.fixture(i, lock_inputs.RAW_ALLOCATE, pool_inputs.retained(row),
                                   (19 + i * 2, 0x11), pool_inputs.ALLOCATOR)
                for i, row in enumerate(bodies[8:])]
    names = pool_inputs.hardware(scratch / 'policy-lock-names', args.xbe, code, requests,
                                  lock_inputs.ALLOCATION_OWNERS, (lock_inputs.RAW_ALLOCATE,))
    fixtures = []
    for i, row in enumerate(bodies):
        address = row['exit']['gp'][0]
        registered = i >= 8
        state = pool_inputs.retained(names[i - 8] if registered else row)
        name = names[i - 8]['exit']['gp'][0] if registered else 0
        if registered and pool_inputs.read_word(name - 16, state) != 0x02345656:
            raise ValueError('Original policy name allocation lacks its Havok header')
        state, _, _ = lock_inputs.declare_registry(i, state, registered, name, i % 3 + 1, object_address=address)
        flags = sizes[i] | (0x8000 if registered else 0)
        struct.pack_into('<IHH', state[pool_inputs.HEAP], address - pool_inputs.HEAP, tables[i % 2], flags, 1)
        fixtures.append(pool_inputs.fixture(first_id + i, POLICY_OWNERS[i % 2], state, (i // 2 % 4,), address))
    return fixtures


def transform_shape_fixtures(args, scratch, image, code, initialized, first_id):
    if image.read(0x41c3d0, 4) != struct.pack('<I', SHAPE_OWNERS[0]) or image.read(0x41d95c, 4) != struct.pack('<I', 0x2e4d60):
        raise ValueError('Original transform shape and default child tables differ')
    sizes = (0x50, 0x80, 0xb0, 0x214, 0x228, 0x110) * 3
    requests = [pool_inputs.fixture(i, pool_inputs.ALLOCATE, initialized, (size, 0x22), pool_inputs.ALLOCATOR)
                for i, size in enumerate(sizes)]
    shapes = pool_inputs.hardware(scratch / 'transform-shape-storage', args.xbe, code, requests,
                                   (pool_inputs.ALLOCATE, pool_inputs.POOL_ALLOCATE), (pool_inputs.ALLOCATE,))
    fixtures = []
    for i, original in enumerate(shapes):
        address = original['exit']['gp'][0]
        child = 0x80061000 if i % 3 == 1 else 0x600a0000
        thread = 0x60024000
        state, _, _ = lock_inputs.declare_registry(i, pool_inputs.retained(original), False, 0, 2, object_address=address)
        state |= {thread: struct.pack('<I', 0xffffffff), child: struct.pack('<IHH', 0x41d95c, 0, 3 if i % 3 == 0 else 1),
                  0x41d95c: image.read(0x41d95c, 4), 0x556588: bytes(1), 0x5565ac: bytes(4)}
        flags = sizes[i] | (0x8000 if i % 2 else 0)
        relative = address - pool_inputs.HEAP
        struct.pack_into('<IHH', state[pool_inputs.HEAP], relative, 0x41c3d0, flags, 1)
        struct.pack_into('<I', state[pool_inputs.HEAP], relative + 0x30, child)
        entry = SHAPE_OWNERS[i >= 12]
        row = pool_inputs.fixture(first_id + i, entry, state, (i // 3,) if i < 12 else (), address)
        row['entry_abi']['fs_base'] = thread
        row['shape_disposed'] = i < 12 and bool(i // 3 & 1)
        fixtures.append(row)
    return fixtures


def collection_shape_fixtures(args, scratch, image, code, initialized, first_id):
    controller, listing = 0x461488, 0x461de0
    child_table = 0x41d95c
    for table, entry in ((controller, COLLECTION_SHAPE_OWNERS[0]), (listing, COLLECTION_SHAPE_OWNERS[2]), (child_table, 0x2e4d60)):
        if image.read(table, 4) != struct.pack('<I', entry):
            raise ValueError('Original controller or list shape table differs')
    sizes = (0x50,) * 8 + (0x50, 0x68, 0x100, 0x224) * 3
    requests = [pool_inputs.fixture(i, pool_inputs.ALLOCATE, initialized, (size, 0x22), pool_inputs.ALLOCATOR)
                for i, size in enumerate(sizes)]
    shape_allocations = pool_inputs.hardware(scratch / 'collection-shape-storage', args.xbe, code, requests,
                                              (pool_inputs.ALLOCATE, pool_inputs.POOL_ALLOCATE), (pool_inputs.ALLOCATE,))
    array_capacities = [4 if i % 4 == 0 else 68 for i in range(12)]
    requests = [pool_inputs.fixture(i, pool_inputs.ALLOCATE, pool_inputs.retained(shape_allocations[8 + i]),
                                   (array_capacities[i] * 8, 0x12), pool_inputs.ALLOCATOR)
                for i in range(0, 12, 2)]
    array_allocations = pool_inputs.hardware(scratch / 'collection-shape-arrays', args.xbe, code, requests,
                                              (pool_inputs.ALLOCATE, pool_inputs.POOL_ALLOCATE), (pool_inputs.ALLOCATE,))
    fixtures = []
    for i, shape in enumerate(shape_allocations):
        shape_address = shape['exit']['gp'][0]
        list_index = i - 8
        is_list = list_index >= 0
        owns_array = is_list and list_index % 2 == 0
        allocation = array_allocations[list_index // 2] if owns_array else shape
        state, _, _ = lock_inputs.declare_registry(i, pool_inputs.retained(allocation), False, 0, 2, object_address=shape_address)
        thread, child_base = 0x60024000, 0x600a0000
        state |= {thread: struct.pack('<I', 0xffffffff), child_table: image.read(child_table, 4)}
        parent = state[pool_inputs.HEAP]
        offset = shape_address - pool_inputs.HEAP
        flags = sizes[i] | (0x8000 if i % 2 else 0)
        struct.pack_into('<IHH', parent, offset, listing if is_list else controller, flags, 1)
        if is_list:
            is_wrapper = list_index < 8
            entry = COLLECTION_SHAPE_OWNERS[2 if is_wrapper else 3]
            count = (0, 1, 3)[list_index % 3]
            array = allocation['exit']['gp'][0] if owns_array else child_base + 0x4000
            capacity = array_capacities[list_index]
            if not owns_array:
                capacity |= 0x80000000
                state[array] = bytearray(32)
            struct.pack_into('<III', parent, offset + 0xc, array, count, capacity)
            array_bank, array_offset = (parent, array - pool_inputs.HEAP) if owns_array else (state[array], 0)
            for child_index in range(count):
                child = child_base + (child_index * 0x1000 if list_index < 6 or child_index != 2 else 0)
                if child not in state:
                    child_refs = 2 if child_index == 1 or (list_index >= 6 and count == 3 and child_index == 0) else 1
                    state[child] = struct.pack('<IHH', child_table, 0, child_refs)
                struct.pack_into('<II', array_bank, array_offset + child_index * 8, child, child_index * 11)
            disposing = list_index % 4
        else:
            is_wrapper = i < 4
            entry = COLLECTION_SHAPE_OWNERS[0 if is_wrapper else 1]
            struct.pack_into('<I', parent, offset + 0xc, child_base)
            state[child_base] = struct.pack('<IHH', child_table, 0, 1 if i % 2 else 3)
            disposing = i % 4
        row = pool_inputs.fixture(first_id + i, entry, state, (disposing,) if is_wrapper else (), shape_address)
        row['entry_abi']['fs_base'] = thread
        row['expected_shape_frees'] = int(is_wrapper and bool(disposing & 1)) + int(owns_array)
        fixtures.append(row)
    return fixtures


def compound_shape_fixtures(args, scratch, image, code, initialized, first_id):
    if image.read(0x461e98, 4) != struct.pack('<I', COMPOUND_SHAPE_OWNERS[0]) or image.read(0x41d95c, 4) != struct.pack('<I', 0x2e4d60):
        raise ValueError('Original compound shape or child table differs')
    sizes = (0x50, 0x78, 0xa0, 0x204) * 4
    requests = [pool_inputs.fixture(i, pool_inputs.ALLOCATE, initialized, (size, 0x22), pool_inputs.ALLOCATOR)
                for i, size in enumerate(sizes)]
    samples = pool_inputs.hardware(scratch / 'compound-shape-storage', args.xbe, code, requests,
                                    (pool_inputs.ALLOCATE, pool_inputs.POOL_ALLOCATE), (pool_inputs.ALLOCATE,))
    ord_a, ord_b, reserved = 0x600a0000, 0x600a1000, 0x80061000
    pairs = ((ord_a, ord_b, 2, 3), (ord_a, ord_b, 1, 1),
             (reserved, ord_b, 1, 1), (ord_a, reserved, 1, 1),
             (ord_a, ord_a, 2, 2), (reserved, reserved, 1, 1),
             (ord_a, ord_b, 2, 1), (ord_a, reserved, 3, 1))
    fixtures = []
    for i, sample in enumerate(samples):
        shape = sample['exit']['gp'][0]
        state, _, _ = lock_inputs.declare_registry(i, pool_inputs.retained(sample), False, 0, 2, object_address=shape)
        thread = 0x60024000
        first, second, first_refs, second_refs = pairs[i % len(pairs)]
        state |= {thread: struct.pack('<I', 0xffffffff), 0x41d95c: image.read(0x41d95c, 4),
                  0x461e98: image.read(0x461e98, 4),
                  0x556588: bytes(1), 0x5565ac: bytes(4),
                  first: struct.pack('<IHH', 0x41d95c, 0, first_refs),
                  second: struct.pack('<IHH', 0x41d95c, 0, second_refs)}
        offset = shape - pool_inputs.HEAP
        flags = sizes[i] | (0x8000 if i % 2 else 0)
        struct.pack_into('<IHH', state[pool_inputs.HEAP], offset, 0x461e98, flags, 1)
        struct.pack_into('<II', state[pool_inputs.HEAP], offset + 0xc, second, first)
        if i < 8:
            receiver, entry, arguments = shape, COMPOUND_SHAPE_OWNERS[0], (i // 2,)
        elif i < 12:
            receiver, entry, arguments = shape, COMPOUND_SHAPE_OWNERS[1], ()
        else:
            receiver, entry, arguments = lock_inputs.OBJECTS + 0x800, 0x315400, ()
            struct.pack_into('<IHH', state[lock_inputs.OBJECTS], 0x800, 0x41d840, 0x80, 1)
            struct.pack_into('<I', state[lock_inputs.OBJECTS], 0x80c, shape)
            struct.pack_into('<I', state[lock_inputs.OBJECTS], 0x838, 0x80000000)
        row = pool_inputs.fixture(first_id + i, entry, state, arguments, receiver)
        row['entry_abi']['fs_base'] = thread
        fixtures.append(row)
    return fixtures


def qualify(args, scratch):
    if sha256(args.xbe.read_bytes()).hexdigest() != NEW_PIN:
        raise ValueError('TU1.5 executable hash differs')
    sources = (PHANTOM_WORLD, WORLD, LIVE_SUPPORT, FIXTURE, Path(__file__).resolve(), Path(production_binding.__file__),
               Path(pool_inputs.__file__), ROOT / 'tools/specialize_native_operands.py',
               ROOT / 'tools/generate_phantom_world_tu15_20261011.py',
               ROOT / 'src/physics/runtime/native_tu15_body_destruction_frame.hpp',
               ROOT / 'src/physics/runtime/native_tu15_body_deletion_listener_frame.hpp', Path(listener_inputs.__file__),
               ROOT / 'src/physics/runtime/native_tu15_base_lock_frame.hpp', Path(lock_inputs.__file__),
               ROOT / 'src/physics/runtime/native_tu15_base_lock_growth_frame.hpp',
               ROOT / 'src/physics/runtime/native_tu15_sized_release_frame.hpp',
               ROOT / 'src/physics/runtime/native_tu15_wake_world_frame.hpp',
               ROOT / 'src/physics/runtime/native_tu15_raw_allocator_abi.hpp',
               ROOT / 'src/physics/runtime/native_tu15_pool_allocator_abi.hpp',
               ROOT / 'src/physics/runtime/native_tu15_array_allocator_abi.hpp',
               ROOT / 'src/physics/runtime/native_tu15_allocator_owner_dispatch.hpp')
    allocator_sources = tuple(ROOT / 'src/physics' / name for name in
                              ('native_tu15_raw_allocator.cpp', 'native_tu15_array_allocator.cpp'))
    sources += allocator_sources
    def source_hashes():
        return {str(path.relative_to(ROOT)): sha256(path.read_bytes()).hexdigest() for path in sources}
    hashes = source_hashes()
    image = Xbe(args.xbe)
    code = _Code(image, '.text')
    for entry, digest in {
            lock_inputs.GROW: '0e9696024bf19ad6e16483bb5ac58b7a26ce4f8bc8a8350a08b6cfc77ce5aa55',
            lock_inputs.FILL: '8ae619a7715dbb7cf103dbbb8c9d9ba7167598ae2180480cf338e1394fe076de',
    }.items():
        addresses = sorted(complete_body(code, entry).code)
        if sha256(b''.join(code.at(pc).bytes for pc in addresses)).hexdigest() != digest:
            raise ValueError(f'Original Havok registry growth owner {entry:x} differs')
    binary = scratch / 'body-destruction-tests'
    flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
             *(f'-I{path}' for path in (ROOT / 'include', ROOT / 'src', ROOT / 'tests'))]
    run([args.compiler, *flags, '-fsyntax-only', PHANTOM_WORLD], scratch)
    expected_live = set(production_binding.LIVE)
    expected_world = {actual for actual, _, _ in production_binding.WORLD.values()}
    bindings = {}
    for path, expected in ((WORLD, expected_world), (LIVE_SUPPORT, expected_live)):
        specialized, receipt = specialize(path.read_text())
        owners = [entry for entry in receipt['native_spatial_owners'] if entry in expected]
        if len(owners) != len(expected) or set(owners) != expected or specialized.count(production_binding.INCLUDE) != 1:
            raise ValueError(f'Native body destruction bindings differ in {path.name}')
        bindings[path.name] = dict(owners=owners, specialized_sha256=sha256(specialized.encode()).hexdigest())
        if path == LIVE_SUPPORT:
            if (not {'149bf0', '233160'}.issubset(receipt['native_raw_allocator_entries']) or
                    'halo2::native_allocator_owner_detail::dispatch(s,target,' not in specialized):
                raise ValueError('Production live-support registry allocator bindings differ')
        elif ('233250' not in receipt['native_pool_allocator_entries'] or
              '149da0' not in receipt['native_array_allocator_entries']):
            raise ValueError('Production World registry allocator bindings differ')
        if path == WORLD or args.full_live_support_syntax:
            source = scratch / path.name
            source.write_text(specialized)
            run([args.compiler, *flags, '-fsyntax-only', source], scratch)
    run([args.compiler, *flags, FIXTURE, *allocator_sources, '-o', binary], scratch)
    rows = generate(image)
    rows.extend(entity_fixtures(image, len(rows)))
    gameplay_listeners = listener_inputs.listener_fixtures(image, len(rows))
    rows.extend(gameplay_listeners)
    initialized, boot = pool_inputs.initialize(scratch / 'body-pool-bootstrap', args.xbe, image, code)
    owned, array_sizes = owned_body_fixtures(args, scratch, image, code, len(rows), initialized)
    owned_start = len(rows)
    rows.extend(owned)
    lock_start = len(rows)
    locks = lock_inputs.fixtures(args, scratch, image, code, initialized, lock_start)
    rows.extend(locks)
    allocation_start = next(row['id'] for row in locks if row.get('compose_allocation'))
    growth_start = next(row['id'] for row in locks if row.get('grow_registry'))
    policy_start = len(rows)
    policies = policy_fixtures(args, scratch, image, code, initialized, policy_start)
    rows.extend(policies)
    shape_start = len(rows)
    shapes = transform_shape_fixtures(args, scratch, image, code, initialized, shape_start)
    rows.extend(shapes)
    collection_start = len(rows)
    collections = collection_shape_fixtures(args, scratch, image, code, initialized, collection_start)
    rows.extend(collections)
    compound_start = len(rows)
    compounds = compound_shape_fixtures(args, scratch, image, code, initialized, compound_start)
    rows.extend(compounds)
    result = subprocess.run([binary], input=json.dumps(rows), text=True, capture_output=True, cwd=scratch)
    if result.returncode:
        raise ValueError(f'Native body-destruction test failed: {result.stderr[-3500:]}')
    native = json.loads(result.stdout)
    sites = set().union(*(complete_body(code, entry).code for entry in (*OWNERS, *MOTION_DESTRUCTORS, *TYPE_GETTERS,
                                                                      ATTACHED_MOTION, 0x283450, 0x2e4d60, *lock_inputs.CALL_GRAPH,
                                                                      *lock_inputs.GROWTH_ALLOCATION_OWNERS)))
    original = original_execution(native, OWNERS, sites, scratch, args.xbe)
    covered = set().union(*(set(row['instructions']) for row in original['cases']))
    # The existing native allocator adapters require the ordinary production
    # cursor. Retain exact instruction comparisons for the full trace cohort.
    traced = original | {'cases': original['cases'][:allocation_start]}
    comparison = compare(native[:allocation_start], traced, set(), set(OWNERS))
    allocated = original | {'cases': original['cases'][allocation_start:growth_start]}
    allocation_comparison = compare(native[allocation_start:growth_start], allocated, set(), set())
    grown = original | {'cases': original['cases'][growth_start:policy_start]}
    growth_comparison = compare(native[growth_start:policy_start], grown, set(), set())
    retired = original | {'cases': original['cases'][policy_start:shape_start]}
    policy_comparison = compare(native[policy_start:shape_start], retired, set(), set(POLICY_OWNERS))
    policy_frees = sum(store['instruction'] == 0x233470 for row in retired['cases'] for store in row['writes'])
    if policy_frees != 16:
        raise ValueError('Policy destruction did not reclaim all eight policies and eight tagged names')
    shape_oracle = original | {'cases': original['cases'][shape_start:collection_start]}
    shape_comparison = compare(native[shape_start:collection_start], shape_oracle, set(), set(SHAPE_OWNERS))
    shape_frees = sum(store['instruction'] == 0x233470 for row in shape_oracle['cases'] for store in row['writes'])
    kept_children = sum(0x2e5cf7 in row['instructions'] for row in shape_oracle['cases'])
    deleted_children = sum(0x2e4d60 in row['instructions'] for row in shape_oracle['cases'])
    if shape_frees != sum(row['shape_disposed'] for row in shapes) or kept_children != 6 or deleted_children != 6:
        raise ValueError('Transform shape fixtures lost a child-reference or pool-release path')
    collection_oracle = original | {'cases': original['cases'][collection_start:compound_start]}
    collection_comparison = compare(native[collection_start:compound_start], collection_oracle, set(), set(COLLECTION_SHAPE_OWNERS))
    collection_frees = sum(store['instruction'] == 0x233470 for row in collection_oracle['cases'] for store in row['writes'])
    collection_children = sum(0x2e4d60 == pc for row in collection_oracle['cases'] for pc in row['instructions'])
    if collection_frees != sum(row['expected_shape_frees'] for row in collections) or not collection_children:
        raise ValueError('Controller and list shapes lost child cleanup or real pool reclamation')
    compound_oracle = original | {'cases': original['cases'][compound_start:]}
    compound_comparison = compare(native[compound_start:], compound_oracle, set(), set(COMPOUND_SHAPE_OWNERS) | {0x315400})
    compound_frees = sum(store['instruction'] == 0x233470 for row in compound_oracle['cases'] for store in row['writes'])
    compound_children = Counter(f'{pc:x}' for row in compound_oracle['cases'] for pc in row['instructions']
                                if pc in (0x1f37c4, 0x1f37ef, 0x2e4d60))
    if compound_frees != 8 or len(compound_children) != 3:
        raise ValueError('Compound shapes lost reserved references, child cleanup or real pool reclamation')
    gameplay_results = [row for row in original['cases'] if row['entry'] == listener_inputs.ENTRY]
    if len(gameplay_results) != len(gameplay_listeners):
        raise ValueError('Game entity listener comparison lost cases')
    pool_frees = sum(store['instruction'] == 0x233470 for row in original['cases'][owned_start:lock_start]
                     for store in row['writes'])
    if pool_frees != len(owned)*3:
        raise ValueError('Composed body destruction did not release the original object, motion, and array blocks')
    if source_hashes() != hashes:
        raise ValueError('Native body-destruction inputs changed during qualification')
    return comparison | dict(cases=len(rows), ordered_stores=sum(len(row['writes']) for row in original['cases']),
                             fully_traced_cases=len(rows) - (policy_start - allocation_start), compiler=args.compiler,
                             covered_sites=len(covered), original_owner_sites=len(sites),
                             body_entries=dict(Counter(f'{row["entry"]:x}' for row in native)),
                             production_phantom_syntax_checked=True, production_world_syntax_checked=True,
                             production_live_support_syntax_checked=args.full_live_support_syntax, production_bindings=bindings,
                             gameplay_listener=dict(cases=len(gameplay_results),
                                                    continuations=dict(Counter(f'{row["exit_entry"]:x}' for row in gameplay_results)),
                                                    ordered_stores=sum(len(row['writes']) for row in gameplay_results)),
                             initialized_pool=boot | {'composed_body_returns': len(owned), 'real_frees': pool_frees,
                                                     'array_sizes': array_sizes},
                             base_lock=lock_inputs.summarize(original['cases'][lock_start:allocation_start]),
                             base_lock_allocation=allocation_comparison | lock_inputs.summarize_allocation(
                                 native[allocation_start:growth_start], allocated['cases']),
                             base_lock_growth=growth_comparison | lock_inputs.summarize_growth(
                                 native[growth_start:policy_start], grown['cases']),
                             body_policies=policy_comparison | {'real_pool_frees': policy_frees},
                             transform_shapes=shape_comparison | {'real_pool_frees': shape_frees,
                                                                  'reserved_child_restores': kept_children,
                                                                  'default_child_destructors': deleted_children},
                             collection_shapes=collection_comparison | {'real_pool_frees': collection_frees,
                                                                        'default_child_destructors': collection_children},
                             compound_shapes=compound_comparison | {'real_pool_frees': compound_frees,
                                                                    'child_sites': dict(compound_children),
                                                                    'world_object_returns': 4},
                             source_sha256=hashes, owned_scratch=str(scratch),
                             scope='Deferred body, motion, base entity and World class destruction, including original-pool returns.',
                             retained_large_artifacts=[])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--xbe', type=Path, default=NEW_DEFAULT)
    parser.add_argument('--full-live-support-syntax', action='store_true')
    parser.add_argument('--report', required=True, type=Path)
    args = parser.parse_args()
    with TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH'], prefix='body-destruction-') as directory:
        report = qualify(args, Path(directory))
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(f'PASS: {report["cases"]} original deferred-body destruction comparisons')


if __name__ == '__main__':
    main()
