#!/usr/bin/env python3
"""Compare native damage delivery with authenticated paired code via tools/run_test.py."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import native_frame_damage_delivery as damage

ROOT = Path(__file__).resolve().parents[1]
UNIT = ROOT / 'src/gameplay/units/source_damage_delivery_runtime_generated.cpp'
TEST = ROOT / 'tests/native_tu15_frame_damage_tests.cpp'
INPUTS = (UNIT, TEST, Path(__file__), Path(damage.__file__),
          ROOT / 'src/physics/runtime/native_tu15_frame_world_queries_boundary.hpp',
          ROOT / 'src/physics/runtime/native_tu15_move_unit.hpp',
          ROOT / 'tests/native_tu15_movement_differential.hpp',
          ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
          *sorted(UNIT.parent.glob('native_tu15_frame_damage*.hpp')))


def hashes():
    return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in INPUTS}


def check_pins(name, selected, original, installed, signature, suffix):
    current = signature + '\n' + installed[suffix:]
    for _, resume, _ in damage.children(original, selected):
        if f'L{resume}:' not in original:
            current = re.sub(rf'^L{resume}:([ ]|\n)', '', current, count=1, flags=re.M)
    if damage.binding(name, original, current, selected) != installed:
        raise ValueError(f'Damage binding changed between preparation and dispatch at {name}')
    for raw, body in ((original + ' ', current), (original, current + ' ')):
        try:
            damage.binding(name, raw, body, selected)
        except ValueError as e:
            if 'Changed TU1.5 damage-delivery body' not in str(e):
                raise
        else:
            raise ValueError(f'Unauthenticated damage entry {name} installed')


def fixtures(scratch, args):
    raw = UNIT.read_text()
    output = scratch / UNIT.name
    subprocess.run([sys.executable, '-B', 'tools/specialize_native_operands.py',
                    '--source', str(UNIT), '--output', str(output)], cwd=ROOT, check=True,
                   stdout=subprocess.DEVNULL)
    prepared = output.read_text()
    receipt = json.loads(output.with_suffix('.operands.json').read_text())['native_frame_owners']
    if args.syntax:
        subprocess.run([args.compiler, '-std=c++20', '-Isrc', '-Iinclude', '-fsyntax-only',
                        str(output)], check=True, cwd=ROOT)
    selector, = re.findall(r'^std::uint32_t selected\([^\n]+', raw, re.M)
    branch, = re.findall(r'^std::uint32_t canonical_branch\([^\n]+', raw, re.M)
    selected = dict(re.findall(r'case 0x(\w+)u:return 0x(\w+)u;', selector))
    helpers = [damage.observed_state(raw), raw[raw.index('std::uint32_t source_estimate('):
                                              raw.index('std::uint32_t sign_extend(')],
               raw[raw.index('__m128 damage_addss('):raw.index('std::uint32_t selected(')], selector, branch]
    cases, codes, entries, pins, targets = [], [], [], {}, set()
    for name in damage.METHODS:
        first = selected[name]
        if first not in receipt:
            raise ValueError('Missing damage-delivery owner ' + first)
        if args.entries and first not in args.entries.split(','):
            continue
        original = damage.body(raw, name, damage.STATE)
        installed = damage.body(prepared, name, damage.STATE)
        signature = f'static void run_{name}(ObservedDamageState &s) {{'
        suffix = installed.index('\n    }\n') + 7
        check_pins(name, selected, original, installed, signature, suffix)
        prefix = installed[:suffix].replace(signature, f'bool candidate_{first}(ObservedDamageState &s) {{', 1)
        prefix = prefix.replace('case 0: return;', 'case 0: return true;')
        prefix = prefix.replace('case 0xffffffffu: break;', 'case 0xffffffffu: return false;')
        candidate = prefix + installed[suffix:].replace('return;', 'return true;')
        authority = original.replace(signature, f'void authority_{first}(ObservedDamageState &s) {{', 1)
        targets.update(re.findall(r'run_(\w+)\(s\)', original))
        codes += [authority, candidate]
        entries.append(f'0x{first}u')
        fallback = ''
        if name in ('a87e0', '139ff0'):
            # Run the entire installed body for image and trace refusals.
            # Keep its own fallback and all of its labels intact.
            codes.append(installed.replace(signature, f'void paired_{first}(ObservedDamageState &s) {{', 1))
            fallback = f', paired_{first}'
        cases.append(f'case 0x{first}u: return qualify(entry, count, 0x{name}u, authority_{first}, '
                     f'candidate_{first}{fallback});')
        pins[first] = dict(canonical=name, method=damage.METHODS[name][0],
                           continuation_sites=[selected.get(disc, f'{int(site,16)+5:x}')
                                               for site, disc, _ in damage.children(original, selected)],
                           sites=len(damage.SITE.findall(original)), body_sha256=damage.HASHES[name])
    if not pins:
        raise ValueError('No active damage entries')
    stubs = [f'void run_{target}(ObservedDamageState& s) {{ child(s, selected(0x{target}u, s.image)); }}'
             for target in sorted(targets)]
    (scratch / 'damage.inc').write_text('\n'.join(helpers + stubs + codes))
    (scratch / 'damage_cases.inc').write_text('\n'.join(cases))
    (scratch / 'damage_entries.inc').write_text(','.join(entries))
    return pins


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=96)
    parser.add_argument('--entries', help='Comma-separated list of selected TU1.5 addresses')
    parser.add_argument('--syntax', action='store_true')
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--compiler', default=os.environ.get('CXX', 'c++'))
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH') or args.cases < 1:
        parser.error('Run via tools/run_test.py with positive case count')
    before = hashes()
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as path:
        scratch = Path(path)
        pins = fixtures(scratch, args)
        flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math']
        if args.sanitize:
            flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        binary = scratch / 'damage'
        command = [args.compiler, *flags, '-Iinclude', '-Isrc', '-I' + path, str(TEST.relative_to(ROOT)),
                   '-o', str(binary)]
        subprocess.run(command, cwd=ROOT, check=True)
        env = os.environ.copy()
        for key in ('HALO2_REFERENCE_FRAME_DAMAGE', 'HALO2_FRAME_DAMAGE_STATS', 'HALO2_CENSUS_NATIVE_BRIDGES'):
            env.pop(key, None)
        results = {}
        for mode in ('selected', 'canonical'):
            out = subprocess.check_output([str(binary), str(args.cases), mode], cwd=scratch, env=env, text=True)
            rows = [json.loads(line) for line in out.splitlines()]
            if [r['entry'] for r in rows] != list(pins):
                raise RuntimeError('Incomplete damage entry group')
            if args.cases >= 48:
                for row in rows:
                    expected = set(pins[row['entry']]['continuation_sites'])
                    if expected != set(row['resumed']):
                        raise RuntimeError(f'Changed damage continuations at {row["entry"]} '
                                           f'{expected.symmetric_difference(row["resumed"])}')
                    if row['entry'] in ('b1c30', '13b360') and (
                            row['sites'] != pins[row['entry']]['sites'] or
                            not row['map_controls'] or not row['trace_controls'] or not row['control_faults']):
                        raise RuntimeError(f'Missing paired-image coverage at {row["entry"]}')
            results[mode] = rows
            print(mode, sum(r['compared'] for r in rows), 'comparisons,',
                  sum(r['faults'] for r in rows), 'faults,', sum(len(r['resumed']) for r in rows),
                  'continuations,', sum(r['sites'] for r in rows), 'original instruction sites')
    if hashes() != before:
        raise RuntimeError('Damage inputs changed during verification')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(
            passed=True, cases=args.cases, source_sha256=before, body_pins=pins, syntax=args.syntax,
            compiler=subprocess.check_output([args.compiler, '--version'], text=True).splitlines()[0],
            command=[s.replace(path, '@SCRATCH@') for s in command], results=results), indent=2) + '\n')


if __name__ == '__main__':
    main()
