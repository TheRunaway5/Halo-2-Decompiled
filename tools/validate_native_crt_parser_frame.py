#!/usr/bin/env python3
"""Compare the private CRT parser frame and state dispatch with original i386."""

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
from validate_native_crt_parser_emission import DRIVER, RETURN
from validate_native_tu15_crt_divide import ABI_KEYS, PROFILES, fixture


HEADER = 'src/physics/runtime/native_tu15_crt_parser_frame.hpp'
START, FETCH = 0x32d258, 0x32d9aa
HANDLERS = (0x32d44a, 0x32d2cc, 0x32d2e9, 0x32d335, 0x32d370, 0x32d379, 0x32d3b1, 0x32d483)
LISTING = {
    'tu15': 'e4ff40d654459f2ef66ed29c59337fd6edea6a2dfbaf541d07be432a9e6f7b18',
    'mappack11': 'd4dcb9ad615d1636c2543137e847f61de8796492c0691ef5d2a03e5ec8ddd444',
}


def word(value):
    return struct.pack('<I', value & 0xffffffff)


def fixtures(image, delta):
    frame, text = 0x61218000, 0x61310000
    state_table = 0x41bd58 if delta else 0x41f7c8
    handler_table = 0x32d9bf-delta
    original_classes = image.read(state_table, 89)
    original_handlers = image.read(handler_table, 32)
    assert struct.unpack('<8I', original_handlers) == tuple(target-delta for target in HANDLERS)

    def make(index, enter, target, expression, previous=0, count=0, change_state=None, jump=None):
        row = fixture(index, enter-delta, 0, 0)
        row['exit_entry'] = target-delta if target != RETURN else target
        stack = bytearray(0x480)
        stack[0x400:0x418] = b''.join(map(word, (0x12345678,RETURN,0x61313000,text,0x61312000,0)))
        row['entry_abi']['gp'][4] = frame+4
        if enter == FETCH:
            row['entry_abi']['gp'][4:6] = [frame-0x25c,frame]
            stack[0x400-0x25c:0x400-0x250] = b''.join(map(word,(0x22334455,0x66778899,0xaabbccdd)))
            stack[0x400-0x14:0x400-0x10] = word(count)
            stack[0x400-0x34:0x400-0x30] = word(previous)
        classes = bytearray(original_classes)
        if change_state is not None:
            classes[8+previous] = change_state
        handlers = bytearray(original_handlers)
        if jump is not None:
            state, dest = jump
            handlers[state*4:state*4+4] = word(dest-delta)
        row['initial_banks'] = [dict(address=address,hex=data.hex()) for address,data in
            ((frame-0x400,stack),(text,expression+b'\0'),(state_table,classes),(handler_table,handlers))]
        return row

    requests = [make(0,START,RETURN,b''),make(1,START,HANDLERS[1],b'%'),
                make(2,START,HANDLERS[0],b'\xf1'),make(3,START,HANDLERS[0],b'y'),
                make(4,FETCH,RETURN,b''),make(5,FETCH,RETURN,b'x',count=-1),
                make(6,START,RETURN,b'%',change_state=0xf1),
                make(7,START,HANDLERS[3],b'%',jump=(1,HANDLERS[3]))]
    # The dispatch-cell mutation above reorders two authentic handlers. A
    # cell whose destination is outside the eight handlers is tested below.
    for value, previous, target in ((ord('A'),0,0),(ord('%'),0,1),(ord('+'),1,2),(ord('*'),1,3),
            (ord('.'),1,4),(ord('*'),4,5),(ord('h'),1,6),(ord('G'),1,7)):
        requests.append(make(10+target,FETCH,HANDLERS[target],bytes((value,)),previous))
    # The test observer writes the table cell before its original JMP read.
    mutation = make(20,START,HANDLERS[3],b'%')
    mutation['mutation'] = dict(site=0x32d2c5-delta,gp=[],words=[[handler_table+4,HANDLERS[3]-delta]])
    fault_rows = []
    fault_address = 0x61501000
    for site, reg, stack_offset, width, write, fmt in (
            (START,4,4,4,True,b'%'), (0x32d267,0,0,1,False,b'%'),
            (0x32d2b4,4,4,4,True,b'%'), (0x32d9bd,5,0,4,False,b''),
            (0x32d9be,4,0,4,False,b'')):
        row = make(30+len(fault_rows),START,site,fmt)
        row['fault'] = dict(instruction=site-delta,address=fault_address,width=width,write=write)
        row['mutation'] = dict(site=site-delta,gp=[[reg,fault_address+stack_offset]])
        fault_rows.append(row)
    return requests, mutation, fault_rows, make(99,START,0x32d2c5,b'%',jump=(1,0x32d8a8))


def verify(label, binary, directory, current_sites, execute, tracer_sha):
    directory.mkdir()
    path, pin, delta, _ = PROFILES[label]
    assert sha(path)==pin
    image = Xbe(path)
    code = _Code(image,'.text')
    own = {pc-delta for pc in current_sites}
    listing = ''.join(f'{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n' for pc in sorted(own))
    assert sha256(listing.encode()).hexdigest()==LISTING[label]
    requests, mutation, faults, invalid = fixtures(image,delta)
    paired = dict(address_map={}, entries={f'{p:x}':p for p in (START-delta,FETCH-delta)},
                  instruction_map={f'{p:x}':p for p in own})

    def physical(rows, name):
        return execute(dict(image='1.1' if delta else '1.5',cases=rows),paired,directory/name)

    complete = physical(requests,'continuations')
    prefixes={}
    for request, result in zip(requests,complete['cases'],strict=True):
        for site in result['instructions']:
            prefixes.setdefault(site,dict(request,id=100+len(prefixes),exit_entry=site))
    assert set(prefixes)==own, sorted(hex(pc) for pc in own-prefixes.keys())
    halted = physical(list(prefixes.values()),'prefixes')
    observed = physical([mutation,*faults],'observer-and-faults')
    for result in observed['cases'][1:]:
        assert result['observed_read_fault']==dict(result['fault'],instruction_retired=False)
    input_path = directory/'inputs.json'
    input_path.write_text(json.dumps([*requests,*prefixes.values(),mutation,*faults],separators=(',',':')))
    actual=json.loads(run([binary,label,input_path]))
    for expected, (raw, literal) in zip([*complete['cases'],*halted['cases'],*observed['cases']],actual,strict=True):
        tag=label,expected['id'],hex(expected['exit_entry'])
        assert raw==literal, tag
        for key in ABI_KEYS:
            assert raw[key]==expected['exit'][key], (tag,key,raw[key],expected['exit'][key])
        for key in ('instructions','writes','final_banks'):
            assert raw[key]==expected[key], (tag,key)
        assert raw['access_fault']==expected.get('observed_read_fault'), tag

    # A real remapped cell resumes an admitted grammar lane. A forged
    # pointer into a different phase must fail at the dispatch instruction.
    input_path.write_text(json.dumps([dict(invalid,exit_entry=RETURN)],separators=(',',':')))
    rejected = subprocess.run([binary,label,input_path],capture_output=True,text=True,timeout=30)
    assert rejected.returncode==1 and rejected.stderr.strip()=='Required original solver dispatch target unavailable'
    return dict(image_sha256=pin,listing_sha256=LISTING[label],qualified_sites=len(own),
                original_cases=len(requests),prefixes=len(prefixes),comparisons=len(actual)*2,
                original_returns=sum(row['exit_entry']==RETURN for row in requests),
                original_steps=sum(result['single_stepped_original_instructions'] for result in (complete,halted,observed)),
                same_image_remapped_table_cell=1, observer_mutated_dispatch_cell=1,
                physical_unmapped_faults=len(faults), rejected_invalid_target=1, tracer_sha256=tracer_sha,
                original_instruction_patches=complete['original_instruction_patches'])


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
    sources=(HEADER,DRIVER,__file__,'tools/oracle_sandbox_first_person_hardware_tu15.py',
             'tools/validate_native_crt_parser_emission_binding.py','tools/validate_native_crt_bounded_utf16.py')
    outcome['source_sha256']={str(p):sha(p) for p in sources}
    args.report.parent.mkdir(parents=True,exist_ok=True)
    try:
        _,_,all_sites,_=cfg()
        sites={pc for pc in all_sites if START<=pc<0x32d2cc or FETCH<=pc<0x32d9bf}
        assert len(sites)==48
        binary=scratch/'parser-frame'
        command=[args.compiler,'-std=c++20','-O2','-fno-fast-math','-Isrc','-Iinclude','-Itests',
                 '-DHALO2_TEST_CRT_PARSER_FRAME','-DHALO2_TEST_NATIVE_FORMATTER_FLUSH',DRIVER,'-o',binary]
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
