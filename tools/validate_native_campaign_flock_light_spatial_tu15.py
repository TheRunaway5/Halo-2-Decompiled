#!/usr/bin/env python3
"""Compare nonempty light-list retirement in the original flock caller."""

import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

from original_audio_cpu import OriginalAudioCpu
import validate_native_campaign_flock_object_detach_tu15 as detach

flock=detach.flock
ROOT=flock.ROOT
NATIVE='src/campaign/native_campaign_flock_light_spatial_tu15.hpp'
HEADS, REFERENCE_POOL, ENTRY_POOL, REFERENCES, ENTRIES, REFERENCE_BITS, ENTRY_BITS = (
    flock.BASE+offset for offset in (0x5110,0x5200,0x5300,0x5400,0x5600,0x5900,0x5910))
LIGHT_KEY=0x515b0001
NEW_SHAPES=('head_match','interior_match','no_match','empty_cluster','multiple_references','debug_references')
MATCHES={'head_match':2,'interior_match':2,'no_match':1,'empty_cluster':1,'multiple_references':6,'debug_references':6}
DECLARED=detach.declarations


def declarations(shape,seed):
    banks=DECLARED('empty_active_light',seed)
    raw=bytearray(banks[flock.BASE])+bytearray(0x1000)

    def put(address,value,width=4):
        index=address-flock.BASE
        raw[index:index+width]=(value&((1<<(width*8))-1)).to_bytes(width,'little')

    multi=shape in ('multiple_references','debug_references')
    debug=shape=='debug_references'
    reference_stride,entry_stride=(13,21) if debug else (12,24)
    light=detach.LIGHT_ROWS+0x110
    put(light+0x10,0x62840002)
    for pool,rows,stride,bits,indices,salt in (
            (REFERENCE_POOL,REFERENCES,reference_stride,REFERENCE_BITS,(1,2,4),0x6284),
            (ENTRY_POOL,ENTRIES,entry_stride,ENTRY_BITS,(1,2,3,4,7),0x7488)):
        for offset,value in ((0x20,8),(0x24,stride),(0x34,8),(0x38,max(indices)+1),(0x3c,len(indices)),
                             (0x44,rows),(0x48,bits)):
            put(pool+offset,value)
        put(pool+0x2a,8 if debug else 0,1)
        put(bits,sum(1<<index for index in indices))
        for index in indices:put(rows+index*stride,salt,2)

    for index,cluster,following in ((2,0,4 if multi else -1),(4,1,1),(1,-1,-1)):
        put(REFERENCES+index*reference_stride+4,cluster,2)
        put(REFERENCES+index*reference_stride+8,flock.NONE if following<0 else 0x62840000|following)
    for index,key,following in ((1,LIGHT_KEY^1,2),(2,LIGHT_KEY^2 if shape=='no_match' else LIGHT_KEY,3),
                                (3,LIGHT_KEY^3,-1),(4,LIGHT_KEY,-1),(7,LIGHT_KEY,-1)):
        put(ENTRIES+index*entry_stride+4,key)
        put(ENTRIES+index*entry_stride+8,flock.NONE if following<0 else 0x74880000|following)
    head=flock.NONE if shape=='empty_cluster' else 0x74880002 if shape=='head_match' else 0x74880001
    put(HEADS,head);put(HEADS+4,0x74880004);put(HEADS-4,0x74880007)
    banks[0x4ecbe0]=struct.pack('<III',HEADS,ENTRY_POOL,REFERENCE_POOL)
    banks[flock.BASE]=bytes(raw)
    return banks


def capture(cpu,image,code,shape,seed,composed):
    reference=detach.capture_composed if composed else detach.capture
    if shape not in NEW_SHAPES:return reference(cpu,image,code,shape,seed)
    banks=declarations(shape,seed)
    original=detach.declarations
    try:
        detach.declarations=lambda _shape,_seed:banks
        row=reference(cpu,image,code,'empty_active_light',seed)
    finally:
        detach.declarations=original
    stores=[store[0] for store in row['stores']]
    assert stores.count(0x16e8f8)==MATCHES[shape], (shape,stores.count(0x16e8f8))
    assert stores.count(0x1d311d)==(3 if shape.endswith('_references') else 1)
    assert (0x16e8d1 in stores and 0x16e8d8 in stores)==(shape=='debug_references')
    assert stores.count(0x1d3176)==stores.count(0xc5283)==1
    return dict(row,name=f'{shape}_{seed}',shape=shape)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    parser.add_argument('--composed',action='store_true')
    args=parser.parse_args()
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    image=flock.Xbe(flock.NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest()==flock.NEW_PIN
    shapes=NEW_SHAPES+('no_children','inactive_light','empty_active_light',*detach.UNOWNED)
    if args.composed:shapes+=('nongroup','group','tracking','reference','scheduled_reference','retiring_attached')
    with OriginalAudioCpu(image,scratch/'original.elf',0x27f,0x1f80) as cpu:
        code=flock._Code(image,'.text')
        rows=[capture(cpu,image,code,shape,seed,args.composed) for shape in shapes for seed in range(4)]
    fixture=scratch/'fixtures.json'
    fixture.write_text(json.dumps(rows,separators=(',',':')))
    probe=scratch/'compare.cpp'
    probe.write_text(detach.composed_probe() if args.composed else detach.PROBE)
    units=(detach.DETACHMENT,flock.DELETION) if args.composed else (detach.DETACHMENT,)
    names=(NATIVE,detach.HEADER,flock.NATIVE,flock.FLOCK_CALLER,*units,
           'src/physics/runtime/native_tu15_partition_removal.hpp',
           'src/physics/runtime/native_tu15_partition_removal_systems.hpp',
           'src/physics/runtime/native_tu15_datum_delete_abi.hpp','include/halo2/native_tu15_datum_delete_kernel.hpp',
           *(str(Path(module.__file__).relative_to(ROOT)) for module in (detach,flock)),
           str(Path(__file__).resolve().relative_to(ROOT)))
    pins={name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in names}
    compilers={}
    for compiler in ('g++','clang++'):
        output=scratch/compiler
        subprocess.run([compiler,'-std=c++20','-O2','-fno-fast-math','-ffp-contract=off','-frounding-math',
                        '-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-Iinclude','-Isrc',
                        str(probe),*units,'-o',str(output)],check=True,cwd=ROOT)
        compilers[compiler]=subprocess.check_output([output,fixture],text=True).strip()
        print(compilers[compiler],flush=True)
    assert all(hashlib.sha256((ROOT/name).read_bytes()).hexdigest()==pin for name,pin in pins.items())
    complete=sum(row['target']==flock.STOP if args.composed else row['complete'] for row in rows)
    report=dict(passed=True,original_sha256=flock.NEW_PIN,original_instructions_patched=False,
                composed=args.composed,shapes=Counter(row['shape'] for row in rows),complete_returns=complete,
                nonempty_returns=sum(row['shape'] in NEW_SHAPES for row in rows),native_declines=len(rows)-complete,
                released_reference_and_entry_datums=sum(sum(s[0]==0x16e8f8 for s in row['stores']) for row in rows),
                ordered_stores=sum(len(row['stores']) for row in rows),compilers=compilers,source_sha256=pins,
                owned_scratch=str(scratch),retained_large_artifacts=[])
    if args.composed:report['completed_ba570_calls']=sum('after_gp' in call for row in rows for call in row['calls'])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
