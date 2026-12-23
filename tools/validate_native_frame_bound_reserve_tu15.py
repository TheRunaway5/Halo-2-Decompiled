#!/usr/bin/env python3
"""Check both live 3177E0 calls, exception records and signed allocation decisions."""
import json
from pathlib import Path
import random
import struct
import subprocess
import types

import native_observed_world_manager_grid_replacements as owner
from oracle_native_campaign_screen_lifecycle_tu15 import _Code
from validate_native_frame_bound_sweep_tu15 import CALLER, FILES as SWEEP, FLAGS as CONTROLS, ROOT, WORLD, compare
from validate_native_tu15_prt_helpers import physical_original

FS, DATA, STACK = 0x60200000, 0x61000000, 0x62000000
REGIONS = ((0x48c000, 4096), (FS, 4096), (DATA, 4096), (STACK, 4096))
TEST = 'tests/native_tu15_frame_bound_reserve_tests.cpp'
FILES = (*SWEEP[1:], TEST, 'tools/validate_native_frame_bound_reserve_tu15.py',
         'tools/native_observed_world_manager_grid_replacements.py', 'include/halo2/detail/source_runtime_physical_guard.hpp',
         'src/physics/runtime/native_tu15_world_small_array.hpp', 'src/physics/runtime/native_crt_stack_store.hpp')
FLAGS = ('REFERENCE_FRAME_BOUND_RESERVE', *CONTROLS)


def bindings(scratch):
    live = (ROOT / CALLER).read_text()
    start, end = live.index('gp[eax] = read(0x31fb86'), live.index('at(0x31fbb1)')
    interval = live[start:end]
    if interval.count('native_frame_bound_sweep::reserve(s,') != 2:
        raise ValueError('Missing paired reservations')
    (scratch / 'caller.inc').write_text(interval)
    original = (ROOT / WORLD).read_text()
    installed, receipt = owner.bind_small_array(original, original, literal=False)
    if ('313c90' not in receipt or 'native_tu15_world_small_array::reserve(s,' not in installed or
            receipt['313c90']['observation_sites'] != 49):
        raise ValueError('World small array owner missing')
    return dict(world=receipt, caller_sha256=owner.digest(interval))


def signed(value):
    return (value & 0x7fffffff) - (value & 0x80000000)


def fixtures(image, repeats):
    rng = random.Random(0x3177e0)
    rows = []
    target, = struct.unpack('<I', image.read(0x45f4cc + 0x24, 4))
    if target != 0x2e10a0:
        raise ValueError('Unexpected allocator slot')
    for rep in range(repeats):
        for first, second, remaining in ((0, 0, 0), (1, 3, 48), (5, 19, 0x1000), (3, 3, 31), (4, 2, 32),
                (1, 0, 15), (0xffffffff, 0, 0), (0x10000000, 0x10000000, 0),
                (0x1ffffffe, 3, 16), (0x20000000, 1, 16), (0xf0000000, 0, 0x80000000),
                (3, 1, 0xffffffff), (0, 3, 0x7fffffff), (0x10000001, 3, 0x80000000),
                (0x10000001, 0x10000002, 0xfffffff0), (17, 17, 0x10000)):
            i = len(rows)
            banks = {at: bytearray(rng.randbytes(size)) for at, size in REGIONS}
            top = STACK + 0x800 + (rep % 4) * 4 + int(rep % 8 == 7)
            gp = [rng.getrandbits(32) for _ in range(8)]
            gp[0], gp[4], gp[6] = DATA + 0x100, top, DATA + 0x400
            struct.pack_into('<I', banks[DATA], 0x338, first)
            struct.pack_into('<I', banks[DATA], 0x408, DATA + 0x500)
            struct.pack_into('<I', banks[DATA], 0x738, second)
            struct.pack_into('<I', banks[0x48c000], 0x938, DATA + 0x900)
            struct.pack_into('<I', banks[DATA], 0x900, DATA + 0xa00)
            struct.pack_into('<II', banks[DATA], 0x908, 0xffffffd0 if rep & 1 else DATA + 0xb00, remaining)
            struct.pack_into('<I', banks[DATA], 0xa24, target)
            struct.pack_into('<I', banks[FS], 0, top + 0x30)
            inputs = struct.unpack_from('<III', banks[STACK], top - STACK)
            accepted = 0
            for n in (first, second):
                size = (n * 8 + 15) & 0xfffffff0
                if signed(size) > signed(remaining):
                    break
                accepted += 1
                remaining = (remaining - size) & 0xffffffff
            rows.append(dict(id=i, entry=0x31fb86, stop_before_entries=[0x31fbb1, target], fs_base=FS,
                max_steps=200, return_pc=inputs[0], matrix=inputs[1], source=inputs[2], gp=gp, live_x87=[],
                accepted=accepted, direct=accepted if not top % 4 else 0,
                xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                before_fp=[0x27f | ((i % 4) << 10), i & 63, 0x1f80 | ((i % 4) << 13) | (i & 63)],
                banks=[dict(address=a, before=b.hex()) for a, b in banks.items()]))
    return rows


def physical_pair(image, rows, scratch, entry, arguments, fs_sites):
    # Give this private i386 fixture its own TLS descriptor. The original
    # .text is unmodified. Include FS:0 when interpreting each FS operand.
    decoder = _Code(image, '.text')

    def launch(command, *args, **kwargs):
        if command[0] == 'as':
            assembly = Path(command[2])
            source = assembly.read_text()
            marker = '_start:\nfninit\nint3\njmp _start\n'
            if source.count(marker) != 1:
                raise ValueError('Changed physical startup')
            boot = ('_start:\nmov $243,%eax\nmov $reserve_tls,%ebx\nint $0x80\n'
                    'test %eax,%eax\njns 1f\nmov $1,%eax\nmov $126,%ebx\nint $0x80\n'
                    '1: mov reserve_tls,%eax\nshl $3,%eax\nor $3,%eax\nmov %ax,%fs\nfninit\nint3\njmp _start\n')
            assembly.write_text(source.replace(marker, boot).replace('.section .bridge,"ax"', '.section .bridge,"awx"')
                                + '\n.balign 16\nreserve_tls: .long -1,' + str(FS) + ',0xfffff,0x51\n')
            metadata = assembly.with_name('metadata.json')
            body = json.loads(metadata.read_text())
            observed = []
            for site in body['sites']:
                ins = decoder.at(site['instruction'])
                if any(op.type == 3 and ins.reg_name(op.mem.segment) == 'fs' for op in ins.operands):
                    operand, = site['operands']
                    operand['fs_base'] = FS
                    observed.append(site['instruction'])
            if sorted(observed) != [*fs_sites, 0x31fb60, 0x31fb6e, 0x31fc81]:
                raise ValueError('Unexpected segment operands')
            metadata.write_text(json.dumps(body))
            observer = assembly.with_name('observer.cpp')
            text = observer.read_text()
            address = 'std::uint32_t p=o.at("displacement");'
            if text.count(address) != 1:
                raise ValueError('Changed diagnostic observer')
            observer.write_text(text.replace(address, address + 'p+=o.value("fs_base",0u);', 1))
        return subprocess.run(command, *args, **kwargs)

    env = dict(physical_original.__globals__, subprocess=types.SimpleNamespace(run=launch))
    wrapped = types.FunctionType(physical_original.__code__, env, physical_original.__name__,
                                physical_original.__defaults__, physical_original.__closure__)
    wrapped.__kwdefaults__ = physical_original.__kwdefaults__.copy()
    return wrapped(image, rows, scratch, entries=(0x31fb60, entry), regions=REGIONS,
                   preserve_x87_prefix=True, capture_boundary_x87=True,
                   trace_calls=[dict(entry=entry, arguments=arguments, gp=True)])


def physical(image, rows, scratch):
    data, proof = physical_pair(image, rows, scratch, 0x3177e0, 1, [0x3177e7, 0x3177ee, 0x317862])
    totals = [0, 0, 0]
    for row, result in zip(rows, data['cases'], strict=True):
        stop = 0x31fbb1 if row['accepted'] == 2 else 0x2e10a0
        if (not result['completed'] or result['stopped_at'] != stop or not result['live_x87_unchanged'] or
                len(result['calls']) != min(row['accepted'] + 1, 2)):
            raise ValueError('Incomplete reservation ' + str(row['id']))
        totals[row['accepted']] += 1
        row.update(final_gp=result['boundary_gp'], final_eflags=result['boundary_eflags'],
                   final_xmm=result['boundary_xmm'], final_fp=result['after_fp'], writes=result['writes'], stop=stop)
        for bank, final in zip(row['banks'], result['banks'], strict=True):
            bank['after'] = final['after']
    proof.update(first_allocator=totals[0], second_allocator=totals[1], returned=totals[2])
    return proof


if __name__ == '__main__':
    compare(__doc__, FILES, FLAGS, TEST, bindings,
            lambda image, pilot: fixtures(image, 1 if pilot else 8), physical)
