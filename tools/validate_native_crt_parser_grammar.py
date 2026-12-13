#!/usr/bin/env python3
"""Compare the private CRT modifier and ordinary-output stage with original i386."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess

from oracle_smg_firing_1_1 import Xbe, _Code, _trace
from validate_native_crt_bounded_utf16 import hardware_with_input_controls
from validate_native_crt_parser_emission_binding import cfg, run, sha
from validate_native_crt_parser_emission import BUFFER, DRIVER, RETURN, STREAM
from validate_native_crt_parser_frame import word
from validate_native_tu15_crt_divide import ABI_KEYS, PROFILES, fixture


HEADER = 'src/physics/runtime/native_tu15_crt_parser_grammar.hpp'
PERCENT, FLAGS, WIDTH, DOT, PRECISION, SIZE, ORDINARY = (0x32d2cc, 0x32d2e9, 0x32d335,
                                                       0x32d370, 0x32d379, 0x32d3b1, 0x32d44a)
RESUME, EMIT = 0x32d9aa, 0x32d1ca
PINS = {
    'tu15': ('7836b8e5443567fa376a9dc4167314adbbd5b153b3d79e7ac7f4e64f7d1e92a8',
             '44e808c3f41eb592e95142e8fa0877929eeda669821342340d4dbff40b1045b6'),
    'mappack11': ('e5071b7928070854dbdf8a9b23319efd5c76c9d4bce08a6380c80df61937e14f',
                  '297f28b3be72861db42f5cdfa265d07cd8bcd9a0d641ae94a59a6906077d4f1f'),
}


def fixtures(delta):
    frame, text, arguments, locale = 0x61218000, 0x61310000, 0x61310100, 0x61310300
    locale_slot = 0x469820 if delta else 0x46e8e0

    def make(index, entry, character=0, lookahead=b'', argument=0, multibyte=False, count_only=False):
        row = fixture(index,entry-delta,0,0)
        row.update(parser_grammar=True,exit_entry=RESUME-delta)
        gp = row['entry_abi']['gp']
        gp[4:6] = [frame-0x25c,frame]
        gp[3] = gp[3] & 0xffffff00 | character
        gp[7] = text
        stack=bytearray(0x480)
        def put(offset,value):
            stack[0x400+offset:0x404+offset] = word(value)
        for offset,value in ((-4,0x51519151),(-8,11),(-0x14,6),(-0x1c,7),(-0x20,13),(-0x24,17),
                             (-0x30,19),(-0x34,23),(-0x38,29),(8,STREAM),(12,text),(16,arguments)):
            put(offset,value)
        locale_bank=bytearray(512)
        if multibyte:
            locale_bank[2*character+1] = 0x80
        buffer=0 if count_only else BUFFER
        mode=0x42 if count_only else 2
        stream=b''.join(map(word,(buffer,16,buffer,mode,7,0,0,0)))
        row['initial_banks']=[dict(address=address,hex=data.hex()) for address,data in (
            (frame-0x400,stack),(text,lookahead+b'\0'),(arguments,word(argument)+bytes(12)),
            (locale_slot,word(locale)),(locale,locale_bank),(STREAM,stream),(BUFFER,bytes(32)))]
        return row

    requests=[]
    def add(entry, character=0, **kwargs):
        requests.append(make(len(requests),entry,character,**kwargs))

    add(PERCENT)
    for flag in b' #+-0!':
        add(FLAGS,flag)
    for entry in (WIDTH,PRECISION):
        for argument in (-0x80000000,-13,0,23):
            add(entry,ord('*'),argument=argument)
        add(entry,ord('7'))
    add(DOT)
    for char in b'hlwq':
        add(SIZE,char)
    for suffix in (b'64d',b'32d',b'60d',b'33d',b'',b'd',b'i',b'o',b'u',b'x',b'X'):
        add(SIZE,ord('I'),lookahead=suffix)
    add(ORDINARY,ord('z'))
    add(ORDINARY,0x82,lookahead=b'\xa1',multibyte=True)
    add(ORDINARY,0x82,lookahead=b'\x41',multibyte=True,count_only=True)

    mutation = make(90,ORDINARY,ord('x'),lookahead=b'\x7a')
    mutation['mutation'] = dict(site=0x32d457-delta,gp=[],words=[[locale+2*ord('x'),0x8000]])
    fault_address=0x61501000
    faults=[]
    for entry, char, lookahead, site, reg, value, width, write in (
            (PERCENT,0,b'',0x32d2d2,5,fault_address+0x38,4,True),
            (WIDTH,ord('*'),b'',0x32d341,0,fault_address+4,4,False),
            (SIZE,ord('I'),b'64',0x32d3ea,7,fault_address-1,1,False),
            (ORDINARY,ord('z'),b'',0x32d479,4,fault_address+4,4,True)):
        row=make(100+len(faults),entry,char,lookahead=lookahead)
        row.update(exit_entry=site-delta,fault=dict(instruction=site-delta,address=fault_address,width=width,write=write),
                   mutation=dict(site=site-delta,gp=[[reg,value]]))
        faults.append(row)
    return requests, mutation, faults, make(999,PERCENT+2)


def verify(label, binary, directory, sites, execute, tracer_pin):
    directory.mkdir()
    path,pin,delta,_=PROFILES[label]
    assert sha(path)==pin
    code=_Code(Xbe(path),'.text')
    own={pc-delta for pc in sites}
    for (lo,hi),expected in zip(((PERCENT,ORDINARY),(ORDINARY,0x32d483)),PINS[label],strict=True):
        listing=''.join(f'{p:08x} {code.at(p).bytes.hex()} {code.at(p).mnemonic} {code.at(p).op_str}\n'
                        for p in sorted(own) if lo-delta<=p<hi-delta)
        assert sha256(listing.encode()).hexdigest()==expected
    emit_sites=set(_trace(code,EMIT-delta,{EMIT-delta,0x32d0b1-delta}).code)
    assert len(emit_sites)==23
    paired=dict(address_map={},entries={f'{p-delta:x}':p-delta for p in (PERCENT,FLAGS,WIDTH,DOT,PRECISION,SIZE,ORDINARY)},
                instruction_map={f'{p:x}':p for p in own|emit_sites})

    def capture(rows,name):
        return execute(dict(image='1.1' if delta else '1.5',cases=rows),paired,directory/name)

    requests, mutation, faults, invalid = fixtures(delta)
    complete=capture(requests,'resumes')
    prefixes={}
    for request,result in zip(requests,complete['cases'],strict=True):
        for p in result['instructions']:
            if p in own:
                prefixes.setdefault(p,dict(request,id=200+len(prefixes),exit_entry=p))
    assert set(prefixes)==own, [hex(p+delta) for p in sorted(own-prefixes.keys())]
    halted=capture(list(prefixes.values()),'prefixes')
    directed=capture([mutation,*faults],'observer-and-faults')
    input_path=directory/'inputs.json'
    input_path.write_text(json.dumps([*requests,*prefixes.values(),mutation,*faults],separators=(',',':')))
    actual=json.loads(run([binary,label,input_path]))
    for expected,(raw,literal) in zip([*complete['cases'],*halted['cases'],*directed['cases']],actual,strict=True):
        tag=label,expected['id'],hex(expected['exit_entry'])
        assert raw==literal,tag
        for key in ABI_KEYS:
            assert raw[key]==expected['exit'][key],(tag,key,raw[key],expected['exit'][key])
        for key in ('instructions','writes','final_banks'):
            assert raw[key]==expected[key],(tag,key)
        assert raw['access_fault']==expected.get('observed_read_fault'),tag
    input_path.write_text(json.dumps([invalid],separators=(',',':')))
    rejected=subprocess.run([binary,label,input_path],capture_output=True,text=True,timeout=30)
    assert rejected.returncode==1 and rejected.stderr.strip()=='Unverified CRT parser grammar entry'
    return dict(image_sha256=pin,listing_sha256=PINS[label],qualified_sites=len(own),
                original_resumes=len(requests),prefixes=len(prefixes),comparisons=len(actual)*2,
                observer_updated_locale_entry=1,physical_unmapped_faults=len(faults),invalid_grammar_entries_rejected=1,
                original_steps=sum(result['single_stepped_original_instructions'] for result in (complete,halted,directed)),
                original_instruction_patches=complete['original_instruction_patches'],tracer_sha256=tracer_pin)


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
        sites={p for p in all_sites if PERCENT<=p<0x32d483}
        assert len(sites)==129
        binary=scratch/'parser-grammar'
        command=[args.compiler,'-std=c++20','-O2','-fno-fast-math','-Isrc','-Iinclude','-Itests',
                 '-DHALO2_TEST_CRT_PARSER_GRAMMAR','-DHALO2_TEST_NATIVE_FORMATTER_FLUSH',DRIVER,'-o',binary]
        if args.sanitize:
            command.extend(('-fsanitize=address,undefined','-fno-omit-frame-pointer','-fno-sanitize-recover=all'))
        outcome['compile_command']=list(map(str,command))
        run(command,timeout=420)
        execute,tracer_pin=hardware_with_input_controls(scratch)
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
