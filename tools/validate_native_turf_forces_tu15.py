#!/usr/bin/env python3
"""Compare native TU1.5 lift and constraint owners. Run via tools/run_test.py."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import native_frame_turf_forces as binding
import native_frame_phantom as phantom
import native_vehicle_contact_updates_tu15 as vehicle

ROOT = Path(__file__).resolve().parents[1]
LIFT = ROOT / 'src/physics/physics_phantom_force_tu15_generated.cpp'
CONSTRAINTS = ROOT / 'src/physics/vehicles/physics_vehicle_constraint_cleanup_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_turf_forces_tests.cpp'
INPUTS = (LIFT, CONSTRAINTS, TEST, Path(__file__), Path(binding.__file__),
          ROOT / 'src' / binding.HEADER,
          ROOT / 'src/physics/runtime/native_tu15_frame_callbacks.hpp',
          ROOT / 'src/physics/runtime/native_tu15_frame_world_queries_boundary.hpp',
          ROOT / 'src/physics/runtime/native_tu15_frame_lift.hpp',
          ROOT / 'src/physics/runtime/native_tu15_move_unit.hpp',
          ROOT / 'src/physics/vehicles/physics_vehicle_motion_math_internal.hpp',
          ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
          ROOT / 'tests/native_tu15_movement_differential.hpp')


def hashes():
    return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in INPUTS}


def fixtures(scratch, args):
    code, cases, pins, rejects = [], [], {}, 0
    children = set()
    for source in (LIFT, CONSTRAINTS):
        raw = source.read_text()
        if source == LIFT:
            prepared = vehicle.install(source.name, raw)
            start = raw.index('std::uint32_t integer_spill_observed(MathState &s) {')
            code.append(raw[start:raw.index('\n}', start) + 2])
        else:
            prepared = phantom.install(raw)[0]
        output, owners = binding.install(raw, prepared)
        destination = scratch / source.name
        if args.prepared:
            provider = vehicle if source == LIFT else phantom
            subprocess.run([sys.executable, '-B', provider.__file__, '--source', str(source),
                            '--output', str(destination)], cwd=ROOT, check=True)
            receipt = json.loads(destination.with_suffix('.operands.json').read_text())
            if destination.read_text() != output or not owners.keys() <= receipt.get('native_frame_owners', {}).keys():
                raise ValueError('Incomplete TU1.5 force integration ' + source.name)
        else:
            destination.write_text(output)
        if args.syntax:
            subprocess.run([args.compiler, '-std=c++20', '-Isrc', '-Iinclude', '-Wno-ignored-attributes',
                            '-fsyntax-only', str(destination)], check=True, cwd=ROOT)
        for entry, method in owners.items():
            original = binding.body(raw, entry)
            installed = binding.body(output, entry)
            prefix = binding.prefix(original, entry, method)
            if installed.count(prefix) != 1:
                raise ValueError('Missing native force route ' + entry)
            for left, right in (
                    (raw.replace(original, original.replace('{\n', '{\n ', 1), 1), prepared),
                    (raw.replace(f'case 0x{entry}u:run_', 'case 0x1u:run_', 1), prepared),
                    (raw, prepared.replace(original.splitlines()[1], '', 1)),
                    (raw, output)):
                try:
                    binding.install(left, right)
                except ValueError:
                    rejects += 1
                else:
                    raise ValueError('Altered force body or route admitted ' + entry)
            children.update(re.findall(r'run_(\w+)\(s\);', original))
            pcs = [pc for _, pc, _ in binding.SITE.findall(original)]
            pins[entry] = dict(source=binding.digest(original), installed=binding.digest(installed),
                               instruction_count=len(pcs), continuations=[
                                   after for _, after, _ in binding.children(original)])
            # Isolate the active lift binding after the existing sealed idle path.
            tail = installed.split(prefix, 1)[1].replace('return;', 'return true;')
            prefix = prefix.replace('case 0u: return;', 'case 0u: return true;')
            prefix = prefix.replace('case 0xffffffffu: break;', 'case 0xffffffffu: return false;')
            code.append(original.replace('void run_', 'void original_', 1))
            code.append(f'bool candidate_{entry}(MathState &s) {{\n' + prefix + tail)
            rows = ','.join(f'{{0x{pc}u,0x{pc}u}}' for pc in pcs)
            code.append(f'constexpr Binding sites_{entry}[]{{{rows}}};')
            cases.append(f'{{0x{entry}u,original_{entry},candidate_{entry},sites_{entry}}},')
    shims = [f'void run_{target}(MathState& s) {{ direct(s,0x{target}u); }}' for target in sorted(children)]
    (scratch / 'turf_owners.inc').write_text('\n'.join(shims + code))
    (scratch / 'turf_cases.inc').write_text('\n'.join(cases))
    return pins, rejects


def physical(xbe, scratch, binary, env, pins):
    from validate_native_tu15_prt_helpers import PIN, physical_original
    from oracle_smg_firing_1_1 import Xbe

    if hashlib.sha256(xbe.read_bytes()).hexdigest() != PIN:
        raise ValueError('Expected English TU1.5 image')
    image = Xbe(xbe)
    data = subprocess.check_output([str(binary), '40', 'physical'], cwd=scratch, env=env, text=True)
    rows = [json.loads(line) for line in data.splitlines()]
    results = [row.pop('candidate') for row in rows]
    # Every child call is a stop, even if the child is also being qualified
    # separately. Continuations are new entrance cases, with the argument
    # frame and complete child-return state declared before replay.
    entries = tuple(int(entry, 16) for entry in pins)
    boundaries = set(entries) | {int(v, 16) for row in pins.values() for v in row['continuations']}
    if {row['entry'] for row in rows} != boundaries:
        raise RuntimeError('Missing original force owner or continuation')
    regions = tuple((b['address'] & ~4095, 8192 if b['address'] == 0x61000000 else 4096)
                    for b in rows[0]['banks'])
    # SHL AF is architecturally undefined. The TU1.5 frame model clears
    # it. Test both values at the real island and sized-release entries. The
    # first flag consumer in both is a branch on a fresh TEST result.
    import struct
    exposed = {0x315c90: (0x1da947, 0x1da956, 0x315c95, '8b414485c0'),
               0x149e00: (0x1db6c6, 0x1db6cd, 0x149e07, '568b74240885f6')}
    checks = []
    for target, (shift, site, stop, signature) in exposed.items():
        if image.read(target, stop - target).hex() != signature:
            raise RuntimeError('Changed TU1.5 child flag prefix')
        example = next(r for r, outcome in zip(rows, results) if r['stop_pc'] == target and
                       outcome['writes'][-1]['instruction'] == site)
        state = results[example['id']]
        stack = state['gp'][4]
        block = next(b for b in state['banks'] if b['address'] <= stack < b['address'] + len(b['after']) // 2)
        ret, arg1, arg2 = struct.unpack_from('<III', bytes.fromhex(block['after']), stack - block['address'])
        for af in (0, 0x10):
            checks.append(dict(id=len(rows) + len(checks), name=f'flag_prefix_{target:x}_{af}',
                               entry=target, stop_pc=stop, stop_before_entries=[], return_pc=ret,
                               matrix=arg1, source=arg2, strict_writes=True, gp=state['gp'],
                               eflags=(state['eflags'] & ~0x10) | af, xmm=state['xmm'],
                               live_x87=state['live_x87'], before_fp=state['before_fp'],
                               banks=[dict(address=b['address'], before=b['after']) for b in state['banks']]))
    proof, details = physical_original(image, rows + checks, scratch, entries=(*entries, *exposed),
                                       regions=regions, capture_boundary_x87=True)
    tested = proof['cases'][len(rows):]
    for a, b in zip(tested[::2], tested[1::2], strict=True):
        if not a['completed'] or not b['completed'] or a['stopped_at'] != checks[a['id'] - len(rows)]['stop_pc']:
            raise RuntimeError('Original shift flag check missed its stop')
        if {k: v for k, v in a.items() if k != 'id'} != {k: v for k, v in b.items() if k != 'id'}:
            raise RuntimeError('Original SHL AF affected the child')
    differences = []
    sites, stores, full, returns = set(), 0, 0, 0
    digest = hashlib.sha256()
    for row, actual, expected in zip(rows, results, proof['cases'][:len(rows)], strict=True):
        if (not expected['completed'] or expected['stopped_at'] != row['stop_pc'] or
                expected['id'] != row['id']):
            raise RuntimeError('Original missed expected boundary at ' + row['name'])
        hardware = dict(gp=expected['boundary_gp'], eflags=expected['boundary_eflags'],
                        xmm=expected['boundary_xmm'], before_fp=expected['after_fp'],
                        live_x87=expected['boundary_x87'], writes=expected['writes'], banks=expected['banks'])
        for key, value in hardware.items():
            if actual[key] != value:
                if key == 'eflags' and row['stop_pc'] in exposed and actual[key] ^ value == 0x10 and not actual[key] & 0x10:
                    shift, site, stop, _ = exposed[row['stop_pc']]
                    if shift in expected['executed_sites'] and expected['writes'][-1]['instruction'] == site:
                        differences.append(dict(id=row['id'], shift=f'{shift:x}', child=f"{row['stop_pc']:x}",
                                                native=actual[key], hardware=value))
                        continue
                detail = str((actual[key], value)) if key not in ('banks', 'writes') else ''
                if key == 'writes':
                    detail = next((str((a, b)) for a, b in zip(actual[key], value) if a != b),
                                  str((len(actual[key]), len(value))))
                raise RuntimeError(f"Original mismatch at {row['name']} from {row['entry']:x} "
                                   f"to {row['stop_pc']:x} in {key} {detail}")
        digest.update(json.dumps(hardware, sort_keys=True).encode())
        sites.update(expected['executed_sites'])
        stores += len(expected['writes'])
        returns += row['stop_pc'] == 0x63000000
        full += row['entry'] in entries and row['stop_pc'] == 0x63000000
    if len(sites) != sum(v['instruction_count'] for v in pins.values()):
        raise RuntimeError('Original force instruction coverage incomplete')
    print('i386', len(rows), 'owner segments,', len(sites), 'owner PCs,', stores, 'ordered writes,',
          len(differences), 'undefined SHL AF differences')
    return dict(**details, xbe_sha256=PIN, ordered_writes=stores, sites=len(sites), returns=returns,
                complete_without_children=full, child_boundaries=len(rows) - returns,
                coverage='Owner instructions only. Stop at real child entry, restart at each declared return state.',
                undefined_shift_af=dict(count=len(differences), differences=differences,
                    child_prefix_checks=len(tested), tested_through=['315c93', '149e05'],
                    result='Both real child prefixes produce identical states for either incoming AF.'),
                comparison_sha256=digest.hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=500)
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--prepared', action='store_true')
    parser.add_argument('--syntax', action='store_true')
    parser.add_argument('--compiler', default=os.environ.get('CXX', 'c++'))
    parser.add_argument('--xbe', type=Path, help='Check original TU1.5 owner segments on physical i386')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    if args.cases < 40 or not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Run via tools/run_test.py with at least 40 cases')
    before = hashes()
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as path:
        scratch = Path(path)
        pins, rejects = fixtures(scratch, args)
        binary = scratch / 'forces'
        flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math']
        if args.xbe:
            flags.append('-DHALO2_FORCE_ORIGINAL')
        if args.sanitize:
            flags += ['-O1', '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        command = [args.compiler, *flags, '-Iinclude', '-Isrc', '-I' + path, str(TEST.relative_to(ROOT)),
                   '-o', str(binary)]
        subprocess.run(command, cwd=ROOT, check=True)
        env = {k: v for k, v in os.environ.items() if not k.startswith(('HALO2_REFERENCE_', 'HALO2_CENSUS_'))}
        results = {}
        for mode in ('normal', 'remapped'):
            out = subprocess.check_output([str(binary), str(args.cases), mode], text=True, cwd=scratch, env=env)
            rows = [json.loads(line) for line in out.splitlines()]
            if [row['entry'] for row in rows] != list(pins):
                raise RuntimeError('Missing force entry in ' + mode)
            for row in rows:
                expected = len(pins[row['entry']]['continuations'])
                if row['resume_sites'] != expected:
                    raise RuntimeError('Untested force continuation ' + str(row))
            results[mode] = rows
            print(mode, sum(r['compared'] for r in rows), 'comparisons,',
                  sum(r['faults'] for r in rows), 'faults,', sum(r['resume_sites'] for r in rows),
                  'continuations,', sum(r['sites'] for r in rows), 'original instruction sites')
        original = physical(args.xbe, scratch, binary, env, pins) if args.xbe else None
    if hashes() != before:
        raise RuntimeError('Force inputs changed during verification')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(
            passed=True, cases=args.cases, source_sha256=before, body_pins=pins, original=original,
            prepared=args.prepared, syntax=args.syntax, rejected_mutations=rejects,
            compiler=subprocess.check_output([args.compiler, '--version'], text=True).splitlines()[0],
            command=[s.replace(path, '@SCRATCH@') for s in command], results=results), indent=2) + '\n')


if __name__ == '__main__':
    main()
