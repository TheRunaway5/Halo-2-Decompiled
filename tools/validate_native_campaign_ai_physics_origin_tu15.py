#!/usr/bin/env python3
"""Compare parentless physics origins through the real flying publication caller."""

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

import oracle_native_campaign_ai_actor_path_query_tu15 as query
import validate_native_campaign_ai_flying_publication_tu15 as flying


PHYSICS_ORIGIN, PHYSICS_CALL = 0xBBF20, 0x1D2D65
WORLD_POINT, WORLD_CALL = 0xBBE00, 0xBBFDD
ROOT = flying.ROOT
AREA_SOURCE = 'src/campaign/ai/native_campaign_ai_area_perform_tu15.cpp'
QUERY_SOURCE = 'src/campaign/ai/native_campaign_ai_actor_path_query_tu15.cpp'
QUERY_HEADER = 'include/halo2/native_campaign_ai_actor_path_query_tu15.hpp'
ORIGIN_SOURCE = 'src/physics/native_tu15_look_context.cpp'
WORLD_SOURCE = 'src/campaign/ai/native_campaign_object_world_point_tu15.cpp'
AREA_DRIVER = 'tests/native_campaign_ai_area_perform_tu15_tests.cpp'


def place_physics_origin(row, index, count, body, object_rows, component_bank, kind):
    subject = row['subject']
    pool, rows, entries, selected, points = (
        component_bank+offset for offset in (0, 0x70, 0x2B0, 0x500, 0x600))

    def put(address, value, width=4):
        flying.write(row, address, value.to_bytes(width, 'little'))

    row['banks'].append(dict(address=0x52BE5C, before=struct.pack('<I', pool).hex()))
    row['banks'].sort(key=lambda bank: bank['address'])
    put(object_rows+(subject & 0xFFFF)*12+3, kind, 1)
    put(body+0xAA, kind, 1)
    put(body+0xB4, 0x92340000)
    put(pool+0x44, rows)
    put(rows+0x18, index & 255, 1)
    put(rows+0x70, entries)
    put(rows+0x74, count)
    world = (1.25, -2.5, 3.75)
    component_points = ((7.5, -8.25, 9.), (-11.75, 12.5, 14.25))
    flying.write(row, body+0x64, struct.pack('<3f', *world))
    for i, point in enumerate(component_points):
        put(entries+i*96+0x40, selected+i*0x50)
        put(selected+i*0x50+0x3C, points+i*0x80)
        flying.write(row, points+i*0x80+0x70, struct.pack('<3f', *point))
    active = 0 <= index < count
    row.update(component_point=active, expected_origin=component_points[index] if active else world,
               compare_reads=True, name=f'{row["name"]}_component_index_{index}_{count}')
    return row


def inputs(image):
    p = flying.publication
    seeds = [row for row in flying.inputs(image) if 'vehicle_fallback' in row['name']]
    rows = [place_physics_origin(copy.deepcopy(seed), index, count, p.WORLD+0x4000, p.search.OBJROWS, p.WORLD+0x5000, 6)
            for seed in seeds
            for index, count in ((0, 1), (1, 2), (-1, 2), (2, 2))]
    for i, row in enumerate(rows):
        row['id'] = i
    return rows


def original_fixture(scratch, image):
    p, ref = flying.publication, flying.publication.reference
    code = ref._Code(image, '.text')
    for site, target in ((flying.ORIGIN_CALL, flying.ORIGIN), (PHYSICS_CALL, PHYSICS_ORIGIN),
                         (WORLD_CALL, WORLD_POINT), (flying.ROUTE_CALL, flying.ROUTE)):
        assert code.at(site).operands[0].imm == target
    owners = tuple(dict.fromkeys((*p.ENTRIES, flying.ORIGIN, PHYSICS_ORIGIN, WORLD_POINT)))
    metadata = ref.metadata(image, owners)
    metadata['trace_calls'] = [dict(entry=entry, arguments=0, gp=True) for entry in (
        flying.ORIGIN, PHYSICS_ORIGIN, WORLD_POINT)]
    rows = ref.physical(ref.prepare(image, metadata, scratch), inputs(image), 'physics-origin')
    for row in rows:
        name = row['name']
        assert row['completed'] and row['stopped_at'] == flying.ROUTE, name
        expected_calls = [flying.ORIGIN, PHYSICS_ORIGIN]
        if not row['component_point']:
            expected_calls.append(WORLD_POINT)
        assert [call['entry'] for call in row['calls']] == expected_calls, name
        aim, physics = row['calls'][:2]
        assert (aim['gp'][0], aim['gp'][6]) == (row['subject'], row['origin']), name
        assert (physics['gp'][0], physics['gp'][1]) == (row['subject'], row['origin']), name
        assert {0x1D2D6A, 0x1D2D6F, flying.ORIGIN_CALL+5} <= set(row['executed_sites']), name
        origin = next(bank for bank in row['banks'] if bank['address'] == row['origin'])
        assert struct.unpack('<3f', bytes.fromhex(origin['after'])) == row['expected_origin'], name
        origins = [write['instruction'] for write in row['writes']
                   if row['origin'] <= write['address'] < row['origin']+12]
        assert origins == ([0xBBFCB, 0xBBFCE, 0xBBFD3] if row['component_point'] else [0xBBE24, 0xBBE29, 0xBBE2F]), name
        route = struct.unpack('<8I', bytes.fromhex(row['terminal_stack']))
        assert route[:3] == (flying.ROUTE_CALL+5, p.ACTOR, row['origin']), name
        assert route[6] == row['restriction'], name
    fixture = scratch/'physics-origin.json'
    fixture.write_text(json.dumps(dict(image_sha256=p.NEW_PIN, backend='physical-unchanged-i386-offline',
        instruction_patches=[], supplied_original_outcomes=False, bank_encoding='sparse-runs-v1',
        fixture_kind='flying-publication-v1', cases=ref.compact(rows))))
    return rows, fixture


def query_fixture(scratch, image):
    ref, p = query.reference, flying.publication
    row_address = query.ACTORS+(query.ACTOR & 0xFFFF)*0x888
    code = ref._Code(image, '.text')
    assert code.at(0x275F09).operands[0].imm == flying.ORIGIN
    rows = []
    for seed in query.inputs(image):
        if 'aim_physics_refusal' not in seed['name']:
            continue
        for index, count in ((0, 1), (1, 2), (-1, 2), (2, 2)):
            row = copy.deepcopy(seed)
            # Retain caller-owned stack words, including the BBF20 return.
            # BBF20's three private saves lie below the call and are dead.
            stack = next(bank for bank in row['banks'] if bank['address'] >= ref.STACK)
            call_stack = row['gp'][4]-0x88
            cut = call_stack-stack['address']
            stack.update(address=call_stack, before=stack['before'][cut*2:])
            component_bank = query.BASE+0x8000
            row['banks'].append(dict(address=component_bank, before=bytes(0x800).hex()))
            row.update(id=len(rows), name=seed['name'].replace('refusal', 'return'), subject=query.OBJECT,
                       origin=row_address+0x27C, stop_before_entries=[])
            place_physics_origin(row, index, count, query.BODY, query.ROWS, component_bank, 2)
            rows.append(row)
    metadata = ref.metadata(image, (0x275E90, flying.ORIGIN, PHYSICS_ORIGIN, WORLD_POINT))
    metadata['trace_calls'] = [dict(entry=entry, arguments=0, gp=True) for entry in (
        flying.ORIGIN, PHYSICS_ORIGIN, WORLD_POINT)]
    # prepare owns a single physical original tree per scratch directory.
    query_scratch = scratch/'query'
    query_scratch.mkdir()
    ref.physical(ref.prepare(image, metadata, query_scratch), rows, 'cache-physics-origin')
    for row in rows:
        name = row['name']
        assert row['completed'] and row['stopped_at'] == ref.STOP, name
        calls = [flying.ORIGIN, PHYSICS_ORIGIN] + ([] if row['component_point'] else [WORLD_POINT])
        assert [call['entry'] for call in row['calls']] == calls, name
        physics = row['calls'][1]['gp']
        assert (physics[0], physics[1], physics[4]) == (row['subject'], row['origin'], row['gp'][4]-0x88), name
        assert row['boundary_gp'][0] == row['origin'], name
        actor_bank = next(bank for bank in row['banks'] if bank['address'] == query.BASE)
        point = struct.unpack_from('<3f', bytes.fromhex(actor_bank['after']), row['origin']-query.BASE)
        assert point == row['expected_origin'], name
    fixture = scratch/'physics-query-origin.json'
    fixture.write_text(json.dumps(dict(image_sha256=p.NEW_PIN, backend='physical-unchanged-i386-offline',
        instruction_patches=[], supplied_original_outcomes=False, bank_encoding='sparse-runs-v1',
        fixture_kind='physics-origin-query-v1', cases=ref.compact(rows))))
    return rows, fixture


def compare_native(scratch, output, fixture, cache_fixture, source_image):
    build = scratch/'build'
    target = flying.TARGET
    area_target = 'native_campaign_ai_area_perform_tu15_tests'
    regressions = r'^native_campaign_ai_(publication|area_perform|actor_path_query|character_object|object_navigation)_tu15$'
    command = [sys.executable, str(ROOT/'tools/run_tests.py'), '--build-worker', '--output', str(output/'cmake'),
               '--target', target, '--target', area_target, '--filter', regressions, '--test-jobs', '3',
               '--jobs', '8', '--cmake-arg=-GNinja', '--cmake-arg=-DCMAKE_CXX_FLAGS_RELEASE=-O0 -DNDEBUG',
               f'--cmake-arg=-DHALO2_TU15_GAMEPLAY_XBE={source_image}']
    subprocess.run(command, cwd=ROOT, check=True)
    clang_units = (AREA_SOURCE, QUERY_SOURCE, ORIGIN_SOURCE, WORLD_SOURCE, flying.NATIVE_SOURCE)
    clang_commands = []
    objects = {}
    for source in (*clang_units, flying.TEST_SOURCE, AREA_DRIVER):
        obj = scratch / (Path(source).stem+'.o')
        command = ['clang++', '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-I'+str(ROOT/'include'), '-I'+str(ROOT/'src'), '-c', str(ROOT/source), '-o', str(obj)]
        subprocess.run(command, cwd=ROOT, check=True)
        clang_commands.append(command)
        objects[source] = obj
    results = {}
    for owner, driver, original, scope in ((target, flying.TEST_SOURCE, fixture, 'publication'),
                                            (area_target, AREA_DRIVER, cache_fixture, 'point_cache')):
        commands = subprocess.check_output(['ninja', '-t', 'commands', owner], cwd=build, text=True)
        link = shlex.split(commands.splitlines()[-1])
        assert link[:2] == [':', '&&'] and link[-2:] == ['&&', ':']
        link = [word for word in link[2:-2] if not word.startswith('-Wl,--dependency-file=')]
        for source in (*clang_units, driver):
            position = next((i for i, word in enumerate(link) if word.endswith('/'+source+'.o')), None)
            if position is not None:
                link[position] = str(objects[source])
            else:
                link.insert(next(i for i, word in enumerate(link) if word.endswith('.a')), str(objects[source]))
        clang_probe = scratch/f'clang-physics-origin-{scope}'
        link[link.index('-o')+1] = str(clang_probe)
        subprocess.run(link, cwd=build, check=True)
        clang_commands.append(link)
        compared = {}
        for compiler, probe in (('gcc', build/owner), ('clang', clang_probe)):
            compared[compiler] = subprocess.check_output([str(probe), str(original)], cwd=ROOT, text=True).strip()
            print(compared[compiler], flush=True)
        results[scope] = compared
    return dict(compilers=results, clang_recompiled=list(objects), clang_commands=clang_commands)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--original-only', action='store_true')
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    p = flying.publication
    image = p.Xbe(p.NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == p.NEW_PIN
    rows, fixture = original_fixture(scratch, image)
    cache_rows, cache_fixture = query_fixture(scratch, image)
    sources = (AREA_SOURCE, QUERY_SOURCE, QUERY_HEADER, ORIGIN_SOURCE, WORLD_SOURCE, AREA_DRIVER, flying.NATIVE_SOURCE, flying.TEST_SOURCE,
               str(Path(flying.__file__).relative_to(ROOT)), str(Path(__file__).relative_to(ROOT)))
    sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
    source_hashes = {name: sha(ROOT/name) for name in sources}
    frozen = {name: sha(ROOT/f'tests/fixtures/native_campaign_ai_{name}_tu15.json.gz')
              for name in ('publication', 'area_perform', 'actor_path_query', 'character_object', 'object_navigation')}
    observed = rows+cache_rows
    report = dict(original_sha256=p.NEW_PIN, cases=len(observed), movement_cases=len(rows), point_cache_returns=len(cache_rows),
                  publication_cases=sum(row['entry']==0x26C3C0 for row in rows),
                  component_point_returns=sum(row['component_point'] for row in observed),
                  world_point_returns=sum(not row['component_point'] for row in observed),
                  original_instructions=sum(row['original_instructions'] for row in observed),
                  ordered_reads=sum(len(row['reads']) for row in observed),
                  ordered_stores=sum(len(row['writes']) for row in observed),
                  remaining_calls=['2011E2 -> 2A8440 flying route'], fixture_sha256=sha(fixture),
                  point_cache_fixture_sha256=sha(cache_fixture), scratch=str(scratch))
    (args.output/'physical.json').write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps(report), flush=True)
    if args.original_only:
        return
    result = compare_native(scratch, args.output, fixture, cache_fixture, p.NEW_DEFAULT)
    assert all(sha(ROOT/name)==digest for name, digest in source_hashes.items())
    assert all(sha(ROOT/f'tests/fixtures/native_campaign_ai_{name}_tu15.json.gz')==digest for name, digest in frozen.items())
    report.update(passed=True, source_sha256=source_hashes, frozen_fixture_sha256=frozen,
                  retained_large_artifacts=[], **result)
    (args.output/'report.json').write_text(json.dumps(report, indent=2)+'\n')


if __name__ == '__main__':
    main()
