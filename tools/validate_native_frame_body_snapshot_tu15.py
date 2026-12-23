#!/usr/bin/env python3
"""Compare the admitted 1D71E8 call through 1D7260 and 1D8B20 with the TU1.5 image."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import re
import subprocess
import tempfile

import native_body_motion_snapshot_replacements as snapshot
import native_object_component_tick_replacements as tick
from validate_native_object_scalar_transfer_tu15 import ROOT, STATS, UNITS, Xbe, sha
from validate_native_tu15_prt_helpers import PIN, physical_original
from validate_native_motion_position_tu15 import LIVE, WORLD, DISPATCHER

TEST = 'tests/native_tu15_frame_body_snapshot_tests.cpp'
PARENT = 'src/physics/runtime/native_tu15_object_component_tick.hpp'
REGIONS = ((0x474000, 4096), (0x61000000, 8192), (0x62000000, 8192))
SOURCES = (LIVE, WORLD, PARENT, TEST, DISPATCHER, *UNITS[:3], 'tests/native_tu15_motion_transfer_common.hpp',
           'src/runtime/source_runtime_write_protection.inc', 'include/halo2/source_runtime_write_protection.hpp',
           'src/physics/physics_live_entries_tu15.hpp', 'tools/validate_native_frame_body_snapshot_tu15.py',
           'tools/validate_native_tu15_prt_helpers.py', 'tools/native_body_motion_snapshot_replacements.py',
           'tools/native_object_component_tick_replacements.py',
           *(f'src/physics/runtime/{p}.hpp' for p in ('native_tu15_frame_body_snapshot',
             'native_tu15_frame_body_snapshot_kernel', 'native_tu15_motion_transfer_policy',
             'native_tu15_required_owner_policy', 'native_tu15_component_body_position_frame',
             'native_tu15_world_leaves', 'native_tu15_world_leaves_systems',
             'physics_contact_runtime_internal', 'physics_world_runtime_internal')))


def bindings(directory):
    canonical = (ROOT / WORLD).read_text()
    live = (ROOT / LIVE).read_text()
    entries = (ROOT / 'src/physics/physics_live_entries_tu15.hpp').read_text()
    if ('{0x1d7260u,0x1d29a0u,Module::World},' not in entries
            or 'native_object_component_tick::bridge(s, dispatch, run_fa430)' not in tick.replace_object_component_tick(live)
            or not snapshot.admitted(canonical)):
        raise ValueError('Missing TU1.5 component snapshot route')
    world = (ROOT / DISPATCHER).read_text()
    if world.count('body_snapshot.emplace(frame,active,*this);') != 1:
        raise ValueError('Missing snapshot admission from World')
    caller = (ROOT / PARENT).read_text()
    anchor = '    bool publish_body_and_check_island() {\n'
    start = caller.index(anchor) + len(anchor)
    block = caller[start:caller.index('        reg(ecx)=load(0x1d71f0u', start)]
    if block.count('native_frame_body_snapshot::publish(') != 1 or block.count('call(0x1d71ebu,0x1d71f0u,0x1d7260u);') != 1:
        raise ValueError('Missing 1D71EB caller')
    (directory / 'snapshot_tick.inc').write_text(caller.replace('    void update() {',
        '    void snapshot_slice() {\n' + block + '    }\n    void update() {', 1))
    bound, installed = snapshot.install(canonical, canonical)
    bound, positions = snapshot.install_position_frames(canonical, bound)
    if installed != ['1d7260'] or '1d8b20' not in positions:
        raise ValueError('Missing prepared world bodies')
    body = snapshot.body(bound, '1d29a0')[0]
    position = snapshot.body(bound, '1d4260')[0]
    observations = canonical[canonical.index('struct ObservedWorldState :'):
                             canonical.index('// END authenticated physics world observation')]
    used = set(int(x, 16) for x in re.findall(r'selected\(0x([0-9a-f]+)u,s\.image\)', body + position))
    mapping = snapshot.mapping(canonical)
    resolver = ''.join(f'case 0x{k:x}u:return 0x{mapping[k]:x}u;\n' for k in sorted(used))
    (directory / 'snapshot_owner.inc').write_text(observations +
        '\nstatic Word selected(Word pc,SourcePhysicsContactImage) {switch(pc){\n' + resolver +
        '} throw std::runtime_error("unknown operand");}\n' +
        'static void run_1d42d0(ObservedWorldState &) {throw std::runtime_error("composed child");}\n' +
        position + '\n' + snapshot.reference(snapshot.body(canonical, snapshot.NAME)) + '\n' + body + '\n')
    return {name: hashlib.sha256(text.encode()).hexdigest()
            for name, text in [('caller', block), ('snapshot', body), ('position', position)]}


def cases(image, scratch):
    rows = []
    rng = random.Random(0x1d71eb)
    for n in range(96):
        banks = {base: bytearray(rng.randbytes(size)) for base, size in REGIONS}

        def put(address, value, size=4):
            for base, data in banks.items():
                if base <= address <= base + len(data) - size:
                    data[address-base:address-base+size] = value.to_bytes(size, 'little')
                    return
            raise ValueError('Bad motion fixture address')

        component, table, body, motion = 0x61000100, 0x61000400, 0x61000900, 0x61001000
        zero = 0x61001700
        top = 0x62000ff0 + (n % 20) * 4
        index = n % 9
        # The physical runner installs its sentinel and two arguments at entry.
        # Match those bytes before comparing the complete stack after return.
        put(top, 0x63000000)
        put(top + 4, 0)
        put(top + 8, 0)
        put(component + 4, rng.getrandbits(32) & ~64)
        put(component + 0x70, table)
        put(component + 0x74, index + 1)
        put(table + index*96 + 64, body)
        put(body + 0x3c, motion)
        stationary = n % 3 == 0
        put(body + 0x40, (n % 255) + 1 if stationary else 0, 1)
        put(0x474d04, zero if stationary or n % 2 else 0x71230000)
        put(motion + 0xb4, (0x80000000, 0x7fa12345, 0x00000001, 0xff800000)[n % 4])
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[3], gp[4], gp[5], gp[7] = index * 96, top, index, component
        rows.append(dict(id=n, name=f'body-snapshot-{n}', entry=0x1d71e8, gp=gp, stationary=stationary,
                         xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                         eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                         before_fp=[(0x7f, 0x27f, 0x37f)[n % 3] | ((n % 4) << 10),
                                    0x4100 | ((n % 8) << 11) | (n & 31),
                                    0x1f80 | (((n // 4) % 4) << 13) | (n & 63)],
                         live_x87=[], matrix=0, source=0, max_steps=150, stop_before_entries=[0x1d71f0],
                         banks=[dict(address=a, before=b.hex()) for a, b in banks.items()]))
    points = (0x1d71eb, 0x1d7260, 0x1d8b20)
    result, proof = physical_original(image, rows, scratch, entries=(0x1d6fb0, 0x1d7260, 0x1d8b20),
        regions=REGIONS, trace_calls=[dict(entry=pc, arguments=int(pc == 0x1d7260), gp=True, xmm=True) for pc in points],
        trace_extended=True, preserve_x87_prefix=True, capture_boundary_x87=True)
    for row, end in zip(rows, result['cases'], strict=True):
        if (row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged']
                or end.get('stopped_at') != 0x1d71f0 or [c['entry'] for c in end['calls']] != list(points)):
            raise ValueError('Incomplete snapshot comparison')
        _, entry, position = end['calls']
        if (entry['arguments'] != [row['gp'][7]] or entry['gp'][0] != row['gp'][5]
                or entry['gp'][4] != row['gp'][4] - 8 or position['gp'][1] != row['gp'][7]
                or end['boundary_gp'][4] != row['gp'][4] or len(end['writes']) != (21 if row['stationary'] else 25)):
            raise ValueError('Snapshot ABI changed')
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=end['writes'])
        for initial, measured in zip(row['banks'], end['banks'], strict=True):
            if initial['address'] != measured['address']:
                raise ValueError('Snapshot bank moved')
            initial['after'] = measured['after']
    proof.update(scope='1D71E8 to 1D71F0 with 1D7260 and direct-position 1D8B20',
                 ordered_stores=sum(len(row['writes']) for row in rows))
    return rows, proof


def sources():
    return {name: sha(ROOT / name) for name in SOURCES}


def exercise(binary, fixture, env, report):
    expected = dict(comparisons=303, composed=9, direct=96, interrupted=72, ordered=2272, physical=96)
    counters = dict(calls=294, moving=64, fixed=32, stores=2272, policy=63, composed=9, inputs=18, alias=18, outputs=90)
    report['results'] = {}
    for control in ('', 'REFERENCE_FRAME_BODY_SNAPSHOT', 'REFERENCE_NATIVE_FRAME_TICK',
                    'REFERENCE_PHYSICS_WORLD_LEAVES', 'REFERENCE_OBJECT_TICK',
                    'REFERENCE_OBJECT_COMPONENT_TICK', 'VERIFY_OBJECT_TICK', 'VERIFY_PHYSICS_WORLD_LEAVES',
                    'REFERENCE_INSTRUCTION_CALLBACKS', 'REFERENCE_LITERAL_INSTRUCTIONS', 'INSTRUCTION_CENSUS'):
        options = {'HALO2_' + control: '1'} if control else {}
        result = subprocess.run([binary, fixture], env={**env, STATS: '1', **options}, text=True,
                                capture_output=True, timeout=90)
        if result.returncode != 0:
            raise RuntimeError(f'{control} comparison exited {result.returncode}\n{result.stderr}')
        values = json.loads(result.stdout)
        lines = re.findall(r'^Native body snapshot: (.+)$', result.stderr, re.MULTILINE)
        stats = [{k: int(v) for k, v in re.findall(r'(\w+)=(-?\d+)', line)} for line in lines]
        if values != {**expected, 'direct': 0 if control else 96} or stats != ([] if control else [counters]):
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
        raise RuntimeError('Snapshot fixture was retained')
    if args.report:
        args.report.parent.mkdir(exist_ok=True, parents=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report['results']['direct']))


if __name__ == '__main__':
    main()
