#!/usr/bin/env python3
"""Compare the original sound-source cache-pin release during map unload."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import struct

import validate_native_campaign_map_static_voice_retirement_tu15 as voices

active, retirement = voices.active, voices.retirement
pools, flock, ROOT = voices.pools, voices.flock, voices.ROOT
CACHE_BITS, TAGS, TAG, RANGES, PERMUTATIONS = (retirement.BASE+offset for offset in
    (0x42490,0x42500,0x42600,0x42700,0x42800))
SOURCES = ((), (1,), (1,33,65), (2,15,65), (1,))
DESCRIPTOR, DESCRIPTOR_CALL, DESCRIPTOR_OWNER = 0x44ebf4, 0x129e88, 0x18f6b0


def declarations(cpu, image, decode, banks, seed):
    banks, references = voices.declarations(cpu,image,decode,banks,1 if seed==4 else seed)
    banks[TAGS] = bytes(8)+struct.pack('<I',TAG)
    banks[0x4f0414] = struct.pack('<I',TAGS)
    banks[TAG] = bytes(8)+struct.pack('<h',1)
    gestalt = bytearray(banks[voices.GESTALT])
    struct.pack_into('<IIII',gestalt,0x20,3,RANGES,4,PERMUTATIONS)
    struct.pack_into('<I',gestalt,0x40,3)
    banks[voices.GESTALT] = bytes(gestalt)
    ranges, permutations = bytearray(3*12), bytearray(4*16)
    for index in range(3):
        struct.pack_into('<h',ranges,index*12+8,2+index)
        struct.pack_into('<h',permutations,(index+1)*16+0xc,1+index)
    banks[RANGES] = bytes(ranges); banks[PERMUTATIONS] = bytes(permutations)
    cache = bytearray(0x4c)
    struct.pack_into('<II',cache,0x20,3,16)
    struct.pack_into('<IIII',cache,0x38,3,3,0,voices.CACHE_ROWS)
    struct.pack_into('<I',cache,0x48,CACHE_BITS)
    banks[voices.CACHE] = bytes(cache)
    banks[CACHE_BITS] = struct.pack('<I',7)
    entries = bytearray(banks[voices.CACHE_ROWS])
    for index in range(3):
        struct.pack_into('<H',entries,index*16,0x5310)
    banks[voices.CACHE_ROWS] = bytes(entries)
    bindings = bytearray(banks[active.LIVE_ROWS])
    for index,slot in enumerate(SOURCES[seed]):
        binding = slot*0xbc
        bindings[binding+4] |= 2
        struct.pack_into('<I',bindings,binding+0xc,0x62ab0000)
        struct.pack_into('<bbh',bindings,binding+0x9c,index-1,-1,-1)
        references[index] -= 1
    if seed==4:
        assert struct.unpack('<I',image.read(DESCRIPTOR+0x10,4))[0]==DESCRIPTOR_OWNER
        struct.pack_into('<I',bindings,0xbc+0x14,DESCRIPTOR)
    banks[active.LIVE_ROWS] = bytes(bindings)
    return banks, references


def capture(cpu, image, decode, table, vtables, one, seed):
    raw, gp = retirement.inputs(table,vtables,one,'original-audio-inactive-source',seed%4)
    banks, references = declarations(cpu,image,decode,raw,seed)
    decline = seed==4
    row, sites = voices.capture_audio_path(cpu,image,decode,banks,gp,f'source-cache:{seed}',
        DESCRIPTOR_OWNER if decline else pools.DSP_ENTRY,DESCRIPTOR_CALL if decline else pools.DSP_CALL)
    assert sites.count(0x1294ed)==sites.count(0x1294f0)==len(SOURCES[seed])
    assert sites.count(0x1294a4)==len(SOURCES[seed])
    assert [cpu.read(voices.CACHE_ROWS+16*index+4,1)[0] for index in range(3)]==references
    return row


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = flock.Xbe(flock.NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest()==flock.NEW_PIN
    names = (active.SOURCE_NATIVE,active.NATIVE,pools.AUDIO,pools.AUDIO_RESET,voices.NATIVE,
             'src/campaign/native_campaign_map_timed_audio_retirement_tu15.hpp',
             'src/audio/native_tu15_sound_binding_cache.hpp','src/audio/native_tu15_sound_kernel.hpp',
             'src/audio/native_tu15_sound_kernels_resources.cpp','src/audio/native_tu15_sound_source_stop.hpp',
             'include/halo2/native_campaign_audio_retirement.hpp',
             'src/physics/runtime/native_tu15_datum_delete_abi.hpp','include/halo2/native_tu15_datum_delete_kernel.hpp',
             str(Path(retirement.__file__).relative_to(ROOT)),str(Path(voices.__file__).relative_to(ROOT)),
             str(Path(active.__file__).relative_to(ROOT)),str(Path(__file__).resolve().relative_to(ROOT)))
    def pins():
        return {name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in names}
    source = pins()
    table = image.read(retirement.TABLE,retirement.TABLE_BYTES)
    vtables = image.read(retirement.PRESENTATION_VTABLES,retirement.PRESENTATION_VTABLE_BYTES)
    one = image.read(0x46a0d0,4)
    with retirement.OriginalAudioCpu(image,scratch/'original.elf',0x27f,0x1f80,
                read_only_declared_regions=((retirement.CLOCK_CELL&~0xfff,0x1000),),source_bank_bytes=0x50000) as cpu:
        decode = flock._Code(image,'.text')
        rows = [capture(cpu,image,decode,table,vtables,one,seed) for seed in range(len(SOURCES))]
    assert 'release_cache_pin();' in (ROOT/active.SOURCE_NATIVE).read_text()
    results = voices.compare_audio_paths(rows,scratch)
    assert pins()==source
    report = dict(passed=True,original_sha256=flock.NEW_PIN,original_instructions_patched=False,
                  production_binding=True,compilers=results,source_sha256=source,
                  resource_count_decrements=sum(pc==0x1294ed for row in rows for pc,*_ in row['stores']),
                  resource_flag_clears=sum(pc==0x1294f0 for row in rows for pc,*_ in row['stores']),
                  original_declines=[row['original_boundary'] for row in rows if row['original_boundary']],
                  ordered_stores=sum(len(row['stores']) for row in rows),owned_scratch=str(scratch),
                  retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    main()
