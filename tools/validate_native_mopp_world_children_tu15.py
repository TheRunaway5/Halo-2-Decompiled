#!/usr/bin/env python3
"""Compare nested native collision queries with TU1.5 instructions on i386.

Run via tools/run_test.py with the project's Python environment. Each case
starts from the same registers and bytes on both paths. The original receives
no native outcomes. The JSON report keeps counts and hashes only.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

from validate_native_tu15_prt_helpers import PIN, physical_original
from oracle_smg_firing_1_1 import Xbe


ROOT = Path(__file__).resolve().parents[1]
SOURCES = (
    'tools/mopp_world_children_tu15.cpp',
    'src/runtime/source_runtime_memory.cpp',
    'src/runtime/source_runtime_snapshot_bytes.cpp',
    'src/assets/cache_file_snapshot.cpp',
)
INPUTS = SOURCES + (
    'tests/native_tu15_collection_mopp_tests.hpp',
    'tests/native_tu15_collection_segments_tests.hpp',
    'src/physics/runtime/native_tu15_mopp_aabb_traversal.hpp',
    'src/physics/runtime/native_tu15_collection_mopp.hpp',
    'src/physics/runtime/native_tu15_collection_exchange.hpp',
    'include/halo2/native_tu15_mopp_aabb_traversal_kernel.hpp',
    'tools/validate_native_mopp_world_children_tu15.py',
    'tools/validate_native_tu15_prt_helpers.py',
)


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def replay(image, folder, report):
    command = ['c++', '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
               '-pthread', '-Iinclude', '-Isrc', '-Itests', *SOURCES, '-o', str(folder / 'children')]
    report['compile'] = command
    env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_REFERENCE_')}
    env.update(HALO2_NATIVE_COLLECTION_STATS='1', TMPDIR=str(folder))
    subprocess.run(command, cwd=ROOT, env=env, check=True, timeout=300)
    inputs, direct = [], []
    for reference in (False, True):
        if reference:
            env['HALO2_REFERENCE_MOPP_CHILDREN'] = '1'
        result = subprocess.run([folder / 'children'], capture_output=True, env=env, timeout=60)
        if result.returncode:
            raise ValueError(result.stderr.decode()[-2000:])
        rows = [json.loads(line) for line in result.stdout.splitlines()]
        values = [row.pop('result') for row in rows]
        if not reference:
            inputs, direct = rows, values
        else:
            variants = (0, 1, 2, 3, 4, 8, 9, 10, 11)
            if rows != inputs or len(rows) != 64 * len(variants):
                raise ValueError('Native and control inputs differ or coverage changed')
            for row, expected, observed in zip(rows, values, direct, strict=True):
                variant = variants[(row['id'] // 4) % len(variants)]
                count = 2 if variant >= 4 else 1
                # Only the nested frame that straddles a page needs the ordinary call.
                routed = int(variant == 10)
                if (expected['direct'] or observed['routed'] != routed or expected['routed'] != count or
                        observed['direct'] != count - routed):
                    raise ValueError(f"Unexpected route at {row['name']}")
                for field in ('gp', 'eflags', 'xmm', 'fp', 'after', 'stores'):
                    if expected[field] != observed[field]:
                        raise ValueError(f"Routed control differs at {row['name']} in {field}")
    proof, details = physical_original(image, inputs, folder, entries=(0x309940,),
                                       regions=((0x600fe000, 8192),), preserve_x87_prefix=True)
    report['original'] = details
    for row, expected, observed in zip(inputs, proof['cases'], direct, strict=True):
        if (not expected['completed'] or expected['stopped_at'] != row['stop_pc'] or
                expected['id'] != row['id'] or not expected['live_x87_unchanged']):
            raise ValueError(f"Original missed its boundary at {row['name']}")
        hardware = dict(gp=expected['boundary_gp'], eflags=expected['boundary_eflags'],
                        xmm=expected['boundary_xmm'], fp=expected['after_fp'],
                        stores=len(expected['writes']), after=expected['banks'][0]['after'])
        for field, value in hardware.items():
            if value != observed[field]:
                detail = '' if field == 'after' else f" ({value} vs {observed[field]})"
                raise ValueError(f"Original differs at {row['name']} in {field}{detail}")
    report.update(cases=len(inputs), totals={k: sum(x[k] for x in direct)
                                            for k in ('direct', 'returned', 'appended', 'stores')})


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = os.environ.get('HALO2_TEST_SCRATCH')
    if not scratch:
        parser.error('Run through tools/run_test.py')
    if not args.xbe.is_file():
        return 77
    if sha(args.xbe) != PIN:
        parser.error('Expected the English TU1.5 image')
    sources = {p: sha(ROOT / p) for p in INPUTS}
    report = dict(passed=False, sources=sources, xbe_sha256=PIN, retained_large_artifacts=[])
    try:
        with tempfile.TemporaryDirectory(dir=scratch) as tmp:
            replay(Xbe(args.xbe), Path(tmp), report)
        if sources != {p: sha(ROOT / p) for p in INPUTS} or sha(args.xbe) != PIN:
            raise ValueError('Replay input changed')
        report['passed'] = True
    except Exception as error:
        report['error'] = str(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')
    print('Passed', report['cases'], 'original World queries', report['totals'])
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
