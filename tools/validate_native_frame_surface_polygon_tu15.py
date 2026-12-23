#!/usr/bin/env python3
"""Check both TU1.5 surface routes against the original CPU and the pinned caller/children."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import struct
import subprocess
import tempfile

import native_bsp_child_shape_replacements as shape
import native_object_motion_tail_replacements as motion
import native_shape_key_filter_replacements as key_filter
import native_world_leaves_replacements as polygon
from validate_native_collection_polygon_tu15 import ROOT, STORAGE, world
from validate_native_node_rebuild_transfer_tu15 import PIN, Xbe, physical_original, sha

SUPPORT = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_frame_surface_polygon_tests.cpp'
RUNTIME = ROOT / 'src/physics/runtime'
DATA, SP = 0x61000000, 0x62000800
PAGES = (0x46a000, 0x48b000, 0x4ec000, DATA, SP & ~4095)
ENTRIES = (0x1f7c10, 0x1f76a0, 0x1f67c0, 0x1f5fe0)


def extract(work):
    raw = world.UNIT.read_text()
    if not shape.admitted(raw) or not key_filter.admitted(raw) or '1f16f0' not in polygon.admitted(raw):
        raise ValueError('Unpinned 1F7C10, 1F76A0 or 1F5FE0')
    child = motion.body(SUPPORT.read_text(), '1f67c0')
    if not child or hashlib.sha256(child[0].encode()).hexdigest() != motion.PINS['1f67c0']:
        raise ValueError('Unpinned 1F67C0')
    typed, _ = shape.install(raw, raw)
    bound, _ = polygon.install(raw, raw)
    operands = {**key_filter.OPERANDS, **shape.OPERANDS, **polygon.PINS['1f16f0'][3]}
    def write(name, text):
        (work / (name + '.inc')).write_text(text + '\n')
    write('selected', '\n'.join(f'case 0x{k:x}u:return 0x{v:x}u;' for k, v in sorted(operands.items())))
    write('branch', '\n'.join(f'case 0x{k:x}u:return 0x{v:x}u;' for k, v in key_filter.TARGETS.items()))
    write('instance', child[0])
    write('filter', key_filter.body(raw, '1f2db0')[0])
    write('polygon', polygon.reference(polygon.body(raw, '1f16f0')[0]))
    write('installed_polygon', polygon.body(bound, '1f16f0')[0])
    write('shape', shape.body(raw, '1f3320')[0])
    write('installed_shape', shape.reference(shape.body(raw, '1f3320')) + shape.body(typed, '1f3320')[0])


def cases(image, count=128):
    rng = random.Random(0x1f7d39)
    word = lambda: rng.getrandbits(32)
    special = (0, 0x80000000, 1, 0x80000001, 0x7fffff, 0x800000, 0x3f800000, 0xbf800000,
               0x7f800000, 0xff800000, 0x7fc01234, 0x7fc05678, 0x7f801234, 0xff805678)
    for n in range(count):
        instance = bool(n & 1)
        pages = {base: bytearray(4096) for base in PAGES}
        pages[DATA][:] = rng.randbytes(4096)
        pages[SP & ~4095][0x700:0x900] = rng.randbytes(512)
        for p in (0x46a0d0, 0x48b880):
            pages[p & ~4095][p & 4095:(p & 4095) + 4] = image.read(p, 4)

        def put(address, value, width=4):
            p = address & 4095
            pages[address & ~4095][p:p+width] = value.to_bytes(width, 'little')

        matrix, definition, collision = DATA+0x800, DATA+0x300, DATA+0x580
        surfaces, edges, vertices, output = DATA+0x900, DATA+0xa00, DATA+0xc00, DATA+0xe00
        index, entity, signed = rng.randrange(16), rng.randrange(16), rng.randrange(-4, 5)
        length = 1 + n // 2 % 16
        put(0x4ecc10, DATA)
        put(0x4ecc18, DATA)
        put(DATA+0x144, matrix - entity * 0x58)
        put(DATA+0x13c, definition - signed * 0xc8)
        put(definition+0x9c, surfaces)
        put(definition+0xb4, collision)
        put(collision+0x30, word())
        put(collision+0xc, DATA)
        put(matrix+0x34, signed & 65535, 2)
        if n & 2:
            put(matrix, 0x3f800000)
        for k in range(13):
            if rng.randrange(3) == 0:
                put(matrix + 4*k, rng.choice(special))
        put(DATA+0x28, 16)
        put(DATA+0x2c, surfaces)
        put(DATA+0x30, 32)
        put(DATA+0x34, edges)
        put(DATA+0x38, 32)
        put(DATA+0x3c, vertices)
        ring = rng.sample(range(32), length)
        put(surfaces+8*index+4, word() & 0xfffffff7)
        put(surfaces+8*index+2, ring[0], 2)
        for j, e in enumerate(ring):
            side = rng.randrange(2)
            vertex = rng.randrange(32)
            put(edges+12*e+8, index if not side else index+1, 2)
            put(edges+12*e+10, index if side else index+1, 2)
            put(edges+12*e+2*side, vertex, 2)
            put(edges+12*e+4+2*side, ring[(j+1) % length], 2)
            for k in range(3):
                if rng.randrange(3) == 0:
                    put(vertices+16*vertex+4*k, rng.choice(special))
        key = (5 << 29 | index << 16 | entity) if instance else (1 << 29 | entity << 16 | index)
        put(SP, 0x63000000)
        put(SP+4, key)
        put(SP+8, output)
        gp = [word() for _ in range(8)]
        gp[4] = SP
        yield dict(id=n, name=f'surface-{n}', entry=0x1f7c10, gp=gp, eflags=0x202 | (word() & 0x8d5),
                   xmm=[[word() for _ in range(4)] for _ in gp], live_x87=[], max_steps=2200,
                   before_fp=[(0x7f, 0x27f, 0x37f)[n % 3] | ((n//2 % 4) << 10), n & 63,
                              0x1f80 | ((n//2 % 4) << 13) | (n & 63) | (0x8040 if n & 16 else 0)],
                   matrix=key, source=output, length=length, instance=instance, index=index,
                   banks=[dict(address=p, before=b.hex()) for p, b in pages.items()])


def physical(image, work):
    rows = list(cases(image))
    result, proof = physical_original(image, rows, work, entries=ENTRIES, regions=[(p, 4096) for p in PAGES],
        trace_calls=[dict(entry=pc, arguments=n, gp=True, xmm=True) for pc, n in zip(ENTRIES[1:], (0, 1, 5))],
        trace_extended=True, preserve_x87_prefix=True, capture_boundary_x87=True)
    table = image.read(0x1f77ac, 20)
    for r, end in zip(rows, result['cases'], strict=True):
        called = [c['entry'] for c in end['calls']]
        expected = [0x1f76a0, 0x1f67c0, 0x1f5fe0] if r['instance'] else [0x1f76a0, 0x1f5fe0]
        if (end['id'] != r['id'] or not end['completed'] or called != expected or
                end['boundary_gp'][4] != SP+12 or end['boundary_gp'][0] != r['source']):
            raise ValueError(f"Original surface path differs {r['name']} {called}")
        child = end['calls'][-1]
        owner = 0xffffffff
        if r['instance']:
            adapter = end['calls'][1]
            if (adapter['arguments'] != [r['index']] or adapter['gp'][:3] != [DATA+0x580, r['source'], r['matrix']]
                    or adapter['gp'][4] != SP-20 or adapter['gp'][7] != DATA+0x800):
                raise ValueError('Wrong physical 1F67C0 arguments')
            bank = next(b['before'] for b in r['banks'] if b['address'] == DATA)
            owner, = struct.unpack_from('<I', bytes.fromhex(bank), 0x5b0)
        args = [DATA, 0 if r['instance'] else 1, owner, r['index'], r['matrix']]
        if (child['arguments'] != args or child['gp'][4] != SP-(44 if r['instance'] else 36)
                or child['gp'][7] != (DATA+0x800 if r['instance'] else 0) or child['gp'][1] != r['source']):
            raise ValueError('Wrong physical 1F5FE0 arguments')
        r['banks'].append(dict(address=0x1f77ac, before=table.hex()))
        r.update(final_gp=end['boundary_gp'], final_xmm=end['boundary_xmm'], final_fp=end['after_fp'],
                 final_eflags=end['boundary_eflags'], writes=[[w['instruction'], w['address'], w['before'],
                    w['written']] for w in end['writes']])
    proof.update(cases=len(rows), ordered_stores=sum(len(r['writes']) for r in rows),
                 child_calls=sum(len(row['calls']) for row in result['cases']),
                 cases_sha256=hashlib.sha256(json.dumps(rows, sort_keys=True).encode()).hexdigest())
    return rows, proof


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    if sha(args.xbe) != PIN:
        raise ValueError('Expected the original English TU1.5 executable')
    files = [Path(__file__), TEST, TEST.with_name('native_tu15_motion_transfer_common.hpp'), world.UNIT,
             SUPPORT, world.HEADER, world.SYSTEMS, ROOT / 'src/physics/physics_live_world_tu15.cpp',
             RUNTIME / 'native_tu15_frame_instance_polygon.hpp', RUNTIME / 'native_tu15_collection_polygon.hpp',
             RUNTIME / 'native_tu15_collection_exchange.hpp', ROOT / 'src/runtime/source_runtime_write_protection.inc',
             ROOT / 'tools/validate_native_tu15_prt_helpers.py', *STORAGE,
             *(Path(m.__file__) for m in (motion, shape, polygon, key_filter))]
    def hashes():
        return {str(p.relative_to(ROOT)): sha(p) for p in files}
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as tmp:
        work = Path(tmp)
        report = dict(source_sha256=hashes(), scratch=tmp, xbe_sha256=PIN, sanitizers=args.sanitizers,
                      retained_large_artifacts=[], modes={})
        extract(work)
        rows, report['physical'] = physical(Xbe(args.xbe), work)
        binary, fixture = work / 'check', work / 'cases.json'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler, '-std=c++20', '-DHALO2_NATIVE_FRAME_TICK=1', '-DNDEBUG',
                   '-O1' if args.sanitizers else '-O3', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread',
                   '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'), '-I' + tmp, str(TEST),
                   *map(str, STORAGE), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'))
        report['command'] = command
        subprocess.run(command, check=True, timeout=480)
        clean = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
        for switch, mode in [('', 'direct'), ('FRAME_SURFACE_POLYGONS', 'off'),
                             ('COLLECTION_EXCHANGE', 'no-exchange'), ('NATIVE_FRAME_TICK', 'off'),
                             ('OBJECT_MOTION_TAIL', 'motion-off'), ('PHYSICS_WORLD_LEAVES', 'retained')]:
            key = 'HALO2_REFERENCE_' + switch if switch else ''
            env = {**clean, 'HALO2_NATIVE_FRAME_TICK_STATS': '1', 'HALO2_NATIVE_COLLECTION_STATS': '1'}
            if key:
                env[key] = '1'
            run = subprocess.run([binary, fixture, mode], timeout=180, capture_output=True, text=True, env=env)
            if run.returncode:
                raise RuntimeError(f"{key or 'direct'} failed\n{run.stdout}\n{run.stderr}")
            report['modes'][key or 'direct'] = dict(counts=json.loads(run.stdout), stats=run.stderr.splitlines())
            print(key or 'direct', run.stdout.strip(), flush=True)
        if hashes() != report['source_sha256']:
            raise RuntimeError('Sources changed during surface validation')
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
