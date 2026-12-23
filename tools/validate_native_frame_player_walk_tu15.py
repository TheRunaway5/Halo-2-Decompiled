#!/usr/bin/env python3
"""Compare the 18 typed player advances to physical TU1.5 CALLs and returns."""
import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

import oracle_native_campaign_screen_lifecycle_tu15 as oracle
from research_mp_sandbox_update_functions import Xbe
from validate_native_collection_math_tu15 import PIN, physical_original, sha

ROOT = Path(__file__).resolve().parent.parent
FIXTURE = ROOT / 'tests/native_tu15_frame_slots_tests.cpp'
SOURCES = ('src/runtime/source_runtime_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
           'src/assets/cache_file_snapshot.cpp')
TABLE, STACK = 0x12000000, 0x600f0000
SITES = (0x15bf5c, 0x15bfaa, 0x15ec12, 0x15eca5, 0x1658d1, 0x165983,
         0x15ea6c, 0x15eb82, 0x164778, 0x164862, 0x1a6850, 0x1a686c,
         0x1a68b8, 0x1a68e1, 0x1a697e, 0x1a6a28, 0x1a6ab1, 0x1a6b4e)
TARGETS = {pc: (0x1a8e50 if i < 6 else 0x1a8f10) for i, pc in enumerate(SITES)}
# Both routines have a secondary scan body after their RET.
ENDS = {0x16ea60: 0x16ea99, 0x1a8e50: 0x1a8f10, 0x1a8f10: 0x1a8fd0}


def original_instructions(code, entry):
    if entry in TARGETS:
        op = code.at(entry)
        if op.mnemonic != 'call' or op.size != 5 or op.operands[0].imm != TARGETS[entry]:
            raise ValueError(f'Unexpected TU1.5 player caller at {entry:X}')
        return SimpleNamespace(code=[entry])
    pc, pcs = entry, []
    while pc < ENDS[entry]:
        pcs.append(pc)
        pc += code.at(pc).size
    if pc != ENDS[entry]:
        raise ValueError(f'Bad TU1.5 player interval at {entry:X}')
    return SimpleNamespace(code=pcs)


def validate(xbe, samples, scratch):
    if sha(xbe) != PIN:
        raise ValueError('A matching TU1.5 image is required')
    inputs, expected = [], []
    for number, line in enumerate(samples):
        words = iter(line.split())
        if next(words) != 'player':
            raise ValueError('Unexpected sample')
        pc, flags = int(next(words)), int(next(words))
        gp = [int(next(words)) for _ in range(8)]
        banks = {TABLE: bytearray(4096), STACK: bytearray(4096)}
        while (at := int(next(words))):
            struct.pack_into('<I', banks[at & ~4095], at & 4095, int(next(words)))
        # Preserve all three caller words materialized by the observer.
        head = struct.unpack_from('<3I', banks[STACK], gp[4] - STACK)
        inputs.append(dict(id=number, name=f'player-{pc:x}-{number}', entry=pc, return_pc=head[0],
                           matrix=head[1], source=head[2], stop_before_entries=[pc+5],
                           gp=gp, eflags=flags, xmm=[[0]*4 for _ in range(8)], live_x87=[],
                           before_fp=[0x27f, 0, 0x1f80], strict_writes=True, max_steps=1800,
                           banks=[dict(address=a, before=b.hex()) for a, b in banks.items()]))
        flags = int(next(words))
        gp = [int(next(words)) for _ in range(8)]
        writes = []
        for x in words:
            address = int(x)
            data = banks[address & ~4095]
            offset = address & 4095
            old = data[offset:offset+4].hex()
            struct.pack_into('<I', data, offset, int(next(words)))
            writes.append([address, old, data[offset:offset+4].hex()])
        expected.append((gp, flags, writes, banks))
    sites = Counter(row['entry'] for row in inputs)
    if sites != Counter({pc: 32 for pc in SITES}):
        raise ValueError('Incomplete set of player callers')
    with patch.object(oracle, 'complete_body', original_instructions):
        data, _ = physical_original(Xbe(xbe), inputs, scratch, entries=(*SITES, *ENDS),
                                    regions=((TABLE, 4096), (STACK, 4096)), capture_boundary_x87=True)
    totals = Counter()
    for row, wanted, found in zip(inputs, expected, data['cases'], strict=True):
        gp, flags, writes, banks = wanted
        actual = [[w['address'], w['before'], w['written']] for w in found['writes']]
        checks = {
            'resume': found['completed'] and found['id'] == row['id'] and found['stopped_at'] == row['entry']+5,
            'gp': gp == found['boundary_gp'],
            # TEST leaves AF undefined, also compare the captured bit here.
            'flags': flags == found['boundary_eflags'],
            'writes': writes == actual,
            'storage': {v['address']: v['after'] for v in found['banks']} == {a: b.hex() for a, b in banks.items()},
            'fp': (found['boundary_xmm'] == row['xmm'] and found['after_fp'] == row['before_fp']
                   and not found['boundary_x87']),
        }
        if not all(checks.values()):
            raise ValueError(f"{row['name']} {checks} flags {flags:x}/{found['boundary_eflags']:x} "
                             f"GP {gp}/{found['boundary_gp']} writes {len(writes)}/{len(actual)}")
        totals.update(samples=1, instructions=found['original_instructions'], writes=len(writes),
                      matched=gp[0], bank_bytes=8192, af_differences=int(flags != found['boundary_eflags']))
    if sha(xbe) != PIN:
        raise ValueError('TU1.5 image changed')
    return dict(image=PIN, sites=sites, totals=totals,
                sample_sha256=hashlib.sha256('\n'.join(samples).encode()).hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default='clang++')
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as folder:
        work = Path(folder)
        inc = work / 'slots_reference.inc'
        origin = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
        extract = [sys.executable, '-B', 'tools/extract_native_frame_tick_test.py', str(origin), str(inc)]
        sources = (FIXTURE, Path(__file__).resolve(), origin, *(ROOT / p for p in SOURCES),
                   ROOT / 'tests/native_tu15_frame_player_walk_cases.hpp',
                   ROOT / 'tools/extract_native_frame_tick_test.py',
                   ROOT / 'src/physics/runtime/native_tu15_frame_player_walk.hpp',
                   ROOT / 'src/physics/runtime/native_tu15_frame_player_walk_kernel.hpp')
        pins = {str(p.relative_to(ROOT)): sha(p) for p in sources}
        subprocess.run(extract, cwd=ROOT, check=True)
        flags = ['-O1', '-fsanitize=address,undefined', '-fno-sanitize-recover=all'] if args.sanitizers else ['-O2']
        command = [args.compiler, '-std=c++20', '-pthread', '-fno-fast-math', '-ffp-contract=off', *flags,
                   '-Iinclude', '-Isrc', '-I'+str(work), str(FIXTURE), *SOURCES, '-o', str(work/'player')]
        subprocess.run(command, cwd=ROOT, check=True)
        run = subprocess.run([work/'player', 'player-samples'], text=True, capture_output=True)
        print(run.stderr, file=sys.stderr)
        run.check_returncode()
        result = validate(args.xbe, run.stdout.splitlines(), work)
        if any(sha(ROOT / p) != h for p, h in pins.items()):
            raise ValueError('Source changed during player validation')
        args.report.write_text(json.dumps(dict(passed=True, command=command, extract=extract,
                                               original=sha(inc), sources=pins, controls=run.stderr,
                                               physical=result, retained_large_artifacts=[]), indent=2)+'\n')
        print(result['totals'])


if __name__ == '__main__':
    main()
