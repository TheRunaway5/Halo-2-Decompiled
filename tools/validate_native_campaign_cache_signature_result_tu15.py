#!/usr/bin/env python3
"""Compare native cache-signature results and path matching on physical i386."""

import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

from validate_native_campaign_cache_header_validation_tu15 import run_until, step
from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, ROOT, RETURN, STACK,
    Xbe, _Code, destinations, frame,
)

RESULT_HEADER = 'src/campaign/native_campaign_cache_signature_result_tu15.hpp'
COMPARE_HEADER = 'src/campaign/native_campaign_cache_path_compare_tu15.hpp'
RESULT, LOOKUP, COMPARE = 0x21b630, 0x21b830, 0x11f2f0
CALLER, CALL, JOIN = 0x12565f, 0x125664, 0x125669
PATH, DIGEST, REQUIRED, FAILED = 0x47c610, 0x47c714, 0x47c72c, 0x47c72e
BUILTIN, REGISTERED, ENABLED, ROW, NAME = 0x453c28, 0x52beb0, 0x52d494, 0x118, 0x104
FACTORY, FACTORY_INPUT, LOCALE, LOCALE_POINTER = 0x21b770, 0x1002000, 0x48d508, 0x46e8e4
PATH_INPUT, OTHER_PATH, RECORD = 0x1006000, 0x1006400, 0x1007000

SPANS = {
    RESULT: (0x21b710, '57b6b3bcdc7905175daf4545d2ced225926cc37612b23ff84929dd3472875f25'),
    LOOKUP: (0x21b8e0, '3b1918f2d5a418b0cce64793ee8ab0aa3a1d5cb59f06f0fca4755d85d1b04f69'),
    COMPARE: (0x11f370, 'c40f84745eb9bc160f85ab8fab3d9792f6aad56441c9bf07564d0281b0a9f6ee'),
    0x32b946: (0x32b98d, '01a92e7b87d772dc8c6a30d1cef03313f7b125e3ba721cd5df4556d38b4c407c'),
    0x32f02c: (0x32f05c, 'dc15060762ea94896e03479c6dc6f0c8756b015312233f16c0d7f942fc917f00'),
    FACTORY: (0x21b7b0, 'cf07049c8a08391e53a8c8315be2dfc8d9d51087725ad4d76f0ae8bcbdd7abb2'),
}
EDGES = {
    0x21b665: (LOOKUP, 0x21b66a, 8), 0x21b857: (COMPARE, 0x21b85c, 4),
    0x21b894: (COMPARE, 0x21b899, 4), 0x21b69a: (0x32a4e0, 0x21b69f, 16),
    0x11f2fc: (0x32b946, 0x11f301, 8), 0x11f309: (0x32b946, 0x11f30e, 8),
    0x11f330: (0x32b946, 0x11f335, 8), 0x11f33d: (0x32b946, 0x11f342, 8),
    0x32b981: (0x32f02c, 0x32b986, 12),
}
END_FLAGS = {'add', 'sub', 'sbb', 'cmp', 'test', 'neg', 'xor', 'and', 'or', 'inc', 'dec'}


def authenticate(image, code):
    assert hashlib.sha256(image.data).hexdigest()==NEW_PIN
    for start,(end,digest) in SPANS.items():
        assert hashlib.sha256(image.read(start,end-start)).hexdigest()==digest
    for site,(target,continuation,_) in {**EDGES,CALL:(RESULT,JOIN,8)}.items():
        op=code.at(site)
        assert op.mnemonic=='call' and op.operands[0].imm==target and site+op.size==continuation
    actual=image.read(BUILTIN,13*ROW)
    assert hashlib.sha256(actual).hexdigest()=='4685f115032de4dfe3d87d9ec0686e69c44970f4ef7e31dc936acd39a049a428'
    return actual


def registered_fixture(cpu, builtins):
    raw = bytearray(ENABLED-REGISTERED)
    custom = []
    for index in range(20):
        name = (f'physical\\cache\\registered_{index:02}').encode() if index!=10 else builtins[6][:NAME].split(b'\0',1)[0]
        digest = builtins[(index+3)%13][NAME:]
        start = 4+index*ROW
        raw[start:start+len(name)] = name
        raw[start+NAME:start+ROW] = digest
        custom.append((name,digest))
    struct.pack_into('<i',raw,0,20)
    cpu.write(FACTORY_INPUT,raw)
    cpu.write(STACK,struct.pack('<I',RETURN))
    cpu.prepare(FACTORY,STACK,{'rax':FACTORY_INPUT})
    cpu.trace(6,cpu.debug_offset+7*8,0)
    assert run_until(cpu,RETURN).rax&0xff==1
    published=cpu.read(REGISTERED,len(raw)+1)
    assert published==bytes(raw)+b'\1'
    return published, custom


def profiles(builtins, custom):
    for index in (0,10,19):
        name,digest=custom[index]
        yield dict(name=f'registered_{index}',path=name.upper(),digest=digest,selection=('registered',index))
    for index in (0,6,12):
        row=builtins[index]
        yield dict(name=f'builtin_{index}',path=row[:NAME].split(b'\0',1)[0].upper(),digest=row[NAME:],
                   selection=('builtin',index),enabled=index!=6)
    for index in range(5):
        row=builtins[index]
        observed=bytearray(row[NAME:]);observed[index*4]^=1
        yield dict(name=f'mismatch_word_{index}',path=row[:NAME].split(b'\0',1)[0],digest=bytes(observed),
                   selection=('builtin',index),failure=1,mismatch_word=index)
    path=builtins[-1][:NAME].split(b'\0',1)[0]
    for count in (0,-1):
        yield dict(name=f'registered_count_{count}',path=path,digest=builtins[-1][NAME:],
                   selection=('builtin',12),count=count)
    yield dict(name='miss',path=b'registered_cache_absent',digest=builtins[0][NAME:],selection=None,failure=1)
    yield dict(name='empty_name',path=b'',digest=builtins[0][NAME:],selection=None,failure=1)
    yield dict(name='unsigned',path=b'unsigned_cache',digest=builtins[0][NAME:],selection=None,required=0)
    for value,required in ((1,1),(0x80,0)):
        yield dict(name=f'hardware_failure_{value}',path=path,digest=builtins[-1][NAME:],selection=None,
                   required=required,hardware=value,failure=2)
    yield dict(name='active_locale_exact',path=path,digest=builtins[-1][NAME:],selection=('builtin',12),locale=1)
    yield dict(name='active_locale_case',path=path.upper(),digest=builtins[-1][NAME:],selection=None,locale=1,failure=1)


def setup(cpu, image, case, registration, builtin, seed, entry, caller=False):
    stack = STACK-4*(seed%4)
    gp = [0x81234500+seed*0x65+register*0x139 for register in range(8)]
    gp[4]=stack
    data=bytearray(registration)
    struct.pack_into('<i',data,0,case.get('count',20))
    data[-1]=int(case.get('enabled',True))
    path=case['path']; assert len(path)<NAME
    globals_=bytearray(FAILED-PATH+1)
    globals_[:len(path)]=path
    globals_[DIGEST-PATH:DIGEST-PATH+20]=case['digest']
    globals_[REQUIRED-PATH]=case.get('required',1)
    globals_[FAILED-PATH]=case.get('hardware',0)
    banks={PATH:bytes(globals_),REGISTERED:bytes(data),BUILTIN:builtin,
           LOCALE:struct.pack('<I',case.get('locale',0)),PATH_INPUT:path+bytes(1)}
    if case.get('locale'):
        pointer=struct.unpack('<I',image.read(LOCALE_POINTER,4))[0]
        assert pointer==0x41fc4a
        banks[LOCALE_POINTER]=image.read(LOCALE_POINTER,4)
        banks[pointer]=image.read(pointer,0x200)
    words=(RETURN,PATH_INPUT) if entry==LOOKUP else (RETURN,RECORD)
    if entry==COMPARE:
        gp[0],gp[1]=OTHER_PATH,PATH_INPUT
        banks[OTHER_PATH]=case['other']+bytes(1)
        words=(RETURN,)
    record=stack+12 if caller else RECORD
    pattern=bytes((index+seed*11)%251+1 for index in range(0x620))
    if not caller:banks[RECORD]=pattern[:0x120]
    stack_bytes=bytearray(pattern)
    if not caller:struct.pack_into(f'<{len(words)}I',stack_bytes,0x400,*words)
    banks[stack-0x400]=bytes(stack_bytes)
    for address,raw in banks.items():
        if address in (BUILTIN,LOCALE_POINTER,0x41fc4a): assert cpu.read(address,len(raw))==raw
        else:cpu.write(address,raw)
    cpu.prepare(CALLER if caller else entry,stack,dict(zip(REGS,gp,strict=True)))
    cpu.trace(6,cpu.debug_offset+7*8,0)
    return banks, record, cpu.registers(), JOIN if caller else RETURN


def compare_address(selection):
    if selection is None:return 0
    kind,index=selection
    return (REGISTERED+4 if kind=='registered' else BUILTIN)+index*ROW+NAME


def capture(cpu, image, code, case, registration, builtin, seed, entry, caller=False):
    banks, record, regs, stop=setup(cpu,image,case,registration,builtin,seed,entry,caller)
    if caller:
        while regs.rip!=RESULT:regs=step(cpu,regs,code)
        assert struct.unpack('<II',cpu.read(regs.rsp,8))==(JOIN,record)
    before=frame(cpu,regs)
    starts={at:cpu.read(at,len(raw)) for at,raw in banks.items()}
    writes,calls,counts=[],[],Counter()
    flag_operation=None
    lookup_returns=[]
    while regs.rip!=stop:
        pc=regs.rip; operation=code.at(pc)
        assert sum(counts.values())<25000
        counts[pc]+=1
        if pc==0x21b66a:lookup_returns.append(regs.rax)
        if operation.mnemonic in END_FLAGS or operation.mnemonic=='repe cmpsd':flag_operation=operation.mnemonic
        if operation.mnemonic.startswith('rep stos'):
            size=1 if operation.mnemonic.endswith('b') else 4
            locations=[(regs.rdi,size)] if regs.rcx else []
        else:locations=destinations(operation,regs)
        pending=[(at,width,cpu.read(at,width)) for at,width in locations]
        regs=step(cpu,regs,code)
        writes.extend([pc,at,old.hex(),cpu.read(at,width).hex()] for at,width,old in pending)
        if pc in EDGES:
            target,continuation,size=EDGES[pc]
            assert regs.rip==target
            args=cpu.read(regs.rsp,size)
            assert struct.unpack_from('<I',args)[0]==continuation
            calls.append([pc,[getattr(regs,name)&0xffffffff for name in REGS],args.hex()])
    after=frame(cpu,regs)
    mask=0xec5 if flag_operation in ('test','xor','and','or') else 0xed5
    if entry==RESULT:
        failure=case.get('failure',0)
        assert (regs.rax&0xff)==int(failure==0)
        record_bytes=cpu.read(record,0x120)
        expected = bytearray(0x120)
        if failure:
            struct.pack_into('<I',expected,4,failure)
            expected[8:8+len(case['path'])]=case['path']
            if failure==1:expected[0x10c:]=case['digest']
        assert record_bytes==expected
        assert lookup_returns==([compare_address(case['selection'])]
            if case.get('required',1) and not case.get('hardware') else [])
        if case.get('selection'):
            assert counts[0x21b67c]==case.get('mismatch_word',4)+1
        assert regs.rsp==before['gp'][4]+8
    elif entry==LOOKUP:
        assert regs.rax==compare_address(case['selection']) and regs.rsp==before['gp'][4]+8
    else:
        assert regs.rax&0xffffffff==case['sign']&0xffffffff and regs.rsp==before['gp'][4]+4
    return dict(name=case['name'],entry=entry,caller=caller,before=before,after=after,flag_mask=mask,
                banks=[[at,raw.hex(),cpu.read(at,len(raw)).hex()] for at,raw in starts.items()],
                stores=writes,calls=calls,lookup_returns=lookup_returns,
                hardware_failure=case.get('hardware',0),mismatch_word=case.get('mismatch_word'),
                failure=case.get('failure',0),instructions=sum(counts.values()),compare_words=counts[0x21b67c])


COMPARE_CPP = COMPARE_PREFIX.replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"',
    '#include "campaign/native_campaign_cache_signature_result_tu15.hpp"').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;',
    'namespace signing = native_campaign_cache_signature_result_tu15;')+r'''
void compare_log(const json &expected, const json &observed, const char *kind) {
    if (expected == observed) return;
    unsigned at = 0;
    while (at < expected.size() && at < observed.size() && expected[at] == observed[at]) ++at;
    throw std::runtime_error(std::string(kind)+" index "+std::to_string(at)+" expected "+
        (at<expected.size()?expected[at].dump():"end")+" observed "+(at<observed.size()?observed[at].dump():"end"));
}

unsigned compare(const json &fixture) {
    Memory memory;
    for(const auto &bank:fixture.at("banks")) memory.banks.emplace(bank.at(0),unhex(bank.at(1)));
    auto writes=json::array(), calls=json::array();
    SourcePhysicsContactRuntimeServices services;
    physics_world_runtime_detail::WorldState *running=nullptr;
    SourcePhysicsContactRecordObserver observer=[&](const auto &store) {
        writes.push_back(json::array({store.instruction,store.address,hex(store.before),hex(store.written)}));
        unsigned size=0;
        switch(store.instruction) {
        case 0x21b857u: case 0x21b894u: size=4;break;
        case 0x21b665u: case 0x11f2fcu: case 0x11f309u: case 0x11f330u: case 0x11f33du: size=8;break;
        case 0x32b981u: size=12;break;
        case 0x21b69au: size=16;break;
        }
        if(size) {
            std::vector<std::byte> args(size);
            memory.read(running->gp[4],args);
            calls.push_back(json::array({store.instruction,running->gp,hex(args)}));
        }
    };
    physics_world_runtime_detail::WorldState state{memory,observer,services,SourcePhysicsContactImage::TitleUpdate15};
    running=&state;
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
    signing::SignatureResult result(state);
    switch(fixture.at("entry").get<unsigned>()) {
    case 0x21b630: result.run();break;
    case 0x21b830: result.lookup_expected_digest();break;
    case 0x11f2f0: native_campaign_cache_path_compare_tu15::PathCompare(state).run();break;
    default: throw std::runtime_error("Unknown cache signature fixture owner");
    }
    compare_log(fixture.at("stores"),writes,"Stores");
    compare_log(fixture.at("calls"),calls,"Callee frames");
    check_frame(state.save(),fixture.at("after"),fixture.at("flag_mask"));
    for(const auto &bank:fixture.at("banks"))
        if(memory.banks.at(bank.at(0))!=unhex(bank.at(2)))throw std::runtime_error("Final bank differs");
    return unsigned(writes.size());
}

int main(int argc,char **argv) {
    if(argc!=2)return 2;
    std::ifstream stream(argv[1]);
    const auto fixtures=json::parse(stream);
    unsigned writes=0;
    for(const auto &row:fixtures)try {writes+=compare(row);}
    catch(const std::exception &error) {std::cerr<<row.at("name")<<" "<<row.at("entry")<<": "<<error.what()<<'\n';return 1;}
    std::cout<<fixtures.size()<<" physical signature, digest and path returns, "<<writes<<" ordered stores\n";
}
'''


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    args=parser.parse_args()
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    image=Xbe(NEW_DEFAULT); code=_Code(image,'.text')
    builtin=authenticate(image,code)
    builtins=[builtin[at:at+ROW] for at in range(0,len(builtin),ROW)]
    names=(RESULT_HEADER,COMPARE_HEADER,'src/campaign/native_campaign_cache_ascii_lowercase_tu15.hpp',
           'src/physics/runtime/native_tu15_live_support_leaves.hpp','src/physics/runtime/physics_world_runtime_internal.hpp',
           'include/halo2/prepared_cache_signing_data_tu15.hpp','tools/original_audio_cpu.py',
           str(Path(__file__).resolve().relative_to(ROOT)))
    def pins():return {name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in names}
    source=pins()
    rows=[]
    with OriginalAudioCpu(image,scratch/'original.elf',0x27f,0x1f80) as cpu:
        registration,custom=registered_fixture(cpu,builtins)
        for seed,case in enumerate(profiles(builtins,custom)):
            rows.append(capture(cpu,image,code,case,registration,builtin,seed,RESULT,caller=seed%2==0))
            if case.get('required',1) and not case.get('hardware') and case.get('mismatch_word') is None:
                rows.append(capture(cpu,image,code,case,registration,builtin,seed,LOOKUP))
        path_profiles=(('uppercase_equal',b'path_A',b'PATH_a',0,0),('first_empty',b'',b'a',-1,0),
                       ('second_empty',b'a',b'',1,0),('last_less',b'abc',b'abd',-1,0),
                       ('last_greater',b'abd',b'abc',1,0),('signed_bytes',b'\xffa',b'\xffA',0,0),
                       ('locale_equal',b'abc',b'abc',0,1),('locale_case',b'abc',b'Abc',1,1))
        for seed,(name,path,other,sign,locale) in enumerate(path_profiles):
            case=dict(name=name,path=path,other=other,sign=sign,locale=locale,digest=bytes(20))
            rows.append(capture(cpu,image,code,case,registration,builtin,seed,COMPARE))
    path=scratch/'fixtures.json'; path.write_text(json.dumps(rows,separators=(',',':')))
    probe=scratch/'compare.cpp';probe.write_text(COMPARE_CPP)
    results={}
    for compiler in ('g++','clang++'):
        binary=scratch/compiler
        subprocess.run([compiler,'-std=c++20','-O2','-fno-fast-math','-ffp-contract=off','-frounding-math',
                        '-Iinclude','-Isrc',str(probe),'-o',str(binary)],cwd=ROOT,check=True)
        results[compiler]=subprocess.check_output([binary,path],text=True).strip()
        print(compiler,results[compiler],flush=True)
    assert source==pins()
    report=dict(passed=True,original_sha256=NEW_PIN,original_instructions_patched=False,
                source_sha256=source,compilers=results,owners=SPANS,original_registration=FACTORY,
                profiles=len(rows),result_cases=sum(row['entry']==RESULT for row in rows),
                chosen_digest_cases=sum(row['entry']==LOOKUP for row in rows),
                caller_route_cases=sum(row['caller'] for row in rows),
                actual_21b665_calls=sum(call[0]==0x21b665 for row in rows for call in row['calls']),
                mismatch_words=[row['mismatch_word'] for row in rows if row['mismatch_word'] is not None],
                hardware_failures=sum(bool(row['hardware_failure']) for row in rows),
                original_instructions=sum(row['instructions'] for row in rows),
                ordered_stores=sum(len(row['stores']) for row in rows),
                matching_callee_frames=sum(len(row['calls']) for row in rows),
                owned_scratch=str(scratch),retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
