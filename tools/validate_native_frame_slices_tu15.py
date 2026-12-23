#!/usr/bin/env python3
"""Qualify partial TU1.5 impulse, projectile and bitmap owners via tools/run_test.py."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_biped_impulse_mass_replacements as mass
import native_biped_impulse_selection_replacements as selection
import native_bitmap_residency_replacements as bitmap
import native_projectile_motion_variance_replacements as variance

ROOT = Path(__file__).resolve().parents[1]
DEATH = ROOT / 'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp'
SUPPORT = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_frame_slices_tests.cpp'
SOURCES = (Path(__file__), TEST, DEATH, SUPPORT, ROOT / mass.HEADER, ROOT / selection.HEADER,
           ROOT / 'src' / bitmap.HEADER, ROOT / 'src/gameplay/weapons/native_tu15_projectile_motion_variance.hpp',
           ROOT / 'src/physics/runtime/native_tu15_frame_callbacks.hpp',
           ROOT / 'src/physics/runtime/native_tu15_frame_world_queries_boundary.hpp',
           ROOT / 'tests/native_tu15_movement_differential.hpp', ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
           *(Path(module.__file__) for module in (mass, selection, bitmap, variance)))
OBSERVED = re.compile(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}')
SUBSTITUTE = re.compile(r'selected\(0x(\w+)u,s\.image\)')


def hashes():
    return {str(p.relative_to(ROOT)): bitmap.digest(p.read_text()) for p in SOURCES}


def fixtures(scratch):
    death, live = DEATH.read_text(), SUPPORT.read_text()
    if selection.install(death) != death or mass.install(death) != death:
        raise ValueError('Uninstalled impulse route')
    unbound = selection.strip(mass.strip(death))
    selector, = re.findall(r'^std::uint32_t selected\([^\n]+', death, re.M)
    tags = dict(re.findall(r'case 0x(\w+)u:return 0x(\w+)u;', selector))

    def resolve(source):
        return SUBSTITUTE.sub(lambda match: '0x' + tags[match[1]] + 'u', source)

    bodies, entries, pins = [], [], {}

    def emit(name, raw, typed, exit_code):
        pins[name] = dict(sha256=bitmap.digest(raw), original_sites=len(OBSERVED.findall(raw)))
        for prefix, code in (('original', raw), ('native', typed)):
            bodies.append(f'void {prefix}_{name}(WorldState& s) {{\n{code}\n{exit_code}\n}}\n')
        entries.append(f'case 0x{name}u: return qualify(entry, count, original_{name}, native_{name});')

    for name, (start, stop, bound, expected) in zip(('1cd966', '1cd99a'), selection.SLICES, strict=True):
        raw = unbound[unbound.index(start):unbound.index(stop, unbound.index(start))]
        selection.authenticate(raw, start, expected)
        emit(name, resolve(raw), bound, stop + 'return;')
    raw = unbound[unbound.index(mass.START):unbound.index(mass.CONTINUE)]
    mass.authenticate(raw)
    emit('1cd8ae', resolve(raw), mass.BOUND, mass.CONTINUE + 'return;')

    for name, (end, _, pin, _) in variance.PHASES.items():
        raw = variance.span(name, end).search(live)[0]
        if bitmap.digest(raw) != pin:
            raise ValueError('Changed motion phase ' + name)
        if name == '10050b':
            # The established projectile ABI commits the stack only after
            # the provider accepts a push and before observing that write.
            raw = raw.replace('s.push(', 'native_two_bone_solve::push_word(s,')
        exit_code = {'10050b': 'L100533: return;',
                     '100533': 'log_call(0x100549); return; L1005c9: log_call(0x1005c9); return;',
                     '1006af': 'L10050b: return;'}[name]
        emit(name, raw, variance.bound(name), exit_code)

    peek = bitmap.PEEK_BODY.search(live)[0]
    if bitmap.digest(peek) != bitmap.PEEK_PIN:
        raise ValueError('Changed bitmap check')
    pins['12f800'] = dict(sha256=bitmap.PEEK_PIN, original_sites=len(OBSERVED.findall(peek)))
    prepared = OBSERVED.sub(r's.instruction_literal(\1);', peek)
    installed = bitmap.bound_peek(prepared)
    bodies.append(peek.replace('run_12f800', 'original_12f800', 1))
    bodies.append(installed.replace('run_12f800', 'native_12f800', 1))
    entries.append('case 0x12f800: return qualify(entry, count, original_12f800, native_12f800);')
    (scratch / 'slices.inc').write_text('\n'.join(bodies))
    (scratch / 'slice_cases.inc').write_text('\n'.join(entries))
    (scratch / 'slice_entries.inc').write_text(','.join('0x' + name for name in pins))
    return pins


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=320)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    if args.cases < 32 or not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Run at least 32 cases via tools/run_test.py')
    before = hashes()
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as folder:
        scratch = Path(folder)
        pins = fixtures(scratch)
        flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math']
        if args.sanitize:
            flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        target = scratch / 'verify'
        command = [args.compiler, *flags, '-Isrc', '-Iinclude', '-I' + folder, str(TEST.relative_to(ROOT)),
                   '-o', str(target)]
        subprocess.run(command, check=True, cwd=ROOT)
        env = dict(os.environ)
        for key in ('HALO2_REFERENCE_BITMAP_RESIDENCY', 'HALO2_CENSUS_NATIVE_BRIDGES'):
            env.pop(key, None)
        result = subprocess.check_output([target, str(args.cases)], text=True, cwd=scratch, env=env)
        rows = [json.loads(line) for line in result.splitlines()]
        if [row['entry'] for row in rows] != list(pins):
            raise ValueError('Incomplete slice differential')
        for row in rows:
            name = row['entry']
            if row['sites'] != pins[name]['original_sites']:
                raise ValueError(f'Incomplete instruction coverage for {name}: {row["sites"]}/{pins[name]["original_sites"]}')
            if name not in ('1cd966',) and (not row['view_reads'] or not row['direct']):
                raise ValueError('No direct reads for ' + name)
            if set(row['resumed']) != {'12f800': {'12f856', '12f86c'}, '10050b': {'100530'}}.get(name, set()):
                raise ValueError('Missing post-child trace restoration for ' + name)
    if before != hashes():
        raise ValueError('Slice inputs changed during validation')
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(dict(passed=True, cases=args.cases, source_sha256=before, pins=pins,
        command=[item.replace(folder, '@SCRATCH@') for item in command], results=rows,
        retained_large_artifacts=[]), indent=2) + '\n')
    print(sum(r['compared'] for r in rows), 'comparisons,', sum(r['faults'] for r in rows), 'faults,',
          sum(r['sites'] for r in rows), 'observed sites,', sum(len(r['resumed']) for r in rows), 'continuations')


if __name__ == '__main__':
    main()
