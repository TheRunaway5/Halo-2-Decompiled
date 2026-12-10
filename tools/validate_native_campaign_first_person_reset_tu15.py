#!/usr/bin/env python3
"""Compare the detached-unit first-person slot reset with physical original i386."""

import argparse
from collections import Counter
import ctypes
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
BASE, STACK, VIEWS, EFFECT_POOL, BITMAP, EFFECT_ROWS = (0x1000000+n for n in (0, 0x1000, 0x3000, 0xb800, 0xb900, 0xc000))
TAGS, DEFINITION, EVENT_POOL, EVENT_ROWS, EVENT_BITMAP = (BASE+n for n in (0x10100, 0x10200, 0x10400, 0x10500, 0x10700))
ENTRY, RETURN, ACTIVE_EFFECT = 0x16AD45, 0x16B1B2, 0x17A5AD
REGS = ('rax', 'rcx', 'rdx', 'rbx', 'rsp', 'rbp', 'rsi', 'rdi')
ALIASES = {name[1:] if name != 'rsp' else 'sp': name for name in REGS}
NATIVE_HEADER = 'src/campaign/native_campaign_first_person_reset_tu15.hpp'

PROBE = r'''
#include "campaign/native_campaign_first_person_reset_tu15.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>

using namespace halo2;
using Json=nlohmann::json;
constexpr std::uint32_t active_effect_entry=0x17a5adu;
struct ObserveActiveEffect {};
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

int main(int argc,char**argv) {
    if(argc!=2)return 2;
    std::ifstream file(argv[1]);const auto cases=Json::parse(file);
    unsigned writes=0;
    for(const auto &row:cases) {
        const auto name=row.at("name").get<std::string>();
        const auto check=[&](bool ok,const std::string &why){if(!ok)throw std::runtime_error(name+": "+why);};
        Memory memory;
        for(const auto &bank:row.at("banks"))memory.banks.emplace(bank[0].get<std::uint32_t>(),bytes(bank[1]));
        const auto &expected=row.at("stores");unsigned next=0;
        const SourcePhysicsContactRecordObserver observer=[&](const auto&event) {
            check(next<expected.size(),"extra store");
            const auto &want=expected[next];
            check(event.instruction==want[0] && event.address==want[1] &&
                event.before==bytes(want[2]) && event.written==bytes(want[3]),
                "store "+std::to_string(next)+" at "+std::to_string(event.instruction));
            ++next;
        };
        SourcePhysicsContactRuntimeServices services{};
        if(row.at("target")==active_effect_entry)services.instruction=[](std::uint32_t pc) {
            if(pc==active_effect_entry)throw ObserveActiveEffect{};
        };
        physics_world_runtime_detail::WorldState state(memory,observer,services,SourcePhysicsContactImage::TitleUpdate15);
        SourcePhysicsContactRuntimeAbi abi{};
        abi.gp=row.at("gp");abi.xmm=row.at("xmm");abi.eflags=0x202;
        abi.floating_point=SourcePhysicsFactoryFloatingPoint{row.at("cw"),row.at("mxcsr")};
        state.load(abi);
        auto target=0x16b1b2u;
        try {check(native_campaign_first_person_reset_tu15::reset_detached_slot(state),"rejected detached unit");}
        catch(const ObserveActiveEffect &){target=active_effect_entry;}
        const auto actual=state.save();
        check(target==row.at("target"),"return or effect continuation");
        check(next==expected.size(),"missing stores");writes+=next;
        check(Json(actual.gp)==row.at("after_gp"),"general registers "+Json(actual.gp).dump());
        check((actual.eflags&0x8d5u)==row.at("flags"),"integer flags");
        check(Json(actual.xmm)==row.at("after_xmm"),"SIMD registers");
        check(actual.floating_point->x87_control_word==row.at("cw") &&
            actual.floating_point->mxcsr==row.at("mxcsr") && actual.x87_status==row.at("status"),"FP state");
        for(const auto &bank:row.at("banks"))check(memory.banks.at(bank[0])==bytes(bank[2]),"retained bank bytes");
    }
    std::cout<<cases.size()<<" exact original reset or effect-boundary cases, "<<writes<<" ordered stores\n";
}
'''


def fp_packet(cpu):
    state = ctypes.create_string_buffer(512)
    cpu.trace(14, 0, ctypes.addressof(state))
    return state


def xmm(state):
    return [struct.unpack_from('<4I', state, 160+i*16) for i in range(8)]


def effect_rows(shape, weapon, user, visible):
    rows = bytearray(35*0x190)
    for row in range(35):
        struct.pack_into('<H', rows, row*0x190, 0xc040+row)
    occupied = shape not in ('cleared','empty','sparse_hole','sparse_tail')
    prefix = shape in ('sparse_live','sparse_unrelated')
    grow = shape in ('matched_no_events','negative_event_count','empty_event_heads',
                     'flagged_event_chain','matched_multiple','unrelated_complete')
    for row in (1,34):
        at = row*0x190
        struct.pack_into('<I', rows, at+4, 0xdb120002)
        object_id = weapon^1 if shape in ('sparse_unrelated','unrelated_complete') and row==34 else weapon
        struct.pack_into('<I', rows, at+0x48, object_id)
        struct.pack_into('<I', rows, at+0x58, user if row==34 or shape=='matched_multiple' else (user+1)&3)
        struct.pack_into('<II', rows, at+0x7c, 0xffffffff, 0xffffffff)
    if shape=='flagged_event_chain':
        struct.pack_into('<I', rows, 34*0x190+0x7c, 0xd1910001)
    first_bits = 2 if grow else 0
    final_bits = 4 if occupied else 0x8000 if shape=='sparse_tail' else 0
    event_count = -1 if shape=='negative_event_count' else 2 if shape in (
        'empty_event_heads','flagged_event_chain','matched_multiple') else 0
    tags, definition = bytearray(0x40), bytearray(0x30)
    struct.pack_into('<I', tags, 0x28, DEFINITION)
    struct.pack_into('<i', definition, 0xc, event_count)
    event_pool, event_rows = bytearray(0x50), bytearray(5*0x3c)
    struct.pack_into('<I', event_pool, 0x24, 0x3c)
    event_pool[0x2a] = 8 if visible and shape=='flagged_event_chain' else 0
    struct.pack_into('<III', event_pool, 0x34, 5, 5, 4)
    struct.pack_into('<II', event_pool, 0x44, EVENT_ROWS, EVENT_BITMAP)
    for row, flags, following in ((1,0xffff,0xd1920002),(2,0x8002,0xd1930003),
                                  (3,0x0004,0xd1940004),(4,0x8000,0xffffffff)):
        struct.pack_into('<HHI', event_rows, row*0x3c, 0xd190+row, flags, following)
    banks = {EFFECT_ROWS: rows, BITMAP:struct.pack('<II',first_bits,final_bits), TAGS:tags, DEFINITION:definition,
             EVENT_POOL:event_pool, EVENT_ROWS:event_rows, EVENT_BITMAP:struct.pack('<I',0x1e),
             0x4F0414:struct.pack('<I',TAGS), 0x4F7208:struct.pack('<I',EVENT_POOL)}
    return banks, occupied, prefix


def physical_case(cpu, image, code, user, slot, visible, shape, index):
    body = bytearray([0x45+index%49]) * (4*0x20cc)
    view, weapon_slot = user*0x20cc, user*0x20cc+0xC+slot*0x1010
    struct.pack_into('<II', body, view, 0x80000307, 0xffffffff)
    weapon = 0xffffffff if shape=='cleared' else 0xa4c40020+index
    struct.pack_into('<II', body, weapon_slot, 0x40032ac6|visible, weapon)
    stack = bytearray([0x90+index%96]) * 0x500
    struct.pack_into('<III', stack, 0x400, RETURN, user, slot)
    pool = bytearray(0x50)
    struct.pack_into('<I', pool, 0x24, 0x190)
    struct.pack_into('<I', pool, 0x38, 0 if shape in ('cleared','empty') else 35)
    struct.pack_into('<II', pool, 0x44, EFFECT_ROWS, BITMAP)
    u32 = lambda v: struct.pack('<I', v)
    related_banks, occupied, prefix = effect_rows(shape,weapon,user,visible)
    banks = {VIEWS: bytes(body), STACK-0x400: bytes(stack), EFFECT_POOL: bytes(pool), 0x4F6498: u32(VIEWS),
             0x4ECC1C: u32(BASE+0x2300), 0x4F720C: u32(EFFECT_POOL), 0x46A0D0: image.read(0x46A0D0,4),
             **{at:bytes(data) for at,data in related_banks.items()}}
    for address,data in banks.items():
        cpu.write(address,data)
    gp = [0x82234550 + index*0x101 + r*0x2434 if r!=4 else STACK for r in range(8)]
    cpu.prepare(ENTRY, STACK, dict(zip(REGS,gp,strict=True)))
    cpu.trace(6, cpu.debug_offset+7*8, 0)
    initial = fp_packet(cpu)
    for lane in range(32):
        struct.pack_into('<I', initial, 160+lane*4, 0x3f300000+index*32+lane)
    cw, mxcsr = 0x27f|((index&3)<<10), 0x1f80|((index&3)<<13)|(0x20 if index&8 else 0)
    struct.pack_into('<H', initial, 0, cw)
    struct.pack_into('<I', initial, 24, mxcsr)
    cpu.trace(15, 0, ctypes.addressof(initial))
    regs, stores, sites = cpu.registers(), [], []
    while regs.rip not in (RETURN, ACTIVE_EFFECT if prefix else RETURN):
        pc = regs.rip
        instruction = code.at(pc)
        assert cpu.read(pc,instruction.size)==image.read(pc,instruction.size)
        sites.append(pc)
        assert len(sites)<2000
        addresses = [(regs.rsp-4,4)] if instruction.mnemonic in ('push','call') else []
        for op in instruction.operands:
            if op.type!=3 or not op.access&2:
                continue
            mem = op.mem
            if instruction.mnemonic.startswith('rep stos') and not regs.rcx:
                continue
            reg = lambda r: getattr(regs,ALIASES[instruction.reg_name(r)[1:]]) if r else 0
            addresses.append(((reg(mem.base)+reg(mem.index)*mem.scale+mem.disp)&0xffffffff,op.size))
        old = [(at,count,cpu.read(at,count)) for at,count in addresses]
        cpu.trace(9)
        regs = cpu.wait_stop()
        stores.extend([pc,at,before.hex(),cpu.read(at,count).hex()] for at,count,before in old)
    assert (regs.rip==ACTIVE_EFFECT)==prefix
    assert (0x16B1EF in sites)==visible and (0x16B223 in sites)==(weapon!=0xffffffff)
    assert (0x16B22B in sites)==(weapon!=0xffffffff and not prefix)
    assert (0x16B310 in sites)==(regs.rip==RETURN)
    assert sites.count(0x17A6D6)==(2 if shape=='matched_multiple' else int(shape in (
        'matched_no_events','negative_event_count','empty_event_heads','flagged_event_chain')))
    assert sites.count(0x17A6A0)==(2 if shape=='flagged_event_chain' else 0)
    final = fp_packet(cpu)
    return dict(name=f'{shape}_{user}_{slot}_{visible}', shape=shape, occupied=occupied,
                target=regs.rip, gp=gp, xmm=xmm(initial),
                after_gp=[getattr(regs,name)&0xffffffff for name in REGS], after_xmm=xmm(final),
                flags=regs.eflags&0x8d5, cw=cw, mxcsr=mxcsr, status=struct.unpack_from('<H',final,2)[0],
                stores=stores, instructions=len(sites), banks=[(a,b.hex(),cpu.read(a,len(b)).hex()) for a,b in banks.items()])


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    args=parser.parse_args()
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    image=Xbe(NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest()==NEW_PIN
    profile=[(user,slot,visible,shape) for user in range(4) for slot in range(2) for visible in (0,1)
             for shape in ('cleared','empty','sparse_hole','sparse_tail','sparse_live','sparse_unrelated',
                           'unrelated_complete','matched_no_events','negative_event_count','empty_event_heads',
                           'flagged_event_chain','matched_multiple')]
    with OriginalAudioCpu(image,scratch/'original.elf',0x27f,0x1f80,source_bank_bytes=0x11000) as cpu:
        code=_Code(image,'.text')
        rows=[physical_case(cpu,image,code,*settings,i) for i,settings in enumerate(profile)]
    fixture=scratch/'fixtures.json'
    fixture.write_text(json.dumps(rows,separators=(',',':')))
    source=scratch/'compare.cpp'
    source.write_text(PROBE)
    names=(NATIVE_HEADER,'src/gameplay/weapons/native_tu15_effect_slot_scan.hpp',
           'src/physics/runtime/native_tu15_datum_delete_abi.hpp','include/halo2/native_tu15_datum_delete_kernel.hpp',
           str(Path(__file__).resolve().relative_to(ROOT)))
    pins={name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in names}
    compilers={}
    for compiler in ('g++','clang++'):
        output=scratch/compiler
        subprocess.run([compiler,'-std=c++20','-O2','-fno-fast-math','-ffp-contract=off','-frounding-math',
                        '-Iinclude','-Isrc',str(source),'-o',str(output)],check=True,cwd=ROOT)
        compilers[compiler]=subprocess.check_output([output,fixture],text=True).strip()
        print(compilers[compiler],flush=True)
    assert all(hashlib.sha256((ROOT/name).read_bytes()).hexdigest()==pin for name,pin in pins.items())
    report=dict(passed=True,original_sha256=NEW_PIN,original_instructions_patched=False,
                shapes=Counter(row['shape'] for row in rows),complete_returns=sum(row['target']==RETURN for row in rows),
                original_effect_boundaries=sum(row['target']==ACTIVE_EFFECT for row in rows),
                occupied_complete_returns=sum(row['occupied'] and row['target']==RETURN for row in rows),
                occupied_production_returns=sum(row['occupied'] and row['target']==RETURN for row in rows),
                event_datum_deletions=sum(sum(entry[0]==0x17A6A0 for entry in row['stores']) for row in rows),
                ordered_stores=sum(len(row['stores']) for row in rows),original_instructions=sum(row['instructions'] for row in rows),
                compilers=compilers,source_sha256=pins,owned_scratch=str(scratch),retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
