#!/usr/bin/env python3
"""TU1.5 ray-feature differential. Run under tools/run_test.py."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import native_frame_backwash_effect as binding
import specialize_native_operands as specialize

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'src/gameplay/units/source_combat_action_tu15_generated.cpp'
NORMALIZE = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_backwash_effect_tests.cpp'
INPUTS = (SOURCE, NORMALIZE, TEST, Path(__file__), Path(binding.__file__),
          ROOT / 'src' / binding.HEADER,
          ROOT / 'tools/native_frame_move_contacts.py',
          ROOT / 'tools/native_frame_effect_combat.py',
          ROOT / 'tools/native_frame_effect_runtime.py',
          ROOT / 'src/gameplay/units/native_tu15_effect_runtime_call.hpp',
          ROOT / 'src/physics/runtime/native_tu15_move_contacts.hpp',
          ROOT / 'src/physics/runtime/native_tu15_move_unit.hpp',
          ROOT / 'src/physics/runtime/native_tu15_motion_call.hpp',
          ROOT / 'src/physics/runtime/native_tu15_object_tick.hpp',
          ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
          ROOT / 'tests/native_tu15_movement_differential.hpp')


def hashes():
    return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in INPUTS}


def fixtures(scratch, args):
    raw = SOURCE.read_text()
    helpers = [binding.helper(raw, name) for name in ('selected', 'native_single_spill')]
    if args.specialize or args.syntax:
        output = scratch / SOURCE.name
        subprocess.run([sys.executable, '-B', str(Path(specialize.__file__)), '--source', str(SOURCE),
                        '--output', str(output), '--bind-combat-native-entries'], cwd=ROOT, check=True,
                       stdout=subprocess.DEVNULL)
        prepared = output.read_text()
        receipt = json.loads(output.with_suffix('.operands.json').read_text())
        if not set(binding.OWNERS) <= receipt.get('native_frame_owners', {}).keys():
            raise ValueError('Incomplete ray-feature owner registration')
        if args.syntax:
            subprocess.run([args.compiler, '-std=c++20', '-Isrc', '-Iinclude', '-Wno-ignored-attributes',
                            '-fsyntax-only', str(output)], check=True, cwd=ROOT)
    else:
        parts = [binding.literal_operands(specialize.INSTRUCTION.sub(
                 r's.instruction_literal(\1);', binding.body(raw, e))) for e in binding.OWNERS]
        prepared = binding.install(raw, '\n'.join(helpers + parts))[0]
    if binding.install(raw, prepared)[0] != prepared:
        raise ValueError('Incomplete or duplicate ray-feature binding')

    # Both sides use the installed title's actual normalize instructions,
    # including all x87 scratch and stack traffic. Each parent call executes
    # the corresponding real reference or native child, including fallbacks.
    normalize = binding.body(NORMALIZE.read_text(), '30bd0')
    normalize = re.sub(r'    // BEGIN native normalize30BD0.*?    // END native normalize30BD0\n',
                       '', normalize, count=1, flags=re.S)
    normalize = specialize.INSTRUCTION.sub(r's.instruction_literal(\1);', normalize)
    code = [*helpers, normalize]
    cases, coverage, pins, rejects = [], [], {}, 0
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
                checked = binding.authenticate(left, entry, helpers[0])
                binding.bind(checked, right, entry, True)
            except ValueError:
                rejects += 1
            else:
                raise ValueError('Altered ray body or route admitted ' + entry)
        direct, _, _, returns = binding.calls(original)
        pcs = sorted(set(re.findall(r's\.services\.instruction\((0x[a-f0-9]+u)\);', original)))
        pins[entry] = dict(source=binding.digest(original), installed=binding.digest(installed),
                           instruction_count=len(pcs), continuations=returns)
        reference = original.replace('static void run_', 'void original_', 1)
        candidate = installed.replace(hook, '', 1).replace('static void run_', 'bool candidate_', 1)
        candidate = candidate.replace('return;', 'return true;')
        hook = hook.replace('case 0u:return;', 'case 0u:return true;')
        hook = hook.replace('case 0xffffffffu:break;', 'case 0xffffffffu:return false;')
        candidate = candidate.replace('{\n', '{\n' + hook, 1)
        for target, after in zip(direct, returns):
            code += [
                f'void ref_{target}(WorldState& s) {{ visit(s,0x{target}u,0x{after}u,original_{target}); }}',
                f'void fast_{target}(WorldState& s) {{ visit(s,0x{target}u,0x{after}u,[](WorldState& v) {{ '
                f'if (!candidate_{target}(v)) original_{target}(v); }}); }}',
            ]
            reference = reference.replace(f'run_{target}(', f'ref_{target}(')
            candidate = candidate.replace(f'run_{target}(', f'fast_{target}(')
        code += [reference, candidate]
        cases.append(f'{{0x{entry}u,original_{entry},candidate_{entry}}},')
        coverage.append(f'case 0x{entry}u:return {{{",".join(pcs)}}};')
    (scratch / 'backwash_effect.inc').write_text('\n'.join(code))
    (scratch / 'backwash_cases.inc').write_text('\n'.join(cases))
    (scratch / 'backwash_sites.inc').write_text('\n'.join(coverage))
    return pins, rejects


def physical(xbe, scratch, binary, env, pins):
    from validate_native_tu15_prt_helpers import PIN, physical_original
    from oracle_smg_firing_1_1 import Xbe

    if hashlib.sha256(xbe.read_bytes()).hexdigest() != PIN:
        raise ValueError('Expected English TU1.5 image')
    image = Xbe(xbe)
    data = subprocess.check_output([str(binary), '40', 'physical'], cwd=scratch, env=env, text=True)
    rows = [json.loads(line) for line in data.splitlines()]
    if len(rows) != len(pins) * 40:
        raise RuntimeError('Missing original inputs')
    results = [row.pop('candidate') for row in rows]
    controls = ((0x44ac8c, 36), (0x45695c, 4), (0x46a0d0, 4), (0x46a0e8, 8), (0x46a30c, 4))
    for address, size in controls:
        for row in rows:
            block = next(b for b in row['banks'] if b['address'] <= address < b['address'] + len(b['before']) // 2)
            offset = address - block['address']
            if image.read(address, size) != bytes.fromhex(block['before'])[offset:offset + size]:
                raise RuntimeError(f'Changed TU1.5 collision constant {address:x}')
    entries = tuple(int(entry, 16) for entry in pins)
    proof, details = physical_original(image, rows, scratch, entries=(*entries, 0x30bd0),
                                       regions=((0x44a000, 4096), (0x456000, 4096),
                                                (0x46a000, 4096), (0x61000000, 0x7000)))
    sites, stores = set(), 0
    digest = hashlib.sha256()
    for row, actual, expected in zip(rows, results, proof['cases'], strict=True):
        if (not expected['completed'] or expected['stopped_at'] != row['stop_pc'] or
                expected['id'] != row['id'] or not expected['live_x87_unchanged']):
            raise RuntimeError('Original missed expected return at ' + row['name'])
        hardware = dict(gp=expected['boundary_gp'], eflags=expected['boundary_eflags'],
                        xmm=expected['boundary_xmm'], fp=expected['after_fp'], writes=expected['writes'],
                        after=expected['banks'])
        for key, value in hardware.items():
            if actual[key] != value:
                detail = str((actual[key], value)) if key not in ('after', 'writes') else ''
                if key == 'writes':
                    detail = next((str((a, b)) for a, b in zip(actual[key], value) if a != b),
                                  str((len(actual[key]), len(value))))
                raise RuntimeError(f"Original mismatch at {row['name']} in {key} {detail}")
        digest.update(json.dumps(hardware, sort_keys=True).encode())
        sites.update(expected['executed_sites'])
        stores += len(expected['writes'])
    count = sum(0x24f4b0 <= pc <= 0x24ff6d for pc in sites)
    if count != sum(v['instruction_count'] for v in pins.values()):
        raise RuntimeError('Original ray instruction coverage incomplete')
    print('i386', len(rows), 'cases,', count, 'owner PCs,', stores, 'ordered writes')
    return dict(**details, xbe_sha256=PIN, ordered_writes=stores, ray_sites=count,
                comparison_sha256=digest.hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=1000)
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--specialize', action='store_true')
    parser.add_argument('--syntax', action='store_true')
    parser.add_argument('--compiler', default=os.environ.get('CXX', 'c++'))
    parser.add_argument('--xbe', type=Path, help='Check against original TU1.5 via physical i386 replay')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    if args.cases < 40 or not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Run via tools/run_test.py with at least 40 cases')
    before = hashes()
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as path:
        scratch = Path(path)
        pins, rejects = fixtures(scratch, args)
        binary = scratch / 'ray-feature'
        flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math']
        if args.xbe:
            flags.append('-DHALO2_BACKWASH_ORIGINAL')
        if args.sanitize:
            flags += ['-O1', '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        command = [args.compiler, *flags, '-Iinclude', '-Isrc', '-I' + path, str(TEST.relative_to(ROOT)),
                   '-o', str(binary)]
        subprocess.run(command, cwd=ROOT, check=True)
        env = os.environ.copy()
        for key in ('HALO2_REFERENCE_BACKWASH_EFFECT', 'HALO2_CENSUS_NATIVE_BRIDGES',
                    'HALO2_CENSUS_COUNT_NATIVE_REPORTS'):
            env.pop(key, None)
        results = {}
        for mode in ('normal', 'census'):
            out = subprocess.check_output([str(binary), str(args.cases), mode], text=True, cwd=scratch, env=env)
            rows = [json.loads(line) for line in out.splitlines()]
            if [row['entry'] for row in rows] != list(pins):
                raise RuntimeError('Missing ray-feature entry in ' + mode)
            for row in rows:
                expected = len(pins[row['entry']]['continuations'])
                if mode == 'normal' and row['resume_sites'] < expected:
                    raise RuntimeError('Untested continuation ' + str(row))
            results[mode] = rows
            print(mode, sum(r['compared'] for r in rows), 'comparisons,',
                  sum(r['faults'] for r in rows), 'faults,', sum(r['resume_sites'] for r in rows),
                  'continuations,', sum(r['sites'] for r in rows), 'original instruction sites')
        original = physical(args.xbe, scratch, binary, env, pins) if args.xbe else None
    if hashes() != before:
        raise RuntimeError('Ray-feature inputs changed during verification')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(
            passed=True, cases=args.cases, source_sha256=before, body_pins=pins, original=original,
            specialized=args.specialize or args.syntax, syntax=args.syntax, rejected_mutations=rejects,
            compiler=subprocess.check_output([args.compiler, '--version'], text=True).splitlines()[0],
            command=[s.replace(path, '@SCRATCH@') for s in command], results=results), indent=2) + '\n')


if __name__ == '__main__':
    main()
