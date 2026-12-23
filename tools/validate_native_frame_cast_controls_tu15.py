#!/usr/bin/env python3
"""Compare both 185670 control intervals against physical Xbox TU1.5 instructions."""
import random
import struct
from validate_native_tu15_prt_helpers import physical_original
from validate_native_local_vector_common import ROOT, UNITS, validate
from validate_native_world_float_controls_tu15 import fixture
import native_frame_misc_replacements as misc
import native_world_float_control_replacements as crt

LIVE = 'src/physics/physics_live_support_tu15_generated.cpp'
WORLD = 'src/physics/physics_live_world_tu15.cpp'
TEST = 'tests/native_tu15_frame_cast_controls_tests.cpp'
SOURCES = (LIVE, WORLD, TEST, *UNITS[:3], 'tests/native_tu15_motion_transfer_common.hpp',
           'src/runtime/source_runtime_write_protection.inc', 'include/halo2/source_runtime_write_protection.hpp',
           'include/halo2/detail/source_runtime_dirty_pages.hpp', 'src/physics/physics_live_entries_tu15.hpp',
           'tools/validate_native_frame_cast_controls_tu15.py', 'tools/validate_native_tu15_prt_helpers.py',
           'tools/validate_native_world_float_controls_tu15.py', 'tools/native_world_float_control_replacements.py',
           'tools/native_frame_misc_replacements.py', 'src/gameplay/native_tu15_small_queries_common.hpp',
           'src/platform/native_mappack11_crt_float_initialize.hpp', 'src/platform/native_tu15_crt_float_formatters.hpp',
           'src/physics/runtime/physics_world_runtime_generated.cpp',
           *(f'src/physics/runtime/{name}.hpp' for name in ('native_tu15_havok_swept_sphere_cast',
              'native_tu15_havok_swept_sphere_cast_systems', 'native_tu15_frame_cast_controls',
              'native_tu15_frame_cast_controls_scope', 'native_tu15_world_float_controls',
              'native_tu15_motion_transfer_policy', 'native_tu15_required_owner_policy', 'native_tu15_object_tick',
              'physics_world_runtime_internal', 'physics_contact_runtime_internal',
              'physics_step_internal', 'physics_solver_internal')))


def bindings():
    if not misc.admitted((ROOT / LIVE).read_text(), '185670'):
        raise ValueError('Unpinned Havok cast parent')
    if (ROOT / WORLD).read_text().count('cast_controls.emplace(frame,active,*this);') != 1:
        raise ValueError('Missing World binding')
    return {LIVE: misc.OWNERS['185670']['pin'], 'world': crt.PINS['world']}


STACK = 0x62000000
SIZE = 8192


def original_cast(image, scratch, count=256):
    rng = random.Random(0x1857b6)
    rows = []
    for n in range(count):
        bank = rng.randbytes(SIZE)
        # Include top-of-stack and Z writes on opposite pages as well as
        # a single control word split from the preceding register saves.
        sp = STACK + 0x1000 + (((n // 2) % 9) - 4) * 16
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[4] = sp
        initial = struct.unpack_from('<III', bank, sp - STACK)
        restore = n % 2
        status = ((n // 2) % 64) | (((n * 3) % 8) << 11) | (((n * 5) % 8) << 8) | ((n & 4) << 12)
        control = 0x7f | ((n // 2 % 4) << 8) | (((n // 8) % 4) << 10) | ((n & 32) << 7)
        rows.append(dict(id=n, name=f'cast-control-{n}', entry=0x1857fb if restore else 0x1857a6,
                         gp=gp, xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                         eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                         before_fp=[control, status, 0x1f80 | ((n // 8 % 4) << 13) | (n & 63) | ((n // 5 % 2) * 0x8040)],
                         live_x87=[], return_pc=initial[0], matrix=initial[1], source=initial[2], max_steps=384,
                         stop_before_entries=[0x18580f if restore else 0x1857bb],
                         banks=[dict(address=STACK, before=bank.hex())]))
    result, proof = physical_original(image, rows, scratch,
        entries=(0x185670, 0x32b3d6, 0x32b3c5, 0x32b26c, 0x32b2fe, 0x32b38c),
        regions=((STACK, SIZE),), capture_boundary_x87=True, trace_extended=True,
        trace_calls=[dict(entry=site,arguments=args,gp=True,xmm=True) for site,args in ((0x32b3d6,2),(0x32b3c5,0))])
    return rows, result['cases'], proof


def cases(image, scratch):
    (scratch / 'fp-bodies.inc').write_text(fixture('world'))
    rows, results, proof = original_cast(image, scratch)
    for row, end in zip(rows, results, strict=True):
        restore = row['entry'] == 0x1857fb
        calls = [0x32b3c5, 0x32b3d6] if restore else [0x32b3d6]
        if (row['id'] != end['id'] or not end['completed'] or end['boundary_x87']
                or end['stopped_at'] != row['stop_before_entries'][0]
                or [call['entry'] for call in end['calls']] != calls):
            raise ValueError(f"Incomplete cast control comparison {row['id']}")
        top = row['gp'][4]
        call = end['calls'][-1]
        expected = (20 + (row['before_fp'][1] & 1)) if restore else 16
        if (call['gp'][4] != top - 12 or end['boundary_gp'][4] != top - 8
                or call['arguments'] != [0x9001f, 0xfffff if restore else 0x8001f]
                or len(end['writes']) != expected):
            raise ValueError(f"Unexpected control call shape {row['id']}")
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=end['writes'])
        for initial, measured in zip(row['banks'], end['banks'], strict=True):
            if initial['address'] != measured['address']:
                raise ValueError('Control frame moved')
            initial['after'] = measured['after']
    proof.update(scope='1857A6 to 1857BB and 1857FB to 18580F', calls=sum(len(e['calls']) for e in results),
                 ordered_stores=sum(len(e['writes']) for e in results))
    return rows, proof


if __name__ == '__main__':
    expected = dict(comparisons=490, direct=256, interrupted=54, ordered=4672, physical=256)
    # Twelve cases run each guard. Seven fail owner policy, six fail stack
    # admission, five retain a write observer or guard. Six more have
    # a truncated Z slot, which only the first half of the cast touches.
    counters = dict(calls=478, mask=128, restore=128, invalid=64, stores=4672, policy=84, inputs=78, writes=60)
    controls = ('REFERENCE_FRAME_CAST_CONTROLS', 'REFERENCE_NATIVE_FRAME_TICK', 'REFERENCE_WORLD_FLOAT_CONTROLS',
                'REFERENCE_HAVOK_SWEPT_SPHERE_CAST', 'VERIFY_HAVOK_SWEPT_SPHERE_CAST',
                'REFERENCE_OBJECT_MOTION_TAIL', 'VERIFY_OBJECT_MOTION_TAIL',
                'REFERENCE_INSTRUCTION_CALLBACKS', 'REFERENCE_LITERAL_INSTRUCTIONS', 'INSTRUCTION_CENSUS')
    validate(__doc__, TEST, SOURCES, bindings, cases, controls, expected, counters, 'cast controls')
