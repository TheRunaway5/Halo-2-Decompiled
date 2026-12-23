#!/usr/bin/env python3
"""Differential for TU1.5 movement contact and sound owners. Run under tools/run_test.py."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

import native_frame_move_contacts as binding

ROOT = Path(__file__).resolve().parents[1]
TEST = ROOT / 'tests/native_tu15_move_contacts_tests.cpp'
SPECIALIZE = ROOT / 'tools/specialize_native_operands.py'
SOURCES = {
    ROOT / 'src/physics/physics_live_support_tu15_generated.cpp': '--bind-live-support-native-entries',
    ROOT / 'src/runtime/source_map_world_support_tu15_generated.cpp': '--bind-map-world-crt',
}
INPUTS = (*SOURCES, TEST, Path(__file__), Path(binding.__file__), ROOT / 'src' / binding.HEADER,
          ROOT / 'src/physics/runtime/native_tu15_move_unit.hpp',
          ROOT / 'src/physics/runtime/native_tu15_motion_call.hpp',
          ROOT / 'src/physics/runtime/native_tu15_object_tick.hpp',
          ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
          ROOT / 'tests/native_tu15_movement_differential.hpp')


def hashes():
    return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in INPUTS}


def reject_changes(raw, prepared, entry, original, installed):
    count = 0
    for left, right in (
            (raw.replace(original, original.replace('{\n', '{\n ', 1), 1), prepared),
            (raw.replace('case 0x' + entry + 'u:run_', 'case 0x1u:run_', 1), prepared),
            (raw, prepared.replace(installed, installed.replace('switch(', 'switch (', 1), 1)),
            (raw, prepared.replace(installed, installed.replace('return;', 'return ;'), 1))):
        try:
            binding.install(left, right)
        except ValueError:
            count += 1
        else:
            raise ValueError('Altered TU1.5 contact body or route admitted: ' + entry)
    return count


def fixtures(scratch, specialize, compiler, syntax):
    direct, bodies, cases = set(), [], []
    pins, rejections = {}, 0
    for source, option in SOURCES.items():
        raw = source.read_text()
        if specialize:
            output = scratch / source.name
            subprocess.run([sys.executable, '-B', str(SPECIALIZE), '--source', str(source),
                            '--output', str(output), option], cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
            if syntax:
                subprocess.run([compiler, '-std=c++20', '-Isrc', '-Iinclude', '-Wno-ignored-attributes',
                                '-fsyntax-only', str(output)], check=True, cwd=ROOT)
            prepared = output.read_text()
        else:
            prepared, _ = binding.install(raw, raw)
        rebound, names = binding.install(raw, prepared)
        if prepared != rebound or list(names) != list(binding.group(raw)):
            raise ValueError('Movement contact owners omitted or repeated')
        for entry in names:
            original = binding.authenticate(raw, entry)
            installed = binding.body(prepared, entry)
            rejections += reject_changes(raw, prepared, entry, original, installed)
            targets, _, _, continuations = binding.calls(original)
            direct.update(targets)
            pins[entry] = dict(source=binding.digest(original), installed=binding.digest(installed),
                               continuations=continuations)
            bodies.append(original.replace('static void run_', 'static void original_', 1))
            # Preserve the real continuation table and all instructions. The
            # boolean distinguishes a refused entry from a completed call.
            prefix = binding.prefix(entry, original)
            if prefix not in installed:
                raise ValueError('Missing native movement bridge ' + entry)
            candidate = installed.replace(prefix, '', 1).replace('static void run_', 'static bool candidate_', 1)
            candidate = candidate.replace('return;', 'return true;')
            prefix = prefix.replace('case 0u:return;', 'case 0u:return true;')
            prefix = prefix.replace('case 0xffffffffu:break;', 'case 0xffffffffu:return false;')
            bodies.append(candidate.replace('{\n', '{\n' + prefix, 1))
            cases.append(f'case 0x{entry}u:return check(entry,n,c,t,original_{entry},candidate_{entry});')
    stubs = [f'void run_{child}(WorldState& s) {{ child(s,0x{child}u); }}' for child in sorted(direct)]
    (scratch / 'move_contacts_bodies.inc').write_text('\n'.join(stubs + bodies))
    (scratch / 'move_contacts_cases.inc').write_text('\n'.join(cases))
    return pins, rejections


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=900)
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--specialize', action='store_true', help='Run both full units through the live installer')
    parser.add_argument('--syntax', action='store_true', help='Also syntax-check both prepared units')
    parser.add_argument('--compiler', default=os.environ.get('CXX', 'c++'))
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    if args.cases < 16 or not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Run via tools/run_test.py with at least 16 cases')
    before = hashes()
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as path:
        scratch = Path(path)
        pins, rejections = fixtures(scratch, args.specialize or args.syntax, args.compiler, args.syntax)
        binary = scratch / 'contacts'
        flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off']
        if args.sanitize:
            flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        command = [args.compiler, *flags, '-Iinclude', '-Isrc', '-I' + path,
                   str(TEST.relative_to(ROOT)), '-o', str(binary)]
        subprocess.run(command, cwd=ROOT, check=True)
        results = {}
        env = os.environ.copy()
        for key in ('HALO2_REFERENCE_MOVE_CONTACTS', 'HALO2_CENSUS_NATIVE_BRIDGES'):
            env.pop(key, None)
        for mode in ('normal', 'census'):
            out = subprocess.check_output([str(binary), str(args.cases), mode], text=True, cwd=scratch, env=env)
            rows = [json.loads(line) for line in out.splitlines()]
            if [row['entry'] for row in rows] != list(pins):
                raise RuntimeError('Missing contact owner in ' + mode)
            for row in rows:
                expected = len(pins[row['entry']]['continuations'])
                if mode == 'normal' and row['resume_sites'] != expected:
                    raise RuntimeError('Untested movement continuation: ' + str(row))
            results[mode] = rows
            print(mode, sum(r['compared'] for r in rows), 'comparisons,',
                  sum(r['faults'] for r in rows), 'faults,', sum(r['resume_sites'] for r in rows), 'continuations')
    if hashes() != before:
        raise RuntimeError('Movement inputs changed during the run')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(
            passed=True, cases=args.cases, source_sha256=before, body_pins=pins,
            specialized=args.specialize or args.syntax, syntax=args.syntax,
            compiler=subprocess.check_output([args.compiler, '--version'], text=True).splitlines()[0],
            command=[s.replace(path, '@SCRATCH@') for s in command],
            rejected_mutations=rejections, results=results), indent=2) + '\n')


if __name__ == '__main__':
    main()
