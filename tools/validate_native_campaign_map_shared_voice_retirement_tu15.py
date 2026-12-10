#!/usr/bin/env python3
"""Compare shared-voice references released by retained map sound sources."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import struct

import validate_native_campaign_map_source_cache_tu15 as cache

voices, retirement, active = cache.voices, cache.retirement, cache.active
pools, ROOT, flock = cache.pools, cache.ROOT, cache.flock
SHARED_POOL = retirement.BASE+0x43000
SHARED_CAPACITY, SHARED_STRIDE = 51, 0x6c
POOL_BYTES = 0x4c+SHARED_CAPACITY*SHARED_STRIDE+8
LINKS = ((),(50,),(1,1,32),(0,32,50),(50,))
RECORDS = ({},{50:(1,0xffff)},{1:(2,33),32:(3,45)},
           {0:(1,0),32:(1,31),50:(1,63)},{50:(1,20)})


def original_return(cpu, image, decode, entry, gp):
    cpu.write(retirement.STACK,struct.pack('<I',retirement.STOP))
    cpu.prepare(entry,retirement.STACK,gp)
    cpu.trace(6,cpu.debug_offset+7*8,0)
    regs = cpu.registers()
    for _ in range(35000):
        if regs.rip==retirement.STOP:
            return regs
        instruction=decode.at(regs.rip)
        assert cpu.read(regs.rip,instruction.size)==image.read(regs.rip,instruction.size)
        cpu.trace(9); regs=cpu.wait_stop()
    raise AssertionError(f'Original call {entry:x} remained at {regs.rip:x}')


def declarations(cpu, image, decode, banks, seed):
    if seed==3:
        banks,_=cache.declarations(cpu,image,decode,banks,seed)
    else:
        banks,_=voices.declarations(cpu,image,decode,banks,seed)
    assert struct.unpack('<H',image.read(0x455b2c,2))[0]==SHARED_CAPACITY
    assert image.read(0x4633a4,13)==b'sound voices\0'
    cpu.write(SHARED_POOL,bytes(POOL_BYTES))
    cpu.write(0x51db00,struct.pack('<III',SHARED_POOL,0,0))
    original_return(cpu,image,decode,0x2247b0,dict(rax=0x455b20))
    assert struct.unpack('<I',cpu.read(0x50ebec,4))[0]==SHARED_POOL
    assert struct.unpack('<II',cpu.read(SHARED_POOL+0x20,8))==(SHARED_CAPACITY,SHARED_STRIDE)
    rows, bitmap = struct.unpack('<II',cpu.read(SHARED_POOL+0x44,8))
    assert rows==SHARED_POOL+0x4c and bitmap==rows+SHARED_CAPACITY*SHARED_STRIDE
    for index,(references,channel) in RECORDS[seed].items():
        datum=(0x6520+index)<<16|index
        result=original_return(cpu,image,decode,0x16e770,dict(rax=datum,rdx=SHARED_POOL))
        assert result.rax==datum
        row=rows+index*SHARED_STRIDE
        assert struct.unpack('<H',cpu.read(row,2))[0]==datum>>16
        cpu.write(row+2,struct.pack('<H',channel)); cpu.write(row+0xa,struct.pack('<H',references))
    if seed==3:
        cpu.write(SHARED_POOL+0x2a,bytes([cpu.read(SHARED_POOL+0x2a,1)[0]|8]))
    banks[SHARED_POOL]=cpu.read(SHARED_POOL,POOL_BYTES)
    banks[0x50ebec]=struct.pack('<I',SHARED_POOL)
    slots=bytearray(banks[voices.VOICES])
    for (_,static_voice),shared in zip(voices.SLOTS[seed],LINKS[seed],strict=True):
        struct.pack_into('<I',slots,static_voice*0x24+4,(0x6520+shared)<<16|shared)
    banks[voices.VOICES]=bytes(slots)
    sound=struct.unpack('<I',banks[0x4f2c50])[0]-retirement.BASE
    state=bytearray(banks[retirement.BASE])
    channels=sum(1<<channel for _,channel in RECORDS[seed].values() if channel!=0xffff)
    struct.pack_into('<Q',state,sound+0x70,channels)
    banks[retirement.BASE]=bytes(state)
    return banks


def capture(cpu, image, decode, table, vtables, one, seed):
    raw,gp=retirement.inputs(table,vtables,one,'original-audio-inactive-source',seed%4)
    banks=declarations(cpu,image,decode,raw,seed)
    decline=seed==4
    row,sites=voices.capture_audio_path(cpu,image,decode,banks,gp,f'shared-voice:{seed}',
        0x2b81c0 if decline else pools.DSP_ENTRY,0x12d181 if decline else pools.DSP_CALL)
    assert sites.count(0x12d1b2)==sites.count(0x224a7a)==(0,1,3,3,0)[seed]
    assert sites.count(0x224ab2)==(0,0,1,3,0)[seed]
    assert sites.count(0x224ab6)==(0,1,1,3,0)[seed]
    assert sites.count(0x1294ed)==(3 if seed==3 else 0)
    if not decline:
        sound=struct.unpack('<I',banks[0x4f2c50])[0]
        live={index:(count-LINKS[seed].count(index),channel) for index,(count,channel) in RECORDS[seed].items()}
        expected_channels=sum(1<<channel for count,channel in live.values() if count and channel!=0xffff)
        assert struct.unpack('<Q',cpu.read(sound+0x70,8))[0]==expected_channels
        for index,(count,_) in live.items():
            voice=SHARED_POOL+0x4c+index*SHARED_STRIDE
            assert struct.unpack('<H',cpu.read(voice,2))[0]==((0x6520+index) if count else 0)
            if count:assert struct.unpack('<H',cpu.read(voice+0xa,2))[0]==count
    return row


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    args=parser.parse_args()
    scratch=Path(os.environ['HALO2_TEST_SCRATCH']); image=flock.Xbe(flock.NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest()==flock.NEW_PIN
    names=(voices.NATIVE,active.SOURCE_NATIVE,active.NATIVE,pools.AUDIO,pools.AUDIO_RESET,
           'src/audio/native_tu15_sound_source_stop.hpp','src/audio/native_tu15_sound_eligibility.hpp',
           'src/audio/native_tu15_sound_kernel.hpp','src/audio/native_tu15_sound_binding_cache.hpp',
           'src/physics/runtime/native_tu15_datum_delete_abi.hpp','include/halo2/native_tu15_datum_delete_kernel.hpp',
           str(Path(retirement.__file__).relative_to(ROOT)),str(Path(cache.__file__).relative_to(ROOT)),
           str(Path(voices.__file__).relative_to(ROOT)),str(Path(__file__).resolve().relative_to(ROOT)))
    def pins():
        return {name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in names}
    source=pins()
    table=image.read(retirement.TABLE,retirement.TABLE_BYTES)
    vtables=image.read(retirement.PRESENTATION_VTABLES,retirement.PRESENTATION_VTABLE_BYTES)
    one=image.read(0x46a0d0,4)
    with retirement.OriginalAudioCpu(image,scratch/'original.elf',0x27f,0x1f80,
             read_only_declared_regions=((retirement.CLOCK_CELL&~0xfff,0x1000),),source_bank_bytes=0x50000) as cpu:
        decode=flock._Code(image,'.text')
        rows=[capture(cpu,image,decode,table,vtables,one,seed) for seed in range(len(LINKS))]
    results=voices.compare_audio_paths(rows,scratch)
    assert pins()==source
    report=dict(passed=True,original_sha256=flock.NEW_PIN,original_instructions_patched=False,
                production_binding=True,compilers=results,source_sha256=source,
                original_constructor=0x2247b0,original_requested_datum_allocator=0x16e770,
                shared_voice_decrements=sum(pc==0x224a7a for row in rows for pc,*_ in row['stores']),
                shared_voice_channel_clears=sum(pc==0x224ab2 for row in rows for pc,*_ in row['stores']),
                shared_voice_frees=sum(pc==0x16e8fa and SHARED_POOL<=at<SHARED_POOL+POOL_BYTES
                    for row in rows for pc,at,*_ in row['stores']),
                original_declines=[row['original_boundary'] for row in rows if row['original_boundary']],
                ordered_stores=sum(len(row['stores']) for row in rows),owned_scratch=str(scratch),
                retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
