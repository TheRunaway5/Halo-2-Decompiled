"""Retained inputs for the original gameplay entity deletion listener."""

import random
import struct

import native_havok_primary_pool_inputs_tu15 as pool_inputs


ENTRY = 0x2815f0
ACTUAL_TABLE = 0x466c70
BODY = 0x60011000
LISTENER = 0x60034000
PROPERTY_ROWS = 0x60038000
QUEUE = 0x60040000
COMPONENT_POOL = 0x60044000
COMPONENT_ROWS = 0x60048000


def listener_fixtures(image, first_id):
    if image.read(ACTUAL_TABLE + 4, 4) != struct.pack('<I', ENTRY):
        raise ValueError('TU1.5 gameplay deletion listener vtable differs')
    randoms = random.Random(ENTRY)
    rows = []
    for index in range(48):
        mode = index % 12
        queue_active = mode in (2, 3, 4, 5, 6, 8)
        queue_count = {2: 0, 3: 1, 4: 2, 5: 3, 6: 0, 8: 3}.get(mode, 0)
        capacity = 0x80000000 | {5: 3, 6: 0}.get(mode, 6)
        properties = {
            1: -1, 3: [(0x2001, 0xffffffff)], 4: [(7, 10), (8, 11), (0x2001, 3)],
            7: [(0x2001, 3), (0x2000, 1)], 8: [(0x2000, 1), (0x2002, 10)],
            9: [(0x2001, 3)], 10: [(0x2001, 0x80000003)], 11: [(0x2001, 0)],
        }.get(mode, [])
        component_index = 3 if mode in (4, 7, 9, 10) else 0
        component_flag = 0x20 if mode in (1, 4, 7, 9, 10, 11) else 0
        component_count = 2 if mode in (7, 10) else -1 if mode == 9 else 0
        banks = {address: bytearray(4096) for address in (BODY, LISTENER, PROPERTY_ROWS, QUEUE, COMPONENT_POOL, COMPONENT_ROWS)}
        banks[ACTUAL_TABLE] = image.read(ACTUAL_TABLE, 20)
        banks[0x52be5c] = struct.pack('<I', COMPONENT_POOL)
        struct.pack_into('<H', banks[BODY], 6, 0xffff if mode == 8 else index + 19)
        property_count = properties if isinstance(properties, int) else len(properties)
        struct.pack_into('<Ii', banks[BODY], 0x30, PROPERTY_ROWS, property_count)
        if isinstance(properties, list):
            for i, (key, value) in enumerate(properties):
                struct.pack_into('<II', banks[PROPERTY_ROWS], i*8, key, value)
        struct.pack_into('<I', banks[LISTENER], 0, ACTUAL_TABLE)
        struct.pack_into('<III', banks[LISTENER], 8, QUEUE, queue_count, capacity)
        struct.pack_into('<B', banks[LISTENER], 0x18, queue_active)
        struct.pack_into('<I', banks[COMPONENT_POOL], 0x44, COMPONENT_ROWS)
        component_offset = component_index*0xa0
        struct.pack_into('<I', banks[COMPONENT_ROWS], component_offset+4, component_flag)
        struct.pack_into('<i', banks[COMPONENT_ROWS], component_offset+0x74, component_count)
        row = pool_inputs.fixture(first_id+index, ENTRY, banks, (BODY,), LISTENER)
        row['entry_abi']['gp'][0] = randoms.getrandbits(32)
        row['entry_abi']['gp'][3] = randoms.getrandbits(32)
        row['entry_abi']['gp'][6] = randoms.getrandbits(32)
        row['entry_abi']['gp'][7] = randoms.getrandbits(32)
        row['entry_abi']['mxcsr'] |= (index//12) << 13
        if mode in (5, 6):
            row['exit_entry'] = 0x2e3250
        elif mode in (7, 10):
            row['exit_entry'] = 0x1d7260
        rows.append(row)
    return rows


def listener_motion_fixtures(image):
    """Extend the original listener's component-update inputs through two snapshots."""
    slot_base, body_base, motion_base = 0x60049000, 0x6004a000, 0x6004b000
    identity_basis = (1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0)
    for seed in listener_fixtures(image, 0):
        if seed['exit_entry'] != 0x1d7260:
            continue
        for transformed in (False, True):
            entries = {bank['address']: bytearray.fromhex(bank['hex']) for bank in seed['initial_banks']}
            component = 3 * 0xa0
            owner = entries[COMPONENT_ROWS]
            struct.pack_into('<I', owner, component + 0x70, slot_base)
            if transformed:
                struct.pack_into('<I', owner, component + 4, 0x60)
                struct.pack_into('<16f', owner, component + 0x30, *identity_basis, 2.0, 4.0, 8.0, 1.0)
                entries[0x46a0d0] = image.read(0x46a0d0, 4)
            slots = entries[slot_base] = bytearray(4096)
            bodies = entries[body_base] = bytearray(4096)
            motions = entries[motion_base] = bytearray(4096)
            entries[0x474d04] = image.read(0x474d04, 4)
            zero = pool_inputs.read_word(0x474d04, entries)
            entries[zero] = image.read(zero, 12)

            expected = []
            for index in range(2):
                disabled = (seed['id'] + index) % 2
                row = index * 0x100
                struct.pack_into('<I', slots, index * 96 + 0x40, body_base + row)
                struct.pack_into('<I', bodies, row + 0x3c, motion_base + row)
                bodies[row + 0x40] = disabled
                x = 1.0 + seed['id'] / 16.0
                struct.pack_into('<16f', motions, row + 0x80, *identity_basis, x, -0.0, float(index), 1.0)
                linear = (0x3f123456, 0xbf123456, 0x80000000)
                angular = (0x104, 0x40634567, 0xbf981234)
                struct.pack_into('<III', motions, row + 0x40, *linear)
                struct.pack_into('<III', motions, row + 0x50, *angular)
                position = (struct.pack('<3f', x + 2.0, 4.0, float(index) + 8.0) if transformed
                            else motions[row + 0xb0:row + 0xbc])
                velocity = bytes(24) if disabled else struct.pack('<6I', *linear, *angular)
                expected.append(dict(address=slot_base + 96 * index, hex=(position + velocity).hex()))
            yield seed | dict(id=2 * seed['id'] + transformed, exit_entry=seed['return_address'],
                              transformed=transformed, expected_motion=expected,
                              initial_banks=[dict(address=address, hex=data.hex())
                                             for address, data in sorted(entries.items())])
