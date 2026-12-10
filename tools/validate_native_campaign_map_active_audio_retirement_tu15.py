#!/usr/bin/env python3
"""Compare active-manager event shutdown through its real 128FD0 caller."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

import validate_native_campaign_map_callbacks_tu15 as callbacks
import validate_native_campaign_map_sound_pool_reset_tu15 as pools

flock, ROOT = callbacks.flock, callbacks.ROOT
NATIVE = 'src/campaign/native_campaign_map_active_audio_retirement_tu15.hpp'
CLOCK_NATIVE = 'src/campaign/native_campaign_map_clock_retirement_tu15.hpp'
SOURCE_NATIVE = 'src/campaign/native_campaign_map_live_source_retirement_tu15.hpp'
BASE, NONE = flock.BASE, flock.NONE
EVENTS, ROWS, BITMAP, SOURCES = (BASE+at for at in (0x3a000,0x3a100,0x3a300,0x3a400))
SOURCE_ROWS, SOURCE_BITS = BASE+0x3a600, BASE+0x3a900
LIVE_ROWS, LIVE_BITS = BASE+0x3c000, BASE+0x3f800


def declarations(image, banks, seed, busy_clock=False, occupied_sources=False):
    original=bytearray(banks[BASE])
    sound=struct.unpack('<I',banks[0x4f2c50])[0]-BASE
    original[sound+0x78:sound+0x7c]=bytes((1,int(busy_clock),1,0x80 if seed&1 and not busy_clock else 0))
    device=struct.unpack('<I',banks[0x52d674])[0]-BASE
    struct.pack_into('<H',original,device+4,0 if seed<3 else 0xfffe)
    banks={**banks,BASE:bytes(original),0x52d670:struct.pack('<I',EVENTS),
           0x4f2c4c:struct.pack('<I',SOURCES)}
    if seed>=2:
        banks=pools.declarations(image,banks,1)
    else:
        banks[0x52d668]=bytes(4)
    banks[0x50ebe8]=bytes(4)
    occupied=() if seed==0 else (1,7,15)
    header=bytearray(0x4c)
    name=image.read(0x463394,24).split(b'\0',1)[0]
    assert name==b'sounds effects'
    header[:len(name)]=name
    for offset,value in ((0x20,16),(0x24,0x14),(0x34,16),(0x38,16 if occupied else 0),
                         (0x3c,len(occupied)),(0x44,ROWS),(0x48,BITMAP)):
        struct.pack_into('<I',header,offset,value)
    header[0x29]=1
    header[0x2a]=8 if seed==3 else 0
    banks[EVENTS]=bytes(header)
    banks[SOURCES]=bytes(0x4c)
    if occupied_sources:
        ready=((),(1,),(1,33,65),(2,15,65),(1,))[seed]
        source=bytearray(0x4c)
        name=image.read(0x45f1f8,24).split(b'\0',1)[0]
        assert name==b'sound sources'
        source[:len(name)]=name
        words=((0x20,0x180),(0x24,0xbc),(0x34,0x180),(0x38,max(ready)+1 if ready else 0),
               (0x3c,len(ready)),(0x44,LIVE_ROWS),(0x48,LIVE_BITS))
        for offset,value in words:struct.pack_into('<I',source,offset,value)
        source[0x29]=1
        source[0x2a]=8 if seed==3 else 0
        banks[SOURCES]=bytes(source)
        source_rows=bytearray((max(ready)+1)*0xbc if ready else 0xbc)
        for index in ready:
            at=index*0xbc
            struct.pack_into('<H',source_rows,at,0x7208+index)
            source_rows[at+4]=0x80 if seed in (2,3) else 0
            struct.pack_into('<IH',source_rows,at+0xa8,NONE,3 if seed==4 else 0xffff)
        banks[LIVE_ROWS]=bytes(source_rows)
        banks[LIVE_BITS]=sum(1<<index for index in ready).to_bytes(48,'little')
    elif seed==4:
        source=bytearray(0x4c)
        struct.pack_into('<I',source,0x24,0xbc)
        struct.pack_into('<III',source,0x34,2,2,1)
        struct.pack_into('<II',source,0x44,SOURCE_ROWS,SOURCE_BITS)
        banks[SOURCES]=bytes(source)
        source_rows=bytearray(2*0xbc)
        struct.pack_into('<H',source_rows,0xbc,0x7208)
        banks[SOURCE_ROWS]=bytes(source_rows)
        banks[SOURCE_BITS]=struct.pack('<I',2)
    rows=bytearray(16*0x14)
    for slot in occupied:
        struct.pack_into('<H',rows,slot*0x14,0x6234+slot)
        controller=1 if slot in (1,7) else 32
        link=((0x6123+controller)<<16)|controller if seed>=2 else NONE
        struct.pack_into('<I',rows,slot*0x14+8,link)
    banks[ROWS]=bytes(rows)
    banks[BITMAP]=struct.pack('<I',sum(1<<slot for slot in occupied))
    return banks


def capture(map_retirement,cpu,image,code,table,vtables,one,seed,busy_clock=False,occupied_sources=False):
    raw,gp=map_retirement.inputs(table,vtables,one,'original-audio-inactive-source',seed%4)
    banks=declarations(image,raw,seed,busy_clock,occupied_sources)
    for at,data in banks.items():cpu.write(at,data)
    cpu.prepare(0x13a7e0,map_retirement.STACK,gp)
    cpu.trace(6,cpu.debug_offset+7*8,0)
    regs=cpu.registers()
    stores,sites=[],[]

    def frame():
        return dict(gp=[getattr(regs,name)&NONE for name in flock.REGS],flags=regs.eflags&callbacks.FLAGS)

    def current():
        return {at:cpu.read(at,len(value)) for at,value in banks.items()}

    target=(0x12d320 if busy_clock else 0x12d0e0 if occupied_sources else 0x129e30) if seed==4 else pools.DSP_ENTRY
    while regs.rip!=target:
        pc=regs.rip
        instruction=code.at(pc)
        assert cpu.read(pc,instruction.size)==image.read(pc,instruction.size)
        sites.append(pc)
        assert len(sites)<15000,(seed,hex(pc))
        if pc==pools.SOURCE_ENTRY:
            audio=dict(frame(),name=f'active-audio:{seed}')
            audio_banks,start=current(),len(stores)
        if seed==4 and pc==0x128fd0:
            gate=current(),frame(),len(stores),cpu.read(regs.rsp,8).hex()
        if instruction.mnemonic.startswith(('rep stos','rep movs')):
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
    if seed==4:
        if busy_clock:
            assert sites[-1]==0x12834a and sites.count(0x128309)==1
            return dict(audio,stores=[],banks=[[at,old.hex(),old.hex()] for at,old in audio_banks.items()],
                        output={key:audio[key] for key in ('gp','flags')},frames=[],dsp_stack='',route_owner=0,route_site=0,
                        clock_decline=True,original_boundary=dict(call=sites[-1],target=target,frame=frame(),
                                                                  stack=cpu.read(regs.rsp,8).hex()))
        assert sites[-1]==(0x129e5b if occupied_sources else 0x1290a9) and sites.count(0x223f9c)==3
        after,output,end,stack=gate
        return dict(audio,stores=stores[start:end],banks=[[at,old.hex(),after[at].hex()] for at,old in audio_banks.items()],
                    output=output,frames=[],dsp_stack=stack,route_owner=0x128fd0,route_site=0x1283db,
                    original_boundary=dict(call=sites[-1],target=target,frame=frame(),stack=cpu.read(regs.rsp,8).hex()))
    assert sites[-1]==pools.DSP_CALL and sites.count(0x129013)==sites.count(0x12911e)==sites.count(0x1283e0)==1
    assert sites.count(0x128309)==int(busy_clock) and 0x1283d1 not in sites
    assert sites.count(0x223f9c)==(0,3,3,3)[seed] and sites.count(0x223f8c)==(0,0,2,2)[seed]
    assert sum(pc==0x223f7f for pc,*_ in stores)==(3 if seed>=2 else 0)
    assert sum(pc==0x16e8d1 for pc,*_ in stores)==((156 if occupied_sources else 15) if seed==3 else 0)
    assert sites.count(0x1290a9)==((0,1,3,3)[seed] if occupied_sources else 0)
    after=current()
    return dict(audio,stores=stores[start:],banks=[[at,old.hex(),after[at].hex()] for at,old in audio_banks.items()],
                output=frame(),frames=[],dsp_stack=cpu.read(regs.rsp,28).hex(),
                route_owner=pools.DSP_ENTRY,route_site=pools.DSP_CALL,original_boundary=None)


def main():
    import validate_native_campaign_map_retirement_tu15 as map_retirement

    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    parser.add_argument('--empty-clock',action='store_true')
    parser.add_argument('--occupied-sources',action='store_true')
    args=parser.parse_args()
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    image=flock.Xbe(flock.NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest()==flock.NEW_PIN
    table=image.read(callbacks.TABLE,callbacks.LAST-callbacks.TABLE+4)
    vtables=image.read(map_retirement.PRESENTATION_VTABLES,map_retirement.PRESENTATION_VTABLE_BYTES)
    one=image.read(0x46a0d0,4)
    clock=map_retirement.CLOCK_CELL
    names=(NATIVE,pools.AUDIO,pools.AUDIO_RESET,'src/campaign/native_campaign_map_sound_pool_reset_tu15.hpp',
           'src/gameplay/weapons/native_tu15_effect_slot_scan.hpp',
           'src/physics/runtime/native_tu15_datum_delete_abi.hpp','include/halo2/native_tu15_datum_delete_kernel.hpp',
           'tools/validate_native_campaign_map_retirement_tu15.py',
           str(Path(__file__).resolve().relative_to(ROOT)))
    if args.empty_clock:names+=(CLOCK_NATIVE,)
    if args.occupied_sources:names+=(SOURCE_NATIVE,)
    def pins():return {name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in names}
    locked=pins()
    with map_retirement.OriginalAudioCpu(image,scratch/'original.elf',0x27f,0x1f80,
                                        read_only_declared_regions=((clock&~0xfff,0x1000),),source_bank_bytes=0x40000) as cpu:
        code=flock._Code(image,'.text')
        assert not (args.empty_clock and args.occupied_sources)
        rows=[capture(map_retirement,cpu,image,code,table,vtables,one,seed,args.empty_clock,args.occupied_sources)
              for seed in range(5)]
    fixture=scratch/'fixtures.json'
    fixture.write_text(json.dumps(rows,separators=(',',':')))
    source=scratch/'compare.cpp'
    source.write_text(pools.PROBE.replace('owner!=0x3856edu || site!=0x19724fu',
        'owner!=row.at("route_owner") || site!=row.at("route_site")').replace('        ++audio;',
        '        audio+=row.at("original_boundary").is_null();').replace('                if(!completed)throw',
        '                if(!completed && row.value("clock_decline",false))return;\n                if(!completed)throw'))
    parent=(ROOT/pools.AUDIO).read_text()
    reset=(ROOT/pools.AUDIO_RESET).read_text()
    live='MapActiveAudioRetirement(s).run();' in reset
    if not live:
        parent=parent.replace('#include "campaign/native_campaign_source_audio_reset_tu15.hpp"','#include "candidate_reset.hpp"')
        old='    if(read(sound+0x78u,1) || (loops && !matches_map_sound_pool(s.memory,loops,true)))return false;'
        new='    const auto active=read(sound+0x78u,1);\n    if((active && !MapActiveAudioRetirement(s).admitted()) ||\n       (loops && !matches_map_sound_pool(s.memory,loops,true)))return false;'
        assert old in reset
        reset=reset.replace(old,new).replace('    g[1]&=0xffffff00u;\n    flags.logic(0,1);',
            '    g[1]=(g[1]&0xffffff00u)|active;\n    if(flags.logic(active,1))MapActiveAudioRetirement(s).run();')
        (scratch/'candidate_reset.hpp').write_text('#include "campaign/native_campaign_map_active_audio_retirement_tu15.hpp"\n'+reset)
    if args.empty_clock:
        live=live and 'drain_empty_sound_clock(s,push,write);' in parent
        if not live:
            old='    if(!paused && read(sound+0x78u,1) && read(sound+0x79u,1) && read(sound+0x7au,1))\n        return false;'
            new='    const bool drain_clock=!paused && read(sound+0x78u,1) && read(sound+0x79u,1) && read(sound+0x7au,1);\n    if(drain_clock && !has_empty_clock_source(s.memory))return false;'
            assert old in parent
            parent='#include "campaign/native_campaign_map_clock_retirement_tu15.hpp"\n'+parent.replace(old,new)
            parent=parent.replace('    push(0x1283d9u,0u);','    if(drain_clock)drain_empty_sound_clock(s,push,write);\n    push(0x1283d9u,0u);')
    if args.occupied_sources:
        assert live and 'MapLiveSourceRetirement(s).run();' in (ROOT/NATIVE).read_text()
    (scratch/'candidate_audio.hpp').write_text(parent)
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
                compilers=compilers,source_sha256=locked,live_audio_binding=live,
                audio_paths=sum(not row['original_boundary'] for row in rows),
                original_declines=[row['original_boundary'] for row in rows if row['original_boundary']],
                event_releases=sum(sum(pc==0x223f9c for pc,*_ in row['stores']) for row in rows),
                controller_releases=sum(sum(pc==0x223f8c for pc,*_ in row['stores']) for row in rows),
                controller_reference_updates=sum(sum(pc==0x223f7f for pc,*_ in row['stores']) for row in rows),
                native_clock_reads=sum(sum(pc==0x128309 for pc,*_ in row['stores']) for row in rows),
                native_source_releases=sum(sum(pc==0x1290a9 for pc,*_ in row['stores']) for row in rows),
                ordered_stores=sum(len(row['stores']) for row in rows),next_original_owner=pools.DSP_ENTRY,
                owned_scratch=str(scratch),retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
