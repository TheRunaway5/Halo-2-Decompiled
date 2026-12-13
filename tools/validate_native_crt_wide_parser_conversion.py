#!/usr/bin/env python3
"""Compare wide character/string collection and its byte-length join to i386."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
from itertools import product
import json
import os
from pathlib import Path
import re

from native_frame_misc_replacements import body, digest
from oracle_smg_firing_1_1 import Xbe, _Code, _trace
from validate_native_crt_bounded_utf16 import hardware_with_input_controls, replace_once
from validate_native_crt_bounded_wide_formatter import PROVIDER, SOURCE_PINS
from validate_native_crt_parser_emission import DRIVER
from validate_native_crt_parser_emission_binding import run, sha
from validate_native_crt_parser_frame import word
from validate_native_tu15_crt_divide import ABI_KEYS, PROFILES, fixture


HEADER = 'src/physics/runtime/native_tu15_crt_wide_parser_conversion.hpp'
WIDEN = 'src/physics/runtime/native_crt_single_byte_widen.hpp'
ENTRY, JOIN, SAVE_LENGTH, EMIT = 0x32dd53,0x32dfde,0x32e1a4,0x32e1a7
RANGES = ((ENTRY,0x32de03),(0x32de2f,0x32de8e),(0x32dfe5,0x32e01b),(0x32e024,0x32e052))
PINS = {
    'tu15': ('d487b8255973f3bc67adfdd92bf075d7f1b25796f0326698ad31d1f4fb87f839',
             'e6358cfb597da103c72e07eab2147d275d18822263c73830c2c5d07bf4487af7'),
    'mappack11': ('3ed9860859d0c55b3c2768c26ccd7dc9d63b3ce3702938d53b747d1238ae7e90',
                  '7519199e52bf32cab8584d31c9bad4d7fd152bcd62f2cd9750fe2beee0de7c88'),
}
DRIVER_BRANCH = '''        else if (entry == pc(0x32dd53u) || entry == pc(0x32dfdeu)) {
            const auto next = entry == pc(0x32dd53u)
                ? collect_wide_parser_conversion<Literal,Image>(state,
                    native_crt_single_byte_widen::convert<Literal,Image,WorldState>)
                : finish_wide_parser_byte_length<Literal,Image>(state);
            if (next != stop) throw std::runtime_error("Wrong native wide CRT conversion continuation");
            throw Interrupted{};
        }'''


def fixtures(image,delta):
    frame,args,strings,locale = 0x61218000,0x61310000,0x61320000,0x61330000
    narrow_null,wide_null,locale_cell,limit_cell = ((0x41bdb4,0x41bdbc,0x469820,0x469828) if delta else
                                                    (0x41f824,0x41f82c,0x46e8e0,0x46e8e8))
    rows = []

    def make(letter,resume,*,flags=0,precision=-1,argument=0x41,limit=1,entry=ENTRY):
        row = fixture(len(rows),entry-delta,0,0)
        row['exit_entry'] = resume-delta
        gp = row['entry_abi']['gp']
        gp[3] = (gp[3]&0xffff0000)|ord(letter)
        gp[4:8] = [frame-0x460,frame,0x20,2]
        stack = bytearray(0x580)
        stack[0xac:0xb0] = word(0x2e9182ca)
        for offset,value in ((0x10,args),(-4,flags),(-8,precision),(-0x10,-33),(-0x1c,0)):
            stack[0x500+offset:0x504+offset] = word(value)
        classes = bytearray(512)
        classes[2*0x82+1] = 0x80
        banks = ((frame-0x500,stack),(args,word(argument)+bytes(32)),(strings,b'a\x82\x12bd\0\0\0'),
                 (strings+0x100,'xΩ\0'.encode('utf-16-le')),(strings+0x200,bytes(8)),
                 (narrow_null,image.read(narrow_null,8)),(wide_null,image.read(wide_null,14)),
                 (locale,classes),(locale_cell,word(locale)),(limit_cell,word(limit)))
        row['initial_banks'] = [dict(address=address,hex=data.hex()) for address,data in banks]
        rows.append(row)
        return row

    for letter,resume in zip('EGefgXZdinopuxF?\xe1q\uffff',(
            0x32de03,0x32de03,0x32de0c,0x32de0c,0x32de0c,0x32e059,0x32ded4,
            0x32de8e,0x32de8e,0x32e09f,0x32e085,0x32e052,0x32de92,0x32e01b,
            EMIT,EMIT,EMIT,EMIT,EMIT),strict=True):
        make(letter,resume)
    for letter,flags,resume in (('C',0,0x32dec3),('C',0x10,0x32debc),('c',0,0x32debc),('c',0x20,0x32dec3)):
        for argument,limit in product((0,0x82,0x3456),(0,1)):
            make(letter,resume,flags=flags,argument=argument,limit=limit)
    for letter,flags,base in (('S',0,strings),('S',0x10,strings+0x100),('s',0,strings+0x100),('s',0x20,strings)):
        for argument,precision in product((base,0,strings+0x200),(-1,0,1,2,3)):
            make(letter,EMIT if base==strings else SAVE_LENGTH,flags=flags,precision=precision,argument=argument)
    make('s',EMIT,flags=0x20,precision=-2,argument=strings)
    for eax,edx in ((0,0),(1,2),(0xffffffff,0x80000000),(0x80000000,1),(0,1)):
        joined = make('0',SAVE_LENGTH,entry=JOIN)
        gp = joined['entry_abi']['gp']
        gp[0],gp[2] = eax,edx
    normal = rows[:]
    negative_return = make('C',0x32dec3,argument=0x82)
    negative_return['mutation'] = dict(site=0x32de74-delta,gp=[[0,0xffffffff]])
    changed_scan = make('s',EMIT,flags=0x20,argument=strings)
    changed_scan['mutation'] = dict(site=0x32dded-delta,gp=[[2,1]],words=[[locale+0x104,0x8000]])
    bad = 0x61501000
    faults = []
    for letter,flags,site,reg,value,width,write in (
            ('C',0,0x32de41,0,bad+4,2,False),('C',0,0x32de54,4,bad+4,4,True),
            ('C',0,0x32de6c,4,bad+4,4,True),('s',0,0x32ddb4,0,bad+4,4,False),
            ('s',0,0x32e03c,0,bad,2,False),('S',0,0x32dddA,0,bad,1,False),
            ('S',0,0x32dded,6,bad-(ord('a')*2+1),1,False),('s',0,0x32e032,5,bad+0x1c,4,True)):
        row = make(letter,site,flags=flags,argument=strings+0x100 if letter=='s' else strings)
        row['mutation'] = dict(site=site-delta,gp=[[reg,value]])
        row['fault'] = dict(instruction=site-delta,address=bad,width=width,write=write)
        faults.append(row)
    return normal,[negative_return,changed_scan],faults


def verify(label,binary,directory,conversion,join,execute,tracer):
    directory.mkdir()
    path,pin,delta,_ = PROFILES[label]
    assert sha(path)==pin
    image = Xbe(path)
    code = _Code(image,'.text')
    stage,join_sites = ({pc-delta for pc in sites} for sites in (conversion,join))

    def listing(sites):
        return sha256(''.join(f'{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n'
                              for pc in sorted(sites)).encode()).hexdigest()

    assert tuple(map(listing,(stage,join_sites)))==PINS[label]
    child = 0x330389-delta
    assert code.at(0x32de6c-delta).operands[0].imm==child
    terminals = set(_trace(code,child,{child}).code)
    assert len(terminals)==22
    selected = dict(address_map={},entries={f'{p-delta:x}':p-delta for p in (ENTRY,JOIN)},
                    instruction_map={f'{pc:x}':pc for pc in stage|join_sites|terminals})

    def capture(rows,name):
        return execute(dict(image='1.1' if delta else '1.5',cases=rows),selected,directory/name)

    normal,mutations,faults = fixtures(image,delta)
    rows = [*normal,*mutations,*faults]
    full = capture(rows,'resumes-and-faults')
    prefixes = {}
    for row,result in zip([*normal,*mutations],full['cases'][:len(normal)+len(mutations)],strict=True):
        for pc in result['instructions']:
            if pc in stage|join_sites:
                prefixes.setdefault(pc,dict(row,id=300+len(prefixes),exit_entry=pc))
    assert set(prefixes)==stage|join_sites,sorted(map(hex,(stage|join_sites)-set(prefixes)))
    stopped = capture(list(prefixes.values()),'prefixes')
    requests = directory/'requests.json'
    requests.write_text(json.dumps([*rows,*prefixes.values()],separators=(',',':')))
    results = json.loads(run([binary,label,requests]))
    for expected,(raw,literal) in zip([*full['cases'],*stopped['cases']],results,strict=True):
        tag = label,expected['id'],hex(expected['exit_entry'])
        assert raw==literal,tag
        for key in ABI_KEYS:
            assert raw[key]==expected['exit'][key],(tag,key,raw[key],expected['exit'][key])
        for key in ('instructions','writes','final_banks'):
            assert raw[key]==expected[key],(tag,key)
        assert raw['access_fault']==expected.get('observed_read_fault'),tag
    return dict(image_sha256=pin,listing_sha256=dict(conversion=PINS[label][0],join=PINS[label][1]),
                conversion_sites=len(stage),join_sites=len(join_sites),normal_resumes=len(normal),
                conversion_continuations=sorted({hex(row['exit_entry']) for row in normal if row['entry']==ENTRY-delta}),
                prefixes=len(prefixes),observer_mutations=len(mutations),physical_unmapped_faults=len(faults),
                comparisons=len(results)*2,original_steps=sum(data['single_stepped_original_instructions'] for data in (full,stopped)),
                original_instruction_patches=full['original_instruction_patches'],tracer_sha256=tracer)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    parser.add_argument('--compiler',default='clang++')
    parser.add_argument('--sanitize',action='store_true')
    args = parser.parse_args()
    if 'HALO2_TEST_SCRATCH' not in os.environ:
        parser.error('Run through tools/run_test.py')
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    outcome = dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[])
    sources = (HEADER,WIDEN,DRIVER,PROVIDER,__file__,'tools/validate_native_crt_bounded_utf16.py',
               'tools/oracle_sandbox_first_person_hardware_tu15.py')
    outcome['source_sha256'] = {str(path):sha(path) for path in sources}
    args.report.parent.mkdir(parents=True,exist_ok=True)
    try:
        original = body(PROVIDER.read_text(),'32db25',complete_cfg=True)
        assert digest(original)==SOURCE_PINS['32db25']
        sites = {int(pc,16) for pc in re.findall(r'instruction\(0x([0-9a-f]+)u\)',original[0])}
        conversion = {pc for pc in sites if any(a<=pc<b for a,b in RANGES)}
        join = {pc for pc in sites if JOIN<=pc<0x32dfe5}
        assert (len(conversion),len(join))==(109,2)
        driver = Path(DRIVER).read_text()
        driver = replace_once(driver,'#include "physics/runtime/native_tu15_crt_parser_conversion.hpp"',
                              '\n'.join(f'#include "{p.removeprefix("src/")}"' for p in (HEADER,WIDEN)))
        begin = driver.index('        else if (entry == pc(0x32d483u))')
        end = driver.index('\n#endif',begin)
        driver = driver[:begin]+DRIVER_BRANCH+driver[end:]
        generated = scratch/'wide-conversion-driver.cpp'
        generated.write_text(driver)
        binary = scratch/'wide-conversion'
        command = [args.compiler,'-std=c++20','-O2','-fno-fast-math','-Isrc','-Iinclude','-Itests',
                   '-DHALO2_TEST_CRT_PARSER_CONVERSION','-DHALO2_TEST_NATIVE_FORMATTER_FLUSH',generated,'-o',binary]
        if args.sanitize:
            command.extend(('-fsanitize=address,undefined','-fno-omit-frame-pointer','-fno-sanitize-recover=all'))
        outcome['compile_command'] = list(map(str,command))
        run(command,timeout=420)
        execute,tracer = hardware_with_input_controls(scratch)
        with ThreadPoolExecutor(2) as pool:
            work = {label:pool.submit(verify,label,binary,scratch/label,conversion,join,execute,tracer) for label in PROFILES}
            outcome['profiles'] = {label:job.result() for label,job in work.items()}
        assert all(sha(path)==expected for path,expected in outcome['source_sha256'].items()),'Source cohort changed during verification'
        outcome['passed'] = True
    except BaseException as error:
        outcome['error'] = repr(error)
        raise
    finally:
        args.report.write_text(json.dumps(outcome,indent=2,sort_keys=True)+'\n')


if __name__=='__main__':
    main()
