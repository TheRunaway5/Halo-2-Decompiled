#!/usr/bin/env python3
"""Compare native character/count descriptor and shared-length finalization."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import struct
import subprocess

from oracle_smg_firing_1_1 import Xbe, _Code
from validate_native_crt_bounded_utf16 import hardware_with_input_controls
from validate_native_crt_parser_emission_binding import cfg, run, sha
from validate_native_crt_parser_emission import DRIVER
from validate_native_crt_parser_frame import word
from validate_native_tu15_crt_divide import ABI_KEYS, PROFILES, fixture


HEADER='src/physics/runtime/native_tu15_crt_parser_text_finalize.hpp'
CHARACTER, SCRATCH, COUNTED, SUBTRACT, SAVE, RESUME = (0x32d5b3,0x32d5c3,0x32d5d1,0x32d6d9,0x32d8a5,0x32d8a8)
ENTRIES=(CHARACTER,SCRATCH,COUNTED,SUBTRACT,SAVE)
PINS={
    'tu15':'99c83948dcea44c715b209197cc533bd8155d89c8b1d113d20623af220c883be',
    'mappack11':'3ccddb57fdd8796672ab17d74232f1bb83f17c37034a79c61c8406a7357c7565',
}


def fixtures(delta,image):
    frame,args,descriptor,text=0x61218000,0x61310000,0x61310100,0x61310300
    null_text=0x41bdb4 if delta else 0x41f824
    def make(i,entry,wide=False,count=5,present=True,data=True,value=0xa1):
        row=fixture(i,entry-delta,0,0)
        row.update(parser_text_finalize=True,exit_entry=RESUME-delta)
        gp=row['entry_abi']['gp']; gp[0]=args+4 if entry==CHARACTER else value
        gp[2]=value-5; gp[4:6]=[frame-0x25c,frame]
        stack=bytearray(0x500)
        stack[0x410:0x414]=word(args)
        stack[0x3fc:0x400]=word(0x800 if wide else 0)
        stack[0x3dc:0x3e0]=word(17)
        pointed=descriptor if present else 0
        argument=value if entry==CHARACTER else pointed
        row['initial_banks']=[dict(address=address,hex=raw.hex()) for address,raw in (
            (frame-0x400,stack),(args,word(argument)),
            (descriptor,struct.pack('<HHI',count&0xffff,0x1234,text if data else 0)),
            (text,b'hello\0'),(null_text,image.read(null_text,12)))]
        return row
    rows=[make(0,CHARACTER),make(1,SCRATCH),make(2,SUBTRACT),make(3,SAVE)]
    for wide in (False,True):
        for count in (0,1,5,-1,-5,32767,-32768):
            rows.append(make(len(rows),COUNTED,wide,count))
        rows.append(make(len(rows),COUNTED,wide,present=False))
        rows.append(make(len(rows),COUNTED,wide,data=False))
    directed=make(100,COUNTED,wide=False)
    directed['mutation']=dict(site=0x32d5e6-delta,gp=[],words=[[frame-4,0x800],[descriptor,0xfffb]])
    faults=[]
    unmapped=0x61501000
    for entry,site,reg,value,width,write in (
            (CHARACTER,0x32d5b3,0,unmapped+4,1,False),(COUNTED,0x32d5df,0,unmapped-4,4,False),
            (COUNTED,0x32d5ea,0,unmapped,2,False),(SAVE,0x32d8a5,5,unmapped+0x10,4,True)):
        row=make(101+len(faults),entry)
        row['mutation']=dict(site=site-delta,gp=[[reg,value]])
        row.update(exit_entry=site-delta,fault=dict(instruction=site-delta,address=unmapped,width=width,write=write))
        faults.append(row)
    return rows,directed,faults,make(999,CHARACTER+3)


def verify(label,binary,directory,sites,execute,tracer_pin):
    directory.mkdir()
    path,pin,delta,_=PROFILES[label]
    assert sha(path)==pin
    image=Xbe(path); code=_Code(image,'.text')
    own={p-delta for p in sites}
    listing=''.join(f'{p:08x} {code.at(p).bytes.hex()} {code.at(p).mnemonic} {code.at(p).op_str}\n' for p in sorted(own))
    assert sha256(listing.encode()).hexdigest()==PINS[label]
    paired=dict(address_map={},entries={f'{p-delta:x}':p-delta for p in ENTRIES},
                instruction_map={f'{p:x}':p for p in own})
    def capture(rows,name):
        return execute(dict(image='1.1' if delta else '1.5',cases=rows),paired,directory/name)
    normal,directed,faults,invalid=fixtures(delta,image)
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
    assert rejected.returncode==1 and rejected.stderr.strip()=='Unverified CRT parser text finalization entry'
    return dict(image_sha256=pin, listing_sha256=PINS[label], qualified_sites=len(own),
                continuations=len(normal), prefixes=len(prefixes), comparisons=len(actual)*2,
                original_steps=sum(result['single_stepped_original_instructions'] for result in (full,halted)),
                observer_changes=1, physical_unmapped_faults=len(faults), rejected_alternate_entry=1,
                original_instruction_patches=full['original_instruction_patches'],tracer_sha256=tracer_pin)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--report', type=Path,required=True)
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
        sites={pc for pc in all_sites if CHARACTER<=pc<0x32d623 or SUBTRACT<=pc<0x32d6e0 or pc==SAVE}
        assert len(sites)==36
        binary=scratch/'parser-text-finalize'
        command=[args.compiler,'-std=c++20','-O2','-fno-fast-math','-Isrc','-Iinclude','-Itests',
                 '-DHALO2_TEST_CRT_PARSER_TEXT_FINALIZE','-DHALO2_TEST_NATIVE_FORMATTER_FLUSH',DRIVER,'-o',binary]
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
