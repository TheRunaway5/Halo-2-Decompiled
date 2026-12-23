#!/usr/bin/env python3
"""Differential and original TU1.5 shadow clipping. Run via tools/run_test.py."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import native_frame_shadow_culling as binding
from native_frame_effect_runtime import literal_operands
import specialize_native_operands as specialize

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'src/rendering/shadows/source_shadow_frame_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_shadow_culling_tests.cpp'
INPUTS = (SOURCE, TEST, Path(__file__), Path(binding.__file__), ROOT / 'src' / binding.HEADER,
          ROOT / 'tools/native_shadow_frame_table.py', ROOT / 'tools/native_selected_operand_binding.py',
          ROOT / 'src/rendering/renderer/native_tu15_render_table_access.hpp',
          ROOT / 'src/physics/runtime/native_tu15_move_unit.hpp',
          ROOT / 'src/physics/runtime/native_tu15_object_tick.hpp',
          ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
          ROOT / 'tests/native_tu15_movement_differential.hpp')


def hashes():
    return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in INPUTS}


def fixtures(scratch, args):
    raw = SOURCE.read_text()
    if args.prepared or args.syntax:
        output = scratch / SOURCE.name
        subprocess.run([sys.executable, '-B', str(Path(specialize.__file__)), '--source', str(SOURCE),
                        '--output', str(output)], cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
        installed = output.read_text()
        receipt = json.loads(output.with_suffix('.operands.json').read_text())
        if not set(binding.OWNERS) <= receipt.get('native_frame_owners', {}).keys():
            raise ValueError('Incomplete shadow culling owner registration')
        if args.syntax:
            subprocess.run([args.compiler, '-std=c++20', '-Isrc', '-Iinclude', '-Wno-ignored-attributes',
                            '-fsyntax-only', str(output)], check=True, cwd=ROOT)
    else:
        raw_bodies = [binding.function(raw, 'run_' + e) for e in binding.OWNERS]
        prepared = '\n'.join(literal_operands(specialize.INSTRUCTION.sub(r's.instruction_literal(\1);', body))
                             for body in raw_bodies)
        prepared += '\n' + binding.function(raw, 'source_run_shadow_frame_tu15')
        installed = binding.install(raw, prepared)[0]

    cases, pins, rejects = [], {}, 0
    code = [binding.function(raw, 'selected')]
    for entry in binding.OWNERS:
        original = binding.function(raw, 'run_' + entry)
        current = binding.function(installed, 'run_' + entry)
        hook = f'    if ({binding.call(entry)}) return;\n'
        if current.count(hook) != 1 or binding.digest(current.replace(hook, '')) != binding.OWNERS[entry][1]:
            raise ValueError('Changed shadow culling route ' + entry)
        probe = installed.replace(f'#include "{binding.HEADER}"\n', '', 1)
        for e in binding.OWNERS:
            probe = probe.replace(f'    if ({binding.call(e)}) return;\n', '', 1)
        for left, right in ((raw.replace(original, original.replace('{\n', '{\n ', 1)), probe),
                            (raw, probe.replace(current.splitlines()[2], '', 1)), (raw, installed)):
            try:
                binding.install(left, right)
            except ValueError:
                rejects += 1
            else:
                raise ValueError('Altered shadow route admitted ' + entry)
        pcs = sorted(set(re.findall(r's\.services\.instruction\((0x[a-f0-9]+u)\);', original)))
        pins[entry] = dict(source=binding.digest(original), installed=binding.digest(current),
                           instruction_count=len(pcs))
        code.append(original.replace('static void run_', 'void original_', 1))
        code.append(f'bool candidate_{entry}(WorldState& s) {{ return {binding.call(entry)}; }}')
        code.append(f'constexpr Word sites_{entry}[]{{{",".join(pcs)}}};')
        cases.append(f'{{0x{entry}u,original_{entry},candidate_{entry},sites_{entry}}},')
    (scratch / 'shadow_culling.inc').write_text('\n'.join(code))
    (scratch / 'shadow_owners.inc').write_text('\n'.join(cases))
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
    controls = ((0x46a0d0, 4), (0x46a0dc, 4), (0x46a30c, 4), (0x46a340, 4), (0x46a5a0, 4), (0x474d40, 4))
    for address, size in controls:
        for row in rows:
            block = next(b for b in row['banks'] if b['address'] <= address < b['address'] + len(b['before']) // 2)
            offset = address - block['address']
            if image.read(address, size) != bytes.fromhex(block['before'])[offset:offset + size]:
                raise RuntimeError(f'Changed TU1.5 shadow constant {address:x}')
    entries = tuple(int(entry, 16) for entry in pins)
    proof, details = physical_original(image, rows, scratch, entries=entries,
                                       regions=((0x46a000, 4096), (0x474000, 4096),
                                                (0x556000, 4096), (0x61000000, 0x2000)))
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
    count = len(sites)
    if count != sum(v['instruction_count'] for v in pins.values()):
        raise RuntimeError('Original shadow instruction coverage incomplete')
    print('i386', len(rows), 'cases,', count, 'owner PCs,', stores, 'ordered writes')
    return dict(**details, xbe_sha256=PIN, ordered_writes=stores, shadow_sites=count,
                comparison_sha256=digest.hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=1000)
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--prepared', action='store_true')
    parser.add_argument('--syntax', action='store_true')
    parser.add_argument('--compiler', default=os.environ.get('CXX', 'c++'))
    parser.add_argument('--xbe', type=Path, help='Check original TU1.5 owners on physical i386')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    if args.cases < 40 or not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Run via tools/run_test.py with at least 40 cases')
    before = hashes()
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as path:
        scratch = Path(path)
        pins, rejects = fixtures(scratch, args)
        binary = scratch / 'culling'
        flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math']
        if args.xbe:
            flags.append('-DHALO2_CULLING_ORIGINAL')
        if args.sanitize:
            flags += ['-O1', '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        command = [args.compiler, *flags, '-Iinclude', '-Isrc', '-I' + path, str(TEST.relative_to(ROOT)),
                   '-o', str(binary)]
        subprocess.run(command, cwd=ROOT, check=True)
        env = {k: v for k, v in os.environ.items() if not k.startswith(('HALO2_REFERENCE_', 'HALO2_CENSUS_'))}
        out = subprocess.check_output([str(binary), str(args.cases), 'normal'], text=True, cwd=scratch, env=env)
        rows = [json.loads(line) for line in out.splitlines()]
        if [row['entry'] for row in rows] != list(pins):
            raise RuntimeError('Missing shadow culling entry')
        print(sum(r['compared'] for r in rows), 'comparisons,', sum(r['faults'] for r in rows),
              'faults,', sum(r['sites'] for r in rows), 'original instruction sites')
        original = physical(args.xbe, scratch, binary, env, pins) if args.xbe else None
    if hashes() != before:
        raise RuntimeError('Shadow inputs changed during verification')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(
            passed=True, cases=args.cases, source_sha256=before, body_pins=pins, original=original,
            prepared=args.prepared or args.syntax, syntax=args.syntax, rejected_mutations=rejects,
            compiler=subprocess.check_output([args.compiler, '--version'], text=True).splitlines()[0],
            command=[s.replace(path, '@SCRATCH@') for s in command], results=rows), indent=2) + '\n')


if __name__ == '__main__':
    main()
