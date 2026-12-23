#!/usr/bin/env python3
"""Validate TU1.5 support pair, swept and box transfers against physical i386 and checked World-state transfers."""
import argparse
import copy
import hashlib
import json
import os
from pathlib import Path
import random
import re
import struct
import subprocess
import tempfile

import native_convex_pair_replacements as pair
import native_swept_support_world_replacements as swept
import native_solver_hull_support_pair_replacements as hull
import native_box_shape_support_replacements as box
from oracle_smg_firing_1_1 import Xbe
from validate_native_tu15_prt_helpers import PIN, physical_original

ROOT = Path(__file__).resolve().parents[1]
TEST = 'tests/native_tu15_frame_hull_support_tests.cpp'
UNITS = ('src/runtime/source_runtime_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
         'src/assets/cache_file_snapshot.cpp')
SOURCES = (TEST, *UNITS, 'src/runtime/source_runtime_write_protection.inc',
           'src/physics/runtime/physics_world_runtime_generated.cpp',
           'src/physics/physics_live_support_tu15_generated.cpp', 'src/physics/physics_live_world_tu15.cpp',
           'include/halo2/native_tu15_box_shape_support_kernel.hpp',
           'include/halo2/native_tu15_solver_hull_support_pair_kernel.hpp',
           'tests/native_tu15_motion_transfer_common.hpp',
           'tools/validate_native_frame_hull_support_tu15.py', 'tools/native_convex_pair_replacements.py',
           'tools/native_swept_support_world_replacements.py', 'tools/native_world_leaves_replacements.py',
           'tools/native_solver_hull_support_pair_replacements.py', 'tools/native_box_shape_support_replacements.py',
           'tools/validate_native_tu15_prt_helpers.py', 'tools/observe_native_campaign_ai_vector_math_tu15.cpp',
           *(f'src/physics/runtime/native_tu15_{name}.hpp' for name in (
               'frame_hull_support', 'frame_hull_support_kernel', 'solver_hull_support_pair_frame',
               'solver_hull_support_pair_source_owner', 'box_shape_support_frame', 'box_shape_support_source_owner',
               'world_leaves', 'swept_support_world', 'motion_transfer_policy', 'frame_live_state',
               'live_support_fp_scope', 'mopp_ray_integer_frame', 'mopp_ray_caller_frame', 'raw_x87_scope')))
CONTROLS = (
    'HALO2_REFERENCE_FRAME_HULL_SUPPORT',
    'HALO2_REFERENCE_SOLVER_HULL_SUPPORT_PAIR',
    'HALO2_REFERENCE_SWEPT_SUPPORT_WORLD',
    'HALO2_REFERENCE_PHYSICS_WORLD_LEAVES',
    'HALO2_VERIFY_PHYSICS_WORLD_LEAVES',
    'HALO2_REFERENCE_BOX_SHAPE_SUPPORT',
    'HALO2_REFERENCE_SCOPED_ACCESS',
    'HALO2_REFERENCE_EMPTY_FP_TRANSFER',
    'HALO2_REFERENCE_FRAME_WORDS',
    'HALO2_REFERENCE_SCALAR_STACK_POPS',
    'HALO2_REFERENCE_SOURCE_CALL_WORD_STORES',
    'HALO2_REFERENCE_WRITE_DISPATCH',
    'HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS',
    'HALO2_CENSUS_NATIVE_BRIDGES',
    'HALO2_LIVE_DISPATCH_STATS',
    'HALO2_REFERENCE_NATIVE_FRAME_TICK',
    'HALO2_REFERENCE_OBJECT_MOTION_TAIL',
    'HALO2_VERIFY_OBJECT_MOTION_TAIL',
    'HALO2_REFERENCE_INSTRUCTION_CALLBACKS',
    'HALO2_REFERENCE_LITERAL_INSTRUCTIONS',
    'HALO2_INSTRUCTION_CENSUS',
)


def emit(source, output):
    raw = (source/'src/physics/runtime/physics_world_runtime_generated.cpp').read_text()
    support = (source/'src/physics/physics_live_support_tu15_generated.cpp').read_text()
    if hashlib.sha256(raw.encode()).hexdigest() != pair.PAIR_WORLD:
        raise ValueError('World dispatcher changed')
    # Use actual raw owners, including literal fallbacks and the installed checkpoints.
    # These two virtual sites reach required_owner on the exact target fixture.
    world, entries = swept.install(raw,raw)
    if entries != ['2e5db0']:
        raise ValueError('Swept support binding unavailable')
    live = hull.replace_solver_hull_support_pair(box.replace_box_shape_support(support))
    for image,target,state in ((support,'2e5db0','WorldState'),(raw,'306790','ObservedWorldState')):
        line = re.search(r'static void dispatch\('+state+r' &s,.*\{[^\n]*\}',image)[0]
        if '0x'+target+'u' in line or 's.required(site,target,tail)' not in line:
            raise ValueError('Unexpected local child binding')
    unit = 'namespace halo2 {\nnamespace {\nusing namespace physics_world_runtime_detail;\n'
    unit += re.search(r'struct ObservedWorldState : .*?\n\}\n',world,re.S)[0]
    unit += next(line for line in world.splitlines() if line.startswith('std::uint32_t selected('))+'\n'
    unit += 'static void dispatch(ObservedWorldState &s,std::uint32_t target,std::uint32_t site,bool tail){ s.required(site,target,tail); }\n'
    unit += re.search(r'void native_swept_support_reference_2e22b0\(.*?\n\}\n\nstatic void run_2e22b0\(.*?\n\}',world,re.S)[0]
    unit += '\n}\n}\n'
    unit += 'namespace halo2::native_split_physics_live_support_tu15_generated {\nusing namespace physics_world_runtime_detail;\n'
    unit += re.search(r'struct LiveState : .*?\n\};\nusing WorldState=LiveState;',live,re.S)[0]+'\n'
    unit += 'static void dispatch(WorldState &s,std::uint32_t target,std::uint32_t site,bool tail){ s.required(site,target,tail); }\n'
    unit += box.BODY.search(live)[0]+'\n'+hull.BODY.search(live)[0]+'\n}\n'
    entry = r'namespace halo2::native_frame_hull_support \{.*?\n\}\n\}'
    unit += re.search(entry,pair.PAIR_CONTINUATION,re.S)[0]+'\n'
    output.write_text(unit)
    return {'313390':hull.BODY_PIN,'306790':box.BODY_PIN,'2e22b0':swept.PIN,'world':pair.PAIR_WORLD,
            'fixture':hashlib.sha256(output.read_bytes()).hexdigest()}


D = 0x61000000
S = 0x62000000
REGIONS = ((0x461000,4096), (0x462000,4096), (0x46a000,4096), (D,4096), (S,4096))
ENTRIES = (0x313390, 0x2e5db0, 0x306790)

def generate(image):
    rows = []
    rng = random.Random(0x3133ab)
    assert image.read(0x4620c0,4) == struct.pack('<I',0x306790)
    for n in range(128):
        kind = n % 16
        banks = {base: bytearray(image.read(base,size) if base < D else rng.randbytes(size))
                 for base,size in REGIONS}
        top = S + 0x820 + 4*(n%4)
        context = D + 0x100
        shape1, shape2 = D + 0x200, D + 0x280
        box1, box2 = D + 0x300, D + 0x380
        table, direction, output = D + 0x400, D + 0x500, D + 0x600

        def put(address,*values):
            struct.pack_into('<'+'I'*len(values),banks[address & ~4095],address & 4095,*values)

        def finite():
            return struct.unpack('<I',struct.pack('<f',rng.uniform(-4.0,4.0)))[0]

        put(context, *(finite() for _ in range(16)))
        put(context+0x40,shape1,shape2)
        put(direction, *(finite() for _ in range(4)))
        # The wrapper table is fixture DATA. Its slot executes the real
        # swept owner, whose box target comes from the image's 462090.
        put(table+0x30,0x2e5db0)
        for shape,box in ((shape1,box1),(shape2,box2)):
            put(shape,table)
            put(shape+0x10, *(finite() for _ in range(4)))
            put(shape+0x30,box)
            put(box,0x462090)
            put(box+0x10, *(finite() for _ in range(4)))
        if kind == 1: put(direction,0,0x80000000,0,0)
        if kind == 2: put(shape1+16,0,0,0,0)
        if kind == 3: put(shape2+16,0,0,0,0)
        if kind == 4: put(direction,0x7fc12233,0xffc11111,0xff800000,0x80000000)
        if kind == 5: put(context+0x20,0x7f844444,0xffc23333,0,0)
        if kind == 6: put(box1+16,0xff812345,0x7f812343,0xff800000,0)
        if kind == 7: put(box2+16,0x80000000,1,0x807fffff,0xffffffff)
        if kind == 8: put(shape1+16,0x7f7fffff,0x80000000,0xff7fffff,0)
        if kind == 9: put(direction,0x00800000,0x803fffff,0x80000000,1)
        if kind == 10: output = direction
        if kind == 11: output = box1 + 16
        if kind == 12: output = box2 + 16
        if kind == 13: output = context
        if kind == 14: output = shape2 + 16
        if kind == 15: put(context+0x44,shape1)
        put(top,0x63000000,direction,output)
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[1],gp[4] = context,top
        rows.append(dict(id=n,name=f'hull-{kind}-{n}',entry=0x313390,gp=gp,max_steps=300,strict_writes=True,
                         xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                         eflags=0x202 | (rng.getrandbits(12)&0x8d5),
                         before_fp=[(0x7f,0x27f,0x37f)[n%3]|(((n//3)%4)<<10),0x4100|(n&31),
                                    0x1f80|(((n//4)%4)<<13)|(n&63)|((n//11%2)*0x8040)],
                         live_x87=[],direction=direction,output=output,matrix=direction,source=output,
                         banks=[dict(address=a,before=v.hex()) for a,v in banks.items()]))
    return rows


def physical(image,scratch):
    rows = generate(image)
    edges = [0x2e5db0,0x306790,0x2e5dcc,0x3133ae,0x2e5db0,0x306790,0x2e5dcc,0x313428]
    result,proof = physical_original(image,rows,scratch,entries=ENTRIES,regions=REGIONS,
        trace_calls=[dict(entry=p,arguments=2 if p in ENTRIES else 0,gp=True,xmm=True)
                     for p in dict.fromkeys(edges)],trace_extended=True,preserve_x87_prefix=True,capture_boundary_x87=True)
    ordered = stores = aliases = 0
    sites = set()
    for row,end in zip(rows,result['cases'],strict=True):
        assert row['id']==end['id'] and end['completed'] and end['live_x87_unchanged']
        assert [c['entry'] for c in end['calls']]==edges
        assert end['boundary_gp'][4]==row['gp'][4]+12
        for index in (0,4):
            outer,child = end['calls'][index:index+2]
            assert child['gp'][4] == outer['gp'][4]-32
            assert outer['arguments']==child['arguments']
            assert outer['arguments'][1]==row['output']+4*index
            if index == 0: assert outer['arguments'][0]==row['direction']
            aliases += child['arguments'][0] == child['arguments'][1]
        sites.update(end['executed_sites'])
        ordered += len(end['writes'])
        split = []
        for store in end['writes']:
            if len(store['written'])==32:
                for k in (0,1):
                    split.append(dict(store,address=store['address']+8*k,before=store['before'][16*k:16*k+16],
                                      written=store['written'][16*k:16*k+16]))
            else: split.append(store)
        stores += len(split)
        row.update(final_gp=end['boundary_gp'],final_eflags=end['boundary_eflags'],final_xmm=end['boundary_xmm'],
                   final_fp=end['after_fp'],writes=split,edges=end['calls'])
        for initial,final in zip(row['banks'],end['banks'],strict=True):
            assert initial['address']==final['address']
            initial['after']=final['after']
    metadata = json.loads((scratch/'physical-original/metadata.json').read_text())
    proof.update(xbe_sha256=PIN,ordered=ordered,stores=stores,sites=len(sites),aliases=aliases,
                 unvisited=sorted(set(s['instruction'] for s in metadata['sites'])-sites),
                 comparison_sha256=hashlib.sha256(json.dumps(rows,sort_keys=True,separators=(',',':')).encode()).hexdigest())
    return rows,proof


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def run_suite(binary, fixture, rows, bench):
    env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
    results = {}
    for control in ('', *CONTROLS):
        opts = {control: '1'} if control else {}
        proc = subprocess.run([binary, fixture], capture_output=True, text=True, timeout=90,
                              env={**env, **opts, 'HALO2_NATIVE_FRAME_TICK_STATS': '1'})
        if proc.returncode:
            raise RuntimeError(f'{control or "direct"} comparison failed\n{proc.stderr[-2000:]}')
        row = json.loads(proc.stdout)
        expected = dict(pairs=368, physical=128, ordered=5947, stops=56,
                        swept=0 if control else 312, boxes=0 if control else 296,
                        checked=1328 if control else 720)
        if row != expected:
            raise ValueError(f'Unexpected {control} comparisons {row}')
        counters = re.findall(r'^Native hull support: (.*)$', proc.stderr, re.MULTILINE)
        if counters != ([] if control else [
                'calls=1777 first=152 second=144 boxes=280 reads=1152 policy=934 frame=211 target=24 faults=32']):
            raise ValueError(f'Unexpected {control} counters {counters}')
        results[control or 'direct'] = dict(**row, counters=counters)
    failures = []
    for name, path, message in (
            ('final flags', ('final_eflags',), 'Xbox hull exit state differs'),
            ('child flags', ('edges', 1, 'eflags'), 'physical hull boundary differs'),
            ('resume flags', ('edges', 6, 'eflags'), 'physical hull boundary differs'),
            ('store pc', ('writes', 0, 'instruction'), 'Xbox hull ordered stores differ')):
        bad = copy.deepcopy(rows[0])
        field = bad
        for part in path[:-1]:
            field = field[part]
        field[path[-1]] ^= 1
        invalid = binary.parent / 'invalid.json'
        invalid.write_text(json.dumps([bad]))
        proc = subprocess.run([binary, invalid], text=True, capture_output=True, env=env, timeout=60)
        if proc.returncode != 1 or message not in proc.stderr:
            raise ValueError(f'{name} control failed unexpectedly\n{proc.stderr[-1000:]}')
        failures.append(name)
    out = dict(results=results, rejected=failures)
    if bench:
        proc = subprocess.run([binary, fixture, 'bench'], env=env, text=True, capture_output=True,
                              timeout=90, check=True)
        out['thread_cpu_ns_per_hull_pair'] = json.loads(proc.stdout)
    return out


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--bench', action='store_true')
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Run through tools/run_test.py')
    if not args.xbe.is_file():
        print('SKIP missing original TU1.5 image')
        return 77
    if sha(args.xbe) != PIN:
        raise ValueError('Expected the English TU1.5 executable')
    if not __debug__:
        raise RuntimeError('Physical checks require Python assertions')
    hashes = {name: sha(ROOT / name) for name in SOURCES}
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as temp:
        work = Path(temp)
        pins = emit(ROOT, work / 'hull_owners.inc')
        rows, authority = physical(Xbe(args.xbe), work)
        if (authority['sites'], authority['original_instructions'], authority['ordered'],
                authority['stores'], authority['aliases'], authority['unvisited']) != (137, 24717, 5074, 5947, 8, []):
            raise ValueError('Physical coverage changed')
        binary, fixture = work / 'check', work / 'cases.json'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler, '-std=c++20', '-O1' if args.sanitizers else '-O2', '-pthread',
                   '-fno-fast-math', '-ffp-contract=off', '-frounding-math', '-ffunction-sections',
                   '-fdata-sections', '-Wl,--gc-sections', '-I' + str(ROOT / 'src'), '-I' + str(ROOT / 'include'),
                   '-I' + str(work), *(str(ROOT / p) for p in (TEST, *UNITS)), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'))
        subprocess.run(command, check=True, timeout=360)
        report = run_suite(binary, fixture, rows, args.bench)
        if any(sha(ROOT / name) != value for name, value in hashes.items()) or sha(args.xbe) != PIN:
            raise ValueError('Inputs changed during the hull comparison')
        report.update(physical=authority, pins=pins, sources=hashes, compiler_command=command,
                      sanitizers=args.sanitizers, retained_large_artifacts=[])
    report['passed'] = not work.exists()
    if not report['passed']:
        raise RuntimeError('Hull scratch was retained')
    if args.report:
        args.report.parent.mkdir(exist_ok=True, parents=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report['results']['direct']))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
