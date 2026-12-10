#!/usr/bin/env python3
"""Compare original controller references released by source shutdown."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import struct

import validate_native_campaign_map_static_voice_retirement_tu15 as voices

active, retirement = voices.active, voices.retirement
pools, flock, ROOT = voices.pools, voices.flock, voices.ROOT
SOURCES = ((), (1,), (1,33,65), (2,15,65), (1,))
CONTROLLER = pools.SECONDARY_ROWS+63*0x1c
DESCRIPTOR = 0x44ebf4
DESCRIPTOR_CALL, DESCRIPTOR_OWNER = 0x129e88, 0x18f6b0


def declarations(cpu, image, decode, banks, seed):
    if seed == 3:
        banks, _ = voices.declarations(cpu,image,decode,banks,seed)
    else:
        banks = active.declarations(image,banks,1 if seed==4 else seed,occupied_sources=True)
    selected = SOURCES[seed]
    if not selected:
        return banks
    if seed in (1,4):
        banks = pools.declarations(image,banks,1)
    controllers = bytearray(banks[pools.SECONDARY_ROWS])
    offset = CONTROLLER-pools.SECONDARY_ROWS
    controllers[offset+2:offset+4] = bytes((0x80+len(selected),0x85))
    struct.pack_into('<I',controllers,offset+4,flock.NONE if seed==3 else 0x11fa0001)
    salt = struct.unpack_from('<H',controllers,offset)[0]
    assert salt == 0x6123+63 and struct.unpack('<Q',banks[pools.SECONDARY_BITS])[0]>>63
    banks[pools.SECONDARY_ROWS] = bytes(controllers)
    sources = bytearray(banks[active.LIVE_ROWS])
    for index in selected:
        struct.pack_into('<I',sources,index*0xbc+0xa8,(salt<<16)|63)
        sources[index*0xbc+3] = 0xff if index&1 else 0
    if seed == 4:
        assert struct.unpack('<I',image.read(DESCRIPTOR+0x10,4))[0] == DESCRIPTOR_OWNER
        struct.pack_into('<I',sources,0xbc+0x14,DESCRIPTOR)
    banks[active.LIVE_ROWS] = bytes(sources)
    return banks


def capture(cpu, image, decode, table, vtables, one, seed):
    raw, gp = retirement.inputs(table,vtables,one,'original-audio-inactive-source',seed%4)
    banks = declarations(cpu,image,decode,raw,seed)
    decline = seed == 4
    row, sites = voices.capture_audio_path(cpu,image,decode,banks,gp,f'source-controller:{seed}',
        DESCRIPTOR_OWNER if decline else pools.DSP_ENTRY,DESCRIPTOR_CALL if decline else pools.DSP_CALL)
    assert sites.count(0x129ef2) == sites.count(0x2206bb) == (0 if decline else len(SOURCES[seed]))
    assert sites.count(0x129ee9) == (0,1,3,0,0)[seed]
    assert sites.count(0x2206c6) == (0,1,1,1,0)[seed]
    assert sites.count(0x129e5b) == (3 if seed==3 else 0)
    return row


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = flock.Xbe(flock.NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest()==flock.NEW_PIN
    names = (active.SOURCE_NATIVE,active.NATIVE,active.CLOCK_NATIVE,pools.AUDIO,pools.AUDIO_RESET,voices.NATIVE,
             'src/campaign/native_campaign_map_timed_audio_retirement_tu15.hpp',
             'src/audio/native_tu15_sound_binding_cache.hpp',
             'src/audio/native_tu15_sound_source_stop.hpp','include/halo2/native_campaign_audio_retirement.hpp',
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
    assert 'detach_controller();' in (ROOT/active.SOURCE_NATIVE).read_text()
    compilers = voices.compare_audio_paths(rows,scratch)
    assert pins() == source
    report = dict(passed=True,original_sha256=flock.NEW_PIN,original_instructions_patched=False,
                  production_binding=True,compilers=compilers,source_sha256=source,
                  linked_source_controller_releases=sum(pc==0x2206bb for row in rows for pc,*_ in row['stores']),
                  side_reference_releases=sum(pc==0x129ee9 for row in rows for pc,*_ in row['stores']),
                  controller_frees=sum(pc==0x16e8fa and at==CONTROLLER for row in rows for pc,at,*_ in row['stores']),
                  original_declines=[row['original_boundary'] for row in rows if row['original_boundary']],
                  ordered_stores=sum(len(row['stores']) for row in rows),owned_scratch=str(scratch),
                  retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    main()
