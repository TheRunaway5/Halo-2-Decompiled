#!/usr/bin/env python3
"""Compare both original audio map pool resets through the first DSP frame."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

import validate_native_campaign_map_callbacks_tu15 as callbacks

flock, ROOT = callbacks.flock, callbacks.ROOT
NATIVE = 'src/campaign/native_campaign_map_sound_pool_reset_tu15.hpp'
AUDIO = 'src/campaign/native_campaign_source_audio_retirement_tu15.hpp'
AUDIO_RESET = 'src/campaign/native_campaign_source_audio_reset_tu15.hpp'
BASE, NONE = flock.BASE, flock.NONE
PRIMARY, PRIMARY_ROWS, PRIMARY_BITS = (BASE+at for at in (0x31000,0x32000,0x38c00))
SECONDARY, SECONDARY_ROWS, SECONDARY_BITS = (BASE+at for at in (0x39000,0x39200,0x39c00))
SOURCE_ENTRY, DSP_CALL, DSP_ENTRY = 0x1282c0, 0x19724f, 0x3856ed
RESET, CALLS = 0x16e600, {0x1283f3:0x1283f8,0x128402:0x128407}


def declarations(original, banks, seed):
    banks=dict(banks)
    cells=(int(seed!=1),int(seed!=0))
    for active,cell,pool,rows,bits,capacity,stride,name in (
            (cells[0],0x50ebe8,PRIMARY,PRIMARY_ROWS,PRIMARY_BITS,128,0xd4,0x463384),
            (cells[1],0x52d668,SECONDARY,SECONDARY_ROWS,SECONDARY_BITS,64,0x1c,0x463368)):
        banks[cell]=struct.pack('<I',pool if active else 0)
        if not active:continue
        text=original.read(name,32).split(b'\0',1)[0]
        assert (text,capacity,stride) in ((b'looping sounds',128,0xd4),(b'sound playback controllers',64,0x1c))
        header=bytearray(0x4c)
        header[:len(text)]=text
        for offset,value in ((0x20,capacity),(0x24,stride),(0x34,17),(0x38,capacity),
                             (0x3c,3),(0x40,0x7154),(0x44,rows),(0x48,bits)):
            struct.pack_into('<I',header,offset,value)
        header[0x29]=1
        header[0x2a]=8 if seed==3 and capacity==64 else 0
        banks[pool]=bytes(header)
        data=bytearray([0x37+seed])*(capacity*stride)
        mask=0
        for index in range(capacity):
            occupied=index in (1,32,capacity-1)
            struct.pack_into('<H',data,index*stride,0x6123+index if occupied else 0)
            if occupied:mask|=1<<index
            if occupied and capacity==128:
                controller=1 if index in (1,32) else 32
                link=((0x6123+controller)<<16)|controller if cells[1] else NONE
                struct.pack_into('<I',data,index*stride+0x54,link)
            if capacity==64 and index in (1,32):
                data[index*stride+2]=0x82 if index==1 else 0x81
        banks[rows]=bytes(data)
        banks[bits]=mask.to_bytes(capacity//8,'little')
    return banks


def capture(map_retirement, cpu, image, code, table, vtables, one, seed):
    ordinary,gp=map_retirement.inputs(table,vtables,one,'original-audio-inactive-source',seed)
    banks=declarations(image,ordinary,seed)
    for at,raw in banks.items():cpu.write(at,raw)
    cpu.prepare(0x13a7e0,map_retirement.STACK,gp)
    cpu.trace(6,cpu.debug_offset+7*8,0)
    regs=cpu.registers()
    stores,sites,frames=[],[],[]
    current_pool=None

    def frame():
        return dict(gp=[getattr(regs,name)&NONE for name in flock.REGS],flags=regs.eflags&callbacks.FLAGS)

    def current():
        return {at:cpu.read(at,len(value)) for at,value in banks.items()}

    def pairs(before):
        after=current()
        return [[at,old.hex(),after[at].hex()] for at,old in before.items()]

    while regs.rip!=DSP_ENTRY:
        pc=regs.rip
        instruction=code.at(pc)
        assert cpu.read(pc,instruction.size)==image.read(pc,instruction.size)
        sites.append(pc)
        assert len(sites)<20000,(seed,hex(pc))
        if pc==SOURCE_ENTRY:
            audio=dict(frame(),name=f'audio-reset:{seed}')
            audio_banks,audio_start=current(),len(stores)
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
        if pc in CALLS:
            assert regs.rip==RESET and (regs.rsi==PRIMARY if pc==0x1283f3 else regs.rsi==SECONDARY)
            current_pool=dict(frame(),name=f'pool:{seed}:{pc:x}',call=pc,array=regs.rsi)
            pool_banks,pool_start=current(),len(stores)
        if current_pool is not None and regs.rip==CALLS[current_pool['call']]:
            current_pool.update(stores=stores[pool_start:],banks=pairs(pool_banks),output=frame())
            frames.append(current_pool)
            current_pool=None
    assert sites[-1]==DSP_CALL
    assert tuple(row['call'] for row in frames)==((0x1283f3,),(0x128402,),(0x1283f3,0x128402),(0x1283f3,0x128402))[seed]
    assert sum(pc==0x16e669 for pc,*_ in stores)==(128,64,192,192)[seed]
    assert sum(pc==0x16e648 for pc,*_ in stores)==(448 if seed==3 else 0)
    assert sum(pc==0x16e8f8 for pc,*_ in stores)==(3,0,5,5)[seed]
    assert sum(pc==0x221ac7 for pc,*_ in stores)==(3 if seed>=2 else 0)
    return dict(audio,stores=stores[audio_start:],banks=pairs(audio_banks),output=frame(),frames=frames,
                original_instructions=len(sites),dsp_stack=cpu.read(regs.rsp,28).hex())


PROBE=callbacks.PROBE[:callbacks.PROBE.index('int main(int argc,char **argv)')].replace(
    '#include "candidate_map.hpp"','#include "candidate_audio.hpp"')+r'''
struct DspBoundary {};

int main(int argc,char **argv) {
    if(argc!=2)return 2;
    std::ifstream file(argv[1]);const auto cases=Json::parse(file);
    unsigned audio=0,pools=0,writes=0;
    for(const auto &row:cases) {
        writes+=verify(row,[&](auto &state) {
            try {
                const auto route=[&](auto &child,auto owner,auto site) {
                    if(owner!=0x3856edu || site!=0x19724fu)throw std::runtime_error("wrong DSP owner");
                    const auto wanted=bytes(row.at("dsp_stack"));
                    auto actual=wanted;
                    child.memory.read(child.gp[4],actual);
                    if(actual!=wanted)throw std::runtime_error("DSP argument frame");
                    throw DspBoundary{};
                };
                const auto completed=native_campaign_map_retirement_tu15::retire_source_audio(state,route);
                if(!completed)throw std::runtime_error("source audio admission");
                throw std::runtime_error("DSP owner skipped");
            } catch(const DspBoundary &) {}
        });
        ++audio;
        for(const auto &child:row.at("frames")) {
            verify(child,[](auto &state) {native_campaign_map_retirement_tu15::reset_map_sound_pool(state);});
            ++pools;
        }
    }
    std::cout<<audio<<" audio paths to DSP, "<<pools<<" exact pool returns, "<<writes<<" ordered stores\n";
}
'''


def main():
    import validate_native_campaign_map_retirement_tu15 as map_retirement

    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    args=parser.parse_args()
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    image=flock.Xbe(flock.NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest()==flock.NEW_PIN
    table=image.read(callbacks.TABLE,callbacks.LAST-callbacks.TABLE+4)
    vtables=image.read(map_retirement.PRESENTATION_VTABLES,map_retirement.PRESENTATION_VTABLE_BYTES)
    one=image.read(0x46a0d0,4)
    clock=map_retirement.CLOCK_CELL
    using=(NATIVE,AUDIO,AUDIO_RESET,
           'src/physics/runtime/native_tu15_live_support_leaves.hpp','src/physics/runtime/native_tu15_live_support_systems.hpp',
           'src/physics/runtime/native_tu15_datum_delete_abi.hpp','include/halo2/native_tu15_datum_delete_kernel.hpp',
           'tools/validate_native_campaign_map_retirement_tu15.py',str(Path(__file__).resolve().relative_to(ROOT)))
    def pins():return {name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in using}
    locked=pins()
    with map_retirement.OriginalAudioCpu(image,scratch/'original.elf',0x27f,0x1f80,
                                        read_only_declared_regions=((clock&~0xfff,0x1000),),source_bank_bytes=0x40000) as cpu:
        code=flock._Code(image,'.text')
        rows=[capture(map_retirement,cpu,image,code,table,vtables,one,seed) for seed in range(4)]
    source=scratch/'compare.cpp'
    source.write_text(PROBE)
    fixture=scratch/'fixtures.json'
    fixture.write_text(json.dumps(rows,separators=(',',':')))
    original=(ROOT/AUDIO).read_text()
    reset=(ROOT/AUDIO_RESET).read_text()
    old='        retire(s,address,site);'
    updated='        if(address==0x16e600u)reset_map_sound_pool(s);\n        else retire(s,address,site);'
    live='reset_map_sound_pool(s);' in original and 'SourceLoopPoolRetirement(s).run();' in reset
    assert original.count(old)+original.count('reset_map_sound_pool(s);')==1
    if live:
        candidate=original
    else:
        original_include='#include "campaign/native_campaign_source_audio_reset_tu15.hpp"'
        candidate=original.replace(original_include,'#include "candidate_reset.hpp"').replace(old,updated)
        assert candidate!=original and original.count(original_include)==1
        reset=reset.replace('if(read(sound+0x78u,1) || read(0x50ebe8u))return false;', 'if(read(sound+0x78u,1))return false;')
        reset=reset.replace('    push(0x220bf0u,g[3]);\n    g[3]=flags.logic(0,4);\n    g[3]=s.pop();\n    s.pop();',
                            '    SourceLoopPoolRetirement(s).run();')
        assert 'SourceLoopPoolRetirement(s).run();' in reset
        (scratch/'candidate_reset.hpp').write_text('#include "campaign/native_campaign_map_sound_pool_reset_tu15.hpp"\n'+reset)
    (scratch/'candidate_audio.hpp').write_text(candidate)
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
                audio_paths=len(rows),pool_returns=sum(len(row['frames']) for row in rows),
                cleared_salts=sum(sum(pc==0x16e669 for pc,*_ in row['stores']) for row in rows),
                early_loop_and_controller_releases=sum(sum(pc==0x16e8f8 for pc,*_ in row['stores']) for row in rows),
                controller_reference_updates=sum(sum(pc==0x221ac7 for pc,*_ in row['stores']) for row in rows),
                debug_words=sum(sum(pc==0x16e648 for pc,*_ in row['stores']) for row in rows),
                ordered_stores=sum(len(row['stores']) for row in rows),next_original_owner=DSP_ENTRY,
                owned_scratch=str(scratch),retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
