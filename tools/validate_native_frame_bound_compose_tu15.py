#!/usr/bin/env python3
"""Compare 2E8C03 through 2E44D0 and its return against original TU1.5."""
import random
import struct

import native_live_hull_update_replacements as hull
import specialize_native_operands as specialization
from native_world_update_queries_replacements import _frame
from validate_native_frame_bound_sweep_tu15 import (
    CALLER, FILES as SWEEP, FLAGS as CONTROLS, LIVE, ROOT, ROUTES, WORLD, compare)
from validate_native_tu15_prt_helpers import physical_original

DATA, STACK = 0x61000000, 0x62000000
REGIONS = ((DATA, 4096), (STACK, 4096))
TEST = 'tests/native_tu15_frame_bound_compose_tests.cpp'
FILES = (*SWEEP[1:], TEST, 'tools/validate_native_frame_bound_compose_tu15.py',
         'tools/specialize_native_operands.py')
FLAGS = ('REFERENCE_FRAME_BOUND_COMPOSE', 'REFERENCE_COLLISION_TRANSFORM_COMPOSE',
         'REFERENCE_MATRIX_LEAVES', 'VERIFY_MATRIX_LEAVES', *CONTROLS)


def bindings(scratch):
    live, world = (ROOT / LIVE).read_text(), (ROOT / WORLD).read_text()
    pin = _frame(live, '2e8b40')[2]
    if pin != hull.PROVIDERS[LIVE][1]['2e8b40'][0] or hull.CALLS['2e8b40'] != 'transform_query(dispatch)':
        raise ValueError('Changed live query owner')
    if (ROOT / ROUTES).read_text().count('{0x2e44d0u,0x2e09e0u,Module::World}') != 1:
        raise ValueError('Changed selected composition owner')
    source = (ROOT / CALLER).read_text()
    interval = source[source.index('gp[ecx] = read(0x2e8c03'):source.index('store(0x2e8c59')]
    if (interval.count('native_frame_bound_sweep::compose(s)') != 1 or
            interval.count('this->call(0x2e8c54, 0x2e8c59, 0x2e44d0, dispatch)') != 1):
        raise ValueError('Missing direct or checked caller')
    (scratch / 'caller.inc').write_text(interval)
    original = specialization.leaf_body(world, '2e09e0')[0]
    installed, names = specialization.install_leaves(world, world)
    if '2e09e0' not in names or specialization.digest(original) != (
            'd3854f07401fad80e85930dd1af55ec2dc9077573e40e2e81907f8c36ba69506'):
        raise ValueError('World composition body changed')
    state = world[world.index('struct ObservedWorldState :'):world.index('// END authenticated physics world')]
    body = specialization.leaf_body(installed, '2e09e0')[0]
    operations = ('ordered_add_ps(', 'ordered_mul_ps(', 'aligned_v(', 'aligned_vw(')
    if [body.count(op) for op in operations] != [3, 3, 6, 2]:
        raise ValueError('Missing ordered or aligned World reference')
    (scratch / 'world.inc').write_text(state + body)
    return dict(live_2e8b40=pin, world_2e09e0=specialization.digest(original),
                selected_world=specialization.digest(body), caller_interval=specialization.digest(interval))


def fixtures(image, repeats):
    rng = random.Random(0x2e8c54)
    rows = []
    edge = (0, 0x80000000, 1, 0x807fffff, 0x00800000, 0x3f800000, 0xbf800000, 0x7f7fffff,
            0xff7fffff, 0x7f800000, 0xff800000, 0x7f800123, 0xff830500, 0x7fc12345, 0xffca6789)
    for rep in range(repeats):
        top = STACK + 0x800
        for variant in range(16):
            i = len(rows)
            banks = {a: bytearray(rng.randbytes(n)) for a, n in REGIONS}
            gp = [rng.getrandbits(32) for _ in range(8)]
            parent, right = DATA + 0x300, DATA + 0x600
            if variant == 7:
                right = parent + 32
            if 8 <= variant < 12:
                parent = top + (-32, 0x30, 0x50, 0x70)[variant - 8]
            if variant >= 12:
                right = top + (-32, 0x30, 0x60, 0x70)[variant - 12]
            gp[0], gp[4], gp[5], gp[6], gp[7] = right, top, top + 0xb0 + (i % 4) * 4, right - 16, DATA + 0x100
            struct.pack_into('<I', banks[DATA], 0x108, parent)
            operands = edge if rep % 2 else None

            def bits():
                return rng.choice(operands) if operands else rng.getrandbits(32)
            for at, count in ((parent, 24), (right, 16)):
                start = STACK if at >= STACK else DATA
                struct.pack_into('<' + 'I' * count, banks[start], at - start, *(bits() for _ in range(count)))
            ret, first, second = struct.unpack_from('<III', banks[STACK], top - STACK)
            csr = 0x1f80 | ((i % 4) << 13) | (i & 63) | (0, 0x40, 0x8000, 0x8040)[(rep // 2) % 4]
            rows.append(dict(id=i, entry=0x2e8c03, stop_before_entries=[0x2e8c59], live_x87=[], max_steps=200,
                return_pc=ret, matrix=first, source=second, direct=int(variant < 8), gp=gp,
                xmm=[[bits() for _ in range(4)] for _ in range(8)], eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                before_fp=[0x27f | ((i % 4) << 10), i & 63, csr],
                banks=[dict(address=a, before=b.hex()) for a, b in banks.items()]))
    for offset in (1, 4, 8, 15):
        source = rows[0]
        gp = source['gp'].copy()
        gp[0] += offset
        gp[6] += offset
        rows.append(dict(source, id=len(rows), gp=gp, direct=0, alignment_fault=True,
                         banks=[bank.copy() for bank in source['banks']]))
    return rows


def physical(image, rows, scratch):
    data, proof = physical_original(image, rows, scratch, entries=(0x2e8b40, 0x2e44d0), regions=REGIONS,
        preserve_x87_prefix=True, capture_boundary_x87=True,
        trace_calls=[dict(entry=0x2e44d0, arguments=2, gp=True, xmm=True)])
    for row, end in zip(rows, data['cases'], strict=True):
        unaligned = row.get('alignment_fault', False)
        stop, writes = (0x2e44f0, 10) if unaligned else (0x2e8c59, 15)
        if (end['completed'] == unaligned or end['stopped_at'] != stop or len(end['calls']) != 1 or
                not end['live_x87_unchanged'] or len(end['writes']) != writes):
            raise ValueError('Incomplete composition ' + str(row['id']))
        flags = end['boundary_eflags']
        if unaligned:
            # The physical fault frame sets RF, outside the game's flags.
            if end['boundary']['phase'] != 'alignment_fault' or not (flags & 0x10000):
                raise ValueError('Missing physical alignment trap')
            flags &= ~0x10000
        row.update(final_gp=end['boundary_gp'], final_eflags=flags, final_xmm=end['boundary_xmm'],
                   final_fp=end['after_fp'], writes=end['writes'], stop=end['stopped_at'])
        for bank, final in zip(row['banks'], end['banks'], strict=True):
            bank['after'] = final['after']
    dual = [rows[17]['final_xmm'][lane][0] for lane in (3, 1)]
    if dual != [0x7fc00123, 0x7fc00123]:
        raise ValueError('Dual-NaN payload case changed')
    proof.update(aliases=sum(not row['direct'] for row in rows[:-4]), returned=len(rows)-4,
                 alignment_faults=4, alignment_pc='0x2e44f0', case_17_xmm3_xmm1=[hex(x) for x in dual])
    return proof


if __name__ == '__main__':
    compare(__doc__, FILES, FLAGS, TEST, bindings,
            lambda image, pilot: fixtures(image, 2 if pilot else 8), physical)
