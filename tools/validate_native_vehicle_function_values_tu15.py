#!/usr/bin/env python3
"""Check TU1.5 object contact, vehicle commands or vehicle values in both symbol namespaces."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import native_frame_move_contacts as contacts
import native_frame_object_contact as contact
import native_vehicle_function_opening_replacements as opening
import native_vehicle_function_values as values
import native_frame_vehicle_command as commands
import specialize_native_operands as specialize

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
VALUES_TEST = ROOT / 'tests/native_tu15_vehicle_function_values_tests.cpp'
COMMAND_TEST = ROOT / 'tests/native_tu15_vehicle_command_tests.cpp'
CONTACT_TEST = ROOT / 'tests/native_tu15_object_contact_tests.cpp'
SYMBOLS = ROOT / 'src/rendering/effects/source_effect_compiled_symbols_tu15.cpp'
INPUTS = (SOURCE, Path(__file__), Path(contacts.__file__),
          ROOT / 'src/physics/runtime/native_tu15_move_unit.hpp',
          ROOT / 'src/physics/runtime/native_tu15_motion_call.hpp',
          ROOT / 'src/physics/runtime/native_tu15_object_tick.hpp',
          ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
          ROOT / 'tests/native_tu15_movement_differential.hpp')


def hashes(binding):
    if binding is not values:
        extra = [COMMAND_TEST if binding is commands else CONTACT_TEST, ROOT / 'src' / contacts.HEADER]
    else:
        extra = [VALUES_TEST, SYMBOLS, Path(opening.__file__),
                 ROOT / 'src/gameplay/objects/native_tu15_vehicle_function_opening.hpp',
                 ROOT / 'src/rendering/effects/source_object_function_symbols_tu15.inc',
                 ROOT / 'src/ui/mcc_frontend_string_ids.inc']
    files = (*INPUTS, *extra, Path(binding.__file__), ROOT / 'src' / binding.HEADER)
    return {str(path.relative_to(ROOT)): hashlib.sha256(path.read_bytes()).hexdigest() for path in files}


def scoped(source, binding):
    # Reuse the exact installer's literal instruction, POP and opening passes.
    # The full prepared-body pins apply to this small fixture as well.
    pieces = []
    for key in binding.OWNERS:
        original = binding.authenticate(source, key)
        mapped = specialize.INSTRUCTION.sub(r's.instruction_literal(\1);', original)
        pieces.append(specialize.group_literal_stack_pops(mapped)[0])
    prepared = '\n'.join(pieces)
    if binding is values:
        prepared = opening.install(source, prepared)
    return binding.install(source, prepared)[0]


def fixtures(scratch, args, binding):
    raw = SOURCE.read_text()
    if args.specialize or args.syntax:
        output = scratch / SOURCE.name
        subprocess.run([sys.executable, '-B', str(Path(specialize.__file__)), '--source', str(SOURCE),
                        '--output', str(output), '--bind-live-support-native-entries'],
                       cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
        prepared = output.read_text()
        receipt = json.loads(output.with_suffix('.operands.json').read_text())
        if ((binding is values and 'f9270' in receipt.get('native_partial_frame_owners', {})) or
                not set(binding.OWNERS) <= receipt.get('native_frame_owners', {}).keys()):
            raise RuntimeError('Incomplete live owner receipt')
        if args.syntax:
            subprocess.run([args.compiler, '-std=c++20', '-Isrc', '-Iinclude', '-Wno-ignored-attributes',
                            '-fsyntax-only', str(output)], check=True, cwd=ROOT)
    else:
        prepared = scoped(raw, binding)
    if binding.install(raw, prepared)[0] != prepared:
        raise ValueError('Missing or duplicate live owner installation')
    code, cases, pins = [], [], {}
    if binding is commands:
        code.append(commands.cosine(raw))
    elif binding is values:
        code.append(re.search(r'^std::uint32_t canonical_branch\([^\n]+', raw, re.M)[0])
    rejects = 0
    for key in binding.OWNERS:
        original = binding.authenticate(raw, key)
        installed = binding.body(prepared, key)
        hook = binding.prefix(key, original)
        if hook not in installed:
            raise ValueError('Live owner bridge omitted ' + key)
        for left, right in (
                (raw.replace(original, original.replace('{\n', '{\n ', 1), 1), prepared),
                (raw.replace('case 0x' + key + 'u:run_', 'case 0x1u:run_', 1), prepared),
                (raw, prepared.replace(installed, installed.replace('switch(', 'switch (', 1), 1)),
                (raw, prepared.replace(installed, installed.replace('return;', 'return ;'), 1))):
            try:
                binding.install(left, right)
            except ValueError:
                rejects += 1
            else:
                raise RuntimeError('Changed route or body admitted ' + key)
        pins[key] = dict(source=binding.digest(original), installed=binding.digest(installed),
                         continuations=binding.calls(original)[3])
        if binding is contact:
            pcs = sorted(set(re.findall(r's\.services\.instruction\((0x[0-9a-f]+u)\);', original)))
            (scratch / 'object_contact_pcs.inc').write_text(','.join(pcs))
            pins[key]['instruction_count'] = len(pcs)
        # Report the decision to the caller. A resumed branch still executes
        # the installed retained code, including its full POP fast paths.
        candidate = installed.replace(hook, '', 1).replace('static void run_', 'bool candidate_', 1)
        candidate = candidate.replace('return;', 'return true;')
        hook = hook.replace('case 0u:return;', 'case 0u:return true;')
        hook = hook.replace('case 0xffffffffu:break;', 'case 0xffffffffu:return false;')
        code.append(original.replace('static void run_', 'void original_', 1))
        code.append(candidate.replace('{\n', '{\n' + hook, 1))
        count = 'exhaustive,' if binding is values else ''
        cases.append(f'case 0x{key}u:return run_case(entry,n,{count}c,totals,original_{key},candidate_{key});')
    prefix = {commands: 'vehicle_command', values: 'vehicle_value', contact: 'object_contact'}[binding]
    (scratch / (prefix + '_bodies.inc')).write_text('\n'.join(code))
    (scratch / (prefix + '_cases.inc')).write_text('\n'.join(cases))
    return pins, rejects


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=1400)
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--specialize', action='store_true')
    parser.add_argument('--syntax', action='store_true')
    group = parser.add_mutually_exclusive_group()
    group.add_argument('--commands', action='store_true', help='Check the command and orientation owners')
    group.add_argument('--contact', action='store_true', help='Check object sweep and basis updates')
    parser.add_argument('--compiler', default=os.environ.get('CXX', 'c++'))
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH') or args.cases < 120:
        parser.error('Run via tools/run_test.py with at least 120 cases')
    binding = contact if args.contact else commands if args.commands else values
    before = hashes(binding)
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as path:
        scratch = Path(path)
        pins, rejects = fixtures(scratch, args, binding)
        flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off']
        if args.sanitize:
            flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        binary = scratch / 'vehicle'
        inputs = {contact: [CONTACT_TEST], commands: [COMMAND_TEST], values: [VALUES_TEST, SYMBOLS]}[binding]
        command = [args.compiler, *flags, '-Iinclude', '-Isrc', '-I' + path,
                   *(str(p.relative_to(ROOT)) for p in inputs), '-o', str(binary)]
        subprocess.run(command, check=True, cwd=ROOT)
        env = os.environ.copy()
        for key in ('HALO2_REFERENCE_VEHICLE_FUNCTION_OPENING', 'HALO2_REFERENCE_VEHICLE_FUNCTION_VALUES',
                    'HALO2_CENSUS_NATIVE_BRIDGES', 'HALO2_CENSUS_COUNT_NATIVE_REPORTS',
                    'HALO2_REFERENCE_VEHICLE_COMMAND', 'HALO2_REFERENCE_OBJECT_CONTACT'):
            env.pop(key, None)
        results = {}
        for mode in ('normal', 'census'):
            out = subprocess.check_output([str(binary), str(args.cases), mode], text=True, cwd=scratch, env=env)
            rows = [json.loads(line) for line in out.splitlines()]
            banks = (0, 1) if binding is values else (None,)
            if [(row.get('mcc'), row['entry']) for row in rows] != [(m, e) for m in banks for e in pins]:
                raise RuntimeError('Missing live owner or symbol namespace')
            for row in rows:
                expected = len(pins[row['entry']]['continuations'])
                if row['entry'] == 'f10e0':
                    expected += len(pins['f0f10']['continuations'])
                if mode == 'normal' and row['resume_sites'] != expected:
                    raise RuntimeError('Missing continuation: ' + row['entry'])
            results[mode] = rows
            print(mode, sum(r['compared'] for r in rows), 'comparisons,',
                  sum(r['faults'] for r in rows), 'faults,', sum(r['resume_sites'] for r in rows), 'continuations')
    if hashes(binding) != before:
        raise RuntimeError('Live sources changed during the run')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(
            passed=True, cases=args.cases, source_sha256=before, body_pins=pins,
            specialized=args.specialize or args.syntax, syntax=args.syntax, rejected_mutations=rejects,
            compiler=subprocess.check_output([args.compiler, '--version'], text=True).splitlines()[0],
            command=[s.replace(path, '@SCRATCH@') for s in command], results=results), indent=2) + '\n')


if __name__ == '__main__':
    main()
