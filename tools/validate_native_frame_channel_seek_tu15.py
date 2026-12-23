#!/usr/bin/env python3
"""Compare the 1CEBD0 seek through 1CE950's first animation event with unchanged TU1.5 instructions."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import re
import subprocess
import sys
import tempfile

import native_frame_misc_replacements as frame_misc
from validate_native_object_scalar_transfer_tu15 import ROOT, STATS, UNITS, Xbe, sha
from validate_native_tu15_prt_helpers import PIN, physical_original

TEST = 'tests/native_tu15_frame_channel_seek_tests.cpp'
CALLER = 'src/rendering/renderer/source_scene_device_constructor_tu15_generated.cpp'
CALLEE = 'src/physics/physics_live_support_tu15_generated.cpp'
REGIONS = ((0x46a000, 4096), (0x4f0000, 4096), (0x51d000, 4096), (0x61000000, 8192), (0x62000000, 8192))
SOURCES = (CALLER, CALLEE, TEST, *UNITS[:3], 'tests/native_tu15_motion_transfer_common.hpp',
           'src/runtime/source_runtime_write_protection.inc', 'include/halo2/source_runtime_write_protection.hpp',
           'src/physics/physics_live_world_tu15.cpp', 'cmake/PhysicsLiveWorldTu15.cmake', 'tools/validate_native_frame_channel_seek_tu15.py',
           'src/physics/native_tu15_frame_tick.cpp', 'tools/native_frame_misc_replacements.py', 'src/gameplay/native_tu15_small_queries_common.hpp',
           *(f'src/gameplay/animation/native_tu15_{p}.hpp' for p in ('channel_seek', 'channel_seek_systems',
             'channel_advance', 'channel_advance_systems', 'frame_channel_seek', 'frame_channel_seek_entry',
             'frame_channel_seek_kernel')),
           *(f'src/physics/runtime/{p}.hpp' for p in ('native_tu15_object_tick', 'native_tu15_frame_live_state',
             'native_tu15_frame_descriptor_nodes', 'native_tu15_node_descriptor_lookup',
             'native_tu15_node_resource', 'native_tu15_node_resource_lifecycle', 'native_tu15_motion_transfer_policy',
             'native_tu15_required_owner_policy', 'physics_contact_runtime_internal', 'physics_world_runtime_internal')))


def bindings(scratch):
    caller, callee = ((ROOT / path).read_text() for path in (CALLER, CALLEE))
    if not frame_misc.admitted(caller, '1cebd0') or not frame_misc.admitted(callee, '1ce950'):
        raise ValueError('Unexpected TU1.5 animation bodies')
    world = (ROOT / 'src/physics/physics_live_world_tu15.cpp').read_text()
    entry = (ROOT / 'src/physics/native_tu15_frame_tick.cpp').read_text()
    if (sha(ROOT / CALLEE) not in (ROOT / 'cmake/PhysicsLiveWorldTu15.cmake').read_text()
            or world.count('channel_seek.emplace(frame,active,*this,native_frame_channel_seek::enter);') != 1
            or entry.count('a, live::run_1cee60, live::run_1e3150, live::run_1cf700,') != 1
            or entry.count('live::run_1d3660, live::run_b8780, live::run_1ce810);') != 1):
        raise ValueError('Missing direct seek entry')
    children = scratch / 'channel_children.inc'
    sign = re.search(r'\nstd::uint32_t sign_extend\(std::uint32_t x,unsigned n\) \{.*?\n\}', callee, re.S)
    if not sign:
        raise ValueError('Missing sign extension')
    resource = scratch / 'resource_child.inc'
    resource.write_text(frame_misc.body(callee, '1e5af0')[0] + '\n')
    children.write_text(sign[0] + '\n' + '\n'.join(frame_misc.body(callee, k)[0]
                        for k in ('1e5c80', '1e3150', '1cee60')) + '\n')
    return {'resource': sha(resource), 'children': sha(children), 'caller': frame_misc.OWNERS['1cebd0']['pin'],
            'callee': frame_misc.OWNERS['1ce950']['pin']}


def cases(image, scratch):
    rows = []
    rng = random.Random(0x1cec4a)
    fractions = (0, 0x80000000, 0x3f800000, 0xbf800000, 0x3f000000, 0x3fc00000, 0x7f800000,
                 0xff800000, 0x7fc00111, 0x7f800222, 1, 0x80000001, 0x3f7fffff, 0xffc00111)
    for n in range(144):
        banks = {base: bytearray(rng.randbytes(size)) for base, size in REGIONS}

        def put(address, value, size=4):
            for base, data in banks.items():
                if base <= address <= base + len(data) - size:
                    data[address-base:address-base+size] = value.to_bytes(size, 'little')
                    return
            raise ValueError(f'Unknown channel address {address:x}')

        top = 0x62000ff0 + (n % 20) * 4
        channel = 0x61000100 + (n % 4) * 32
        table, graph, table2, other, nodes = 0x61000200, 0x61000300, 0x61000400, 0x61000500, 0x61000800
        index = n % 5
        sub = 0xffff if n % 3 or n >= 112 else 0
        put(channel, 0x80100001)
        put(channel + 4, sub | (index << 16))
        put(channel + 0x1c, fractions[(n + 4) % len(fractions)])
        put(0x4f0414, table)
        put(table + 24, graph)
        put(table + 40, other)
        put(graph + 0x30, nodes)
        put(graph + 0x4c, 1)
        put(graph + 0x50, table2)
        put(table2 + 4, 0x81000002)
        put(other + 0x30, nodes)
        put(nodes + index * 0x6c + 0x14, (20, 1, 60, 32767, 0, 2, 9, 5)[(n // 14) % 8], 2)
        if n >= 112:
            put(nodes + index * 0x6c + 0x16, 0, 2)
            put(nodes + index * 0x6c + 0x30, 0xffffffff)
        put(0x51df20, 0x101 if n >= 112 else (0x100, 1, 0)[n % 3], 2)
        put(0x46a0ec, 0x3a83126f)
        put(top, 0x63000000)
        fraction, variant = fractions[n % len(fractions)], rng.getrandbits(32)
        put(top + 4, fraction)
        put(top + 8, variant)
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[4], gp[6] = top, channel
        rows.append(dict(id=n, name=f'channel-input-{n}', entry=0x1cebd0, gp=gp,
                         xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                         eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                         before_fp=[(0x7f, 0x27f, 0x37f)[n % 3] | ((n % 4) << 10),
                                    0x4100 | ((n % 8) << 11) | (n & 31),
                                    0x1f80 | (((n // 4) % 4) << 13) | (n & 63)],
                         live_x87=[], matrix=fraction, source=variant, max_steps=620, stop_before_entries=[0x1cf700],
                         banks=[dict(address=a, before=b.hex()) for a, b in banks.items()]))
    result, proof = physical_original(image, rows, scratch,
        entries=(0x1cebd0, 0x1ce950, 0x1cee60, 0x1e3150, 0x1e5c80, 0x1e5af0), regions=REGIONS,
        trace_calls=[dict(entry=0x1ce950, arguments=5, gp=True, xmm=True)], trace_extended=True,
        preserve_x87_prefix=True, capture_boundary_x87=True)
    for row, end in zip(rows, result['cases'], strict=True):
        if (row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged']
                or end.get('stopped_at') != 0x1cf700 or len(end['calls']) != 1):
            raise ValueError('Incomplete animation event comparison')
        entry = end['calls'][0]
        if (entry['arguments'][0] != row['gp'][6] or entry['gp'][4] != row['gp'][4] - 24
                or end['boundary_gp'][4] != row['gp'][4] - 80):
            raise ValueError('Unexpected channel advance entry')
        row['arguments'] = entry['arguments']
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=end['writes'])
        for initial, measured in zip(row['banks'], end['banks'], strict=True):
            if initial['address'] != measured['address']:
                raise ValueError('Channel input bank moved')
            initial['after'] = measured['after']
    proof.update(scope='1CEBD0 through the 1CE950 call to 1CF700, stopping before the first event',
                 ordered_stores=sum(len(row['writes']) for row in rows))
    return rows, proof


def sources():
    return {name: sha(ROOT / name) for name in SOURCES}


def exercise(binary, fixture, env, report):
    expected = dict(comparisons=328, direct=144, callbacks=24, ordered=6304, physical=144, faults=48)
    counters = dict(calls=288, direct=168, resources=40, policy=56, inputs=8, writes=56, faults=152)
    report['results'] = {}
    for control in ('', 'REFERENCE_FRAME_CHANNEL_SEEK', 'REFERENCE_NATIVE_FRAME_TICK',
                    'REFERENCE_CHANNEL_SEEK', 'REFERENCE_CHANNEL_ADVANCE', 'VERIFY_CHANNEL_SEEK',
                    'VERIFY_CHANNEL_ADVANCE', 'REFERENCE_INSTRUCTION_CALLBACKS',
                    'REFERENCE_LITERAL_INSTRUCTIONS', 'INSTRUCTION_CENSUS'):
        options = {'HALO2_' + control: '1'} if control else {}
        result = subprocess.run([binary, fixture], env={**env, STATS: '1', **options}, text=True,
                                capture_output=True, timeout=90)
        if result.returncode != 0:
            raise RuntimeError(f'{control} comparison exited {result.returncode}\n{result.stderr}')
        values = json.loads(result.stdout)
        lines = re.findall(r'^Native channel seeks: (.+)$', result.stderr, re.MULTILINE)
        stats = [{k: int(v) for k, v in re.findall(r'(\w+)=(-?\d+)', line)} for line in lines]
        if values != {**expected, 'direct': 0 if control else 144, 'callbacks': 0 if control else 24} or stats != ([] if control else [counters]):
            raise ValueError(f'Unexpected {control} result {values}, {stats}')
        report['results'][control or 'direct'] = dict(comparison=values, counters=stats)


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
                      source_sha256=sources(), owners=bindings(scratch))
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
        raise RuntimeError('Channel fixture was retained')
    if args.report:
        args.report.parent.mkdir(exist_ok=True, parents=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report['results']['direct']))


if __name__ == '__main__':
    main()
