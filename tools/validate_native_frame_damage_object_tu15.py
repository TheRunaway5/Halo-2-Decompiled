#!/usr/bin/env python3
"""Compare BE554 to the first D8330 continuation with original TU1.5 instructions."""
from pathlib import Path
import argparse
import hashlib
import json
import os
import random
import statistics
import struct
import subprocess

from oracle_smg_firing_1_1 import Xbe
from validate_native_tu15_prt_helpers import PIN, physical_original
import native_damage_update_entry_replacements as binding

ROOT = Path(__file__).resolve().parents[1]
TEST = ROOT / 'tests/native_tu15_frame_damage_object_tests.cpp'
UNITS = ('src/runtime/source_runtime_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
         'src/assets/cache_file_snapshot.cpp')
DAMAGE = 'src/gameplay/units/source_damage_delivery_runtime_generated.cpp'
LIVE = 'src/physics/physics_live_support_tu15_generated.cpp'
FILES = (*UNITS, DAMAGE, LIVE, 'src/physics/native_tu15_frame_tick.cpp',
         'src/gameplay/objects/source_damage_model_native_tu15_internal.hpp',
         'src/gameplay/units/native_tu15_damage_update_entry.hpp',
         'src/gameplay/units/native_tu15_damage_descriptor_refresh.hpp',
         'src/physics/runtime/native_tu15_frame_damage_kernel.hpp',
         'src/physics/runtime/native_tu15_frame_tick_kernel.hpp',
         'src/physics/runtime/native_tu15_object_tick.hpp',
         'src/physics/runtime/physics_contact_runtime_internal.hpp',
         'src/runtime/source_runtime_write_protection.inc',
         'include/halo2/source_runtime_write_protection.hpp',
         'tools/native_damage_update_entry_replacements.py', 'tools/validate_native_tu15_prt_helpers.py',
         'tools/observe_native_campaign_ai_vector_math_tu15.cpp')
REGIONS = ((0x4ec000, 4096), (0x4f0000, 4096), (0x4f3000, 4096), (0x502000, 4096),
           (0x61000000, 16384), (0x62000000, 8192))
OBJECT = 'REFERENCE_FRAME_DAMAGE_OBJECT'
FIELDS = 'REFERENCE_FRAME_DAMAGE_FIELDS'
FLAGS = ('REFERENCE_FRAME_DAMAGE', 'REFERENCE_DAMAGE_UPDATE_ENTRY', 'VERIFY_DAMAGE_UPDATE_ENTRY',
         'REFERENCE_DAMAGE_UPDATE_RETURN', 'VERIFY_DAMAGE_UPDATE_RETURN', 'REFERENCE_NATIVE_FRAME_TICK',
         'REFERENCE_INSTRUCTION_CALLBACKS', 'REFERENCE_LITERAL_INSTRUCTIONS', 'REFERENCE_SOURCE_CALL_WORD_STORES',
         'INSTRUCTION_CENSUS', 'CENSUS_NATIVE_BRIDGES', 'REFERENCE_WRITE_DISPATCH',
         'REFERENCE_SMALL_MEMORY_TRANSFERS', 'REFERENCE_SCALAR_VECTOR_READS')


def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def pins():
    return {**{p: sha(ROOT/p) for p in FILES},
            'tests/native_tu15_frame_damage_object_tests.cpp': sha(TEST),
            'tools/validate_native_frame_damage_object_tu15.py': sha(Path(__file__))}


def cases():
    rng = random.Random(0xbe557)
    rows = []
    for n in range(96):
        mode = n % 12
        banks = {base: bytearray(rng.randbytes(size)) for base, size in REGIONS}

        def put(at, value, width=4):
            for base, buf in banks.items():
                if base <= at <= base + len(buf) - width:
                    buf[at-base:at-base+width] = (value & ((1 << (8*width))-1)).to_bytes(width, 'little')
                    return
            raise ValueError('Escaped damage fixture')

        gp = [rng.getrandbits(32) for _ in range(8)]
        index = (3, 0, 31, 65535)[n//12 % 4]
        gp[7] = 0xc0130000 | index
        sp = gp[4] = 0x62001004 if mode == 10 else 0x62001080 if mode == 5 else 0x62000801 if mode == 9 else 0x62000800
        body = gp[5] = 0x61000400 + (n // 12) % 4
        model = 0x61001f9e if mode == 6 else 0x61001800 + n % 4
        table, slot, definition, tags, info, game = 0x61000100, 0x61000200, 0x61000c00, 0x61001000, 0x61002200, 0x61002400
        put(0x4ecbd0, table)
        put(table+68, slot-12*index)
        put(slot+8, body)
        put(body, 0x89ae0002)
        put(0x4f0414, tags)
        put(tags+40, definition)
        put(definition+56, 0x105b0003)
        put(tags+56, model)
        put(model+96, (0x100, 0x12100, 1, 0x7fffffff)[n % 4])
        put(model+100, info)
        put(body+0xaa, 33 if mode in (2, 3) else 4, 1)
        put(0x4f3218, game)
        put(game+8, 1)
        put(0x5020bc, 1, 1)
        put(body+0x13c, 0xffffffff if mode == 3 else 0x81234003)
        put(info+0xbc, 0 if mode == 1 else -1 if mode == 4 else 2)
        put(body+0x120, 0x8020 if mode == 7 else 0 if mode == 3 else 16, 2)
        put(body+0x122, -12 if n & 1 else 0x140, 2)
        stop = 0xd84f4 if mode in (1, 3, 4) else 0xd83f0
        ret, one, two = struct.unpack_from('<3I', banks[0x62000000], sp-0x62000000)
        rows.append(dict(id=n, name=f'damage-{n}', mode=mode, entry=0xbe554, gp=gp,
                         eflags=0x202 | (rng.getrandbits(12) & 0x8d5) | (0x400 if mode == 11 else 0),
                         xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                         before_fp=[(0x7f, 0x27f, 0x37f)[n % 3] | ((n % 4) << 10),
                                    0x4100, 0x1f80 | ((n % 4) << 13) | (n & 0x3f)],
                         live_x87=['0000000000000080ff3f'] if mode == 8 else [],
                         return_pc=ret, matrix=one, source=two, max_steps=180,
                         direct=mode < 8, stop_before_entries=[stop],
                         banks=[dict(address=base, before=b.hex()) for base, b in banks.items()]))
    return rows


def physical(image, rows, scratch):
    for at, target in ((0xbe557, 0xd8330), (0xd8358, 0xd80a0)):
        if image.read(at, 5) != b'\xe8' + struct.pack('<i', target-at-5):
            raise ValueError('Wrong original damage call')
    original, proof = physical_original(image, rows, scratch, entries=(0xbe4a0, 0xd8330, 0xd80a0),
        regions=REGIONS, trace_calls=[dict(entry=pc, arguments=int(pc == 0xd8330), gp=True, xmm=True)
                                     for pc in (0xd8330, 0xd80a0, 0xd835d)],
        trace_extended=True, preserve_x87_prefix=True, capture_boundary_x87=True)
    stores = 0
    for row, end in zip(rows, original['cases'], strict=True):
        if (not end['completed'] or end['stopped_at'] != row['stop_before_entries'][0] or
                not end['live_x87_unchanged'] or end['id'] != row['id'] or
                [call['entry'] for call in end['calls']] != [0xd8330, 0xd80a0, 0xd835d] or
                end['calls'][0]['arguments'] != [row['gp'][7]]):
            raise ValueError('Incomplete physical damage call ' + row['name'])
        row.update(entered=end['calls'][0], model=end['calls'][2], writes=end['writes'],
                   final=dict(gp=end['boundary_gp'], eflags=end['boundary_eflags'], xmm=end['boundary_xmm'],
                              fp=end['after_fp']))
        stores += len(end['writes'])
        for bank, actual in zip(row['banks'], end['banks'], strict=True):
            bank['after'] = actual['after']
    proof.update(intervals=len(rows), ordered=stores, direct=sum(r['direct'] for r in rows))
    return proof


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', required=True, type=Path)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--compiler', default='clang++')
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--pairs', type=int, default=0)
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH') or sha(args.xbe) != PIN:
        parser.error('Use tools/run_test.py with the original English TU1.5 image')
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    if not binding.admitted((ROOT/DAMAGE).read_text()):
        raise ValueError('Changed D8330 binding')
    evidence = dict(scratch=str(scratch), passed=False, source_sha256=pins(), controls=[], pairs=[],
                    retained_large_artifacts=[], xbe_sha256=PIN, sanitized=args.sanitize)
    try:
        rows = cases()
        evidence['physical'] = physical(Xbe(args.xbe), rows, scratch)
        data, exe = scratch/'damage.json', scratch/'test'
        data.write_text(json.dumps(rows, separators=(',', ':')))
        evidence['fixture_sha256'] = sha(data)
        cmd = [args.compiler, '-std=c++20', '-O1' if args.sanitize else '-O3', '-fno-fast-math',
               '-frounding-math', '-ffp-contract=off', '-Wl,--gc-sections', '-fdata-sections',
               '-ffunction-sections', '-pthread', '-Isrc', '-Iinclude', str(TEST),
               *UNITS, '-o', str(exe)]
        if args.sanitize:
            cmd[1:1] = ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        evidence['build'] = cmd
        subprocess.run(cmd, cwd=ROOT, check=True, timeout=350)
        clean = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}

        def run(flags, mode):
            env = {**clean, **{'HALO2_'+f: '1' for f in flags}}
            if mode == 'check':
                env['HALO2_NATIVE_FRAME_TICK_STATS'] = '1'
            proc = subprocess.run([str(exe), str(data), mode], cwd=ROOT, env=env, text=True,
                                  capture_output=True, timeout=120)
            if proc.returncode:
                raise ValueError(f'{flags} {mode} {proc.stderr[-2000:]}')
            return json.loads(proc.stdout)

        modes = ((), (FIELDS,), (OBJECT,), (OBJECT, FIELDS))
        for flags in (*modes, *((key,) for key in FLAGS)):
            result = run(flags, 'check')
            if (result['physical'] != len(rows) or result['ordered'] != evidence['physical']['ordered'] or
                    result['physical_direct'] != (64 if flags in modes[:2] else 0)):
                raise ValueError('Incorrect admission ' + str(result))
            evidence['controls'].append(dict(flags=flags, **result))
        names = ('both', 'input', 'fields', 'reference')
        for n in range(args.pairs):
            pair = {}
            for i in ((3, 2, 0, 1) if not n % 2 else (1, 0, 2, 3)):
                pair[names[i]] = run(modes[i], 'bench')
            evidence['pairs'].append(pair)
        if args.pairs:
            evidence['timing'] = 'thread CPU ns per populated call, 25,000 iterations each, response then validate'
            evidence['median_saved_ns'] = {
                name: [statistics.median(pair['reference'][i]-pair[name][i] for pair in evidence['pairs'])
                       for i in range(2)] for name in names[:-1]}
        if pins() != evidence['source_sha256']:
            raise ValueError('Source changed during damage proof')
        evidence['passed'] = True
    finally:
        args.report.write_text(json.dumps(evidence, sort_keys=True, indent=2)+'\n')
    print(evidence['controls'][0], evidence.get('median_saved_ns'))


if __name__ == '__main__':
    main()
