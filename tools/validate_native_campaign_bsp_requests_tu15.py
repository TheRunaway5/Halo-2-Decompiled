#!/usr/bin/env python3
"""Compare native campaign BSP requests against unchanged physical i386 code.

The trigger comparison runs from 150732 through 150829, including 11EBA0
and the nested original 12E360 request. The successful consumer suffix
starts at 12E866 after an admitted switch, with AL set in the entry fixture.
The failed notice runs with AL clear through the call boundary at 12E8E3
and compares the still-pending request.
The resource stage runs from 11E984 to the real 1255C0 call or the
no-load continuation. The failed publication fixture begins at 11EA9B.
Run with tools/run_test.py. The ELF, banks, and binaries are private scratch.
"""

import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

from original_audio_cpu import OriginalAudioCpu
from oracle_smg_firing_1_1 import Xbe, _Code
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN

ROOT = Path(__file__).resolve().parents[1]
BASE = 0x1000000
STACK = BASE + 0xf000
STOP = 0x3000000
GAME, SCENARIO, VOLUMES, TRANSITIONS, CONTEXT, PLAYER = [
    BASE + n for n in (0x100, 0x1400, 0x1800, 0x1a00, 0x1c00, 0x1e00)]
POOL, HEADERS, BODY, ROOT_BODY = [BASE+n for n in (0x2100, 0x2200, 0x2400, 0x2700)]
HUD, VIEWS, CLOCK, TAGS, STRING_DEF, LANGUAGE, STRINGS, POOL_BYTES = [
    BASE+n for n in (0x3000, 0x3800, 0x4c00, 0x4d00, 0x4e00, 0x5000, 0x5400, 0x5800)]
ACTIVE, TARGET = 0x556e03, 0x556e08
SELECTED, BSP_POINTERS = 0x474c24, (0x4ecc18,0x4ecc14,0x4ecc10,0x4ecc0c)
NONE = 0xffffffff
REGISTER_ORDER = ('rax', 'rcx', 'rdx', 'rbx', 'rsp', 'rbp', 'rsi', 'rdi')

# Only public writes in the tested routines. All changed retained bytes are
# also checked against the observed stores before generating the comparison.
STORES = {
    0x1507f0: ('rax', 0xa4, 2), 0x1507f7: ('rax', 0xa6, 2), 0x150800: ('rax', 0xa8, 4),
    0x12e409: (None, TARGET, 2), 0x12e39d: (None, TARGET, 2),
    0x12e414: (None, ACTIVE, 1), 0x12e3a8: (None, ACTIVE, 1),
    0x25acc5: ('rcx', 0, 1), 0x25ac6c: ('rax', 0x82, 1),
    0x32a904: ('rdi', 0, 2), 0x32a91e: ('rdi', 0, 4), 0x32a922: ('rdi', 0, 2),
    0x1425ae: ('rdi', 0x7c, 2), 0x25ab3a: ('rbx', 0, 4),
    0x25ab41: ('rbx', 0x82, 1), 0x25ab48: ('rbx', 0x84, 1), 0x25ab4f: ('rbx', 0x85, 1),
    0x25ab5d: ('rbx', 0x83, 1), 0x25ab63: ('rax', 0, 1),
    0x25ab6a: ('rax', 0x44e, 1), 0x12e8e8: (None, ACTIVE, 1), 0x12e8ef: (None, TARGET, 2),
    0x11e9b6: (None, SELECTED, 2), 0x11ea0d: (None, SELECTED, 2), 0x11ea9b: (None, SELECTED, 2),
}
STORES.update({pc+6*n: (None, address, 4) for pc in (0x11e9bd,0x11e9f5) for n,address in enumerate(BSP_POINTERS)})


def fixture(phase, kind, seed):
    heap = bytearray(0x7000)
    stack = bytearray(0x1300)

    def put(address, value, width=4):
        heap[address-BASE:address-BASE+width] = int(value).to_bytes(width, 'little')

    def floats(address, *numbers):
        heap[address-BASE:address-BASE+4*len(numbers)] = struct.pack(f'<{len(numbers)}f', *numbers)

    current = 1
    target = 2 if kind not in ('same-active', 'same-inactive') else current
    if kind == 'negative':
        target = -1
    elif kind == 'past-end':
        target = 4
    if phase=='stage':
        current,target={
            'different':(1,2), 'from-none':(0xffff,2), 'to-none':(1,0xffff),
            'neither':(0xffff,0xffff), 'same':(2,2), 'zero-target':(1,0),
        }[kind]
    elif phase=='resource-failure':
        current,target=seed,seed
    active = phase in ('complete','failed-notice','stage','resource-failure') or kind == 'same-active'
    cells = [
        (0x4f3218, GAME, 4), (0x4ecc20, SCENARIO, 4), (SELECTED, current, 2),
        (0x4ecbd0, POOL, 4), (0x4f54f0, CONTEXT, 4), (ACTIVE, int(active), 1),
        (TARGET, 3 if active else 0xffff, 2), (0x50eecc, VIEWS, 4), (0x51df54, CLOCK, 4),
        (0x51df94, 0 if kind == 'no-hud' else HUD, 4), (0x48c750, 0, 4),
        (0x4f0414, TAGS, 4), (0x4ecc1c, LANGUAGE, 4),
    ]
    cells.extend((address,0x1a2b2000+seed*0x100+4*n,4) for n,address in enumerate(BSP_POINTERS))
    put(GAME+8,0 if kind=='noncampaign' else 1)
    put(SCENARIO+0x210,4)
    put(SCENARIO+0x214,TRANSITIONS+0x200)
    put(CONTEXT+0xa4,0xa2a4,2)
    put(CONTEXT+0xa6,0xa6a8,2)
    put(CONTEXT+0xa8,0x87650003)
    player_datum = 0xd4830002
    for slot in range(4):
        put(CONTEXT+0xc+slot*4,player_datum if kind!='no-local' and slot==seed else NONE)
    put(PLAYER+0x2c,NONE if kind=='no-unit' else 0xf9280003)
    put(POOL+0x44,HEADERS)
    put(HEADERS+3*12+8,BODY)
    put(HEADERS+4*12+8,ROOT_BODY)
    put(BODY+0x14,0x98f40004)
    put(ROOT_BODY+0x14,NONE)
    put(ROOT_BODY+4,0x40000 if kind=='parent-suppressed' else 0x80000)
    x = 20.0 if kind=='outside' else 2.0 if kind=='face' else 2.75
    floats(BODY+0x30,x,3.0,4.0)
    # The top object's center lies outside, while the player's own unit
    # center lies inside unless the case explicitly moves it to a face.
    floats(ROOT_BODY+0x30,333.0,333.0,333.0)
    put(SCENARIO+0x108,2)
    put(SCENARIO+0x10c,VOLUMES)
    for trigger in range(2):
        row=VOLUMES+trigger*0x44
        put(row+4,0xffff,2)
        floats(row+0xc,1,0,0)
        floats(row+0x18,0,0,1)
        floats(row+0x24,2,2,2)
        floats(row+0x30,3,5,5)
    put(SCENARIO+0x134,TRANSITIONS)
    rows=[] if kind=='no-rows' else [(0,3 if kind=='other-bsp' else current,2)]
    if kind in ('two-matches','trigger-cancels'):
        rows.append((1,current,3 if kind=='two-matches' else current))
    if kind=='invalid-destination':
        rows=[(0,current,-2)]
    put(SCENARIO+0x130,len(rows))
    for n,(volume,source,destination) in enumerate(rows):
        for k,value in enumerate((volume,source,destination)):
            put(TRANSITIONS+n*0xe+k*2,value&0xffff,2)

    for slot in range(4):
        for row in range(4):
            message=VIEWS+slot*0x4e0+row*0x88
            heap[message-BASE:message-BASE+0x88]=bytes([0x77])*0x88
        put(VIEWS+slot*0x4e0+0x44e,0x9,1)
    put(VIEWS+0x1385,0xff if seed==3 else 5+seed,1)
    put(CLOCK+8,0x10203040+seed)
    put(HUD+0x3fc,NONE if kind=='no-tag' else 0x98ab0003)
    put(TAGS+3*16+8,STRING_DEF)
    put(STRING_DEF+0x10,0,2)
    put(STRING_DEF+0x12,2,2)
    locale = LANGUAGE+0xe*0x1c
    put(locale,STRINGS)
    put(locale+4,POOL_BYTES)
    put(locale+8,2)
    put(locale+0x18,0 if kind=='no-locale-data' else 1,1)
    texts=(b'',b'BSP change') if kind=='empty-text' else (
        'Loading é…'.encode()+b'\xf0\x9f\x8c\x80',
        b'Loaded' if kind!='long-text' else b'Z'*270)
    text_offset=0
    for k,(id,text) in enumerate(zip((0x110006a2,0x0f0006a3),texts)):
        put(STRINGS+8*k,id)
        put(STRINGS+8*k+4,text_offset)
        contents=text+b'\0'
        heap[POOL_BYTES-BASE+text_offset:POOL_BYTES-BASE+text_offset+len(contents)]=contents
        text_offset+=len(contents)
    if kind=='long-text':
        # Force the longer string on both request and successful completion.
        put(STRINGS+4,len(texts[0])+1)

    sp_offset=0x1000
    struct.pack_into('<I',stack,sp_offset+(0x204 if phase in ('complete','failed-notice') else 0),STOP)
    struct.pack_into('<II',stack,sp_offset+0x10,0xaabbccdd,0x10203344)
    struct.pack_into('<I',stack,sp_offset+0x1c,player_datum)
    entry=0x150732 if phase=='trigger' else 0x12e360 if phase=='queue' else 0x12e866
    regs=dict(zip(REGISTER_ORDER,(1 if phase=='complete' else target&NONE,0xabcd4567,0x13572468,
        0x92929292,STACK,player_datum,PLAYER,0xbfa4e57e),strict=True))
    stop=0x150829 if phase=='trigger' else STOP
    if phase=='failed-notice':
        stop=0x12e8e3
        regs['rax']=0
    if phase=='stage':
        # The old resource owner and its mount are outside this range.
        # Flag 0 skips the resource-I/O call but enters the same clear path.
        entry,stop=0x11e984,0x11ea6e if current==target or target==0xffff else 0x11ea14
        stack[sp_offset+0x18]=0
        regs.update(rcx=0xa1b20000|current,rbp=target,rdi=0)
    elif phase=='resource-failure':
        entry,stop=0x11ea9b,0x11ea7a
    regions={BASE:bytes(heap),STACK-0x1000:bytes(stack)}
    regions.update((p,int(v).to_bytes(w,'little')) for p,v,w in cells)
    return entry,stop,target,regs,regions


def captured(cpu, image, code, phase, kind, seed):
    entry,stop,target,regs,regions=fixture(phase,kind,seed)
    for p,data in regions.items():
        cpu.write(p,data)
    mxcsr=0x1f80 | (seed<<13)
    cpu.mxcsr=mxcsr
    cpu.prepare(entry,STACK,regs)
    current=cpu.registers()
    writes=[]
    sites=Counter()
    while current.rip!=stop:
        pc=current.rip
        ins=code.at(pc)
        assert ins and cpu.read(pc,ins.size)==image.read(pc,ins.size),(phase,kind,hex(pc))
        sites[pc]+=1
        assert sites.total()<=15000,(phase,kind,'source instruction budget exhausted')
        store=STORES.get(pc)
        if store and (pc not in (0x32a91e,0x32a922) or current.rcx):
            reg,offset,width=store
            address=offset+(getattr(current,reg)&NONE if reg else 0)
            if STACK-0x1000<=address<STACK+0x300:
                store=None
            elif any(p<=address and address+width<=p+len(b) for p,b in regions.items()):
                before=cpu.read(address,width)
            else:
                raise ValueError((phase,kind,hex(pc),'store outside retained fixture'))
        else:
            store=None
        cpu.trace(9)
        current=cpu.wait_stop()
        if store:
            writes.append([pc,address,before.hex(),cpu.read(address,width).hex()])
    stores_after={p:bytearray(data) for p,data in regions.items()}
    for pc,addr,pre,data in writes:
        old,new=bytes.fromhex(pre),bytes.fromhex(data)
        key=next(k for k,b in regions.items() if k<=addr and addr+len(new)<=k+len(b))
        off=addr-key
        assert stores_after[key][off:off+len(new)]==old,(phase,kind,hex(pc),hex(addr),pre,data)
        stores_after[key][off:off+len(new)]=new
    banks=[]
    for p,data in sorted(regions.items()):
        before=dict(address=p,before=data.hex())
        if p!=STACK-0x1000:
            after=cpu.read(p,len(data))
            assert after==stores_after[p],(phase,kind,hex(p),'untracked original store')
            before['after']=after.hex()
        banks.append(before)
    pending=int.from_bytes(cpu.read(TARGET,2),'little',signed=True) if cpu.read(ACTIVE,1)[0] else None
    if stop==0x11ea14:
        assert current.rax==TRANSITIONS+0x200+target*0x44
    expected_flags=0x8c5  # TEST leaves AF undefined on the two early exits.
    if sites[0x15081d]:
        expected_flags|=0x10
    return dict(name=f'{phase}-{kind}-{seed}',phase=phase,target=target,banks=banks,
                expected_writes=writes,pending=pending,stack=STACK,mxcsr=mxcsr,
                original_instructions=sites.total(),point_tests=sites[0x11eba0],
                initial_registers=[regs[k] for k in REGISTER_ORDER],
                final_registers=[getattr(current,k)&NONE for k in REGISTER_ORDER],
                final_flags=current.eflags,defined_flags=expected_flags,
                scenario_frame_word=int.from_bytes(cpu.read(STACK+0x10,4),'little'))


def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--report',type=Path,required=True)
    args=cli.parse_args()
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    image=Xbe(NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest()==NEW_PIN
    code=_Code(image,'.text')
    groups={
        'trigger': ('one-match','no-unit','parent-suppressed','no-rows','other-bsp','outside',
                    'face','two-matches','trigger-cancels','invalid-destination'),
        'queue': ('new','same-active','same-inactive','negative','past-end','no-hud','no-local',
                  'no-tag','no-locale-data','empty-text','long-text','noncampaign'),
        'complete': ('normal','no-hud','no-local','no-tag','no-locale-data','long-text','noncampaign'),
        'failed-notice': ('normal','no-hud','no-local','no-tag','no-locale-data','long-text','noncampaign'),
        'stage': ('different','from-none','to-none','neither','same','zero-target'),
        'resource-failure': ('resource-rejected',),
    }
    with OriginalAudioCpu(image,scratch/'bsp-request.elf',0x27f,0x1f80) as cpu:
        cpu.trace(6,cpu.debug_offset+7*8,0)
        fixtures=[captured(cpu,image,code,phase,kind,seed)
                  for phase,kinds in groups.items() for kind in kinds for seed in range(4)]
    fixture_path=scratch/'fixtures.json'
    fixture_path.write_text(json.dumps(fixtures,separators=(',',':')))
    units=(
        'tests/native_campaign_bsp_requests_tu15_tests.cpp',
        'src/campaign/native_campaign_bsp_player_reset_tu15.cpp',
        'src/campaign/scripting/native_campaign_script_builtins_tu15.cpp',
        'src/campaign/scripting/native_campaign_script_presentation_tu15.cpp',
    )
    pins=(*units,'tools/validate_native_campaign_bsp_requests_tu15.py',
        'src/campaign/native_campaign_bsp_trigger_tu15.hpp',
        'include/halo2/native_campaign_bsp_request_tu15.hpp')
    def hashes():
        return {file:hashlib.sha256((ROOT/file).read_bytes()).hexdigest() for file in pins}
    inputs=hashes()
    results={}
    for compiler in ('g++','clang++'):
        binary=scratch/compiler
        sanitizer=['-fsanitize=address,undefined','-fno-omit-frame-pointer'] if compiler=='clang++' else []
        subprocess.run([compiler,*sanitizer,'-std=c++20','-O2','-fno-fast-math','-ffp-contract=off','-frounding-math',
            '-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-Iinclude','-Isrc',*units,'-o',str(binary)],
            cwd=ROOT,check=True)
        result=subprocess.check_output([str(binary),str(fixture_path)],text=True)
        results[compiler]=result.strip()
        print(compiler,result.strip(),flush=True)
    assert hashes()==inputs
    args.report.write_text(json.dumps(dict(passed=True,original_sha256=NEW_PIN,
        cases=Counter(row['phase'] for row in fixtures),compilers=results,
        original_instructions=sum(row['original_instructions'] for row in fixtures),
        retained_ordered_stores=sum(len(row['expected_writes']) for row in fixtures),
        actual_trigger_calls=sum(row['point_tests'] for row in fixtures),
        original_instructions_patched=False,successful_consumer_starts_at='12E866',
        failed_notice_stops_at='12E8E3',
        resource_call_entry='11EA14',failed_resource_starts_at='11EA9B',
        test_scope=__doc__,source_sha256=inputs,owned_scratch=str(scratch),
        retained_large_artifacts=[]),indent=2)+'\n')


if __name__=='__main__':
    main()
