#!/usr/bin/env python3
"""Compare the complete contact owner with both authenticated LiveSupport routes."""
import argparse
import hashlib
import importlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

import native_frame_impact as binding
import native_tu15_sse_test_oracle as oracle
from native_frame_move_contacts import body, digest
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK
from specialize_native_operands import group_literal_stack_pops
from validate_native_update_actions_tu15 import memory_arithmetic

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
HEADER = ROOT / 'src/physics/runtime/native_tu15_frame_impact.hpp'
TEST = ROOT / 'tests/native_tu15_frame_impact_tests.cpp'
CODE = '7ce31ce1d7fe2d85161b9602a9d39534e46abd85bc6e3c2223007a212e02baa3'
PHASES = (
    'ricochet', 'response_selector', 'impact_context', 'incident_vector', 'contact_damage',
    'contact_material', 'impact_effect', 'response_handoff', 'contact_speed', 'effect_packet',
    'direct_damage_gate', 'impact_scale', 'motion_variance', 'effect_frame', 'effect_iteration',
    'contact_finalization', 'follow_up_effects',
)


def fixture(image, sites, production=None):
    canonical = SOURCE.read_text()
    direct, _, after = binding.authenticate(canonical)
    raw = body(canonical, binding.ENTRY)
    assert hashlib.sha256(image.read(0xffa60, 0x100d03 - 0xffa60)).hexdigest() == CODE
    table = struct.unpack('<14I', image.read(0x100d04, 56))
    # Run exactly the existing phase installers in production order. The
    # independent full-unit preparation must yield the same bound bytes.
    phases = group_literal_stack_pops(ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', raw))[0] + '\n'
    for name in PHASES:
        phase = importlib.import_module('native_projectile_' + name + '_replacements')
        phases, _ = phase.install(raw + '\n', phases)
    prepared = body(phases, binding.ENTRY)
    assert digest(prepared) == binding.PREPARED
    installed, registry = binding.install(canonical, phases)
    assert binding.install(canonical, installed) == (installed, registry)
    bound = body(installed, binding.ENTRY)
    if production is not None:
        assert body(production.read_text(), binding.ENTRY) == bound
    for source, candidate in (
            (canonical.replace('s.push(0xffd74u,0xffd79u)', 's.push(0xffd74u,0xffd7au)'), phases),
            (canonical.replace(body(canonical, 'd8bb0'), ''), phases),
            (canonical, phases.replace('0x10098fu', '0x100990u', 1)),
            (canonical, installed.replace('goto L100272;', 'goto L100273;', 1))):
        try:
            binding.install(source, candidate)
        except ValueError:
            continue
        raise ValueError('Accepted changed FFA60 route')

    # Check all thirty multiplications and nine additions against their
    # physical XBE register or memory operands. The inline assembly oracle
    # fixes the source operand order even when both operands carry NaNs.
    raw = oracle.original_arithmetic(raw, image, sites, 22)
    raw = memory_arithmetic(raw, image, sites, 17)
    normalized = {site: stmt for site, stmt in re.findall(
        r'instruction\(0x([0-9a-f]+)u\);\} ([^\n]+)', raw) if site in sites}
    def replace_arithmetic(match):
        return match[1] + normalized[match[2]]
    prepared, count = re.subn(r'(s.instruction_literal\(0x([0-9a-f]+)u\); )s.xmm\[\d\]=_mm_mul_ss.*',
                              replace_arithmetic, prepared)
    assert count == 7
    candidate = bound.replace('case 0xffffffffu:break;', 'case 0xffffffffu:declined=true;break;')
    assert candidate != bound
    values = (0x46a0d0, 0x46a0ec, 0x46a0c8, 0x46a160, 0x46a0e8, 0x46a180, 0x46a4c0, 0x456918,
              0x46a7d4, 0x46a130, 0x41c4cc)
    constants = ','.join(f'{{{p},{int.from_bytes(image.read(p, 4), "little")}}}' for p in values)
    source = [re.search(r'^std::uint32_t canonical_branch\([^\n]+', canonical, re.M)[0],
              'constexpr Word constants[][2]{' + constants + '};',
              'constexpr Word routes[]{' + ','.join(map(str, table)) + '};',
              'constexpr Word returns[]{' + ','.join('0x' + pc for pc in after) + '};']
    for child in direct:
        source.append(f'static void run_{child}(WorldState &s){{event_child(s,0x{child});}}')
    source += ['namespace canonical {', raw, '}', 'namespace retained {', prepared, '}',
               'namespace installed {', 'bool declined;', candidate,
               'bool run(WorldState &s){declined=false; run_ffa60(s); return !declined;}', '}']
    return '\n'.join(source)


def collect_sources():
    paths = [SOURCE, HEADER, TEST, Path(__file__), Path(binding.__file__), Path(oracle.__file__)]
    for phase in PHASES:
        paths.append(ROOT / 'tools' / f'native_projectile_{phase}_replacements.py')
        paths.append(ROOT / 'src/gameplay/weapons' / f'native_tu15_projectile_{phase}.hpp')
    paths += [ROOT / path for path in (
        'tools/native_frame_move_contacts.py', 'tools/validate_native_update_actions_tu15.py',
        'tools/native_projectile_timer_fdf59_replacements.py', 'include/halo2/source_projectile_effect_observer.hpp',
        'tests/native_tu15_update_service_harness.hpp', 'tests/native_tu15_update_query_harness.hpp',
        'tests/native_tu15_frame_misc_harness.hpp', 'src/physics/runtime/native_tu15_update_service.hpp',
        'src/physics/runtime/native_tu15_update_common.hpp', 'src/physics/runtime/native_tu15_move_queries.hpp',
        'src/physics/runtime/native_tu15_object_tick.hpp', 'src/physics/runtime/native_tu15_raw_x87_scope.hpp',
        'src/physics/runtime/native_tu15_frame_impact_request.hpp', 'src/physics/runtime/native_tu15_frame_stores.hpp',
        'src/gameplay/weapons/native_tu15_projectile_impact_presentation.hpp',
        'tools/native_projectile_impact_presentation_replacements.py',
        'src/physics/runtime/physics_contact_runtime_internal.hpp', 'src/physics/runtime/physics_step_internal.hpp',
        'src/physics/runtime/native_tu15_two_bone_solve.hpp',
        'src/gameplay/weapons/native_tu15_projectile_normalize_vector.hpp')]
    return {str(path.relative_to(ROOT)): hashlib.sha256(path.read_bytes()).hexdigest() for path in paths}


def main():
    if not __debug__:
        raise RuntimeError('Validation requires Python assertions')
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--xbe', type=Path, required=True)
    p.add_argument('--production', type=Path, help='Compare the exact prepared LiveSupport unit')
    p.add_argument('--cases', type=int, default=4096)
    p.add_argument('--compiler', default=os.environ.get('CXX', 'c++'))
    p.add_argument('--sanitize', action='store_true')
    p.add_argument('--negative-control', action='store_true')
    p.add_argument('--summary', type=Path)
    args = p.parse_args()
    if args.cases < 64:
        p.error('The directed cases require --cases of at least 64')
    inputs = collect_sources()
    image = oracle.authenticated_image(args.xbe)
    sites = {}
    text = fixture(image, sites, args.production)
    report = dict(inputs=inputs, xbe=oracle.IMAGE_SHA256, code=CODE, scalar_sites=sites,
                  canonical=binding.SOURCE, phases=binding.PREPARED, fixture=digest(text), runs={})
    if args.production:
        report['production'] = hashlib.sha256(args.production.read_bytes()).hexdigest()
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as directory:
        work = Path(directory)
        (work / 'impact_fixture.inc').write_text(text)
        binary = work / 'impact'
        flags = ['-O1', '-g0', '-fsanitize=address,undefined', '-fno-sanitize-recover=all'] if args.sanitize else ['-O2']
        command = [args.compiler, '-std=c++20', '-ffp-contract=off', '-fno-fast-math', *flags, '-I', str(work),
                   '-I', str(ROOT / 'src'), '-I', str(ROOT / 'include'), str(TEST),
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-o', str(binary)]
        report['compiler'] = [part.replace(str(work), '$SCRATCH') for part in command]
        subprocess.run(command, check=True)
        for mode, cases in (('native', args.cases), ('reference', args.cases), ('rebind', min(1024, args.cases))):
            env = dict(os.environ)
            env.pop('HALO2_REFERENCE_FRAME_IMPACT', None)
            env.pop('HALO2_TEST_REBIND_VIEWS', None)
            if mode == 'rebind':
                env['HALO2_TEST_REBIND_VIEWS'] = '1'
            result = subprocess.run([binary, str(cases), mode], text=True, env=env, capture_output=True)
            print(mode, result.stdout.strip(), flush=True)
            if result.returncode:
                print(result.stderr, file=sys.stderr)
            result.check_returncode()
            data = json.loads(result.stdout)
            assert data['activated'] == (0 if mode == 'reference' else 26)
            if mode == 'rebind':
                assert data['remapped'] > 0
            report['runs'][mode] = data
        if args.negative_control:
            header = work / HEADER.relative_to(ROOT / 'src')
            header.parent.mkdir(parents=True, exist_ok=True)
            report['mutations'] = []
            for name, needle, wrong in (
                    ('omitted effect observer', 'if (capture) source_complete_', 'if (false) source_complete_'),
                    ('altered event record', 'save(0x100af0, 0x17c, g[eax]);', 'save(0x100af0, 0x17c, none);')):
                src = HEADER.read_text()
                assert src.count(needle) == 1
                header.write_text(src.replace(needle, wrong))
                subprocess.run(command, check=True)
                result = subprocess.run([binary, '64', 'native'], text=True, env=env, capture_output=True, cwd=work)
                assert result.returncode != 0 and 'retained mismatch' in result.stderr, result.stderr
                print('Rejected', name, flush=True)
                report['mutations'].append(name)
    if inputs != collect_sources():
        raise ValueError('Source changed during FFA60 verification')
    if args.summary:
        args.summary.parent.mkdir(parents=True, exist_ok=True)
        args.summary.write_text(json.dumps(report, sort_keys=True, indent=2) + '\n')


if __name__ == '__main__':
    main()
