#!/usr/bin/env python3
"""Compare installed MOPP diagonal, key and slab paths to both owners and TU1.5."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import struct
import subprocess

from validate_native_collection_math_tu15 import ROOT, PIN, fingerprints, physical_original, sha
import native_mopp_ray_traversal_replacements as ray
from specialize_native_operands import prepare_operands, specialize

TEST = ROOT / 'tests/native_tu15_mopp_ray_sum_offset_tests.cpp'
OWNERS = ('src/gameplay/units/death_cycle_runtime_tu15_generated.cpp',
          'src/campaign/ai/source_ai_frame_tu15_generated.cpp')
DIAGONALS = ((0x30AC06,0x30AC42,0x30ADC9),(0x30AC42,0x30AC84,0x30ADC9),
             (0x30AC84,0x30ACC6,0x30ADC9),(0x30ACC6,0x30AD0C,0x30ADC9))
ROUTES = DIAGONALS + (
          (0x30B437,0x30B477,0x30AE02),(0x30B477,0x30B4C0,0x30AE02),(0x30B4C0,0x30B51B,0x30AE02),
          (0x30B1DB,0x30B1F9,0x30B1F9),(0x30B17D,0x30B1DB,0x30B1F9))
BASE, STACK = 0x61000000, 0x61000180


def sources():
    files = (*OWNERS,'tools/native_mopp_ray_traversal_replacements.py','tools/specialize_native_operands.py',
             str(TEST.relative_to(ROOT)))
    return {**fingerprints(TEST.read_text(),__file__),**{file:sha(ROOT/file) for file in files}}


def extract(scratch,report):
    fragments, functions = [], []
    for file in OWNERS:
        raw=(ROOT/file).read_text()
        _,_,kind=ray.authenticate(raw)
        prepared,_=prepare_operands(raw,install_native_owners=True)
        original=ray.function(prepared,'run_30aa70')
        installed,owner=ray.install_prepared_entry(raw,prepared)
        if owner!=kind:
            raise ValueError('MOPP owner not recognized')
        active=ray.function(installed,'run_30aa70')
        actual,_=specialize(raw)
        if ray.function(actual,'run_30aa70')!=active:
            raise ValueError(f'{kind} installed MOPP body mismatch')
        start=prepared.index('std::uint32_t native_single_spill(')
        helper=prepared[start:prepared.index('\n}',start)+2]
        fragments.extend([f'namespace {kind} {{',helper])
        report.setdefault('owners',{})[kind]=dict(prepared=ray.digest(original),installed=ray.digest(active))
        for mode,body in (('source',original),('live',active)):
            calls=[]
            for entry,limit,target in ROUTES:
                code=body[body.index(f'L{entry:x}:'):body.index(f'L{limit:x}:')]
                name=f'{mode}_{entry:x}'
                fragments.append(f'void {name}(ProbeState &s) {{\n{code}\nL{target:x}: return;\n}}')
                calls.append(kind+'::'+name)
            functions.append('std::array{'+','.join(calls)+'}')
        fragments.append('}')
        for entry in ('30ac06','30ac42','30ac84','30acc6','30b437','30b1db','30b17d'):
            for candidate,reference in ((raw,prepared),(prepared,raw)):
                marker=f'L{entry}:'
                changed=candidate.replace(marker,marker+' /* modified */',1)
                if changed==candidate:
                    raise ValueError('missing mutation target')
                try:
                    if candidate is raw:
                        ray.install_prepared_entry(changed,reference)
                    else:
                        ray.install_prepared_entry(reference,changed)
                except ValueError:
                    report['refused_mutations']+=1
                else:
                    raise ValueError('Changed MOPP body was admitted')
    fragments.append('constexpr std::array nodes{'+','.join(functions)+'};')
    path=scratch/'ray_nodes.inc'
    path.write_text('\n'.join(fragments)+'\n')
    report['fragment_sha256']=sha(path)


def packets():
    rows,payload=[],bytearray()
    for stage,(entry,_,stop) in enumerate(ROUTES):
        for i in range(64):
            rng=random.Random(entry+i)
            data=bytearray(rng.randbytes(8192))
            variables=BASE+0x1280 if i%4==0 else STACK+(0x40,0x30,0x50,0x40)[i%4]
            code=BASE+0x1600
            points=BASE+0x1400 if i%8 else STACK+0x10
            if i%8==1:
                code=STACK+0x13
            if i%8==2:
                code=STACK+0x57
            if entry in (0x30B1DB,0x30B17D):
                # Vary every split of the two or six independently loaded
                # bytes. The return point precedes the endpoint comparison.
                left = 1 if entry == 0x30B1DB else 1+i%5
                code = BASE+4095-left
                variables, points = BASE+0x1280, BASE+0x1400
                struct.pack_into('<I',data,STACK-BASE+0x28,BASE+0x1500)
                struct.pack_into('<f',data,0x1514,0.5)
                struct.pack_into('<f',data,0x1294,0.25)
                struct.pack_into('<3f',data,0x1280,-4,0,3.25)
            # Include overlaps and exact fractions, then widely separated
            # exponents to exercise all four rounding modes on both endpoints.
            for n in range(8):
                exponent=rng.randrange(181)-90 if stage<len(DIAGONALS) and i%8>=2 else -4
                struct.pack_into('<f',data,points-BASE+n*4,(rng.randrange(4097)-2048)*2.**exponent)
            data[code-BASE+1]=[0,1,85,127,170,254,255,rng.randrange(256)][i%8]
            data[code-BASE+2]=[255,254,170,127,85,1,0,rng.randrange(256)][i%8]
            struct.pack_into('<3I',data,STACK-BASE,0x63000000,0x12345678,0x23456789)
            gp=[rng.getrandbits(32) for _ in range(3)]+[variables,STACK,0x61616161,code,points]
            if entry in (0x30B1DB,0x30B17D):
                gp[0]=(0x26 if entry==0x30B1DB else 0x29)+i%3
            depth=i%7
            flags=0x202|(rng.getrandbits(12)&0x8D5)
            xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)]
            fp=[(0x7F,0x27F,0x37F)[i%3] | (i%4<<10),0x4300 | ((-depth&7)<<11) | (i&63),
                0x1F80 | (i//4%4<<13) | (0x8040 if i&16 else 0)]
            rows.append(dict(id=len(rows),name=f'{entry:x}-{i}',entry=entry,before_fp=fp,xmm=xmm,gp=gp,
                             live_x87=['0000000000000080ff3f']*depth,eflags=flags,matrix=0x12345678,
                             source=0x23456789,stop_before_entries=[stop],max_steps=96,
                             banks=[dict(address=BASE,before=data.hex())]))
            payload+=struct.pack('<46I',stage,*fp,depth,*gp,flags,*sum(xmm,[]))+data
    return rows,payload


def compare(run,rows,original,*,control=False):
    start=0
    retained_c1=[]
    counts={f'{entry:x}':dict(cases=0,stores=0) for entry,_,_ in ROUTES}
    for row,source in zip(rows,original['cases'],strict=True):
        name=row['name']
        if not source['completed'] or source['id']!=row['id'] or source['stopped_at']!=row['stop_before_entries'][0]:
            raise ValueError(f'Original {name} failed to reach continuation')
        words=struct.unpack_from('<47I',run,start)
        start+=188
        pc,depth,n=words[-3:]
        extended=[run[start+10*i:start+10*i+10].hex() for i in range(depth)]
        start+=10*depth
        stores=[]
        for _ in range(n):
            site,address,size=struct.unpack_from('<3I',run,start)
            start+=12
            stores.append((site,address,run[start:start+size].hex()))
            start+=size
        written=[]
        for event in source['writes']:
            raw=bytes.fromhex(event['written'])
            for offset in range(0,len(raw),8):
                written.append((event['instruction'],event['address']+offset,raw[offset:offset+8].hex()))
        for label,actual,wanted in (('fp',list(words[:3]),source['after_fp']),('gp',list(words[3:11]),source['boundary_gp']),
                                     ('flags',words[11],source['boundary_eflags']),('xmm',list(words[12:44]),sum(source['boundary_xmm'],[])),
                                     ('pc',pc,max(source['executed_sites'])),('x87',extended,source['boundary_x87']),
                                     ('stores',stores,written)):
            if actual!=wanted:
                if control and label=='fp' and row['entry'] in {entry for entry,_,_ in DIAGONALS} and (
                        actual[1]&0x200==0 and [actual[0],actual[1]|0x200,actual[2]]==wanted):
                    retained_c1.append(name)
                    continue
                raise ValueError(f'{name} {label} {actual} expected {wanted}')
        if run[start:start+8192].hex()!=source['banks'][0]['after']:
            raise ValueError(f'{name} memory mismatch')
        start+=8192
        group=counts[f'{row["entry"]:x}']
        group['cases']+=1
        group['stores']+=n
    if start!=len(run):
        raise ValueError('Incomplete native output')
    return counts,retained_c1


def validate(args,scratch,report):
    from research_mp_sandbox_update_functions import Xbe
    if sha(args.xbe)!=PIN:
        raise ValueError('Wrong title update')
    report['source_sha256']=sources()
    extract(scratch,report)
    rows,payload=packets()
    binary=scratch/'ray'
    command=[args.compiler,'-std=c++20','-O2','-fno-fast-math','-frounding-math','-ffp-contract=off',
             '-pthread','-Wno-ignored-attributes','-Isrc','-Iinclude','-I'+str(scratch),str(TEST),'-o',str(binary)]
    if args.sanitizers:
        command[1:1]=['-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer']
    report.update(command=command,fixture_sha256=hashlib.sha256(payload).hexdigest(),xbe_sha256=PIN)
    build=subprocess.run(command,cwd=ROOT,capture_output=True,text=True,timeout=300)
    if build.returncode:
        raise RuntimeError(build.stderr[-4000:])
    for mode in ('direct','reference'):
        env=os.environ.copy()
        if mode=='reference':
            env['HALO2_REFERENCE_MOPP_RAY_TRAVERSAL']='1'
        run=subprocess.run([binary],env=env,input=payload,capture_output=True,timeout=90)
        info=run.stderr.decode(errors='replace')
        if run.returncode:
            raise RuntimeError(f'{mode} {info[-3000:]}')
        report[mode]=info.strip()
        if mode=='direct':
            # All branches belong to one dispatch table with shared suffixes.
            original,proof=physical_original(Xbe(args.xbe),rows,scratch,entries=(0x30AA70,),
                                             regions=((BASE,8192),),capture_boundary_x87=True)
            report['original']=proof
            report['counts'],_=compare(run.stdout,rows,original)
        else:
            _,missed=compare(run.stdout,rows,original,control=True)
            report['retained_control_missing_c1']=missed
            if not all(any(name.startswith(f'{entry:x}') for name in missed) for entry,_,_ in DIAGONALS):
                raise ValueError('All four diagonal rounding branches must be exercised')
            if not report['direct'].endswith(f' rounded={2*len(missed)}') or not info.strip().endswith(' rounded=0'):
                raise ValueError('Source and physical C1 differences disagree')
    if report['source_sha256']!=sources():
        raise ValueError('MOPP source changed during validation')
    report['passed']=True


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe',type=Path,required=True)
    parser.add_argument('--report',type=Path,required=True)
    parser.add_argument('--compiler',default='c++')
    parser.add_argument('--sanitizers',action='store_true')
    args=parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Use tools/run_test.py')
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    report=dict(passed=False,refused_mutations=0,scratch_owner=str(scratch),retained_large_artifacts=[])
    try:
        validate(args,scratch,report)
    except Exception as error:
        report.update(error=repr(error))
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k in ('passed','error','direct','reference','counts')}))
    return 0 if report['passed'] else 1


if __name__=='__main__':
    raise SystemExit(main())
