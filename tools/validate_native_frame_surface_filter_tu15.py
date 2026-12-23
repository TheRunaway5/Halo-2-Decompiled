#!/usr/bin/env python3
"""Verify the TU1.5 1F6FA0 surface loop against its original i386 instructions."""
import argparse
import json
import os
from pathlib import Path
import random
import re
import subprocess
import tempfile

from validate_native_object_scalar_transfer_tu15 import ROOT, STATS, UNITS, Xbe, sha
from validate_native_tu15_prt_helpers import PIN, physical_original
import native_world_shape_key_compaction_replacements as binding

TEST = 'tests/native_tu15_frame_surface_filter_tests.cpp'
WORLD = 'src/physics/runtime/physics_world_runtime_generated.cpp'
REGIONS = ((0x474000, 4096), (0x4ec000, 4096), (0x4f9000, 4096), (0x61000000, 8192), (0x62000000, 4096))
FILES = (TEST, WORLD, *UNITS[:3], 'tests/native_tu15_motion_transfer_common.hpp',
         'src/physics/physics_live_world_tu15.cpp', 'src/runtime/source_runtime_write_protection.inc',
         'include/halo2/source_runtime_write_protection.hpp', 'tools/native_shape_key_filter_replacements.py',
         'tools/native_world_shape_key_compaction_replacements.py', 'tools/validate_native_frame_surface_filter_tu15.py',
         'tools/validate_native_tu15_prt_helpers.py', 'tools/observe_native_campaign_ai_vector_math_tu15.cpp',
         *(f'src/physics/runtime/native_tu15_{item}.hpp' for item in (
             'frame_surface_filter', 'frame_instance_query', 'frame_instance_query_scope', 'frame_inputs',
             'world_shape_key_compaction', 'world_leaves', 'world_leaves_systems', 'motion_transfer_policy')))
SWITCHES = ('REFERENCE_FRAME_SURFACE_FILTER', 'REFERENCE_FRAME_INSTANCE_QUERY',
            'REFERENCE_NATIVE_FRAME_TICK', 'REFERENCE_PHYSICS_WORLD_LEAVES', 'VERIFY_PHYSICS_WORLD_LEAVES',
            'REFERENCE_DIRECT_WRITE_FUSION', 'REFERENCE_WRITE_DISPATCH', 'REFERENCE_SMALL_MEMORY_TRANSFERS',
            'REFERENCE_WARM_SCALAR_STORE', 'REFERENCE_SCALAR_STACK_POPS', 'LIVE_DISPATCH_STATS',
            'REFERENCE_LITERAL_INSTRUCTIONS', 'REFERENCE_SOURCE_CALL_WORD_STORES', 'INSTRUCTION_CENSUS')


def sources():
    return {name: sha(ROOT / name) for name in FILES}


def cases(image, scratch):
    rng = random.Random(0x1f6fba)
    rows = []
    targets = image.read(0x1f77ac, 20)
    if [int.from_bytes(targets[i:i + 4], 'little') for i in range(0, 20, 4)] != [
            0x1f7711, 0x1f77a7, 0x1f775b, 0x1f775b, 0x1f76c1]:
        raise ValueError('Unexpected original surface table')
    for n in range(64):
        banks = {base: bytearray(rng.randbytes(size)) for base, size in REGIONS}

        def put(at, value, width=4):
            base = next(b for b, size in REGIONS if b <= at and at + width <= b + size)
            banks[base][at - base:at - base + width] = value.to_bytes(width, 'little')

        # The 1F6D10 save frame has pushed two words at 1F6D33.
        top = 0x62000300 + (n % 8) * 16
        hits, keys, surfaces = top + 0x290, 0x61000800 + n % 4, 0x61001000
        count = 2 + n % 13 if n < 60 else (0, 1, 0xffffffff, 0x80000000)[n - 60]
        rejected = 48 <= n < 56
        put(top - 8, 0x1f6d38)
        shape = (0xfffffff0 + n) & 0xffffffff
        put(top - 4, shape)
        put(top, keys)
        put(hits, keys)
        put(hits + 4, count)
        put(0x4ecc10, 0x61000000)
        put(0x6100002c, surfaces)
        put(0x474c24, 0, 2)
        put(0x4f9b50, 0x61000400)
        put(0x61000401, 0 if rejected else 0xffffffff)
        kinds = []
        for i in range(count if count < 0x80000000 else 0):
            kind = 2 if 32 <= n < 40 or (16 <= n < 32 and (i + n) % 3 == 0) else 1
            index = (i * 13 + n) % 227 if n % 4 or n >= 48 else 3
            kinds.append(kind)
            put(keys + i * 4, (kind << 29) | (rng.randrange(8192) << 16) | index)
            put(surfaces + index * 8 + 4, 8 if 48 <= n < 60 and i % 2 == 0 else 0x41, 1)
            put(surfaces + index * 8 + 5, i, 1)
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[4:8] = top - 8, top + 0x100 + n % 16, hits, shape
        rows.append(dict(id=n, name=f'surface-{n}', entry=0x1f6fa0, gp=gp, targets=targets.hex(),
                         eflags=0x202 | (rng.getrandbits(12) & 0x8d5), kinds=kinds,
                         xmm=[[rng.getrandbits(32) for _ in gp] for _ in gp],
                         before_fp=[(0x7f, 0x27f, 0x37f)[n % 3] | ((n % 4) << 10), (n * 0x101) & 0x473f,
                                    0x1f80 | ((n % 4) << 13) | (0, 0x40, 0x8000, 0x8040)[(n // 4) % 4] | (n % 64)],
                         live_x87=[], banks=[dict(address=b, before=data.hex()) for b, data in banks.items()],
                         return_pc=0x1f6d38, source=keys, matrix=shape, max_steps=8000, stop_before_entries=[0x1f6d38], stop=0x1f6d38))
    observed, proof = physical_original(image, rows, scratch, entries=(0x1f6fa0, 0x1f76a0),
                                        regions=REGIONS, trace_extended=True, preserve_x87_prefix=True,
                                        capture_boundary_x87=True)
    for row, end in zip(rows, observed['cases'], strict=True):
        if (row['id'] != end['id'] or not end['completed'] or end['stopped_at'] != row['stop']
                or not end['live_x87_unchanged']):
            raise ValueError('Wrong surface loop endpoint')
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=end['writes'])
        for initial, measured in zip(row['banks'], end['banks'], strict=True):
            if initial['address'] != measured['address']:
                raise ValueError('Original input bank moved')
            initial['after'] = measured['after']
    proof.update(targets=targets.hex(), ordered_stores=sum(len(row['writes']) for row in rows))
    return rows, proof

def exercise(binary, fixture, env, report):
    report['results'] = {}
    env[STATS] = '1'
    for option in ('', *SWITCHES):
        launch = env.copy()
        command = [binary, fixture]
        if option:
            launch['HALO2_' + option] = '1'
            command.append('reference')
        run = subprocess.run(command, env=launch, text=True, capture_output=True, timeout=60)
        if run.returncode:
            raise ValueError(f'Surface filter comparison failed ({option}): {run.stderr[-1024:]}')
        values = json.loads(run.stdout)
        lines = re.findall(r'^Native surface filters: (.*)$', run.stderr, re.M)
        counters = [{k: int(n) for k, n in re.findall(r'(\w+)=(\d+)', line)} for line in lines]
        expected = {k: v for k, v in values.items() if k not in ('pairs', 'faults')}
        provider_off = option in ('REFERENCE_FRAME_INSTANCE_QUERY', 'REFERENCE_NATIVE_FRAME_TICK',
                                  'REFERENCE_PHYSICS_WORLD_LEAVES', 'VERIFY_PHYSICS_WORLD_LEAVES',
                                  'REFERENCE_LITERAL_INSTRUCTIONS', 'REFERENCE_SOURCE_CALL_WORD_STORES',
                                  'INSTRUCTION_CENSUS')
        count = 0 if provider_off else 120
        control = dict(pairs=128, faults=0, keys=0, checked=0, reuses=0, stores=0, batches=0, calls=count,
                       policy=count, inputs=0, writes=0)
        direct = dict(pairs=1190, faults=774, keys=479, checked=360, reuses=304, stores=1437,
                      batches=64, calls=1118, policy=511, inputs=124, writes=419)
        if values != (control if option else direct) or counters != ([expected] if values['calls'] else []):
            raise ValueError(f'Unexpected surface counts for {option}: {values}, {counters}')
        report['results'][option or 'direct'] = values


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    if sha(args.xbe) != PIN:
        raise ValueError('Expected the English TU1.5 executable')
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as work:
        scratch = Path(work)
        report = dict(scratch=work, sanitizers=args.sanitizers, retained_large_artifacts=[], xbe_sha256=PIN,
                      source_sha256=sources(), owner=binding.ORIGINAL)
        binding.reference((ROOT / WORLD).read_text())
        rows, report['physical'] = cases(Xbe(args.xbe), scratch)
        fixture, binary = scratch / 'surfaces.json', scratch / 'compare'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler, '-std=c++20', '-O1' if args.sanitizers else '-O2', '-DNDEBUG',
                   '-fno-fast-math', '-frounding-math', '-ffp-contract=off', '-pthread',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
                   '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'),
                   *(str(ROOT / path) for path in (TEST, *UNITS[:3])), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'))
        subprocess.run(command, check=True, timeout=360)
        report['compiler_command'] = command
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
        exercise(binary, fixture, env, report)
        if sources() != report['source_sha256'] or sha(args.xbe) != PIN:
            raise ValueError('Surface inputs changed during comparison')
    report['passed'] = not scratch.exists()
    if not report['passed']:
        raise RuntimeError('Surface fixture was retained')
    if args.report:
        args.report.parent.mkdir(exist_ok=True, parents=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report['results']['direct']))


if __name__ == '__main__':
    main()
