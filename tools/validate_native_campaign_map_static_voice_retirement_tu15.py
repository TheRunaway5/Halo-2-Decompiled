#!/usr/bin/env python3
"""Compare map retirement of retained static voice slots and cache references."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

import validate_native_campaign_map_active_audio_retirement_tu15 as active
import validate_native_campaign_map_retirement_tu15 as retirement

callbacks, pools = active.callbacks, active.pools
flock, ROOT = active.flock, active.ROOT
NATIVE = 'src/campaign/native_campaign_map_static_voice_retirement_tu15.hpp'
VOICES, CACHE, CACHE_ROWS, GESTALT, CHUNKS, PERMUTATION = (
    retirement.BASE+offset for offset in (0x40000,0x42000,0x42100,0x42200,0x42300,0x42400))
SLOTS = ((), ((1,0),), ((1,7),(33,32),(65,72)), ((2,0),(15,36),(65,72)), ((1,3),))


def declarations(cpu, image, decode, banks, seed):
    banks = active.declarations(image,banks,1 if seed==4 else seed,occupied_sources=True)
    sound = struct.unpack('<I',banks[0x4f2c50])[0]
    values = bytearray(banks[retirement.BASE]); struct.pack_into('<H',values,sound-retirement.BASE+0x208,0)
    banks[retirement.BASE] = bytes(values)
    banks[0x4f2c48] = struct.pack('<I',VOICES)
    banks[VOICES] = bytes(0x1200)
    for address, data in banks.items():
        cpu.write(address,data)
    cpu.prepare(0x128083,retirement.STACK,dict(rbx=0,rdi=0,rsi=sound))
    for _ in range(5000):
        registers = cpu.registers()
        if registers.rip == 0x1280e7:
            break
        instruction = decode.at(registers.rip)
        assert cpu.read(registers.rip,instruction.size) == image.read(registers.rip,instruction.size)
        cpu.trace(9); cpu.wait_stop()
    assert registers.rip == 0x1280e7
    banks[retirement.BASE] = cpu.read(retirement.BASE,len(values))
    count = struct.unpack('<H',cpu.read(sound+0x208,2))[0]
    assert count == sum(struct.unpack('<3H',image.read(0x455b26,6))) == 73

    voices = bytearray(cpu.read(VOICES,0x1200))
    sources = bytearray(banks[active.LIVE_ROWS]); references = (4,5,6); expected = list(references)
    for order,(source,slot) in enumerate(SLOTS[seed]):
        voice = slot*0x24
        assert struct.unpack_from('<II',voices,voice) == (flock.NONE,)*2
        assert struct.unpack_from('<HH',voices,voice+0xc) == (0xffff,)*2
        struct.pack_into('<I',voices,voice,(0x7208+source)<<16|source)
        struct.pack_into('<H',sources,source*0xbc+0xac,slot)
        voices[voice+9:voice+12] = bytes((41,53,79)); struct.pack_into('<H',voices,voice+0xe,7)
        if seed == 4:
            struct.pack_into('<H',voices,voice+0xc,0)
        for field,selector,chunk in ((0x1c,0x18,(order+2)%3),(0x20,0x1a,order%3)):
            if seed == 2 or (seed == 3 and (field == 0x20 or order == 1)):
                struct.pack_into('<h',voices,voice+selector,chunk-1)
                struct.pack_into('<I',voices,voice+field,PERMUTATION)
                expected[chunk] -= 1
    banks[VOICES] = bytes(voices); banks[active.LIVE_ROWS] = bytes(sources)
    banks[0x50ebdc] = struct.pack('<I',CACHE); banks[0x52d664] = struct.pack('<I',GESTALT)
    banks[CACHE] = bytes(0x44)+struct.pack('<I',CACHE_ROWS)
    rows, chunks = bytearray(3*16), bytearray(3*12)
    for index,reference in enumerate(references):
        rows[16*index+4] = reference; struct.pack_into('<I',chunks,12*index+8,0x53100000+index)
    banks[CACHE_ROWS] = bytes(rows)
    banks[GESTALT] = bytes(0x44)+struct.pack('<I',CHUNKS); banks[CHUNKS] = bytes(chunks)
    banks[PERMUTATION] = bytes(0xc)+struct.pack('<h',1)
    return banks, expected


def capture_audio_path(cpu, image, decode, banks, gp, name, original_target, original_site):
    for address,data in banks.items():
        cpu.write(address,data)
    cpu.prepare(0x13a7e0,retirement.STACK,gp); cpu.trace(6,cpu.debug_offset+7*8,0)
    regs = cpu.registers(); writes, sites = [], []

    def frame():
        return dict(gp=[getattr(regs,name)&flock.NONE for name in flock.REGS],flags=regs.eflags&callbacks.FLAGS)

    def current():
        return {address:cpu.read(address,len(data)) for address,data in banks.items()}

    while regs.rip != original_target:
        pc = regs.rip; instruction = decode.at(pc)
        assert cpu.read(pc,instruction.size) == image.read(pc,instruction.size)
        sites.append(pc); assert len(sites) < 20000
        if pc == pools.SOURCE_ENTRY:
            initial, before_banks, start = frame(), current(), len(writes)
        if pc == 0x128fd0:
            preserved, after_gate, gate_end = frame(), current(), len(writes)
            gate_stack = cpu.read(regs.rsp,8).hex()
        if instruction.mnemonic.startswith(('rep stos','rep movs')):
            width = 1 if instruction.mnemonic[-1] == 'b' else 4
            addresses = [(regs.rdi,width)] if regs.rcx else []
        else:
            addresses = [(regs.rsp-4,4)] if instruction.mnemonic in ('call','push') else []
            for operand in instruction.operands:
                if operand.type != 3 or not operand.access&2:
                    continue
                field = operand.mem
                reg = lambda index: getattr(regs,flock.REGISTERS[instruction.reg_name(index)]) if index else 0
                addresses.append(((reg(field.base)+reg(field.index)*field.scale+field.disp)&flock.NONE,operand.size))
        before = [(address,width,cpu.read(address,width)) for address,width in addresses]
        cpu.trace(9); regs = cpu.wait_stop()
        writes.extend([pc,address,old.hex(),cpu.read(address,width).hex()] for address,width,old in before)
    decline = original_target != pools.DSP_ENTRY
    assert sites[-1] == original_site
    after = after_gate if decline else current()
    row = dict(initial,name=name,stores=writes[start:gate_end] if decline else writes[start:],
                banks=[[address,old.hex(),after[address].hex()] for address,old in before_banks.items()],
                output=preserved if decline else frame(),frames=[],
                dsp_stack=gate_stack if decline else cpu.read(regs.rsp,28).hex(),
                route_owner=0x128fd0 if decline else pools.DSP_ENTRY,
                route_site=0x1283db if decline else pools.DSP_CALL,
                original_boundary=dict(site=sites[-1],owner=original_target) if decline else None)
    return row, sites


def capture(cpu, image, decode, table, vtables, one, seed):
    raw, gp = retirement.inputs(table,vtables,one,'original-audio-inactive-source',seed%4)
    banks, references = declarations(cpu,image,decode,raw,seed)
    decline = seed == 4
    row, sites = capture_audio_path(cpu,image,decode,banks,gp,f'static-voice:{seed}',
        0x2b81c0 if decline else pools.DSP_ENTRY,0x12d181 if decline else pools.DSP_CALL)
    assert sites.count(0x129e5b)==len(SLOTS[seed]) and sites.count(0x12d181)==int(decline)
    if not decline:
        for source,slot in SLOTS[seed]:
            assert cpu.read(VOICES+slot*0x24,8) == bytes([255])*8
            assert cpu.read(VOICES+slot*0x24+9,7) == bytes(3)+bytes([255])*4
            assert cpu.read(active.LIVE_ROWS+source*0xbc+0xac,2) == (b'\xba\xba' if seed==3 else b'\xff\xff')
        assert [cpu.read(CACHE_ROWS+index*16+4,1)[0] for index in range(3)] == references
    return row


def compare_audio_paths(rows, scratch):
    (scratch/'candidate_audio.hpp').write_text((ROOT/pools.AUDIO).read_text())
    code = pools.PROBE.replace('owner!=0x3856edu || site!=0x19724fu',
                               'owner!=row.at("route_owner") || site!=row.at("route_site")')
    code = code.replace('        ++audio;', '        audio+=row.at("original_boundary").is_null();')
    probe = scratch/'compare.cpp'; probe.write_text(code)
    fixtures = scratch/'fixtures.json'; fixtures.write_text(json.dumps(rows,separators=(',',':')))
    results = {}
    for compiler in ('g++','clang++'):
        output = scratch/compiler
        subprocess.run([compiler,'-std=c++20','-O2','-fno-fast-math','-ffp-contract=off','-frounding-math',
                        '-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-Iinclude','-Isrc',
                        str(probe),'-o',str(output)],check=True,cwd=ROOT)
        results[compiler] = subprocess.check_output([output,fixtures],text=True).strip()
        print(compiler,results[compiler],flush=True)
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    parser.add_argument('--original-only',action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']); image = flock.Xbe(flock.NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == flock.NEW_PIN
    table = image.read(retirement.TABLE,retirement.TABLE_BYTES)
    vtables = image.read(retirement.PRESENTATION_VTABLES,retirement.PRESENTATION_VTABLE_BYTES)
    one = image.read(0x46a0d0,4)
    timed = 'src/campaign/native_campaign_map_timed_audio_retirement_tu15.hpp'
    names = (NATIVE,active.NATIVE,active.SOURCE_NATIVE,timed,pools.AUDIO,pools.AUDIO_RESET,
             'src/audio/native_tu15_sound_eligibility.hpp','src/audio/native_tu15_sound_source_stop.hpp',
             'src/audio/native_tu15_sound_kernel.hpp',
             str(Path(active.__file__).relative_to(ROOT)),str(Path(retirement.__file__).relative_to(ROOT)),
             str(Path(__file__).resolve().relative_to(ROOT)))
    def pins():
        return {name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in names}
    source = pins()
    with retirement.OriginalAudioCpu(image,scratch/'original.elf',0x27f,0x1f80,
                read_only_declared_regions=((retirement.CLOCK_CELL&~0xfff,0x1000),),source_bank_bytes=0x50000) as cpu:
        decode = flock._Code(image,'.text')
        rows = [capture(cpu,image,decode,table,vtables,one,seed) for seed in range(len(SLOTS))]
    live_source = (ROOT/active.SOURCE_NATIVE).read_text()
    bound = 'retire_map_static_voice(s);' in live_source
    results = {}
    if not args.original_only:
        assert bound
        results = compare_audio_paths(rows,scratch)
    assert pins() == source
    report = dict(original_instructions_patched=False,original_sha256=flock.NEW_PIN,
                  initialized_static_voices=73,physical_profiles=len(rows),source_sha256=source,compilers=results,
                  native_candidate_compared=bool(results),production_binding=bound,
                  static_owner_returns=sum(pc==0x129e5b for row in rows for pc,*_ in row['stores']),
                  cache_reference_updates=sum(pc in (0x12d12e,0x12d162) for row in rows for pc,*_ in row['stores']),
                  original_declines=[row['original_boundary'] for row in rows if row['original_boundary']],
                  ordered_stores=sum(len(row['stores']) for row in rows),owned_scratch=str(scratch),
                  retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    main()
