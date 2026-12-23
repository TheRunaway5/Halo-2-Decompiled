#!/usr/bin/env python3
"""Compare typed particle curves and flock properties to TU1.5 on x86.

Run with tools/run_test.py and the project's Python environment. This uses
the Linux i386 runner, so it checks host instruction behavior. Only the
tested two bodies execute. All input banks and code images are temporary.
"""
import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import random
import re
import struct
import subprocess
import tempfile

import oracle_vehicle_motion_math_hardware_20261011 as original

ROOT = Path(__file__).resolve().parents[1]
CODE = {
    'src/physics/physics_live_support_tu15_generated.cpp': (0x13DE70, 0x13E5EE),
    'src/rendering/effects/source_effect_particle_frame_tu15_generated.cpp': (0x24FFE0, 0x250082),
}
HOST = 'tools/particle_curve_hardware_tu15.cpp'
STORAGE = ('src/runtime/source_runtime_memory.cpp', 'src/runtime/source_runtime_host_physical_memory.cpp',
           'src/runtime/source_runtime_snapshot_bytes.cpp', 'src/assets/cache_file_snapshot.cpp')
FIELDS = ('tests/native_tu15_particle_curve_fixture.hpp', 'src/rendering/effects/native_tu15_particle_curve.hpp',
          'src/rendering/effects/native_tu15_particle_property.hpp',
          'src/rendering/effects/native_tu15_particle_curve_kernel.hpp',
          'src/rendering/effects/native_tu15_particle_swarm_step_flocking.hpp')
SEED = 0x250004
MEMORY, STACK, RETURN = 0x1020000, 0x1060000, 0x100F000
# Use the real jump table. Kinds 2, 3, 9 and 10 can transfer to other owners.
KINDS = (0, 1, 4, 5, 6, 7, 8)
MODES = (0xFFFF0000, 0x00020001, 0xFFFE0002, 0x00020002, 0x00020003)
VALUES = (0, 0x80000000, 0x7F800000, 0xFF800000, 0x3E800000, 0x3F000000, 0x3F800000, 0xBF800000,
          0x40000000, 0xBE800000, 1, 0x80000001, 0x007FFFFF, 0x807FFFFF, 0x00800000, 0x7F7FFFFF,
          0x7FC04832, 0xFFC03338, 0x7F800001, 0xFF846638)
OUTPUT_SIZE = 8 * 4 + 8 * 16 + 7 * 4 + 1024 + 256


def instruction_map():
    result = {}
    for path, (first, last) in CODE.items():
        pcs = re.findall(r'services.instruction\(0x([a-f0-9]+)u\)', (ROOT / path).read_text())
        for pc in map(lambda word: int(word, 16), pcs):
            if first <= pc <= last:
                result[f'{pc:08x}'] = pc
        if f'{first:08x}' not in result:
            raise ValueError(f'Missing original entry {first:x} in {path}')
    return dict(address_map={}, entries={'0024ffe0': 0x24FFE0}, instruction_map=result)


def inputs(count, targets):
    rng = random.Random(SEED)
    stream = bytearray(struct.pack('<I', count) + targets)
    cases = []
    for i in range(count):
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[3], gp[4], gp[6] = MEMORY + 0x200, STACK + 128 + 4 * (i % 16), MEMORY + 0x80
        xmm = [rng.getrandbits(128) for _ in range(8)]
        flags = 0x202 | (rng.getrandbits(32) & 0x8D5)
        control = 0x37F | ((i % 4) << 10)
        mxcsr = 0x1F80 | (((i // 4) % 4) << 13) | (0x40 if i & 16 else 0) | (0x8000 if i & 32 else 0)
        entry = dict(gp=gp, xmm=[f'{x:032x}' for x in xmm], eflags=flags, x87_control_word=control,
                     mxcsr=mxcsr, x87_status=0, x87_tag=65535, x87_values=[])
        frame = bytearray(rng.randbytes(256))
        struct.pack_into('<I', frame, gp[4] - STACK, RETURN)
        buf = bytearray(rng.randbytes(1024))
        length = 0 if i % 23 == 20 else 0x80000000 if i % 23 == 21 else 0x100
        attributes = ((i // 7) & 1) | ((i // 3) & 15) * 16
        struct.pack_into('<4I', buf, 0x80, 0x0001FFFF, MODES[i % len(MODES)], length, MEMORY + 0x100)
        struct.pack_into('<I', buf, 0x100, KINDS[i % len(KINDS)] | (attributes << 8))

        def word():
            if i % 9 == 0:
                return rng.getrandbits(32)
            if i % 9 in (1, 2, 3):
                return rng.choice(VALUES)
            return struct.unpack('<I', struct.pack('<f', rng.uniform(-2, 2)))[0]

        for offset in (*range(0x104, 0x1B4, 4), 0x1FC, 0x204, 0x208):
            struct.pack_into('<I', buf, offset, word())
        banks = [dict(address=MEMORY, hex=buf.hex()), dict(address=STACK, hex=frame.hex())]
        cases.append(dict(id=i + 1, entry=0x24FFE0, entry_abi=entry, exit_entry=RETURN, complete=True,
                          exit={'x87_values': []}, initial_banks=banks))
        stream += struct.pack('<8I', *gp)
        stream += b''.join(x.to_bytes(16, 'little') for x in xmm)
        stream += struct.pack('<III', flags, control, mxcsr) + buf + frame
    return cases, stream


def differences(data, row, *, extra_call=False):
    expected = row['exit']
    for n, (x, y) in enumerate(zip(struct.unpack_from('<8I', data), expected['gp'], strict=True)):
        if x != y:
            yield f'gp{n}', hex(x), hex(y)
    for n, y in enumerate(expected['xmm']):
        x = int.from_bytes(data[32 + 16 * n:48 + 16 * n], 'little')
        if x != int(y, 16):
            yield f'xmm{n}', f'{x:032x}', y
    flags, cw, mxcsr, status, depth, writes, pc = struct.unpack_from('<7I', data, 160)
    for field, x, y in (
        ('eflags', flags & 0x8D5, expected['eflags'] & 0x8D5),
        ('x87_control_word', cw, expected['x87_control_word']),
        ('mxcsr', mxcsr, expected['mxcsr']),
        ('x87_status', status & 0x3A3F, expected['x87_status'] & 0x3A3F),
        ('stores', writes, len(row['writes']) + int(extra_call)),
        ('last_pc', pc, row['instructions'][-1]),
    ):
        if x != y:
            yield field, hex(x), hex(y)
    if depth or expected['x87_tag'] != 0xFFFF:
        yield 'x87_depth', depth, hex(expected['x87_tag'])
    pos = 188
    for bank in row['final_banks']:
        dest = bytes.fromhex(bank['hex'])
        actual = data[pos:pos + len(dest)]
        if dest != actual:
            n = next(j for j, (x, y) in enumerate(zip(actual, dest, strict=True)) if x != y)
            yield f"bank_{bank['address'] + n:x}", actual[n:n + 4].hex(), dest[n:n + 4].hex()
        pos += len(dest)
    if pos != len(data):
        raise ValueError('Incomplete final memory banks')


def validate(work, count):
    if not __debug__ or original.sha(original.NEW_DEFAULT) != original.NEW_PIN:
        raise ValueError('The i386 oracle requires Python assertions and the pinned English TU1.5 image')
    image = original.Xbe(original.NEW_DEFAULT)
    if image.read(0x46A0D0, 4) != struct.pack('<f', 1.0):
        raise ValueError('Unexpected curve clamp constant')
    paired = instruction_map()
    cases, stream = inputs(count, image.read(0x13E5F4, 44))
    command = ['g++', '-std=c++20', '-O2', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
               '-pthread', '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
               '-Itests', '-Isrc', '-Iinclude', HOST, *STORAGE, '-o', str(work / 'probe')]
    subprocess.run(command, check=True, cwd=ROOT)
    samples, stats = {}, {}
    for path, args in (('curve', []), ('flock', ['--flock'])):
        run = subprocess.run([work / 'probe', *args], input=stream, cwd=work, capture_output=True, check=True,
                             env=dict(os.environ, HALO2_NATIVE_FRAME_TICK_STATS='1'))
        log = run.stderr.decode().strip()
        if (len(run.stdout) != OUTPUT_SIZE * count or f'calls={count} direct={count} ' not in log
                or not log.endswith(f' flock={count if path == "flock" else 0}')):
            raise ValueError(f'Expected {count} complete {path} calls, received {log!r}')
        samples[path], stats[path] = run.stdout, log
    hardware = original.execute({'image': '1.5', 'cases': cases}, paired, original.NEW_DEFAULT, work / 'i386')
    if hardware['unported_owner_capture_stubs'] or hardware['paired_instruction_bytes_changed']:
        raise ValueError('The original body must run to completion without substitutions')
    errors, sites, examples = Counter(), set(), []
    writes = 0
    for index, (case, row) in enumerate(zip(cases, hardware.pop('cases'), strict=True)):
        if row['id'] != case['id'] or row['exit_entry'] != RETURN:
            raise ValueError('Wrong case identity or exit')
        sites.update(row['instructions'])
        writes += len(row['writes'])
        for path, sample in samples.items():
            data = sample[OUTPUT_SIZE * index:OUTPUT_SIZE * (index + 1)]
            for field, actual, expected in differences(data, row, extra_call=path == 'flock'):
                errors[f'{path}.{field}'] += 1
                if len(examples) < 16:
                    examples.append(dict(id=row['id'], path=path, field=field, port=actual, original=expected))
    sources = [*CODE, *FIELDS, *STORAGE, HOST, str(Path(__file__).resolve().relative_to(ROOT))]
    return dict(**hardware, passed=not errors, cases=count, seed=SEED,
                compared='GP, flags 0x8D5, XMM0..7, MXCSR, x87 CW/status 0x3A3F, empty x87, return PC, '
                         'logical store count, complete stack and data banks',
                input_sha256=hashlib.sha256(stream).hexdigest(), writes=writes, grouped=stats['curve'],
                flock=stats['flock'], flock_caller_stores=count, comparisons=count * len(samples),
                source_sha256={p: original.sha(ROOT / p) for p in sources},
                body_pc_count=len(paired['instruction_map']), covered_pc_count=len(sites),
                compile=command[:-1] + ['$HALO2_TEST_SCRATCH/probe'], examples=examples,
                mismatch_counts=errors, retained_large_artifacts=[])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=1120)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    if not 14 <= args.cases <= 4096:
        parser.error('Choose 14 to 4096 cases')
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as temp:
        os.environ['TMPDIR'] = temp
        result = validate(Path(temp), args.cases)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(result, indent=2) + '\n')
    print(f"{result['comparisons']} comparisons, {result['writes']} original writes, "
          f"{sum(result['mismatch_counts'].values())} differences")
    return int(not result['passed'])


if __name__ == '__main__':
    raise SystemExit(main())
