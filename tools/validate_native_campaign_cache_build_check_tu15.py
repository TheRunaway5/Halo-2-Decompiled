#!/usr/bin/env python3
"""Compare the TU1.5 build check at both unchanged original callers."""

import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess

from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, ROOT, RETURN, STACK,
    Xbe, _Code, destinations, frame,
)

HEADER = 'src/campaign/native_campaign_cache_build_check_tu15.hpp'
ENTRY, END = 0x12130, 0x12190
BUILD_TABLE, BUILD_TEXT = 0x44892c, 0x45c3b8
BUILD = b'02.09.27.09809\0'
BUILD_POINTER = struct.pack('<I', BUILD_TEXT)
BUILD_RECORD = BUILD_POINTER + bytes.fromhex('00000034')
HEADER_BASE, SAVED_BASE, DIRECT_TEXT = 0x556590, 0x1004000, 0x1006500
TITLE_OWNER, ARENA = 0x4f295c, 0x4f2950
CRT_SEARCH, SAVED_OPTIONS = 0x32baf0, 0x13ac60
CALLERS = {
    'cache': (0x12533a, 0x125347, 0x12534c, HEADER_BASE+0x120),
    'saved': (0x127030, 0x12703e, 0x127043, SAVED_BASE+0x108),
}
BODY_PIN = 'bdbcb4dd28f67c5f5f4ef12c039a187fc2da6108c941c273270d8b171a0c17b3'


def authenticate(image, code):
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    assert hashlib.sha256(image.read(ENTRY, END-ENTRY)).hexdigest() == BODY_PIN
    assert image.read(BUILD_TABLE,len(BUILD_RECORD)) == BUILD_RECORD
    assert image.read(BUILD_TEXT,len(BUILD)) == BUILD
    assert hashlib.sha256(image.read(BUILD_TABLE,8)).hexdigest() == 'fb784326dcd488ebe9a09c59e54224e16962ac1234536489355f96f39c535912'
    assert hashlib.sha256(image.read(BUILD_TEXT,len(BUILD))).hexdigest() == 'f6232c8a2d5e51f9c914bb1f574e658861dd73a5cb2fa2866d85c60c5ba694d5'
    calls=set()
    for section in ('.text','DSOUND'):
        text=image.section(section); raw=image.section_bytes(text)
        for match in re.finditer(b'[\xe8\xe9]',raw):
            site=match.start()
            if site+5<=len(raw) and (text.va+site+5+struct.unpack_from('<i',raw,site+1)[0])&0xffffffff==ENTRY:
                calls.add(text.va+site)
    assert calls == {site for _,site,_,_ in CALLERS.values()}
    for _,site,resume,_ in CALLERS.values():
        operation=code.at(site)
        assert operation.mnemonic=='call' and operation.operands[0].imm==ENTRY and site+operation.size==resume
    assert code.at(0x127078).operands[0].imm==CRT_SEARCH
    assert code.at(0x12708b).operands[0].imm==SAVED_OPTIONS


def step(cpu, regs, code):
    operation=code.at(regs.rip)
    assert cpu.read(operation.address,operation.size)==operation.bytes
    cpu.trace(9)
    return cpu.wait_stop()


def profiles():
    yield dict(name='direct_exact',build=BUILD)
    yield dict(name='direct_nul_terminates',build=BUILD+b'unread')
    for index in range(len(BUILD)-1):
        for delta in (-1,1):
            altered=bytearray(BUILD); altered[index]+=delta
            yield dict(name=f'direct_byte_{index}_{delta}',build=bytes(altered))
    for name, value in (('first_empty',b'\0'),('second_empty',b'0\0'),('last_empty',BUILD[:-2]+b'\0'),
                        ('longer',BUILD[:-1]+b'.x\0'),('high_80',b'\x80'+BUILD[1:]),
                        ('high_ff',b'0\xff'+BUILD[2:])):
        yield dict(name=f'direct_{name}',build=value)
    for name,build in (('positive',BUILD),('negative',b'12.09.27.09809\0'),
                       ('wrong_suffix',BUILD[:-1]+b'1\0')):
        yield dict(name=f'cache_{name}',route='cache',build=build)
    scenarios=(('valid',BUILD,True,True,b'scenarios\\solo\\00a_introduction\0'),
               ('wrong_build',b'02.09.27.09808\0',True,True,b'scenarios\\solo\\00a_introduction\0'),
               ('wrong_title',BUILD,False,True,b'scenarios\\solo\\00a_introduction\0'),
               ('wrong_arena',BUILD,True,False,b'scenarios\\solo\\00a_introduction\0'),
               ('empty_path',BUILD,True,True,b'\0'),('no_slash',BUILD,True,True,b'00a_introduction\0'),
               ('slash_at_start',BUILD,True,True,b'\\00a_introduction\0'))
    for name,build,title,arena,path in scenarios:
        yield dict(name=f'saved_{name}',route='saved',build=build,title=title,arena=arena,path=path)


def setup(cpu, image, case, seed):
    route=case.get('route')
    start,call,join,argument=CALLERS[route] if route else (ENTRY,0,RETURN,DIRECT_TEXT)
    stack=STACK-4*(seed%4)
    gp=[0x81724200+seed*0x165+register*0x139 for register in range(8)]
    gp[4]=stack
    stack_data=bytearray((index+seed*11)%251+1 for index in range(0x500))
    struct.pack_into('<II',stack_data,0x400,RETURN,argument)
    banks={stack-0x400:bytes(stack_data),BUILD_TABLE:image.read(BUILD_TABLE,len(BUILD_POINTER)),
           BUILD_TEXT:image.read(BUILD_TEXT,len(BUILD))}
    if route=='cache':
        header=bytearray(0x800)
        header[0x120:0x120+len(case['build'])]=case['build']
        banks[HEADER_BASE]=bytes(header)
        gp[0]=(gp[0]&~0xff)|1
    elif route=='saved':
        title,arena=0x832f0000+seed*0x100,0x85439000+seed*0x100
        saved=bytearray(0x230)
        struct.pack_into('<II',saved,0,title+int(not case['title']),arena+int(not case['arena']))
        saved[8:8+len(case['path'])]=case['path']
        saved[0x108:0x108+len(case['build'])]=case['build']
        banks.update({SAVED_BASE:bytes(saved),TITLE_OWNER:struct.pack('<I',title),ARENA:struct.pack('<I',arena)})
        gp[0]=SAVED_BASE
    else:
        banks[argument]=case['build']
    for address,data in banks.items():
        if address in (BUILD_TABLE,BUILD_TEXT): assert cpu.read(address,len(data))==data
        else: cpu.write(address,data)
    cpu.prepare(start,stack,dict(zip(REGS,gp,strict=True)))
    cpu.trace(6,cpu.debug_offset+7*8,0)
    return banks, cpu.registers(), call, join, argument


def comparison_read(cpu, regs, pc):
    if pc==0x12140:return BUILD_TABLE,4
    if pc in (0x12148,0x12154):return regs.rcx+int(pc==0x12154),1
    if pc in (0x1214c,0x12159):return regs.rsi+int(pc==0x12159),1
    return None


def capture_caller_suffix(cpu, regs, code, case, expected):
    route=case['route']
    if route=='cache':
        for _ in range(2):regs=step(cpu,regs,code)
        assert regs.rip==(0x125354 if expected else 0x125434)
        return dict(continuation=regs.rip,crt_calls=0)

    path=case['path']; slash=path.find(b'\\')
    expects_crt=expected and case['title'] and case['arena'] and path[:1]!=b'\0'
    expects_options=expects_crt and slash>=0
    counts=Counter(); result=None
    while regs.rip not in (RETURN,SAVED_OPTIONS):
        assert sum(counts.values())<5000
        counts[regs.rip]+=1
        if regs.rip==0x12707d:result=regs.rax
        regs=step(cpu,regs,code)
    assert counts[0x127078]==counts[CRT_SEARCH]==int(expects_crt)
    assert result==(SAVED_BASE+8+slash if expects_options else 0 if expects_crt else None)
    assert regs.rip==(SAVED_OPTIONS if expects_options else RETURN)
    if expects_options:
        assert struct.unpack('<II',cpu.read(regs.rsp,8))==(0x127090,SAVED_BASE+0x130)
    else:assert regs.rax&0xff==0
    return dict(continuation=regs.rip,crt_calls=counts[CRT_SEARCH],crt_result=result,
                title_owner_matched=case['title'],arena_matched=case['arena'])


def capture(cpu, image, code, case, seed):
    banks, regs, call, join, argument=setup(cpu,image,case,seed)
    caller=None
    if call:
        for steps in range(10):
            site=regs.rip
            regs=step(cpu,regs,code)
            if regs.rip==ENTRY:
                assert site==call
                break
        assert regs.rip==ENTRY
        stack=cpu.read(regs.rsp,8)
        assert struct.unpack('<II',stack)==(join,argument)
        caller=dict(site=call,retained_call_frame=stack.hex(),prefix_steps=steps+1)
    before=frame(cpu,regs)
    previous={at:cpu.read(at,len(raw)) for at,raw in banks.items()}
    stores, reads, sites, steps = [], [], set(), 0
    while regs.rip!=join:
        pc=regs.rip; sites.add(pc); steps+=1
        assert ENTRY<=pc<END and steps<400
        read=comparison_read(cpu,regs,pc)
        if read:
            at,width=read
            reads.append([at,width,cpu.read(at,width).hex()])
        pending=[(at,width,cpu.read(at,width)) for at,width in destinations(code.at(pc),regs)]
        regs=step(cpu,regs,code)
        stores.extend([pc,at,old.hex(),cpu.read(at,width).hex()] for at,width,old in pending)
    expected=case['build'].split(b'\0',1)[0]==BUILD[:-1]
    assert regs.rax&0xff==int(expected) and regs.rsp==before['gp'][4]+8
    assert len(stores)==4 and reads[0]==[BUILD_TABLE,4,BUILD_POINTER.hex()]
    after=frame(cpu,regs)
    final=[[at,raw.hex(),cpu.read(at,len(raw)).hex()] for at,raw in previous.items()]
    if caller:caller.update(capture_caller_suffix(cpu,regs,code,case,expected))
    return dict(name=case['name'],before=before,after=after,accepted=expected,caller=caller,reads=reads,
                sites=sorted(sites),instructions=steps,stores=stores,banks=final,flag_mask=0xec5 if expected else 0xed5,
                argument=argument,argument_bytes=len(case['build']))


COMPARE = COMPARE_PREFIX.replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"',
    '#include "campaign/native_campaign_cache_build_check_tu15.hpp"').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;',
    'namespace build_check = native_campaign_cache_build_check_tu15;').replace(
    '    void read(std::uint32_t address, std::span<std::byte> bytes) const override {',
    '    std::function<void(std::uint32_t,std::span<const std::byte>)> read_observer;\n'
    '    void read(std::uint32_t address, std::span<std::byte> bytes) const override {').replace(
    'bytes.size()), bytes.begin());\n    }',
    'bytes.size()), bytes.begin());\n        if(read_observer)read_observer(address,bytes);\n    }')+r'''
unsigned compare(const json &fixture) {
    Memory memory;
    for(const auto &bank:fixture.at("banks"))memory.banks.emplace(bank.at(0),unhex(bank.at(1)));
    auto reads=json::array(), stores=json::array();
    const auto argument=fixture.at("argument").get<std::uint32_t>();
    const auto bytes=fixture.at("argument_bytes").get<unsigned>();
    memory.read_observer=[&](std::uint32_t address,std::span<const std::byte> data) {
        if(address==0x44892cu || (address>=0x45c3b8u && address<0x45c3c7u) ||
           (address>=argument && address-argument<bytes))
            reads.push_back(json::array({address,data.size(),hex(data)}));
    };
    SourcePhysicsContactRuntimeServices services;
    SourcePhysicsContactRecordObserver observer=[&](const auto &store) {
        stores.push_back(json::array({store.instruction,store.address,hex(store.before),hex(store.written)}));
    };
    physics_world_runtime_detail::WorldState state{memory,observer,services,SourcePhysicsContactImage::TitleUpdate15};
    SourcePhysicsWorldRuntimeAbi abi{};
    const auto &before=fixture.at("before");
    abi.gp=before.at("gp").get<decltype(abi.gp)>();
    abi.eflags=before.at("flags");
    abi.x87_status=before.at("fp")[1];
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{before.at("fp")[0],before.at("fp")[2]};
    const auto xmm=unhex(before.at("xmm"));
    std::memcpy(abi.xmm.data(),xmm.data(),xmm.size());
    physics_step_detail::FpScope scope(*abi.floating_point);
    state.load(abi);
    build_check::check_build(state);
    check_frame(state.save(),fixture.at("after"),fixture.at("flag_mask"));
    if(reads!=fixture.at("reads"))throw std::runtime_error("Build-table and comparison reads differ");
    if(stores!=fixture.at("stores"))throw std::runtime_error("Ordered build-check stores differ");
    for(const auto &bank:fixture.at("banks"))
        if(memory.banks.at(bank.at(0))!=unhex(bank.at(2)))throw std::runtime_error("Final build-check bank differs");
    return unsigned(stores.size());
}

int main(int argc,char **argv) {
    if(argc!=2)return 2;
    std::ifstream stream(argv[1]);
    const auto fixtures=json::parse(stream);
    unsigned stores=0;
    for(const auto &row:fixtures)try { stores+=compare(row); }
    catch(const std::exception &error) {std::cerr<<row.at("name")<<": "<<error.what()<<'\n';return 1;}
    std::cout<<fixtures.size()<<" physical build-check returns, "<<stores<<" ordered stores\n";
}
'''


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    args=parser.parse_args()
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    image=Xbe(NEW_DEFAULT);code=_Code(image,'.text');authenticate(image,code)
    paths=(HEADER,'src/physics/runtime/physics_world_runtime_internal.hpp','tools/original_audio_cpu.py',
           'tools/validate_native_campaign_menu_local_users_tu15.py','tools/validate_native_campaign_game_exit_tu15.py',
           str(Path(__file__).resolve().relative_to(ROOT)))
    def pins():return {path:hashlib.sha256((ROOT/path).read_bytes()).hexdigest() for path in paths}
    source=pins()
    with OriginalAudioCpu(image,scratch/'original.elf',0x27f,0x1f80) as cpu:
        rows=[capture(cpu,image,code,case,seed) for seed,case in enumerate(profiles())]
    fixture=scratch/'fixture.json';fixture.write_text(json.dumps(rows,separators=(',',':')))
    probe=scratch/'compare.cpp';probe.write_text(COMPARE)
    results={}
    for compiler in ('g++','clang++'):
        binary=scratch/compiler
        subprocess.run([compiler,'-std=c++20','-O2','-fno-fast-math','-ffp-contract=off','-frounding-math',
                        '-Iinclude','-Isrc',str(probe),'-o',str(binary)],cwd=ROOT,check=True)
        results[compiler]=subprocess.check_output([binary,fixture],text=True).strip()
        print(compiler,results[compiler],flush=True)
    assert pins()==source
    report=dict(passed=True,original_sha256=NEW_PIN,body_sha256=BODY_PIN,original_instructions_patched=False,
                source_sha256=source,compilers=results,profiles=len(rows),
                original_callers=[dict(name=row['name'],**row['caller']) for row in rows if row['caller']],
                direct_outgoing_crt_calls=0,retained_build_operands={hex(BUILD_TABLE):BUILD_POINTER.hex(),hex(BUILD_TEXT):BUILD.hex()},
                positive_returns=sum(row['accepted'] for row in rows),negative_returns=sum(not row['accepted'] for row in rows),
                reached_sites=sorted(set().union(*(set(row['sites']) for row in rows))),
                original_instructions=sum(row['instructions'] for row in rows),ordered_stores=sum(len(row['stores']) for row in rows),
                ordered_comparison_reads=sum(len(row['reads']) for row in rows),owned_scratch=str(scratch),retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
