#!/usr/bin/env python3
"""Compare the private CRT count conversion with both original i386 images."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path

from oracle_smg_firing_1_1 import Xbe, _Code
from validate_native_crt_bounded_utf16 import hardware_with_input_controls
from validate_native_crt_parser_emission_binding import cfg, run, sha
from validate_native_crt_parser_emission import DRIVER
from validate_native_crt_parser_frame import word
from validate_native_tu15_crt_divide import ABI_KEYS, PROFILES, fixture


HEADER = 'src/physics/runtime/native_tu15_crt_parser_count.hpp'
ENTRY, END, CLEANUP = 0x32d7a6, 0x32d7d0, 0x32d997
LISTING = {
    'tu15': '9c864d02be23292b1fc41a4bcd25ea500bd7b1e96fd660e1031b6f464d9ab906',
    'mappack11': 'fc7c0ea7804803126866fab787c57a4b49fa4aed5e301c3f6eb716a91149cd19',
}


def fixtures(delta):
    frame, arguments, destination = 0x61218000, 0x61310000, 0x61310100

    def make(index, small=False, count=0x82345678, target=destination, cursor=arguments):
        row=fixture(index,ENTRY-delta,0,0)
        row['exit_entry']=CLEANUP-delta
        row['entry_abi']['gp'][4:6]=[frame-0x25c,frame]
        stack=bytearray(0x480)
        for offset,value in ((-4,0xabcd0020 if small else 0xabcd0080),(-0x14,count),(-0x30,7),(0x10,cursor)):
            stack[0x400+offset:0x404+offset]=word(value)
        row['initial_banks']=[dict(address=address,hex=data.hex()) for address,data in (
            (frame-0x400,stack),(arguments,word(target)+bytes(16)),(destination,word(0xdcba9876)+bytes(8)))]
        return row

    rows=[make(i*4+lane,small,count,target) for i,(small,count) in enumerate((s,c) for s in (False,True)
             for c in (0,0x7fff,0x8000,0xffffffff,0x82345678))
          for lane,target in enumerate((destination,destination+1,frame-0x14,frame+0x10))]
    faults=[]
    unmapped=0x61501000
    for short in (False,True):
        site=0x32d7ba if short else 0x32d7c2
        for target in (unmapped,unmapped-1):
            row=make(100+len(faults),small=short,target=target)
            size=2 if short else 4
            if target<unmapped:
                row['initial_banks'].append(dict(address=unmapped-4,hex=bytes(4).hex()))
            row.update(exit_entry=site-delta,fault=dict(instruction=site-delta,address=unmapped,width=size,write=True))
            faults.append(row)
    row=make(104)
    row.update(exit_entry=0x32d7b1-delta,fault=dict(instruction=0x32d7b1-delta,address=unmapped,width=4,write=False),
               mutation=dict(site=0x32d7b1-delta,gp=[[0,unmapped+4]]))
    faults.append(row)
    row=make(105)
    row.update(exit_entry=0x32d7c4-delta,fault=dict(instruction=0x32d7c4-delta,address=unmapped,width=4,write=True),
               mutation=dict(site=0x32d7c4-delta,gp=[[5,unmapped+0x30]]))
    faults.append(row)
    # Advance the argument cursor, then let an observer change the live
    # frame cursor and width flag before the original count branch.
    directed=make(110)
    directed['mutation']=dict(site=0x32d7aa-delta,gp=[],words=[[frame-4,0x20],[frame+0x10,arguments+8],
                                                            [arguments+4,destination+1]])
    return rows,faults,directed


def verify(label, binary, directory, sites, execute, tracer_sha):
    directory.mkdir()
    path,pin,delta,_=PROFILES[label]
    assert sha(path)==pin
    code=_Code(Xbe(path),'.text')
    own={p-delta for p in sites}
    listing=''.join(f'{p:08x} {code.at(p).bytes.hex()} {code.at(p).mnemonic} {code.at(p).op_str}\n' for p in sorted(own))
    assert sha256(listing.encode()).hexdigest()==LISTING[label]
    entry=ENTRY-delta
    paired=dict(address_map={},entries={f'{entry:x}':entry},instruction_map={f'{p:x}':p for p in own})
    normal,faults,directed=fixtures(delta)

    def compare_original(rows,name):
        return execute(dict(image='1.1' if delta else '1.5',cases=rows),paired,directory/name)

    complete=compare_original([*normal,directed,*faults],'resumes-and-faults')
    interrupted={}
    for row,result in zip(normal,complete['cases'][:len(normal)],strict=True):
        for p in result['instructions']:
            interrupted.setdefault(p,dict(row,id=200+len(interrupted),exit_entry=p))
    assert set(interrupted)==own
    prefixes=compare_original(list(interrupted.values()),'prefixes')
    input_path=directory/'inputs.json'
    input_path.write_text(json.dumps([*normal,directed,*faults,*interrupted.values()],separators=(',',':')))
    actual=json.loads(run([binary,label,input_path]))
    for original,(raw,literal) in zip([*complete['cases'],*prefixes['cases']],actual,strict=True):
        tag=label,original['id'],hex(original['exit_entry'])
        assert raw==literal,tag
        for key in ABI_KEYS:
            assert raw[key]==original['exit'][key],(tag,key,raw[key],original['exit'][key])
        for key in ('instructions','writes','final_banks'):
            assert raw[key]==original[key],(tag,key)
        assert raw['access_fault']==original.get('observed_read_fault'),tag
    return dict(image_sha256=pin,listing_sha256=LISTING[label],qualified_sites=len(own),
                original_resumes=len(normal),prefixes=len(interrupted),comparisons=len(actual)*2,
                observer_updated_argument_and_length=1,physical_unmapped_faults=len(faults),
                original_steps=complete['single_stepped_original_instructions']+prefixes['single_stepped_original_instructions'],
                original_instruction_patches=complete['original_instruction_patches'],tracer_sha256=tracer_sha)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    parser.add_argument('--compiler',default='clang++')
    parser.add_argument('--sanitize',action='store_true')
    args=parser.parse_args()
    if 'HALO2_TEST_SCRATCH' not in os.environ:
        parser.error('Run through tools/run_test.py')
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    outcome=dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[])
    sources=(HEADER,DRIVER,__file__,'tools/validate_native_crt_bounded_utf16.py',
             'tools/oracle_sandbox_first_person_hardware_tu15.py')
    outcome['source_sha256']={str(p):sha(p) for p in sources}
    args.report.parent.mkdir(parents=True,exist_ok=True)
    try:
        _,_,all_sites,_=cfg()
        sites={p for p in all_sites if ENTRY<=p<END}
        assert len(sites)==12
        binary=scratch/'parser-count'
        command=[args.compiler,'-std=c++20','-O2','-fno-fast-math','-Isrc','-Iinclude','-Itests',
                 '-DHALO2_TEST_CRT_PARSER_COUNT','-DHALO2_TEST_NATIVE_FORMATTER_FLUSH',DRIVER,'-o',binary]
        if args.sanitize:
            command.extend(('-fsanitize=address,undefined','-fno-omit-frame-pointer','-fno-sanitize-recover=all'))
        outcome['compile_command']=list(map(str,command))
        run(command,timeout=420)
        execute,tracer_sha=hardware_with_input_controls(scratch)
        with ThreadPoolExecutor(2) as pool:
            work={label:pool.submit(verify,label,binary,scratch/label,sites,execute,tracer_sha) for label in PROFILES}
            outcome['profiles']={label:job.result() for label,job in work.items()}
        assert all(sha(p)==digest for p,digest in outcome['source_sha256'].items()),'Source cohort changed during verification'
        outcome['passed']=True
    except BaseException as error:
        outcome['error']=repr(error)
        raise
    finally:
        args.report.write_text(json.dumps(outcome,indent=2,sort_keys=True)+'\n')


if __name__=='__main__':
    main()
