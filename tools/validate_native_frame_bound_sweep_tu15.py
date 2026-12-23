#!/usr/bin/env python3
"""Compare 31FBD7 through the first 2E3250 or 31FBF2 with unchanged TU1.5 code."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import struct
import subprocess

import native_live_hull_update_replacements as hull
import native_world_collision_update_replacements as sweep
from native_world_update_queries_replacements import _frame
from oracle_smg_firing_1_1 import Xbe
from validate_native_tu15_prt_helpers import PIN, physical_original

ROOT = Path(__file__).resolve().parents[1]
LIVE = 'src/physics/physics_live_support_tu15_generated.cpp'
WORLD = 'src/physics/runtime/physics_world_runtime_generated.cpp'
ROUTES = 'src/physics/physics_live_entries_tu15.hpp'
CALLER = 'src/physics/runtime/native_tu15_live_hull_updates.hpp'
UNITS = ('tests/native_tu15_frame_bound_sweep_tests.cpp', 'src/runtime/source_runtime_memory.cpp',
         'src/runtime/source_runtime_snapshot_bytes.cpp', 'src/assets/cache_file_snapshot.cpp')
FILES = (*UNITS, LIVE, WORLD, ROUTES, CALLER, 'tools/validate_native_frame_bound_sweep_tu15.py',
         'tools/validate_native_tu15_prt_helpers.py', 'tools/native_live_hull_update_replacements.py',
         'tests/native_tu15_frame_bound_comparison.inc',
         'tests/native_tu15_frame_bound_fixture.hpp',
         'include/halo2/source_runtime_write_protection.hpp', 'include/halo2/source_runtime_memory.hpp',
         'tools/native_world_collision_update_replacements.py', 'src/runtime/source_runtime_write_protection.inc',
         *(f'src/physics/runtime/{name}.hpp' for name in ('physics_world_runtime_internal',
           'physics_contact_runtime_internal', 'native_tu15_observed_contact_frame', 'native_tu15_world_leaves',
           'native_tu15_world_collision_update', 'native_tu15_world_bound_sweep', 'native_tu15_frame_bound_sweep',
           'native_tu15_frame_bound_sweep_kernel', 'native_tu15_frame_bound_reserve',
           'native_tu15_frame_hull_release', 'native_tu15_component_updates',
           'native_tu15_frame_bound_compose', 'native_tu15_matrix_leaves', 'native_tu15_register_block',
           'native_tu15_frame_inputs', 'native_tu15_required_owner_policy')))
FLAGS = ('REFERENCE_FRAME_BOUND_SWEEP', 'REFERENCE_WORLD_COLLISION_UPDATE', 'REFERENCE_PHYSICS_WORLD_LEAVES',
         'VERIFY_PHYSICS_WORLD_LEAVES', 'REFERENCE_DIRECT_WRITE_FUSION', 'REFERENCE_WRITE_DISPATCH')
REGIONS = ((0x41c000, 4096), (0x61000000, 8192), (0x62000000, 4096))
GROWTH = {hex(0x2e0000 + site) for site in (0xa51c, 0xa56c, 0xa64e, 0xa68f, 0xa74d, 0xa85b,
                                           0xa968, 0xaa4d, 0xab20, 0xabf0, 0xacb6, 0xad9f, 0xae6f, 0xaf3f)}


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def bindings(scratch):
    live, world = (ROOT / LIVE).read_text(), (ROOT / WORLD).read_text()
    if (sweep.digest(live) != '03215d994704c27fae6d0a4dcae04b5873dec9fd3c600cdca61b79d993e2e022' or
            sweep.digest(world) != '9555c06267c7d7c4ededc539dda324ab9fc5f782b2b4d9552e8889016356a29c'):
        raise ValueError('Unrecognized caller or World')
    pin = _frame(live, '31fb60')[2]
    if pin != hull.PROVIDERS[LIVE][1]['31fb60'][0] or hull.CALLS['31fb60'] != 'update_pairs(run_31fa20, dispatch)':
        raise ValueError('Changed 31FB60 owner')
    routes = (ROOT / ROUTES).read_text()
    for marker in ('{0x2ea380u,0x2e68d0u,Module::World}', '{0x2e3250u,0x2df780u,Module::World}'):
        if routes.count(marker) != 1:
            raise ValueError('Changed selected World route ' + marker)
    body = sweep.world_helper().body(world, '2e68d0')[0]
    if '2ea380' not in sweep.install(world, world)[1] or body.count('run_2df780(s);') != 14:
        raise ValueError('Changed World sweep or reserve')
    source = (ROOT / CALLER).read_text()
    interval = source[source.index('gp[eax] = read(0x31fbd7'):source.index('gp[eax] = read(0x31fbf2')]
    if interval.count('native_frame_bound_sweep::transfer(s)') != 1:
        raise ValueError('Missing direct caller')
    (scratch / 'caller.inc').write_text(interval)
    return dict(live_31fb60=pin, world_2e68d0=sweep.digest(body),
                world_2df780=sweep.digest(sweep.world_helper().body(world, '2df780')[0]),
                caller_interval=sweep.digest(interval))


def fixtures(image, count):
    rng = random.Random(0x31fbef)
    rows = []
    for i in range(count + 14):
        directed = i - count
        banks = {address: bytearray(size) for address, size in REGIONS}
        base, stack = 0x61000000, 0x62000000
        top = stack + 0x800 - 4 * (i % 4) - int(directed < 0 and i % 10 == 9)
        banks[stack][:] = rng.randbytes(4096)
        nodes, markers, source, output = base + 0x400, base + 0x900, base + 0x200, base + 0x1000
        capacity = 0 if directed >= 0 or i % 3 == 1 else 0x80000100

        def put(at, value, width=4):
            block = stack if at >= stack else base
            assert 0 <= at - block <= len(banks[block]) - width
            banks[block][at - block:at - block + width] = value.to_bytes(width, 'little')

        def scalar(at, value):
            struct.pack_into('<f', banks[base], at - base, value)

        banks[0x41c000][0x680:0x6b0] = image.read(0x41c680, 48)
        put(base, base + 0x100)
        put(base + 0x114, 0x2ea380)
        put(base + 0x40, nodes)
        put(base + 0x78, markers)
        put(base + 0x180, 0)
        put(top + 4, base + 0x180)
        put(top + 0x40, source)
        for offset, buffer in ((8, output), (0x1c, output + 0x100)):
            put(top + offset, buffer)
            put(top + offset + 4, 0)
            put(top + offset + 8, capacity)
        for lane in range(4):
            scalar(base + 16 + 4 * lane, 0.0)
            scalar(base + 32 + 4 * lane, 0.0)
            scalar(base + 48 + 4 * lane, (128.0, 1.0, 0.25, 2.0)[i % 4])
            lo = rng.randrange(1, 460)
            scalar(source + lane * 4, lo)
            scalar(source + 16 + lane * 4, lo + rng.randrange(2, 225))
        if i % 11 == 7:
            put(source, 0x7f800123)
            put(source + 16, 0x7f800000)
            put(base + 16, 0x7fcabcde)
        for n in range(9):
            put(nodes + n * 16 + 12, 32 * n + 1 if n and n % 2 == 0 and i % 4 else 0x4000000 + 4 * n)
            put(markers + n * 32 + 4, output + 0x202 + 64 * n)
            put(markers + n * 32 + 12, capacity)
        if directed >= 0:
            # Make exactly one peer cross one end of a single axis. The
            # first two X expansion controls use the tagged marker list.
            dimension, motion = divmod(max(0, directed - 2), 4)
            if directed < 2:
                motion = directed
                put(nodes + 16 + 12, 33)
            for axis in range(4):
                scalar(base + 16 + 4 * axis, 0.0)
                scalar(base + 48 + 4 * axis, 1.0)
                a, b = ((150, 401), (300, 551), (300, 331), (370, 401))[motion] if axis == dimension else (300, 401)
                scalar(source + axis * 4, a)
                scalar(source + 16 + axis * 4, b)
        for axis, (low, high) in enumerate(((8, 10), (0, 4), (2, 6))):
            edges = base + 0x500 + 0x100 * axis
            put(base + 0x4c + 12 * axis, edges)
            pairs = []
            for n in range(9):
                start = rng.randrange(25, 235) * 2
                pairs += [(start, n), (start + 1 + 2 * rng.randrange(135), n)]
            if directed >= 0:
                peer = (100, 500, 350, 250)[motion] if axis == dimension else 350
                pairs = [(edge, n) for n, start in enumerate((300, peer, *range(1000, 2400, 200)))
                         for edge in (start, start + 101)]
            for j, (edge, n) in enumerate(sorted(pairs), 1):
                put(edges + 4 * j, edge | (n << 16))
                put(nodes + 16 * n + (high if edge & 1 else low), j, 2)
            put(edges + 76, 65535)
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[1], gp[4] = base, top
        ret, first, second = struct.unpack_from('<III', banks[stack], top - stack)
        rows.append(dict(id=i, entry=0x31fbd7, stop_before_entries=[0x31fbf2, 0x2e3250],
            max_steps=3000, return_pc=ret, matrix=first, source=second, direct=not top % 4, gp=gp,
            xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
            eflags=0x202 | (rng.getrandbits(12) & 0x8d5), live_x87=[],
            before_fp=[0x27f | ((i % 4) << 10), i & 63, 0x1f80 | ((i % 4) << 13) | (i & 63)],
            banks=[dict(address=a, before=b.hex()) for a, b in banks.items()]))
    return rows


def physical(image, rows, scratch):
    data, proof = physical_original(image, rows, scratch, entries=(0x31fb60, 0x2ea380),
        regions=REGIONS, preserve_x87_prefix=True, capture_boundary_x87=True,
        trace_calls=[dict(entry=0x2ea380, arguments=5, gp=True, xmm=True)])
    growth = {}
    for row, end in zip(rows, data['cases'], strict=True):
        if (not end['completed'] or end['stopped_at'] not in row['stop_before_entries']
                or len(end['calls']) != 1 or not end['live_x87_unchanged']):
            raise ValueError('Incomplete original sweep ' + str(row['id']))
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'], final_xmm=end['boundary_xmm'],
                   final_fp=end['after_fp'], writes=end['writes'], stop=end['stopped_at'])
        for bank, final in zip(row['banks'], end['banks'], strict=True):
            bank['after'] = final['after']
        if row['stop'] == 0x2e3250:
            call = hex(row['writes'][-1]['instruction'])
            growth[call] = growth.get(call, 0) + 1
    proof.update(stopped_at_reserve=growth, returned=len(rows) - sum(growth.values()))
    if set(growth) != GROWTH:
        raise ValueError('Reserve coverage differs ' + str(growth))
    return proof


def compare(description, files, controls, test, prepare, cases, observe):
    parser = argparse.ArgumentParser(description=description)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--compiler', default='clang++')
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--pilot', action='store_true')
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH') or sha(args.xbe) != PIN:
        parser.error('Use tools/run_test.py and the original TU1.5 image')
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    evidence = dict(passed=False, scratch=str(scratch), xbe_sha256=PIN, retained_large_artifacts=[],
                    source_sha256={p: sha(ROOT / p) for p in files}, runs=[])
    try:
        evidence['bindings'] = prepare(scratch)
        image = Xbe(args.xbe)
        rows = cases(image, args.pilot)
        evidence['physical'] = observe(image, rows, scratch)
        fixture, exe = scratch / 'rows.json', scratch / Path(test).stem
        fixture.write_text(json.dumps(rows, separators=(',', ':')))
        evidence['fixture_sha256'] = sha(fixture)
        command = [args.compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread', '-Isrc', '-Iinclude',
                   '-I' + str(scratch), '-DHALO2_NATIVE_FRAME_TICK=1', test, *UNITS[1:], '-o', str(exe)]
        if args.sanitize:
            command[1:1] = ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        evidence['build'] = command
        subprocess.run(command, cwd=ROOT, check=True)
        for flag in ('', *controls):
            env = dict(os.environ, HALO2_NATIVE_FRAME_TICK_STATS='1')
            for key in controls:
                env.pop('HALO2_' + key, None)
            if flag:
                env['HALO2_' + flag] = '1'
            argv = [str(exe), str(fixture), 'checked' if flag else 'direct']
            result = subprocess.run(argv, cwd=scratch, env=env, capture_output=True, text=True)
            record = dict(control=flag, status=result.returncode, stderr=result.stderr[-2400:], command=argv)
            evidence['runs'].append(record)
            if result.returncode:
                raise ValueError(test + ' failed ' + flag + ' ' + result.stderr[-2000:])
            record.update(json.loads(result.stdout))
        changed = [p for p, old in evidence['source_sha256'].items() if sha(ROOT / p) != old]
        if changed:
            raise ValueError('Inputs changed ' + str(changed))
        evidence['passed'] = True
    finally:
        args.report.write_text(json.dumps(evidence, indent=2) + '\n')
    print(len(rows), 'physical intervals,', len(evidence['runs']), 'modes,', args.report)


if __name__ == '__main__':
    compare(__doc__, FILES, FLAGS, UNITS[0], bindings,
            lambda image, pilot: fixtures(image, 20 if pilot else 96), physical)
