#!/usr/bin/env python3
"""Compare all four map DSP packets on the original elevated-exclusion route."""

import argparse
import ctypes
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

import validate_native_campaign_map_callbacks_tu15 as callbacks
from original_audio_cpu import OriginalAudioCpu

flock, ROOT = callbacks.flock, callbacks.ROOT
NATIVE = 'src/campaign/native_campaign_map_dsp_effect_tu15.hpp'
BASE, STACK, STOP, NONE = flock.BASE, flock.STACK, flock.STOP, flock.NONE
ENTRY, DSP_ENTRY = 0x197230, 0x3856ed
DEVICE, CONTROL, STATE, BACKING, MEMORY, TABLE, COMMANDS, FS, ARENA, DRIVER = (
    BASE+at for at in (0x2100,0x2200,0x2400,0x2600,0x2800,0x3000,0x4000,0x7000,0x8000,0xa000))
OUTPUT, STAGING = 0x4009000, (ARENA+0x4009000+0x17d0618)&~0xfff
CALLS = {0x19724f:0x197254,0x197267:0x19726c,0x19727e:0x197283,0x197296:0x19729b}


def declarations(image, seed, base=BASE):
    raw=bytearray(0xe000)
    delta=base-BASE

    def put(at,value,width=4):
        raw[at-BASE:at-BASE+width]=value.to_bytes(width,'little')

    if not delta:put(STACK,STOP)
    put(FS+0x24,2 if seed&1 else 0x80,1)
    put(DRIVER+0x2ab0,DEVICE+8+delta)
    for at,value in ((DEVICE+0xc,CONTROL),(CONTROL+0x14,STATE),(STATE+8,BACKING),(STATE+0x20,TABLE),
                     (BACKING+0x10,MEMORY),(MEMORY,ARENA)):
        put(at,value+delta)
    put(ARENA+0x804,seed*0x10)
    put(TABLE,(8,6,4,8)[seed])
    put(COMMANDS+0x22,0x2519,2);put(COMMANDS+0x24,0x1f23,2)
    for index in range(4,8):
        put(TABLE+8+index*32+8,OUTPUT+(index-4)*0x100)
        put(COMMANDS+8+index*8,0x73304408+seed*0x100+index)
        put(COMMANDS+12+index*8,0x274e3480+seed*0x100+index)
    return {base:bytes(raw),0x51df90:struct.pack('<I',COMMANDS+delta),0x52d674:struct.pack('<I',DRIVER+delta),
            OUTPUT:bytes([0x71+seed])*0x1000,STAGING+delta:bytes([0x5d+seed])*0x1000,
            0x390bec:image.read(0x390bec,4)}


def install_original_tls(cpu,base=FS):
    descriptor=(ctypes.c_uint32*4)(12,base,0xfff,0x41)
    cpu.trace(26,12,ctypes.addressof(descriptor))
    installed=(ctypes.c_uint32*4)()
    cpu.trace(25,12,ctypes.addressof(installed))
    assert list(installed)==list(descriptor)
    return {'fs':(12<<3)|3,'fs_base':base}


def capture(cpu,image,text,dsound,seed):
    banks=declarations(image,seed)
    for at,raw in banks.items():
        if at==0x390bec:assert cpu.read(at,4)==raw==bytes(4)
        else:cpu.write(at,raw)
    gp=[0x93582123+seed*0x100+index*0x123 if index!=4 else STACK for index in range(8)]
    cpu.prepare(ENTRY,STACK,{**dict(zip(flock.REGS,gp,strict=True)),'fs':(12<<3)|3,'fs_base':FS})
    cpu.trace(6,cpu.debug_offset+7*8,0)
    regs=cpu.registers()
    stores,sites,frames=[],[],[]
    child=None

    def frame():
        return dict(gp=[getattr(regs,name)&NONE for name in flock.REGS],flags=regs.eflags&callbacks.FLAGS,fs=FS)

    def current():
        return {at:cpu.read(at,len(value)) for at,value in banks.items()}

    def pairs(before):
        after=current()
        return [[at,old.hex(),after[at].hex()] for at,old in before.items()]

    entry=frame()
    while regs.rip!=STOP:
        pc=regs.rip
        instruction=(dsound if pc>=0x383000 else text).at(pc)
        assert cpu.read(pc,instruction.size)==image.read(pc,instruction.size)
        sites.append(pc)
        assert len(sites)<1200,(seed,hex(pc))
        if instruction.mnemonic.startswith('rep movs'):
            width=1 if instruction.mnemonic[-1]=='b' else 4
            addresses=[(regs.rdi,width)] if regs.rcx else []
        else:
            addresses=[(regs.rsp-4,4)] if instruction.mnemonic in ('call','push') else []
            for operand in instruction.operands:
                if operand.type!=3 or not operand.access&2:continue
                field=operand.mem
                reg=lambda r:getattr(regs,flock.REGISTERS[instruction.reg_name(r)]) if r else 0
                addresses.append(((reg(field.base)+reg(field.index)*field.scale+field.disp)&NONE,operand.size))
        before=[(at,width,cpu.read(at,width)) for at,width in addresses]
        cpu.trace(9);regs=cpu.wait_stop()
        stores.extend([pc,at,old.hex(),cpu.read(at,width).hex()] for at,width,old in before)
        if pc in CALLS:
            assert regs.rip==DSP_ENTRY
            child=dict(frame(),name=f'packet:{seed}:{pc:x}',call=pc)
            child_banks,start=current(),len(stores)
        if child is not None and regs.rip==CALLS[child['call']]:
            child.update(stores=stores[start:],banks=pairs(child_banks),output=frame(),hr=regs.rax&NONE)
            frames.append(child)
            child=None
    assert len(frames)==4 and sites.count(0x383f7e)==4 and 0x383f92 not in sites
    accepted=(4,2,0,4)[seed]
    assert sum(row['hr']==0 for row in frames)==accepted
    assert all(row['hr'] in (0,0x88780032) for row in frames)
    staging_writes=sum(pc==0x38de73 for pc,*_ in stores)
    published_writes=sum(pc==0x3886a6 for pc,*_ in stores)
    assert staging_writes==published_writes==accepted*2
    return dict(entry,name=f'dsp-reset:{seed}',stores=stores,banks=pairs(banks),output=frame(),frames=frames)


PROBE=callbacks.PROBE[:callbacks.PROBE.index('int main(int argc,char **argv)')].replace(
    '#include "candidate_map.hpp"','#include "campaign/native_campaign_source_audio_reset_tu15.hpp"\n'
    '#include "campaign/native_campaign_map_dsp_effect_tu15.hpp"').replace(
    '    state.load(abi);','    abi.fs_base=row.at("fs");\n    state.load(abi);')+r'''
int main(int argc,char **argv) {
    if(argc!=2)return 2;
    std::ifstream file(argv[1]);const auto cases=Json::parse(file);
    unsigned resets=0,packets=0,writes=0;
    for(const auto &row:cases) {
        writes+=verify(row,[](auto &s) {
            const auto push=[&](auto pc,auto value) {s.push(pc,value);};
            const auto store=[&](auto pc,auto address,auto width,auto value) {
                physics_step_detail::w(s.memory,s.observe,pc,address,width,value);
            };
            const auto call=[&](auto site,auto owner,auto returns) {
                if(owner!=0x3856edu)throw std::runtime_error("wrong DSP packet owner");
                s.push(site,returns);
                if(!native_campaign_map_retirement_tu15::MapDspEffect(s).write())
                    throw std::runtime_error("DSP packet declined");
            };
            native_campaign_map_retirement_tu15::reset_source_dsp(s,push,store,call);
        });
        ++resets;
        for(const auto &child:row.at("frames")) {
            verify(child,[](auto &s) {
                if(!native_campaign_map_retirement_tu15::MapDspEffect(s).write())
                    throw std::runtime_error("standalone packet declined");
            });
            ++packets;
        }
    }
    std::cout<<resets<<" DSP reset returns, "<<packets<<" effect packet returns, "<<writes<<" ordered stores\n";
}
'''


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    args=parser.parse_args()
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    image=flock.Xbe(flock.NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest()==flock.NEW_PIN
    names=(NATIVE,'src/campaign/native_campaign_source_audio_reset_tu15.hpp',
           str(Path(__file__).resolve().relative_to(ROOT)))
    def pins():return {name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in names}
    locked=pins()
    with OriginalAudioCpu(image,scratch/'original.elf',0x27f,0x1f80,
                          extra_declared_regions=((OUTPUT,0x1000),(STAGING,0x1000))) as cpu:
        install_original_tls(cpu)
        text,dsound=flock._Code(image,'.text'),flock._Code(image,'DSOUND')
        rows=[capture(cpu,image,text,dsound,seed) for seed in range(4)]
    fixture=scratch/'fixtures.json'
    fixture.write_text(json.dumps(rows,separators=(',',':')))
    source=scratch/'compare.cpp'
    source.write_text(PROBE)
    compilers={}
    for compiler in ('g++','clang++'):
        output=scratch/compiler
        subprocess.run([compiler,'-std=c++20','-O2','-fno-fast-math','-ffp-contract=off','-frounding-math',
                        '-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-Iinclude','-Isrc',
                        str(source),'-o',str(output)],check=True,cwd=ROOT)
        compilers[compiler]=subprocess.check_output([output,fixture],text=True).strip()
        print(compilers[compiler],flush=True)
    assert pins()==locked
    report=dict(passed=True,original_instructions_patched=False,original_sha256=flock.NEW_PIN,
                original_tls_exclusion='elevated',compilers=compilers,source_sha256=locked,
                dsp_reset_returns=len(rows),effect_packet_returns=sum(len(row['frames']) for row in rows),
                accepted_packets=sum(sum(child['hr']==0 for child in row['frames']) for row in rows),
                ordered_stores=sum(len(row['stores']) for row in rows),
                owned_scratch=str(scratch),retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
