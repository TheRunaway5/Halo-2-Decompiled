#!/usr/bin/env python3
"""Compare native float parser staging at real allocator and method boundaries."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import zip_longest
from hashlib import sha256
import json
import os
from pathlib import Path
import struct

from generate_crt_float_tu15 import ENTRIES as FLOAT_ENTRIES
from oracle_smg_firing_1_1 import Xbe, _Code, _trace
from validate_native_crt_bounded_utf16 import hardware_with_input_controls, replace_once
from validate_native_crt_descriptor_mode import buffer_fixture
from validate_native_crt_parser_emission_binding import cfg, run, sha
from validate_native_crt_parser_emission import DRIVER
from validate_native_crt_parser_frame import word
from validate_native_tu15_crt_divide import ABI_KEYS, PROFILES, fixture


HEADER='src/physics/runtime/native_tu15_crt_parser_float.hpp'
FLOAT_OWNER='src/platform/source_crt_float_tu15_generated.cpp'
HEAP_FIXTURE='tests/native_tu15_crt_descriptor_mode_tests.cpp'
UPPER, BASIC, RESUME, ALLOCATOR = 0x32d509, 0x32d513, 0x32d6d9, 0x32cf16
DEFAULT, ALTERNATE, TRIM = 0x331e10, 0x331a65, 0x331abd
COLD=0x3334e7
COPY_TABLES=((0x32a9f4,3),(0x32aa70,8),(0x32aadc,4),(0x32ab80,3),(0x32ac0c,8),(0x32ac78,4))
PINS={
    'tu15':'e0bbf8313a98a3392effaa9fd04a4948abc9de62500a520fdf2403c6faf6e8bc',
    'mappack11':'547a167d98e591f577bfad8403a68cc52477c353f73fb1f8a43b3e49afa8b6de',
}


def report_original_boundary(tracer,bridge):
    tracer=replace_once(tracer,'check(it!=instructions.end(),"Original reached an undeclared owner");',
        'if(it==instructions.end()) { std::ostringstream why; why<<"Original reached undeclared owner "'
        '<<std::hex<<r.rip<<" from case "<<std::dec<<id; throw std::runtime_error(why.str()); }')
    tracer=replace_once(tracer,'why<<"Original hardware data access outside retained input at "<<std::hex<<site<<" address "<<p<<" width "<<width;',
        'why<<"Original hardware data access outside retained input at "<<std::hex<<site<<" address "<<p<<" width "<<width<<" case "<<std::dec<<id;')
    return tracer,bridge


def heap_driver():
    source=Path(HEAP_FIXTURE).read_text()
    function=source[source.index('template<SourcePhysicsContactImage Image>'):source.index('template<bool Literal, SourcePhysicsContactImage Image>')]
    return replace_once(function,'        else\n            throw std::runtime_error("Unexpected heap service or segment growth");',
        '        else if (target == selected(0x2da409u))\n'
        '            native_tu15_heap_growth::extend_heap<Image>(child,\n'
        '                [](auto&,auto,auto) { throw std::runtime_error("Unexpected CRT arena-growth child"); });\n'
        '        else\n            throw std::runtime_error("Unexpected heap service or segment growth");')


def child_instructions(label,image,code,delta):
    heap_delta=0x3ab0 if delta else 0
    entries={p-delta for p in (0x32cf16,0x32ceea,0x32cec3,0x32cf28,0x32a6e4,0x32a71f)}
    entries.update(p-heap_delta for p in (0x2db419,0x2de70e,0x2dee76,0x2ddeb9))
    copy_sites=set()
    if label=='tu15':
        entries.update(FLOAT_ENTRIES)
        entries.update((0x32b98d,0x32f05c,0x32a990))
        copy_children={0x32a990}
        for addr,count in COPY_TABLES:
            copy_children.update(struct.unpack(f'<{count}I',image.read(addr,count*4)))
        entries.update(copy_children)
        copy_sites={p for entry in copy_children for p in _trace(code,entry,copy_children).code}
    return {p for entry in entries for p in _trace(code,entry,entries).code},copy_sites


def rows(profile, image):
    _,_,delta,_=profile
    frame, arguments=0x61218000,0x61310000
    slot=0x469bc0 if delta else 0x46ec80
    locale=0x469820 if delta else 0x46e8e0
    formatter=(DEFAULT-delta,TRIM-delta,0,ALTERNATE-delta)
    cold=word(COLD-delta)*4
    assert image.read(slot,16)==cold
    seeds=[]

    def make(i, char, precision, flags=0, bits=0x3ff8000000000000, heap=None, live=True):
        entry=UPPER if char.isupper() else BASIC
        row=fixture(i,entry-delta,0,0)
        # Register methods are cdecl routines and assume a clear direction
        # flag. Their plain MOVS copy runs before formatting the argument.
        row['entry_abi']['eflags'] &= ~0x400
        gp=row['entry_abi']['gp']
        gp[3]=(gp[3]&~0xff)|ord(char)
        gp[4:6]=[frame-0x25c,frame]
        stack=bytearray(0x1200)
        for offset,value in ((0x10,arguments),(-4,flags),(-8,precision),(-0x38,0),(-0x28,0)):
            stack[0x1000+offset:0x1004+offset]=word(value)
        row.update(parser_float=True,exit_entry=(RESUME if live else COLD)-delta)
        row['initial_banks']=[dict(address=address,hex=data.hex()) for address,data in (
            (frame-0x1000,stack),(arguments,struct.pack('<Q',bits)),
            (locale,image.read(locale,16)),(slot,b''.join(map(word,formatter)) if live else cold))]
        # Keep the genuine image-owned default character class table and the
        # float constants needed by the public registered methods.
        classifier=struct.unpack('<I',image.read(locale,4))[0]
        row['initial_banks'].append(dict(address=classifier-4,hex=image.read(classifier-4,516).hex()))
        if not delta:
            for addr,extent in ((0x4202ac,8),(0x4206ac,32),(0x46a0f0,8),(0x46ef2c,0x328)):
                row['initial_banks'].append(dict(address=addr,hex=image.read(addr,extent).hex()))
            for addr,count in COPY_TABLES:
                row['initial_banks'].append(dict(address=addr,hex=image.read(addr,count*4).hex()))
        if heap is not None:
            # Reuse the established real stream-allocation fixture. Keep its
            # exact TLS/heap data and change only the selected block size.
            from validate_native_crt_descriptor_mode import PROFILES as HEAP_PROFILES
            seed=buffer_fixture(HEAP_PROFILES['mappack11' if delta else 'tu15'],i,heap)
            row['entry_abi']['fs_base']=seed['entry_abi']['fs_base']
            available=0x61301000
            heap_base=0x61300000
            size=(min(precision,512)+0x15d+0x1f)&~0xf
            for bank in seed['initial_banks']:
                address=bank['address']
                if address in (seed['entry_abi']['gp'][4]-512,0x61304000): continue
                raw=bytearray.fromhex(bank['hex'])
                if address==heap_base:
                    raw.extend(bytes(0x598-len(raw)))
                    for index in range(1,128):
                        head_offset=0x180+index*8
                        raw[head_offset:head_offset+8]=word(heap_base+head_offset)*2
                    if heap:
                        raw[0x30:0x34]=word(size//16)
                        head_offset=0x180+(size//16)*8
                        raw[head_offset:head_offset+8]=word(available+8)*2
                if address==available and heap:
                    raw[:2]=struct.pack('<H',size//16)
                    raw[8:16]=word(heap_base+0x180+(size//16)*8)*2
                    raw.extend(bytes(1024-len(raw)))
                row['initial_banks'].append(dict(address=address,hex=raw.hex()))
            row['expected_allocation']=available+16 if heap else 0
        seeds.append(row)
        return row

    make(0,'f',-1,live=False)
    make(1,'G',0,live=False)
    make(2,'f',164,heap=False,live=False)
    make(3,'F',513,heap=True,live=False)
    if not delta:
        make(10,'f',-1)
        make(11,'E',2,bits=0xbff8000000000000)
        make(13,'g',4)
        make(14,'f',0,flags=0x80)
        make(15,'F',164,heap=False)
        make(16,'f',513,heap=True)
    return seeds


def verify(label,binary,directory,sites,hardware,tracer_pin):
    directory.mkdir()
    path,pin,delta,_=PROFILES[label]
    assert sha(path)==pin
    image=Xbe(path);code=_Code(image,'.text')
    own={p-delta for p in sites}
    listing=''.join(f'{p:08x} {code.at(p).bytes.hex()} {code.at(p).mnemonic} {code.at(p).op_str}\n' for p in sorted(own))
    assert len(own)==75 and sha256(listing.encode()).hexdigest()==PINS[label]
    child_sites,copy_sites=child_instructions(label,image,code,delta)
    paired=dict(address_map={},entries={f'{p-delta:x}':p-delta for p in (UPPER,BASIC)},
                instruction_map={f'{p:x}':p for p in own|child_sites})
    data=rows(PROFILES[label],image)

    def capture(items,name):
        return hardware(dict(image='1.1' if delta else '1.5',cases=items),paired,directory/name)

    complete=capture(data,'continuations')
    requests={}
    observed=set()
    for request, result in zip(data,complete['cases'],strict=True):
        if 'expected_allocation' in request:
            stack=bytes.fromhex(result['final_banks'][0]['hex'])
            assert struct.unpack_from('<I',stack,0x1000-0x28)[0]==request['expected_allocation']
            precision=struct.unpack_from('<I',stack,0x1000-8)[0]
            assert precision==(512 if request['expected_allocation'] else 163)
            assert ALLOCATOR-delta in result['instructions']
        observed.update(result['instructions'])
        for pc in result['instructions']:
            if pc in own:
                requests.setdefault(pc,dict(request,id=200+len(requests),exit_entry=pc))
    if not delta:
        assert set(requests)==own, [hex(pc) for pc in sorted(own-requests.keys())]
        assert {DEFAULT,ALTERNATE,TRIM}.issubset(observed)
    prefixes=capture(list(requests.values()),'prefixes')
    input_path=directory/'inputs.json'
    input_path.write_text(json.dumps([*data,*requests.values()],separators=(',',':')))
    actual=json.loads(run([binary,label,input_path]))
    for expected,(raw,literal) in zip([*complete['cases'],*prefixes['cases']],actual,strict=True):
        tag=label,expected['id'],hex(expected['exit_entry'])
        assert raw==literal,tag
        # The deployed Process memmove explicitly uses the MapPack11
        # observation namespace while reading TU1.5's actual jump tables.
        expected['instructions']=[pc-0x3b70 if pc in copy_sites else pc for pc in expected['instructions']]
        for store in expected['writes']:
            if store['instruction'] in copy_sites:
                store['instruction']-=0x3b70
        for key in ABI_KEYS:
            assert raw[key]==expected['exit'][key],(tag,key,raw[key],expected['exit'][key])
        for key in ('instructions','writes','final_banks'):
            if raw[key]!=expected[key]:
                for n,(native,original) in enumerate(zip_longest(raw[key],expected[key])):
                    if native!=original:
                        left=raw[key][max(0,n-5):n+8] if key!='final_banks' else [native['address']]
                        right=expected[key][max(0,n-5):n+8] if key!='final_banks' else [original['address']]
                        if key=='instructions':
                            left,right=list(map(hex,left)),list(map(hex,right))
                        raise AssertionError((tag,key,n,left,right))
    return dict(image_sha256=pin,listing_sha256=PINS[label],verified_original_sites=len(requests),
                cases=len(data),comparisons=len(actual)*2,actual_allocator_success=1,actual_allocator_failure=1,
                actual_registered_return_cases=sum(row['exit_entry']==RESUME-delta for row in data),
                cold_method_entry_cases=sum(row['exit_entry']==COLD-delta for row in data),
                original_copy_sites_rebased_to_existing_observer_namespace=len(copy_sites),
                original_steps=complete['single_stepped_original_instructions']+prefixes['single_stepped_original_instructions'],
                original_instruction_patches=complete['original_instruction_patches'],tracer_sha256=tracer_pin)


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
    sources=(HEADER,DRIVER,__file__,FLOAT_OWNER,HEAP_FIXTURE,'tools/validate_native_crt_descriptor_mode.py',
             'tools/validate_native_crt_bounded_utf16.py','tools/oracle_sandbox_first_person_hardware_tu15.py')
    outcome['source_sha256']={str(path):sha(path) for path in sources}
    args.report.parent.mkdir(parents=True,exist_ok=True)
    try:
        _,_,all_sites,_=cfg()
        sites={pc for pc in all_sites if UPPER<=pc<0x32d536 or 0x32d623<=pc<RESUME}
        (scratch/'crt_parser_float_heap.inc').write_text(heap_driver())
        binary=scratch/'parser-float'
        command=[args.compiler,'-std=c++20','-O2','-fno-fast-math','-Isrc','-Iinclude','-Itests','-I'+str(scratch),
                 '-DHALO2_TEST_CRT_PARSER_FLOAT','-DHALO2_TEST_NATIVE_FORMATTER_FLUSH',DRIVER,FLOAT_OWNER,'-o',binary]
        if args.sanitize:
            command.extend(('-fsanitize=address,undefined','-fno-omit-frame-pointer','-fno-sanitize-recover=all'))
        outcome['compile_command']=list(map(str,command))
        run(command,timeout=420)
        execute,tracer_pin=hardware_with_input_controls(scratch,customize=report_original_boundary)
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
