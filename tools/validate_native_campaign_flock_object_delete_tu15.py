#!/usr/bin/env python3
"""Compare flock-member BA570 deletion through the original 29CB10 return."""

import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

from oracle_smg_firing_1_1 import Xbe, _Code
from original_audio_cpu import OriginalAudioCpu
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN

ROOT = Path(__file__).resolve().parents[1]
BASE, STACK, STOP = 0x1000000, 0x1001000, 0x3000000
FLOCK, FLOCK_ROWS, FLOCK_BITS, OBJECTS, OBJECT_ROWS, MEMBER, NEXT = (
    BASE+n for n in (0x2100,0x2200,0x2800,0x2900,0x2a00,0x3200,0x3600))
ACTIVATION, TAGS, DEFINITION, SCENARIO, SCHEDULE, REFS = (
    BASE+n for n in (0x4000,0x4100,0x4200,0x4300,0x4400,0x4600))
ENTRY, DELETE, DETACH = 0x29CB10, 0xBA570, 0xC0F60
NONE, DATUM, NEXT_DATUM = 0xffffffff, 0x23230001, 0x24560002
REGS = ('rax','rcx','rdx','rbx','rsp','rbp','rsi','rdi')
REGISTERS = {'e'+name[1:]:name for name in REGS}
NATIVE = 'src/campaign/native_campaign_flock_object_delete_tu15.hpp'
FLOCK_CALLER = 'src/campaign/native_campaign_flock_retirement_tu15.hpp'
DELETION = 'src/physics/native_tu15_object_deletion.cpp'

PROBE = r'''
#include "campaign/native_campaign_flock_object_delete_tu15.hpp"
#include "campaign/native_campaign_flock_retirement_tu15.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>

using namespace halo2;
using Json=nlohmann::json;

std::vector<std::byte> bytes(const std::string &text) {
    std::vector<std::byte> out;
    for(std::size_t i=0;i<text.size();i+=2)out.push_back(std::byte(std::stoul(text.substr(i,2),nullptr,16)));
    return out;
}

struct Memory final:SourcePhysicsContactMemory {
    std::map<std::uint32_t,std::vector<std::byte>> banks;
    std::uint32_t locate(std::uint32_t address,std::size_t size)const {
        auto it=banks.upper_bound(address);
        if(it==banks.begin())throw std::runtime_error("missing bank at "+std::to_string(address));
        --it;
        if(std::uint64_t(address-it->first)+size>it->second.size())
            throw std::runtime_error("escaped bank at "+std::to_string(address));
        return it->first;
    }
    void read(std::uint32_t address,std::span<std::byte> out)const override {
        const auto base=locate(address,out.size());
        std::ranges::copy(std::span(banks.at(base)).subspan(address-base,out.size()),out.begin());
    }
    void write(std::uint32_t address,std::span<const std::byte> in)override {
        const auto base=locate(address,in.size());
        std::ranges::copy(in,banks.at(base).begin()+(address-base));
    }
};

struct Declined {};

int main(int argc,char**argv) {
    if(argc!=2)return 2;
    std::ifstream file(argv[1]);const auto cases=Json::parse(file);
    unsigned writes=0,returns=0,declined=0;
    for(const auto &row:cases) {
        const auto name=row.at("name").get<std::string>();
        const auto check=[&](bool ok,const std::string &why){if(!ok)throw std::runtime_error(name+": "+why);};
        Memory memory;
        for(const auto &bank:row.at("banks"))memory.banks.emplace(bank[0].get<std::uint32_t>(),bytes(bank[1]));
        const auto &expected=row.at("stores");unsigned next=0,callee=0;
        const SourcePhysicsContactRecordObserver observer=[&](const auto&event) {
            check(next<expected.size(),"extra store");
            const auto &want=expected[next];
            check(event.instruction==want[0] && event.address==want[1] &&
                event.before==bytes(want[2]) && event.written==bytes(want[3]),
                "store "+std::to_string(next)+" at "+std::to_string(event.instruction)+" expected "+want.dump());
            ++next;
        };
        const SourcePhysicsContactRuntimeServices services{};
        physics_world_runtime_detail::WorldState state(memory,observer,services,SourcePhysicsContactImage::TitleUpdate15);
        SourcePhysicsContactRuntimeAbi abi{};
        abi.gp=row.at("gp");abi.eflags=0x202;
        abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x27f,0x1f80};
        state.load(abi);
        const auto route=[&](auto &child,std::uint32_t target,std::uint32_t site) {
            check(target==0xba570u && site==0x29cc04u,"unexpected flock child");
            const auto frame=child.save();
            const auto &original=row.at("calls")[callee++];
            check(Json(frame.gp)==original.at("gp") && (frame.eflags&0x8d5u)==original.at("flags"),"BA570 input frame");
            if(!native_campaign_flock_object_delete_tu15::delete_flock_object(child)) {
                const auto after=child.save();
                check(after.gp==frame.gp && after.eflags==frame.eflags,"declined BA570 frame changed");
                throw Declined{};
            }
            const auto output=child.save();
            check(Json(output.gp)==original.at("after_gp") && (output.eflags&0x8d5u)==original.at("after_flags"),
                "BA570 output frame "+Json(output.gp).dump());
        };
        auto target=0x3000000u;
        try {native_campaign_map_retirement_tu15::retire_flock_members(state,route);++returns;}
        catch(const Declined &){target=0xba570u;++declined;}
        const auto actual=state.save();
        check(target==row.at("target"),"return or detach boundary");
        check(next==expected.size() && callee==row.at("calls").size(),"missing stores or child call");writes+=next;
        check(Json(actual.gp)==row.at("after_gp"),"outer general registers "+Json(actual.gp).dump());
        check((actual.eflags&0x8d5u)==row.at("flags"),"outer flags");
        check(actual.xmm==abi.xmm && actual.floating_point->mxcsr==0x1f80 &&
            actual.floating_point->x87_control_word==0x27f && actual.x87_status==0,"FP state");
        for(const auto &bank:row.at("banks"))check(memory.banks.at(bank[0])==bytes(bank[2]),"retained bank bytes");
    }
    std::cout<<returns<<" exact flock returns, "<<declined<<" untouched native declines, "<<writes<<" ordered stores\n";
}
'''


def declarations(shape, seed):
    data=bytearray(0x5000)

    def put(at,value,width=4):
        data[at-BASE:at-BASE+width]=value.to_bytes(width,'little',signed=value<0)

    chain=shape!='nongroup'
    scheduled=shape=='scheduled_reference'
    reference=shape in ('scheduled_reference','reference')
    tracking=shape=='tracking'
    live_attached=shape=='live_attached'
    retiring_attached=shape=='retiring_attached'
    put(STACK,STOP)
    put(ACTIVATION+1,1,1)
    put(FLOCK+0x24,0x28);put(FLOCK+0x38,35)
    put(FLOCK+0x44,FLOCK_ROWS);put(FLOCK+0x48,FLOCK_BITS)
    put(FLOCK_BITS,1);put(FLOCK_BITS+4,2)
    for index in (0,33):
        put(FLOCK_ROWS+index*0x28,0x3110+index,2)
        put(FLOCK_ROWS+index*0x28+4,DATUM if index else NONE)
    put(OBJECTS+0x24,12);put(OBJECTS+0x38,3);put(OBJECTS+0x44,OBJECT_ROWS)
    for index,bits,object_type,body,salt in (
            (1,(0x40 if live_attached else 0x50 if retiring_attached else 1),12 if chain else 7,MEMBER,DATUM>>16),
            (2,0,7,NEXT,NEXT_DATUM>>16)):
        at=OBJECT_ROWS+index*12
        put(at,salt,2);put(at+2,bits,1);put(at+3,object_type,1);put(at+8,body)
        put(body,0xab020002);put(body+0x14,NONE);put(body+0x1c,NONE)
        put(body+0xa4,0x54891200+seed);put(body+0xa8,0x1234,2);put(body+0xab,7,1)
        put(body+0xac,0x7fc0 if tracking and index==1 else 0xffff,2)
        put(body+0xaf,0xff,1);put(body+0xd4,NONE)
        put(body+0x134,int(chain and index==1));put(body+0x13a,-0x20,2)
    put(MEMBER-0x20,0x56200021);put(MEMBER-0x18,NEXT_DATUM)
    put(TAGS+0x28,DEFINITION);put(DEFINITION+2,seed&7,1)
    if scheduled:
        put(MEMBER+4,0x4000);put(SCHEDULE+4,1,2);put(SCHEDULE+8,DATUM)
    if reference:
        put(MEMBER+0xc0,0x234,2)
        for index in (0,17,31):put(REFS+0x280+index*4,DATUM)

    cells={0x5020a8:ACTIVATION,0x52d88c:FLOCK,0x4ecbd0:OBJECTS,0x4f0414:TAGS,
           0x4ecc20:SCENARIO,0x4eabc4:SCHEDULE,0x51daf4:REFS}
    return {BASE:bytes(data),**{at:struct.pack('<I',value) for at,value in cells.items()}}


def capture(cpu,image,code,shape,seed,preview=False):
    banks=declarations(shape,seed)
    for at,data in banks.items():cpu.write(at,data)
    gp=[0x82234110+seed*0x100+r*0x2745 if r!=4 else STACK for r in range(8)]
    cpu.prepare(ENTRY,STACK,dict(zip(REGS,gp,strict=True)))
    cpu.trace(6,cpu.debug_offset+7*8,0)
    regs=cpu.registers()
    stores,sites,calls=[],[],[]
    stop=(0x29cc09 if preview else DELETE) if shape=='live_attached' else STOP
    if preview:stop=DETACH
    while regs.rip!=stop:
        pc=regs.rip
        instruction=code.at(pc)
        assert cpu.read(pc,instruction.size)==image.read(pc,instruction.size)
        sites.append(pc)
        assert len(sites)<4000
        addresses=[(regs.rsp-4,4)] if instruction.mnemonic in ('call','push') else []
        for operand in instruction.operands:
            if operand.type!=3 or not operand.access&2:continue
            if instruction.mnemonic.startswith('rep stos') and not regs.rcx:continue
            field=operand.mem
            reg=lambda r:getattr(regs,REGISTERS[instruction.reg_name(r)]) if r else 0
            addresses.append(((reg(field.base)+reg(field.index)*field.scale+field.disp)&NONE,operand.size))
        old=[(at,size,cpu.read(at,size)) for at,size in addresses]
        cpu.trace(9);regs=cpu.wait_stop()
        stores.extend([pc,at,before.hex(),cpu.read(at,size).hex()] for at,size,before in old)
        if pc==0x29cc04:
            calls.append(dict(gp=[getattr(regs,r)&NONE for r in REGS],flags=regs.eflags&0x8d5))
        if pc==0xba62a:
            calls[-1].update(after_gp=[getattr(regs,r)&NONE for r in REGS],after_flags=regs.eflags&0x8d5)
    if preview:
        assert 0x29CC04 in sites and sites[-1]==0xBA5B0 and regs.rip==DETACH
        return dict(caller=0x29cc04,entry=DELETE,call=sites[-1],provider=regs.rip,original_instructions=len(sites))
    assert len(calls)==(1 if shape in ('live_attached','nongroup') else 2)
    if shape!='live_attached':
        assert sites.count(0xba62a)==len(calls)
        assert (0xc10e8 in sites)==(shape=='tracking')
        assert sites.count(0x10fdd4)==(3 if shape in ('scheduled_reference','reference') else 0)
        assert (0xbda2b in sites)==(shape=='scheduled_reference')
    return dict(name=f'{shape}_{seed}',shape=shape,gp=gp,target=stop,calls=calls,stores=stores,
                after_gp=[getattr(regs,r)&NONE for r in REGS],flags=regs.eflags&0x8d5,original_instructions=len(sites),
                banks=[(at,raw.hex(),cpu.read(at,len(raw)).hex()) for at,raw in banks.items()])


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    args=parser.parse_args()
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    image=Xbe(NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest()==NEW_PIN
    shapes=('nongroup','group','tracking','reference','scheduled_reference','retiring_attached','live_attached')
    with OriginalAudioCpu(image,scratch/'original.elf',0x27f,0x1f80) as cpu:
        code=_Code(image,'.text')
        rows=[capture(cpu,image,code,shape,seed) for shape in shapes for seed in range(4)]
        detach=capture(cpu,image,code,'live_attached',0,preview=True)
    fixture=scratch/'fixtures.json'
    fixture.write_text(json.dumps(rows,separators=(',',':')))
    source=scratch/'compare.cpp'
    source.write_text(PROBE)
    names=(NATIVE,FLOCK_CALLER,DELETION,'include/halo2/native_tu15_object_deletion.hpp',
           str(Path(__file__).resolve().relative_to(ROOT)))
    pins={name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in names}
    compilers={}
    for compiler in ('g++','clang++'):
        output=scratch/compiler
        subprocess.run([compiler,'-std=c++20','-O2','-fno-fast-math','-ffp-contract=off','-frounding-math',
                        '-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-Iinclude','-Isrc',
                        str(source),DELETION,'-o',str(output)],check=True,cwd=ROOT)
        compilers[compiler]=subprocess.check_output([output,fixture],text=True).strip()
        print(compilers[compiler],flush=True)
    assert all(hashlib.sha256((ROOT/name).read_bytes()).hexdigest()==pin for name,pin in pins.items())
    report=dict(passed=True,original_sha256=NEW_PIN,original_instructions_patched=False,
                shapes=Counter(row['shape'] for row in rows),complete_returns=sum(row['target']==STOP for row in rows),
                selected_ba570_calls=sum(len(row['calls']) for row in rows),
                completed_ba570_calls=sum('after_gp' in c for row in rows for c in row['calls']),
                original_detachment_provider=detach, ordered_stores=sum(len(row['stores']) for row in rows),
                original_instructions=sum(row['original_instructions'] for row in rows),compilers=compilers,
                source_sha256=pins,owned_scratch=str(scratch),retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
