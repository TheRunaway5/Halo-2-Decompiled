#!/usr/bin/env python3
"""Verify the attached static loop flag against the original BBD50."""
import hashlib
import json
import random
import re
from validate_native_local_vector_common import ROOT, UNITS, validate
from validate_native_tu15_prt_helpers import physical_original

WORLD = 'src/physics/physics_live_world_tu15.cpp'
LIVE = 'src/physics/physics_live_support_tu15_generated.cpp'
TEST = 'tests/native_tu15_frame_loop_root_tests.cpp'
DATA, STACK = 0x61000000, 0x62000000
BANKS = ((0x4ec000, 4096), (DATA, 8192), (STACK, 8192))
SOURCES = (*UNITS[:3], WORLD, LIVE, TEST, 'tools/validate_native_frame_loop_root_tu15.py',
           'tools/validate_native_tu15_prt_helpers.py', 'tests/native_tu15_motion_transfer_common.hpp',
           'include/halo2/detail/native_object_root_location.hpp', 'include/halo2/source_runtime_memory.hpp',
           'src/runtime/source_runtime_write_protection.inc', 'include/halo2/source_runtime_write_protection.hpp',
           *(f'src/physics/runtime/{name}.hpp' for name in ('native_tu15_frame_inputs',
              'native_tu15_frame_loop_root', 'native_tu15_object_root_systems', 'native_tu15_root_flag')))


def bindings():
    source = (ROOT / WORLD).read_text()
    scope = source[source.index('    bool static_loop_root('):source.index('    void run_actual(')]
    order = ['unobserved_render_context(0)', 'put(bank,stack,0x60300000u);',
             'source_execution_untracked(bank,entry);', 'Execution execution(*this);',
             'unobserved_render_context(1)', 'valid_frame_transfer(this,owner,services())',
             'native_frame_loop_root::query(owner,stack,{object,header,body},permitted)',
             'run_entered_actual(entry,a,', 'run_actual(entry,a);']
    if [scope.index(token) for token in order] != sorted(scope.index(token) for token in order):
        raise ValueError('Changed loop root caller order')
    if source.count('if(!impl_->static_loop_root(object,header,body))continue;') != 1:
        raise ValueError('Missing attached-loop caller')
    return dict(entry=0xbbd50, push=0xbbd56, ret=0xbbd91, caller='object_loop_emitters')


def cases(image, scratch):
    body = re.search(r'^static void run_bbd50\(WorldState &s\) \{.*?\n\}', (ROOT / LIVE).read_text(), re.M | re.S)
    (scratch / 'loop_root_original.inc').write_text(body[0] + '\n')
    rows = []
    rng = random.Random(0xbbd50)
    for n in range(168):
        pages = {p: bytearray(rng.randbytes(size)) for p, size in BANKS}

        def put(at, value, width=4):
            base = next(p for p, block in pages.items() if p <= at and at + width <= p + len(block))
            pages[base][at-base:at-base+width] = value.to_bytes(width, 'little')

        sp = STACK + 4096 + (0 if n < 64 else n % 4)
        child = 128 <= n < 144
        alias = 144 <= n < 152
        stale = 152 <= n < 160
        handle = 0xe4200000 | (n % 31)
        header = sp - 4 if n >= 160 else DATA + 0x200 + 12 * (handle & 0xffff)
        table = header - 12 * (handle & 0xffff)
        body = sp - 4 - 0x14 if alias else DATA + 0x1400
        put(0x4ecbd0, DATA)
        put(DATA + 0x44, table)
        put(header, (handle >> 16) ^ stale, 2)
        put(header + 2, (n * 73 + 19) & 255, 1)
        put(header + 8, body)
        put(body + 0x14, 0xace0003f if child else 0xffffffff)
        if alias:
            # BBD56 overwrites this parent's sentinel with handle zero.
            # The original then follows the newly selected row.
            put(table + 8, DATA + 0x1500)
            put(table + 2, 0x40, 1)
            put(DATA + 0x1514, 0xffffffff)
        if child:
            parent = table + 12 * 63
            put(parent + 8, body + 0x100)
            put(parent + 2, ~pages[DATA][header + 2 - DATA] & 255, 1)
            put(body + 0x114, 0xffffffff)
        put(sp, 0x63000000)
        # The physical observer writes three caller words before entry.
        # Keep the two following the return verbatim, including the
        # overlapping header's body pointer on the last eight cases.
        args = [int.from_bytes(pages[STACK][sp - STACK + k:sp - STACK + k + 4], 'little')
                for k in (4, 8)]
        rows.append(dict(id=n, name=f'loop-root-{n}', entry=0xbbd50, header=header, body=body,
                         candidate=n < 128, gp=[handle, 0, 0, 0, sp, 0, 0, 0], eflags=0x202,
                         before_fp=[0x27f | ((n % 4) << 10), 0, 0x1f80 | (((n // 4) % 4) << 13)],
                         xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                         live_x87=[], matrix=args[0], source=args[1], max_steps=48,
                         banks=[dict(address=p, before=data.hex()) for p, data in pages.items()]))
    results, proof = physical_original(image, rows, scratch, entries=(0xbbd50,), regions=BANKS,
                                       capture_boundary_x87=True)
    for row, end in zip(rows, results['cases'], strict=True):
        sp = row['gp'][4]
        if not end['completed'] or end['id'] != row['id'] or len(end['writes']) != 1:
            raise ValueError('Unexpected root flag control flow')
        write, ret = end['writes'][0], end['reads'][-1]
        if (write['instruction'], write['address'], write['written']) != (0xbbd56, sp - 4, '00000000'):
            raise ValueError('Incorrect ESI save')
        if (ret['instruction'], ret['address']) != (0xbbd91, sp) or end['boundary_gp'][4] != sp + 4:
            raise ValueError('Incorrect return')
        row.update(final_gp=end['boundary_gp'], final_xmm=end['boundary_xmm'],
                   final_fp=end['after_fp'], final_eflags=end['boundary_eflags'], writes=end['writes'])
        for bank, expected in zip(row['banks'], end['banks'], strict=True):
            bank['after'] = expected['after']
    proof.update(ordered_stores=len(rows), parents=16, stale=8, aliases=16,
                 cases_sha256=hashlib.sha256(json.dumps(rows, sort_keys=True).encode()).hexdigest())
    return rows, proof


if __name__ == '__main__':
    validate(__doc__, TEST, SOURCES, bindings, cases,
             ('REFERENCE_FRAME_LOOP_ROOT', 'REFERENCE_NATIVE_FRAME_TICK', 'VERIFY_OBJECT_ROOT',
              'REFERENCE_OBJECT_ROOT', 'REFERENCE_SMALL_MEMORY_TRANSFERS', 'REFERENCE_WORLD_DATUM_LOOKUP',
              'REFERENCE_INSTRUCTION_CALLBACKS', 'INSTRUCTION_CENSUS', 'LIVE_DISPATCH_STATS'),
             dict(direct=128, comparisons=168, negative=10, interrupted=1),
             dict(calls=178, direct=128, visible=64, policy=4, inputs=43, writes=3), 'frame loop root')
