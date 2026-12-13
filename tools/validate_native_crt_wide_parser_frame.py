#!/usr/bin/env python3
"""Compare the wide CRT parser frame with both unchanged original images."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import struct
import subprocess

from native_frame_misc_replacements import body, digest
from oracle_smg_firing_1_1 import Xbe, _Code
from validate_native_crt_bounded_utf16 import hardware_with_input_controls, replace_once
from validate_native_crt_bounded_wide_formatter import PROVIDER, SOURCE_PINS
from validate_native_crt_parser_emission import DRIVER, RETURN
from validate_native_crt_parser_emission_binding import run, sha
from validate_native_crt_parser_frame import word
from validate_native_tu15_crt_divide import ABI_KEYS, PROFILES, fixture


HEADER = 'src/physics/runtime/native_tu15_crt_wide_parser_frame.hpp'
NARROW = 'src/physics/runtime/native_tu15_crt_parser_frame.hpp'
START, FETCH, TABLE = 0x32db25,0x32e2b2,0x32e2c9
HANDLERS = (0x32dd3b,0x32dba1,0x32dbbe,0x32dc08,0x32dc44,0x32dc4d,0x32dc86,0x32dd53)
PINS = {
    'tu15': 'e644529710da26ae8ae291b40cd0414efaf61b73cb72a9fe3d8e553ce5ecf788',
    'mappack11': '55aca12006ad0b1fa3986864cd087312437c493bf586e8fc485b10e7fd4449dc',
}


def fixtures(image, delta):
    frame, text = 0x61218000,0x61310000
    classes = 0x41bd58 if delta else 0x41f7c8
    table = TABLE-delta
    transitions = image.read(classes,89)
    handlers = image.read(table,32)
    assert struct.unpack('<8I',handlers) == tuple(pc-delta for pc in HANDLERS)

    def make(index, entry, stop, expression, *, previous=0, count=0, transition=None, target=None):
        row = fixture(index,entry-delta,0,0)
        row['exit_entry'] = stop if stop == RETURN else stop-delta
        row['entry_abi']['gp'][4] = frame+4
        stack = bytearray(0x580)
        at = 0x500
        stack[at:at+24] = b''.join(map(word,(0x12345678,RETURN,0x61313000,text,0x61312000,0)))
        if entry == FETCH:
            row['entry_abi']['gp'][4:6] = [frame-0x460,frame]
            stack[at-0x460:at-0x454] = b''.join(map(word,(0x22334455,0x66778899,0xaabbccdd)))
            stack[at-0x14:at-0x10] = word(count)
            stack[at-0x3c:at-0x38] = word(previous)
        local_transitions = bytearray(transitions)
        if transition is not None:
            local_transitions[8+previous] = transition
        local_handlers = bytearray(handlers)
        if target is not None:
            local_handlers[4:8] = word(target-delta)
        encoded = struct.pack('<'+'H'*len(expression),*expression)+b'\0\0'
        row['initial_banks'] = [dict(address=address,hex=data.hex()) for address,data in (
            (frame-at,stack),(text,encoded),(classes,local_transitions),(table,local_handlers))]
        return row

    cases = [make(0,START,RETURN,()), make(1,START,HANDLERS[1],(ord('%'),)),
             make(2,START,HANDLERS[0],(0x100,)), make(3,START,HANDLERS[0],(ord('y'),)),
             make(4,FETCH,RETURN,()), make(5,FETCH,RETURN,(ord('x'),),count=-1),
             make(6,START,RETURN,(ord('%'),),transition=0xf1),
             make(7,START,HANDLERS[3],(ord('%'),),target=HANDLERS[3]),
             make(8,START,HANDLERS[0],(0xffff,)), make(9,START,HANDLERS[0],(0x1f,))]
    for index, (letter,previous) in enumerate((('A',0),('%',0),('+',1),('*',1),('.',1),('*',4),('h',1),('G',1))):
        cases.append(make(10+index,FETCH,HANDLERS[index],(ord(letter),),previous=previous))
    mutation = make(20,START,HANDLERS[3],(ord('%'),))
    # The original table is unaligned. The physical observer can change the
    # index at the indirect jump, independently of the paired table-cell case.
    mutation['mutation'] = dict(site=0x32db9a-delta,gp=[[0,3]])
    faults = []
    bad = 0x61501000
    for entry,site,reg,value,width,write,expression in (
            (START,START,4,bad+4,4,True,(ord('%'),)),
            (START,0x32db34,2,bad,2,False,(ord('%'),)),
            (START,0x32db55,5,bad-0xc,4,False,(ord('%'),)),
            (START,0x32db62,4,bad+4,4,True,(ord('%'),)),
            (START,0x32db89,4,bad+4,4,True,(ord('%'),)),
            (FETCH,0x32e2b5,0,bad,2,False,(ord('%'),)),
            (START,0x32e2c7,5,bad,4,False,()),
            (START,0x32e2c8,4,bad,4,False,())):
        row = make(30+len(faults),entry,site,expression)
        row['fault'] = dict(instruction=site-delta,address=bad,width=width,write=write)
        row['mutation'] = dict(site=site-delta,gp=[[reg,value]])
        faults.append(row)
    return cases,mutation,faults,make(99,START,RETURN,(ord('%'),),target=0x32e1a7)


def verify(label, binary, directory, sites, execute, tracer):
    directory.mkdir()
    path,pin,delta,_ = PROFILES[label]
    assert sha(path) == pin
    image = Xbe(path)
    code = _Code(image,'.text')
    own = {p-delta for p in sites}
    listing = ''.join(f'{p:08x} {code.at(p).bytes.hex()} {code.at(p).mnemonic} {code.at(p).op_str}\n'
                      for p in sorted(own))
    assert sha256(listing.encode()).hexdigest() == PINS[label]
    selected = dict(address_map={},entries={f'{p-delta:x}':p-delta for p in (START,FETCH)},
                    instruction_map={f'{p:x}':p for p in own})

    def capture(rows,purpose):
        return execute(dict(image='1.1' if delta else '1.5',cases=rows),selected,directory/purpose)

    cases,mutation,faults,invalid = fixtures(image,delta)
    full = capture(cases,'resumes')
    prefixes = {}
    for source,result in zip(cases,full['cases'],strict=True):
        for site in result['instructions']:
            prefixes.setdefault(site,dict(source,id=200+len(prefixes),exit_entry=site))
    assert set(prefixes) == own, sorted(map(hex,own-set(prefixes)))
    stopped = capture(list(prefixes.values()),'prefixes')
    observed = capture([mutation,*faults],'observer-and-faults')
    requests = directory/'requests.json'
    requests.write_text(json.dumps([*cases,*prefixes.values(),mutation,*faults],separators=(',',':')))
    actual = json.loads(run([binary,label,requests]))
    for expected,(raw,literal) in zip([*full['cases'],*stopped['cases'],*observed['cases']],actual,strict=True):
        tag = label,expected['id'],hex(expected['exit_entry'])
        assert raw == literal, tag
        for key in ABI_KEYS:
            assert raw[key] == expected['exit'][key], (tag,key,raw[key],expected['exit'][key])
        for key in ('instructions','writes','final_banks'):
            assert raw[key] == expected[key], (tag,key,raw[key],expected[key])
        assert raw['access_fault'] == expected.get('observed_read_fault'), tag
    requests.write_text(json.dumps([invalid],separators=(',',':')))
    rejected = subprocess.run([binary,label,requests],capture_output=True,text=True,timeout=30)
    assert rejected.returncode == 1 and rejected.stderr.strip() == 'Required original solver dispatch target unavailable'
    return dict(image_sha256=pin,listing_sha256=PINS[label],qualified_sites=len(own),
                entries=[hex(p-delta) for p in (START,FETCH)],handlers=[hex(p-delta) for p in HANDLERS],
                normal_cases=len(cases),physical_returns=sum(row['exit_entry']==RETURN for row in cases),
                prefixes=len(prefixes),comparisons=len(actual)*2,physical_unmapped_faults=len(faults),
                same_image_remapped_table_cell=1,observer_changed_dispatch_index=1,rejected_unknown_target=1,
                original_steps=sum(result['single_stepped_original_instructions'] for result in (full,stopped,observed)),
                original_instruction_patches=full['original_instruction_patches'],tracer_sha256=tracer)


def admit_cursor_rmw_fault(tracer, script):
    # The original ADD uses one memory operand listed as both read and write.
    # Admit its identical unmapped address for both checks before stepping it.
    return replace_once(tracer,'&&write==fault.at("write")&&',
        '&&(write==fault.at("write")||current==0x32db55u||current==0x329fe5u)&&'),script


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    parser.add_argument('--compiler',default='clang++')
    parser.add_argument('--sanitize',action='store_true')
    args = parser.parse_args()
    if 'HALO2_TEST_SCRATCH' not in os.environ:
        parser.error('Run through tools/run_test.py')
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    report = dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[])
    sources = (HEADER,NARROW,DRIVER,__file__,PROVIDER,'tools/validate_native_crt_bounded_utf16.py',
               'tools/oracle_sandbox_first_person_hardware_tu15.py')
    report['source_sha256'] = {str(path):sha(path) for path in sources}
    args.report.parent.mkdir(parents=True,exist_ok=True)
    try:
        original = body(PROVIDER.read_text(),'32db25',complete_cfg=True)
        assert digest(original) == SOURCE_PINS['32db25']
        sites = {int(pc,16) for pc in re.findall(r'instruction\(0x([0-9a-f]+)u\)',original[0])}
        sites = {pc for pc in sites if START <= pc < HANDLERS[1] or FETCH <= pc < TABLE}
        assert len(sites) == 51
        driver = Path(DRIVER).read_text()
        driver = replace_once(driver,'#include "physics/runtime/native_tu15_crt_parser_frame.hpp"',
                              '#include "physics/runtime/native_tu15_crt_wide_parser_frame.hpp"')
        driver = replace_once(driver,'entry == pc(0x32d258u) || entry == pc(0x32d9aau)',
                              'entry == pc(0x32db25u) || entry == pc(0x32e2b2u)')
        driver = replace_once(driver,'decode_parser_state<Literal, Image>(state, entry)',
                              'decode_wide_parser_state<Literal, Image>(state, entry)')
        generated = scratch/'wide-frame-driver.cpp'
        generated.write_text(driver)
        binary = scratch/'wide-frame'
        command = [args.compiler,'-std=c++20','-O2','-fno-fast-math','-Isrc','-Iinclude','-Itests',
                   '-DHALO2_TEST_CRT_PARSER_FRAME','-DHALO2_TEST_NATIVE_FORMATTER_FLUSH',generated,'-o',binary]
        if args.sanitize:
            command.extend(('-fsanitize=address,undefined','-fno-omit-frame-pointer','-fno-sanitize-recover=all'))
        report['compile_command'] = list(map(str,command))
        run(command,timeout=420)
        execute,tracer = hardware_with_input_controls(scratch,customize=admit_cursor_rmw_fault)
        with ThreadPoolExecutor(2) as pool:
            jobs = {label:pool.submit(verify,label,binary,scratch/label,sites,execute,tracer) for label in PROFILES}
            report['profiles'] = {label:job.result() for label,job in jobs.items()}
        assert all(sha(path)==expected for path,expected in report['source_sha256'].items()),'Source cohort changed during verification'
        report['passed'] = True
    except BaseException as error:
        report['error'] = repr(error)
        raise
    finally:
        args.report.write_text(json.dumps(report,indent=2,sort_keys=True)+'\n')


if __name__ == '__main__':
    main()
