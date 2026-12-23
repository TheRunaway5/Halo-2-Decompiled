#!/usr/bin/env python3
"""Validate 1D3FB6 and its live TU1.5 child against physical i386 and checked World-state transfers."""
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

from native_frame_misc_replacements import OWNERS, body, digest, prefix, reference
from native_record_search_replacements import replace_record_search
from oracle_smg_firing_1_1 import Xbe
from validate_native_tu15_prt_helpers import physical_original, PIN

ROOT = Path(__file__).resolve().parents[1]
TEST = 'tests/native_tu15_frame_record_step_tests.cpp'
UNITS = ('src/runtime/source_runtime_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
         'src/assets/cache_file_snapshot.cpp')
SOURCES = (TEST, *UNITS, 'src/runtime/source_runtime_write_protection.inc',
           'src/gameplay/objects/source_sandbox_special_tu15_generated.cpp',
           'src/gameplay/objects/native_tu15_record_iterator_start.hpp',
           'src/gameplay/objects/native_tu15_record_iterator_start_systems.hpp',
           'src/physics/physics_live_support_tu15_generated.cpp', 'src/physics/physics_live_world_tu15.cpp',
           'src/physics/native_tu15_frame_tick.cpp', 'tests/native_tu15_motion_transfer_common.hpp',
           'tools/validate_native_frame_record_step_tu15.py', 'tools/native_frame_misc_replacements.py',
           'tools/native_record_search_replacements.py', 'tools/validate_native_tu15_prt_helpers.py',
           'tools/observe_native_campaign_ai_vector_math_tu15.cpp',
           *(f'src/physics/runtime/native_tu15_{name}.hpp' for name in (
               'frame_record_step', 'frame_record_step_kernel', 'record_iterator',
               'record_iterator_systems', 'record_search', 'frame_search', 'frame_search_kernel',
               'object_tick', 'motion_transfer_policy', 'frame_live_state', 'live_support_fp_scope')))
CONTROLS = (
    'HALO2_REFERENCE_FRAME_RECORD_STEP',
    'HALO2_REFERENCE_FIRST_PERSON_MODEL_PREPARATION',
    'HALO2_VERIFY_FIRST_PERSON_MODEL_PREPARATION',
    'HALO2_REFERENCE_FIRST_PERSON_UNIT',
    'HALO2_VERIFY_FIRST_PERSON_UNIT',
    'HALO2_REFERENCE_FRAME_FIRST_PERSON_MODELS',
    'HALO2_REFERENCE_SANDBOX_OBJECT_ATTACHMENT',
    'HALO2_VERIFY_SANDBOX_OBJECT_ATTACHMENT',
    'HALO2_REFERENCE_RECORD_ITERATOR_START',
    'HALO2_VERIFY_RECORD_ITERATOR_START',
    'HALO2_REFERENCE_RECORD_ITERATOR',
    'HALO2_VERIFY_RECORD_ITERATOR',
    'HALO2_REFERENCE_RECORD_SEARCH',
    'HALO2_REFERENCE_FRAME_SEARCH',
    'HALO2_REFERENCE_WRITE_DISPATCH',
    'HALO2_REFERENCE_SOURCE_CALL_WORD_STORES',
    'HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS',
    'HALO2_REFERENCE_SCALAR_STACK_POPS',
    'HALO2_CENSUS_NATIVE_BRIDGES',
    'HALO2_LIVE_DISPATCH_STATS',
    'HALO2_REFERENCE_NATIVE_FRAME_TICK',
    'HALO2_REFERENCE_INSTRUCTION_CALLBACKS',
    'HALO2_REFERENCE_LITERAL_INSTRUCTIONS',
    'HALO2_INSTRUCTION_CENSUS',
)

def emit(source, output):
    parents=(source/'src/gameplay/objects/source_sandbox_special_tu15_generated.cpp').read_text()
    support=(source/'src/physics/physics_live_support_tu15_generated.cpp').read_text()
    pins={}
    def owner(unit,key):
        found=body(unit,key)
        if not found or digest(found)!=OWNERS[key]['pin']: raise ValueError('Changed body '+key)
        pins[key]=digest(found)
        return reference(key,found)+found[0].replace('{','{'+prefix(key,found),1)
    def state(unit):
        match=re.search(r'struct LiveState : physics_world_runtime_detail::WorldState \{.*?\n\};\nusing WorldState=LiveState;',unit,re.S)
        return 'using namespace physics_world_runtime_detail;\n'+match[0]+'\n'
    def function(unit,key):
        return next(line for line in unit.splitlines() if line.startswith('std::uint32_t '+key+'('))+'\n'
    search=body(support,'1e5810')[0]
    if replace_record_search(support)!=support:
        raise ValueError('Missing 1E5810 owner')
    pins['1e5810']=hashlib.sha256(search.encode()).hexdigest()
    if body(parents,'1e5250') or 'case 0x1e5250u:run_1e5250(s);break;' not in support:
        raise ValueError('Changed live support binding')
    tick=(source/'src/physics/native_tu15_frame_tick.cpp').read_text()
    entry=re.search(r'namespace halo2::native_frame_record_step \{.*?\n\}\n\}',tick,re.S)[0]
    live='namespace halo2::native_split_physics_live_support_tu15_generated {\n'
    extend=re.search(r'std::uint32_t sign_extend\(.*?\n\}',support,re.S)[0]
    live+=state(support)+extend+'\n'+function(support,'canonical_branch')+search+'\n'+owner(support,'1e5250')+'\n}\n'
    parent='namespace halo2::sandbox {\n'+state(parents)+function(parents,'selected')
    parent+='static void dispatch(WorldState &s,std::uint32_t target,std::uint32_t site,bool tail){s.required(site,target,tail);}\n'
    parent+=owner(parents,'1d3f90')+'\n}\n'
    data=live+parent+entry+'\n'
    output.write_text(data)
    pins['mini']=hashlib.sha256(data.encode()).hexdigest()
    return pins


G, D, S = 0x4f0000, 0x61000000, 0x62000000
REGIONS = ((G, 4096), (D, 4096), (S, 4096))
ENTRIES = (0x1d3f90, 0x1e5250, 0x1e5810)
ANY = 0x030000d9

def generate(image):
    rng=random.Random(0x1d3fb6)
    rows=[]
    for n in range(160):
        shape=n%20
        key1=0x0100abcd
        key2=0x0200bcde
        if n//20%2: key1=0x80001001
        if n//40%2: key2=0xfffffff1
        if n>=120:
            key1,key2=[(key1,ANY),(ANY,key2),(ANY,ANY),(key1,key2)][n%4]
        banks={base:bytearray(rng.randbytes(size)) for base,size in REGIONS}
        top=S+0x700+(n*4)%0xb0
        ebp=top+0xa4
        it=ebp-0x2c
        src=D+0xa0
        if shape==19: src=it-0x68
        def put(address,*values):
            base=address & ~4095
            struct.pack_into('<'+'I'*len(values),banks[base],address-base,*(v&0xffffffff for v in values))
        table=D+0x100
        definition=D+0x220
        put(G+0x414,table)
        put(table+0x18,definition)
        put(src+0x68,0x83700001)
        put(src+0x70,key1,key2)
        stage=[0,0,0,0,1,2,3,4,0,0,0,0,0,0,0,3,2,1,0,0][shape]
        index=[-1,0,1,2,-1,-1,-1,0,-1,-1,-1,-1,0,32767,0,-1,0,3,1,-1][shape]
        if shape==19:
            # The tag aliases the previous record. The key words remain in order.
            put(it,0x83700001,0x44332211)
            put(it+8,(stage<<16)|(index&65535),key2,0)
            key1=(stage<<16)|(index&65535)
        else: put(it,0x173,0xdeadc0de,(stage<<16)|(index&65535),-1,-1)
        first=D+0x300
        roots=[key1,ANY]
        if shape==8: roots=[]
        if shape==9: roots=[ANY]
        if shape==10: roots=[key1]
        if shape==11: roots=[key1,key1,ANY]
        if shape==18: roots=[0x80000001,0xffffffff,key1,ANY,0x7fffffff]
        put(definition+0x34,len(roots),first)
        signed=lambda k:(k^0x80000000)
        for j,a in enumerate(sorted(roots,key=signed)):
            second=D+0x400+0x80*j
            children=[key2,ANY]
            if shape==10: children=[]
            if shape==11: children=[key2,key2,ANY]
            if shape==15: children=[key2]
            if shape==16: children=[ANY]
            if shape==18: children=[0x80000001,0xffffffff,key2,ANY,0x7fffffff]
            put(first+20*j,a,len(children),second)
            for k,b in enumerate(sorted(children,key=signed)):
                count=1
                if shape==2: count=3
                if shape==3: count=0
                if shape==12: count=2 if b==ANY else 1
                if shape==14: count=0xffffffff
                if shape==17: count=2
                if shape==18: count=8
                records=D+0x700+64*(j*5+k)
                put(second+k*20,b,0,0,count,records)
                for z in range(8):put(records+8*z,rng.getrandbits(32),rng.getrandbits(32))
        gp=[rng.getrandbits(32) for _ in range(8)]
        gp[0],gp[1],gp[4],gp[5]=src,it,top,ebp
        matrix,source=rng.getrandbits(32),rng.getrandbits(32)
        put(top,0x16b727,matrix,source)
        rows.append(dict(id=n, name=f'iterator-{shape}-{n}', entry=0x1d3f90, gp=gp, return_pc=0x16b727,
                         stop_before_entries=[0x16b727], strict_writes=True, max_steps=3000,
                         xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                         eflags=0x202|(rng.getrandbits(12)&0x8d5),
                         before_fp=[(0x7f,0x27f,0x37f)[n%3]|(((n//3)%4)<<10),
                                    0x4100 | (n&31),
                                    0x1f80 | (((n//4)%4)<<13) | (n&63) | ((n//11%2)*0x8040)],
                         live_x87=[], matrix=matrix, source=source,
                         branch=image.read(0x1e5350,16).hex(),
                         banks=[dict(address=base,before=bytes(data).hex()) for base,data in banks.items()]))
    return rows

def physical(image,scratch):
    rows=generate(image)
    result,proof=physical_original(image,rows,scratch,entries=ENTRIES,regions=REGIONS,
        trace_calls=[dict(entry=p,arguments=3 if p==0x1e5810 else 0,gp=True,xmm=True)
                     for p in (0x1e5250,0x1e5810,0x1d3fbb)],
        trace_extended=True,preserve_x87_prefix=True,capture_boundary_x87=True)
    sites=set()
    hits=ordered=searches=0
    for row,end in zip(rows,result['cases'],strict=True):
        assert row['id']==end['id'] and end['completed'] and end['stopped_at']==0x16b727 and end['live_x87_unchanged']
        assert end['boundary_gp'][4]==row['gp'][4]+4 and end['calls'][0]['entry']==0x1e5250
        assert end['calls'][-1]['entry']==0x1d3fbb
        assert all(c['entry']==0x1e5810 for c in end['calls'][1:-1])
        assert end['calls'][0]['gp'][4]==row['gp'][4]-12 and end['calls'][0]['gp'][6]==row['gp'][1]
        assert end['boundary_gp'][0]&255 in [0,1]
        hits+=end['boundary_gp'][0]&255
        searches+=len(end['calls'])-2
        ordered+=len(end['writes'])
        sites.update(end['executed_sites'])
        row.update(final_gp=end['boundary_gp'],final_eflags=end['boundary_eflags'],final_xmm=end['boundary_xmm'],
                   final_fp=end['after_fp'],writes=end['writes'],child=end['calls'][0],resume=end['calls'][-1],
                   searches=len(end['calls'])-2)
        for initial,final in zip(row['banks'],end['banks'],strict=True):
            assert initial['address']==final['address']
            initial['after']=final['after']
    proof.update(xbe_sha256=PIN,success=hits,exhausted=len(rows)-hits,ordered=ordered,sites=len(sites),searches=searches,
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
        af = row.get('entry_af_each')
        expected = dict(pairs=872, physical=160, ordered_each=8318, stops=66, stale_refusals=320,
                        direct=0 if control else 368, checked=872 if control else 504, entry_af_each=af)
        if row != expected or not isinstance(af, int) or not 0 <= af <= len(rows):
            raise ValueError(f'Unexpected {control} comparisons {row}')
        counters = re.findall(r'^Native record step: (.*)$', proc.stderr, re.MULTILINE)
        if counters != ([] if control else [
                'calls=1784 direct=646 records=344 exhausted=302 policy=928 frame=168 faults=42']):
            raise ValueError(f'Unexpected {control} counters {counters}')
        results[control or 'direct'] = dict(**row, counters=counters)
    failures = []
    for name, path, message in (
            ('final flags', ('final_eflags',), 'Xbox iterator exit state differs'),
            ('child flags', ('child', 'eflags'), 'unexplained child flags'),
            ('resume flags', ('resume', 'eflags'), 'physical child result differs'),
            ('store pc', ('writes', 0, 'instruction'), 'Xbox iterator ordered stores differ')):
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
        out['thread_cpu_ns_per_success_and_exhaustion'] = json.loads(proc.stdout)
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
        pins = emit(ROOT, work / 'record_step_owners.inc')
        rows, authority = physical(Xbe(args.xbe), work)
        if (authority['sites'], authority['success'], authority['exhausted'], authority['ordered'],
                authority['searches'], authority['unvisited']) != (152, 86, 74, 8318, 636, []):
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
            raise ValueError('Inputs changed during the iterator comparison')
        report.update(physical=authority, pins=pins, sources=hashes, compiler_command=command,
                      sanitizers=args.sanitizers, retained_large_artifacts=[])
    report['passed'] = not work.exists()
    if not report['passed']:
        raise RuntimeError('Iterator scratch was retained')
    if args.report:
        args.report.parent.mkdir(exist_ok=True, parents=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report['results']['direct']))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
