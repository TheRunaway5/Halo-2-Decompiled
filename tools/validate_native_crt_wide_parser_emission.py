#!/usr/bin/env python3
"""Compare the wide parser emission stage and its actual children to i386."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import subprocess

from generate_physics_live_support_tu15 import complete_body
from native_frame_misc_replacements import body, digest
from oracle_smg_firing_1_1 import Xbe, _Code, _trace
from validate_native_crt_bounded_utf16 import hardware_with_input_controls, replace_once
from validate_native_crt_bounded_wide_formatter import ORIGINAL_PINS, PROVIDER, SOURCE_PINS
from validate_native_crt_parser_emission import DRIVER, FRAME, STREAM, BUFFER, INPUT
from validate_native_crt_parser_emission_binding import run, sha
from validate_native_crt_parser_frame import word
from validate_native_tu15_crt_divide import ABI_KEYS, PROFILES, fixture


RUNTIME = 'src/physics/runtime/'
HEADER = RUNTIME+'native_tu15_crt_wide_parser_emission.hpp'
ENTRY,CLEANUP,POP,RESUME = 0x32e1a7,0x32e29f,0x32e2b1,0x32e2b2
CALLS = {0x32e1fa:0x32dac3,0x32e20e:0x32dae8,0x32e227:0x32dac3,0x32e250:0x330389,
         0x32e268:0x32da9e,0x32e282:0x32dae8,0x32e297:0x32dac3,0x32e2a8:0x32ed91}
PINS = {
    'tu15': 'b44f5b3dd5c2f50e3f071a5345a4295f85740efd7b8ec967e7d17e8e76b74c8f',
    'mappack11': 'cb43a6f1a07226cd079b4a39c905051a226cee05832cbab939d6b81cd5fec9a1',
}

# The shared driver stays unchanged. This scoped branch composes the actual
# native child kernels and admits only independent fixture service boundaries.
NATIVE_CASE = '''        else if (row.value("wide_parser_emission", false)) {
            constexpr auto xapi = Address::xapi;
            constexpr auto frame_offset = Address::legacy ? 0u : 0x3b70u;
            const auto log = [&](WorldState& child, std::uint32_t target) {
                parser_calls.push_back({physics_step_detail::r(memory,child.gp[4]),pc(target)});
            };
            const auto unsupported = [](auto&, auto target, auto) {
                throw std::runtime_error("Unexpected wide writer service " + std::to_string(target));
            };
            const auto writer = [&](WorldState& child) {
                put_wide_character<Literal,Image>(child,unsupported,[&](WorldState& stream) {
                    flush_wide_character<Literal,Image>(stream,unsupported);
                });
            };
            const auto single = [&](WorldState& child) {
                native_tu15_crt_wide_output::emit_character<Literal,Image>(child,writer);
            };
            const auto repeat = [&](WorldState& child) {
                log(child,0x32dac3u);
                native_tu15_crt_wide_output::emit_repeat<Literal,Image>(child,single);
            };
            const auto span = [&](WorldState& child) {
                log(child,0x32dae8u);
                native_tu15_crt_wide_output::emit_span<Literal,Image>(child,single);
            };
            const auto emit_unit = [&](WorldState& child) { log(child,0x32da9eu); single(child); };
            const auto convert = [&](WorldState& child) {
                log(child,0x330389u);
                native_crt_single_byte_widen::convert<Literal,Image>(child);
            };
            const auto release = [&](WorldState& child) {
                log(child,0x32ed91u);
                native_tu15_crt_exit::free_crt_block<Literal,Image>(child,
                    [&](WorldState& frame, auto target, auto) {
                        if (target == pc(0x32a6e4u))
                            native_process_startup::enter_exception_frame<frame_offset>(frame,[](auto v) { return v+frame_offset; });
                        else if (target == pc(0x32a71fu))
                            native_process_startup::leave_exception_frame<frame_offset>(frame);
                        else if (target == xapi(0x2db419u) && target == stop)
                            throw Interrupted{};
                        else
                            throw std::runtime_error("Unexpected wide parser free service");
                    });
            };
            const auto resume = emit_wide_parser_conversion<Literal,Image>(state,entry,repeat,span,emit_unit,convert,release);
            if (resume != stop) throw std::runtime_error("Wrong wide CRT parser emission continuation");
            throw Interrupted{};
        }
'''


def fixtures(delta):
    def row(index,name,flags=0,width=5,length=3,head='',wide=False,payload=b'A\xfeZ',capacity=96,
            *, entry=ENTRY,stop=RESUME,allocation=0,suppress=0,limit=1,count_only=False):
        result = fixture(index,entry-delta,0,0)
        result.update(name=name,wide_parser_emission=True,exit_entry=stop-delta)
        stack = bytearray(0x640)
        fp = 0x5c0
        sp = FRAME-0x460
        result['entry_abi']['gp'][4:6] = [sp,FRAME]
        for offset,value in ((8,STREAM),(-4,flags),(-0xc,INPUT),(-0x10,length),(-0x14,0),
                             (-0x18,len(head)),(-0x1c,int(wide)),(-0x20,width),(-0x2c,allocation),
                             (-0x34,suppress),(-0x44,0x153012dd),(-0x460,0x13579bdf)):
            stack[fp+offset:fp+offset+4] = word(value)
        start = fp-0x24
        stack[start:start+len(head)*2] = head.encode('utf-16-le')
        buffer = 0 if count_only else BUFFER
        state = b''.join(map(word,(buffer,capacity,buffer,0x42,7,0,0,0)))
        fs = result['entry_abi']['fs_base']
        result['initial_banks'] = [dict(address=address,hex=data.hex()) for address,data in (
            (FRAME-fp,stack),(STREAM,state),(BUFFER,bytes(128)),(INPUT,payload+bytes(24)),
            (0x469828 if delta else 0x46e8e8,word(limit)),
            (0x56b800 if delta else 0x573720,word(0)),(fs,word(0x81928394)))]
        return result

    rows = [row(0,'narrow-padded'),row(1,'wide-span',wide=True,payload='aΩz'.encode('utf-16-le')),
            row(2,'after-space',flags=4,width=8),row(3,'zero-fill',flags=8,width=8,head='0x'),
            row(4,'zero-and-left',flags=12,width=8,head='0X'),row(5,'minus',flags=0x143,width=8),
            row(6,'plus',flags=0x43,width=8),row(7,'space',flags=0x42,width=8),
            row(8,'signed-no-sign',flags=0x40,width=0,length=0),row(9,'sign-and-span',flags=0x43,
                width=6,wide=True,length=2,payload='ab'.encode('utf-16-le')),
            row(10,'nul-during-conversion',payload=b'a\0z'),row(11,'zero-max-extent',limit=0),
            row(12,'no-output',suppress=1),row(13,'direct-cleanup',entry=CLEANUP),row(14,'literal-pop',entry=POP),
            row(15,'count-only-span',wide=True,payload='xyz'.encode('utf-16-le'),count_only=True),
            row(16,'count-only-narrow',count_only=True),row(17,'negative-span',length=-2),
            row(18,'exact-capacity',width=3,capacity=6)]
    null_release = row(20,'real-null-free-return',entry=CLEANUP,allocation=BUFFER)
    null_release['mutation'] = dict(site=0x32e2a5-delta,gp=[],words=[[FRAME-0x2c,0]])
    changed_extent = row(21,'live-mb-cur-max',length=2,width=2)
    changed_extent['mutation'] = dict(site=0x32e242-delta,skip=1,gp=[],words=[
        [(0x469828 if delta else 0x46e8e8),0]])
    nonnull_release = row(22,'non-null-free-import',entry=CLEANUP,allocation=BUFFER,
                          stop=0x2db419-(0x3ab0 if delta else 0)+delta)

    faults = []
    bad = 0x61501000
    for entry,flags,site,reg,value,size,write in (
            (ENTRY,0x140,0x32e1bd,5,bad+0x24,2,True),
            (ENTRY,0,0x32e202,4,bad+4,4,True),
            (ENTRY,0,0x32e250,4,bad+4,4,True),
            (POP,0,POP,4,bad,4,False)):
        item = row(30+len(faults),'fault',flags,entry=entry,stop=site)
        item['mutation'] = dict(site=site-delta,gp=[[reg,value]])
        item['fault'] = dict(instruction=site-delta,address=bad,width=size,write=write)
        faults.append(item)
    return rows,[null_release,changed_extent],nonnull_release,faults,row(99,'unadmitted',entry=0x32e1ab)


def verify(label,binary,directory,slice_sites,execute,tracer):
    directory.mkdir()
    path,pin,delta,_ = PROFILES[label]
    assert sha(path) == pin
    code = _Code(Xbe(path),'.text')
    own = {pc-delta for pc in slice_sites}
    listing = ''.join(f'{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n'
                      for pc in sorted(own))
    assert sha256(listing.encode()).hexdigest()==PINS[label]
    for site,target in CALLS.items():
        instruction = code.at(site-delta)
        assert instruction.mnemonic=='call' and instruction.operands[0].imm==target-delta
    children = (0x32da9e,0x32dac3,0x32dae8,0x32bf34,0x330491,0x330389,0x32ed91,0x32a6e4,0x32a71f)
    roots = {pc-delta for pc in children}
    selected = set(own)
    for target in children:
        child = set(_trace(code,target-delta,roots).code) if target in ORIGINAL_PINS else set(complete_body(code,target-delta).code)
        if target in ORIGINAL_PINS:
            count,*pins = ORIGINAL_PINS[target]
            listing = ''.join(f'{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n'
                              for pc in sorted(child))
            assert len(child)==count and sha256(listing.encode()).hexdigest()==pins[bool(delta)]
        selected.update(child)
    paired = dict(address_map={},entries={f'{p-delta:x}':p-delta for p in (ENTRY,CLEANUP,POP)},
                  instruction_map={f'{pc:x}':pc for pc in selected})

    def capture(rows,name):
        return execute(dict(image='1.1' if delta else '1.5',cases=rows),paired,directory/name)

    normal,mutations,nonnull,faults,invalid = fixtures(delta)
    rows = [*normal,*mutations,nonnull,*faults]
    physical = capture(rows,'resumes-and-faults')
    prefixes = {}
    for row,result in zip([*normal,*mutations],physical['cases'][:len(normal)+len(mutations)],strict=True):
        for pc in result['instructions']:
            if pc in own:
                prefixes.setdefault(pc,dict(row,id=200+len(prefixes),exit_entry=pc))
    assert set(prefixes)==own,sorted(map(hex,own-set(prefixes)))
    stopped = capture(list(prefixes.values()),'prefixes')
    requests = directory/'requests.json'
    requests.write_text(json.dumps([*rows,*prefixes.values()],separators=(',',':')))
    actual = json.loads(run([binary,label,requests]))
    for expected,(raw,literal) in zip([*physical['cases'],*stopped['cases']],actual,strict=True):
        tag = label,expected['id'],hex(expected['exit_entry'])
        assert raw==literal,tag
        for key in ABI_KEYS:
            assert raw[key]==expected['exit'][key],(tag,key,raw[key],expected['exit'][key])
        for key in ('instructions','writes','final_banks'):
            assert raw[key]==expected[key],(tag,key)
        calls = []
        for pc in expected['instructions']:
            if pc+delta in CALLS and (not expected.get('fault') or pc != expected['fault']['instruction']):
                calls.append([pc+code.at(pc).size,CALLS[pc+delta]-delta])
        assert raw['parser_calls']==calls,(tag,raw['parser_calls'],calls)
        assert raw['access_fault']==expected.get('observed_read_fault'),tag
    requests.write_text(json.dumps([invalid],separators=(',',':')))
    rejected = subprocess.run([binary,label,requests],capture_output=True,text=True,timeout=30)
    assert rejected.returncode==1 and rejected.stderr.strip()=='Unverified wide CRT parser emission entry'
    return dict(image_sha256=pin,listing_sha256=PINS[label],qualified_sites=len(own),
                entries=[hex(pc-delta) for pc in (ENTRY,CLEANUP,POP)],resume=hex(RESUME-delta),
                direct_call_sites={hex(site-delta):hex(target-delta) for site,target in CALLS.items()},
                complete_resumes=len(normal)+len(mutations),prefixes=len(prefixes),non_null_free_import_boundaries=1,
                real_null_free_returns=1,observer_mutations=len(mutations),physical_unmapped_faults=len(faults),
                comparisons=len(actual)*2,rejected_alternate_entries=1,
                original_steps=sum(data['single_stepped_original_instructions'] for data in (physical,stopped)),
                original_instruction_patches=physical['original_instruction_patches'],tracer_sha256=tracer)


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
    includes = tuple(RUNTIME+name+'.hpp' for name in ('native_tu15_crt_wide_output','native_tu15_crt_put_wide_character',
                     'native_tu15_crt_wide_flush','native_crt_single_byte_widen','native_tu15_crt_exit'))
    sources = (HEADER,DRIVER,PROVIDER,__file__,*includes,'include/halo2/detail/native_process_startup.hpp',
               'tools/validate_native_crt_bounded_utf16.py','tools/oracle_sandbox_first_person_hardware_tu15.py')
    outcome['source_sha256'] = {str(path):sha(path) for path in sources}
    args.report.parent.mkdir(parents=True,exist_ok=True)
    try:
        original = body(PROVIDER.read_text(),'32db25',complete_cfg=True)
        assert digest(original)==SOURCE_PINS['32db25']
        sites = {int(pc,16) for pc in re.findall(r'instruction\(0x([0-9a-f]+)u\)',original[0])}
        sites = {pc for pc in sites if ENTRY<=pc<RESUME}
        assert len(sites)==89
        driver = Path(DRIVER).read_text()
        driver = replace_once(driver,'#include "physics/runtime/native_tu15_crt_parser_emission.hpp"',
            '\n'.join(f'#include "{path.removeprefix("src/")}"' for path in (HEADER,*includes)))
        begin = driver.index('        else if (entry == pc(0x32d8a8u)')
        end = driver.index('\n#endif',begin)
        driver = driver[:begin]+NATIVE_CASE.rstrip()+driver[end:]
        generated = scratch/'wide-emission-driver.cpp'
        generated.write_text(driver)
        binary = scratch/'wide-emission'
        command = [args.compiler,'-std=c++20','-O2','-fno-fast-math','-Isrc','-Iinclude','-Itests',
                   '-DHALO2_TEST_CRT_PARSER_EMISSION','-DHALO2_TEST_NATIVE_FORMATTER_FLUSH',generated,'-o',binary]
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


if __name__=='__main__':
    main()
