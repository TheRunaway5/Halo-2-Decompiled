#!/usr/bin/env python3
"""Check the installed TU1.5 1F5FE0 polygon against its authenticated body."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile

import native_world_leaves_replacements as binding
import native_world_leaves_remap_sites as remap
import validate_native_world_leaves_tu15 as world

ROOT = world.ROOT
TEST = ROOT / 'tests/native_tu15_collection_polygon_tests.cpp'
STORAGE = [ROOT / name for name in ('src/runtime/source_runtime_memory.cpp',
           'src/runtime/source_runtime_snapshot_bytes.cpp', 'src/assets/cache_file_snapshot.cpp')]


def fixture(work):
    raw = world.UNIT.read_text()
    output, names = binding.install(raw, raw)
    if '1f5fe0' not in names:
        raise ValueError('Authenticated 1F5FE0 is required')
    shared, marker, _ = world.TEST.read_text().partition('\nint main(')
    if not marker:
        raise ValueError('Missing shared polygon fixture')
    (work / 'polygon_fixture.inc').write_text(shared)
    remap.write(work, 'world_sites')
    operands = set()
    for key in world.OWNERS:
        body = binding.reference(binding.body(raw, key)[0])
        (work / f'world_{key}.inc').write_text(body + '\n')
        operands.update(binding.PINS[key][3].items())
    (work / 'world_selected.inc').write_text(''.join(
        f'case 0x{k:x}u:return 0x{v:x}u;\n' for k, v in sorted(operands)))
    body = binding.body(output, '1f16f0')[0]
    if body.count('::bridge_1f5fe0(') != 1:
        raise ValueError('Missing installed polygon bridge')
    (work / 'polygon_installed.inc').write_text(body + '\n')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--compiler', default=os.getenv('CXX', 'c++'))
    parser.add_argument('--cases', type=int, default=4096)
    parser.add_argument('--sanitize', action='store_true')
    args = parser.parse_args()
    files = [Path(__file__), TEST, world.HEADER, world.SYSTEMS, world.UNIT, world.TEST, world.HELPER,
             Path(world.__file__), world.REMAP, world.HEADER.with_name('native_tu15_collection_polygon.hpp'),
             world.HEADER.with_name('native_tu15_collection_exchange.hpp'),
             ROOT / 'include/halo2/source_runtime_write_protection.hpp', *STORAGE]

    def hashes():
        return {str(path.relative_to(ROOT)): world.digest(path) for path in files}

    inputs = hashes()
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as temp:
        work = Path(temp)
        fixture(work)
        flags = (['-O1', '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
                 if args.sanitize else ['-O3'])
        command = [args.compiler, '-std=c++20', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
                   '-pthread', *flags, '-I.', '-I' + str(ROOT / 'tests'), '-I' + str(ROOT / 'src'),
                   '-I' + str(ROOT / 'include'), str(TEST), *map(str, STORAGE), '-o', 'polygon']
        subprocess.run(command, check=True, cwd=work)
        report = dict(command=command, cases=args.cases, source_sha256=inputs,
                      fixtures={p.name: world.digest(p) for p in work.glob('*.inc')}, results={})
        for mode in ('native', 'retained', 'verify'):
            env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
            env['HALO2_NATIVE_COLLECTION_STATS'] = '1'
            if mode == 'retained':
                env['HALO2_REFERENCE_COLLECTION_EXCHANGE'] = '1'
            if mode == 'verify':
                env['HALO2_VERIFY_PHYSICS_WORLD_LEAVES'] = '1'
            out = subprocess.run(['./polygon', str(args.cases), mode], cwd=work, env=env,
                                 check=True, text=True, stdout=subprocess.PIPE)
            print(mode, out.stdout.strip())
            report['results'][mode] = json.loads(out.stdout)
    if hashes() != inputs:
        raise ValueError('A source changed during the comparison')
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
