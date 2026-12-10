#!/usr/bin/env python3
"""Qualify the real object-pool shutdown and original type registration."""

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
OWNER, SLOT, NATIVE = 0xb8ae0, 0x44b2a8, 'src/campaign/native_campaign_map_object_retirement_tu15.hpp'
BASE, STACK, STOP, NONE = flock.BASE, flock.STACK, flock.STOP, flock.NONE
TYPE_HEAD, TYPE_START, TYPE_END = 0x4ecc00, 0x473e48, 0x474b90
POOL, ROWS, BITS, HEAP, GAME = (BASE+at for at in (0x4000, 0x4100, 0x4450, 0x4600, 0x2000))


def original_types(cpu, image, code):
    # Observe the real 10D990 list-construction stores before it enters the
    # first type's initialization callback. Reuse that constructed data.
    cpu.write(TYPE_START,image.read(TYPE_START,TYPE_END-TYPE_START))
    cpu.write(STACK,struct.pack('<I',STOP))
    cpu.prepare(0x10d990,STACK,{})
    cpu.trace(6,cpu.debug_offset+7*8,0)
    regs=cpu.registers()
    for _ in range(2000):
        if regs.rip==0x10d9ea:break
        instruction=code.at(regs.rip)
        assert cpu.read(regs.rip,instruction.size)==image.read(regs.rip,instruction.size)
        cpu.trace(9);regs=cpu.wait_stop()
    assert regs.rip==0x10d9ea
    head=cpu.read(TYPE_HEAD,4)
    current=struct.unpack('<I',head)[0]
    owners=[]
    while current:
        assert TYPE_START<=current<TYPE_END and len(owners)<17
        owners.append(struct.unpack('<I',cpu.read(current+0x1c,4))[0])
        current=struct.unpack('<I',cpu.read(current+0xc4,4))[0]
    assert len(owners)==17 and sorted(x for x in owners if x)==[0x10b5b0,0x31d400,0x31d400,0x31d400,0x31d400]
    return {TYPE_HEAD:head,TYPE_START:cpu.read(TYPE_START,TYPE_END-TYPE_START),
            0x473a08:image.read(0x473a08,0x74)},owners


def declarations(table, type_banks, seed, stack=STACK):
    raw, registered=bytearray(0xa000),bytearray(len(table))

    def put(address,value,width=4):
        raw[address-BASE:address-BASE+width]=value.to_bytes(width,'little')

    indices=(1,33) if seed==2 else (1,8,33) if seed==3 else ()
    order=(1,33) if seed==2 else (8,1) if seed==3 else ()
    bodies={index:BASE+0x6000+index*0x100 for index in order}
    for index in indices:
        header=ROWS+index*12
        put(header,0x4240+index,2);put(header+2,0x27+seed,1);put(header+8,bodies.get(index,0))
    for sequence,index in enumerate(order):
        block=bodies[index]-0x10
        previous=bodies[order[sequence-1]]-0x10 if sequence else 0
        following=bodies[order[sequence+1]]-0x10 if sequence+1<len(order) else 0
        put(block,0x40+index);put(block+8,following);put(block+0xc,previous)
    for offset,value in ((0x20,40),(0x24,12),(0x34,40),(0x38,34 if indices else 0),
                         (0x3c,len(indices)),(0x44,ROWS),(0x48,BITS)):
        put(POOL+offset,value)
    put(POOL+0x29,int(seed>0),1)
    put(BITS,sum(1<<index for index in indices),8)
    put(HEAP+0x30,0x400+seed);put(HEAP+0x34,bodies[order[0]]-0x10 if order else 0)
    put(HEAP+0x38,bodies[order[-1]]-0x10 if order else 0)
    if stack==STACK:put(stack,STOP)
    put(GAME+1,0x22,1);put(GAME+0x1120,0xe3,1)
    assert struct.unpack_from('<I',table,SLOT-callbacks.TABLE)[0]==OWNER
    struct.pack_into('<I',registered,SLOT-callbacks.TABLE,OWNER)
    cells={callbacks.GAME_CELL:GAME,0x4ecbd0:POOL,0x4eabbc:HEAP}
    for index,cell in enumerate((0x4ecc04,0x4ecc08,0x4ecbec,0x4ecbf0,0x4ecbf8,0x4ecbdc,
                                 0x4ecbe8,0x4ecbe4,0x4eabb8,0x4eabb4,0x4eabac,0x4eaba8)):
        address=BASE+0x5000+index*0x100
        cells[cell]=address
        put(address+0x29,1 if index<6 or (index+seed)&1 else 0,1)
    banks={BASE:bytes(raw),callbacks.TABLE:bytes(registered),**type_banks,
           **{at:struct.pack('<I',value) for at,value in cells.items()}}
    if stack!=STACK:banks[stack-0x1000]=bytes(0x1000)+struct.pack('<I',STOP)
    return banks


def capture(cpu, image, code, table, type_banks, seed):
    banks=declarations(table,type_banks,seed)
    for address,raw in banks.items():cpu.write(address,raw)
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
        assert len(sites)<2500,(seed,hex(pc))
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
            child=dict(frame(),name=f'objects:{seed}',owner=OWNER)
            child_banks,start=current(),len(stores)
        if regs.rip==callbacks.RESUME and child is not None and 'output' not in child:
            child.update(stores=stores[start:],banks=pairs(child_banks),output=frame())
    assert child is not None and sites.count(0x10b5b5)==1
    counts={'collision_callbacks':sites.count(0xd6e26),'type_callbacks':sites.count(0xb8afa),
            'datum_frees':sites.count(0x16e8f8),'heap_unlinks':sites.count(0xbe365),
            'previous_neighbor_updates':sites.count(0xbe372),'next_neighbor_updates':sites.count(0xbe384)}
    assert counts==dict(collision_callbacks=3,type_callbacks=5,datum_frees=(0,0,2,3)[seed],
                        heap_unlinks=2 if seed>=2 else 0,previous_neighbor_updates=int(seed==3),
                        next_neighbor_updates=int(seed==2)),counts
    return dict(entry,name=f'map-objects:{seed}',stores=stores,banks=pairs(banks),output=frame(),frames=[child],counts=counts)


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
        type_banks,type_callbacks=original_types(cpu,image,code)
        rows=[capture(cpu,image,code,table,type_banks,seed) for seed in range(4)]
    source=scratch/'compare.cpp'
    source.write_text(callbacks.PROBE.replace('MapCallbacks(state).retire(child.at("owner"))','MapObjectRetirement(state).run()'))
    fixture=scratch/'fixtures.json'
    fixture.write_text(json.dumps(rows,separators=(',',':')))
    units=(flock.DELETION,'src/physics/native_tu15_object_detachment.cpp',
           'src/campaign/scripting/native_campaign_script_builtins_tu15.cpp',
           'src/campaign/scripting/native_campaign_script_presentation_tu15.cpp')
    names=(NATIVE,callbacks.COORDINATOR,callbacks.CALLBACKS,*units,
           'src/gameplay/weapons/native_tu15_effect_slot_scan.hpp',
           'include/halo2/native_tu15_datum_delete_kernel.hpp','src/physics/runtime/native_tu15_datum_delete_abi.hpp',
           str(Path(__file__).resolve().relative_to(ROOT)))
    pins={name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in names}
    coordinator=(ROOT/callbacks.COORDINATOR).read_text()
    old='else if(owner==0x1282c0u)'
    updated='else if(owner==0xb8ae0u) {if(!MapObjectRetirement(s).run())retire(s,owner,0x13a7f8u);}\n            '+old
    live='MapObjectRetirement(s).run()' in coordinator
    assert coordinator.count(old)==1
    candidate=coordinator if live else '#include "campaign/native_campaign_map_object_retirement_tu15.hpp"\n'+coordinator.replace(old,updated)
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
                original_type_callbacks=[hex(owner) for owner in type_callbacks],
                complete_returns=len(rows),counts=[row['counts'] for row in rows],
                ordered_stores=sum(len(row['stores']) for row in rows),source_sha256=pins,live_coordinator_binding=live,
                owned_scratch=str(scratch),retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
