#!/usr/bin/env python3
"""Run the TU1.5 collision transform and shape queries through their actual return boundaries.

Use tools/run_test.py with the repository Python environment. XBE bytes,
raw inputs, observer output and the native probe stay in managed scratch.
"""
import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import random
import struct
import subprocess
import tempfile

from validate_native_tu15_prt_helpers import PIN, physical_original
from research_mp_sandbox_update_functions import NEW_DEFAULT
from oracle_smg_firing_1_1 import Xbe

ROOT = Path(__file__).resolve().parents[1]
UNITS = ('tools/pair_transforms_hardware_tu15.cpp', 'src/runtime/source_runtime_memory.cpp',
         'src/runtime/source_runtime_host_physical_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
         'src/assets/cache_file_snapshot.cpp')
INPUTS = (*UNITS, 'tools/validate_native_pair_transforms_tu15.py',
          'tools/validate_native_tu15_prt_helpers.py', 'include/halo2/source_runtime_write_protection.hpp',
          'src/physics/runtime/native_tu15_frame_inputs.hpp',
          'src/physics/runtime/native_tu15_frame_pair_cache.hpp',
          'src/physics/runtime/native_tu15_frame_collection.hpp',
          'src/physics/runtime/native_tu15_frame_weld.hpp',
          'src/physics/runtime/native_tu15_contact_predicate_source_owner.hpp',
          'src/physics/runtime/native_tu15_contact_predicate_source_frame.hpp',
          'include/halo2/native_tu15_contact_predicate_kernel.hpp',
          'src/physics/runtime/native_tu15_frame_collection_kernel.hpp',
          'src/physics/runtime/native_tu15_frame_collection_entry.hpp',
          'src/physics/runtime/native_tu15_collection_filter_world.hpp',
          'src/physics/runtime/native_tu15_world_leaves.hpp',
          'src/physics/runtime/native_tu15_pair_simplex_continuation.hpp',
          'src/physics/runtime/native_tu15_frame_simplex.hpp',
          'src/physics/runtime/native_tu15_frame_pair_cache_kernel.hpp',
          'src/physics/runtime/native_tu15_collision_pair_2f88d0.hpp',
          'src/physics/runtime/native_tu15_frame_agent_pair_entry.hpp',
          'src/physics/runtime/native_tu15_frame_live_state.hpp',
          'src/physics/runtime/native_tu15_object_collision_pairs.hpp',
          'src/physics/runtime/native_tu15_child_agents.hpp',
          'src/physics/runtime/native_tu15_child_agents_systems.hpp',
          'src/physics/runtime/native_tu15_physics_capsule_sweep.hpp',
          'src/physics/runtime/native_tu15_physics_capsule_sweep_systems.hpp',
          'src/physics/runtime/native_tu15_motion_call.hpp',
          'src/physics/runtime/native_tu15_world_leaves_systems.hpp')


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


TYPE_CALLS = {0x2f892e: 0x2f8932, 0x2f4a8c: 0x2f4a8c, 0x2f4b05: 0x2f4b05,
              0x2f2184: 0x2f2184, 0x2f2205: 0x2f2205, 0x185256: 0x185256, 0x185365: 0x185365}
TYPE_TARGETS = (0xab4b0, 0xa9520, 0x2e8cf0)
COLLECTION = {0x2f4ac5: 0x2e98d0, 0x2f4ae3: 0x1f76a0}


def generate(repeats):
    regions = ((0x600e0000, 4096), (0x61000000, 4096), (0x461000, 4096), (0x48b000, 4096),
               (0x41d000, 4096), (0x48c000, 4096))
    rng = random.Random(0x2f88d0)
    cases = []
    intervals = [(0x2f8909, 0x2f892e), (0x2f899c, 0x2f89ba), (0x2f89ba, 0x2f89d2), (0x2f49e3, 0x2f4a00)]
    intervals.extend((entry, site + (5 if site == 0x2f2205 else 3)) for entry, site in TYPE_CALLS.items())
    intervals.extend(COLLECTION.items())
    intervals.append((0x304170, 0x30418e))
    intervals.append((0x2f2222, 0x1cbe70))
    for entry, stop in intervals:
        for i in range(repeats):
            data = {p:bytearray(rng.randbytes(n)) for p, n in regions[:-1]}
            data[0x48c000] = bytearray(4096)
            sp, base = regions[0][0] + 0x700, regions[1][0]
            frame = sp + 0x240
            regs = [rng.getrandbits(32) for _ in range(8)]
            regs[4:7] = sp, frame, base
            def store(address, *words):
                segment = address & ~4095
                struct.pack_into('<' + str(len(words)) + 'I', data[segment], address - segment, *words)
            # Match the return address and the two stack words installed by the observer.
            store(sp, 0x63000000, 0, 0)
            store(frame + 8, base, base + 0x10)
            store(base + 8, base + 0x60)
            store(base + 24, base + 0xe0)
            if entry in TYPE_CALLS:
                if entry == 0x2f892e:
                    regs[3] = base + 0x1b0
                    store(base + 0x1b0, base + 0x240)
                elif entry != 0x2f2205:
                    regs[0 if entry == 0x185256 else 2] = base + 0x240
                store(base + 0x254, TYPE_TARGETS[i % len(TYPE_TARGETS)])
            if i % 3 == 1:
                special = [0, 1, 0x80000000, 0x80000001, 0x7f800000, 0xff800000,
                           0x7fc01234, 0xffc05678, 0x7f805678, 0x3f800000, 0x7f7fffff]
                for address, n in ((base+0x80,16), (base+0x100,16), (sp+0x60,4)):
                    store(address, *rng.choices(special, k=n))
            if i % 3 == 2:
                for address, n in ((base+0x80,16), (base+0x100,16), (sp+0x60,4)):
                    values = [rng.uniform(-1250,1250) for _ in range(n)]
                    store(address,*struct.unpack('<'+str(n)+'I',struct.pack('<'+str(n)+'f',*values)))
            if entry == 0x2f899c:
                first, second = ((1, 1), (1, 2), (2, 1), (2, 2), (0, 1), (3, 2))[i % 6]
                store(sp + 0xf0, first, second)
                if i % 2 == 0:
                    store(0x461960, *([0x80000000] * 4))
                if (i // 6) % 2:
                    store(sp + 0xe0, 0x7fc01234, 0x80000000, 1, 0x7f805678)
                    store(sp + 0x190, 0x7fc05678, 0xff800000, 0x7f800000, 0)
            if i % 7 == 1:
                store(base + 24, base + 0x60)
            if entry in COLLECTION:
                # Direct class and child slots. Include all four root/parent
                # combinations before the group filter. The second virtual
                # starts independently with a fresh collection and key.
                regs[3], regs[6], regs[7] = base + 0x300, base + 0x380, base + 0x400
                store(frame + 12, base + 0x500)
                store(sp + 12, base + 0x600)
                store(base + 0x404, base + 0x640)
                store(base + 0x640, base + 0x680)
                store(base + 0x680, 0x1cbe70)
                store(base + 0x600, base + 0x700)
                store(base + 0x734, 0x1f7c10)
                store(0x48b860, 0x12345678)
                for offset, mask in ((0x300, 1), (0x500, 2)):
                    store(base + offset + 12, base + offset + 64 if i & mask else 0)
                    store(base + offset + 76, 0)
                    store(base + offset + 32, 0x87654321)
                    store(base + offset + 96, 0x87654321)
            if entry == 0x304170:
                regs[7] = 0x80 * (i % 4)
                store(frame + 8, base + 0x440)
                store(frame + 24, base + 0x500)
                store(sp + 44, base + 0x630)
                second = base + regs[7] + 0x50
                # Case groups reach each early return and both final verdicts.
                store(0x41d018, 0)
                if i % 5 != 4:
                    unit, neg = 0x3f800000, 0xbf800000
                    store(base + 0x440, 0, 0, 0, 0, unit, 0, 0, 0)
                    store(second, unit if i % 5 == 2 else neg, 0, 0, neg if i % 5 == 0 else unit)
                    store(second + 16, unit if i % 5 == 1 else neg, 0, 0, 0)
                    store(base + 0x50c, 0, 0)
            if entry == 0x2f2222:
                # The live method enters 2F88D0. Stop on the next virtual
                # boundary, after the pair has used both original bodies.
                regs[0:2] = 0x2f88d0, base + 0x10
                store(sp + 0x30, base + 0x180, 0, base + 0x60)
                store(base + 0x10, base + 0x200, 0, base + 0xe0)
                store(base + 0x200, base + 0x240)
                store(base + 0x254, stop)
                store(0x48c974, i, i // 2)
            bound = entry in COLLECTION or entry in (0x304170, 0x2f2222)
            control = 0x1f80 | ((i % 4) << 13) | (0x40 if i & 4 else 0) | (0x8000 if i & 8 else 0) | (i & 63)
            cases.append(dict(id=len(cases), name=f'pair-{entry:x}-{i}',entry=entry,stop_before_entries=[stop],
                          max_steps=256 if entry == 0x2f2222 else 160,
                          gp=regs,eflags=0x202 | rng.getrandbits(12)&(0x8d5 if bound else 0xcd5),
                          before_fp=[0x27f,0 if bound else (i%8)<<11,control],live_x87=[],matrix=0,source=0,
                          xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                          banks=[dict(address=p,before=buf.hex()) for p,buf in data.items()]))
    return regions, cases


def compile_and_run(args, scratch, regions, rows):
    command = [args.compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off',
               '-frounding-math', '-Isrc', '-Iinclude', '-ffunction-sections', '-fdata-sections',
               '-Wl,--gc-sections', '-pthread', *UNITS, '-o', str(scratch / 'probe')]
    if args.sanitizers:
        command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all'))
    env = dict(os.environ, TMPDIR=str(scratch))
    subprocess.run(command, check=True, cwd=ROOT, env=env, timeout=300)
    payload = bytearray()
    for row in rows:
        payload += struct.pack('<56I', row['entry'], *row['gp'], row['eflags'], *sum(row['xmm'], []),
                               *row['before_fp'][1:], *(x for pair in regions for x in pair))
        for area in row['banks']:
            payload += bytes.fromhex(area['before'])
    result = subprocess.run([scratch / 'probe'], input=payload, cwd=scratch, env=env,
                            check=True, stdout=subprocess.PIPE, timeout=120)
    return command, result.stdout, hashlib.sha256(payload).hexdigest()


def compare(rows, recorded, data):
    seen = Counter()
    offset = 0
    for row, end in zip(rows, recorded, strict=True):
        name = row['name']
        stores, pc, *rest = struct.unpack_from('<45I', data, offset)
        offset += 180
        intervals = {
            0x2f8909: (0x2f8929, 0x2e4550, 0x2e4645, 'relative', [4] * 7 + [16] * 5),
            0x2f2222: (0x2f222a, 0x2f88d0, 0x2f8932, 'agent', [4] * 16 + [16] * 5 + [4]),
            0x2f89ba: (0x2f89cd, 0x2e4760, 0x2e47a4, 'normal', [4] * 4 + [16]),

            0x2f49e3: (0x2f49fb, 0x2e4550, 0x2e4645, 'collection', [4] * 6 + [16] * 5),
            0x2f4ac5: (0x2f4adc, 0x1cbe70, 0x1cbf9e, 'collection_filter', [4] * 16),
            0x2f4ae3: (0x2f4af4, 0x1f7c10, 0x1f7c1c, 'collection_shape', [4] * 7),
        }
        entry = row['entry']
        if entry == 0x2f899c:
            stack = bytes.fromhex(row['banks'][0]['before'])
            first, second = struct.unpack_from('<II', stack, 0x7f0)
            scaled = first != 1 and second == 1
            site, child = 0x2f89b5, 0x30d350
            ret = 0x30d38e if first == 1 else 0x30d3c7 if scaled else 0x30d3e0
            kind = {0x30d38e: 'first_point', 0x30d3c7: 'second_point', 0x30d3e0: 'midpoint'}[ret]
            stores_expected = [4] * 7 + [16] + ([4] if scaled else []) + [4, 16]
        elif entry == 0x304170:
            site, child, ret, kind = 0x304186, 0x303800, 0x30418b, 'weld'
            normal = int(0x30384f in end['executed_sites'])
            separation = int(0x30388a in end['executed_sites'])
            stores_expected = [4] * (7 + normal + separation) + [1]
            seen['weld_scratch'] += normal + separation
            seen['weld_rejected'] += int(0x3038ac in end['executed_sites'])
        elif entry in TYPE_CALLS:
            site = TYPE_CALLS[entry]
            # Derive the expected child from the original table before
            # inspecting the native response. Only 2F2205 is a direct call.
            table = bytes.fromhex(row['banks'][1]['before'])
            child = 0x2e8cf0 if site == 0x2f2205 else struct.unpack_from('<I', table, 0x254)[0]
            ret, kind, stores_expected = child + 5, f'type_{site:x}', [4]
        else:
            site, child, ret, kind, stores_expected = intervals[entry]
        stop, = row['stop_before_entries']
        if (not end['completed'] or row['id'] != end['id'] or end.get('stopped_at') != stop
                or end['executed_sites'].count(site) != 1 or end['executed_sites'].count(child) != 1
                or end['executed_sites'].count(ret) != 1 or pc != ret):
            raise ValueError(f'{name} did not complete the original call interval')
        for field, actual, expected in (
                ('gp', rest[:8], end['boundary_gp']), ('flags', rest[8], end['boundary_eflags']),
                ('xmm', rest[9:41], sum(end['boundary_xmm'], [])),
                ('x87 status and MXCSR', rest[-2:], end['after_fp'][1:]),
                ('x87 stack', end['boundary_x87'], [])):
            if actual != expected:
                raise ValueError(f'{name} {field} differs, got {actual} expected {expected}')
        # The port commits each MOVAPS as a pair of eight-byte stores.
        widths = [len(bytes.fromhex(w['written'])) for w in end['writes']]
        if widths != stores_expected:
            raise ValueError(f'{name} has an unexpected store schedule {widths}')
        if stores != sum(2 if n == 16 else 1 for n in widths):
            raise ValueError(f'{name} has a different mutation serial')
        if [a['address'] for a in end['banks']] != [a['address'] for a in row['banks']]:
            raise ValueError(f'{name} lost a bank')
        for area in end['banks']:
            expected = bytes.fromhex(area['after'])
            if data[offset:offset + len(expected)] != expected:
                raise ValueError(f'{name} bank at {area["address"]:#x} differs')
            offset += len(expected)
        seen[kind] += 1
        seen['hardware_stores'] += len(widths)
        seen['native_stores'] += stores
    if offset != len(data):
        raise ValueError('Unexpected trailing native output')
    return seen


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--xbe', type=Path, default=NEW_DEFAULT)
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    if digest(args.xbe) != PIN:
        raise ValueError('Expected the original English TU1.5 executable')
    sources = {key: digest(ROOT / key) for key in INPUTS}
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as folder:
        scratch = Path(folder)
        regions, rows = generate(128)
        recorded, proof = physical_original(Xbe(args.xbe), rows, scratch,
                                             entries=(0x2f88d0, 0x2f4990, 0x2f20f0, 0x185190,
                                                      0x304130, 0x303800,
                                                      0x1cbe70, 0x1f7c10, 0x2e4550, 0x30d350, 0x2e4760, *TYPE_TARGETS),
                                             regions=regions, capture_boundary_x87=True)
        command, data, inputs = compile_and_run(args, scratch, regions, rows)
        counts = compare(rows, recorded['cases'], data)
        if any(digest(ROOT / name) != value for name, value in sources.items()):
            raise ValueError('One of the tested inputs changed during validation')
        receipt = dict(passed=True, scope='Four collision calls and seven shape queries through RET. '
                       'The 2F222A indirect agent through its first transform and next virtual call. '
                       'Two virtual collection calls through the first nested CALL. '
                       'The 304186 contact predicate through the verdict byte comparison with '
                       'the native 41D018 limit in a four-byte read-only image region. '
                       'Register and flag results, x87 status, MXCSR, final banks and serial counts.',
                       physical=proof, source_sha256=sources, input_sha256=inputs,
                       xbe_sha256=PIN, command=command, counts=counts, retained_large_artifacts=[])
        if args.report:
            args.report.parent.mkdir(parents=True, exist_ok=True)
            args.report.write_text(json.dumps(receipt, indent=2).replace(folder, '@scratch@') + '\n')
        print(json.dumps(counts))


if __name__ == '__main__':
    main()
