#!/usr/bin/env python3
"""Differential of TU1.5 effect records, transforms and event updates. Run under tools/run_test.py."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import native_frame_effect_combat as combat
import native_frame_effect_runtime as effect
import specialize_native_operands as specialize

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp'
COMBAT = ROOT / 'src/gameplay/units/source_combat_action_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_effect_runtime_tests.cpp'
SYMBOLS = ROOT / 'src/rendering/effects/source_effect_compiled_symbols_tu15.cpp'
INPUTS = (SOURCE, COMBAT, TEST, Path(__file__), Path(effect.__file__), Path(effect.contact.__file__),
          Path(combat.__file__), ROOT / 'src' / combat.HEADER,
          ROOT / 'src/gameplay/units/native_tu15_effect_colors.hpp',
          ROOT / 'src/gameplay/units/native_tu15_frame_weapon_events.hpp',
          ROOT / 'src/gameplay/units/native_tu15_frame_emitters.hpp',
          ROOT / 'src/gameplay/units/native_tu15_frame_object_reach.hpp',
          ROOT / 'src/physics/runtime/native_tu15_scalar_sse.hpp',
          SYMBOLS, ROOT / 'src/ui/mcc_frontend_string_ids.inc',
          ROOT / 'src/rendering/effects/source_object_function_symbols_tu15.inc',
          *sorted((ROOT / 'src/gameplay/units').glob('native_tu15_effect_runtime*.hpp')),
          ROOT / 'src/physics/runtime/native_tu15_move_contacts.hpp',
          ROOT / 'src/physics/runtime/native_tu15_move_unit.hpp',
          ROOT / 'src/physics/runtime/native_tu15_motion_call.hpp',
          ROOT / 'src/physics/runtime/native_tu15_object_tick.hpp',
          ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
          ROOT / 'tests/native_tu15_movement_differential.hpp')


def hashes():
    return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in INPUTS}


def fixtures(scratch, args):
    binding = combat if args.combat else effect
    source = COMBAT if args.combat else SOURCE
    raw = source.read_text()
    names = ('selected', 'native_single_spill') if args.combat else ('selected', 'canonical_branch', 'native_single_spill')
    helpers = [binding.helper(raw, name) for name in names]
    if args.specialize or args.syntax:
        output = scratch / source.name
        flags = ['--bind-combat-native-entries'] if args.combat else []
        subprocess.run([sys.executable, '-B', str(Path(specialize.__file__)), '--source', str(source),
                        '--output', str(output), *flags], cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
        prepared = output.read_text()
        receipt = json.loads(output.with_suffix('.operands.json').read_text())
        if not set(binding.OWNERS) <= receipt.get('native_frame_owners', {}).keys():
            raise ValueError('Incomplete effect runtime receipt')
        if args.syntax:
            subprocess.run([args.compiler, '-std=c++20', '-Isrc', '-Iinclude', '-Wno-ignored-attributes',
                            '-fsyntax-only', str(output)], check=True, cwd=ROOT)
    else:
        parts = [binding.literal_operands(specialize.INSTRUCTION.sub(
                 r's.instruction_literal(\1);', binding.body(raw, e))) for e in binding.OWNERS]
        prepared = binding.install(raw, '\n'.join(helpers + parts))[0]
    if binding.install(raw, prepared)[0] != prepared:
        raise ValueError('Incomplete or duplicate effect binding')
    rejects, pins, targets, code, cases, coverage = 0, {}, set(), [], [], []
    for entry in binding.OWNERS:
        original = binding.authenticate(raw, entry, helpers[0])
        installed = binding.body(prepared, entry)
        hook = binding.prefix(entry, original)
        for left, right in (
                (raw.replace(original, original.replace('{\n', '{\n ', 1), 1), installed),
                (raw.replace(f'case 0x{entry}u:run_', 'case 0x1u:run_', 1), installed),
                (raw, installed.replace('switch(', 'switch (', 1)),
                (raw, installed.replace('return;', 'return ;'))):
            try:
                binding.bind(left, right, entry, True, helpers[0])
            except ValueError:
                rejects += 1
            else:
                raise ValueError('Altered effect body or route admitted ' + entry)
        direct, _, _, returns = binding.calls(original)
        targets.update(direct)
        pcs = sorted(set(re.findall(r's\.services\.instruction\((0x[a-f0-9]+u)\);', original)))
        pins[entry] = dict(source=binding.digest(original), installed=binding.digest(installed),
                           instruction_count=len(pcs), continuations=returns)
        candidate = installed.replace(hook, '', 1).replace('static void run_', 'bool candidate_', 1)
        candidate = candidate.replace('return;', 'return true;')
        hook = hook.replace('case 0u:return;', 'case 0u:return true;')
        hook = hook.replace('case 0xffffffffu:break;', 'case 0xffffffffu:return false;')
        code.append(original.replace('static void run_', 'void original_', 1))
        code.append(candidate.replace('{\n', '{\n' + hook, 1))
        cases.append(f'case 0x{entry}u:return compare_effect(entry,n,c,t,original_{entry},candidate_{entry});')
        coverage.append(f'case 0x{entry}u:return {{{",".join(pcs)}}};')
    stubs = [f'void run_{target}(WorldState& s) {{ child(s,0x{target}u); }}' for target in sorted(targets)]
    (scratch / 'effect_bodies.inc').write_text('\n'.join(helpers + stubs + code))
    (scratch / 'effect_cases.inc').write_text('\n'.join(cases))
    (scratch / 'effect_coverage.inc').write_text('\n'.join(coverage))
    (scratch / 'effect_entries.inc').write_text(','.join('0x' + e + 'u' for e in pins))
    return pins, rejects


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=500)
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--specialize', action='store_true')
    parser.add_argument('--syntax', action='store_true')
    parser.add_argument('--combat', action='store_true', help='Check CombatAction location and channel owners')
    parser.add_argument('--compiler', default=os.environ.get('CXX', 'c++'))
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    if args.cases < 40 or not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Run via tools/run_test.py with at least 40 cases')
    before = hashes()
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as path:
        scratch = Path(path)
        pins, rejects = fixtures(scratch, args)
        binary = scratch / 'effect'
        flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math']
        if args.sanitize:
            flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        command = [args.compiler, *flags, '-Iinclude', '-Isrc', '-I' + path,
                   str(TEST.relative_to(ROOT)), str(SYMBOLS.relative_to(ROOT)), '-o', str(binary)]
        subprocess.run(command, cwd=ROOT, check=True)
        env = os.environ.copy()
        for key in ('HALO2_REFERENCE_EFFECT_RUNTIME', 'HALO2_CENSUS_NATIVE_BRIDGES',
                    'HALO2_CENSUS_COUNT_NATIVE_REPORTS'):
            env.pop(key, None)
        results = {}
        for mode in ('normal', 'census'):
            out = subprocess.check_output([str(binary), str(args.cases), mode], text=True, cwd=scratch, env=env)
            rows = [json.loads(line) for line in out.splitlines()]
            if [row['entry'] for row in rows] != list(pins):
                raise RuntimeError('Missing effect entry in ' + mode)
            for row in rows:
                expected = len(pins[row['entry']]['continuations'])
                if mode == 'normal' and row['resume_sites'] != expected:
                    raise RuntimeError('Untested effect continuation ' + str(row))
            results[mode] = rows
            print(mode, sum(r['compared'] for r in rows), 'comparisons,',
                  sum(r['faults'] for r in rows), 'faults,', sum(r['resume_sites'] for r in rows),
                  'continuations,', sum(r['sites'] for r in rows), 'original instruction sites')
    if hashes() != before:
        raise RuntimeError('Effect inputs changed during verification')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(
            passed=True, cases=args.cases, source_sha256=before, body_pins=pins,
            specialized=args.specialize or args.syntax, syntax=args.syntax, rejected_mutations=rejects,
            compiler=subprocess.check_output([args.compiler, '--version'], text=True).splitlines()[0],
            command=[s.replace(path, '@SCRATCH@') for s in command], results=results), indent=2) + '\n')


if __name__ == '__main__':
    main()
