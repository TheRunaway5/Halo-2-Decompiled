#!/usr/bin/env python3
"""Replay the four new World entries up to return or the first external child."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

from oracle_smg_firing_1_1 import Xbe
from validate_native_frame_world_observed_tu15 import ROOT, UNIT, TEST, PHANTOM, LOGIC, fixture
from validate_native_tu15_prt_helpers import PIN, physical_original


def digest(data):
    return hashlib.sha256(data).hexdigest()


def hashes():
    sources = [Path(__file__), UNIT, TEST, PHANTOM, ROOT / 'src' / LOGIC,
               ROOT / 'src/physics/runtime/native_tu15_frame_world_queries_boundary.hpp',
               ROOT / 'src/physics/runtime/physics_instruction_remap_tu15.hpp',
               TEST.with_name('native_tu15_frame_world_observed_replay.hpp'),
               ROOT / 'tools/native_frame_world_observed.py',
               ROOT / 'tools/validate_native_frame_world_observed_tu15.py',
               ROOT / 'tools/validate_native_tu15_prt_helpers.py']
    return {str(path.relative_to(ROOT)): digest(path.read_bytes()) for path in sources}


def replay(args, scratch):
    image = Xbe(args.xbe)
    fixture_text = fixture(image, {})
    (scratch / 'world_observed_fixture.inc').write_text(fixture_text)
    program = scratch / 'world_observed_replay'
    command = [args.compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
               '-Iinclude', '-Isrc', '-I' + str(scratch), '-DHALO2_WORLD_OBSERVED_REPLAY',
               str(TEST.relative_to(ROOT)), '-o', str(program)]
    subprocess.run(command, cwd=ROOT, check=True)
    env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
    output = subprocess.check_output([program], cwd=scratch, env=env, text=True)
    rows = [json.loads(line) for line in output.splitlines()]
    actual = [row.pop('result') for row in rows]
    entries = (0x1e0a60, 0x22d0a0, 0x230f60, 0x31f4e0)
    regions = ((0x455000, 4096), (0x46a000, 4096), (0x474000, 4096), (0x48d000, 4096),
               (0x4ec000, 4096), (0x4f5000, 0x3000), (0x4f9000, 4096), (0x50e000, 4096),
               (0x52b000, 4096), (0x52d000, 4096), (0x64000000, 0x6000))
    proof, details = physical_original(image, rows, scratch, entries=entries, regions=regions)
    endpoints, sites = {}, set()
    for row, expected, result in zip(rows, proof['cases'], actual, strict=True):
        if not expected['completed'] or not expected['live_x87_unchanged'] or expected['id'] != row['id']:
            raise ValueError('Original missed its boundary at ' + row['name'])
        stop = expected['stopped_at']
        label = 'returned' if stop == row['stop_pc'] else f'before_{stop:x}'
        counts = endpoints.setdefault(f"{row['entry']:x}", {})
        counts[label] = counts.get(label, 0) + 1
        sites.update(expected['executed_sites'])
        for key, native in result.items():
            original = expected[key]
            if native == original:
                continue
            if key in ('banks', 'writes'):
                pair = next(((a, b) for a, b in zip(native, original) if a != b),
                            (len(native), len(original)))
                native, original = pair
            raise ValueError(f"{row['name']} sample {row['id']} mismatch {key}, "
                             f"native {str(native)[:300]} original {str(original)[:300]}")
    if not set(entries).issubset(sites) or len(rows) != len(entries) * 24:
        raise ValueError('Missing physical World sample')
    returned = sum(e.get('returned', 0) for e in endpoints.values())
    details.update(endpoints=endpoints, returned=returned, child_prefixes=len(rows) - returned,
                   xbe_sha256=PIN, stores=sum(len(result['writes']) for result in actual), sites=len(sites),
                   command=[s.replace(str(scratch), '$SCRATCH') for s in command],
                   fixture_sha256=digest(fixture_text.encode()), result_sha256=digest(output.encode()))
    return details


def main():
    if not __debug__:
        raise RuntimeError('Validation requires assertions')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default=os.environ.get('CXX', 'c++'))
    parser.add_argument('--summary', type=Path)
    args = parser.parse_args()
    if digest(args.xbe.read_bytes()) != PIN:
        raise RuntimeError('Supply the matching English TU1.5 executable')
    inputs = hashes()
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as work:
        result = replay(args, Path(work))
    if hashes() != inputs:
        raise RuntimeError('A World replay input changed')
    print(json.dumps(result))
    if args.summary:
        args.summary.parent.mkdir(parents=True, exist_ok=True)
        args.summary.write_text(json.dumps(dict(inputs=inputs, result=result), indent=2) + '\n')


if __name__ == '__main__':
    main()
