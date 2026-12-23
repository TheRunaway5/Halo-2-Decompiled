#!/usr/bin/env python3
"""Exercise the actual installed TU1.5 movement service entries in managed scratch."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

import native_frame_misc_replacements as binding
import native_frame_move_services as services
from specialize_native_operands import specialize


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_move_services_tests.cpp'
HEADER = ROOT / 'src/gameplay/units/native_tu15_move_services.hpp'


def fixtures(work):
    source = SOURCE.read_text()
    installed, _ = specialize(source)
    selected = next(line for line in source.splitlines() if line.startswith('std::uint32_t selected('))
    code = [selected]
    for key, item in services.owners().items():
        if binding.OWNERS.get(key) != item or not binding.admitted(source, key):
            raise ValueError(f'Missing authenticated movement service {key}')
        original = binding.body(source, key)
        candidate = binding.body(installed, key)[0]
        replay = binding.reference(key, original)
        if replay not in installed or binding.prefix(key, original) not in candidate:
            raise ValueError(f'Missing service replay or native entry {key}')
        mapping = f'case 0x{key}u:return 0x{key}u;'
        changed = source.replace(mapping, f'case 0x{key}u:return 0u;', 1)
        if binding.admitted(changed, key) or binding.admitted(source.replace(original[0], ''), key):
            raise ValueError(f'Accepted altered service {key}')
        for target in item['dispatched']:
            if binding.admitted(source + f'\nstatic void run_{target}(WorldState &s) {{\n}}\n', key):
                raise ValueError(f'Accepted altered call route {target}')
        code.append(original[0].replace('static void run_', 'static void original_', 1))
        code.append(replay)
        # Retain all genuine call continuations. Expose entry refusal to the
        # differential so an entirely translated call cannot pass silently.
        candidate = candidate.replace('static void run_', 'static bool candidate_', 1)
        candidate = candidate.replace('return;', 'return true;')
        if item['continuations']:
            candidate = candidate.replace('case 0xffffffffu:break;', 'case 0xffffffffu:return false;')
        else:
            candidate = candidate.replace('==0)return true;', '==0)return true; else return false;')
        code.append(candidate)
    (work / 'move_services.inc').write_text('\n'.join(code))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=512)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--sanitize', action='store_true')
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH') or args.cases < 32:
        parser.error('Run through tools/run_test.py with at least 32 cases')
    inputs = (SOURCE, HEADER, TEST, ROOT / 'src/physics/runtime/native_tu15_move_queries.hpp',
              Path(binding.__file__), Path(services.__file__), Path(__file__),
              ROOT / 'tools/specialize_native_operands.py', ROOT / 'tests/native_tu15_frame_misc_harness.hpp')
    hashes = {str(path.relative_to(ROOT)): hashlib.sha256(path.read_bytes()).hexdigest() for path in inputs}
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as scratch:
        work = Path(scratch)
        fixtures(work)
        binary = work / 'movement'
        flags = [os.environ.get('CXX', 'c++'), '-std=c++20', '-O2', '-fno-fast-math',
                 '-ffp-contract=off', '-frounding-math', '-Iinclude', '-Isrc']
        if args.sanitize:
            flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        subprocess.run([*flags, '-I' + scratch, TEST, '-o', binary], cwd=ROOT, check=True)
        env = os.environ.copy()
        for key in ('HALO2_REFERENCE_MOVE_SERVICES', 'HALO2_VERIFY_MOVE_SERVICES', 'HALO2_CENSUS_NATIVE_BRIDGES'):
            env.pop(key, None)
        results = {}
        for mode in ('normal', 'verify', 'census', 'reference'):
            output = subprocess.run([binary, str(args.cases), mode], cwd=work, env=env,
                                    text=True, stdout=subprocess.PIPE, check=True).stdout
            results[mode] = json.loads(output)
            print(mode, output.strip())
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(flags=flags, sha256=hashes, cases=args.cases, results=results),
                                          indent=2, sort_keys=True) + '\n')


if __name__ == '__main__':
    main()
