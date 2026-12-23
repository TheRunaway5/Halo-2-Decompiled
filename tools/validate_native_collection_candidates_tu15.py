#!/usr/bin/env python3
"""Compare admitted 30E930 candidates and position transforms to unpatched Xbox TU1.5."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import struct
import subprocess

from validate_native_collection_math_tu15 import ROOT, PIN, SOURCES, fingerprints, physical_original, sha

EXTRA = ("src/physics/native_tu15_contact_features.cpp", "src/physics/native_tu15_contact_features_handoff.cpp")
FIXTURE = r"""
#include "physics/runtime/native_tu15_frame_simplex_kernel.hpp"
#include <iostream>

using namespace halo2;
namespace solve = native_frame_simplex;
using Word = std::uint32_t;
struct Required {
    solve::Services *owner;
    static bool matches(const solve::Services::RequiredOwner &fn,const void *owner) noexcept {
        const auto *self=fn.target<Required>();
        return self && self->owner==owner;
    }
    void operator()(SourcePhysicsContactMemory &,const SourcePhysicsContactRuntimeCall &,
                    SourcePhysicsWorldRuntimeAbi &,const SourcePhysicsContactRecordObserver &) const {
        throw std::logic_error("unexpected external service");
    }
};
int main() try {
    constexpr Word stack=0x61000000, end=stack+4096;
    constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
    constexpr std::array stages{solve::Stage::candidate_first,solve::Stage::candidate_second,
                                solve::Stage::candidate_last,solve::Stage::transform_second};
    auto read=[](auto &v) {
        std::cin.read(reinterpret_cast<char *>(&v),sizeof(v));
        if (!std::cin) throw std::logic_error("incomplete candidate packet");
    };
    auto emit=[](const auto &v) { std::cout.write(reinterpret_cast<const char *>(&v),sizeof(v)); };
    while (std::cin.peek()!=EOF) {
        Word stage,collection,cw,sw,mx,cursor=0;
        SourcePhysicsWorldRuntimeAbi abi{};
        std::array<std::byte,4096> bytes;
        read(stage); read(collection); read(cw); read(sw); read(mx);
        read(abi.gp); read(abi.eflags); read(abi.xmm); read(bytes);
        abi.x87_status=sw;
        SourceRuntimeMemory bank;
        bank.mount(stack,bytes,SourceRuntimeMemory::Access::ReadWrite,"candidate");
        const SourcePhysicsContactRecordObserver observer;
        solve::Services services;
        services.instruction=[&](Word pc){cursor=pc;};
        services.instruction_cursor={&cursor,nullptr,nullptr,sites,std::this_thread::get_id(),
                                     &services.instruction.target_type(),true,true};
        services.required_owner=Required{&services};
        services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),
                                        &services,Required::matches};
        physics_step_detail::FpScope fp({std::uint16_t(cw),mx});
        solve::State state(bank,observer,services,SourcePhysicsContactImage::TitleUpdate15);
        state.load(abi);
        SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
        solve::Owner owner{bank,serial,&bytes,cursor,stack,end,
            [](const void *,Word,std::size_t) noexcept {return true;}};
        NativeTu15ContactFeaturesHandoffPolicy policy{
            stack,end,true,nullptr,nullptr,[&](Word pc){cursor=pc;},&cursor};
        solve::Activity activity{};
        solve::Features features(bank,policy,&activity);
        solve::Scope scope(owner,services,features,activity,
                           collection ? solve::Caller::collection : solve::Caller::pair);
        const auto *p=solve::Provider::current;
        if (!p) throw std::logic_error("candidate provider disabled");
        const auto next=p->run(p->context,state,stages.at(stage));
        if (next==solve::Result::fallback) throw std::logic_error("candidate refused");
        const auto result=state.save();
        std::uint16_t control;
        asm volatile("fnstcw %0":"=m"(control));
        emit(Word(control)); emit(Word(state.fp.word())); emit(Word(_mm_getcsr()));
        emit(result.gp); emit(result.eflags); emit(result.xmm);
        emit(Word(serial.load())); emit(cursor); emit(Word(next==solve::Result::completed));
        bank.read(stack,bytes);
        emit(bytes);
    }
} catch(const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
"""

BASE = 0x61000000
ENTRIES = (0x30EEB1, 0x30F315, 0x30F491, 0x30F40B)
EXITS = ((0x30EA00,0x30F274),(0x30F40B,0x30F458),(0x30EA00,0x30F5D7),(0x30EA00,))
EDGES = (0,1,0x80000000,0x80000001,0x007FFFFF,0x00800000,0x7F800000,0xFF800000,0x7F7FFFFF,
         0xFFC01234,0x7F800123,0x3F800000,0xBF800000)


def samples():
    rows, raw = [], bytearray()
    for collection in range(2):
        sp = BASE + 0x180
        bp = sp + 0x84
        work = sp + (0x110 if collection else 0x190)
        matrix = sp + (0xD0 if collection else 0xC0)
        for stage, entry in enumerate(ENTRIES):
            second = stage in (1,3)
            points = work + (0xE0 if second else 0x20)
            direction = sp + 0x70 if second else work + 0x120
            for i in range(96):
                rng = random.Random(entry+i)
                count = 1 + i%3
                bank = bytearray(rng.randbytes(4096))

                def put(address, value):
                    struct.pack_into('<I', bank, address-BASE, value)

                def f(address, value):
                    struct.pack_into('<f', bank, address-BASE, value)

                if i < 48:
                    # Controlled ties, successful candidates and each
                    # comparison exit. The original computes the branch.
                    for k in range(16):
                        f(matrix+4*k,rng.uniform(-3,3))
                        f(points+4*k,0)
                    for k in range(4):
                        f(direction+4*k,float(k==0))
                        f(points+k*16,4 if k==count else 8 if k==i//3%4 else k)
                    f(sp+0x10,16 if i%7==0 else .125)
                elif i < 72:
                    for at in (points,matrix,direction):
                        for k in range(4 if at==direction else 16):
                            put(at+4*k,rng.choice(EDGES))
                    put(sp+0x10,rng.choice(EDGES))
                put(sp,0x63000000)
                put(sp+4,0x12345678)
                put(sp+8,0x23456789)
                put(bp+4,0x2F876A if collection else 0x2F8994)
                put(bp+12,0x12000000)
                put(bp+16,matrix)
                put(bp+20,0x13000014 if collection else sp+0xB4)
                put(bp+24,sp+0xC0)
                put(work+(4 if second else 0),count)
                gp = [rng.getrandbits(32) for _ in range(3)] + [work+0x120,sp,bp,work,work+4]
                if stage==3:
                    gp[1:3] = [count,points+16*count]
                flags = 0x202 | (rng.getrandbits(12)&0x8D5)
                fp = [(0x7F,0x27F,0x37F)[i%3] | (i%4<<10), 0x4300 | (i&63),
                      0x1F80 | (i//4%4<<13) | (0x8040 if i&16 else 0)]
                xmm = [[rng.getrandbits(32) for _ in range(4)] for _ in range(8)]
                rows.append(dict(id=len(rows),name=f'{entry:x}-{collection}-{i}',entry=entry,gp=gp,eflags=flags,
                                 matrix=0x12345678,source=0x23456789,before_fp=fp,live_x87=[],xmm=xmm,max_steps=200,
                                 stop_before_entries=EXITS[stage],banks=[dict(address=BASE,before=bank.hex())]))
                raw += struct.pack('<46I',stage,collection,*fp,*gp,flags,*sum(xmm,[])) + bank
    return rows, raw


def validate(args, scratch, report):
    from research_mp_sandbox_update_functions import Xbe
    if sha(args.xbe)!=PIN:
        raise ValueError("Unexpected original image")
    closure=FIXTURE + ''.join(f'#include "{name[4:]}"\n' for name in EXTRA)
    report['source_sha256']=fingerprints(closure,__file__)
    rows,payload=samples()
    source=scratch/'frame_candidates.cpp'
    source.write_text(FIXTURE)
    binary=scratch/'frame_candidates'
    command=[args.compiler,'-O2','-std=c++20','-fno-fast-math','-frounding-math','-ffp-contract=off',
             '-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-pthread','-Wno-ignored-attributes',
             '-Isrc','-Iinclude',*SOURCES,*EXTRA,str(source),'-o',str(binary)]
    if args.sanitizers:
        command[1:1]=['-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer']
    report.update(command=command,fixture_sha256=hashlib.sha256(payload).hexdigest(),xbe_sha256=PIN)
    result=subprocess.run(command,cwd=ROOT,capture_output=True,text=True,timeout=300)
    if result.returncode:
        raise RuntimeError(result.stderr[-4000:])
    active=subprocess.run([binary],input=payload,capture_output=True,timeout=30)
    if active.returncode:
        raise RuntimeError(active.stderr.decode()[-3000:])
    observed,proof=physical_original(Xbe(args.xbe),rows,scratch,entries=(0x30E930,),regions=((BASE,4096),),
                                     preserve_x87_prefix=True)
    report.update(original=proof)
    start=0
    coverage={f'{pc:x}':dict(cases=0,stores=0,accepted=0) for pc in ENTRIES}
    for row,original in zip(rows,observed['cases'],strict=True):
        name=row['name']
        if not original['completed'] or not original['live_x87_unchanged'] or original['id']!=row['id']:
            raise ValueError(f'{name} did not return')
        exits=row['stop_before_entries']
        if original['stopped_at'] not in exits:
            raise ValueError(f'{name} escaped continuation')
        values=struct.unpack_from('<47I',active.stdout,start)
        start+=188
        stores,cursor,accepted=values[-3:]
        expected=dict(fp=original['after_fp'],gp=original['boundary_gp'],flags=original['boundary_eflags'],
                      xmm=sum(original['boundary_xmm'],[]),cursor=max(original['executed_sites']),
                      accepted=int(original['stopped_at']==exits[0]),
                      stores=sum(2 if len(w['written'])==32 else 1 for w in original['writes']))
        actual=dict(fp=list(values[:3]),gp=list(values[3:11]),flags=values[11],xmm=list(values[12:44]),
                    cursor=cursor,accepted=accepted,stores=stores)
        for field,value in expected.items():
            if value!=actual[field]:
                raise ValueError(f'{name} {field} {actual[field]} expected {value}')
        if active.stdout[start:start+4096].hex()!=original['banks'][0]['after']:
            raise ValueError(f'{name} memory mismatch')
        start+=4096
        group=coverage[f'{row["entry"]:x}']
        group['cases']+=1
        group['stores']+=stores
        group['accepted']+=accepted
    if len(active.stdout)!=start or fingerprints(closure,__file__)!=report['source_sha256']:
        raise ValueError("Truncated results or changed candidate source")
    report.update(passed=True,counts=coverage)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe',type=Path,required=True)
    parser.add_argument('--report',type=Path,required=True)
    parser.add_argument('--compiler',default='c++')
    parser.add_argument('--sanitizers',action='store_true')
    args=parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error("Use tools/run_test.py")
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    report=dict(passed=False,scratch_owner=str(scratch),retained_large_artifacts=[])
    try:
        validate(args,scratch,report)
    except Exception as error:
        report.update(error=str(error))
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k in ('passed','error','counts')}))
    return 0 if report['passed'] else 1


if __name__=='__main__':
    raise SystemExit(main())
