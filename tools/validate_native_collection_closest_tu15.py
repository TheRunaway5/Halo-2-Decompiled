#!/usr/bin/env python3
"""Exercise the authenticated 2E4FE0 -> 2F8630 call through both complete bodies."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile

import native_convex_pair_replacements as binding
import validate_native_convex_pair_tu15 as pair


ROOT = pair.ROOT
TEST = ROOT / 'tests/native_tu15_collection_closest_tests.cpp'
STORAGE = [ROOT / name for name in ('src/runtime/source_runtime_memory.cpp',
           'src/runtime/source_runtime_snapshot_bytes.cpp', 'src/assets/cache_file_snapshot.cpp')]


def fixture(work):
    pair.load(pair.REMAP, 'native_world_leaves_remap_sites').write(work, 'world_sites')
    raw = pair.UNIT.read_text()
    pair.generate(binding, raw, work)
    prepared, installed = binding.install(raw, raw)
    if not {'2e4fe0', '2f8630'} <= set(installed):
        raise ValueError('Both authenticated convex pair owners are required')
    # Reuse the randomized banks, child scripts, timer and selected operands.
    # In this fixture the two owners call each other through the unit's actual
    # route. Neither uses the stand-in from the single-owner comparison.
    shared, marker, _ = pair.TEST.read_text().partition('\nint main(')
    if not marker:
        raise ValueError('Missing convex pair fixture')
    (work / 'closest_fixture.inc').write_text(shared)
    for name, text in (('original', raw), ('installed', prepared)):
        bodies = []
        for key in ('2f4bd0', '2e14e0'):
            body = binding.body(text, key)[0]
            if name == 'original':
                body = binding.ordered(body)
            elif body.count(binding.prefix(key)) != 1:
                raise ValueError(f'Missing installed route for {key}')
            bodies.append(body)
        if 'stand_in_2f8630' in ''.join(bodies):
            raise ValueError('Closest point was stubbed')
        (work / f'closest_{name}.inc').write_text('\n'.join(bodies))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--compiler', default=os.getenv('CXX', 'c++'))
    parser.add_argument('--cases', type=int, default=2048)
    parser.add_argument('--sanitize', action='store_true')
    args = parser.parse_args()
    sources = [Path(__file__), TEST, pair.HEADER, pair.SYSTEMS, pair.UNIT, pair.TEST, pair.HELPER,
               Path(pair.__file__), pair.REMAP, pair.HEADER.with_name('native_tu15_collection_closest.hpp'),
               pair.HEADER.with_name('native_tu15_collection_exchange.hpp'),
               pair.HEADER.with_name('native_tu15_collection_polygon.hpp'),
               ROOT / 'include/halo2/source_runtime_write_protection.hpp', *STORAGE]

    def hashes():
        return {str(path.relative_to(ROOT)): pair.digest(path) for path in sources}

    inputs = hashes()
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as temp:
        work = Path(temp)
        fixture(work)
        flags = (['-O1', '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
                 if args.sanitize else ['-O2'])
        command = [args.compiler, '-std=c++20', '-fno-fast-math', '-ffp-contract=off', '-pthread', *flags,
                   '-I.', '-I' + str(ROOT / 'tests'), '-I' + str(ROOT / 'src'), '-I' + str(ROOT / 'include'),
                   str(TEST), *map(str, STORAGE), '-o', 'closest']
        subprocess.run(command, check=True, cwd=work)
        report = dict(command=command, cases=args.cases, source_sha256=inputs,
                      fixtures={p.name: pair.digest(p) for p in work.glob('*.inc')}, results={})
        for mode in ('native', 'retained', 'verify'):
            env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
            env['HALO2_NATIVE_COLLECTION_STATS'] = '1'
            if mode == 'retained':
                env['HALO2_REFERENCE_COLLECTION_EXCHANGE'] = '1'
            if mode == 'verify':
                env['HALO2_VERIFY_PHYSICS_WORLD_LEAVES'] = '1'
            out = subprocess.run(['./closest', str(args.cases), mode], cwd=work, env=env,
                                 check=True, text=True, stdout=subprocess.PIPE)
            print(mode, out.stdout.strip())
            report['results'][mode] = json.loads(out.stdout)
    if hashes() != inputs:
        raise ValueError('An input changed during testing')
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
