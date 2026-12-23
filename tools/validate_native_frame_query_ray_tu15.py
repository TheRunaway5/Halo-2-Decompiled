#!/usr/bin/env python3
"""TU1.5 16DE12 / 16DFAA diameter ray handoffs. Run under tools/run_test.py."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_frame_update_callbacks as sphere
import validate_native_backwash_effect_tu15 as ray
from specialize_native_operands import INSTRUCTION

ROOT = ray.ROOT
TEST = ROOT / 'tests/native_tu15_frame_query_ray_tests.cpp'
WORLD = ROOT / 'src/physics/physics_live_world_tu15.cpp'
UNITS = (TEST, ROOT / 'src/runtime/source_runtime_memory.cpp',
         ROOT / 'src/runtime/source_runtime_snapshot_bytes.cpp', ROOT / 'src/assets/cache_file_snapshot.cpp')
EXTRA = ('src/physics/runtime/native_tu15_frame_query_ray.hpp',
         'src/physics/runtime/native_tu15_frame_query_ray_kernel.hpp',
         'src/physics/runtime/native_tu15_frame_update_sphere.hpp',
         'src/physics/runtime/native_tu15_frame_callbacks.hpp',
         'src/physics/runtime/native_tu15_frame_world_queries_boundary.hpp',
         'src/physics/runtime/native_tu15_frame_tick.hpp',
         'src/physics/runtime/native_tu15_required_owner_policy.hpp',
         'src/physics/runtime/physics_contact_runtime_internal.hpp',
         'src/physics/runtime/physics_world_runtime_internal.hpp',
         'src/runtime/source_runtime_write_protection.inc',
         'include/halo2/source_runtime_write_protection.hpp',
         'tools/native_frame_scene_callbacks.py', 'tools/native_frame_update_callbacks.py',
         'tools/specialize_native_operands.py', 'tools/validate_native_tu15_prt_helpers.py',
         'tools/observe_native_campaign_ai_vector_math_tu15.cpp')
CONTROLS = ('HALO2_REFERENCE_FRAME_QUERY_RAY', 'HALO2_REFERENCE_BACKWASH_EFFECT',
            'HALO2_REFERENCE_FRAME_CALLBACKS', 'HALO2_REFERENCE_WRITE_DISPATCH')


def count_fields(text):
    lines = [line for line in text.splitlines() if line.startswith('Native sphere ray transfer: ')]
    if not lines:
        return {}
    if len(lines) != 1:
        raise ValueError('Unexpected number of counters')
    values = {key: int(value) for key, value in re.findall(r'(\w+)=(\d+)', lines[0])}
    if (values['direct'] + values['declined'] != values['calls'] or
            values['positive'] + values['negative'] != values['direct'] or
            values['finished'] + values['interrupted'] != values['direct']):
        raise ValueError('Inconsistent transfer accounting')
    return values


def signatures():
    files = (*ray.INPUTS, *UNITS, Path(__file__), *(ROOT / name for name in EXTRA))
    pins = {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in files}
    text = WORLD.read_text()
    branch = text[text.index('if(source_combat_action_tu15_owns_entry(c.target))'):].split('// Combat owns', 1)[0]
    if ('#include "physics/runtime/native_tu15_frame_query_ray_kernel.hpp"' not in text or
            re.sub(r'\s+', '', branch) != (
                'if(source_combat_action_tu15_owns_entry(c.target)){#ifdefHALO2_NATIVE_FRAME_TICK'
                'std::optional<native_frame_query_ray::Scope>ray;'
                'if(c.target==0x24fcc0u&&!c.tail&&!o&&&m==&bank&&image==SourcePhysicsContactImage::TitleUpdate15&&'
                '(c.instruction==0x16de12u||c.instruction==0x16dfaau))'
                'ray.emplace(effect_frame_owner(),services(),this,valid_frame_transfer,a,c.instruction);')):
        raise ValueError('Changed World query owner binding')
    return pins, sphere.digest(branch)


def fixtures(scratch, args):
    pins, rejects = ray.fixtures(scratch, args)
    source = ray.NORMALIZE.read_text()
    original = sphere.body(source, '16d740')
    current = INSTRUCTION.sub(r's.instruction_literal(\1);', original)
    bound = sphere.binding(original, current, '16d740', sphere.PINS['16d740'])
    if sphere.digest(source) != sphere.SOURCE:
        raise ValueError('Unexpected LiveSupport input')
    for site in ('16de12', '16dfaa'):
        if bound.count(f'case 0x{site}u: dispatch(s,0x24fcc0u,0x{site}u,false); return;') != 1:
            raise ValueError('Changed 16D740 route ' + site)
    for left, right in ((original.replace('0x16de12u', '0x16de93u'), current),
                        (original, current.replace('0x16dfaau', '0x16de93u'))):
        try:
            sphere.binding(left, right, '16d740', sphere.PINS['16d740'])
        except ValueError:
            rejects += 1
        else:
            raise ValueError('Mutated caller admitted')

    def block(text, first, end):
        return text[text.index(first):text.index(end, text.index(first))]

    # Keep only reachable basic blocks of clip_offset. Its terminal label
    # precedes TEST BL,BL (16DFF9), which belongs to accumulate().
    offset = (block(original, 'if(s.services.instruction){s.services.instruction(0x16dddcu);', 'L16de45:') +
              block(original, 'L16df04:', 'L16dff9:'))
    fixtures_text = ray.TEST.read_text()
    constants = block(fixtures_text, 'constexpr Word stack', 'template<class Fn>')
    make_case = block(fixtures_text, 'Case fixture(', 'bool validate(')
    helpers = block(fixtures_text, 'std::string hex_bytes(', 'Json banks(')
    code = [constants, make_case, '#ifdef HALO2_RAY_PHYSICAL', 'using Json=nlohmann::json;', helpers,
            '#endif', 'void original_offset(WorldState& s) {', offset, 'L16dff9: return;', '}']
    (scratch / 'query_ray.inc').write_text('\n'.join(code))
    return dict(**pins, sphere=dict(source=sphere.digest(original), installed=sphere.digest(bound),
                                    interval=sphere.digest(offset))), rejects


def physical(xbe, scratch, exe, env, pins):
    from oracle_smg_firing_1_1 import Xbe
    from validate_native_tu15_prt_helpers import PIN, physical_original

    if hashlib.sha256(xbe.read_bytes()).hexdigest() != PIN:
        raise ValueError('Expected English TU1.5 image')
    image = Xbe(xbe)
    run = subprocess.run([str(exe), '41', 'physical'], cwd=scratch, env=env,
                         text=True, check=True, capture_output=True)
    counts = count_fields(run.stderr)
    rows = [json.loads(row) for row in run.stdout.splitlines()]
    if counts['positive'] != len(rows) or counts['negative'] != len(rows) or counts['declined']:
        raise RuntimeError('Missing direct original-image controls')
    if len(rows) != 41:
        raise ValueError('Missing original controls')
    candidates = [row.pop('candidate') for row in rows]
    for address, size in ((0x44ac8c, 36), (0x45695c, 4), (0x46a0d0, 4), (0x46a0e8, 8), (0x46a30c, 4)):
        for row in rows:
            block = next(b for b in row['banks'] if b['address'] <= address < b['address'] + len(b['before']) // 2)
            start = address - block['address']
            if bytes.fromhex(block['before'])[start:start + size] != image.read(address, size):
                raise ValueError('Changed original constant ' + hex(address))
    entries = tuple(int(key, 16) for key in pins if key != 'sphere')
    proof, details = physical_original(image, rows, scratch, entries=(0x16d740, *entries, 0x30bd0),
                                       regions=((0x44a000, 4096), (0x456000, 4096), (0x46a000, 4096),
                                                (0x61000000, 0x7000), (0x6100c000, 4096)))
    seen, stores = set(), 0
    digest = hashlib.sha256()
    for row, expected, outcome in zip(rows, candidates, proof['cases'], strict=True):
        if (not outcome['completed'] or outcome['stopped_at'] != row['stop_pc'] or
                outcome['id'] != row['id'] or not outcome['live_x87_unchanged']):
            raise RuntimeError('Original missed boundary at ' + row['name'])
        hardware = dict(gp=outcome['boundary_gp'], eflags=outcome['boundary_eflags'],
                        xmm=outcome['boundary_xmm'], fp=outcome['after_fp'],
                        writes=outcome['writes'], after=outcome['banks'])
        for key, value in hardware.items():
            if expected[key] != value:
                detail = str((expected[key], value)) if key not in ('after', 'writes') else ''
                if key == 'writes':
                    detail = next((str((a, b)) for a, b in zip(expected[key], value) if a != b),
                                  str((len(expected[key]), len(value))))
                raise RuntimeError(f"Original mismatch at {row['name']} in {key} {detail}")
        seen.update(outcome['executed_sites'])
        stores += len(outcome['writes'])
        digest.update(json.dumps(hardware, sort_keys=True).encode())
    required = {0x16de12, 0x16dfaa, 0x16df04, 0x16df27, 0x16dfd9, 0x30bd0, *entries}
    if not required <= seen or 0x16de93 in seen:
        raise RuntimeError(f'Incomplete or unrelated caller branches {required - seen}')
    print('i386', len(rows), 'cases,', len(seen), 'sites,', stores, 'ordered writes')
    return dict(**details, xbe_sha256=PIN, ordered_writes=stores, executed_sites=len(seen), counters=counts,
                comparison_sha256=digest.hexdigest(), direct='unobserved ABI, child entries, serial and complete banks',
                trace='separate generated store trace on the same inputs with matching unobserved result')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=192)
    parser.add_argument('--compiler', default='clang++')
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--xbe', type=Path)
    parser.add_argument('--report', type=Path)
    parser.set_defaults(specialize=False, syntax=False)
    args = parser.parse_args()
    if args.cases < 41 or not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Run via tools/run_test.py with at least 41 cases')
    before, binding = signatures()
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as tmp:
        scratch = Path(tmp)
        pins, rejects = fixtures(scratch, args)
        exe = scratch / 'sphere-ray'
        flags = ['-std=c++20', '-O2', '-ffp-contract=off', '-fno-fast-math', '-frounding-math',
                 '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread',
                 '-DHALO2_NATIVE_FRAME_TICK=1', '-Isrc', '-Iinclude', '-I' + tmp]
        if args.xbe:
            flags.append('-DHALO2_RAY_PHYSICAL')
        if args.sanitize:
            flags += ['-O1', '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        command = [args.compiler, *flags, *(str(p.relative_to(ROOT)) for p in UNITS), '-o', str(exe)]
        subprocess.run(command, cwd=ROOT, check=True)
        env = os.environ.copy()
        for key in (*CONTROLS, 'HALO2_CENSUS_NATIVE_BRIDGES', 'HALO2_CENSUS_COUNT_NATIVE_REPORTS'):
            env.pop(key, None)
        env['HALO2_NATIVE_FRAME_TICK_STATS'] = '1'
        results = {}
        for flag in ('native', *CONTROLS):
            selected = env if flag == 'native' else dict(env, **{flag: '1'})
            run = subprocess.run([str(exe), str(args.cases), 'test'], cwd=scratch, text=True,
                                 env=selected, capture_output=True)
            print(flag, run.stdout.strip(), run.stderr.strip())
            run.check_returncode()
            counts = count_fields(run.stderr)
            if ((not counts) != (flag == 'HALO2_REFERENCE_FRAME_CALLBACKS') or
                    (counts.get('direct', 0) > 0) != (flag == 'native')):
                raise RuntimeError('Wrong reference route ' + flag)
            results[flag] = dict(**json.loads(run.stdout), counters=counts)
        original = physical(args.xbe, scratch, exe, env, pins) if args.xbe else None
    if signatures() != (before, binding):
        raise RuntimeError('Inputs changed during validation')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(passed=True, source_sha256=before,
            world_binding_sha256=binding, body_pins=pins, rejected_mutations=rejects,
            compiler=subprocess.check_output([args.compiler, '--version'], text=True).splitlines()[0],
            command=[part.replace(tmp, '@SCRATCH@') for part in command], original=original,
            results=results, retained_large_artifacts=[]), indent=2) + '\n')


if __name__ == '__main__':
    main()
