#!/usr/bin/env python3
"""Compare the original 69350 local session retirement at its map-table slot."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

import validate_native_campaign_map_callbacks_tu15 as callbacks
import validate_native_campaign_map_rule_retirement_tu15 as rules
from validate_native_campaign_map_user_retirement_tu15 import comparison_probe
from original_audio_cpu import OriginalAudioCpu

flock, ROOT = callbacks.flock, callbacks.ROOT
NATIVE = 'src/campaign/native_campaign_map_session_retirement_tu15.hpp'
OWNER, SLOT = 0x69350, 0x44b218
BASE, STACK, STOP, NONE = flock.BASE, flock.STACK, flock.STOP, flock.NONE
SESSION, PUBLISHED, PUBLISHED_RECORD, RULE_DESCRIPTOR, GAME = (
    BASE+at for at in (0x4000,0x6200,0x6500,0x6600,0x8000))


def declarations(table, rule_banks, seed, stack=STACK):
    raw,registered=bytearray(0xa000),bytearray(len(table))

    def put(address,value,width=4):
        raw[address-BASE:address-BASE+width]=value.to_bytes(width,'little')

    assert struct.unpack_from('<I',table,SLOT-callbacks.TABLE)[0]==OWNER
    struct.pack_into('<I',registered,SLOT-callbacks.TABLE,OWNER)
    if stack==STACK:put(stack,STOP)
    put(GAME+1,0x84,1);put(GAME+0x1120,0xa9,1)
    cells={callbacks.GAME_CELL:GAME}
    flags={0x4f9c6c:bytes([0x80 if seed==0 else 0])}
    if seed:
        cells.update({0x4dc04c:SESSION,0x4dc050:PUBLISHED,0x4f63b8:RULE_DESCRIPTOR})
        put(RULE_DESCRIPTOR+0xc14,4 if seed>=2 else 0)
        flags.update({0x51dfa0:bytes([0x32 if seed==3 else 0]),0x51dfb1:b'\x01'})
        put(PUBLISHED+4,0x76f42);put(PUBLISHED+8,PUBLISHED_RECORD if seed>=2 else 0)
        put(PUBLISHED+0xc,0x41a32c5);put(PUBLISHED_RECORD+0x80,0xe203201f)
        put(SESSION,0xd3);put(SESSION+4,0x43210088);put(SESSION+8,1 if seed==4 else seed)
        put(SESSION+0x18,7 if seed==3 else 2 if seed==4 else seed)
        if seed==4:
            put(SESSION+0x44+3*4,BASE+0x7800)
            put(BASE+0x7802,1,1)
        for side,starting,stride,offsets in ((0,0x88,0x220,(-8,0x80,0x108,0x190)),
                                             (1,0x908,0x240,(-8,0x88,0x118,0x1a8))):
            for index in range(4):
                for slot,offset in enumerate(offsets):
                    record=SESSION+starting+index*stride+offset
                    occupied=seed>=2 and (index==slot if side==0 else index+slot==3)
                    put(record,0x15bc0000+index*0x100+slot if occupied else NONE)
                    put(record+4,0x1ac3);put(record+8,0x6acc)
                    if side==0:put(record+0x20,0x22764756)
    banks={BASE:bytes(raw),callbacks.TABLE:bytes(registered),**flags,
           **{at:struct.pack('<I',value) for at,value in cells.items()}}
    if seed:banks.update(rule_banks)
    if stack!=STACK:banks[stack-0x1000]=bytes(0x1000)+struct.pack('<I',STOP)
    return banks


def capture(cpu, image, code, table, rule_banks, seed):
    banks=declarations(table,rule_banks,seed)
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
            child=dict(frame(),name=f'session:{seed}',owner=OWNER)
            child_banks,start=current(),len(stores)
        if regs.rip==callbacks.RESUME and child is not None and 'output' not in child:
            child.update(stores=stores[start:],banks=pairs(child_banks),output=frame())
        if regs.rip==0x6a7ef:
            assert seed==4 and pc==0x6a7e9 and regs.rax&0xff==1
            boundary=dict(call=0x6a7e2,selected=regs.rip,frame=frame(),stack=cpu.read(regs.rsp,20).hex())
            break
    assert child is not None
    if seed==4:
        assert boundary and sites.count(0x6a8af)==4 and sites.count(0x6a8d1)==1
        child.update(stores=[],banks=[[at,old.hex(),old.hex()] for at,old in child_banks.items()],
                     output={key:child[key] for key in ('gp','flags')},declined=True)
        return dict(entry,name=f'map-session:{seed}',stores=stores[:start],
                    banks=[[at,old.hex(),child_banks[at].hex()] for at,old in banks.items()],
                    output=child['output'],frames=[child],counts={},boundary=boundary)
    counts={'channel_cursor_steps':sites.count(0x6a8af),
            'record_writes':sum(0x6bca5<=pc<=0x6bd0a or 0x6bd95<=pc<=0x6bde5 for pc,*_ in stores),
            'publication_clear':sites.count(0x6936a),'rule_flag_clear':sites.count(0x19a80f)}
    assert counts==dict(channel_cursor_steps=15 if seed else 0,record_writes=28 if seed>=2 else 0,
                        publication_clear=int(seed>=2),rule_flag_clear=int(seed==3)),counts
    return dict(entry,name=f'map-session:{seed}',stores=stores,banks=pairs(banks),output=frame(),frames=[child],counts=counts,boundary=None)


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
        rule_banks,_=rules.original_rules(cpu,image,code)
        rows=[capture(cpu,image,code,table,rule_banks,seed) for seed in range(5)]
    source=scratch/'compare.cpp'
    source.write_text(comparison_probe().replace('0x1eed90u','0x69350u').replace('MapUserRetirement','MapSessionRetirement'))
    fixture=scratch/'fixtures.json'
    fixture.write_text(json.dumps(rows,separators=(',',':')))
    units=(flock.DELETION,'src/physics/native_tu15_object_detachment.cpp',
           'src/campaign/scripting/native_campaign_script_builtins_tu15.cpp',
           'src/campaign/scripting/native_campaign_script_presentation_tu15.cpp')
    names=(NATIVE,callbacks.COORDINATOR,*units,str(Path(__file__).resolve().relative_to(ROOT)))
    pins={name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in names}
    coordinator=(ROOT/callbacks.COORDINATOR).read_text()
    old='else if(owner==0x1282c0u)'
    updated='else if(owner==0x69350u) {if(!MapSessionRetirement(s).run())retire(s,owner,0x13a7f8u);}\n            '+old
    live='MapSessionRetirement(s).run()' in coordinator
    assert coordinator.count(old)==1
    candidate=coordinator if live else '#include "campaign/native_campaign_map_session_retirement_tu15.hpp"\n'+coordinator.replace(old,updated)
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
