#!/usr/bin/env python3
"""Compare the 17BA85 transfer with TU1.5's full PUSH, CALL, 145560 and RET 4 interval."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess

import native_frame_misc_replacements as binding
import oracle_native_campaign_screen_lifecycle_tu15 as original
from oracle_smg_firing_1_1 import Xbe
from validate_native_effect_transform_product_tu15 import corpus, PIN, physical_original, REGIONS


ROOT = Path(__file__).resolve().parents[1]
TEST = 'tests/native_tu15_frame_effect_basis_tests.cpp'
UNITS = (TEST, 'src/runtime/source_runtime_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
         'src/assets/cache_file_snapshot.cpp')
OWNERS = {'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp': '::bridge<true>(',
          'src/gameplay/units/source_combat_action_tu15_generated.cpp': '::bridge<false,true>(',
          'src/physics/physics_live_support_tu15_generated.cpp': '::bridge(',
          'src/rendering/effects/source_effect_particle_frame_tu15_generated.cpp': '::bridge('}
FILES = (*UNITS, *OWNERS, 'tools/native_frame_misc_replacements.py', 'tools/validate_native_frame_effect_basis_tu15.py',
         'tools/validate_native_effect_transform_product_tu15.py', 'tools/validate_native_tu15_prt_helpers.py',
         'src/rendering/effects/native_tu15_effect_particle_frame_resolve_event_location_basis.hpp',
         'src/gameplay/weapons/native_tu15_effect_transform_product.hpp',
         *(f'src/physics/runtime/native_tu15_{name}.hpp' for name in (
             'frame_effect_transfer', 'frame_effect_transfer_kernel', 'frame_effect_basis_kernel',
             'frame_marker_product', 'matrix_leaves', 'required_owner_policy', 'object_tick')))
CONTROLS = ('REFERENCE_FRAME_EFFECT_BASIS', 'REFERENCE_FRAME_EFFECT_BASIS_FIELDS',
            'REFERENCE_FRAME_EFFECT_TRANSFER', 'REFERENCE_MATRIX_INPUTS', 'REFERENCE_FRAME_GATHER',
            'REFERENCE_EFFECT_TRANSFORM_PRODUCT', 'REFERENCE_TRANSFORM_PRODUCT', 'VERIFY_TRANSFORM_PRODUCT',
            'REFERENCE_MATRIX_LEAVES', 'VERIFY_MATRIX_LEAVES', 'REFERENCE_NATIVE_FRAME_TICK')


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def bindings():
    evidence = {}
    for path, signature in OWNERS.items():
        text = (ROOT / path).read_text()
        found = binding.body(text, '17ba50')
        if not binding.admitted(text, '17ba50'):
            raise ValueError('Unrecognized 17BA50 parent ' + path)
        prefix = binding.prefix('17ba50', found)
        if signature not in prefix:
            raise ValueError('Wrong basis grant for ' + path)
        if '<' in signature:
            dispatch = re.search(r'^static void dispatch\(WorldState &s,.*', text, re.M)[0]
            if '0x145560u' in dispatch or not dispatch.endswith('s.required(site,target,tail);}'):
                raise ValueError('Expected external product ' + path)
            installed = binding.install(text, text, ['17ba50'])[0]
            if prefix not in binding.body(installed, '17ba50')[0]:
                raise ValueError('Uninstalled basis adapter ' + path)
            edited = text.replace(found[0], found[0].replace('0x17ba85u', '0x17ba86u'), 1)
            if binding.admitted(edited, '17ba50'):
                raise ValueError('Accepted altered product site')
        evidence[path] = dict(bridge=signature, body_sha256=hashlib.sha256(found[0].encode()).hexdigest())
    return evidence


def fixtures():
    rows = corpus()
    for i, row in enumerate(rows):
        g = row['gp']
        regions = {b['address']: bytearray.fromhex(b['before']) for b in row['banks']}
        def matrix(address):
            for base, data in regions.items():
                if base <= address <= base + len(data) - 52:
                    return memoryview(data)[address - base:address - base + 52]
            raise ValueError('Matrix escaped fixture')
        a, b = bytes(matrix(g[1])), bytes(matrix(g[2]))
        sp = g[4]
        left, right, out = sp + 12, 0x61000400 + i % 4, 0x61000800 + i % 4
        mode = (i // 4) % 12
        if mode == 1:
            right = left
        if mode == 2:
            out = left
        if mode == 3:
            out = right + 4
        if mode == 4:
            right = sp - 8
        if mode == 5:
            out = sp - 4
        if mode == 6:
            out = 0x61000fe1
        if mode == 7:
            right = 0x81000ff0
        if mode == 8:
            right = left - 4
        if mode == 9:
            sp = 0x62001002
            left = sp + 12
        if mode == 10:
            out = 0x81000603
        if mode == 11:
            right = 0x61000400
            out = right + 28
        matrix(left)[:] = a
        matrix(right)[:] = b
        for bank in row['banks']:
            bank['before'] = regions[bank['address']].hex()
        g[3], g[4], g[7] = right - 8, sp, out
        # This interval starts in the parent's local frame. Preserve all
        # three words the physical observer normally seeds at entry ESP.
        row['return_pc'], row['matrix'], row['source'] = struct.unpack_from('<III', matrix(sp))
        row.update(entry=0x17ba7d, stop_before_entries=[0x17ba8a], live_x87=[],
                   direct=mode not in (2, 3, 4, 5, 11), eflags=row['eflags'] & ~0x400)
    return rows


def physical(image, rows, scratch):
    initial = original.metadata
    if image.read(0x17ba7d, 13).hex() != '578d53088d4c2410e8d69afcff':
        raise ValueError('Changed original call interval')
    def metadata(image):
        data = initial(image)
        for site in data['sites']:
            # The same four MOVHPS stores as in the standalone 145560 proof.
            if site['instruction'] in (0x1455d2, 0x145605, 0x145638, 0x145666):
                if image.read(site['instruction'], 2) != b'\x0f\x17' or len(site['operands']) != 1:
                    raise ValueError('Unexpected MOVHPS')
                site['operands'][0].update(read=False, write=True, bytes=8)
        return data
    try:
        original.metadata = metadata
        observed, proof = physical_original(image, rows, scratch, entries=(0x17ba50, 0x145560), regions=REGIONS,
            preserve_x87_prefix=True, capture_boundary_x87=True, trace_extended=True,
            trace_calls=[dict(entry=0x145560, arguments=0, gp=True, xmm=True, x87_delta=0)])
    finally:
        original.metadata = initial
    for row, end in zip(rows, observed['cases'], strict=True):
        if (not end['completed'] or end['stopped_at'] != 0x17ba8a or end['id'] != row['id'] or
            len(end['executed_sites']) != 73 or len(end['reads']) != 24 or len(end['writes']) != 11 or
            len(end['calls']) != 1 or not end['live_x87_unchanged']):
            raise ValueError('Incomplete physical interval ' + str(row['id']))
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'])
        for bank, final in zip(row['banks'], end['banks'], strict=True):
            bank['after'] = final['after']
    proof.update(stores=11 * len(rows), reads=24 * len(rows),
                 callee_sha256=hashlib.sha256(image.read(0x145560, 273)).hexdigest())
    return proof


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--compiler', default='clang++')
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--pilot', action='store_true')
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH') or sha(args.xbe) != PIN:
        parser.error('Use tools/run_test.py and the original TU1.5 image')
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    report = dict(scratch=str(scratch), passed=False, retained_large_artifacts=[], xbe_sha256=PIN,
                  source_sha256={p: sha(ROOT / p) for p in FILES}, runs=[])
    try:
        report['bindings'] = bindings()
        rows = fixtures()
        if args.pilot:
            rows = rows[:48]
        report['physical'] = physical(Xbe(args.xbe), rows, scratch)
        fixture, exe = scratch / 'rows.json', scratch / 'effect-basis'
        fixture.write_text(json.dumps(rows, separators=(',', ':')))
        report['fixture_sha256'] = sha(fixture)
        command = [args.compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread', '-Isrc', '-Iinclude',
                   '-DHALO2_NATIVE_FRAME_TICK=1', *UNITS, '-o', str(exe)]
        if args.sanitize:
            command[1:1] = ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        report['build'] = command
        subprocess.run(command, cwd=ROOT, check=True)
        for flag in ('', *(CONTROLS[:1] if args.pilot else CONTROLS)):
            env = dict(os.environ, HALO2_NATIVE_FRAME_TICK_STATS='1')
            argv = [str(exe), str(fixture)]
            if flag:
                env['HALO2_' + flag] = '1'
                argv.append('reference')
            proc = subprocess.run(argv, env=env, cwd=ROOT, text=True, capture_output=True)
            record = dict(command=argv, control=flag, status=proc.returncode, stderr=proc.stderr[-3000:])
            report['runs'].append(record)
            if proc.returncode:
                raise ValueError(proc.stderr[-2500:])
            record.update(json.loads(proc.stdout))
            expected = 0 if flag else 2 * sum(row['direct'] for row in rows)
            if record['admitted'] != expected or record['fallback'] + expected != 2 * len(rows):
                raise ValueError('Incomplete direct or ordinary coverage')
            print(flag or 'native', proc.stdout.strip(), flush=True)
        report['changed'] = [p for p, h in report['source_sha256'].items() if sha(ROOT / p) != h]
        if report['changed']:
            raise ValueError('Source changed: ' + str(report['changed']))
        report['passed'] = True
    except BaseException as error:
        report['error'] = str(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
