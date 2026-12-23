#!/usr/bin/env python3
"""Authenticated live resource, segment and animation query differentials in managed scratch."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_frame_misc_replacements as binding
import native_frame_update_motion as motion
import native_frame_update_queries as queries
import native_frame_update_variants as variants
import native_weapon_overlay_query_replacements as overlay
from specialize_native_operands import group_literal_stack_pops


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_update_queries_tests.cpp'
HEADER = ROOT / 'src/physics/runtime/native_tu15_update_queries.hpp'
VARIANT_TEST = ROOT / 'tests/native_tu15_update_variants_tests.cpp'
VARIANT_HEADER = ROOT / 'src/physics/runtime/native_tu15_update_variants.hpp'
MOTION_TEST = ROOT / 'tests/native_tu15_update_motion_tests.cpp'
MOTION_HEADER = ROOT / 'src/physics/runtime/native_tu15_update_motion.hpp'


def literal(text):
    return re.sub(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[a-f0-9]+u)\);\}',
                  r's.instruction_literal(\1);', text)


def fixtures(work, image=None, sites=None):
    source = SOURCE.read_text()
    owners = (motion if image else queries).owners()
    installed, names = binding.install(source, source, list(owners))
    if names != list(owners):
        raise ValueError(f'Missing update-query owners {names}')
    loader = re.search(r'^std::uint64_t native_read64\(.*?\n\}', source, re.M | re.S)
    code = [loader[0]]
    for key in sorted({child for owner in owners.values() for child in owner['direct']} - owners.keys()):
        code.append(f'void run_{key}(WorldState &s) {{ child(s, 0x{key}u); }}')
    for key, owner in owners.items():
        original = binding.body(source, key)
        candidate = binding.body(installed, key)[0]
        if not binding.admitted(source, key) or binding.OWNERS[key] != owner:
            raise ValueError(f'Missing authenticated owner {key}')
        if binding.admitted(source.replace(original[0], ''), key):
            raise ValueError(f'Accepted missing owner {key}')
        for target in owner['direct']:
            if binding.admitted(source.replace(binding.body(source, target)[0], ''), key):
                raise ValueError(f'Accepted missing child {target}')
        replay = binding.reference(key, original)
        if replay not in installed or binding.prefix(key, original) not in candidate:
            raise ValueError(f'Missing installed prefix or replay {key}')
        code.append(replay)
    code.append('namespace original {')
    for key in owners:
        original = binding.body(source, key)[0]
        if key in ('1d5b50', 'f8850'):
            # Use the XBE register operands for two-NaN combinations.
            from native_tu15_sse_test_oracle import original_arithmetic
            original = original_arithmetic(original, image, sites, 4 if key == '1d5b50' else 12)
        code.append(original)
    code.append('}\nnamespace candidate {')
    for key, owner in owners.items():
        candidate = literal(binding.body(installed, key)[0]).replace('static void run_', 'static bool run_', 1)
        candidate = candidate.replace('return;', 'return true;')
        if owner['continuations']:
            candidate = candidate.replace('case 0xffffffffu:break;',
                                          f'case 0xffffffffu:if(root_owner==0x{key}u)return false;break;')
        else:
            candidate = candidate.replace('==0)return true;',
                                          '==0)return true;else return false;')
        code.append(candidate)
    code.append('}')
    (work / 'update_queries.inc').write_text('\n'.join(code))


def variant_fixtures(work):
    source = SOURCE.read_text()
    bodies = {key: variants.function(source, key) for key in variants.PINS}
    canonical = '\n'.join(bodies.values())
    prepared = overlay.install(canonical, group_literal_stack_pops(literal(canonical))[0])
    installed = variants.install(canonical, prepared)
    if variants.install(canonical, installed) != installed:
        raise ValueError('Duplicate variant installation')
    code = []
    for key, original in bodies.items():
        candidate = variants.function(installed, key)
        if f'bridge<0x{key}u>' not in candidate:
            raise ValueError(f'Missing variant owner {key}')
        replay = variants.reference(key, original)
        if replay not in candidate:
            raise ValueError(f'Missing variant replay {key}')
        for text in (canonical, prepared):
            mutated = text.replace(variants.function(text, key), variants.function(text, key).replace('s.', 'z.', 1))
            try:
                variants.install(mutated, prepared) if text == canonical else variants.install(canonical, mutated)
            except ValueError:
                continue
            raise ValueError(f'Mutated variant {key} admitted')
    code.append('namespace original {')
    code.extend(bodies.values())
    code.append(variants.original_partition('1e3f30', bodies['1e3f30']).replace('run_1e3f30', 'run_1e401c'))
    code.append('}\nnamespace candidate {')
    for key in bodies:
        candidate = variants.function(installed, key).replace('static void run_', 'static bool run_', 1)
        replay = variants.reference(key, bodies[key])
        candidate = candidate.replace(replay, 'REPLAY').replace('return;', 'return true;').replace('REPLAY', replay)
        if key == '1e3f30':
            # The pre-existing mode selection runs before the new bridge.
            # Also test the new partition in isolation for clean refusals.
            part = candidate[candidate.index('    switch(halo2::native_update_variants::bridge'):]
            code.append('static bool run_1e401c(WorldState &s) {\n' +
                        part.replace('case 0xffffffffu:break;', 'case 0xffffffffu:return false;'))
        else:
            candidate = candidate.replace('case 0xffffffffu:break;',
                                          f'case 0xffffffffu:if(root_owner==0x{key}u)return false;break;')
        code.append(candidate)
    code.append('}')
    # The separate overlay symbol service belongs to the prefix. Supply
    # its unchanged-key case equally to both executions.
    (work / 'update_variants.inc').write_text('\n'.join(code).replace(
        'source_weapon_animation_scoped_overlay_symbol_tu15', 'fixture_symbol'))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=512)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--sanitize', action='store_true')
    group = parser.add_mutually_exclusive_group()
    group.add_argument('--variants', action='store_true')
    group.add_argument('--motion', action='store_true')
    parser.add_argument('--xbe', type=Path)
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH') or args.cases < 32:
        parser.error('Run through tools/run_test.py with at least 32 cases')
    test = VARIANT_TEST if args.variants else MOTION_TEST if args.motion else TEST
    image, sites, oracle = None, {}, {}
    inputs = (SOURCE, test, ROOT / 'src/physics/runtime/native_tu15_move_queries.hpp',
              Path(binding.__file__), Path(__file__), ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
              ROOT / 'tests/native_tu15_update_query_harness.hpp')
    if args.variants:
        inputs += (VARIANT_HEADER, Path(variants.__file__), Path(overlay.__file__),
                   ROOT / 'src/gameplay/weapons/native_tu15_weapon_overlay_query.hpp')
    elif args.motion:
        if not args.xbe:
            parser.error('--motion requires --xbe pointing to the authenticated TU1.5 image')
        import native_tu15_sse_test_oracle as sse
        image = sse.authenticated_image(args.xbe)
        inputs += (MOTION_HEADER, Path(motion.__file__), Path(sse.__file__),
                   ROOT / 'src/physics/runtime/native_tu15_update_vehicle_ground.hpp',
                   ROOT / 'src/gameplay/vehicles/native_tu15_vehicle_ground_effect_emit_systems.hpp')
        oracle = dict(image_sha256=sse.IMAGE_SHA256, arithmetic=sites)
    else:
        inputs += (HEADER, Path(queries.__file__), ROOT / 'src/rendering/effects/native_tu15_curve_table_sample_systems.hpp')
    hashes = {str(path.relative_to(ROOT)): hashlib.sha256(path.read_bytes()).hexdigest() for path in inputs}
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as scratch:
        work = Path(scratch)
        if args.variants:
            variant_fixtures(work)
        else:
            fixtures(work, image, sites)
        binary = work / test.stem
        flags = [os.environ.get('CXX', 'c++'), '-std=c++20', '-O2', '-fno-fast-math',
                 '-ffp-contract=off', '-frounding-math', '-Iinclude', '-Isrc']
        if args.sanitize:
            flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        subprocess.run([*flags, '-I' + scratch, test, '-o', binary], cwd=ROOT, check=True)
        env = os.environ.copy()
        for key in ('HALO2_REFERENCE_UPDATE_QUERIES', 'HALO2_VERIFY_UPDATE_QUERIES', 'HALO2_CENSUS_NATIVE_BRIDGES',
                    'HALO2_REFERENCE_UPDATE_MOTION', 'HALO2_VERIFY_UPDATE_MOTION',
                    'HALO2_REFERENCE_UPDATE_VARIANTS', 'HALO2_VERIFY_UPDATE_VARIANTS'):
            env.pop(key, None)
        results = {}
        for mode in ('normal', 'verify', 'census', 'reference'):
            output = subprocess.run([binary, str(args.cases), mode], cwd=work, env=env,
                                    text=True, stdout=subprocess.PIPE, check=True).stdout
            results[mode] = json.loads(output)
            print(mode, output.strip())
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(flags=flags, sha256=hashes, cases=args.cases, results=results, **oracle),
                                          indent=2, sort_keys=True) + '\n')


if __name__ == '__main__':
    main()
