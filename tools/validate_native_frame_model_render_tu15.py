#!/usr/bin/env python3
"""Differential and original TU1.5 model light probes. Run via tools/run_test.py."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import native_frame_model_render as binding
from specialize_native_operands import INSTRUCTION
from native_frame_effect_runtime import literal_operands


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'src/rendering/models/source_model_render_tu15_generated.cpp'
RESOURCE = ROOT / 'src/rendering/shadows/source_shadow_frame_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_frame_model_render_tests.cpp'
PROVIDER = ROOT / 'tools/native_object_lookup_production.py'
INPUTS = (SOURCE, RESOURCE, TEST, PROVIDER, Path(__file__), Path(binding.__file__), ROOT / 'src' / binding.HEADER,
          ROOT / 'tools/native_model_color_production.py', ROOT / 'tools/native_selected_operand_binding.py',
          ROOT / 'src/physics/runtime/native_tu15_frame_callbacks.hpp',
          ROOT / 'src/rendering/models/native_tu15_model_color_observed.hpp',
          ROOT / 'tools/native_frame_move_contacts.py',
          ROOT / 'src/physics/runtime/native_tu15_move_unit.hpp',
          ROOT / 'src/physics/runtime/native_tu15_object_tick.hpp',
          ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
          ROOT / 'tests/native_tu15_movement_differential.hpp')


def hashes():
    return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in INPUTS}


def fixtures(scratch, args):
    raw = SOURCE.read_text()
    output = scratch / SOURCE.name
    mode = [] if args.raw else ['--specialize']
    subprocess.run([sys.executable, '-B', str(PROVIDER), '--source', str(SOURCE), '--output', str(output), *mode],
                   cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
    installed = output.read_text()
    receipt = json.loads(output.with_suffix('.operands.json').read_text())
    if set(binding.OWNERS) != receipt.get('native_model_lighting_entries', {}).keys():
        raise ValueError('Incomplete model lighting owner registration')
    if args.syntax:
        subprocess.run([args.compiler, '-std=c++20', '-Isrc', '-Iinclude', '-Wno-ignored-attributes',
                        '-fsyntax-only', str(output)], check=True, cwd=ROOT)

    # Only the resident and invalid resource branches are reached. The
    # direct production RGB wrapper stays identical on both sides.
    frame = RESOURCE.read_text()
    resource = binding.body(frame, '130980')
    if binding.digest(resource) != '1ed99a8a95da51a0fb3ecb85350d7c4f0aaacbd0ae1720d028db4f8f4a7b6f6a':
        raise ValueError('Changed 130980 reference')
    binding.require_selected_identity(frame, resource,
                                      ('dd420e389ace10e043973198d59268c875bebb8a0e7ed2d2f2d04ea2f4f46981',))
    resource = resource[:resource.index('{\n') + 2] + resource[resource.index('if(s.services.instruction)'):]
    child = binding.function(installed, 'run_1346c0')
    resource = INSTRUCTION.sub(r's.instruction_literal(\1);', literal_operands(resource))
    code = [binding.function(raw, 'selected'), resource,
            child.replace('run_1346c0', 'unpack_color', 1)]
    cases, pins, rejects = [], {}, 0
    probe = installed.replace(f'#include "{binding.HEADER}"\n', '', 1)
    for entry in binding.OWNERS:
        original = binding.body(raw, entry)
        current = binding.body(installed, entry)
        hook = binding.hook(entry, original)
        if current.count(hook) != 1:
            raise ValueError('Changed model lighting bridge ' + entry)
        clean = current.replace(hook, '', 1)
        returns = binding.calls(original)[3]
        for pc in returns:
            if f'\nL{pc}: ' not in original:
                clean = clean.replace(f'\nL{pc}: ', '\n', 1)
        probe = probe.replace(current, clean, 1)

        pcs = sorted(set(re.findall(r's\.services\.instruction\((0x[a-f0-9]+u)\);', original)))
        pins[entry] = dict(source=binding.digest(original), installed=binding.digest(current),
                           instruction_count=len(pcs), returns=returns)
        reference = original.replace('static void run_', 'void original_', 1)
        candidate = current.replace(hook, '', 1).replace('static void run_', 'bool candidate_', 1)
        candidate = candidate.replace('return;', 'return true;')
        hook = hook.replace('case 0u:return;', 'case 0u:return true;')
        hook = hook.replace('case 0xffffffffu:break;', 'case 0xffffffffu:return false;')
        code += [reference, candidate.replace('{\n', '{\n' + hook, 1)]
        code.append(f'constexpr Word sites_{entry}[]{{{",".join(pcs)}}};')
        cases.append(f'{{0x{entry}u,original_{entry},candidate_{entry},sites_{entry}}},')

    if binding.install(raw, probe)[0] != installed:
        raise ValueError('Non-reproducible model lighting binding')
    for name in ('run_d5ae0', 'run_d5b70', 'selected', *binding.ROUTES):
        piece = binding.function(probe, name)
        for left, right in ((raw, probe.replace(piece, piece.replace('{', '{ ', 1), 1)),
                            (raw.replace(name + '(', name + '_changed(', 1), probe),
                            (raw, installed)):
            try:
                binding.install(left, right)
            except ValueError:
                rejects += 1
            else:
                raise ValueError('Unexpected model lighting route ' + name)
    (scratch / 'model_lighting.inc').write_text('\n'.join(code))
    (scratch / 'model_lighting_owners.inc').write_text('\n'.join(cases))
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
    controls = ((0x46a0c4, 8),)
    for address, size in controls:
        for row in rows:
            block = next(b for b in row['banks'] if b['address'] <= address < b['address'] + len(b['before']) // 2)
            offset = address - block['address']
            if image.read(address, size) != bytes.fromhex(block['before'])[offset:offset + size]:
                raise RuntimeError(f'Changed TU1.5 model constant {address:x}')
    entries = tuple(int(entry, 16) for entry in pins)
    # SHL ECX,2 leaves AF undefined. The caller tests EAX immediately
    # and consumes only the new ZF before a SUB defines all flags. Replay
    # that actual caller sequence with both values of incoming AF.
    caller = 0xd4538
    if (image.read(caller, 31).hex() != '85c074258b4d348b5530518b4c2424528b5528518d5c24408bc8e819160000' or
            image.read(0xd5b70, 3).hex() != '83ec2c'):
        raise RuntimeError('Changed TU1.5 color stream caller')
    example = next(idx for idx, out in enumerate(results)
                   if out['writes'] and out['writes'][-1]['instruction'] == 0xd5b48)
    out = results[example]
    gp = out['gp'].copy()
    gp[5] = 0x61000100  # Mapped caller arguments, independent of AF.
    checks = [dict(id=len(rows) + n, name=f'color_caller_af_{n}', entry=caller, stop_pc=0xd5b73,
                   stop_before_entries=[], strict_writes=True, return_pc=0, matrix=0, source=0, gp=gp,
                   eflags=(out['eflags'] & ~0x10) | (n << 4), xmm=out['xmm'], live_x87=rows[example]['live_x87'],
                   before_fp=out['fp'], banks=[dict(address=b['address'], before=b['after']) for b in out['after']])
              for n in (0, 1)]
    proof, details = physical_original(image, rows + checks, scratch, entries=(*entries, 0x130980, 0x1346c0, caller),
                                       regions=((0x46a000, 4096), (0x4f2000, 4096), (0x61000000, 0x2000)))
    low, high = proof['cases'][len(rows):]
    if (not low['completed'] or low['stopped_at'] != 0xd5b73 or
            {k: v for k, v in low.items() if k != 'id'} != {k: v for k, v in high.items() if k != 'id'}):
        raise RuntimeError('Original SHL AF affected the color stream caller')
    differences = []
    sites, stores = set(), 0
    digest = hashlib.sha256()
    for row, actual, expected in zip(rows, results, proof['cases'][:len(rows)], strict=True):
        if (not expected['completed'] or expected['stopped_at'] != row['stop_pc'] or
                expected['id'] != row['id'] or not expected['live_x87_unchanged']):
            raise RuntimeError('Original missed expected return at ' + row['name'])
        hardware = dict(gp=expected['boundary_gp'], eflags=expected['boundary_eflags'],
                        xmm=expected['boundary_xmm'], fp=expected['after_fp'], writes=expected['writes'],
                        after=expected['banks'])
        for key, value in hardware.items():
            if actual[key] != value:
                if (key == 'eflags' and actual[key] ^ value == 0x10 and not actual[key] & 0x10 and
                        0xd5b41 in expected['executed_sites'] and expected['writes'][-1]['instruction'] == 0xd5b48):
                    differences.append(dict(id=row['id'], native=actual[key], hardware=value))
                    continue
                detail = str((actual[key], value)) if key not in ('after', 'writes') else ''
                if key == 'writes':
                    detail = next((str((a, b)) for a, b in zip(actual[key], value) if a != b),
                                  str((len(actual[key]), len(value))))
                raise RuntimeError(f"Original mismatch at {row['name']} in {key} {detail}")
        digest.update(json.dumps(hardware, sort_keys=True).encode())
        sites.update(expected['executed_sites'])
        stores += len(expected['writes'])
    count = sum(0xd5ae0 <= pc <= 0xd5d2d for pc in sites)
    if not {0x130980, 0x1309a8, 0x130bc8, 0x1346c0, 0x134724}.issubset(sites):
        raise RuntimeError('Missing original resource or color child')
    if count != sum(v['instruction_count'] for v in pins.values()):
        raise RuntimeError('Original model instruction coverage incomplete')
    print('i386', len(rows), 'cases,', count, 'owner PCs,', stores, 'ordered writes,',
          len(differences), 'undefined SHL AF differences')
    return dict(**details, xbe_sha256=PIN, ordered_writes=stores, model_sites=count, child_sites=len(sites) - count,
                owner_returns=len(rows), undefined_shift_af=dict(
                    count=len(differences), differences=differences, shift='d5b41',
                    result='Both incoming AF values yield identical states from d4538 through d5b70.'),
                comparison_sha256=digest.hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=1000)
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--raw', action='store_true')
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
        binary = scratch / 'model-lighting'
        flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math']
        if args.xbe:
            flags.append('-DHALO2_MODEL_LIGHT_ORIGINAL')
        if args.sanitize:
            flags += ['-O1', '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        command = [args.compiler, *flags, '-Iinclude', '-Isrc', '-I' + path, str(TEST.relative_to(ROOT)),
                   '-o', str(binary)]
        subprocess.run(command, cwd=ROOT, check=True)
        env = {k: v for k, v in os.environ.items() if not k.startswith(('HALO2_REFERENCE_', 'HALO2_CENSUS_'))}
        mode = 'callbacks' if args.raw else 'normal'
        out = subprocess.check_output([str(binary), str(args.cases), mode], text=True, cwd=scratch, env=env)
        rows = [json.loads(line) for line in out.splitlines()]
        if [row['entry'] for row in rows] != list(pins):
            raise RuntimeError('Missing model lighting entry')
        print(sum(r['compared'] for r in rows), 'comparisons,', sum(r['faults'] for r in rows),
              'faults,', sum(r['sites'] for r in rows), 'original instruction sites')
        original = physical(args.xbe, scratch, binary, env, pins) if args.xbe else None
    if hashes() != before:
        raise RuntimeError('Model inputs changed during verification')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(
            passed=True, cases=args.cases, source_sha256=before, body_pins=pins, original=original,
            specialized=not args.raw, syntax=args.syntax, rejected_mutations=rejects,
            compiler=subprocess.check_output([args.compiler, '--version'], text=True).splitlines()[0],
            command=[s.replace(path, '@SCRATCH@') for s in command], results=rows), indent=2) + '\n')


if __name__ == '__main__':
    main()
