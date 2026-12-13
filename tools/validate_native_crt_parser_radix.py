#!/usr/bin/env python3
"""Compare parser integer argument setup and radix selection with original i386."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess

from oracle_smg_firing_1_1 import Xbe, _Code
from validate_native_crt_bounded_utf16 import hardware_with_input_controls
from validate_native_crt_parser_emission_binding import cfg, run, sha
from validate_native_crt_parser_emission import DRIVER
from validate_native_crt_parser_frame import word
from validate_native_tu15_crt_divide import ABI_KEYS, PROFILES, fixture


HEADER='src/physics/runtime/native_tu15_crt_parser_radix.hpp'
ENTRIES=(0x32d585,0x32d589,0x32d590,0x32d760,0x32d763,0x32d78c)
COLLECT,NORMALIZE=0x32d7d0,0x32d7f8
PINS={
    'tu15':'d199b3dfc57d674c9cf99c759f3d881fd7817c7edf9acbb453be069d75b228fa',
    'mappack11':'85a9a947ef5b801dd76f21655494a35af5128a9c2ad2a0678dc0a61879316514',
}


def fixtures(delta):
    frame,args=0x61218000,0x61310000
    def make(i,entry,flags=0,bias=39):
        row=fixture(i,entry-delta,0,0)
        row.update(parser_radix=True,exit_entry=(NORMALIZE if flags&0x8000 else COLLECT)-delta)
        gp=row['entry_abi']['gp']; gp[4:6]=[frame-0x25c,frame]; gp[1]=bias
        stack=bytearray(0x500)
        for offset,value in ((0x10,args),(-4,flags),(-0x10,10),(-0x2c,bias),(-0x1c,11)):
            stack[0x400+offset:0x404+offset]=word(value)
        row['initial_banks']=[dict(address=address,hex=raw.hex()) for address,raw in (
            (frame-0x400,stack),(args,word(0x12345678)+word(0xff112233)+bytes(16)))]
        return row
    rows=[make(n,entry,flags,bias) for n,(entry,flags,bias) in enumerate(
        (entry,flags,bias) for entry in ENTRIES for flags in (0,0x80,0x8000,0x8080) for bias in (7,39))]
    directed=make(100,ENTRIES[0]); directed['exit_entry']=NORMALIZE-delta
    directed['mutation']=dict(site=0x32d590-delta,gp=[],words=[[frame-4,0x8040],[args+4,0x7123abcd]])
    faults=[]
    unmapped=0x61501000
    for entry,site,reg,value,width,write in (
            (ENTRIES[1],0x32d589,5,unmapped+0x10,4,True),
            (ENTRIES[0],0x32d5a3,1,unmapped,4,False),
            (ENTRIES[0],0x32d5a5,1,unmapped-4,4,False),
            (ENTRIES[3],0x32d77d,5,unmapped+0x17,1,True)):
        row=make(101+len(faults),entry,0x8080)
        row['mutation']=dict(site=site-delta,gp=[[reg,value]])
        row.update(exit_entry=site-delta,fault=dict(instruction=site-delta,address=unmapped,width=width,write=write))
        faults.append(row)
    return rows,directed,faults,make(999,0x32d593)


def verify(label,binary,directory,sites,execute,tracer_pin):
    directory.mkdir()
    path,pin,delta,_=PROFILES[label]
    assert sha(path)==pin
    code=_Code(Xbe(path),'.text')
    own={p-delta for p in sites}
    listing=''.join(f'{p:08x} {code.at(p).bytes.hex()} {code.at(p).mnemonic} {code.at(p).op_str}\n' for p in sorted(own))
    assert sha256(listing.encode()).hexdigest()==PINS[label]
    paired=dict(address_map={},entries={f'{p-delta:x}':p-delta for p in ENTRIES},
                instruction_map={f'{p:x}':p for p in own})

    def capture(rows,name):
        return execute(dict(image='1.1' if delta else '1.5',cases=rows),paired,directory/name)

    normal,directed,faults,invalid=fixtures(delta)
    full=capture([*normal,directed,*faults],'resumes-and-faults')
    prefixes={}
    for row,result in zip(normal,full['cases'][:len(normal)],strict=True):
        for pc in result['instructions']:
            prefixes.setdefault(pc,dict(row,id=200+len(prefixes),exit_entry=pc))
    assert set(prefixes)==own
    halted=capture(list(prefixes.values()),'prefixes')
    inputs=directory/'inputs.json'
    inputs.write_text(json.dumps([*normal,directed,*faults,*prefixes.values()],separators=(',',':')))
    actual=json.loads(run([binary,label,inputs]))
    for expected,(raw,literal) in zip([*full['cases'],*halted['cases']],actual,strict=True):
        tag=label,expected['id'],hex(expected['exit_entry'])
        assert raw==literal,tag
        for key in ABI_KEYS:
            assert raw[key]==expected['exit'][key],(tag,key,raw[key],expected['exit'][key])
        for key in ('instructions','writes','final_banks'):
            assert raw[key]==expected[key],(tag,key)
        assert raw['access_fault']==expected.get('observed_read_fault'),tag
    inputs.write_text(json.dumps([invalid],separators=(',',':')))
    rejected=subprocess.run([binary,label,inputs],capture_output=True,text=True,timeout=30)
    assert rejected.returncode==1 and rejected.stderr.strip()=='Unverified CRT parser radix entry'
    return dict(image_sha256=pin,listing_sha256=PINS[label],qualified_sites=len(own),
                continuations=len(normal),prefixes=len(prefixes),comparisons=len(actual)*2,
                original_steps=sum(result['single_stepped_original_instructions'] for result in (full,halted)),
                observer_changes=1,physical_unmapped_faults=len(faults),rejected_alternate_entry=1,
                original_instruction_patches=full['original_instruction_patches'],tracer_sha256=tracer_pin)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--report',type=Path,required=True)
    p.add_argument('--compiler',default='clang++')
    p.add_argument('--sanitize',action='store_true')
    args=p.parse_args()
    if 'HALO2_TEST_SCRATCH' not in os.environ:
        p.error('Run through tools/run_test.py')
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    outcome=dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[])
    sources=(HEADER,DRIVER,__file__,'tools/validate_native_crt_bounded_utf16.py','tools/oracle_sandbox_first_person_hardware_tu15.py')
    outcome['source_sha256']={str(path):sha(path) for path in sources}
    args.report.parent.mkdir(parents=True,exist_ok=True)
    try:
        _,_,all_sites,_=cfg()
        sites={pc for pc in all_sites if 0x32d585<=pc<0x32d5b3 or 0x32d760<=pc<0x32d7a6}
        assert len(sites)==27
        binary=scratch/'parser-radix'
        command=[args.compiler,'-std=c++20','-O2','-fno-fast-math','-Isrc','-Iinclude','-Itests',
                 '-DHALO2_TEST_CRT_PARSER_RADIX','-DHALO2_TEST_NATIVE_FORMATTER_FLUSH',DRIVER,'-o',binary]
        if args.sanitize:
            command.extend(('-fsanitize=address,undefined','-fno-omit-frame-pointer','-fno-sanitize-recover=all'))
        outcome['compile_command']=list(map(str,command))
        run(command,timeout=420)
        execute,tracer_pin=hardware_with_input_controls(scratch)
        with ThreadPoolExecutor(2) as pool:
            work={label:pool.submit(verify,label,binary,scratch/label,sites,execute,tracer_pin) for label in PROFILES}
            outcome['profiles']={label:job.result() for label,job in work.items()}
        assert all(sha(path)==expected for path,expected in outcome['source_sha256'].items()),'Source cohort changed during verification'
        outcome['passed']=True
    except BaseException as error:
        outcome['error']=repr(error)
        raise
    finally:
        args.report.write_text(json.dumps(outcome,indent=2,sort_keys=True)+'\n')


if __name__=='__main__':
    main()
