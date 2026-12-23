#!/usr/bin/env python3
"""Differential of TU1.5 area damage. Run under tools/run_test.py."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import native_frame_waterworks_damage as binding
import specialize_native_operands as specialize

ROOT = Path(__file__).resolve().parents[1]
SANDBOX = ROOT / 'src/gameplay/objects/source_sandbox_special_tu15_generated.cpp'
SOURCE = ROOT / 'src/gameplay/units/source_combat_action_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_waterworks_damage_tests.cpp'
INPUTS = (SOURCE, SANDBOX, TEST, Path(__file__), Path(binding.__file__), Path(binding.contact.__file__),
          Path(binding.combat.__file__), Path(specialize.__file__), ROOT / 'src' / binding.HEADER,
          ROOT / 'tools/native_frame_effect_runtime.py',
          ROOT / 'tools/native_frame_misc_replacements.py',
          ROOT / 'src/physics/runtime/native_tu15_scalar_sse.hpp',
          ROOT / 'src/physics/runtime/native_tu15_update_common.hpp',
          ROOT / 'src/physics/runtime/native_tu15_update_service.hpp',
          ROOT / 'src/physics/runtime/native_tu15_update_filter_service.hpp',
          ROOT / 'src/physics/runtime/native_tu15_update_occlusion_service.hpp',
          ROOT / 'src/physics/runtime/native_tu15_update_radial_service.hpp',
          ROOT / 'src/physics/runtime/native_tu15_update_radial_target_service.hpp',
          ROOT / 'src/physics/runtime/native_tu15_move_queries.hpp',
          ROOT / 'src/physics/runtime/native_tu15_object_tick.hpp',
          ROOT / 'tools/validate_native_tu15_prt_helpers.py',
          ROOT / 'src/physics/physics_live_support_tu15_generated.cpp',
          ROOT / 'tests/native_tu15_waterworks_damage_replay.hpp',
          ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
          ROOT / 'tests/native_tu15_movement_differential.hpp')


def hashes():
    return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in INPUTS}


def group(scratch, args, sandbox):
    source = SANDBOX if sandbox else SOURCE
    namespace = 'sandbox' if sandbox else 'combat'
    owners = binding.SANDBOX if sandbox else binding.COMBAT
    raw = source.read_text()
    names = ('selected',) if sandbox else ('selected', 'native_single_spill', 'canonical_branch')
    helpers = [binding.helper(raw, name, sandbox) for name in names]
    if args.specialize or args.syntax:
        output = scratch / source.name
        flags = [] if sandbox else ['--bind-combat-native-entries']
        subprocess.run([sys.executable, '-B', str(Path(specialize.__file__)), '--source', str(source),
                        '--output', str(output), *flags], cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
        prepared = output.read_text()
        receipt = json.loads(output.with_suffix('.operands.json').read_text())
        if not set(owners) <= receipt.get('native_frame_owners', {}).keys():
            raise ValueError('Incomplete area damage receipt')
        if args.syntax:
            subprocess.run([args.compiler, '-std=c++20', '-Isrc', '-Iinclude', '-Wno-ignored-attributes',
                            '-fsyntax-only', str(output)], check=True, cwd=ROOT)
    else:
        parts = [binding.literal_operands(specialize.INSTRUCTION.sub(
                 r's.instruction_literal(\1);', binding.body(raw, e))) for e in owners]
        prepared = binding.install(raw, '\n'.join(helpers + parts))[0]
    if binding.install(raw, prepared)[0] != prepared:
        raise ValueError('Incomplete or duplicate area damage binding')
    rejects, pins, targets, code, cases, coverage = 0, {}, set(), [], [], []
    for entry in owners:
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
                raise ValueError('Altered area damage body or route admitted ' + entry)
        direct, _, _, returns = binding.calls(original)
        targets.update(direct)
        pcs = sorted(set(re.findall(r's\.services\.instruction\((0x[a-f0-9]+u)\);', original)))
        pins[entry] = dict(source=binding.digest(original), installed=binding.digest(installed),
                           instruction_count=len(pcs), continuations=returns)
        candidate = installed.replace(hook, '', 1).replace('static void run_', 'bool candidate_', 1)
        candidate = candidate.replace('return;', 'return true;')
        hook = hook.replace('case 0u:return;', 'case 0u:return true;')
        hook = hook.replace('case 0xffffffffu:break;', 'case 0xffffffffu:return false;')
        replay = binding.reference(entry, original)
        if prepared.count(replay + installed) != 1:
            raise ValueError('Missing damage replay ' + entry)
        try:
            binding.install(raw, prepared.replace(replay, replay.replace('return;', 'return ;'), 1))
        except ValueError:
            rejects += 1
        else:
            raise ValueError('Altered damage verifier admitted ' + entry)
        code.append(replay)
        code.append(original.replace('static void run_', 'void original_', 1))
        code.append(candidate.replace('{\n', '{\n' + hook, 1))
        cases.append(f'case 0x{entry}u:return check(entry,n,c,t,{namespace}::original_{entry},{namespace}::candidate_{entry},32);')
        coverage.append(f'case 0x{entry}u:return {{{",".join(pcs)}}};')
    stubs = [f'void run_{target}(WorldState& s) {{ child(s,0x{target}u); }}' for target in sorted(targets)]
    bodies = [f'namespace {namespace} {{', *helpers, *stubs, *code, '}']
    return pins, rejects, bodies, cases, coverage


def fixtures(scratch, args):
    pins, rejects, bodies, cases, coverage = {}, 0, [], [], []
    for sandbox in (False, True):
        rows, count, generated, routes, sites = group(scratch, args, sandbox)
        pins.update(rows)
        rejects += count
        bodies.extend(generated)
        cases.extend(routes)
        coverage.extend(sites)
    (scratch / 'damage_bodies.inc').write_text('\n'.join(bodies))
    (scratch / 'damage_cases.inc').write_text('\n'.join(cases))
    (scratch / 'damage_coverage.inc').write_text('\n'.join(coverage))
    (scratch / 'damage_entries.inc').write_text(','.join('0x' + e + 'u' for e in pins))
    return pins, rejects


def physical(args, scratch, env):
    from oracle_smg_firing_1_1 import Xbe
    from validate_native_tu15_prt_helpers import PIN, physical_original

    if hashlib.sha256(args.xbe.read_bytes()).hexdigest() != PIN:
        raise RuntimeError('Expected the owned English TU1.5 executable')
    raw, sandbox = SOURCE.read_text(), SANDBOX.read_text()
    live = (ROOT / 'src/physics/physics_live_support_tu15_generated.cpp').read_text()
    # Link six retained external translations. The comparison stops before
    # any other external child, with no return substituted on either side.
    leaves, links, stops = [], [], set()
    external = {'11f9c0': live, '30bd0': sandbox, 'd80a0': live,
                '1e7810': live, 'bcdf0': sandbox, 'bd080': raw}
    for entry, source in external.items():
        text = binding.body(source, entry)
        start = text.index(f'if(s.services.instruction){{s.services.instruction(0x{entry}u);}}')
        text = text.splitlines()[0] + '\n' + text[start:]
        text = binding.literal_operands(specialize.INSTRUCTION.sub(r's.instruction_literal(\1);', text))
        text = binding.DIRECT.sub(lambda m: f'child(s,0x{m[1]}u)', text)
        leaves.append(text)
        links.append(f'case 0x{entry}u: return run_{entry}(state);')
    for entry in binding.OWNERS:
        namespace = 'sandbox' if entry in binding.SANDBOX else 'combat'
        source = sandbox if entry in binding.SANDBOX else raw
        direct, dispatched, _, _ = binding.calls(binding.body(source, entry))
        stops.update(direct + dispatched)
        links.append(f'case 0x{entry}u: if ({namespace}::candidate_{entry}(state)) return; break;')
    stops.difference_update(binding.OWNERS)
    stops.difference_update(external)
    (scratch / 'damage_external.inc').write_text('\n'.join(leaves))
    (scratch / 'damage_links.inc').write_text('\n'.join(links))
    (scratch / 'damage_stops.inc').write_text(','.join(f'0x{e}u' for e in sorted(stops)))
    binary = scratch / 'replay'
    command = [args.compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off',
               '-frounding-math', '-DHALO2_DAMAGE_REPLAY', '-Iinclude', '-Isrc', '-I' + str(scratch),
               str(TEST.relative_to(ROOT)), '-o', str(binary)]
    subprocess.run(command, cwd=ROOT, check=True)
    out = subprocess.check_output([str(binary)], text=True, cwd=scratch, env=env)
    rows = [json.loads(line) for line in out.splitlines()]
    results = [row.pop('result') for row in rows]
    entries = tuple(int(e, 16) for e in (*binding.OWNERS, *external))
    regions = ((0x46a000, 4096), (0x474000, 4096), (0x4ea000, 0x3000),
               (0x4f0000, 0x6000), (0x52b000, 4096),
               *((page << 20, 8192) for page in range(0x101, 0x115)),
               (0x2000a000, 8192))
    proof, details = physical_original(Xbe(args.xbe), rows, scratch, entries=entries, regions=regions)
    sites, endpoints = set(), {}
    for row, expected, actual in zip(rows, proof['cases'], results, strict=True):
        if (not expected['completed'] or
                expected['id'] != row['id'] or not expected['live_x87_unchanged']):
            raise ValueError(f"Original missed its boundary at {row['name']}")
        sites.update(expected['executed_sites'])
        stop = expected['stopped_at']
        label = 'returned' if stop == row['stop_pc'] else f'before_{stop:x}'
        counts = endpoints.setdefault(f"{row['entry']:x}", {})
        counts[label] = counts.get(label, 0) + 1
        for key in actual:
            if actual[key] != expected[key]:
                pair = (actual[key], expected[key])
                if key in ('banks', 'writes'):
                    pair = next(((a, b) for a, b in zip(*pair) if a != b), tuple(map(len, pair)))
                raise ValueError(f"{row['entry']:x} case {row['id']} differs in {key}, "
                                 f"native {str(pair[0])[:300]} original {str(pair[1])[:300]}")
    if not set(entries).issubset(sites) or len(rows) != len(binding.OWNERS) * 24:
        raise ValueError('Incomplete area damage replay')
    returned = sum(e.get('returned', 0) for e in endpoints.values())
    if returned != 107:
        raise ValueError('Area damage replay endpoint coverage changed')
    details.update(endpoints=endpoints, returned=returned, prefixes=len(rows) - returned, xbe_sha256=PIN, compared_writes=sum(len(r['writes']) for r in results),
                   sites=len(sites), command=[s.replace(str(scratch), '@SCRATCH@') for s in command],
                   result_sha256=hashlib.sha256(out.encode()).hexdigest())
    print('physical TU1.5', len(rows), 'returns or child boundaries,', details['original_instructions'],
          'instructions,', details['compared_writes'], 'ordered stores')
    return details


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, help='Also replay the unchanged English TU1.5 instructions on i386')
    parser.add_argument('--cases', type=int, default=500)
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--specialize', action='store_true')
    parser.add_argument('--syntax', action='store_true')
    parser.add_argument('--compiler', default=os.environ.get('CXX', 'c++'))
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    if args.cases < 48 or not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Run via tools/run_test.py with at least 48 cases')
    before = hashes()
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as path:
        scratch = Path(path)
        pins, rejects = fixtures(scratch, args)
        binary = scratch / 'damage'
        flags = ['-std=c++20', '-O1' if args.sanitize else '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math']
        if args.sanitize:
            flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        command = [args.compiler, *flags, '-Iinclude', '-Isrc', '-I' + path,
                   str(TEST.relative_to(ROOT)), '-o', str(binary)]
        subprocess.run(command, cwd=ROOT, check=True)
        env = os.environ.copy()
        for key in ('HALO2_REFERENCE_UPDATE_COMMON', 'HALO2_VERIFY_UPDATE_COMMON', 'HALO2_CENSUS_NATIVE_BRIDGES',
                    'HALO2_CENSUS_COUNT_NATIVE_REPORTS'):
            env.pop(key, None)
        results = {}
        for mode in ('normal', 'census', 'verify'):
            out = subprocess.check_output([str(binary), str(args.cases), mode], text=True, cwd=scratch, env=env)
            rows = [json.loads(line) for line in out.splitlines()]
            if [row['entry'] for row in rows] != list(pins):
                raise RuntimeError('Missing area damage entry in ' + mode)
            for row in rows:
                expected = len(pins[row['entry']]['continuations'])
                if mode != 'census' and row['resume_sites'] != expected:
                    raise RuntimeError('Untested area damage continuation ' + str(row))
            results[mode] = rows
            print(mode, sum(r['compared'] for r in rows), 'comparisons,',
                  sum(r['faults'] for r in rows), 'faults,', sum(r['resume_sites'] for r in rows),
                  'continuations,', sum(r['sites'] for r in rows), 'original instruction sites')
        original = physical(args, scratch, env) if args.xbe else None
    if hashes() != before:
        raise RuntimeError('Area damage inputs changed during verification')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(
            passed=True, cases=args.cases, source_sha256=before, body_pins=pins,
            specialized=args.specialize or args.syntax, syntax=args.syntax, rejected_mutations=rejects,
            compiler=subprocess.check_output([args.compiler, '--version'], text=True).splitlines()[0],
            physical=original, command=[s.replace(path, '@SCRATCH@') for s in command], results=results), indent=2) + '\n')


if __name__ == '__main__':
    main()
