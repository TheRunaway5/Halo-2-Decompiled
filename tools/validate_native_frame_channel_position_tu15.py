#!/usr/bin/env python3
"""Compare one 1CE8D0/1CE810 descriptor resolution and the 1CEC60 event scan to TU1.5."""
import argparse
import json
import os
from pathlib import Path
import random
import re
import subprocess
import tempfile

import native_frame_misc_replacements as frame_misc
from validate_native_frame_channel_seek_tu15 import (
    CALLER, CALLEE, PIN, REGIONS, ROOT, SOURCES as SEEK_FILES, STATS, UNITS, Xbe,
    bindings, physical_original, sha,
)

TEST = 'tests/native_tu15_frame_channel_position_tests.cpp'
SOURCES = (*SEEK_FILES, TEST, 'tools/validate_native_frame_channel_position_tu15.py',
           'src/gameplay/animation/native_tu15_event_window.hpp',
           'src/gameplay/animation/native_tu15_event_window_systems.hpp',
           *(f'src/gameplay/units/native_tu15_animation_{name}.hpp' for name in
             ('fraction', 'fraction_systems', 'clamp', 'clamp_systems')),
           *(f'src/physics/runtime/native_tu15_frame_{name}.hpp' for name in
             ('channel_position', 'channel_position_kernel', 'descriptor_nodes_kernel', 'inputs')))
DISABLE = (
    'REFERENCE_FRAME_CHANNEL_POSITION', 'REFERENCE_ANIMATION_FRACTION',
    'VERIFY_ANIMATION_FRACTION', 'REFERENCE_ANIMATION_CLAMP',
    'VERIFY_ANIMATION_CLAMP', 'REFERENCE_EVENT_WINDOW',
    'VERIFY_EVENT_WINDOW', 'LIVE_DISPATCH_STATS',
    'REFERENCE_FRAME_DESCRIPTOR_NODES', 'REFERENCE_NODE_DESCRIPTOR_LOOKUP',
    'REFERENCE_NODE_RESOURCE_LIFECYCLE', 'REFERENCE_NODE_RESOURCE',
    'REFERENCE_SOURCE_CALL_WORD_STORES', 'REFERENCE_SCALAR_VECTOR_READS',
    'REFERENCE_DIRECT_WRITE_FUSION', 'REFERENCE_WARM_SCALAR_STORE',
    'REFERENCE_SCOPED_ACCESS', 'CENSUS_NATIVE_BRIDGES',
    'REFERENCE_WRITE_DISPATCH', 'REFERENCE_EMPTY_FP_TRANSFER',
    'REFERENCE_FRAME_WORDS', 'REFERENCE_SCALAR_STACK_POPS',
    'REFERENCE_SMALL_MEMORY_TRANSFERS', 'REFERENCE_LIVE_ENTRY_SCAN',
    'REFERENCE_PHYSICS_WORLD_LEAVES', 'VERIFY_PHYSICS_WORLD_LEAVES',
    'REFERENCE_NATIVE_FRAME_TICK', 'REFERENCE_OBJECT_MOTION_TAIL',
    'VERIFY_OBJECT_MOTION_TAIL', 'REFERENCE_INSTRUCTION_CALLBACKS',
    'REFERENCE_LITERAL_INSTRUCTIONS', 'INSTRUCTION_CENSUS',
)


def sources():
    return {name: sha(ROOT / name) for name in SOURCES}


def owners(scratch):
    result = bindings(scratch)
    for address, filename in (('1ce8d0', CALLER), ('1ce810', CALLEE), ('1cec60', CALLEE)):
        if not frame_misc.admitted((ROOT / filename).read_text(), address):
            raise ValueError(f'Unmatched TU1.5 animation body at {address}')
        result[address] = frame_misc.OWNERS[address]['pin']
    world = (ROOT / 'src/physics/physics_live_world_tu15.cpp').read_text()
    if world.count('channel_position.emplace(frame,active,*this);') != 1:
        raise ValueError('Missing World channel position owner')
    return result


def cases(image, scratch):
    rng = random.Random(0x1ce8d0)
    rows = []
    fractions = (0, 0x80000000, 0x3f800000, 0xbf800000, 0x3f000000, 0x3fc00000,
                 0x7f800000, 0xff800000, 0x7fc00111, 0x7f800222, 1, 0x80000001,
                 0x3f7fffff, 0xffc00111, 0x42200000, 0x3e000000)
    for n in range(128):
        banks = {base: bytearray(rng.randbytes(size)) for base, size in REGIONS}

        def put(address, value, size=4):
            for base, data in banks.items():
                if base <= address <= base + len(data) - size:
                    data[address-base:address-base+size] = value.to_bytes(size, 'little')
                    return
            raise ValueError(f'Unknown position field {address:x}')

        top = 0x62000ff0 + (n % 20) * 4
        channel = 0x61000100 + (n % 4) * 32
        table, graph, nodes = 0x61000200, 0x61000300, 0x61000800
        index = n % 5
        put(channel, 0x80100001)
        put(channel + 4, 0xffff | (index << 16))
        put(channel + 0x1c, fractions[(n + 4) % 16])
        put(channel + 0x18, (0, 0x3f800000, 0xbf800000, 0x7fc01234)[(n // 2) % 4])
        put(channel + 0x11, (0, 0, 9, 0)[(n // 2) % 4], 1)
        put(channel + 0x12, (n // 2) % 4 != 0, 1)
        put(0x4f0414, table)
        put(table + 24, graph)
        put(graph + 0x30, nodes)
        node = nodes + index * 0x6c
        put(node + 0x14, (20, 1, 60, 32767, 0, 2, 9, 5)[(n // 4) % 8], 2)
        put(node + 0x16, 0, 2)
        put(node + 0x30, 0xffffffff)
        if n % 8 >= 6:
            successor = nodes + 6 * 0x6c
            put(node + 0x32, 6, 2)
            put(successor + 0x16, 0, 2)
            put(successor + 0x30, 0xffffffff)
        events = 0x61000e00
        put(node + 0x4c, (0, 1, 3, 4, 5, 7, 8, 13)[(n // 2) % 8])
        put(node + 0x50, events)
        for i in range(13):
            put(events + i * 4, ((i * 11) & 255) | ((i % 6) << 16))
        put(0x51df20, (0x101, 0x100, 1, 0x101)[(n // 2) % 4], 2)
        put(0x51df54, 0x61000c00)
        put(0x61000c04, 0x3d088889)
        for address in (0x46a0d0, 0x46a0ec, 0x46a20c):
            put(address, int.from_bytes(image.read(address, 4), 'little'))

        entry = (0x1ce8d0, 0x1ce810)[n % 2]
        fraction, variant = fractions[(n // 2) % 16], rng.getrandbits(32)
        put(top, 0x63000000)
        put(top + 4, fraction)
        put(top + 8, variant)
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[4], gp[6 if entry == 0x1ce8d0 else 0] = top, channel
        rows.append(dict(id=n, name=f'position-{n}', entry=entry, gp=gp,
                         xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in gp],
                         eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                         before_fp=[(0x7f, 0x27f, 0x37f)[n % 3] | ((n % 4) << 10),
                                    0x4100 | ((n % 8) << 11) | (n & 31),
                                    0x1f80 | (((n // 4) % 4) << 13) | (n & 63)],
                         live_x87=[], matrix=fraction, source=variant, max_steps=4096,
                         return_pc=0x63000000, stop_before_entries=[0x63000000],
                         banks=[dict(address=a, before=b.hex()) for a, b in banks.items()]))
    result, proof = physical_original(image, rows, scratch,
        entries=(0x1ce8d0, 0x1ce810, 0x1cec60, 0x1e3150, 0x1e5c80, 0x1e5af0), regions=REGIONS,
        trace_extended=True, preserve_x87_prefix=True, capture_boundary_x87=True)
    for row, end in zip(rows, result['cases'], strict=True):
        if (row['id'] != end['id'] or not end['completed'] or end['stopped_at'] != row['return_pc']
                or end['boundary_gp'][4] != row['gp'][4] + 8 or not end['live_x87_unchanged']):
            raise ValueError('Incomplete original position return')
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=end['writes'])
        for initial, measured in zip(row['banks'], end['banks'], strict=True):
            if initial['address'] != measured['address']:
                raise ValueError('Position input moved')
            initial['after'] = measured['after']
    proof.update(ordered_stores=sum(len(row['writes']) for row in rows))
    return rows, proof


def exercise(binary, fixture, env, report):
    active = dict(comparisons=488, errors=64, fraction=72, clamp=72, requests=352, reuses=208, stores=4394)
    checked = dict(comparisons=128, errors=0, fraction=0, clamp=0, requests=0, reuses=0, stores=0)
    totals = dict(calls=608, positions=72, clamps=72, policy=288, inputs=56, descriptor=64,
                  writes=56, requests=352, reuses=208, stores=4394, faults=8)
    report['results'] = {}
    for control in ('', *DISABLE):
        options = {'HALO2_' + control: '1'} if control else {}
        command = [binary, fixture] + (['disabled'] if control else [])
        run = subprocess.run(command, env={**env, STATS: '1', **options}, capture_output=True,
                             text=True, timeout=90)
        if run.returncode:
            raise RuntimeError(f'{control} animation comparison exited {run.returncode}\n{run.stderr}')
        values = json.loads(run.stdout)
        lines = re.findall(r'^Native animation positions: (.+)$', run.stderr, re.MULTILINE)
        counters = [{k: int(v) for k, v in re.findall(r'(\w+)=(-?\d+)', line)} for line in lines]
        if values != (checked if control else active) or counters != ([] if control else [totals]):
            raise ValueError(f'Unexpected {control} animation delivery {values}, {counters}')
        report['results'][control or 'direct'] = dict(comparison=values, counters=counters)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    if sha(args.xbe) != PIN:
        raise ValueError('Expected the English TU1.5 executable')
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as work:
        scratch = Path(work)
        report = dict(scratch=work, sanitizers=args.sanitizers, retained_large_artifacts=[], xbe_sha256=PIN,
                      source_sha256=sources(), owners=owners(scratch))
        rows, report['physical'] = cases(Xbe(args.xbe), scratch)
        binary, fixture = scratch / 'check', scratch / 'cases.json'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler, '-std=c++20', '-O1' if args.sanitizers else '-O2', '-fno-fast-math',
                   '-frounding-math', '-ffp-contract=off', '-ffunction-sections', '-fdata-sections',
                   '-Wl,--gc-sections', '-pthread', '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'),
                   '-I' + str(scratch), *(str(ROOT / path) for path in (TEST, *UNITS[:3])), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'))
        subprocess.run(command, check=True, timeout=360)
        report['compiler_command'] = command
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
        exercise(binary, fixture, env, report)
        if sources() != report['source_sha256'] or sha(args.xbe) != PIN:
            raise ValueError('Inputs changed during comparison')
    report['passed'] = not scratch.exists()
    if not report['passed']:
        raise RuntimeError('Position fixture was retained')
    if args.report:
        args.report.parent.mkdir(exist_ok=True, parents=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report['results']['direct']))


if __name__ == '__main__':
    main()
