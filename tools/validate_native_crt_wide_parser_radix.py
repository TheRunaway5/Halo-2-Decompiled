#!/usr/bin/env python3
"""Compare wide CRT integer argument preparation to both unchanged originals."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
from itertools import product
import json
import os
from pathlib import Path
import re
import subprocess

from native_frame_misc_replacements import body, digest
from oracle_smg_firing_1_1 import Xbe, _Code
from validate_native_crt_bounded_utf16 import hardware_with_input_controls, replace_once
from validate_native_crt_bounded_wide_formatter import PROVIDER, SOURCE_PINS
from validate_native_crt_parser_emission import DRIVER
from validate_native_crt_parser_emission_binding import run, sha
from validate_native_crt_parser_frame import word
from validate_native_tu15_crt_divide import ABI_KEYS, PROFILES, fixture


HEADER = 'src/physics/runtime/native_tu15_crt_wide_parser_radix.hpp'
RANGES = ((0x32de8e,0x32debc),(0x32e01b,0x32e024),(0x32e052,0x32e09f),(0x32e0c9,0x32e0f1))
ENTRIES = (0x32de8e,0x32de92,0x32e01b,0x32e052,0x32e059,0x32e085)
RESUME = 0x32e0f1
PINS = {
    'tu15': '10ffedcde1e4ad02af069fccbbdcaa6a69b1213ac1cd80f9fb0c494968e76c74',
    'mappack11': 'a4111f1d634854a074805eafa078ade2939f7dce1e20229634c3fe40e1ea16ed',
}


def fixtures(delta):
    frame, args = 0x61218000,0x61310000

    def make(index, entry, flags, argument, bias):
        row = fixture(index,entry-delta,0,0)
        row.update(parser_radix=True,exit_entry=RESUME-delta)
        gp = row['entry_abi']['gp']
        gp[4:6] = [frame-0x460,frame]
        gp[1],gp[7] = bias,2
        stack = bytearray(0x580)
        for offset,value in ((0x10,args),(-4,flags),(-8,-1),(-0x10,11),(-0x18,0),
                             (-0x24,0x4f3e2d1c),(-0x30,0x12345678)):
            stack[0x500+offset:0x504+offset] = word(value)
        row['initial_banks'] = [dict(address=address,hex=data.hex()) for address,data in (
            (frame-0x500,stack),(args,word(argument)+word(0xff112233)+bytes(16)))]
        return row

    rows = [make(index,entry,flags,argument,bias) for index,(entry,flags,argument,bias) in enumerate(
        product(ENTRIES,(0,0x20,0x40,0x60,0x80,0xa0,0x8000,0x8080),(0x7fff,0x8123cdef),(7,0x1122fffe)))]
    mutate_prefix = make(300,0x32e059,0x80,0x8123cdef,39)
    mutate_prefix['mutation'] = dict(site=0x32e079-delta,gp=[[0,0x12340051],[7,9]],words=[[frame-4,0x8000]])
    mutate_argument = make(301,0x32de92,0x20,0x8123cdef,7)
    mutate_argument['mutation'] = dict(site=0x32e0cd-delta,gp=[[3,0x40]],words=[[frame+0x10,args+8]])

    bad = 0x61501000
    faults = []
    for entry,flags,site,reg,value,width,write in (
            (0x32e059,0x80,0x32e073,5,bad+0x24,2,True),
            (0x32e059,0x80,0x32e079,5,bad+0x22,2,True),
            (0x32e059,0x80,0x32e07d,5,bad+0x18,4,True),
            (0x32de92,0x8000,0x32deac,1,bad,4,False),
            (0x32de92,0x8000,0x32deae,1,bad-4,4,False),
            (0x32de92,0x20,0x32e0e1,0,bad+4,2,False),
            (0x32de92,0x40,0x32e0ea,0,bad+4,4,False)):
        row = make(310+len(faults),entry,flags,0x8123cdef,7)
        row['mutation'] = dict(site=site-delta,gp=[[reg,value]])
        row.update(exit_entry=site-delta,fault=dict(instruction=site-delta,address=bad,width=width,write=write))
        faults.append(row)
    return rows,[mutate_prefix,mutate_argument],faults,make(999,0x32de99,0,0,0)


def verify(label,binary,directory,sites,execute,tracer):
    directory.mkdir()
    path,pin,delta,_ = PROFILES[label]
    assert sha(path) == pin
    code = _Code(Xbe(path),'.text')
    own = {p-delta for p in sites}
    listing = ''.join(f'{p:08x} {code.at(p).bytes.hex()} {code.at(p).mnemonic} {code.at(p).op_str}\n'
                      for p in sorted(own))
    assert sha256(listing.encode()).hexdigest() == PINS[label]
    paired = dict(address_map={},entries={f'{p-delta:x}':p-delta for p in ENTRIES},
                  instruction_map={f'{p:x}':p for p in own})

    def capture(rows,name):
        return execute(dict(image='1.1' if delta else '1.5',cases=rows),paired,directory/name)

    normal,mutations,faults,invalid = fixtures(delta)
    rows = [*normal,*mutations,*faults]
    completed = capture(rows,'resumes-and-faults')
    prefixes = {}
    for row,result in zip(normal,completed['cases'][:len(normal)],strict=True):
        for pc in result['instructions']:
            prefixes.setdefault(pc,dict(row,id=400+len(prefixes),exit_entry=pc))
    assert set(prefixes) == own, sorted(map(hex,own-set(prefixes)))
    stopped = capture(list(prefixes.values()),'prefixes')
    requests = directory/'requests.json'
    requests.write_text(json.dumps([*rows,*prefixes.values()],separators=(',',':')))
    actual = json.loads(run([binary,label,requests]))
    for expected,(raw,literal) in zip([*completed['cases'],*stopped['cases']],actual,strict=True):
        tag = label,expected['id'],hex(expected['exit_entry'])
        assert raw == literal, tag
        for key in ABI_KEYS:
            assert raw[key] == expected['exit'][key], (tag,key,raw[key],expected['exit'][key])
        for key in ('instructions','writes','final_banks'):
            assert raw[key] == expected[key], (tag,key,raw[key],expected[key])
        assert raw['access_fault'] == expected.get('observed_read_fault'), tag
    for site in (0x32e073-delta,0x32e079-delta):
        exact = [write for case in completed['cases'] for write in case['writes'] if write['instruction']==site]
        assert exact and all(len(write['written'])==4 for write in exact)
    requests.write_text(json.dumps([invalid],separators=(',',':')))
    rejected = subprocess.run([binary,label,requests],capture_output=True,text=True,timeout=30)
    assert rejected.returncode == 1 and rejected.stderr.strip() == 'Unverified wide CRT parser radix entry'
    return dict(image_sha256=pin,listing_sha256=PINS[label],qualified_sites=len(own),
                entries=[hex(p-delta) for p in ENTRIES],resume=hex(RESUME-delta),
                normal_resumes=len(normal),prefixes=len(prefixes),comparisons=len(actual)*2,
                observer_mutations=len(mutations),physical_unmapped_faults=len(faults),
                exact_utf16_prefix_store_sites=[hex(p-delta) for p in (0x32e073,0x32e079)],
                rejected_internal_entry=1,original_steps=sum(report['single_stepped_original_instructions']
                    for report in (completed,stopped)),original_instruction_patches=completed['original_instruction_patches'],
                tracer_sha256=tracer)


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
    sources = (HEADER,DRIVER,PROVIDER,__file__,'tools/validate_native_crt_bounded_utf16.py',
               'tools/oracle_sandbox_first_person_hardware_tu15.py')
    outcome['source_sha256'] = {str(path):sha(path) for path in sources}
    args.report.parent.mkdir(parents=True,exist_ok=True)
    try:
        original = body(PROVIDER.read_text(),'32db25',complete_cfg=True)
        assert digest(original) == SOURCE_PINS['32db25']
        sites = {int(pc,16) for pc in re.findall(r'instruction\(0x([0-9a-f]+)u\)',original[0])}
        sites = {pc for pc in sites if any(start <= pc < end for start,end in RANGES)}
        assert len(sites) == 45
        driver = Path(DRIVER).read_text()
        driver = replace_once(driver,'#include "physics/runtime/native_tu15_crt_parser_radix.hpp"',
                              '#include "physics/runtime/native_tu15_crt_wide_parser_radix.hpp"')
        driver = replace_once(driver,'collect_parser_integer<Literal, Image>(state, entry)',
                              'collect_wide_parser_integer<Literal, Image>(state, entry)')
        generated = scratch/'wide-radix-driver.cpp'
        generated.write_text(driver)
        binary = scratch/'wide-radix'
        command = [args.compiler,'-std=c++20','-O2','-fno-fast-math','-Isrc','-Iinclude','-Itests',
                   '-DHALO2_TEST_CRT_PARSER_RADIX','-DHALO2_TEST_NATIVE_FORMATTER_FLUSH',generated,'-o',binary]
        if args.sanitize:
            command.extend(('-fsanitize=address,undefined','-fno-omit-frame-pointer','-fno-sanitize-recover=all'))
        outcome['compile_command'] = list(map(str,command))
        run(command,timeout=420)
        execute,tracer = hardware_with_input_controls(scratch)
        with ThreadPoolExecutor(2) as pool:
            work = {label:pool.submit(verify,label,binary,scratch/label,sites,execute,tracer) for label in PROFILES}
            outcome['profiles'] = {label:job.result() for label,job in work.items()}
        assert all(sha(path)==expected for path,expected in outcome['source_sha256'].items()),'Source cohort changed during verification'
        outcome['passed'] = True
    except BaseException as error:
        outcome['error'] = repr(error)
        raise
    finally:
        args.report.write_text(json.dumps(outcome,indent=2,sort_keys=True)+'\n')


if __name__ == '__main__':
    main()
