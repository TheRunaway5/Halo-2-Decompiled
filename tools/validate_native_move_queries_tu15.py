#!/usr/bin/env python3
"""Run pinned TU1.5 movement queries with tools/run_test.py."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

import native_frame_misc_replacements as binding
import native_frame_move_queries as queries

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_move_queries_tests.cpp'
HEADER = ROOT / 'src/physics/runtime/native_tu15_move_queries.hpp'


def fixtures(scratch):
    source = SOURCE.read_text()
    owners = queries.owners()
    if any(k not in binding.BOUND or binding.OWNERS[k] != v for k, v in owners.items()):
        raise ValueError('Missing movement query binding')
    installed, names = binding.install(source, source, list(owners))
    if names != list(owners):
        raise ValueError(f'Unexpected query bindings {names}')
    code = []
    for key, item in owners.items():
        original = binding.body(source, key)
        prefix = binding.prefix(key, original)
        candidate = binding.body(installed, key)[0]
        reference = binding.reference(key, original)
        if reference not in installed or prefix not in candidate:
            raise ValueError(f'Missing replay or entry {key}')
        if binding.admitted(source.replace(original[0], original[0].replace('instruction(', 'instruction( ', 1)), key):
            raise ValueError(f'Accepted a changed query {key}')
        for target in item['direct']:
            if binding.admitted(source.replace(binding.body(source, target)[0], ''), key):
                raise ValueError(f'Accepted missing child {target}')
            code.append(f'void run_{target}(WorldState &s) {{ child(s, 0x{target}u); }}')
        code.append(original[0].replace('static void run_', 'static void original_', 1))
        code.append(reference)
        # Keep the installed switch and continuation body. Expose a refused
        # entry to the test so a translated fallback cannot pass silently.
        candidate = candidate.replace('static void run_', 'static bool candidate_', 1)
        candidate = candidate.replace('return;', 'return true;')
        if queries.RESUME[key]:
            candidate = candidate.replace('case 0xffffffffu:break;', 'case 0xffffffffu:return false;')
        else:
            candidate = candidate.replace('==0)return true;', '==0)return true; else return false;')
        code.append(candidate)
    (scratch / 'move_queries.inc').write_text('\n'.join(code))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=512)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--sanitize', action='store_true')
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH') or args.cases < 32:
        parser.error('Run through tools/run_test.py with at least 32 cases')
    inputs = (SOURCE, TEST, HEADER, Path(queries.__file__), Path(__file__))
    hashes = {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in inputs}
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as work:
        scratch = Path(work)
        fixtures(scratch)
        binary = scratch / 'movement'
        command = [os.environ.get('CXX', 'c++'), '-std=c++20', '-O2', '-fno-fast-math',
                   '-ffp-contract=off', '-frounding-math', '-Iinclude', '-Isrc']
        if args.sanitize:
            command += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        subprocess.run([*command, '-I' + work, TEST, '-o', binary], cwd=ROOT, check=True)
        env = os.environ.copy()
        for key in ('HALO2_REFERENCE_MOVE_QUERIES', 'HALO2_VERIFY_MOVE_QUERIES', 'HALO2_CENSUS_NATIVE_BRIDGES'):
            env.pop(key, None)
        results = {}
        for mode in ('normal', 'verify', 'census', 'reference'):
            output = subprocess.run([binary, str(args.cases), mode], cwd=scratch, env=env,
                                    text=True, stdout=subprocess.PIPE, check=True).stdout
            results[mode] = json.loads(output)
            print(mode, output.strip())
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(flags=command, sha256=hashes, results=results),
                                          indent=2, sort_keys=True) + '\n')


if __name__ == '__main__':
    main()
