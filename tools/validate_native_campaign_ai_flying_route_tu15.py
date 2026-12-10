#!/usr/bin/env python3
"""Observe original flying-route construction through the live movement call."""

import argparse
import copy
import hashlib
import json
import os
from pathlib import Path
import shlex
import struct
import subprocess
import sys

import validate_native_campaign_ai_floor_probe_tu15 as floor
import validate_native_campaign_ai_flying_publication_tu15 as flying
import validate_native_campaign_ai_physics_origin_tu15 as physics_origin


TRAVERSE, RAY, ROOT_OBJECT = 0x2A7A60, 0x16C620, 0xBCFB0
NAVIGATION_ROUTE, LOCAL_WORKSPACE = 0x2A7E00, 0x2A78A0
GEOMETRY_DELTA = 0x80000
ROOT = flying.ROOT
CLUSTER_SOURCE = 'src/campaign/ai/native_campaign_ai_candidate_collection_tu15.cpp'


def geometry(row, seed, navigation, destinations=False):
    p = flying.publication
    data = bytearray.fromhex(next(bank['before'] for bank in seed['banks'] if bank['address'] == p.BASE))
    # Relocate the fixture's aligned pointers to keep its original BSP and
    # cluster fields disjoint from the publication and workspace banks.
    for offset in range(0, len(data), 4):
        value, = struct.unpack_from('<I', data, offset)
        if p.BASE <= value < p.BASE + len(data):
            struct.pack_into('<I', data, offset, value+GEOMETRY_DELTA)
    struct.pack_into('<I', data, floor.SCENE-p.BASE+0xC4, int(navigation))
    if destinations:
        resource, = struct.unpack_from('<I', data, floor.SCENE-p.BASE+0xC8)
        struct.pack_into('<I', data, resource-p.BASE-GEOMETRY_DELTA+0x6C, 1)
    row['banks'].append(dict(address=p.BASE+GEOMETRY_DELTA, before=data.hex()))
    incoming = {0x4ECC1C: struct.pack('<I', p.search.SCEN)}
    for bank in seed['banks']:
        address = bank['address']
        if address in (p.BASE, floor.STACK, 0x46A000, 0x45695C):
            continue
        data = bytes.fromhex(bank['before'])
        if address in (0x4EABB0, 0x4ECC10, 0x4ECC18, 0x4F9B50):
            data = struct.pack('<I', int.from_bytes(data, 'little')+GEOMETRY_DELTA)
        incoming[address] = data
    merged = []
    for bank in row['banks']:
        address = bank['address']
        if address in (0x4EAB00, 0x4F3C00):
            data = bytearray.fromhex(bank['before'])
            contained = (0x4EABB0, 0x4EABC8) if address == 0x4EAB00 else (0x4F3CE0,)
            for key in contained:
                raw = incoming.pop(key)
                offset = key-address
                data[offset:offset+len(raw)] = raw
            bank['before'] = data.hex()
        if address not in incoming:
            merged.append(bank)
    merged.extend(dict(address=address, before=raw.hex()) for address, raw in incoming.items())
    row['banks'] = sorted(merged, key=lambda bank: bank['address'])


def inputs(image, scan):
    p = flying.publication
    shapes = floor.inputs(image)
    empty, obstacle = shapes[0], shapes[12]
    seeds = [row for row in flying.inputs(image) if 'unit_fallback' in row['name']]
    if scan:
        seeds = [row for row in seeds if row['name'].endswith('_0')]
    rows = []
    for seed in seeds:
        cases = (
                ('clear', empty, -1.5, True), ('near_hit', obstacle, -0.125, True),
                ('blocked', obstacle, -1.5, False), ('blocked_empty_resource', obstacle, -1.5, True),
                ('blocked_navigation', obstacle, -1.5, True),
                ('moving_frame', empty, -1.5, True), ('missing_frame', empty, -1.5, True))
        if seed['entry']==0x200D30:
            cases += (('blocked_without_target', obstacle, -1.5, True),)
        for label, scene, depth, navigation in cases:
            row = copy.deepcopy(seed)
            flying.write(row, p.search.BODY+0x428, struct.pack('<3f', .25, .25, 1.5))
            flying.write(row, p.FIRING+0x20, struct.pack('<3f', .25, .25, depth))
            if label in ('moving_frame', 'missing_frame'):
                flying.write(row, p.FIRING+0x2C, struct.pack('<H', int(label=='missing_frame')))
            if label=='blocked_without_target':
                actor = p.Scene.row(p.ACTOR)
                flying.write(row, actor+0x4AC, struct.pack('<H', 3))
                flying.write(row, actor+0x4B8, struct.pack('<3fI', .25, .25, depth, 0xFFFF))
            geometry(row, scene, navigation, label=='blocked_navigation')
            row.update(name=f'{seed["name"]}_{label}', shape=label, compare_reads=False)
            rows.append(row)
    if not scan:
        for seed in physics_origin.inputs(image):
            row = copy.deepcopy(seed)
            geometry(row, empty, True)
            row.update(name=f'{seed["name"]}_clear', shape='clear', compare_reads=False)
            rows.append(row)
    for index, row in enumerate(rows):
        stops = [entry for entry in row['stop_before_entries'] if entry not in (flying.ROUTE, ROOT_OBJECT)]
        # 2A7A60 retains the ray destination packet at its own frame +10.
        # The actual call arguments are checked against this address below.
        result = row['origin']-0x1B4
        row['banks'].append(dict(address=result, before=(bytes([0xA5])*0x44).hex()))
        row['banks'].sort(key=lambda bank: bank['address'])
        row.update(id=index, stop_before_entries=stops, terminal_stack_words=0, max_steps=20000, ray_result=result)
    return rows


def physical(scratch, image, scan=False):
    p, ref = flying.publication, flying.publication.reference
    code = ref._Code(image, '.text')
    for site, target in ((flying.ROUTE_CALL, flying.ROUTE), (0x2A8482, ROOT_OBJECT),
                         (0x2A876D, TRAVERSE), (0x2A7AAD, RAY), (0x2A881F, NAVIGATION_ROUTE)):
        assert code.at(site).operands[0].imm == target
    owners = tuple(dict.fromkeys((*p.ENTRIES, *floor.geometry.OWNERS, flying.ORIGIN, flying.MARKER_REQUEST,
                                0xBACD0, 0xFC510, 0x144910, 0x145560, 0x1E11B0, 0x1E1200,
                                physics_origin.PHYSICS_ORIGIN, physics_origin.WORLD_POINT, flying.ROUTE,
                                TRAVERSE, ROOT_OBJECT, 0x218780, LOCAL_WORKSPACE, NAVIGATION_ROUTE)))
    metadata = ref.metadata(image, owners)
    for site in metadata['sites']:
        if site['bytes'].startswith('0f18'):
            site['operands'] = []
    metadata['trace_calls'] = [dict(entry=entry, arguments=count, gp=True) for entry, count in (
        (flying.ROUTE, 7), (TRAVERSE, 0), (RAY, 6), (NAVIGATION_ROUTE, 5), (ROOT_OBJECT, 0), (LOCAL_WORKSPACE, 0))]
    return ref.physical(ref.prepare(image, metadata, scratch), inputs(image, scan), 'flying-route')


def build_native(scratch, output, image):
    build = scratch/'build'
    target = flying.TARGET
    regressions = r'^native_campaign_ai_(publication|area_perform|actor_path_query)_tu15$'
    command = [sys.executable, str(ROOT/'tools/run_tests.py'), '--build-worker', '--output', str(output/'cmake'),
               '--target', target, '--target', 'native_campaign_ai_area_perform_tu15_tests', '--filter', regressions,
               '--jobs', '8', '--cmake-arg=-GNinja', '--cmake-arg=-DCMAKE_CXX_FLAGS_RELEASE=-O0 -DNDEBUG',
               f'--cmake-arg=-DHALO2_TU15_GAMEPLAY_XBE={image}']
    subprocess.run(command, cwd=ROOT, check=True)


def compare_native(scratch, fixture):
    build = scratch/'build'
    target = flying.TARGET
    commands = subprocess.check_output(['ninja', '-t', 'commands', target], cwd=build, text=True)
    link = shlex.split(commands.splitlines()[-1])
    assert link[:2] == [':', '&&'] and link[-2:] == ['&&', ':']
    link = [word for word in link[2:-2] if not word.startswith('-Wl,--dependency-file=')]
    units = (flying.NATIVE_SOURCE, CLUSTER_SOURCE, flying.TEST_SOURCE)
    clang_commands = []
    for source in units:
        obj = scratch/(Path(source).stem+'.o')
        command = ['clang++', '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-I'+str(ROOT/'include'), '-I'+str(ROOT/'src'), '-c', str(ROOT/source), '-o', str(obj)]
        subprocess.run(command, cwd=ROOT, check=True)
        clang_commands.append(command)
        index = next(i for i, word in enumerate(link) if word.endswith('/'+source+'.o'))
        link[index] = str(obj)
    clang_probe = scratch/'clang-flying-route'
    link[link.index('-o')+1] = str(clang_probe)
    subprocess.run(link, cwd=build, check=True)
    clang_commands.append(link)
    result = {}
    for compiler, probe in (('gcc', build/target), ('clang', clang_probe)):
        trial = subprocess.run([str(probe), str(fixture)], cwd=ROOT, text=True, capture_output=True)
        if trial.returncode:
            raise RuntimeError(compiler+' flying route comparison failed: '+trial.stderr)
        result[compiler] = trial.stdout.strip()
        print(result[compiler], flush=True)
    return dict(compilers=result, clang_recompiled=list(units), clang_commands=clang_commands)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--scan', action='store_true')
    parser.add_argument('--original-only', action='store_true')
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    p, ref = flying.publication, flying.publication.reference
    image = p.Xbe(p.NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == p.NEW_PIN
    rows = physical(scratch, image, args.scan)
    histogram = {}
    for row in rows:
        reached = set(row['executed_sites'])
        assert row['completed'], row['name']
        ray, = [call for call in row['calls'] if call['entry']==RAY]
        assert ray['arguments'][0]==0x1808C2D and ray['arguments'][5]==row['ray_result'], row['name']
        shape = row['shape']
        assert (0x16C701 in reached) == (shape not in ('clear', 'moving_frame', 'missing_frame')), row['name']
        direct = shape in ('clear', 'near_hit', 'moving_frame', 'missing_frame')
        assert (0x2A87A6 in reached) == direct, row['name']
        if shape in ('moving_frame', 'missing_frame'):
            assert (0x21881E if shape=='moving_frame' else 0x218855) in reached, row['name']
        if shape=='moving_frame':
            # The active ray reads the initialized fraction. The overlapping
            # projection stack bytes are history and the last three ray words
            # are initialized before any downstream consumer reads them.
            for event in row['reads']:
                if RAY <= event['instruction'] <= 0x16CE94:
                    assert not row['ray_result']+0x34 <= event['address'] < row['ray_result']+0x44, row['name']
        if shape=='blocked_without_target':
            assert 0x2A88BC in reached and all(call['entry']!=NAVIGATION_ROUTE for call in row['calls']), row['name']
        assert row['stopped_at']==ref.STOP, row['name']
        assert (0x2011E7 in reached)==(row['stopped_at']==ref.STOP), row['name']
        controls = (0x2A7B24, 0x2A7B2B, 0x2A87A6, 0x2A88BC, 0x2A8439, 0x2A893C, 0x2011E7, 0x16C701,
                    0x24DC90, 0xBA970)
        key = (row['shape'], hex(row['stopped_at']), tuple(hex(site) for site in controls if site in reached))
        histogram[key] = histogram.get(key, 0)+1
        if args.scan:
            print(row['name'], hex(row['stopped_at']), hex(row['boundary_gp'][0]),
                  [hex(call['entry']) for call in row['calls']], key[2], len(row['writes']))
    report = dict(original_sha256=p.NEW_PIN, cases=len(rows), original_instructions=sum(row['original_instructions'] for row in rows),
                  outcomes=[dict(shape=k[0], stop=k[1], sites=list(k[2]), count=count) for k, count in histogram.items()],
                  original_ordered_stores=sum(len(row['writes']) for row in rows), scratch=str(scratch))
    fixture = scratch/'flying-route.json'
    fixture.write_text(json.dumps(dict(image_sha256=p.NEW_PIN, backend='physical-unchanged-i386-offline',
        instruction_patches=[], supplied_original_outcomes=False, bank_encoding='sparse-runs-v1',
        fixture_kind='flying-route-v1', cases=ref.compact(rows))))
    sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
    report.update(fixture_sha256=sha(fixture), remaining_calls=['2A8440 action modes 4 and 6 goal selection'])
    (args.output/'physical.json').write_text(json.dumps(report, indent=2)+'\n')
    if args.scan or args.original_only:
        return
    sources = (flying.NATIVE_SOURCE, CLUSTER_SOURCE, flying.TEST_SOURCE, 'include/halo2/native_campaign_ai_candidate_collection_tu15.hpp',
               'src/physics/runtime/native_tu15_collision_ray.hpp', str(Path(__file__).relative_to(ROOT)))
    hashes = {name: sha(ROOT/name) for name in sources}
    build_native(scratch,args.output,p.NEW_DEFAULT)
    result = compare_native(scratch,fixture)
    assert all(sha(ROOT/name)==digest for name,digest in hashes.items())
    report.update(passed=True,source_sha256=hashes,retained_large_artifacts=[],**result)
    (args.output/'report.json').write_text(json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    main()
