#!/usr/bin/env python3
"""Compare registered map user retirement, including live device snapshots."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

import validate_native_campaign_map_callbacks_tu15 as callbacks
from original_audio_cpu import OriginalAudioCpu

flock, ROOT = callbacks.flock, callbacks.ROOT
NATIVE = 'src/campaign/native_campaign_map_user_retirement_tu15.hpp'
OWNER, SLOT, DEVICES = 0x1eed90, 0x44b1d0, 0x55d770
BASE, STACK, STOP, NONE = flock.BASE, flock.STACK, flock.STOP, flock.NONE
USERS, USER_POOL, ROWS, RECORDS, GAME = (BASE+at for at in (0x2400,0x2600,0x3000,0x4200,0x6400))


def declarations(table, seed, stack=STACK):
    raw,registered,devices=bytearray(0x8000),bytearray(len(table)),bytearray(4*0xc74)

    def put(address,value,width=4):
        raw[address-BASE:address-BASE+width]=value.to_bytes(width,'little')

    assert struct.unpack_from('<I',table,SLOT-callbacks.TABLE)[0]==OWNER
    struct.pack_into('<I',registered,SLOT-callbacks.TABLE,OWNER)
    if stack==STACK:put(stack,STOP)
    put(GAME+1,0x27,1);put(GAME+0x1120,0xf9,1)
    put(USER_POOL+0x44,ROWS)
    for slot in range(4):put(USERS+0xc+slot*4,NONE)
    selected=((),((1,1,NONE),(3,3,NONE)),((2,2,1),),((0,1,2),(3,3,0)),((0,2,0),))[seed]
    for slot,row,device in selected:
        record=ROWS+row*0x21c
        put(USERS+0xc+slot*4,0x716a0000|row)
        put(record,0x716a,2);put(record+0x24,device)
        put(RECORDS+slot*0x1b0+0x190,0x31abc000+slot)
    for device,identity in ((0,0x812794b3),(2,NONE)):
        start=device*0xc74
        devices[start]=0x10
        for word in range(0x78):
            struct.pack_into('<I',devices,start+0x18+word*4,0x8a345000+device*0x100+word)
        struct.pack_into('<I',devices,start+0x1f8,identity)
    if seed==4:put(RECORDS+0x190,0x812794b3)
    cells={callbacks.GAME_CELL:GAME,0x4f54f0:USERS,0x4f54f4:USER_POOL,0x52be64:RECORDS}
    banks={BASE:bytes(raw),callbacks.TABLE:bytes(registered),DEVICES:bytes(devices),
           **{at:struct.pack('<I',value) for at,value in cells.items()}}
    if stack!=STACK:banks[stack-0x1000]=bytes(0x1000)+struct.pack('<I',STOP)
    return banks


def capture(cpu, image, code, table, seed):
    banks=declarations(table,seed)
    for at,raw in banks.items():cpu.write(at,raw)
    gp=[0x93582123+seed*0x100+index*0x123 if index!=4 else STACK for index in range(8)]
    cpu.prepare(callbacks.ENTRY,STACK,dict(zip(flock.REGS,gp,strict=True)))
    cpu.trace(6,cpu.debug_offset+7*8,0)
    regs=cpu.registers()
    stores,sites=[],[]
    child=None
    boundary=None

    def frame():
        return dict(gp=[getattr(regs,name)&NONE for name in flock.REGS],flags=regs.eflags&callbacks.FLAGS)

    def current():
        return {at:cpu.read(at,len(value)) for at,value in banks.items()}

    def pairs(before):
        after=current()
        return [[at,old.hex(),after[at].hex()] for at,old in before.items()]

    entry=frame()
    while regs.rip!=STOP:
        pc=regs.rip
        instruction=code.at(pc)
        assert cpu.read(pc,instruction.size)==image.read(pc,instruction.size)
        sites.append(pc)
        assert len(sites)<1600,(seed,hex(pc))
        if pc in (0x1ef939,0x1ef9b6):
            addresses=[(regs.rdi,4)] if regs.rcx else []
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
        if pc==callbacks.CALL:
            assert regs.rip==OWNER
            child=dict(frame(),name=f'users:{seed}',owner=OWNER)
            child_banks,start=current(),len(stores)
        if regs.rip==callbacks.RESUME and child is not None and 'output' not in child:
            child.update(stores=stores[start:],banks=pairs(child_banks),output=frame())
        if pc==0x1efa05:
            assert seed==4 and regs.rip==0x192b1d
            boundary=dict(call=pc,target=regs.rip,frame=frame(),stack=cpu.read(regs.rsp,16).hex())
            break
    assert child is not None
    if seed==4:
        assert boundary and sum(row[0]==0x1ef939 for row in stores)==120
        assert sum(row[0]==0x1ef99f for row in stores)==1
        child.update(stores=[],banks=[[at,old.hex(),old.hex()] for at,old in child_banks.items()],
                     output={key:child[key] for key in ('gp','flags')},declined=True)
        return dict(entry,name=f'map-users:{seed}',stores=stores[:start],
                    banks=[[at,old.hex(),child_banks[at].hex()] for at,old in banks.items()],
                    output=child['output'],frames=[child],counts={},boundary=boundary)
    counts={'visited_users':sites.count(0x1ef8fd),'cleared_words':sum(row[0]==0x1ef9b6 for row in stores),
            'copied_words':sum(row[0]==0x1ef939 for row in stores),'compared_identities':sites.count(0x1ef953)}
    assert counts==dict(visited_users=(0,2,1,2)[seed],cleared_words=120 if seed==2 else 0,
                        copied_words=240 if seed==3 else 0,compared_identities=int(seed==3)),counts
    return dict(entry,name=f'map-users:{seed}',stores=stores,banks=pairs(banks),output=frame(),frames=[child],counts=counts,boundary=None)


def comparison_probe():
    source=callbacks.PROBE.replace('int main(int argc,char **argv)', 'struct RetainedUserStorage {};\nint main(int argc,char **argv)')
    source=source.replace('writes+=verify(row,[](auto &state)', 'writes+=verify(row,[&](auto &state)')
    start=source.index('            native_campaign_map_retirement_tu15::retire_map')
    end=source.index('        });\n        ++maps;',start)
    source=source[:start]+r'''
            const bool boundary=!row.at("boundary").is_null();
            try {
                native_campaign_map_retirement_tu15::retire_map(state,[&](auto &,std::uint32_t owner,std::uint32_t site) {
                    if(!boundary || owner!=0x1eed90u || site!=0x13a7f8u)throw std::runtime_error("wrong user-owner fallback");
                    throw RetainedUserStorage{};
                });
                if(boundary)throw std::runtime_error("user-owner fallback skipped");
            } catch(const RetainedUserStorage &) {}
'''+source[end:]
    source=source.replace('        ++maps;', '        maps+=row.at("boundary").is_null();')
    source=source.replace('            ++callbacks;', '            callbacks+=!child.value("declined",false);')
    return source.replace('!native_campaign_map_retirement_tu15::MapCallbacks(state).retire(child.at("owner"))',
                          'native_campaign_map_retirement_tu15::MapUserRetirement(state).run()==child.value("declined",false)')


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    args=parser.parse_args()
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    image=flock.Xbe(flock.NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest()==flock.NEW_PIN
    table=image.read(callbacks.TABLE,callbacks.LAST-callbacks.TABLE+4)
    with OriginalAudioCpu(image,scratch/'original.elf',0x27f,0x1f80) as cpu:
        code=flock._Code(image,'.text')
        rows=[capture(cpu,image,code,table,seed) for seed in range(5)]
    source=scratch/'compare.cpp'
    source.write_text(comparison_probe())
    fixture=scratch/'fixtures.json'
    fixture.write_text(json.dumps(rows,separators=(',',':')))
    units=(flock.DELETION,'src/physics/native_tu15_object_detachment.cpp',
           'src/campaign/scripting/native_campaign_script_builtins_tu15.cpp',
           'src/campaign/scripting/native_campaign_script_presentation_tu15.cpp')
    names=(NATIVE,callbacks.COORDINATOR,*units,str(Path(__file__).resolve().relative_to(ROOT)))
    pins={name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in names}
    coordinator=(ROOT/callbacks.COORDINATOR).read_text()
    old='else if(owner==0x1282c0u)'
    updated='else if(owner==0x1eed90u) {if(!MapUserRetirement(s).run())retire(s,owner,0x13a7f8u);}\n            '+old
    live='MapUserRetirement(s).run()' in coordinator
    assert coordinator.count(old)==1
    candidate=coordinator if live else '#include "campaign/native_campaign_map_user_retirement_tu15.hpp"\n'+coordinator.replace(old,updated)
    (scratch/'candidate_map.hpp').write_text(candidate)
    compilers={}
    for compiler in ('g++','clang++'):
        output=scratch/compiler
        subprocess.run([compiler,'-std=c++20','-O2','-fno-fast-math','-ffp-contract=off','-frounding-math',
                        '-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-Iinclude','-Isrc',
                        str(source),*units,'-o',str(output)],check=True,cwd=ROOT)
        compilers[compiler]=subprocess.check_output([output,fixture],text=True).strip()
        print(compilers[compiler],flush=True)
    assert all(hashlib.sha256((ROOT/name).read_bytes()).hexdigest()==pin for name,pin in pins.items())
    report=dict(passed=True,original_instructions_patched=False,original_sha256=flock.NEW_PIN,
                original_table_sha256=hashlib.sha256(table).hexdigest(),compilers=compilers,
                complete_returns=sum(not row['boundary'] for row in rows),counts=[row['counts'] for row in rows if not row['boundary']],
                native_declines=[row['boundary'] for row in rows if row['boundary']],
                ordered_stores=sum(len(row['stores']) for row in rows),source_sha256=pins,live_coordinator_binding=live,
                owned_scratch=str(scratch),retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
