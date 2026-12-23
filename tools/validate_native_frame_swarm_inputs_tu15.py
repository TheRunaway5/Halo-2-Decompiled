#!/usr/bin/env python3
"""Compare swarm and per-particle property requests through 176A40 with the TU1.5 image."""
import hashlib
import random
import struct

from validate_native_frame_particle_direction_tu15 import SOURCES as DIRECTION, bindings as directions
from validate_native_local_vector_common import ROOT, validate
from validate_native_tu15_prt_helpers import physical_original
import native_frame_misc_replacements as misc

TEST = 'tests/native_tu15_frame_swarm_inputs_tests.cpp'
CALLER = 'src/rendering/effects/source_particle_swarm_tu15_generated.cpp'
SOURCES = (*DIRECTION, TEST, CALLER, 'tools/validate_native_frame_swarm_inputs_tu15.py',
           'include/halo2/detail/source_runtime_dirty_pages.hpp',
           *(f'src/rendering/effects/native_tu15_{s}.hpp' for s in (
              'frame_swarm_inputs', 'frame_swarm_inputs_kernel', 'particle_swarm_step_flocking',
              'particle_swarm_step_flocking_systems', 'effect_owners_systems')))
REGIONS = ((0x46a000, 4096), (0x491000, 4096), (0x4f7000, 4096), (0x51d000, 4096),
           (0x61000000, 4096), (0x62000000, 8192))


def bindings():
    records = directions()
    if not misc.admitted((ROOT / CALLER).read_text(), '2c3840'):
        raise ValueError('Unpinned swarm step')
    records[CALLER] = misc.OWNERS['2c3840']['pin']
    world = (ROOT / 'src/physics/physics_live_world_tu15.cpp').read_text()
    if world.count('swarm_inputs.emplace(frame,active,*this);') != 1:
        raise ValueError('Missing World binding')
    return records


def cases(image, scratch):
    rows = []
    rng = random.Random(0x2c3946)
    table = image.read(0x252430, 17 * 4)
    special = (0x7f800000, 0xff800000, 0x80000000, 1, 0x7fc01111, 0x7fa02222, 0x80000001, 0x7f7fffff)
    for n in range(128):
        banks = {base: bytearray(rng.randbytes(size)) for base, size in REGIONS}
        banks[0x46a000][:] = image.read(0x46a000, 4096)

        def put(at, *values):
            base = max(base for base in banks if base <= at)
            struct.pack_into('<' + 'I' * len(values), banks[base], at - base, *values)

        # The 17 words can include adjacent pages. Selected cases
        # let a record refer to earlier property outputs or caller locals.
        top = 0x62000fb0 + (n % 32) * 4
        records, emitter, location, time = 0x61000100, 0x61000200, 0x61000300, 0x61000400
        globals_case = n % 2 == 0
        put(emitter + 24, 0xffffffff if n % 5 == 0 else 0x81000001)
        put(0x51df54, time)
        put(time + 4, 0x3d088889, n - 64 & 0xffffffff)
        put(0x4f720c, 0x61000500)
        put(0x61000544, 0x61000600)
        if n % 3:
            for addr in (records + 8, records + 16, location + 28, emitter + 4, 0x491e38):
                put(addr, *(struct.unpack('<I', struct.pack('<f', rng.uniform(-6, 6)))[0] for _ in range(3)))
            put(emitter + 24, 0xffffffff if n % 5 == 0 else 0x81000001)
        else:
            put(records + 8, *rng.sample(special, 8))
        mask = 0 if n < 2 else 0x1ffff if n < 26 else rng.getrandbits(17)
        evaluated = 0 if n < 32 else rng.getrandbits(17)
        if n % 16 == 9:
            records = top + 0x70
        if n % 16 == 11:
            records = top - 40
        if n % 16 == 13:
            location = 0
        if n % 16 == 15:
            records = 0
        put(top + 0xb4, evaluated, emitter, location, records)
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[4], gp[6] = top, mask
        if globals_case:
            gp[0], gp[1] = emitter, 0
        else:
            gp[0], gp[2], gp[7] = records, location, records
        site = 0x2c38a7 if globals_case else 0x2c3946
        # The physical harness installs three words at the entry SP.
        # These are existing caller locals here. Preserve their bytes.
        head = struct.unpack_from('<III', banks[0x62000000], top - 0x62000000)
        rows.append(dict(id=n, name=f'swarm-inputs-{n}', entry=0x2c3898 if globals_case else 0x2c3925,
                         gp=gp, xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                         eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                         before_fp=[(0x7f, 0x27f, 0x37f)[n % 3] | ((n // 2 % 4) << 10),
                                    0x4100 | ((n % 8) << 11) | (n & 31),
                                    0x1f80 | ((n // 8 % 4) << 13) | (n & 63) | ((n // 5 % 2) * 0x8040)],
                         live_x87=[], return_pc=head[0], matrix=head[1], source=head[2], max_steps=2100,
                         stop_before_entries=[site + 5],
                         banks=[dict(address=a, before=b.hex()) for a, b in banks.items()]))
    result, proof = physical_original(image, rows, scratch, entries=(0x2c3840, 0x176a40, 0x252100, 0x4efa0),
        regions=REGIONS, trace_calls=[dict(entry=0x176a40, arguments=5, gp=True, xmm=True)],
        trace_extended=True, preserve_x87_prefix=True, capture_boundary_x87=True)
    totals = dict(properties=0, scratch=0, empty=0, stores=0)
    for row, end in zip(rows, result['cases'], strict=True):
        if (row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged']
                or end.get('stopped_at') != row['stop_before_entries'][0]
                or [c['entry'] for c in end['calls']] != [0x176a40]):
            raise ValueError(f"Incomplete swarm comparison {row['id']}")
        call = end['calls'][0]
        top = row['gp'][4]
        if (call['gp'][4] != top - 24 or call['arguments'][4] != top + 0x70 or end['boundary_gp'][4] != top):
            raise ValueError('Unexpected particle input frame')
        stack = bytes.fromhex(row['banks'][-1]['before'])
        (evaluated,) = struct.unpack_from('<I', stack, top - 0x62000000 + 0xb4)
        flags = row['gp'][6]
        mask = flags & (0x107f0 if row['entry'] == 0x2c3898 else 0xf80f & ~evaluated)
        outputs = [w['address'] for w in end['writes'] if w['instruction'] == 0x176a93]
        expected = [top + 0x70 + 4 * i for i in range(17) if mask & (1 << i)]
        if outputs != expected or call['arguments'][0] != mask:
            raise ValueError(f"Unexpected property sequence {row['id']}")
        scratch_count = sum(w['address'] < top - 44 for w in end['writes'])
        stores = (11 if mask else 9) + 4 * len(outputs) + scratch_count
        if stores != len(end['writes']):
            raise ValueError(f"Unexpected property write count {row['id']}")
        totals['properties'] += len(outputs)
        totals['scratch'] += scratch_count
        totals['empty'] += int(not mask)
        totals['stores'] += stores
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=end['writes'])
        for initial, measured in zip(row['banks'], end['banks'], strict=True):
            if initial['address'] != measured['address']:
                raise ValueError('Swarm memory region moved')
            initial['after'] = measured['after']
        row['banks'].insert(0, dict(address=0x252430, before=table.hex(), after=table.hex()))
    proof.update(scope='2C3898 and 2C3925 through 176A40, 252100 and 4EFA0',
                 jump_table_sha256=hashlib.sha256(table).hexdigest(),
                 counts=totals, ordered_stores=sum(len(row['writes']) for row in rows))
    return rows, proof


if __name__ == '__main__':
    expected = dict(comparisons=317, direct=128, interrupted=35, ordered=3975, physical=128)
    counters = dict(calls=309, swarm=64, particle=64, empty=5, properties=536, scratch=433, stores=3975,
                    policy=63, inputs=27, writes=90, faults=1)
    controls = ('REFERENCE_FRAME_SWARM_INPUTS', 'REFERENCE_NATIVE_FRAME_TICK', 'REFERENCE_EFFECT_OWNERS',
                'VERIFY_EFFECT_OWNERS', 'REFERENCE_VECTOR3_NORMALIZE', 'VERIFY_VECTOR3_NORMALIZE',
                'REFERENCE_PARTICLE_SWARM_STEP_FLOCKING', 'VERIFY_PARTICLE_SWARM_STEP_FLOCKING',
                'REFERENCE_FRAME_PARTICLE_DIRECTION', 'REFERENCE_DIRECT_WRITE_FUSION',
                'REFERENCE_SOURCE_CALL_WORD_STORES', 'REFERENCE_WRITE_DISPATCH', 'REFERENCE_SMALL_MEMORY_TRANSFERS',
                'REFERENCE_SCALAR_VECTOR_READS', 'REFERENCE_INSTRUCTION_CALLBACKS',
                'REFERENCE_LITERAL_INSTRUCTIONS', 'INSTRUCTION_CENSUS')
    validate(__doc__, TEST, SOURCES, bindings, cases, controls, expected, counters, 'swarm inputs')
