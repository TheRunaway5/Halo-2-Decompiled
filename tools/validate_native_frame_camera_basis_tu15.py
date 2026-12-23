#!/usr/bin/env python3
"""Check the CD5A9 perpendicular call through 11FB31 against the TU1.5 executable."""
import random
import struct

import native_frame_misc_replacements as misc
from validate_native_object_scalar_transfer_tu15 import ROOT, UNITS
from validate_native_local_vector_common import validate
from validate_native_tu15_prt_helpers import physical_original
from validate_native_motion_position_tu15 import LIVE, WORLD, DISPATCHER

TEST = 'tests/native_tu15_frame_camera_basis_tests.cpp'
SANDBOX = 'src/gameplay/objects/source_sandbox_special_tu15_generated.cpp'
REGIONS = ((0x44a000, 4096), (0x46a000, 4096), (0x474000, 4096), (0x62000000, 8192))
SOURCES = (LIVE, WORLD, DISPATCHER, SANDBOX, TEST, *UNITS[:3],
           'tools/validate_native_frame_camera_basis_tu15.py',
           'tests/native_tu15_motion_transfer_common.hpp', 'src/gameplay/units/native_tu15_unit_camera_position.hpp',
           'src/physics/runtime/native_tu15_perpendicular.hpp', 'src/physics/runtime/native_tu15_perpendicular_systems.hpp',
           'src/physics/runtime/native_tu15_frame_camera_aim.hpp', 'src/physics/runtime/native_tu15_frame_camera_aim_scope.hpp',
           'src/physics/runtime/native_tu15_frame_camera_basis.hpp', 'src/physics/runtime/native_tu15_object_tick.hpp',
           'tools/native_frame_misc_replacements.py', 'tools/validate_native_tu15_prt_helpers.py')


def bindings():
    pins = {}
    for path, entry, expected in (
            (SANDBOX, 'cd4a0', 'a432ffbefbc3c18de98006c7c28c8ca7da081f78afada0c6da6b23153c48403f'),
            (LIVE, '11fa50', '123f997668a2ba1ffe55d036ede8b7ab13a130935d27e615f2d7a818e6917d2d')):
        data = misc.body((ROOT / path).read_text(), entry)
        if not data or misc.digest(data) != expected:
            raise ValueError(f'Camera owner changed at {entry}')
        pins[entry] = expected
    return pins


def cases(image, scratch):
    rng = random.Random(0xcd5a9)
    rows = []
    for n in range(192):
        banks = {base: bytearray(image.read(base, size) if base != 0x62000000 else rng.randbytes(size))
                 for base, size in REGIONS}
        top = 0x62000fe0 + (n % 21) * 4
        if n < 64:
            vector = ((0, 0, 0x3f800000), (0x80000000, 0, 0xbf800000),
                      (1, 0x80000001, 0), (0x358637bd, 0x358637bd, 0x3f800000))[n % 4]
        elif n < 96:
            vector = ((0x3f800000, 0, 0), (0, 0xbf800000, 0x80000000),
                      (0x7fc45678, 0x3f800000, 0), (0x7f800000, 0xbf800000, 1))[n % 4]
        else:
            vector = struct.unpack('<III', struct.pack('<fff', *(rng.uniform(-2, 2) for _ in range(3))))
        struct.pack_into('<III', banks[0x62000000], top - 0x62000000 + 0x1c, *vector)
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[1], gp[2], gp[4] = top + 0x1c, top + 0x28, top
        # The comparison runner writes these three words before stepping.
        # Start both executions with identical bytes, including this prefix.
        struct.pack_into('<III', banks[0x62000000], top - 0x62000000, 0x63000000, gp[1], gp[2])
        rows.append(dict(id=n, name=f'camera-basis-{n}', entry=0xcd5a9, gp=gp,
                         xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                         eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                         before_fp=[(0x7f, 0x27f, 0x37f)[n % 3] | (((n // 3) % 4) << 10),
                                    0x4100 | (n & 31),
                                    0x1f80 | (((n // 4) % 4) << 13) | (n & 63) | ((n // 11 % 2) * 0x8040)],
                         live_x87=[], matrix=gp[1], source=gp[2], max_steps=120, stop_before_entries=[0xcd5ae],
                         banks=[dict(address=a, before=b.hex()) for a, b in banks.items()]))
    result, proof = physical_original(image, rows, scratch, entries=(0xcd4a0, 0x11fa50),
        regions=REGIONS, trace_calls=[dict(entry=0x11fa50, arguments=0, gp=True, xmm=True)],
        trace_extended=True, preserve_x87_prefix=True, capture_boundary_x87=True)
    for row, end in zip(rows, result['cases'], strict=True):
        if (row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged']
                or end.get('stopped_at') != 0xcd5ae or [c['entry'] for c in end['calls']] != [0x11fa50]):
            raise ValueError('Incomplete camera basis interval')
        call = end['calls'][0]
        top = row['gp'][4]
        if (call['gp'][1:3] != [top + 0x1c, top + 0x28] or call['gp'][4] != top - 4
                or end['boundary_gp'][4] != top or len(end['writes']) != (11 if row['id'] < 64 else 7)):
            raise ValueError(f"Camera ABI changed for {row['id']}")
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=end['writes'])
        for initial, measured in zip(row['banks'], end['banks'], strict=True):
            if initial['address'] != measured['address']:
                raise ValueError('Camera bank moved')
            initial['after'] = measured['after']
    proof.update(scope='CD5A9 to CD5AE through 11FA50', ordered_stores=sum(len(r['writes']) for r in rows))
    return rows, proof


if __name__ == '__main__':
    controls = ('REFERENCE_FRAME_CAMERA_BASIS', 'REFERENCE_FRAME_CAMERA_AIM', 'REFERENCE_NATIVE_FRAME_TICK',
                'REFERENCE_UNIT_CAMERA_POSITION', 'VERIFY_UNIT_CAMERA_POSITION',
                'REFERENCE_PERPENDICULAR', 'VERIFY_PERPENDICULAR', 'REFERENCE_SOURCE_CALL_WORD_STORES',
                'REFERENCE_SMALL_MEMORY_TRANSFERS', 'REFERENCE_INSTRUCTION_CALLBACKS',
                'REFERENCE_LITERAL_INSTRUCTIONS', 'INSTRUCTION_CENSUS', 'CENSUS_NATIVE_BRIDGES')
    validate(__doc__, TEST, SOURCES, bindings, cases, controls,
             dict(physical=192, direct=192, ordered=1600),
             dict(calls=192, direct=192, declined=0, faults=0, axes=64, fields=1536, stores=1600),
             'camera basis')
