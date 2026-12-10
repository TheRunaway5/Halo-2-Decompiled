#!/usr/bin/env python3
"""Compare the registered geometry-cache retirement against the original x86 owner."""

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
OWNER, SLOT = 0x1801c0, 0x44b410
NATIVE = 'src/campaign/native_campaign_map_geometry_retirement_tu15.hpp'
BASE, STACK, STOP, NONE = flock.BASE, flock.STACK, flock.STOP, flock.NONE
CONTAINER, PAGES, PAGE_ROWS, PAGE_BITS, RENDER, RENDER_ROWS, RENDER_BITS, TRACKING, GAME = (
    BASE + offset for offset in (0x2e00, 0x2f00, 0x3000, 0x37b0, 0x3800, 0x4000, 0x4ff0, 0x5000, 0xa000))
MAPPING = 0x4d4fb8


def declarations(table, seed, stack=STACK):
    raw, registered, mapping = bytearray(0xc000), bytearray(len(table)), bytearray(b'\xff'*0x1000)

    def put(address, value, width=4):
        raw[address-BASE:address-BASE+width] = value.to_bytes(width, 'little')

    def pool(at, stride, rows, bits, salt, indices):
        for offset,value in ((0x20,64), (0x24,stride), (0x34,64), (0x38,max(indices)+1 if indices else 0),
                             (0x3c,len(indices)), (0x44,rows), (0x48,bits)):
            put(at+offset,value)
        for index in indices:
            put(rows+index*stride,salt,2)
        occupancy = sum(1<<index for index in indices)
        put(bits,occupancy,8)

    def handle(index):
        return 0x62310000|index

    if stack==STACK:put(stack,STOP)
    put(GAME+1,0x31,1);put(GAME+0x1120,0xf1,1)
    assert struct.unpack_from('<I',table,SLOT-callbacks.TABLE)[0]==OWNER
    struct.pack_into('<I',registered,SLOT-callbacks.TABLE,OWNER)
    put(CONTAINER+0x20,0x43810);put(CONTAINER+0x64,PAGES)
    put(CONTAINER+0x3c,0x53200001 if seed else NONE)
    put(CONTAINER+0x40,0x53200024 if seed else NONE)
    pool(PAGES,24,PAGE_ROWS,PAGE_BITS,0x5320,(1,36) if seed else ())
    pool(RENDER,64,RENDER_ROWS,RENDER_BITS,0x6231,(1,2,34) if seed else ())
    put(RENDER+0x29,int(seed>0),1)
    for index, following, previous in ((1,0x53200024,NONE),(36,NONE,0x53200001)):
        put(PAGE_ROWS+24*index+0xc,following);put(PAGE_ROWS+24*index+0x10,previous)
    for index, following, previous, dependent, slot in (
            (1,NONE,NONE,NONE,3), (2,handle(34),NONE,handle(34) if seed==2 else NONE,0xffff),
            (34,NONE,handle(2),handle(2) if seed==3 else NONE,0xffff)):
        row=RENDER_ROWS+64*index
        put(row+2,index if index<3 else 3,1);put(row+3,1,1);put(row+0xa,slot,2)
        put(row+0x30,following);put(row+0x34,previous);put(row+0x3c,dependent)
    put(TRACKING+0x80c,handle(1));put(TRACKING+0x3800,handle(34))
    put(TRACKING+0x3804,2 if seed else 0);put(TRACKING+0x3808,2 if seed else 0)
    if seed>=2:
        struct.pack_into('<I',mapping,4,handle(34 if seed==3 else 2))
    if seed==3:
        struct.pack_into('<I',mapping,36*4,handle(1))
    cells = {callbacks.GAME_CELL:GAME, 0x515f28:CONTAINER, 0x4f7220:RENDER, 0x4f721c:TRACKING}
    banks={BASE:bytes(raw), callbacks.TABLE:bytes(registered), MAPPING:bytes(mapping),
           **{at:struct.pack('<I',value) for at,value in cells.items()}}
    if stack!=STACK:banks[stack-0x1000]=bytes(0x1000)+struct.pack('<I',STOP)
    return banks


def capture(cpu, image, code, table, seed):
    banks=declarations(table,seed)
    for address, raw in banks.items():cpu.write(address,raw)
    gp=[0x93482123+seed*0x100+index*0x123 if index!=4 else STACK for index in range(8)]
    cpu.prepare(callbacks.ENTRY,STACK,dict(zip(flock.REGS,gp,strict=True)))
    cpu.trace(6,cpu.debug_offset+7*8,0)
    regs=cpu.registers()
    stores, sites=[], []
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
        assert len(sites)<5000,(seed,hex(pc))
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
            child=dict(frame(),name=f'geometry:{seed}',owner=OWNER)
            child_banks,start=current(),len(stores)
        if regs.rip==callbacks.RESUME and child is not None and 'output' not in child:
            child.update(stores=stores[start:],banks=pairs(child_banks),output=frame())
    assert child is not None and sites.count(0x1801d6)==1
    counts={
        'page_frees': sites.count(0x13fdec), 'render_frees': sites.count(0x1806f0),
        'datum_frees': sites.count(0x16e8f8), 'mapping_releases': sites.count(0x43833),
        'next_relinks':sites.count(0x18073a),'previous_relinks':sites.count(0x18071e),
        'head_resets':sites.count(0x180759),'indexed_resets':sites.count(0x18077a),
    }
    assert counts['page_frees']==(2 if seed else 0)
    assert counts['render_frees']==(0,0,2,3)[seed]
    assert counts['datum_frees']==counts['page_frees']+counts['render_frees']
    assert counts['mapping_releases']==(0,0,1,2)[seed]
    assert counts['next_relinks']==(seed==2) and counts['previous_relinks']==(seed==3)
    assert counts['head_resets']==(0,0,1,2)[seed] and counts['indexed_resets']==(seed==3)
    return dict(entry,name=f'map-geometry:{seed}',stores=stores,banks=pairs(banks),output=frame(),frames=[child],counts=counts)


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
        rows=[capture(cpu,image,code,table,seed) for seed in range(4)]
    fixture=scratch/'fixtures.json'
    fixture.write_text(json.dumps(rows,separators=(',',':')))
    source=scratch/'compare.cpp'
    source.write_text(callbacks.PROBE.replace('MapCallbacks(state).retire(child.at("owner"))','MapGeometryRetirement(state).run()'))
    units=(flock.DELETION,'src/physics/native_tu15_object_detachment.cpp',
           'src/campaign/scripting/native_campaign_script_builtins_tu15.cpp',
           'src/campaign/scripting/native_campaign_script_presentation_tu15.cpp')
    names=(NATIVE,callbacks.COORDINATOR,callbacks.CALLBACKS,*units,
           'include/halo2/native_tu15_page_retire_kernel.hpp','src/physics/runtime/native_tu15_page_retire_abi.hpp',
           'include/halo2/native_tu15_datum_delete_kernel.hpp','src/physics/runtime/native_tu15_datum_delete_abi.hpp',
           str(Path(__file__).resolve().relative_to(ROOT)))
    pins={name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in names}
    coordinator=(ROOT/callbacks.COORDINATOR).read_text()
    old='else if(owner==0x1282c0u)'
    updated='else if(owner==0x1801c0u) {if(!MapGeometryRetirement(s).run())retire(s,owner,0x13a7f8u);}\n            '+old
    live='MapGeometryRetirement(s).run()' in coordinator
    assert coordinator.count(old)==1
    candidate=coordinator if live else '#include "campaign/native_campaign_map_geometry_retirement_tu15.hpp"\n'+coordinator.replace(old,updated)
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
                complete_returns=len(rows),graph_counts=[row['counts'] for row in rows],
                ordered_stores=sum(len(row['stores']) for row in rows),source_sha256=pins,live_coordinator_binding=live,
                owned_scratch=str(scratch),retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
