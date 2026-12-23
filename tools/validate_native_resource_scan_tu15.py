#!/usr/bin/env python3
"""Check the TU1.5 cache scan and its nested queries on physical x86.

Run under tools/run_test.py. The case stream and executable are disposable.
The report contains only counts, identity hashes and optional paired timing.
"""

import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import random
from statistics import median
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

from extract_native_frame_tick_test import main as extract_reference
from validate_native_resource_busy_tu15 import (
    NEW_DEFAULT, OriginalCodeView, REGIONS, Xbe, physical_owner,
)
from validate_native_tu15_prt_helpers import PIN


ROOT = Path(__file__).resolve().parents[1]
SOURCE = 'src/physics/physics_live_support_tu15_generated.cpp'
UNITS = ('tests/native_tu15_frame_resource_query_tests.cpp', 'src/runtime/source_runtime_memory.cpp',
         'src/runtime/source_runtime_host_physical_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
         'src/assets/cache_file_snapshot.cpp')
INPUTS = (*UNITS, SOURCE, 'src/physics/runtime/native_tu15_frame_resource_query.hpp',
          'include/halo2/source_runtime_write_protection.hpp', 'src/runtime/source_runtime_write_protection.inc',
          'src/physics/runtime/native_tu15_frame_resource_query_kernel.hpp',
          'src/rendering/native_tu15_cache_entry.hpp', 'src/physics/runtime/native_tu15_frame_inputs.hpp',
          'src/physics/runtime/native_tu15_live_support_leaves.hpp',
          'tools/validate_native_resource_busy_tu15.py', 'tools/extract_native_frame_tick_test.py',
          'tools/validate_native_resource_scan_tu15.py')
COUNTS = (0, 0x800000fe, 1, 1, 1, 1, 2, 3, 4, 7, 12, 16)


def sha(path):
    with path.open('rb') as data:
        return hashlib.file_digest(data, 'sha256').hexdigest()


def cases(n):
    rng = random.Random(0x130d92)
    rows = []
    for i in range(n):
        banks = {at: bytearray(rng.randbytes(size)) for at, size in REGIONS}

        def put(address, value, width=4):
            for at, data in banks.items():
                if at <= address and address + width <= at + len(data):
                    data[address - at:address - at + width] = value.to_bytes(width, 'little')
                    return
            raise ValueError(address)

        top = 0x62001000 - 4 * (i % 16)
        base = 0x61000000 + (i // len(COUNTS)) % 4
        block, owner, refs, holders, resource, parent, device = (
            base + x for x in (0x140, 0x240, 0x400, 0x600, 0xa00, 0xb00, 0xc00))
        put(0x411568, device)
        put(top, 0x63000000)
        put(top + 4, 0)
        put(top + 8, 0)
        kind = i % len(COUNTS)
        count = COUNTS[kind]
        # Retain the original corpus and append cases where every reference
        # resolves to a different fence, including a full 16-output batch.
        spread = i >= 144 and kind >= 7
        put(owner + 16, count)
        put(owner + 20, refs)
        for j in range(count if count < 17 else 0):
            row = refs + 16 * j
            offset = 4 * (j if spread else j % 8)
            indexed = bool((i + j + i // len(COUNTS)) % 2)
            active = spread or (kind != 2 and (j < 2 or rng.choice((True, False))))
            put(row, 2 if active else 1, 1)
            put(row + 4, offset, 2)
            put(row + 6, j if indexed else 0xffff, 2)
            skip = not spread and (kind == 3 or j > 2 and rng.randrange(3) == 0)
            put(row + 12, j if spread else 0xffffffff if skip else rng.getrandbits(32))
            # Indexed tables and whole-structure fields occupy different ranges.
            if indexed:
                table = offset + (0x80 if spread else 0x40)
                put(row + 4, table, 2)
                put(block + 12 + table, holders)
            target = base + 0x1000 + 0x40 * j if spread else resource + 0x40 * (j % 2)
            put((holders + 32 * j if indexed else block + 8 + offset) + 16, 0 if kind == 4 else target)
            put(target, 0x50000 if not spread and (i + j) % 3 == 0 else 0x30000)
            put(target + 20, parent + 0x40 * (j % 2) if i % 2 else 0)
            put(target + 8, 0)
            put(parent + 0x40 * (j % 2), 0x10000)
            put(parent + 0x40 * (j % 2) + 8, 0)
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[0], gp[4], gp[6] = block, top, owner
        rows.append(dict(id=i, name=f'scan-{i}', entry=0x130d91, stop_before_entries=[0x130d97], gp=gp,
                         eflags=0x202 | rng.getrandbits(12) & 0x8d5, max_steps=2500, matrix=0, source=0,
                         before_fp=[0x27f, (i % 8) << 11, 0x1f80 | ((i % 4) << 13) | (i & 63)], live_x87=[],
                         xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                         banks=[dict(address=a, before=data.hex()) for a, data in banks.items()]))
    return rows


def encode(row):
    return struct.pack('<51I', *row['gp'], row['eflags'], *sum(row['xmm'], []),
                       *row['before_fp'][1:], *(x for pair in REGIONS for x in pair)) + b''.join(
        bytes.fromhex(bank['before']) for bank in row['banks'])


def compare(rows, recorded, data, measure):
    seen = Counter()
    times = []
    offset = 0
    for row, end in zip(rows, recorded, strict=True):
        name = row['name']
        stores, pc, *rest = struct.unpack_from('<45I', data, offset)
        offset += 180
        empty = row['id'] % len(COUNTS) in (0, 1)
        ret = 0x22a80c if empty else 0x22a804
        if (not end['completed'] or row['id'] != end['id'] or end.get('stopped_at') != 0x130d97
                or not {0x130d92, 0x22a790, ret}.issubset(end['executed_sites']) or pc != ret):
            raise ValueError(f'{name} original interval or cursor mismatch at {pc:#x}')
        for field, actual, expected in (
                ('gp', rest[:8], end['boundary_gp']), ('flags', rest[8], end['boundary_eflags']),
                ('xmm', rest[9:41], sum(end['boundary_xmm'], [])),
                ('x87 status and MXCSR', rest[-2:], end['after_fp'][1:]),
                ('x87 stack', end['boundary_x87'], [])):
            if actual != expected:
                raise ValueError(f'{name} {field} differs, got {actual} expected {expected}')
        widths = [len(bytes.fromhex(w['written'])) for w in end['writes']]
        queries, remainder = divmod(stores - (4 if empty else 5), 3)
        if (widths != [4] * stores or queries < 0 or remainder
                or (queries > 0) != (0x4057f0 in end['executed_sites']) or (empty and queries)):
            raise ValueError(f'{name} unexpected store schedule {widths}, native serial {stores}')
        for bank, (address, size) in zip(end['banks'], REGIONS, strict=True):
            if bank['address'] != address or data[offset:offset + size] != bytes.fromhex(bank['after']):
                raise ValueError(f'{name} bank at {address:#x} differs')
            offset += size
        if row['id'] >= 144 and row['id'] % len(COUNTS) >= 7:
            if queries != COUNTS[row['id'] % len(COUNTS)]:
                raise ValueError(f'{name} failed to reach every distinct output')
            seen.update(disjoint_batches=1, disjoint_outputs=queries, full_batches=int(queries == 16))
        seen.update(cases=1, empty=int(empty), stores=stores, queries=queries)
        if measure:
            paired = struct.unpack_from('<16Q', data, offset)
            offset += 128
            times.append([median(paired[j::2]) / 512 for j in range(2)])
    if len(data) != offset:
        raise ValueError('Trailing native output')
    timing = {}
    if measure:
        for key, subset in (('all', times), ('empty', times[::12] + times[1::12]),
                            ('queried', [t for i, t in enumerate(times) if i % 12 >= 5])):
            timing[key] = dict(cases=len(subset), wins=sum(a < b for a, b in subset),
                               native_mean_ns=sum(t[0] for t in subset) / len(subset),
                               previous_mean_ns=sum(t[1] for t in subset) / len(subset))
    return dict(seen), timing


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--measure', action='store_true')
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    if args.measure and args.sanitizers:
        parser.error('Run timing separately from sanitizers')
    if sha(NEW_DEFAULT) != PIN:
        raise ValueError('Unexpected TU1.5 XBE')
    sources = {s: sha(ROOT / s) for s in INPUTS}
    rows = cases(192)
    payload = b''.join(map(encode, rows))
    with TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as folder:
        scratch = Path(folder)
        result, proof = physical_owner(OriginalCodeView(Xbe(NEW_DEFAULT)), rows, scratch,
                                       entries=(0x130d20, 0x22a790, 0x4057f0), boundary=True)
        extract_reference(ROOT / SOURCE, scratch / 'resource_query_reference.inc')
        cmd = [args.compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off',
               '-frounding-math', '-Isrc', '-Iinclude', f'-I{scratch}', '-ffunction-sections',
               '-fdata-sections', '-Wl,--gc-sections', '-pthread', *UNITS, '-o', str(scratch / 'probe')]
        if args.sanitizers:
            cmd.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all'))
        subprocess.run(cmd, cwd=ROOT, check=True)
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
        proc = subprocess.run([scratch / 'probe', 'measure' if args.measure else 'replay'],
                              env=env, cwd=scratch, input=payload, stdout=subprocess.PIPE, check=True)
        counts, timing = compare(rows, result['cases'], proc.stdout, args.measure)
    if sources != {s: sha(ROOT / s) for s in INPUTS}:
        raise ValueError('Input changed while validating')
    report = dict(passed=True, command=sys.argv, physical=proof, source_sha256=sources, xbe_sha256=PIN,
                  payload_sha256=hashlib.sha256(payload).hexdigest(), counts=counts, timing=timing,
                  retained_large_artifacts=[])
    args.report.write_text(json.dumps(report, indent=2, sort_keys=True) + '\n')
    print(json.dumps(dict(counts=counts, instructions=proof['original_instructions'], timing=timing)))


if __name__ == '__main__':
    main()
