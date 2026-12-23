#!/usr/bin/env python3
"""Validate the original wheel distance, stack effects and scalar consumer."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile

import native_frame_world_observed as observed
import validate_native_frame_wheel_children_tu15 as visits
from validate_native_frame_wheel_children_tu15 import (
    ROOT, STORAGE, PIN, Xbe, physical_original, sha, HEAP, RUNTIME, WORLD, TICK,
)

TEST = ROOT / 'tests/native_tu15_frame_wheel_distance_tests.cpp'
REGIONS = visits.REGIONS + ((0x455000, 4096), (0x474000, 4096), (0x4f5000, 0x4000))
CONTROLS = ('FRAME_WHEEL_DISTANCE', 'FRAME_WHEEL_CHILDREN', 'FRAME_VEHICLE_CONTACT',
            'FRAME_WORLD_OBSERVED', 'FRAME_WORLD_QUERIES', 'WORLD_OBJECT_BITMAP_SCAN',
            'WORLD_OBJECT_ROW_VECTOR', 'WORLD_OBJECT_DISTANCE', 'SCALAR_VECTOR_READS',
            'SCALAR_STACK_POPS', 'EMPTY_FP_TRANSFER', 'FRAME_WORDS', 'PHYSICS_WORLD_LEAVES')


def sources():
    files = [TEST, Path(__file__).resolve(), Path(visits.__file__), Path(observed.__file__),
             Path(observed.factory.__file__), Path(observed.queries.__file__),
             ROOT / 'src/physics/physics_live_world_tu15.cpp',
             ROOT / 'tools/oracle_native_campaign_screen_lifecycle_tu15.py',
             ROOT / 'include/halo2/physics_contact_runtime.hpp']
    files.extend(RUNTIME / f'native_tu15_{name}.hpp' for name in (
        'frame_world_queries_boundary', 'frame_world_observed', 'live_support_fp_scope'))
    return visits.sources() | {str(f.relative_to(ROOT)): sha(f) for f in files}


def install(work):
    visits.owners()
    text = WORLD.read_text()
    owner = observed.factory.body(text, '22c660')
    if observed.digest(owner) != observed.OWNERS['22c660'].canonical:
        raise ValueError('Unmatched World distance caller')
    hook = observed.bridge(text, '22c660')
    if 'nearest_player(canonical_branch)' not in hook:
        raise ValueError('Missing selected distance kernel')
    if ('{0x230f60u,0x22c660u,Module::World}' not in visits.ENTRIES.read_text() or
            'constexpr auto calls = ChildCalls::wheel;' not in TICK.read_text()):
        raise ValueError('Missing selected vehicle or World owner')
    selector = re.search(r'^std::uint32_t selected\(.*$', text, re.M)[0]
    if observed.digest(selector) != observed.factory.SELECTOR:
        raise ValueError('Unmatched World address selection')
    sign_extend = text[text.index('std::uint32_t sign_extend('):text.index('std::uint32_t selected(')]
    fixtures = [selector, observed.factory.branch(text), sign_extend]
    fixtures.append(text[text.index('struct ObservedWorldState :'):
                         text.index('// END authenticated physics world observation addresses')])
    fixtures.append(owner.replace('{\n', '{\n' + hook, 1))
    path = work / 'distance_world.inc'
    path.write_text('\n'.join(fixtures))
    return sha(path)


def cases(image):
    for i, row in enumerate(visits.cases()):
        banks = {b['address']: bytearray.fromhex(b['before']) for b in row['banks']}
        banks.update({address: bytearray(size) for address, size in REGIONS if address not in banks})

        def put(address, value, size=4):
            base = next(a for a, page in banks.items() if a <= address < a + len(page))
            struct.pack_into({1: '<B', 2: '<H', 4: '<I'}[size], banks[base], address-base, value)

        # Include sign, ties, opposite signs of zero, overflow, quiet and signalling
        # NaNs, and subnormals with the caller's real rounding and DAZ/FTZ controls.
        values = (0x3f800000, 0xc0200000, 0x3e800000, 0, 0x80000000, 1, 0x807fffff,
                  0x7fc01234, 0xff807328, 0x7f800000, 0xff800000, 0x7f7fffff)
        gp = row['gp']
        descriptor = gp[5]
        put(descriptor + 0x34, row['kind'])
        put(descriptor + 0x38, row['skip'], 1)
        for axis in range(3):
            put(descriptor + 0x1c + 4*axis, values[(i+axis) % len(values)])
        gp[0], gp[1], gp[3] = 0xffffffff, 0x120000 + i, 0x807000 + i
        table, bitmap, entries, stride = HEAP + 0x1500, HEAP + 0x1580, HEAP + 0x1600, 0x30
        count, mask = ((1, 1), (0, 0), (4, 0), (3, 1), (4, 8), (5, 0x1b), (32, 0x80000001),
                       (33, 1), (8, 0xff), (0xffffffff, 0), (1, 1), (2, 3))[i % 12]
        if i == 42:
            mask = 0xffffffff
        if i == 45:
            count = 0x80000000
        put(0x455dc4, int.from_bytes(image.read(0x455dc4, 4), 'little') if i % 7 else values[i % 12])
        put(0x474c24, 0x7f10, 2)
        put(0x4f54f4, table)
        put(table + 0x38, count)
        put(table + 0x24, stride)
        put(table + 0x44, entries)
        put(table + 0x48, bitmap)
        put(bitmap, mask)
        put(bitmap + 4, 1)
        for index in range(33):
            player = (index + i // 12) % 8
            if i % 12 == 10 or (i != 42 and index and (index + i) % 11 == 0):
                player = 0xffff
            elif (index + i) % 9 == 1:
                player = 0xfffe
            put(entries + index * stride + 40, player, 2)
        for player in (-2, *range(8)):
            for axis in range(3):
                put(0x4f655c + player * 0x358 + axis*4, values[(i//2+player+3*axis+1) % len(values)])
        for stop in (0x20fc0b, 0x20fc19, 0x20fc2a):
            yield dict(row, id=i*3 + (0x20fc0b, 0x20fc19, 0x20fc2a).index(stop),
                       name=f'distance-{i}-{stop:x}', entry=0x20fc01, stop=stop,
                       stop_before_entries=[stop], strict_writes=True, max_steps=2600,
                       eligible=count != 33, banks=[dict(address=k, before=data.hex()) for k,data in banks.items()])


def physical(xbe, work):
    if sha(xbe) != PIN:
        raise ValueError('Expected original Xbox TU1.5 image')
    image = Xbe(xbe)
    if (image.read(0x20fc01, 0x29).hex() !=
            '6a018d5d1ce8551302008b4d3433c08a4538f30f11442418508b44241851e88c000000f30f10442418' or
            hashlib.sha256(image.read(0x230f60, 0xd6)).hexdigest() !=
            'aec4134d0fa931346d9c23840446dbb951f0f4e2180cdbeacf5bfc8b490aa634' or
            image.read(0x231038,16) != bytes.fromhex('0b102300')*4):
        raise ValueError('Original caller or scan changed')
    rows = list(cases(image))
    original, proof = physical_original(image, rows, work,
        entries=(0x20fbb0, 0x230f60, 0x20fcb0, 0x22e1b0), regions=REGIONS,
        trace_calls=[dict(entry=0x230f60, arguments=1, gp=True)], capture_boundary_x87=True)
    stores = 0
    for row, end in zip(rows, original['cases'], strict=True):
        if (not end['completed'] or end['id'] != row['id'] or end['boundary_x87'] or
                end['stopped_at'] != row['stop'] or end['boundary_gp'][4] != row['gp'][4] or
                [c['arguments'] for c in end['calls']] != [[1]] or
                [w['instruction'] for w in end['writes'][:5]] != [0x20fc01,0x20fc06,0x230f68,0x230f69,0x230f6a]):
            raise ValueError(f'Incomplete original {row["name"]}')
        top = row['gp'][4]
        selectors = [r for r in end['reads'] if r['instruction'] == 0x231000]
        popped = [r for r in end['reads'] if 0x230f9c <= r['instruction'] <= 0x230f9f]
        if (end['calls'][0]['gp'][3] != row['gp'][5] + 0x1c or end['calls'][0]['gp'][4] != top - 8
                or any(r['bytes'] != 4 or r['address'] != top - 4 for r in selectors)
                or [(r['address'], r['bytes']) for r in popped] != [(top-n, 4) for n in (20,16,12,8)]):
            raise ValueError(f'Unexpected selector or return stack in {row["name"]}')
        count = len(selectors)
        row.update(players=count, final_gp=end['boundary_gp'], final_xmm=end['boundary_xmm'],
                   final_fp=end['after_fp'], final_eflags=end['boundary_eflags'],
                   writes=[[w[k] for k in ('instruction','address','before','written')] for w in end['writes']])
        stores += len(row['writes'])
    if max(r['players'] for r in rows) != 32:
        raise ValueError('No full-width bitmap case')
    proof.update(ordered_stores=stores, selector_reads=sum(r['players'] for r in rows),
                 direct=sum(r['eligible'] for r in rows),
                 direct_rows=sum(r['players'] for r in rows if r['eligible']),
                 cases_sha256=hashlib.sha256(json.dumps(rows,sort_keys=True).encode()).hexdigest())
    return rows, proof



def check(args, report, work):
    report['world_fixture'] = install(work)
    rows, proof = physical(args.xbe, work)
    report['physical'] = proof
    fixture, binary = work / 'cases.json', work / 'check'
    fixture.write_text(json.dumps(rows, separators=(',', ':')))
    cmd = [args.compiler, '-std=c++20', '-DHALO2_NATIVE_FRAME_TICK=1', '-DNDEBUG',
           '-O1' if args.sanitizers else '-O3', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
           '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread', '-Wno-ignored-attributes',
           '-I'+str(work), '-I'+str(ROOT/'include'), '-I'+str(ROOT/'src'), '-I'+str(ROOT/'tests'),
           str(TEST), *map(str, STORAGE), '-o', str(binary)]
    if args.sanitizers:
        report['traced_window_sha256'] = visits.instrument(work)
        cmd += ['-DWHEEL_DIRECT_TRACE=1', '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                '-fno-omit-frame-pointer', '-no-pie', '-fno-pie']
    report['command'] = cmd
    subprocess.run(cmd, check=True, timeout=480)
    base = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
    base['HALO2_NATIVE_FRAME_TICK_STATS'] = '1'
    for control in ('', *CONTROLS, 'VERIFY_PHYSICS_WORLD_LEAVES'):
        env = dict(base)
        if control:
            key = ('HALO2_' if control.startswith('VERIFY_') else 'HALO2_REFERENCE_') + control
            env[key] = '1'
        measure = args.benchmark is not None and not control
        run = ['taskset', '-c', str(args.benchmark)] if measure else []
        run.extend([str(binary), str(fixture), '0' if control else '1'])
        if measure:
            run.append('cost')
        p = subprocess.run(run, env=env, timeout=240, capture_output=True, text=True)
        if p.returncode:
            raise RuntimeError(f'Wheel distance {control or "direct"} failed ({p.returncode}) {p.stderr[-2000:]}')
        counts = json.loads(p.stdout)
        timing = counts.pop('timing')
        expected = 0 if control else proof['direct']
        if (counts['distance_direct'] != expected or counts['distance_calls'] != (0 if control else len(rows))
                or counts['distance_rows'] != (0 if control else proof['direct_rows'])
                or counts['checked'] + counts['distance_direct'] != len(rows)
                or counts['physical'] != len(rows) * (1 if control else 2)):
            raise ValueError('Wrong activation or physical count')
        if (counts['parents'] + counts['refused'] != (0 if control == 'FRAME_VEHICLE_CONTACT' else 12)
                or counts['refused'] != (12 if control == 'SCALAR_VECTOR_READS' else 0)):
            raise ValueError('Missing enclosing wheel transfer')
        if not control:
            if any(counts[k] != proof['ordered_stores'] for k in ('guarded', 'interrupted', 'stores')):
                raise ValueError('Guard or observer coverage is incomplete')
            if not counts['callbacks'] or not counts['direct_visits'] or not counts['distance_rows']:
                raise ValueError('Missing direct, consumer or callback case')
            if args.sanitizers and counts['direct_stores'] != expected * 5:
                raise ValueError('Direct stores were not traced')
        report['controls'][control or 'direct'] = counts
        if measure:
            if set(timing) != {'0', '3', '15', '18', '21', '24'}:
                raise ValueError('Timing cases missing')
            report['cost'] = dict(cpu=args.benchmark, clock='CLOCK_THREAD_CPUTIME_ID',
                scope='20FC01 to 20FC0B only, minimal World caller. Alternating 700 calls per batch. '
                      'Concurrent system activity. No frame or live estimate.',
                samples={key: dict(**visits.analyze(values), players=rows[int(key)]['players'],
                                   eligible=rows[int(key)]['eligible']) for key, values in timing.items()})
    if report['sources'] != sources():
        raise ValueError('Wheel distance sources changed during comparison')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--benchmark', nargs='?', type=int, const=4, metavar='CPU')
    args = parser.parse_args()
    if args.benchmark is not None and args.sanitizers:
        parser.error('Run timing separately from the instrumented sanitizer build')
    report = dict(scope='TU1.5 20FC01 through 20FC0B, 20FC19 and 20FC2A on physical i386. '
                        'Both enclosing wheel routes, checked host comparison, interruptions, changed selector and saved energy.',
                  sources=sources(), xbe=sha(args.xbe), passed=False, sanitized=args.sanitizers,
                  retained_large_artifacts=[], controls={})
    args.report.parent.mkdir(parents=True, exist_ok=True)
    try:
        with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as directory:
            check(args, report, Path(directory))
        report['passed'] = True
        print(json.dumps(report['controls']['direct']))
    finally:
        args.report.write_text(json.dumps(report, indent=2)+'\n')


if __name__ == '__main__':
    main()
