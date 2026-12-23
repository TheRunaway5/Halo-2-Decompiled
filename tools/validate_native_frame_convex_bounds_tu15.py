#!/usr/bin/env python3
"""Validate 2E5E9E and TU1.5 convex projection against physical i386 and checked World-state transfers."""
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

from native_bsp_contact_visit_replacements import owner_body, CALLBACK
from native_component_updates_tu15 import UNITS as PINS, prefix
from native_observed_inline_sphere_bounds_replacements import bind_box
from native_physics_wake_replacements import body
from oracle_smg_firing_1_1 import Xbe
from specialize_native_operands import group_literal_stack_pops
from validate_native_tu15_prt_helpers import PIN, physical_original

ROOT = Path(__file__).resolve().parents[1]
TEST = 'tests/native_tu15_frame_convex_bounds_tests.cpp'
UNITS = ('src/runtime/source_runtime_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
         'src/assets/cache_file_snapshot.cpp')
SOURCES = (TEST, *UNITS, 'src/runtime/source_runtime_write_protection.inc',
           'src/physics/runtime/physics_world_runtime_generated.cpp',
           'src/physics/runtime/native_observed_inline_sphere_bounds.hpp',
           'src/physics/physics_live_support_tu15_generated.cpp', 'src/physics/physics_live_world_tu15.cpp',
           'src/physics/native_tu15_frame_tick.cpp', 'tests/native_tu15_motion_transfer_common.hpp',
           'tools/validate_native_frame_convex_bounds_tu15.py', 'tools/native_component_updates_tu15.py',
           'tools/native_observed_inline_sphere_bounds_replacements.py', 'tools/native_physics_wake_replacements.py',
           'tools/native_bsp_contact_visit_replacements.py', 'tools/specialize_native_operands.py',
           'tools/validate_native_tu15_prt_helpers.py', 'tools/observe_native_campaign_ai_vector_math_tu15.cpp',
           *(f'src/physics/runtime/native_tu15_{name}.hpp' for name in (
               'frame_convex_bounds', 'frame_convex_bounds_kernel', 'component_updates',
               'motion_transfer_policy', 'frame_live_state', 'live_support_fp_scope')))
CONTROLS = (
    'HALO2_REFERENCE_FRAME_CONVEX_BOUNDS',
    'HALO2_REFERENCE_COMPONENT_UPDATES',
    'HALO2_REFERENCE_SCOPED_ACCESS',
    'HALO2_REFERENCE_EMPTY_FP_TRANSFER',
    'HALO2_REFERENCE_SCALAR_STACK_POPS',
    'HALO2_REFERENCE_SOURCE_CALL_WORD_STORES',
    'HALO2_REFERENCE_WRITE_DISPATCH',
    'HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS',
    'HALO2_CENSUS_NATIVE_BRIDGES',
    'HALO2_LIVE_DISPATCH_STATS',
    'HALO2_REFERENCE_NATIVE_FRAME_TICK',
    'HALO2_REFERENCE_INSTRUCTION_CALLBACKS',
    'HALO2_REFERENCE_LITERAL_INSTRUCTIONS',
    'HALO2_INSTRUCTION_CENSUS',
)


def emit(source, output):
    # Apply the same narrow source pins and helper selection as the generated owners.
    # Route World.required to the test service so its checked and typed exits can be compared.
    raw=(source/'src/physics/runtime/physics_world_runtime_generated.cpp').read_text()
    support=(source/'src/physics/physics_live_support_tu15_generated.cpp').read_text()
    state='ObservedWorldState'
    parent=body(raw,state,'2e2380')[0]
    selector=next(line for line in raw.splitlines() if line.startswith('std::uint32_t selected('))
    if (hashlib.sha256(parent.encode()).hexdigest()!=PINS[state][1]['2e2380'][0] or
            hashlib.sha256(selector.encode()).hexdigest()!=PINS[state][0]):
        raise ValueError('Motion bounds owner changed')
    if ('dispatch(s,target,0x2e239eu,false)' not in parent or 'run_306760(s)' in raw):
        raise ValueError('World dispatch changed')
    unit='namespace halo2::motion {\nusing namespace physics_world_runtime_detail;\n'
    unit+=re.search(r'struct ObservedWorldState : .*?\n\}\n',raw,re.S)[0]+selector+'\n'
    unit+='static void dispatch(ObservedWorldState &s,std::uint32_t target,std::uint32_t site,bool tail){s.required(site,target,tail);}\n'
    unit+=parent.replace('{','{'+prefix(state,'2e2380'),1)+'\n}\n'
    prepared=support
    pins={'2e2380':PINS[state][1]['2e2380'][0]}
    for owner in ('306690','306760'):
        original=owner_body(support,owner,'WorldState')
        literal,_=group_literal_stack_pops(CALLBACK.sub(r's.instruction_literal(\1);',original))
        prepared=prepared.replace(original,literal,1)
    for owner in ('306690','306760'):
        prepared,receipt=bind_box(support,prepared,owner,literal=True)
        pins[owner]=receipt[owner]['original_body_sha256']
    live='namespace halo2::native_split_physics_live_support_tu15_generated {\nusing namespace physics_world_runtime_detail;\n'
    live+=re.search(r'struct LiveState : .*?\n\};\nusing WorldState=LiveState;',support,re.S)[0]+'\n'
    live+=body(prepared,'WorldState','306690')[0]+'\n'+body(prepared,'WorldState','306760')[0]+'\n}\n'
    tick=(source/'src/physics/native_tu15_frame_tick.cpp').read_text()
    entry=re.search(r'namespace halo2::native_frame_convex_bounds \{.*?\n\}\n\}',tick,re.S)[0]
    output.write_text(unit+live+entry+'\n')
    pins['fixture']=hashlib.sha256(output.read_bytes()).hexdigest()
    return pins


D=0x61000000
S=0x62000000
REGIONS=((0x461000,4096),(0x462000,4096),(D,4096),(S,4096))
ENTRIES=(0x2e5e80,0x306760,0x306690)

def generate(image):
    rows=[]
    rng=random.Random(0x2e5e9e)
    assert image.read(0x4620a8,4)==struct.pack('<I',0x306760)
    # All four parent stack alignments, including outputs overlapping
    # source matrices, extents and velocity, with every x87 rounding mode.
    for n in range(160):
        kind=n%20
        banks={base:bytearray(image.read(base,size) if base<D else rng.randbytes(size)) for base,size in REGIONS}
        top=S+0x820+4*(n%4)
        motion=D+0x100
        convex=D+0x200
        matrix=D+0x300
        output=D+0x400
        body=D+0x500
        owner=D+0x600
        velocity=D+0x800
        def put(p,*v):
            struct.pack_into('<'+'I'*len(v),banks[p&~4095],p&4095,*v)
        def finite():
            return struct.unpack('<I',struct.pack('<f',rng.uniform(-4,4)))[0]
        put(motion+0x30,convex,0 if kind==1 else body)
        put(convex,0x462090)
        put(body+8,0 if kind==2 else owner)
        put(body+0x3c,velocity)
        put(owner+0x150,finite())
        put(velocity+0x40,*(finite() for _ in range(4)))
        put(matrix,*(finite() for _ in range(16)))
        put(convex+0x10,*(finite() for _ in range(4)))
        margin,radius=finite(),finite()
        if kind==3: margin,radius=0x80000000,0
        if kind==4: margin,radius=0x3f800000,0x33800001
        if kind==5: margin,radius=1,0x807fffff
        if kind==6: margin,radius=0x7f800000,0xff800000
        if kind==7: margin,radius=0x7f812345,0xffc54321
        if kind==8: margin,radius=0x7fc12345,0xff854321
        if kind==9: margin,radius=0x7f7fffff,0x7f7fffff
        if kind==10: put(matrix+0x30,0xffc53333)
        if kind==11: put(velocity+0x4c,0x7f844444)
        if kind==12: output=matrix
        if kind==13: output=matrix+0x20
        if kind==14: output=matrix+0x30
        if kind==15: output=convex+0x10
        if kind==16: output=velocity+0x40
        if kind==17: margin,radius=0x00800000,0x807fffff
        if kind==18: margin,radius=0xa7800000,0x3f800000
        if kind==19: margin,radius=0x80000000,0x80000000
        put(convex+12,radius)
        put(top,0x63000000,matrix,margin,output)
        gp=[rng.getrandbits(32) for _ in range(8)]
        gp[1],gp[4]=motion,top
        rows.append(dict(id=n,name=f'bounds-{kind}-{n}',entry=0x2e5e80,gp=gp,max_steps=160,strict_writes=True,
                         xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                         eflags=0x202|(rng.getrandbits(12)&0x8d5),
                         before_fp=[(0x7f,0x27f,0x37f)[n%3]|(((n//3)%4)<<10),0x4100|(n&31),
                                    0x1f80|(((n//4)%4)<<13)|(n&63)|((n//11%2)*0x8040)],
                         live_x87=[],matrix=matrix,source=margin,stack_arguments=[output],
                         banks=[dict(address=a,before=v.hex()) for a,v in banks.items()]))
    return rows

def physical(image,scratch):
    rows=generate(image)
    edges=[0x306760,0x306690,0x30677e,0x2e5ea1]
    result,proof=physical_original(image,rows,scratch,entries=ENTRIES,regions=REGIONS,
        trace_calls=[dict(entry=p,arguments=(3 if p==0x306760 else 4 if p==0x306690 else 0),gp=True,xmm=True)
                     for p in edges],trace_extended=True,preserve_x87_prefix=True,capture_boundary_x87=True)
    ordered=stores=0
    sites=set()
    for row,end in zip(rows,result['cases'],strict=True):
        assert row['id']==end['id'] and end['completed'] and end['live_x87_unchanged']
        assert [c['entry'] for c in end['calls']]==edges
        assert end['boundary_gp'][4]==row['gp'][4]+16
        assert end['calls'][0]['gp'][4]==((row['gp'][4]-4)&~15)-32
        assert end['calls'][0]['arguments']==[row['matrix'],row['source'],*row['stack_arguments']]
        sites.update(end['executed_sites'])
        ordered+=len(end['writes'])
        # The port reports MOVAPS as its two ordered eight-byte halves.
        split=[]
        for w in end['writes']:
            if len(w['written'])==32:
                for k in (0,1):
                    split.append(dict(w,address=w['address']+8*k,before=w['before'][16*k:16*k+16],
                                      written=w['written'][16*k:16*k+16]))
            else: split.append(w)
        stores+=len(split)
        row.update(final_gp=end['boundary_gp'],final_eflags=end['boundary_eflags'],final_xmm=end['boundary_xmm'],
                   final_fp=end['after_fp'],writes=split,child=end['calls'][0],project=end['calls'][1],
                   resume=end['calls'][-1])
        for initial,final in zip(row['banks'],end['banks'],strict=True):
            assert initial['address']==final['address']
            initial['after']=final['after']
    proof.update(xbe_sha256=PIN,ordered=ordered,stores=stores,sites=len(sites),
                 unvisited=sorted(set(s['instruction'] for s in json.loads((scratch/'physical-original/metadata.json').read_text())['sites'])-sites),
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
        expected = dict(pairs=496, physical=160, ordered=4464, stops=60,
                        direct=0 if control else 152, checked=496 if control else 344)
        if row != expected:
            raise ValueError(f'Unexpected {control} comparisons {row}')
        counters = re.findall(r'^Native convex bounds: (.*)$', proc.stderr, re.MULTILINE)
        if counters != ([] if control else [
                'calls=644 direct=128 reads=384 policy=340 frame=140 target=12 faults=24']):
            raise ValueError(f'Unexpected {control} counters {counters}')
        results[control or 'direct'] = dict(**row, counters=counters)
    failures = []
    for name, path, message in (
            ('final flags', ('final_eflags',), 'Xbox bounds exit state differs'),
            ('child flags', ('child', 'eflags'), 'physical virtual child entry differs'),
            ('resume flags', ('resume', 'eflags'), 'physical virtual child exit differs'),
            ('store pc', ('writes', 0, 'instruction'), 'Xbox bounds ordered stores differ')):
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
        out['thread_cpu_ns_per_motion_bounds'] = json.loads(proc.stdout)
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
        pins = emit(ROOT, work / 'bounds_owners.inc')
        rows, authority = physical(Xbe(args.xbe), work)
        if (authority['sites'], authority['original_instructions'], authority['ordered'],
                authority['stores'], authority['unvisited']) != (109, 17112, 3504, 4464, []):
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
            raise ValueError('Inputs changed during the bounds comparison')
        report.update(physical=authority, pins=pins, sources=hashes, compiler_command=command,
                      sanitizers=args.sanitizers, retained_large_artifacts=[])
    report['passed'] = not work.exists()
    if not report['passed']:
        raise RuntimeError('Bounds scratch was retained')
    if args.report:
        args.report.parent.mkdir(exist_ok=True, parents=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report['results']['direct']))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
