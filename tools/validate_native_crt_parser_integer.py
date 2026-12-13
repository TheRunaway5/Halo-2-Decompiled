#!/usr/bin/env python3
"""Compare integer collection and digit construction with two original images."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess

from oracle_smg_firing_1_1 import Xbe, _Code, _trace
from validate_native_crt_bounded_utf16 import hardware_with_input_controls, replace_once
from validate_native_crt_parser_emission_binding import cfg, run, sha
from validate_native_crt_parser_emission import DRIVER
from validate_native_crt_parser_frame import word
from validate_native_tu15_crt_divide import ABI_KEYS, PROFILES, fixture


HEADER = 'src/physics/runtime/native_tu15_crt_parser_integer.hpp'
COLLECT, NORMALIZE, LENGTH, EMIT, DIVIDE = 0x32d7d0, 0x32d7f8, 0x32d8a5, 0x32d8a8, 0x3322a0
PINS = {
    'tu15': 'd661063f8d40d8a466bc4e2e82131385ca308829a5099d4088556103b9f4b2ed',
    'mappack11': '8a04f990cceacfbaeced35cdb108d8f64e436e93a9598a34d15e229d0e2b7fdc',
}


def custom_carry(tracer, bridge):
    previous = '    if(mutation.contains("direction"))r.eflags=(r.eflags&~0x400ull)|mutation.at("direction").get<unsigned>();'
    tracer = replace_once(tracer,previous+'\n    request',previous+
        '\n    if(mutation.contains("carry"))r.eflags=(r.eflags&~1ull)|unsigned(mutation.at("carry").get<bool>());\n    request')
    return tracer, bridge


def fixtures(delta):
    frame, args = 0x61218000, 0x61310000
    def make(i, entry=COLLECT, value=0, char_flags=0, precision=-1, radix=10,
             other_flags=0, target=EMIT, alphabet_bias=39):
        row=fixture(i,entry-delta,0,0)
        row.update(parser_integer=True,exit_entry=target-delta)
        gp=row['entry_abi']['gp']
        gp[4:7]=[frame-0x25c,frame,0x8000]
        gp[3]=(gp[3] & ~0xff) | char_flags
        gp[0],gp[2]=value & 0xffffffff,(value>>32) & 0xffffffff
        stack=bytearray(0x520)
        stack[0x400-0x51]=0x31
        for offset,n in ((0x10,args),(-4,(char_flags|other_flags)|(0x8000 if entry==NORMALIZE else 0)),
                         (-8,precision),(-0x10,radix),(-0x1c,2),(-0x2c,alphabet_bias)):
            stack[0x400+offset:0x404+offset]=word(n)
        row['initial_banks']=[dict(address=address,hex=bank.hex()) for address,bank in (
            (frame-0x400,stack),(args,word(value)+word(value>>32)+bytes(16)))]
        return row
    rows=[]
    def add(**kw): rows.append(make(len(rows),**kw))
    for flags in (0,0x20,0x40,0x60):
        for value in (0,7,-1,0x8000,0x80000000):
            add(value=value,char_flags=flags)
    for value in (-1,-0x100000000,-0x400080001fe7,-0x8000000000000000,0x1122334455667788,0x7fffffff00000000):
        add(entry=NORMALIZE,value=value,char_flags=0x40)
    for value in (9,15,0xffffffff,0x11223344fedcb987):
        add(entry=NORMALIZE,value=value,radix=16,alphabet_bias=7)
        add(entry=NORMALIZE,value=value,radix=16,alphabet_bias=39)
    add(value=5,radix=8,other_flags=0x200,target=LENGTH)
    add(value=7,radix=8,other_flags=0x200,precision=3)
    add(value=0,radix=8,other_flags=0x200,precision=0,target=LENGTH)
    add(value=0,precision=0)
    add(value=1,precision=513)
    add(value=23,precision=8,other_flags=8)

    carry=make(100,entry=NORMALIZE,value=-0x100000001,char_flags=0x40)
    carry['mutation']=dict(site=0x32d809-delta,gp=[],carry=False)
    fault_address=0x61501000
    faults=[]
    for site, reg, value, width, write in (
            (0x32d7f1,0,fault_address+4,4,False),(0x32d85e,4,fault_address+4,4,True),
            (0x32d862,4,fault_address+4,4,True),(0x32d879,6,fault_address,1,True)):
        row=make(101+len(faults),value=154)
        row['mutation']=dict(site=site-delta,gp=[[reg,value]])
        row.update(exit_entry=site-delta,fault=dict(instruction=site-delta,address=fault_address,width=width,write=write))
        faults.append(row)
    return rows,carry,faults,make(999,entry=COLLECT+4)


def verify(label, binary, directory, addresses, execute, tracer_pin):
    directory.mkdir()
    path,image_pin,delta,_=PROFILES[label]
    assert sha(path)==image_pin
    code=_Code(Xbe(path),'.text')
    own={p-delta for p in addresses}
    listing=''.join(f'{p:08x} {code.at(p).bytes.hex()} {code.at(p).mnemonic} {code.at(p).op_str}\n' for p in sorted(own))
    assert sha256(listing.encode()).hexdigest()==PINS[label]
    divide=DIVIDE-delta
    assert code.at(0x32d862-delta).operands[0].imm==divide
    child=set(_trace(code,divide,{divide}).code)
    assert len(child)==58
    paired=dict(address_map={},entries={f'{p-delta:x}':p-delta for p in (COLLECT,NORMALIZE)},
                instruction_map={f'{p:x}':p for p in own|child})

    def hardware(rows,name):
        return execute(dict(image='1.1' if delta else '1.5',cases=rows),paired,directory/name)

    rows,carry,faults,invalid=fixtures(delta)
    full=hardware([*rows,carry,*faults],'resumes-and-faults')
    prefixes={}
    for row,result in zip(rows,full['cases'][:len(rows)],strict=True):
        for p in result['instructions']:
            if p in own:
                prefixes.setdefault(p,dict(row,id=200+len(prefixes),exit_entry=p))
    assert set(prefixes)==own, [hex(p+delta) for p in sorted(own-prefixes.keys())]
    stopped=hardware(list(prefixes.values()),'prefixes')
    input_path=directory/'inputs.json'
    input_path.write_text(json.dumps([*rows,carry,*faults,*prefixes.values()],separators=(',',':')))
    actual=json.loads(run([binary,label,input_path]))
    for expected,(raw,literal) in zip([*full['cases'],*stopped['cases']],actual,strict=True):
        tag=label,expected['id'],hex(expected['exit_entry'])
        assert raw==literal,tag
        for key in ABI_KEYS:
            assert raw[key]==expected['exit'][key],(tag,key,raw[key],expected['exit'][key])
        for key in ('instructions','writes','final_banks'):
            assert raw[key]==expected[key],(tag,key)
        assert raw['access_fault']==expected.get('observed_read_fault'),tag
    input_path.write_text(json.dumps([invalid],separators=(',',':')))
    rejected=subprocess.run([binary,label,input_path],capture_output=True,text=True,timeout=30)
    assert rejected.returncode==1 and rejected.stderr.strip()=='Unverified CRT parser integer entry'
    return dict(image_sha256=image_pin,listing_sha256=PINS[label],qualified_sites=len(own),
                original_resumes=len(rows),prefixes=len(prefixes),comparisons=len(actual)*2,
                original_divide_entries=sum(row['instructions'].count(divide) for row in full['cases']),
                observer_carry_between_neg_adc=1,physical_unmapped_faults=len(faults),invalid_entries_rejected=1,
                original_steps=sum(result['single_stepped_original_instructions'] for result in (full,stopped)),
                original_instruction_patches=full['original_instruction_patches'],tracer_sha256=tracer_pin)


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
    sources=(HEADER,DRIVER,__file__,'src/physics/runtime/native_tu15_crt_divide.hpp',
             'tools/validate_native_crt_bounded_utf16.py','tools/oracle_sandbox_first_person_hardware_tu15.py')
    outcome['source_sha256']={str(p):sha(p) for p in sources}
    args.report.parent.mkdir(parents=True,exist_ok=True)
    try:
        _,_,all_sites,_=cfg()
        sites={p for p in all_sites if COLLECT<=p<LENGTH}
        assert len(sites)==85
        binary=scratch/'parser-integer'
        command=[args.compiler,'-std=c++20','-O2','-fno-fast-math','-Isrc','-Iinclude','-Itests',
                 '-DHALO2_TEST_CRT_PARSER_INTEGER','-DHALO2_TEST_NATIVE_FORMATTER_FLUSH',DRIVER,'-o',binary]
        if args.sanitize:
            command.extend(('-fsanitize=address,undefined','-fno-omit-frame-pointer','-fno-sanitize-recover=all'))
        outcome['compile_command']=list(map(str,command))
        run(command,timeout=420)
        execute,tracer_pin=hardware_with_input_controls(scratch,customize=custom_carry)
        with ThreadPoolExecutor(2) as pool:
            work={label:pool.submit(verify,label,binary,scratch/label,sites,execute,tracer_pin) for label in PROFILES}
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
