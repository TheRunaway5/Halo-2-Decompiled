#!/usr/bin/env python3
"""Original TU1.5 1F6F00..309940 physical prefix and two native dispatch paths."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import re
import struct
import subprocess

import native_frame_misc_replacements as mopp
import native_projectile_ray_query_replacements as ray
import native_seat_candidate_replacements as seat
import native_world_update_queries_replacements as query
from oracle_smg_firing_1_1 import Xbe
from validate_native_collection_polygon_tu15 import ROOT, STORAGE
from validate_native_tu15_prt_helpers import PIN, physical_original

BASE = ROOT / 'src/physics'
RUNTIME = BASE / 'runtime'
SUPPORT = BASE / 'physics_live_support_tu15_generated.cpp'
TICK = BASE / 'native_tu15_frame_tick.cpp'
WORLD = BASE / 'physics_live_world_tu15.cpp'
TESTS = [ROOT / 'tests' / ('native_tu15_frame_instance_query_' + name + '.cpp') for name in ('tests', 'owner')]
GATES = (
    'REFERENCE_FRAME_INSTANCE_QUERY', 'REFERENCE_NATIVE_FRAME_TICK',
    'REFERENCE_PHYSICS_WORLD_LEAVES', 'VERIFY_PHYSICS_WORLD_LEAVES',
    'REFERENCE_MOPP_ORIENTED_AABB_QUERY', 'VERIFY_MOPP_ORIENTED_AABB_QUERY',
    'REFERENCE_FRAME_COLLECTION_ARGUMENTS', 'REFERENCE_COLLECTION_INPUTS',
    'REFERENCE_COLLECTION_EXCHANGE', 'VERIFY_COLLISION_PAIR_2F88D0',
    'REFERENCE_COLLECTION_FILTER_WORLD', 'REFERENCE_OBJECT_MOTION_TAIL', 'VERIFY_OBJECT_MOTION_TAIL',
    'REFERENCE_SOURCE_CALL_WORD_STORES', 'REFERENCE_SCALAR_VECTOR_READS', 'REFERENCE_INSTRUCTION_CALLBACKS',
    'REFERENCE_LITERAL_INSTRUCTIONS', 'INSTRUCTION_CENSUS', 'CENSUS_NATIVE_BRIDGES',
)
# These are the exact selected owner sections, after the frame binders
# and the single-case 2E9640 restriction of the public dispatch switch.
PARTS = {
    'state': '4f3c0e9610be15697711e85c1c0d86e1d1172260433bff12f1c4383a15c3b2cd',
    'extend': 'cb782506d89e5292b91cf2af63c700e9db63fdb29726f7c9975645104dff802b',
    'ref': '7932f023c8306f2fef891d87a039890d856501d1491667711beeba704dc48861',
    'oriented': '49699a5fa5e1f44e52506974c12cf9e3d8c585502851fcc1f2b23ddecfc88053',
    'wrapper': '4f0a76fa1194e41038d3e68bffb3f63d32b1c743e3aa40a75153af41196aebe7',
    'abi': '1f937765e78a2e828010980e4a51508aa7ed53aad49fcdbab2ecb6ef6e2a6fb1',
}


def sha(file):
    return hashlib.sha256(Path(file).read_bytes()).hexdigest()


def sources():
    files = [Path(__file__).resolve(), WORLD, TICK, SUPPORT, *TESTS, *STORAGE,
             ROOT / 'tests/native_tu15_motion_transfer_common.hpp',
             ROOT / 'tools/observe_native_campaign_ai_vector_math_tu15.cpp',
             ROOT / 'tools/validate_native_tu15_prt_helpers.py',
             ROOT / 'src/runtime/source_runtime_write_protection.inc',
             ROOT / 'cmake/PhysicsLiveWorldTu15.cmake',
             ROOT / 'include/halo2/source_runtime_write_protection.hpp',
             ROOT / 'include/halo2/source_runtime_memory.hpp']
    files.append(ROOT / 'include/halo2/native_tu15_collection_inputs.hpp')
    files.extend(Path(module.__file__) for module in (mopp, ray, seat, query))
    files.extend(RUNTIME / ('native_tu15_' + name + '.hpp') for name in (
        'world_leaves', 'world_leaves_systems', 'update_queries_frame', 'live_support_fp_scope',
        'mopp_oriented_aabb_query', 'mopp_oriented_aabb_query_systems', 'frame_live_state',
        'motion_transfer_policy', 'frame_inputs', 'allocator_owner_dispatch',
        'frame_instance_query', 'frame_instance_query_entry', 'frame_instance_query_scope'))
    return {str(path.relative_to(ROOT)): sha(path) for path in files}


def one(source, pattern):
    hits = re.findall('^' + pattern + r'[^;\n]*\n.*?^\}', source, re.MULTILINE | re.DOTALL)
    if len(hits) != 1:
        raise ValueError('Unexpected source binding for ' + pattern)
    return hits[0]


def prepare(work):
    """Extract the native LiveSupport state, FP boundary, constructor and replay."""
    if sha(SUPPORT) != '03215d994704c27fae6d0a4dcae04b5873dec9fd3c600cdca61b79d993e2e022':
        raise ValueError('Wrong LiveSupport unit')
    raw = SUPPORT.read_text()
    public, _ = seat.install(raw, raw)
    public = seat.scope_entry(raw, public)
    calls, query_entries = query.install(raw, raw)
    oriented, entries = mopp.install(raw, raw, ['30a020'])
    if '2e9640' not in query_entries or entries != ['30a020']:
        raise ValueError('Missing query binding')
    parts = {
        'ref': one(oriented, r'void native_frame_misc_reference_30a020\('),
        'oriented': one(oriented, r'static void run_30a020\('),
        'wrapper': one(calls, r'static void run_2e9640\('),
        'abi': one(public, r'void source_run_physics_live_support_tu15\('),
        'state': one(raw, r'struct LiveState : physics_world_runtime_detail::WorldState \{')
                 + ';\nusing WorldState=LiveState;',
        'extend': one(raw, r'std::uint32_t sign_extend\('),
    }
    parts['state'] = parts['state'].replace(ray.STATE, ray.PREPARED_STATE)
    parts['abi'] = re.sub(r'^case (?!0x2e9640u:).*\n', '', parts['abi'], flags=re.MULTILINE)
    parts['oriented'] = re.sub(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}',
                               r's.instruction_literal(\1);', parts['oriented'])
    hashes = {k: hashlib.sha256(value.encode()).hexdigest() for k, value in parts.items()}
    if hashes != PARTS:
        raise ValueError('Changed selected LiveSupport owner sections ' + str(hashes))
    routes = re.findall(r'^static void dispatch\(WorldState &s,[^\n]+', raw, re.MULTILINE)
    if (len(routes) != 1 or '309940' in routes[0] or 's.required(' not in routes[0] or
            '309940' in (RUNTIME / 'native_tu15_allocator_owner_dispatch.hpp').read_text()):
        raise ValueError('309940 must remain dispatched to the external World')
    tick = TICK.read_text()
    entry = one(tick, r'namespace halo2::native_frame_instance_query \{') + '\n}'
    world = WORLD.read_text()
    if (world.count('instance_query.emplace(frame,active,*this,fp,native_frame_instance_query::enter);') != 1 or
            world.count('collection_instance.emplace(frame,owner,*this,*collection,a);') != 1 or
            entry + '\n' not in tick):
        raise ValueError('Missing instance-query provider')
    (work / 'instance_state.inc').write_text(parts['state'] + '\n' + parts['extend'] + '\n')
    (work / 'instance_support.inc').write_text('\n'.join(parts[k] for k in ('ref', 'oriented', 'wrapper', 'abi')))
    (work / 'instance_tick.inc').write_text(entry)
    return hashes


def physical(image, work):
    # Execute the unchanged caller, virtual dispatch, 2E9640, and 30A020
    # through the last push of the traversal call. Do not supply outcomes.
    regions = ((0x461000, 4096), (0x61000000, 4096), (0x62000000, 4096))
    values = (0x3f800000, 0x40000000, 0, 0x80000000, 1, 0x80000001,
              0x7fc12345, 0x7f812345, 0x7f800000, 0xff800000, 0x7f7fffff, 0xff7fffff)
    rng = random.Random(0x1f6f1e)
    rows = []
    for i in range(28):
        pages = {base: bytearray(rng.randbytes(size)) for base, size in regions}

        def put(at, value):
            struct.pack_into('<I', pages[at & ~4095], at & 4095, value & 0xffffffff)

        pages[0x461000][0x950:0x970] = image.read(0x461950, 32)
        top = 0x62000800 + (i % 16) * 16
        shape, table, hits, code = 0x61000100, 0x61000500, 0x61000700, 0x61000a00
        if i >= 24:
            # 304350 -> 2F36F0 -> 1F6D10. Test every word alignment of
            # the incoming packet and the parent-owned key array.
            stack = 0x62000c44 + (i - 24) * 20
            main = ((stack - 4) & ~15) - 12 - 0x318 - 12  # 304350..30437B
            query_sp = ((main - 20 - 4) & ~15) - 12 - 0x3c8 - 12  # 2F36F0..2F3719
            hits = query_sp + 0x180  # 2F380F
            top = ((query_sp - 12 - 4) & ~15) - 0xf4 - 12  # 1F6D10..1F6D24
        if i < 3 or i >= 24:
            # Use the original call slot and mask addresses seen in the movement replay.
            table = 0x461f30
            target = int.from_bytes(image.read(table + 44, 4), 'little')
            if target != 0x2e9640:
                raise ValueError('Unexpected TU1.5 instance table slot')
        put(shape, table)
        put(shape + 16, code)
        put(table + 44, 0x2e9640)
        for k in range(4):
            put(code + k * 4, values[(i + k) % len(values)])
            put(top + 0xb0 + k * 4, values[(i + 2 * k) % len(values)])
        for k in range(16):
            put(top + 0xc0 + k * 4, values[(i + 3 * k) % len(values)])
        gp = [table, shape - 0x50, rng.getrandbits(32), rng.getrandbits(32), top, top + 0x100, hits, i]
        saved = struct.unpack_from('<III', pages[0x62000000], top - 0x62000000)
        rows.append(dict(id=i, name=f'instance_{i}', entry=0x1f6f00, gp=gp, eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                         xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in gp],
                         before_fp=[(0x7f, 0x27f, 0x37f)[i % 3] | ((i & 3) << 10),
                                    ((i & 7) << 11) | (i & 63) | 0x4100,
                                    0x1f80 | ((i & 3) << 13) | (i & 63) | (0x8040 if i & 4 else 0)],
                         live_x87=[], return_pc=saved[0], matrix=saved[1], source=saved[2], max_steps=4096,
                         stop_before_entries=[0x309940],
                         banks=[dict(address=addr, before=block.hex()) for addr, block in pages.items()]))
    results, proof = physical_original(image, rows, work, entries=(0x1f6d10, 0x2e9640, 0x30a020),
                                       regions=regions, capture_boundary_x87=True, preserve_x87_prefix=True)
    for row, end in zip(rows, results['cases'], strict=True):
        if (not end['completed'] or end['id'] != row['id'] or end['boundary_x87'] or
                end['stopped_at'] != 0x309940 or len(end['writes']) != 53):
            raise ValueError('Incomplete physical setup ' + row['name'])
        stores = [[w[k] for k in ('instruction', 'address', 'before', 'written')] for w in end['writes']]
        row.update(final_gp=end['boundary_gp'], final_xmm=end['boundary_xmm'], final_fp=end['after_fp'],
                   final_eflags=end['boundary_eflags'], stores=stores)
    return rows, proof


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default=os.getenv('CXX', 'c++'))
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Run through tools/run_test.py')
    work = Path(os.environ['HALO2_TEST_SCRATCH'])
    if sha(args.xbe) != PIN:
        raise ValueError('Expected original English TU1.5 image')
    before = sources()
    selected = prepare(work)
    rows, proof = physical(Xbe(args.xbe), work)
    packet = work / 'cases.json'
    packet.write_text(json.dumps(rows))
    binary = work / 'instance-query'
    flags = (['-O1', '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer',
              '-fno-pie', '-no-pie'] if args.sanitizers else ['-O3'])
    flags.extend(['-std=c++20', '-DNDEBUG', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
                  '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread', '-Wno-ignored-attributes'])
    subprocess.run([args.compiler, *flags, '-I' + str(work), '-Iinclude', '-Isrc', '-Itests', *TESTS, *STORAGE,
                    '-o', binary], check=True, cwd=ROOT, timeout=300)
    env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
    env['HALO2_NATIVE_FRAME_TICK_STATS'] = '1'
    modes = {}
    for name in ('direct', 'REFERENCE_FRAME_COLLECTION_INSTANCE', *GATES):
        status = env if name == 'direct' else {**env, 'HALO2_' + name: '1'}
        run = subprocess.run([binary, packet, name], env=status, capture_output=True, text=True, timeout=60)
        if run.returncode:
            raise ValueError(f'{name} failed ({run.returncode})\n' + run.stderr[-2500:])
        data = modes[name] = json.loads(run.stdout)
        if name == 'direct':
            if not data['direct'] or not data['errors'] or not data['stops']:
                raise ValueError('Missing direct, failure or interruption coverage')
            data['diagnostic'] = run.stderr.strip()
            if data['collection'] != 4:
                raise ValueError('Not all four incoming stack alignments reached the collection owner')
        elif name == 'REFERENCE_FRAME_COLLECTION_INSTANCE':
            reference = modes['direct']
            if (data['collection'] or data['arguments'] != reference['arguments'] - 36 or
                    data['direct'] != reference['direct'] - 4 or data['errors'] != reference['errors']):
                raise ValueError('Collection switch must leave the root transfer active')
        elif data['direct'] or data['arguments'] or data['errors'] or data['collection']:
            raise ValueError('Active transfer in disabled configuration ' + name)
    if before != sources() or sha(args.xbe) != PIN:
        raise ValueError('Source or image changed during validation')
    report = dict(passed=True, compiler=args.compiler, flags=flags, image=PIN, physical=proof,
                  physical_prefix='1F6F00..CALL 309940 inclusive, stopping before the traversal',
                  original_cases=len(rows), ordered_capture_sha256=sha(packet), sources=before,
                  native_owner_sections=selected, modes=modes)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2, sort_keys=True) + '\n')
    print(f'PASS instance query: {len(rows)} i386 cases, {len(GATES) + 1} controls, {modes["direct"]}')


if __name__ == '__main__':
    main()
