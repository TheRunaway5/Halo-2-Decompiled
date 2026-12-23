#!/usr/bin/env python3
"""Validate six observed firing queries in all ten authenticated TU1.5 bindings."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import native_frame_misc_replacements as misc
import native_tu15_sse_test_oracle as sse
from validate_native_update_queries_tu15 import literal


ROOT = Path(__file__).resolve().parents[1]
TEST = ROOT / 'tests/native_tu15_firing_queries_tests.cpp'
UNITS = {
    'live': ('src/physics/physics_live_support_tu15_generated.cpp',
             ('11e060', '11e780'), 'canonical_branch',
             'ae5eb187fe637c52b86294e1af52b013ef272673e0acc0e9c668686babe60724'),
    'particle': ('src/rendering/effects/source_effect_particle_frame_tu15_generated.cpp',
                 ('16e940', '178920', '22ad40', '22ad50'), 'selected',
                 '03e2514fde9d92aa28b30dc7c13ef0cc2fcaf7c320d20644d66603ba6e6b640a'),
    'death': ('src/gameplay/units/death_cycle_runtime_tu15_generated.cpp',
              ('178920', '22ad40', '22ad50'), 'selected',
              'cc3118fc8d131fc3d8beb8e314827a9412e84288f99b72509be63ff966688b61'),
    'ai': ('src/campaign/ai/source_ai_frame_tu15_generated.cpp',
           ('16e940',), 'selected',
           '5eab69b03c4be4556290b5ba3e7765897c12d0064ea5b20267317b365ea4a657'),
}
RETURNS = ('178939', '178977', '17898f', '17899a', '1789d7')


def digest(text):
    return hashlib.sha256(text.encode()).hexdigest()


def inputs():
    files = [TEST, Path(__file__), Path(misc.__file__), Path(sse.__file__),
             ROOT / 'tools/specialize_native_operands.py',
             ROOT / 'tools/validate_native_update_queries_tu15.py',
             ROOT / 'tests/native_tu15_particle_birth_observer_fixture.hpp',
             ROOT / 'tests/native_tu15_movement_differential.hpp',
             ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
             ROOT / 'src/gameplay/units/native_tu15_observed_effect_owner.hpp',
             ROOT / 'src/gameplay/native_tu15_small_queries_common.hpp',
             ROOT / 'src/physics/runtime/native_tu15_object_tick.hpp',
             ROOT / 'src/physics/runtime/native_tu15_matrix_leaves.hpp',
             ROOT / 'src/physics/runtime/native_tu15_small_queries_systems.hpp',
             ROOT / 'src/physics/runtime/physics_contact_runtime_internal.hpp',
             ROOT / 'src/rendering/effects/native_tu15_particle_birth_observer.hpp',
             ROOT / 'include/halo2/native_weapon_effect_birth_color_observer.hpp']
    for path, names, _, _ in UNITS.values():
        files.append(ROOT / path)
        for name in names:
            header = ROOT / 'src' / misc.OWNERS[name]['include'].split('"')[1]
            files.extend((header, header.with_name(header.stem + '_systems.hpp')))
    return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in sorted(set(files)) if p.name != 'native_tu15_cluster_visible_systems.hpp'}


def arithmetic(body, image, sites):
    code = sse.original_arithmetic(body, image, sites, 3)
    for pc, offset in (('17899f', 12), ('1789b0', 16), ('1789c2', 20)):
        expected = bytes.fromhex('f30f594424') + bytes([offset])
        data = image.read(int(pc, 16), len(expected))
        if data != expected:
            raise ValueError('Changed MULSS color operand at ' + pc)
        sites[pc] = data.hex()
        token = 'instruction(0x' + pc + 'u);} s.xmm[0]=_mm_mul_ss(s.xmm[0],'
        if code.count(token) != 1:
            raise ValueError('Missing MULSS color operand at ' + pc)
        code = code.replace(token, token.replace('_mm_mul_ss', 'original_memory_mul'))
    return code


def observable(actual, prefix, name):
    # Expose acceptance and the exact continuation taken. No declined
    # invocation may pass by comparing the original against itself.
    if actual.count(prefix) != 1:
        raise ValueError('Missing production entry ' + name)
    candidate = actual.replace(prefix, '', 1).replace('static void run_', 'bool candidate_', 1)
    candidate = candidate.replace('return;', 'return true;')
    if name == '178920':
        if misc.EFFECT_RETURNS[name] != RETURNS:
            raise ValueError('Incorrect color continuation table')
        prefix = prefix.replace('case 0u:return;', 'case 0u:return true;')
        prefix = prefix.replace('case 0xffffffffu:break;', 'case 0xffffffffu:return false;')
        for pc in RETURNS:
            jump = f'case 0x{pc}u:goto L{pc};'
            if prefix.count(jump) != 1 or candidate.count(f'L{pc}: ') != 1:
                raise ValueError('Missing color continuation ' + pc)
            prefix = prefix.replace(jump, f'case 0x{pc}u:resumed_pc=0x{pc}u;goto L{pc};')
    else:
        prefix = prefix.replace(')return;', ')return true;else return false;')
    if 'return false;' not in prefix:
        raise ValueError('Missing admission check ' + name)
    return candidate.replace('{\n', '{\n' + prefix, 1)


def generate(tmp, args):
    image = sse.authenticated_image(args.xbe)
    sources, routes, pins = [], [], {}
    for unit, (path, names, resolver, authority) in UNITS.items():
        canonical = (ROOT / path).read_text()
        helper = re.search(r'^std::uint32_t ' + resolver + r'\([^\n]+', canonical, re.M)
        if not helper or digest(helper[0]) != authority:
            raise ValueError('Changed ' + resolver + ' in ' + path)
        if args.integrated:
            target = tmp / Path(path).name
            command = [sys.executable, '-B', 'tools/specialize_native_operands.py',
                       '--source', str(ROOT / path), '--output', str(target)]
            if unit == 'live':
                command.append('--bind-live-support-native-entries')
            subprocess.run(command, check=True, cwd=ROOT, stdout=subprocess.DEVNULL)
            installed = target.read_text()
            if args.syntax:
                subprocess.run([args.compiler, '-std=c++20', '-Wno-ignored-attributes',
                                '-Isrc', '-Iinclude', '-fsyntax-only', str(target)], check=True, cwd=ROOT)
        else:
            installed, bound = misc.install(canonical, literal(canonical), list(names))
            if bound != list(names):
                raise ValueError('Missing collector binding in ' + path)
        sources += ['namespace query_' + unit + ' {', helper[0]]
        for name in names:
            found = misc.body(canonical, name)
            if not misc.admitted(canonical, name):
                raise ValueError('Unauthorized function ' + name)
            changed = canonical.replace(found[0], found[0].replace('0x'+name+'u', '0x0u', 1), 1)
            if misc.admitted(changed, name):
                raise ValueError('Changed original admitted ' + name)
            actual = misc.body(installed, name)[0]
            prefix = misc.prefix(name, found)
            original = found[0]
            sites = {}
            if name == '178920':
                original = arithmetic(original, image, sites)
            sources += [literal(original).replace('static void run_', 'void original_', 1),
                        misc.reference(name, found), observable(actual, prefix, name)]
            routes.append(f'check(0x{name}, "{unit}", requested, query_{unit}::original_{name}, '
                          f'query_{unit}::candidate_{name}, forced);')
            pins[unit + '/' + name] = dict(source=misc.digest(found), installed=digest(actual),
                                          arithmetic=sites)
        sources.append('}')
    (tmp / 'firing_queries.inc').write_text('\n'.join(sources))
    (tmp / 'firing_query_routes.inc').write_text('\n'.join(routes))
    return pins


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', default=os.getenv('CXX', 'g++'))
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--cases', type=int, default=128)
    parser.add_argument('--integrated', action='store_true')
    parser.add_argument('--syntax', action='store_true')
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    if not os.getenv('HALO2_TEST_SCRATCH') or args.cases < 64:
        parser.error('Use tools/run_test.py and at least 64 cases')
    if args.syntax:
        args.integrated = True
    before = inputs()
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as directory:
        tmp = Path(directory)
        pins = generate(tmp, args)
        binary = tmp / 'verify'
        flags = ['-std=c++20', '-pthread', '-fno-fast-math', '-frounding-math', '-ffp-contract=off']
        flags += (['-O1', '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                   '-fno-omit-frame-pointer'] if args.sanitize else ['-O2'])
        command = [args.compiler, *flags, '-Iinclude', '-Isrc', '-I' + directory,
                   str(TEST.relative_to(ROOT)), '-o', str(binary)]
        subprocess.run(command, cwd=ROOT, check=True)
        run = [str(binary), str(args.cases)]
        output = subprocess.check_output(run, cwd=tmp, text=True)
        print(output, end='')
        rows = [json.loads(line) for line in output.splitlines()]
        if [r['unit'] + '/' + r['entry'] for r in rows] != list(pins):
            raise ValueError('Missing firing query result')
        for row in rows:
            expected = 5 if row['entry'] == '178920' else 0
            if (not row['read_faults'] or row['continuations'] != expected or
                    row['resumes'] != expected*9 or
                    (row['entry'] in ('178920', '16e940') and not row['write_faults'])):
                raise ValueError('Incomplete differential ' + str(row))
        switches = ['HALO2_REFERENCE_PARTICLE_BIRTH_OBSERVER',
                    'HALO2_REFERENCE_KIND_ENTRY', 'HALO2_REFERENCE_SMALL_QUERIES',
                    'HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_LOOKUP_DATUM_SLOT_BY_HANDLE',
                    'HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_BLEND_EVENT_COLOR_CHANNEL',
                    'HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_TEST_EMITTER_FLAG_BIT7',
                    'HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_TEST_EMITTER_FLAG_BIT8']
        for keys in (switches[:1], switches[1:],
                     [s.replace('_REFERENCE_', '_VERIFY_') for s in switches[1:]]):
            subprocess.run([*run, 'refuse'], cwd=tmp, check=True,
                           env={**os.environ, **dict.fromkeys(keys, '1')})
    if before != inputs():
        raise ValueError('Firing query inputs changed during validation')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(passed=True, hashes=before, pins=pins, results=rows,
            cases=args.cases, xbe_sha256=sse.IMAGE_SHA256, integrated=args.integrated,
            syntax=args.syntax, compiler=subprocess.check_output([args.compiler, '--version'],
                text=True).splitlines()[0], command=[x.replace(directory, '@SCRATCH@') for x in command]),
            indent=2) + '\n')


if __name__ == '__main__':
    main()
