#!/usr/bin/env python3
"""Exercise the two 168F15 first-person camera producers and their existing product on TU1.5."""
import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import random
import struct
import subprocess
import sys
import tempfile
from unittest.mock import patch

import oracle_native_campaign_screen_lifecycle_tu15 as common
from research_mp_sandbox_update_functions import Xbe
from validate_native_collection_math_tu15 import ROOT, PIN, SOURCES, fingerprints, physical_original, sha
from validate_native_frame_object_updates_tu15 import matrix_metadata

TEST = 'tests/native_tu15_frame_camera_inputs_physical.cpp'
STACK, DATA, CAMERA, CONSTANT = 0x600fe000, 0x61000000, 0x4c6000, 0x46a000
SPECIAL = (0, 0x80000000, 1, 0x80000001, 0x007fffff, 0x00800000, 0x7f800000, 0xff800000,
           0x7f801234, 0xffc05678, 0x7fc09876, 0xff800321, 0x7f7fffff, 0xff7fffff, 0xbf800000, 0x3f800000)
RANGES = ((0x168f15,0x168f53),(0x144bf0,0x144ca2),(0x144090,0x1441bb),(0x145560,0x145671))


def samples(count):
    constant = bytearray(4096)
    struct.pack_into('<f',constant,0xd0,1.)
    rows = []
    for sample in range(count):
        rng = random.Random(0x168f1500+sample)
        stack, eye, camera = (bytearray(rng.randbytes(4096)) for _ in range(3))
        sp = STACK + 0x7c0 + (4*(sample%16))
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[3], gp[4], gp[5] = DATA+0x80, sp, sp+0x90
        flags = 0x202 | (rng.getrandbits(12) & 0x8d5)
        xmm = [[rng.getrandbits(32) for _ in range(4)] for _ in range(8)]
        fp = [(0x7f, 0x27f, 0x37f)[sample % 3] | ((sample % 4) << 10),
              0x4100 | ((sample % 8) << 11) | (sample & 63),
              0x1f80 | (((sample//4) % 4) << 13) | (0, 0x8040, 0x40, 0x8000)[(sample//16)%4] | (sample&63)]
        def rotation():
            return [rng.uniform(-1.0,1.0) for _ in range(12)]
        struct.pack_into('<9f',camera,0x5c0,*rotation()[:9])
        eye[0x80] |= 4
        # The adjustment is at eye + 0x2098.
        transform = bytearray(rng.randbytes(4096))
        struct.pack_into('<13f',transform,0x118,rng.uniform(-3.,3.),*rotation())
        if sample < 64:
            struct.pack_into('<I',transform,0x118,SPECIAL[sample%16])
            for i in range(9):
                struct.pack_into('<I',camera,0x5c0+i*4,rng.choice(SPECIAL))
            for i in range(12):
                struct.pack_into('<I',transform,0x11c+i*4,rng.choice(SPECIAL))
        elif sample%3 == 1:
            struct.pack_into('<f',transform,0x118,1.)
        for mode in ('basis','inverse','composed','no_override'):
            start, end = (0x168f27, 0x168f2c) if mode=='basis' else (
                (0x168f3d,0x168f42) if mode=='inverse' else (0x168f15,0x168f53))
            initial = gp.copy()
            if mode=='basis':
                initial[0],initial[1],initial[2],initial[6] = 0x4c65d8,0x4c65cc,sp+0x40,0x4c65c0
            if mode=='inverse':
                initial[0],initial[1] = sp+12,DATA+0x2118
            if mode=='no_override':
                eye[0x80] &= ~4
            inputs = ((STACK,stack),(DATA,eye),(DATA+0x2000,transform),(CAMERA,camera),(CONSTANT,constant))
            head = struct.unpack_from('<3I',stack,sp-STACK)
            rows.append(dict(id=len(rows),name=f'{sample}-{mode}',sample=sample,entry=start,stop_pc=end,
                             gp=initial,eflags=flags,before_fp=fp,live_x87=[],xmm=xmm,mode=mode,
                             return_pc=head[0],matrix=head[1],source=head[2],max_steps=384,strict_writes=True,
                             banks=[dict(address=at,before=b.hex()) for at,b in inputs]))
    return rows


def run_original(image, rows, scratch):
    with patch.object(common, 'metadata', matrix_metadata):
        return physical_original(image,rows,scratch,entries=(0x168ded,0x144bf0,0x144090,0x145560),
                                 regions=tuple((b,4096) for b in (STACK,DATA,DATA+0x2000,CAMERA,CONSTANT)),
                                 trace_calls=[dict(entry=at,arguments=n,gp=True,xmm=True) for at,n in
                                              ((0x144bf0,0),(0x144090,0),(0x145560,1))],
                                 trace_extended=True,capture_boundary_x87=True)

PINS = ('d52f008f62e121367665f16b59c3055306afda4dbeea03b99f9835e675c71642',
        '70cf324ebfbc402707aea406b727572e20f05ce229f897701a817af46691878a',
        'ea092cc83b80165237596e9af9e5701478cd25ad55f8e79c37192c81789cb852',
        '3f83cab8ed77025312ffbb1c425a0c5907affa8c5be1f7f771e594601e251686')


def digest(b):
    return hashlib.sha256(b).hexdigest()


def sources():
    paths = fingerprints(f'#include "{Path(TEST).name}"\n', __file__)
    for path in ('tools/validate_native_frame_object_updates_tu15.py',
                 'tools/oracle_native_campaign_screen_lifecycle_tu15.py',
                 'tools/research_mp_sandbox_update_functions.py',
                 'tools/observe_native_campaign_ai_vector_math_tu15.cpp',
                 'src/physics/physics_live_world_tu15.cpp','src/physics/physics_live_entries_tu15.hpp'):
        paths[path] = sha(ROOT/path)
    return paths


def build(args, folder):
    binary = folder/'camera'
    command = [args.compiler,'-std=c++20','-O2','-DHALO2_NATIVE_FRAME_TICK=1','-DNDEBUG',
               '-fno-fast-math','-ffp-contract=off','-frounding-math','-ffunction-sections',
               '-fdata-sections','-Wl,--gc-sections','-pthread','-Isrc','-Iinclude',
               TEST,*SOURCES,'-o',str(binary)]
    if args.sanitizers:
        command[1:1] = ['-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer']
    if args.trace_direct:
        command[1:1] = ['-DHALO2_CAMERA_INPUT_TRACE','-fno-builtin-memmove','-Wl,--wrap=memmove']
    subprocess.run(command,cwd=ROOT,check=True,timeout=360)
    return binary, command


def run(binary, rows, switch=None):
    env = {k:v for k,v in os.environ.items() if not k.startswith('HALO2_') or k=='HALO2_TEST_SCRATCH'}
    control = switch is not None
    if switch:
        env['HALO2_'+switch] = '1'
    packet = ''.join(json.dumps(row,separators=(',',':'))+'\n' for row in rows)
    proc = subprocess.run([binary]+(['--controls'] if control else []), env=env,
                          text=True, capture_output=True,input=packet,timeout=200)
    outputs = [json.loads(line) for line in proc.stdout.splitlines()]
    if proc.returncode or len(outputs)!=len(rows):
        raise ValueError(f'Host stopped after {len(outputs)} cases under {switch}: {proc.stderr[-1200:]}')
    return outputs


def compare(row, original, result, trace, totals):
    name = row['name']
    writes = [[w['address'],w['before'],w['written']] for w in original['writes']]
    mode = row['mode']
    wanted_calls = {'basis':[0x144bf0],'inverse':[0x144090],'no_override':[0x144bf0],
                    'composed':[0x144bf0,0x144090,0x145560]}
    if [call['entry'] for call in original['calls']]!=wanted_calls[mode]:
        raise ValueError(f'{name} unexpected original children')
    if len(writes)!={'basis':20,'inverse':15,'composed':46,'no_override':20}[mode]:
        raise ValueError(f'{name} unexpected physical stores')
    for bank in original['banks']:
        if bank['address']!=STACK and bank['after']!=next(
                source['before'] for source in row['banks'] if source['address']==bank['address']):
            raise ValueError(f'{name} changed a camera input')
    if not original['live_x87_unchanged'] or original['boundary_x87']:
        raise ValueError(f'{name} unexpected x87 result')
    for key,source in (('gp','boundary_gp'),('flags','boundary_eflags'),('xmm','boundary_xmm'),('fp','after_fp')):
        if result[key]!=original[source]:
            raise ValueError(f'{name} {key} native {result[key]} original {original[source]}')
    if result['count']!=len(writes):
        raise ValueError(f'{name} serial {result["count"]} original {len(writes)}')
    if trace and result['stores']!=writes:
        for i,(a,b) in enumerate(zip(result['stores'],writes,strict=True)):
            if a!=b:
                raise ValueError(f'{name} wrong write {i} native {a} original {b}')
        raise ValueError(f'{name} wrong write count')
    stack = next(b['after'] for b in original['banks'] if b['address']==STACK)
    if stack!=result['stack']:
        raise ValueError(f'{name} wrong final camera stack')
    end = {'basis':0x144ca1,'no_override':0x168f2c,'composed':0x14566e,
           'inverse':0x1441ba if writes[-1][0]==row['gp'][4]+60 and
                     original['writes'][-1]['instruction']==0x1441b7 else 0x1441af}
    if result['pc']!=end[mode]:
        raise ValueError(f'{name} cursor {result["pc"]:x} expected {end[mode]:x}')
    totals[mode]+=1
    totals['instructions']+=original['original_instructions']
    totals['stores']+=len(writes)
    totals['traced_stores']+=len(result['stores'])
    totals['cleared']+=end[mode]==0x1441ba


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe',type=Path,required=True)
    parser.add_argument('--report',type=Path,required=True)
    parser.add_argument('--compiler',default='clang++')
    parser.add_argument('--sanitizers',action='store_true')
    parser.add_argument('--trace-direct',action='store_true')
    parser.add_argument('--count',type=int,default=128)
    args=parser.parse_args()
    if args.count<1 or sha(args.xbe)!=PIN:
        raise ValueError('Expected English Xbox TU1.5 and a positive sample count')
    image=Xbe(args.xbe)
    if tuple(digest(image.read(a,b-a)) for a,b in RANGES)!=PINS:
        raise ValueError('Changed TU1.5 camera producer')
    report=dict(passed=False,source_sha256=sources(),argv=sys.argv,xbe=PIN,regions=RANGES,pins=PINS,
                retained_large_artifacts=[])
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as work:
        path=Path(work)
        try:
            binary,report['command']=build(args,path)
            rows=samples(args.count)
            report['samples_sha256']=digest(json.dumps(rows,sort_keys=True).encode())
            outputs=run(binary,rows)
            report['result_sha256']=digest(json.dumps(outputs,sort_keys=True).encode())
            checks={}
            for switch in ('','REFERENCE_FRAME_CAMERA_INPUTS','REFERENCE_FRAME_CAMERA_PRODUCT',
                           'REFERENCE_BASIS_MATRIX','VERIFY_BASIS_MATRIX','REFERENCE_AFFINE_INVERSE',
                           'REFERENCE_FRAME_GATHER','REFERENCE_NATIVE_FRAME_TICK','REFERENCE_WRITE_DISPATCH',
                           'REFERENCE_FIRST_PERSON_MODEL_PREPARATION','VERIFY_FIRST_PERSON_MODEL_PREPARATION',
                           'REFERENCE_INSTRUCTION_CALLBACKS','INSTRUCTION_CENSUS'):
                values=[x['refusals'] for x in run(binary,rows[:2],switch)]
                if values!=([2,2] if switch else [19,20]):
                    raise ValueError(f'Wrong controls {switch} {values}')
                checks[switch or 'default']=sum(values)
            report['controls']=checks
            observed,_=run_original(image,rows,path)
            totals=Counter()
            report['totals']=totals
            for row,actual,original in zip(rows,outputs,observed['cases'],strict=True):
                compare(row,original,actual,args.trace_direct,totals)
            if sources()!=report['source_sha256'] or sha(args.xbe)!=PIN:
                raise ValueError('Source changed during camera comparison')
            report['passed']=True
            print(json.dumps(totals))
        except Exception as exc:
            report['error']=str(exc)
            raise
        finally:
            args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
