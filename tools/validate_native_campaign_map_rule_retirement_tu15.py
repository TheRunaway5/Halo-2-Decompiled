#!/usr/bin/env python3
"""Compare rule shutdown using the table populated by original 3825D0."""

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
NATIVE = 'src/campaign/native_campaign_map_rule_retirement_tu15.hpp'
OWNER, SLOT, RULES, GAME_CELL = 0x15a630, 0x44b1f4, 0x56dfa0, 0x4f63b8
BASE, STACK, STOP, NONE = flock.BASE, flock.STACK, flock.STOP, flock.NONE
RULE_GAME, MAP_GAME = BASE+0x2000, BASE+0x4000


def original_rules(cpu, image, code):
    cpu.write(STACK,struct.pack('<I',STOP))
    cpu.write(RULES,bytes(44))
    cpu.prepare(0x3825d0,STACK,{})
    cpu.trace(6,cpu.debug_offset+7*8,0)
    regs=cpu.registers()
    for _ in range(30):
        if regs.rip==STOP:break
        instruction=code.at(regs.rip)
        assert cpu.read(regs.rip,instruction.size)==image.read(regs.rip,instruction.size)
        cpu.trace(9);regs=cpu.wait_stop()
    assert regs.rip==STOP
    raw=cpu.read(RULES,44)
    targets=struct.unpack('<11I',raw)
    assert sum(bool(target) for target in targets)==7 and len(set(targets)-{0})==6
    banks={RULES:raw}
    for target in set(targets)-{0}:
        banks[target]=cpu.read(target,4)
        vtable=struct.unpack('<I',banks[target])[0]
        banks[vtable+8]=cpu.read(vtable+8,4)
        assert struct.unpack('<I',banks[vtable+8])[0]==0x31d400 and image.read(0x31d400,1)==b'\xc3'
    return banks,targets


def declarations(table, rules, mode, stack=STACK):
    raw,registered=bytearray(0x6000),bytearray(len(table))
    assert struct.unpack_from('<I',table,SLOT-callbacks.TABLE)[0]==OWNER
    struct.pack_into('<I',registered,SLOT-callbacks.TABLE,OWNER)
    struct.pack_into('<I',raw,RULE_GAME-BASE+0xc14,mode)
    raw[MAP_GAME-BASE+1]=0x61
    raw[MAP_GAME-BASE+0x1120]=0x91
    if stack==STACK:struct.pack_into('<I',raw,stack-BASE,STOP)
    banks={BASE:bytes(raw),callbacks.TABLE:bytes(registered),GAME_CELL:struct.pack('<I',RULE_GAME),
           callbacks.GAME_CELL:struct.pack('<I',MAP_GAME),**rules}
    if stack!=STACK:banks[stack-0x1000]=bytes(0x1000)+struct.pack('<I',STOP)
    return banks


def capture(cpu, image, code, table, rules, mode, seed):
    banks=declarations(table,rules,mode)
    for at,raw in banks.items():cpu.write(at,raw)
    gp=[0x93582123+seed*0x100+index*0x123 if index!=4 else STACK for index in range(8)]
    cpu.prepare(callbacks.ENTRY,STACK,dict(zip(flock.REGS,gp,strict=True)))
    cpu.trace(6,cpu.debug_offset+7*8,0)
    regs=cpu.registers()
    stores,sites=[],[]
    child=None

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
        assert len(sites)<500
        addresses=[(regs.rsp-4,4)] if instruction.mnemonic in ('call','push') else []
        if pc in (0x13a7e6,0x13a80b,0x15a650):
            addresses.append({0x13a7e6:(regs.rax+0x1120,1),0x13a80b:(regs.rcx+1,1),
                              0x15a650:(regs.rax+0xc14,4)}[pc])
        before=[(at,width,cpu.read(at,width)) for at,width in addresses]
        cpu.trace(9);regs=cpu.wait_stop()
        stores.extend([pc,at,old.hex(),cpu.read(at,width).hex()] for at,width,old in before)
        if pc==callbacks.CALL:
            assert regs.rip==OWNER
            child=dict(frame(),name=f'rule:{mode}-{seed}',owner=OWNER)
            child_banks,start=current(),len(stores)
        if regs.rip==callbacks.RESUME and child is not None and 'output' not in child:
            child.update(stores=stores[start:],banks=pairs(child_banks),output=frame())
    assert child is not None
    active=bool(struct.unpack_from('<I',rules[RULES],4*mode)[0])
    assert (0x15a648 in sites)==(0x31d400 in sites)==(0x15a650 in sites)==active
    return dict(entry,name=f'map-rule:{mode}-{seed}',stores=stores,banks=pairs(banks),output=frame(),frames=[child],active=active)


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
        rules,targets=original_rules(cpu,image,code)
        rows=[capture(cpu,image,code,table,rules,mode,seed) for seed in range(2) for mode in range(11)]
    source=scratch/'compare.cpp'
    source.write_text(callbacks.PROBE.replace('MapCallbacks(state).retire(child.at("owner"))','retire_rules(state)'))
    fixture=scratch/'fixtures.json'
    fixture.write_text(json.dumps(rows,separators=(',',':')))
    units=(flock.DELETION,'src/physics/native_tu15_object_detachment.cpp',
           'src/campaign/scripting/native_campaign_script_builtins_tu15.cpp',
           'src/campaign/scripting/native_campaign_script_presentation_tu15.cpp')
    names=(NATIVE,callbacks.COORDINATOR,*units,str(Path(__file__).resolve().relative_to(ROOT)))
    pins={name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in names}
    coordinator=(ROOT/callbacks.COORDINATOR).read_text()
    old='else if(owner==0x1282c0u)'
    updated='else if(owner==0x15a630u) {if(!retire_rules(s))retire(s,owner,0x13a7f8u);}\n            '+old
    live='if(!retire_rules(s))' in coordinator
    assert coordinator.count(old)==1
    candidate=coordinator if live else '#include "campaign/native_campaign_map_rule_retirement_tu15.hpp"\n'+coordinator.replace(old,updated)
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
                initialized_rule_instances=[hex(target) for target in targets],
                complete_returns=len(rows),active_rule_clears=sum(row['active'] for row in rows),
                ordered_stores=sum(len(row['stores']) for row in rows),source_sha256=pins,live_coordinator_binding=live,
                owned_scratch=str(scratch),retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
