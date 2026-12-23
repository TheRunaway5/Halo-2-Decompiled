#!/usr/bin/env python3
"""Compare the body placement call to 2E4350 with the original English TU1.5 image."""
import hashlib
import random
import struct

import native_frame_misc_replacements as misc
from validate_native_object_scalar_transfer_tu15 import ROOT, UNITS
from validate_native_local_vector_common import validate
from validate_native_tu15_prt_helpers import physical_original
from validate_native_motion_position_tu15 import LIVE, WORLD, DISPATCHER

TEST = 'tests/native_tu15_frame_body_rotation_tests.cpp'
PARENT = 'src/rendering/renderer/native_tu15_body_place.hpp'
SCENE = 'src/rendering/renderer/source_scene_device_constructor_tu15_generated.cpp'
SUPPORT = 'src/physics/physics_live_support_tu15_generated.cpp'
REGIONS = ((0x46a000, 4096), (0x62000000, 8192))
SOURCES = (LIVE, WORLD, PARENT, TEST, DISPATCHER, SCENE, SUPPORT, *UNITS[:3],
           'tests/native_tu15_motion_transfer_common.hpp', 'src/rendering/renderer/native_tu15_body_place_systems.hpp',
           'src/runtime/source_runtime_write_protection.inc', 'include/halo2/source_runtime_write_protection.hpp',
           'src/physics/physics_live_entries_tu15.hpp', 'tools/validate_native_frame_body_rotation_tu15.py',
           'tools/validate_native_tu15_prt_helpers.py', 'tools/native_frame_misc_replacements.py',
           *(f'src/physics/runtime/{p}.hpp' for p in ('native_tu15_frame_body_rotation',
             'native_tu15_frame_body_rotation_kernel', 'native_tu15_motion_transfer_policy',
             'native_tu15_rotation_quaternion', 'native_tu15_rotation_quaternion_systems',
             'native_tu15_required_owner_policy', 'native_tu15_object_tick',
             'physics_world_runtime_internal', 'physics_contact_runtime_internal',
             'physics_step_internal', 'physics_solver_internal')))


def bindings():
    records = {}
    for entry, path in (('1d9190', SCENE), ('2e4350', SUPPORT)):
        unit = (ROOT / path).read_text()
        owner = misc.OWNERS[entry]
        found = misc.body(unit, entry)
        if not found or misc.digest(found) != owner['pin'] or owner['unit'] not in unit:
            raise ValueError(f'Unpinned owner {entry}')
        records[entry] = owner['pin']
        if entry == '2e4350':
            prepared = misc.retained(found[0], entry)
            if prepared.count('native_rotation_quaternion_detail::positive_spill(') != 1:
                raise ValueError('Missing 2E43A7 spill')
            try:
                misc.retained(found[0].replace('0x2e43a7u,', '0x2e43a6u,'), entry)
            except ValueError as exc:
                if '2E43A7' not in str(exc):
                    raise
            else:
                raise ValueError('Accepted a changed 2E43A7 store')
    caller = (ROOT / PARENT).read_text()
    block = caller[caller.index('    void rotation(Kept &'):caller.index('    std::uint32_t indexed(')]
    if (block.count('native_frame_body_rotation::convert(') != 1 or
            block.count('this->call(0x1d9287u,0x1d928cu,0x2e4350u,quaternion);') != 1):
        raise ValueError('Missing 1D9287 caller')
    records['caller'] = hashlib.sha256(block.encode()).hexdigest()
    return records


def cases(image, scratch):
    rows = []
    rng = random.Random(0x1d9287)
    patterns = [(1, 1, 1), (0, 0, 0), (-1, 1, -1), (-1, -1, 1), (1, -1, -1),
                (-1, -1, -1), (0.5, 0.25, -0.5), (1, -1, 0)]
    for n in range(144):
        banks = {base: bytearray(rng.randbytes(size)) for base, size in REGIONS}
        banks[0x46a000][:] = image.read(0x46a000, 4096)
        def put(address, value, size=4):
            for base, data in banks.items():
                if base <= address <= base + len(data) - size:
                    data[address-base:address-base+size] = value.to_bytes(size, 'little')
                    return
            raise ValueError('Bad motion fixture address')

        top = 0x62000fc0 + (n % 10) * 16
        put(top, 0x63000000)
        put(top + 4, 0)
        put(top + 8, 0)
        for axis in range(3):
            for channel in range(3):
                value = rng.uniform(-2, 2)
                if n < 96 and axis == channel:
                    value = patterns[n % len(patterns)][axis]
                address = top + 0x20 + axis * 16 + channel * 4
                put(address, int.from_bytes(struct.pack('<f', value), 'little'))
        if n >= 120:
            bits = (0x80000000, 0xff800000, 0x7f800000, 0x7fc12345, 0x7fa12345, 1)[n % 6]
            put(top + 0x20 + ((0, 4, 20, 40)[(n - 120) // 6]), bits)
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[4] = top
        rows.append(dict(id=n, name=f'body-rotation-{n}', entry=0x1d927e, gp=gp,
                         xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                         eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                         before_fp=[(0x7f, 0x27f, 0x37f)[n % 3] | (((n // 3) % 4) << 10),
                                    0x4100 | ((n % 8) << 11) | (n & 31),
                                    0x1f80 | (((n // 4) % 4) << 13) | (n & 63)],
                         live_x87=[], matrix=0, source=0, max_steps=150, stop_before_entries=[0x1d928c],
                         banks=[dict(address=a, before=b.hex()) for a, b in banks.items()]))
    points = (0x1d9287, 0x2e4350)
    result, proof = physical_original(image, rows, scratch, entries=(0x1d9190, 0x2e4350),
        regions=REGIONS, trace_calls=[dict(entry=pc, arguments=int(pc == 0x2e4350), gp=True, xmm=True) for pc in points],
        trace_extended=True, preserve_x87_prefix=True, capture_boundary_x87=True)
    for row, end in zip(rows, result['cases'], strict=True):
        if (row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged']
                or end.get('stopped_at') != 0x1d928c or [c['entry'] for c in end['calls']] != list(points)):
            raise ValueError('Incomplete rotation comparison')
        entry = end['calls'][1]
        top = row['gp'][4]
        if (entry['arguments'] != [top + 32] or entry['gp'][0] != top + 32 or entry['gp'][1] != top + 16
                or entry['gp'][4] != top - 8 or end['boundary_gp'][4] != top or len(end['writes']) not in (7, 14)):
            raise ValueError('Rotation ABI changed')
        row['positive'] = len(end['writes']) == 7
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=end['writes'])
        for initial, measured in zip(row['banks'], end['banks'], strict=True):
            if initial['address'] != measured['address']:
                raise ValueError('Rotation bank moved')
            initial['after'] = measured['after']
    proof.update(scope='1D927E to 1D928C through 2E4350', positive=sum(row['positive'] for row in rows),
                 diagonal=sum(not row['positive'] for row in rows),
                 ordered_stores=sum(len(row['writes']) for row in rows))
    return rows, proof


if __name__ == '__main__':
    expected = dict(comparisons=333, direct=144, interrupted=63, ordered=1694, physical=144)
    counters = dict(calls=324, positive=46, diagonal=98, stores=1694, policy=63, inputs=9, outputs=108)
    controls = ('REFERENCE_FRAME_BODY_ROTATION', 'REFERENCE_NATIVE_FRAME_TICK',
                    'REFERENCE_BODY_PLACE', 'REFERENCE_ROTATION_QUATERNION', 'VERIFY_BODY_PLACE',
                    'VERIFY_ROTATION_QUATERNION', 'REFERENCE_INSTRUCTION_CALLBACKS',
                    'REFERENCE_LITERAL_INSTRUCTIONS', 'INSTRUCTION_CENSUS')
    validate(__doc__, TEST, SOURCES, bindings, cases, controls, expected, counters, 'body rotation')
