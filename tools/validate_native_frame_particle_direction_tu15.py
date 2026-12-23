#!/usr/bin/env python3
"""Compare the two 252100 direction calls through 4EFA0 with the original TU1.5 executable."""
import hashlib
import random
import struct

import native_effect_owner_replacements as effect
import native_frame_misc_replacements as misc
from validate_native_object_scalar_transfer_tu15 import ROOT, UNITS
from validate_native_local_vector_common import validate
from validate_native_tu15_prt_helpers import physical_original
from validate_native_motion_position_tu15 import LIVE, WORLD, DISPATCHER

TEST = 'tests/native_tu15_frame_particle_direction_tests.cpp'
PARENT = 'src/rendering/effects/native_tu15_effect_owners.hpp'
STANDALONE = 'src/rendering/effects/native_tu15_effect_particle_frame_evaluate_particle_property_input.hpp'
DEATH = 'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp'
COMBAT = 'src/gameplay/units/source_combat_action_tu15_generated.cpp'
PARTICLE = 'src/rendering/effects/source_effect_particle_frame_tu15_generated.cpp'
REGIONS = ((0x46a000, 4096), (0x62000000, 8192))
SOURCES = (LIVE, WORLD, PARENT, STANDALONE, TEST, DISPATCHER, DEATH, COMBAT, PARTICLE, *UNITS[:3],
           'tests/native_tu15_motion_transfer_common.hpp', 'src/rendering/effects/native_tu15_vector3_normalize.hpp', 'src/rendering/effects/native_tu15_vector3_normalize_systems.hpp',
           'src/rendering/effects/native_tu15_frame_particle_direction.hpp', 'src/rendering/effects/native_tu15_frame_particle_direction_kernel.hpp', 'tools/validate_native_frame_particle_direction_tu15.py',
           'src/runtime/source_runtime_write_protection.inc', 'include/halo2/source_runtime_write_protection.hpp',
           'src/physics/physics_live_entries_tu15.hpp', 'tools/native_effect_owner_replacements.py',
           'tools/validate_native_tu15_prt_helpers.py', 'tools/native_frame_misc_replacements.py',
           *(f'src/physics/runtime/{p}.hpp' for p in ('native_tu15_motion_transfer_policy',
             'native_tu15_required_owner_policy', 'native_tu15_object_tick', 'native_tu15_live_support_systems',
             'physics_world_runtime_internal', 'physics_contact_runtime_internal',
             'physics_step_internal', 'physics_solver_internal')))


def bindings():
    records = {}
    for path in (DEATH, COMBAT, PARTICLE):
        unit = (ROOT / path).read_text()
        if '176a40' not in effect.admitted(unit):
            raise ValueError(f'Unpinned parent {path}')
        prop = effect.body(unit, '252100')
        sites = {}
        for pc in ('252289', '2523af'):
            calls = [line for line in prop[0].splitlines() if f'0x{pc}u' in line]
            if len(calls) != 1 or ('dispatch(' if path == DEATH else 'run_4efa0(') not in calls[0]:
                raise ValueError(f'Unpinned call site {pc}')
            sites[pc] = hashlib.sha256(calls[0].encode()).hexdigest()
        records[path] = dict(parent=effect.digest(effect.body(unit, '176a40')), prop=effect.digest(prop), sites=sites)
        if path != DEATH:
            found = misc.body(unit, '4efa0')
            if not found or misc.digest(found) != misc.OWNERS['4efa0']['pin']:
                raise ValueError(f'Unpinned 4EFA0 owner {path}')
            records[path]['normalize'] = misc.digest(found)
    return records


def cases(image, scratch):
    rows = []
    rng = random.Random(0x4efa0)
    patterns = [(0, 0, 0), (0x80000000, 0, 0x80000000), (1, 1, 1), (0x3f800000, 0, 0),
                (0x7f800000, 0, 0xff800000), (0x7fa12345, 0x7fc45678, 1),
                (0x7fc54321, 0xffc45678, 0x7fc12345), (0x3f800000, 1, 0x80000001),
                (0x1a800000, 0, 0x1a800000), (0x7f7fffff, 0, 0x80000000)]
    for n in range(192):
        banks = {base: bytearray(rng.randbytes(size)) for base, size in REGIONS}
        banks[0x46a000][:] = image.read(0x46a000, 4096)

        top = 0x62000fe0 + (n % 21) * 4
        vector = list(patterns[n // 2 % len(patterns)]) if n < 100 else [
            int.from_bytes(struct.pack('<f', rng.uniform(-8, 8)), 'little') for _ in range(3)]
        struct.pack_into('<IIII', banks[0x62000000], top - 0x62000000, 0x63000000, *vector)
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[1], gp[4] = top + 4, top
        site = (0x252289, 0x2523af)[n % 2]
        rows.append(dict(id=n, name=f'particle-direction-{n}', entry=site, gp=gp,
                         xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                         eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                         before_fp=[(0x7f, 0x27f, 0x37f)[n % 3] | (((n // 3) % 4) << 10),
                                    0x4100 | ((n % 8) << 11) | (n & 31),
                                    0x1f80 | (((n // 4) % 4) << 13) | (n & 63) | ((n // 11 % 2) * 0x8040)],
                         live_x87=[], matrix=vector[0], source=vector[1], max_steps=150, stop_before_entries=[site + 5],
                         banks=[dict(address=a, before=b.hex()) for a, b in banks.items()]))
    result, proof = physical_original(image, rows, scratch, entries=(0x252100, 0x4efa0),
        regions=REGIONS, trace_calls=[dict(entry=0x4efa0, arguments=0, gp=True, xmm=True)],
        trace_extended=True, preserve_x87_prefix=True, capture_boundary_x87=True)
    for row, end in zip(rows, result['cases'], strict=True):
        if (row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged']
                or end.get('stopped_at') != row['entry'] + 5 or [c['entry'] for c in end['calls']] != [0x4efa0]):
            raise ValueError('Incomplete direction comparison')
        call = end['calls'][0]
        top = row['gp'][4]
        if (call['gp'][1] != top + 4 or call['gp'][4] != top - 4 or end['boundary_gp'][4] != top
                or len(end['writes']) not in (3, 6)):
            raise ValueError('Direction ABI changed')
        row['scaled'] = len(end['writes']) == 6
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=end['writes'])
        for initial, measured in zip(row['banks'], end['banks'], strict=True):
            if initial['address'] != measured['address']:
                raise ValueError('Direction bank moved')
            initial['after'] = measured['after']
    proof.update(scope='252289 and 2523AF through 4EFA0', scaled=sum(row['scaled'] for row in rows),
                 ordered_stores=sum(len(row['writes']) for row in rows))
    return rows, proof


if __name__ == '__main__':
    expected = dict(comparisons=762, direct=384, interrupted=84, ordered=2094, physical=192)
    counters = dict(calls=744, animation=192, rotation=192, scaled=314, stores=2094, policy=126, inputs=18, outputs=216)
    controls = ('REFERENCE_FRAME_PARTICLE_DIRECTION', 'REFERENCE_NATIVE_FRAME_TICK',
                    'REFERENCE_EFFECT_OWNERS', 'VERIFY_EFFECT_OWNERS', 'REFERENCE_VECTOR3_NORMALIZE',
                    'VERIFY_VECTOR3_NORMALIZE', 'REFERENCE_EFFECT_PARTICLE_FRAME_EVALUATE_PARTICLE_PROPERTY_INPUT',
                    'VERIFY_EFFECT_PARTICLE_FRAME_EVALUATE_PARTICLE_PROPERTY_INPUT', 'REFERENCE_INSTRUCTION_CALLBACKS',
                    'REFERENCE_LITERAL_INSTRUCTIONS', 'INSTRUCTION_CENSUS')
    validate(__doc__, TEST, SOURCES, bindings, cases, controls, expected, counters, 'particle direction')
