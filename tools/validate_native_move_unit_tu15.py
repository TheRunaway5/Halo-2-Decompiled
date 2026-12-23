#!/usr/bin/env python3
"""Compare native TU1.5 movement callbacks against the pinned LiveSupport bodies.

Run under tools/run_test.py with -B. Only an optional compact JSON report survives.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

import native_frame_misc_replacements as binding
import native_frame_move_unit as movement

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_move_unit_tests.cpp'
INPUTS = (SOURCE, TEST, Path(__file__), Path(movement.__file__),
          ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
          ROOT / 'tests/native_tu15_movement_differential.hpp',
          ROOT / 'src/physics/runtime/native_tu15_move_unit.hpp',
          ROOT / 'src/physics/runtime/native_tu15_motion_call.hpp',
          ROOT / 'src/physics/runtime/native_tu15_object_tick.hpp')


def hashes():
    return {str(path.relative_to(ROOT)): hashlib.sha256(path.read_bytes()).hexdigest() for path in INPUTS}


def fixtures(scratch):
    raw = SOURCE.read_text()
    owners = movement.owners()
    for key, owner in owners.items():
        if key not in binding.BOUND or binding.OWNERS[key] != owner:
            raise RuntimeError(f'Movement binding missing from the default set: {key}')
    prepared, names = binding.install(raw, raw, list(owners))
    if names != list(owners):
        raise RuntimeError('Unexpected installed entries: ' + str(names))
    direct = sorted({target for rec in owners.values() for target in rec['direct']})
    code = [f'void run_{t}(WorldState &s) {{ child(s, 0x{t}u, 0); }}' for t in direct]
    tests = []
    rejects = 0
    for key, owner in owners.items():
        found = binding.body(raw, key)
        prefix = binding.prefix(key, found)
        reference = binding.reference(key, found)
        if prefix not in binding.body(prepared, key)[0] or reference not in prepared:
            raise RuntimeError(f'Movement bridge or replay not installed for {key}')
        mutations = [raw.replace(found[0], found[0].replace('instruction(', 'instruction( ', 1), 1)]
        for t in owner['direct']:
            child = binding.body(raw, t)[0]
            mutations.append(raw.replace(child, '', 1))
        for t in owner['dispatched']:
            mutations.append(raw + f'\nstatic void run_{t}(WorldState &s) {{\n}}\n')
        for changed in mutations:
            if changed == raw or binding.admitted(changed, key):
                raise RuntimeError(f'Modified source or route admitted for {key}')
            rejects += 1
        code.append(found[0].replace('static void run_', 'static void original_', 1))
        code.append(reference)
        # Keep the installed continuation table and every retained instruction.
        # A bool result exposes a declined entry separately from completed work.
        candidate = binding.body(prepared, key)[0].replace(prefix, '', 1)
        candidate = candidate.replace('static void run_', 'static bool candidate_', 1)
        candidate = candidate.replace('return;', 'return true;')
        prefix = prefix.replace('case 0u:return;', 'case 0u:return true;')
        prefix = prefix.replace('case 0xffffffffu:break;', 'case 0xffffffffu:return false;')
        code.append(candidate.replace('{', '{' + prefix, 1))
        tests.append(f'case 0x{key}u: return check(entry, n, c, t, original_{key}, candidate_{key});')
    (scratch / 'move_unit_bodies.inc').write_text('\n'.join(code))
    (scratch / 'move_unit_cases.inc').write_text('\n'.join(tests))
    return {key: record['pin'] for key, record in owners.items()}, rejects


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=1200)
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    if args.cases < 16:
        parser.error('At least 16 cases are required for branch and fault coverage')
    if not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Run via tools/run_test.py')
    before = hashes()
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as owned:
        scratch = Path(owned)
        pins, rejects = fixtures(scratch)
        binary = scratch / 'movement'
        compiler = os.environ.get('CXX', 'c++')
        flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off']
        if args.sanitize:
            flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        command = [compiler, *flags, '-Iinclude', '-Isrc', '-I' + str(scratch), str(TEST.relative_to(ROOT)),
                   '-o', str(binary)]
        subprocess.run(command, cwd=ROOT, check=True)
        results = {}
        env = os.environ.copy()
        for key in ('HALO2_REFERENCE_MOVE_UNIT', 'HALO2_VERIFY_MOVE_UNIT', 'HALO2_CENSUS_NATIVE_BRIDGES'):
            env.pop(key, None)
        for mode in ('normal', 'verify', 'census'):
            proc = subprocess.run([str(binary), str(args.cases), mode], cwd=scratch, text=True,
                                  stdout=subprocess.PIPE, check=True, env=env)
            rows = [json.loads(line) for line in proc.stdout.splitlines()]
            if [r['entry'] for r in rows] != list(pins):
                raise RuntimeError(f'Missing entry in {mode}: {rows}')
            if mode != 'census' and any(r['resume_sites'] != len(movement.RESUME[r['entry']]) for r in rows):
                raise RuntimeError(f'Missing continuation in {mode}: {rows}')
            if mode != 'normal' and rows[-1]['coverage'] != (1 << rows[-1]['branches']) - 1:
                raise RuntimeError(f'Missing movement path in {mode}: {rows[-1]}')
            results[mode] = rows
            print(mode, sum(r['compared'] for r in rows), 'comparisons,',
                  sum(r['faults'] for r in rows), 'faults,', rows[-1]['branches'], 'branch markers')
    if hashes() != before:
        raise RuntimeError('Movement sources changed during the run')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(
            passed=True, cases=args.cases, source_sha256=before, body_pins=pins,
            compiler=subprocess.check_output([compiler, '--version'], text=True).splitlines()[0],
            command=[s.replace(str(scratch), '@SCRATCH@') for s in command],
            rejected_mutations=rejects, results=results), indent=2) + '\n')


if __name__ == '__main__':
    main()
