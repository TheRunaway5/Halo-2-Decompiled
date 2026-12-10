#!/usr/bin/env python3
"""Observe flight through authored navigation points after a blocked direct ray."""

import argparse
import copy
import hashlib
import json
import os
from pathlib import Path
import struct
from collections import Counter

import validate_native_campaign_ai_flying_route_tu15 as route


FLIGHT_POINT_TEST = 0x2A7B30


def inputs(image, scan):
    p, floor = route.flying.publication, route.floor
    seeds = [row for row in route.inputs(image, scan) if row['shape'] == 'blocked_navigation']
    rows = []
    for seed in seeds:
        routes = {
            'one_point': ([(3., .25, .25)], [0]),
            'blocked_point': ([(.25, .25, -.75)], [0]),
            'four_waypoints': ([(3., .25, .25), (.25, .25, -.6), (.25, .25, -1.3)], [2]),
            'partial_route': ([(3., .25, .25), (.25, .25, -.5), (.25, .25, -.6), (.25, .25, -.7), (.25, .25, -1.3)], [4]),
            'reverse_route': ([(.25, .25, -1.3), (.25, .25, -.6), (3., .25, .25)], [0]),
            'empty_area': ([(3., .25, .25)], []),
            'two_guides': ([(5., .25, .875), (.25, .25, -.75), (3., .75, .25)], [0, 2]),
            'two_clusters': ([(5., .25, .875)], [0]),
        }
        for label, (positions, guides) in routes.items():
            row = copy.deepcopy(seed)
            populate(row, label, positions, guides)
            row['id'] = len(rows)
            rows.append(row)
        if '_l1_' in seed['name']:
            for cached in (1, 2):
                row = copy.deepcopy(seed)
                populate(row, f'cached_{cached}', [(3., .25, .25)], [0], cached)
                row['id'] = len(rows)
                rows.append(row)
    return rows


def populate(row, label, positions, guides, cache=0):
    p, floor = route.flying.publication, route.floor

    def put(address, fmt, *values):
        route.flying.write(row, address, struct.pack('<' + fmt, *values))

    area, references = p.BASE + 0x5E00, p.BASE + 0x5E90
    geo, descriptors, points = (p.BASE + route.GEOMETRY_DELTA + offset for offset in (0x5B00, 0x5B80, 0x5C00))
    bsp = floor.SCENE + route.GEOMETRY_DELTA
    bank = next(b for b in row['banks'] if b['address'] == p.BASE + route.GEOMETRY_DELTA)
    resource, = struct.unpack_from('<I', bytes.fromhex(bank['before']), bsp + 0xC8 - bank['address'])
    put(p.SCEN + 0x168, 'I', 2)
    put(p.ZONES + 0x24, 'H', 0)
    put(p.ZONES + 0x30, 'II', 1, area)
    put(p.FIRING + 0x30, 'H', 0)
    extra_cluster = label == 'two_clusters'
    put(area + 0x80, 'II', len(guides) + int(extra_cluster), references)
    for slot, point in enumerate(guides):
        put(references + slot * 4, 'hh', 0, point)
    put(resource + 0x70, 'I', geo)
    put(geo + 0x40, 'II', 1 + int(extra_cluster), descriptors)
    put(descriptors, 'II', len(positions), points)
    for slot, point in enumerate(positions):
        put(points + slot * 12, 'fff', *point)
    if extra_cluster:
        put(references + len(guides) * 4, 'hh', 1, 0)
        put(descriptors + 8, 'II', 1, points + 0x80)
        put(points + 0x80, 'fff', 2., .25, .5)
    # Retain the scoring stores in the portion of the previous ray result
    # that the navigation frame reuses for guide and total distances.
    score = row['ray_result'] + 0x14
    row['banks'] = [b for b in row['banks'] if b['address'] != row['ray_result']]
    row['banks'].append(dict(address=score, before=(bytes([0xA5])*8).hex()))
    if '_l1_' in row['name']:
        workspace = p.W + 0x140D4
        for slot, _ in enumerate(positions):
            put(workspace + slot * 6, 'hhh', 0, slot, cache)
        if extra_cluster:
            put(workspace + len(positions) * 6, 'hhh', 1, 0, 0)
        put(workspace + 0xB4, 'H', len(positions) + int(extra_cluster))
    else:
        workspace = row['origin'] - 0xF0
        workspace_bytes = (len(positions) + int(extra_cluster))*6
        row['banks'].append(dict(address=workspace, before=(bytes([0xA5])*workspace_bytes).hex()))
        row['banks'].append(dict(address=workspace + 0xB4, before='a5a5'))
    row['banks'].sort(key=lambda bank: bank['address'])
    row.update(shape=label, max_steps=64000, name=row['name'].replace('blocked_navigation', label),
               route_workspace=workspace, route_score=score)


def physical(scratch, image, scan):
    route_ref, p = route.flying, route.flying.publication
    ref = p.reference
    code = ref._Code(image, '.text')
    for site, target in ((0x2A7E8A, 0x26C850), (0x2A7EEF, 0x218B20), (0x2A827C, FLIGHT_POINT_TEST),
                         (0x2A7B89, route.TRAVERSE), (0x2A7AAD, route.RAY), (0x2A881F, route.NAVIGATION_ROUTE)):
        assert code.at(site).operands[0].imm == target
    owners = tuple(dict.fromkeys((*p.ENTRIES, *route.floor.geometry.OWNERS, route_ref.ORIGIN, route_ref.MARKER_REQUEST,
                               0xBACD0, 0xFC510, 0x144910, 0x145560, 0x1E11B0, 0x1E1200,
                               route.physics_origin.PHYSICS_ORIGIN, route.physics_origin.WORLD_POINT, route_ref.ROUTE,
                               route.TRAVERSE, route.ROOT_OBJECT, 0x218780, route.LOCAL_WORKSPACE, route.NAVIGATION_ROUTE,
                               FLIGHT_POINT_TEST, 0x202AB0)))
    metadata = ref.metadata(image, owners)
    for site in metadata['sites']:
        if site['bytes'].startswith('0f18'):
            site['operands'] = []
    metadata['trace_calls'] = [dict(entry=entry, arguments=count, gp=True) for entry, count in (
        (route_ref.ROUTE, 7), (route.TRAVERSE, 0), (route.RAY, 6), (route.NAVIGATION_ROUTE, 5),
        (FLIGHT_POINT_TEST, 1), (route.LOCAL_WORKSPACE, 0))]
    return ref.physical(ref.prepare(image, metadata, scratch), inputs(image, scan), 'flying-navigation')


def fixture_file(path, kind, rows):
    p = route.flying.publication
    path.write_text(json.dumps(dict(image_sha256=p.NEW_PIN, backend='physical-unchanged-i386-offline',
        instruction_patches=[], supplied_original_outcomes=False, bank_encoding='sparse-runs-v1',
        fixture_kind=kind, cases=p.reference.compact(rows))))
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--scan', action='store_true')
    parser.add_argument('--native', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    p = route.flying.publication
    image = p.Xbe(p.NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == p.NEW_PIN
    rows = physical(scratch, image, args.scan)
    outcomes, ray_counts = Counter(), Counter()
    for row in rows:
        reached = set(row['executed_sites'])
        shape = row['shape']
        assert row['completed'] and row['stopped_at'] == p.reference.STOP
        assert {0x16C701, 0x2A7E8A, 0x2A7EEF, 0x2A893C, 0x2011E7} <= reached
        success = shape not in ('blocked_point', 'empty_area', 'cached_2')
        assert (0x2A82A3 in reached) == success
        assert (0x2A8429 in reached) == (not success)
        assert (0x2A83C8 in reached) == (shape == 'partial_route')
        assert (0x2A8426 in reached) == (success and shape != 'partial_route')
        assert (0x2A8849 in reached) == (success and shape != 'partial_route')
        navigation, = [call for call in row['calls'] if call['entry'] == route.NAVIGATION_ROUTE]
        assert navigation['arguments'][3] == row['route_workspace']
        assert navigation['gp'][4] - 0x34 == row['route_score']
        rays = [call for call in row['calls'] if call['entry'] == route.RAY]
        assert len(rays) >= 1 and all(call['arguments'][0] == 0x1808C2D for call in rays)
        if shape in ('empty_area', 'cached_1', 'cached_2'):
            assert len(rays) == 1 and 0x2A7B96 not in reached
        else:
            assert len(rays) >= 2 and 0x2A7B96 in reached
        if shape == 'two_clusters':
            assert len(rays) == 3
        if args.scan:
            print(row['name'], 'accepted' if success else 'rejected', len(rays), 'rays', len(row['writes']), 'stores')
        outcomes[shape] += 1
        ray_counts[shape] += len(rays)
    sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
    fixture = fixture_file(scratch/'flying-navigation.json', 'flying-navigation-v1', rows)
    report = dict(original_sha256=p.NEW_PIN, cases=len(rows), outcomes=dict(outcomes), rays=dict(ray_counts),
        original_instructions=sum(row['original_instructions'] for row in rows),
        original_ordered_stores=sum(len(row['writes']) for row in rows), fixture_sha256=sha(fixture), scratch=str(scratch))
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output/'physical.json').write_text(json.dumps(report, indent=2)+'\n')
    if not args.native:
        return
    ordinary = scratch/'ordinary'
    ordinary.mkdir()
    ordinary_rows = route.physical(ordinary, image, args.scan)
    assert all(row['completed'] and row['stopped_at'] == p.reference.STOP for row in ordinary_rows)
    ordinary_fixture = fixture_file(scratch/'flying-route.json', 'flying-route-v1', ordinary_rows)
    sources = (route.flying.NATIVE_SOURCE, route.CLUSTER_SOURCE, route.flying.TEST_SOURCE,
               'include/halo2/native_campaign_ai_candidate_collection_tu15.hpp', 'src/physics/runtime/native_tu15_collision_ray.hpp',
               str(Path(route.__file__).relative_to(route.ROOT)), str(Path(__file__).relative_to(route.ROOT)))
    hashes = {name: sha(route.ROOT/name) for name in sources}
    route.build_native(scratch, args.output, p.NEW_DEFAULT)
    result = route.compare_native(scratch, fixture)
    ordinary_result = route.compare_native(scratch, ordinary_fixture)
    assert all(sha(route.ROOT/name) == digest for name, digest in hashes.items())
    report.update(passed=True, source_sha256=hashes, retained_large_artifacts=[], compilers=result['compilers'],
                  ordinary_compilers=ordinary_result['compilers'], clang_recompiled=result['clang_recompiled'],
                  remaining=['2A8440 action-4 and action-6 selection', 'navigation references outside the retained masks'])
    (args.output/'report.json').write_text(json.dumps(report, indent=2)+'\n')


if __name__ == '__main__':
    main()
