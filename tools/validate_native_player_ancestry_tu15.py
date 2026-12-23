#!/usr/bin/env python3
"""Verify MapWorld's 1902E0 → BCFE0 transfer through both production bindings."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import re
import statistics
import struct
import subprocess
import tempfile

import native_frame_misc_replacements as binding

ROOT = Path(__file__).resolve().parents[1]
PARENT = 'src/runtime/source_map_world_support_tu15_generated.cpp'
CHILD = 'src/physics/physics_live_support_tu15_generated.cpp'
TEST = 'tests/native_tu15_player_ancestry_transfer_tests.cpp'
UNITS = ('src/runtime/source_runtime_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
         'src/assets/cache_file_snapshot.cpp', 'src/rendering/models/native_tu15_render_object_ownership.cpp',
         'src/rendering/models/native_tu15_render_object_ownership_binding.cpp')
SOURCES = (*UNITS, PARENT, CHILD, TEST, 'tools/validate_native_player_ancestry_tu15.py',
           'tools/native_frame_misc_replacements.py', 'src/physics/physics_live_world_tu15.cpp',
           *(f'src/physics/runtime/native_tu15_{name}.hpp' for name in (
             'player_relation', 'player_relation_systems', 'player_relation_transfer',
             'player_relation_transfer_kernel', 'object_ancestry', 'object_ancestry_systems')))
REGIONS = ((0x46a000, 4096), (0x4ec000, 4096), (0x4f5000, 4096),
           (0x600f0000, 4096), (0x61000000, 4096))
REFERENCE = 'HALO2_REFERENCE_PLAYER_ANCESTRY_TRANSFER'
STATS = 'HALO2_NATIVE_FRAME_TICK_STATS'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def bindings(scratch, prepared_map, prepared_live):
    output, headers = [], {}
    for name, path, prepared in (('1902e0', PARENT, prepared_map), ('bcfe0', CHILD, prepared_live)):
        text = (ROOT / path).read_text()
        found = binding.body(text, name)
        if not binding.admitted(text, name):
            raise ValueError('Unrecognized original owner ' + name)
        if name == '1902e0':
            dispatch = re.search(r'^static void dispatch\(WorldState &s,.*', text, re.M)[0]
            if any(site in dispatch for site in ('0x158290u', '0xbcfe0u')) or not dispatch.endswith('s.required(site,target,tail);}'):
                raise ValueError('MapWorld now routes a relation child locally')
        if prepared:
            alias = prepared.read_text()
        else:
            alias, installed = binding.install(text, text, [name])
            if name not in installed:
                raise ValueError('Native binding not installed ' + name)
        body = binding.body(alias, name)[0]
        if binding.prefix(name, found) not in body or (name == '1902e0' and '::route<true>' not in body):
            raise ValueError('Differing native binding ' + name)
        reference = re.search(r'^void native_frame_misc_reference_' + name + r'\(.*?^\}', alias, re.M | re.S)[0]
        output.append('namespace original {\n' + found[0] + '\n}\nnamespace bound {\n' + reference + '\n' + body + '\n}')
        headers[name] = dict(full_alias=bool(prepared), body_sha256=hashlib.sha256(body.encode()).hexdigest())
    (scratch / 'player_ancestry.inc').write_text('\n'.join(output) + '\n')
    return headers


def cases():
    rng = random.Random(0x1902e0)
    rows = []
    none = 0xffffffff
    for index in range(96):
        mode = index % 12
        buffers = {start: bytearray(size) for start, size in REGIONS}

        def word(address, value):
            page = address & ~4095
            struct.pack_into('<I', buffers[page], address - page, value)

        data, stack = 0x61000000, 0x600f0800 + 4 * (index % 8)
        obj, unit = 0x140001, 0x230002
        word(0x4ecbd0, data)
        word(data + 0x44, data + 0x600)
        word(0x4f54f0, data + 0x100)
        word(0x4f54f4, data + 0x200)
        word(data + 0x244, data + 0x300)
        word(data + 0x32c, none if mode == 10 else unit)
        for slot in range(4):
            present = slot == (index // 12) % 4 or mode == 6
            word(data + 0x10c + slot * 4, 0x610000 if present else none)
            word(0x4f5520 + slot * 320, 0x16f6a0 if mode == 8 else (0x245400 if index & 1 else 0x245ea0))
        for record in range(1, 12):
            word(data + 0x608 + record * 12, data + 0x800 + record * 32)
            word(data + 0x814 + record * 32, none)
        if mode == 1:
            obj = unit
        elif mode == 2:
            word(data + 0x834, unit)
        elif mode == 3:
            word(data + 0x854, obj)
        elif mode in (4, 5):
            word(data + (0x834 if mode == 4 else 0x854), 3)
            for record in range(3, 11):
                word(data + 0x814 + record * 32, record + 1)
            word(data + 0x814 + 11 * 32, unit if mode == 4 else obj)
        elif mode == 7:
            obj = none
        flag, result = data + 0xf00, (0 if mode == 11 else data + 0xf04)
        word(flag, 0 if mode == 9 else 1)
        for n, value in enumerate((0x63000000, obj, flag, result)):
            word(stack + 4 * n, value)
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[4] = stack
        rows.append(dict(id=index, entry=0x1902e0, name='ancestry-' + str(index), gp=gp,
                         matrix=obj, source=flag, stack_arguments=[result], max_steps=800,
                         before_fp=[0x27f, (index % 8) << 11, 0x1f80 | (index % 4) << 13 | (index & 63)],
                         live_x87=['0000000000000080ff3f'] * (index % 4),
                         eflags=0x202 | (rng.getrandbits(12) & 0xcd5),
                         xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                         banks=[dict(address=base, before=bank.hex()) for base, bank in buffers.items()]))
    return rows


def original(xbe, directory, rows):
    from validate_native_tu15_prt_helpers import PIN, physical_original
    from oracle_smg_firing_1_1 import Xbe
    if sha(xbe) != PIN:
        raise ValueError('Expected the original TU1.5 executable')
    observed, proof = physical_original(Xbe(xbe), rows, directory, entries=(0x1902e0, 0x158290, 0xbcfe0),
                                        regions=REGIONS, preserve_x87_prefix=True, capture_boundary_x87=True)
    visits = set()
    stores = 0
    for row, end in zip(rows, observed['cases'], strict=True):
        if row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged']:
            raise ValueError('Incomplete 1902E0 physical run')
        visits.update(end['executed_sites'])
        stores += len(end['writes'])
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=end['writes'])
        for prior, final in zip(row['banks'], end['banks'], strict=True):
            prior['after'] = final['after']
    if not {0x19035e, 0x19036b, 0x158290, 0xbcfe0} <= visits:
        raise ValueError('Physical relation operands did not exercise both calls')
    proof.update(visited_sites=len(visits), ordered_stores=stores)
    return proof


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--prepared-map', type=Path)
    parser.add_argument('--prepared-live', type=Path)
    parser.add_argument('--xbe', type=Path)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--benchmark', action='store_true')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as work:
        scratch = Path(work)
        report = dict(owners=bindings(scratch, args.prepared_map, args.prepared_live), scratch=str(scratch),
                      retained_large_artifacts=[], sanitizers=args.sanitizers)
        rows = cases()
        if args.xbe:
            report['physical'] = original(args.xbe, scratch, rows)
        fixture = scratch / 'cases.json'
        fixture.write_text(json.dumps(rows))
        binary = scratch / 'check'
        command = [args.compiler, '-std=c++20', '-O2' if args.sanitizers else '-O3',
                   '-fno-fast-math', '-frounding-math', '-ffp-contract=off', '-ffunction-sections',
                   '-fdata-sections', '-Wl,--gc-sections', '-pthread', '-I' + str(ROOT / 'include'),
                   '-I' + str(ROOT / 'src'), '-I' + str(scratch),
                   *(str(ROOT / path) for path in (TEST, *UNITS)), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'))
        subprocess.run(command, timeout=240, check=True)
        report.update(compiler_command=command, source_sha256={path: sha(ROOT / path) for path in SOURCES})
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
        for mode, flag in [('direct', ''), ('ordinary', REFERENCE), ('child_reference', 'HALO2_REFERENCE_OBJECT_ANCESTRY')]:
            controls = {flag: '1'} if flag else {}
            result = subprocess.run([binary, fixture, mode], env={**env, STATS: '1', **controls},
                                    capture_output=True, text=True, timeout=100)
            if result.returncode:
                raise RuntimeError(result.stderr[-4000:])
            actual = json.loads(result.stdout)
            report[mode] = actual
            if mode == 'direct':
                match = re.fullmatch(r'Native player ancestry: calls=(\d+) reverse=(\d+) stores=(\d+) '
                                     r'policy=(\d+) inputs=(\d+) writes=(\d+)\s*', result.stderr)
                if not match or int(match[1]) != actual['direct'] or not int(match[2]):
                    raise RuntimeError('Mismatched native ancestry counters: ' + result.stderr)
                report['statistics'] = result.stderr.strip()
        if args.benchmark:
            timings = dict(direct=[], ordinary=[])
            for n in range(9):
                for mode in (('direct', 'ordinary') if n % 2 else ('ordinary', 'direct')):
                    result = subprocess.check_output([binary, fixture, 'bench'], text=True,
                                                     env={**env, REFERENCE: '1' if mode == 'ordinary' else ''})
                    timings[mode].append(json.loads(result)['ns_per_relation'])
            report['microbenchmark'] = dict(samples=timings, median_ns={k: statistics.median(v) for k, v in timings.items()},
                                            scope='isolated MapWorld 1902E0 using SourceRuntimeMemory and the two bound children')
        report['passed'] = True
        if args.report:
            args.report.parent.mkdir(parents=True, exist_ok=True)
            args.report.write_text(json.dumps(report, indent=2) + '\n')
        print(json.dumps({k: report[k] for k in ('direct', 'ordinary', 'child_reference', 'statistics')}))


if __name__ == '__main__':
    main()
