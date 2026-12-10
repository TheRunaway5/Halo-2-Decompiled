#!/usr/bin/env python3
"""Compare authored extended presentation resource retirement with original TU1.5."""

import argparse
import ctypes
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

from validate_native_campaign_bsp_requests_tu15 import (
    BASE, NEW_DEFAULT, NEW_PIN, NONE, REGISTER_ORDER, ROOT, STACK, STOP,
    OriginalAudioCpu, Xbe, _Code,
)
from validate_native_campaign_map_retirement_tu15 import (
    PRESENTATION_POOL, PRESENTATION_RECORDS, PRESENTATION_VTABLES, PRESENTATION_VTABLE_BYTES,
    REPEATED_STORES, STORES, TABLE, TABLE_BYTES, fp_packet, inputs, xmm,
)

TYPES = ((0x2c1070, 0x4681e8, 0x610), (0x2c10db, 0x468258, 0x630))
CTX = 0x55c870
PRIMARY = 0x55c454
QUEUE = 0x55c4bc
SITES = {**STORES, **{pc: ('rsp',-4,4) for pc in (
    0x23bbcf,0x23bbd0,0x23bbd1,0x23bbfd,0x23bc15,0x23bc1a,0x23bc1d,0x23bc1f,0x23bc20,
    0x234d52,0x237f84,0x237f87,0x149ebb,0x149ebe,0x149ec1,0x235aaf,0x149edb,0x149eeb,0x234d68,
    0x234d5c,0x234d74,0x234d7a,0x234d87,0x234d8b,0x234d8d,0x234d8e,0x235ab7,0x235af6,
    0x236048,0x236058,0x259a21,0x259a2a,
    0x14ac87,0x14ac88,0x14ac8b,0x14ac94,0x14ac9b,0x14aca2,0x14aca5,0x14acf4,
    0x14ad09,0x14ad18,0x14ad23)},
    0x23bbdf: ('rsi',8,4), 0x23bbe7: ('rsi',0xc,4), 0x23bbef: ('rsi',0x30,4),
    0x23bc06: ('rsi',0x34,4), 0x149ed6: ('rcx',0x74,4), 0x149ed9: ('rcx',0,4),
    0x149ee6: ('rcx',0x74,4), 0x149ee9: ('rcx',0,4), 0x149ef0: ('rsi',0,4), 0x234d6c: ('rcx',0x14,4),
    0x235abc: ('rax',8,4), 0x235afb: ('rdx',4,4), 0x235b07: ('rcx',0,4), 0x235b09: ('rax',4,4),
    0x235b0d: ('rax',0,4), 0x235b10: ('rax',8,4), 0x235b18: ('rsi',0,4),
    0x23604b: ('rsi',0x74,4), 0x236052: ('rsi',0,4), 0x259a24: ('rsi',0,4),
    0x14ad3d: (None,0x55c42c,1), 0x14ad4f: ('rax',0,4)}


def advance(cpu, image, decode, current):
    instruction = decode.at(current.rip)
    assert cpu.read(current.rip,instruction.size) == image.read(current.rip,instruction.size)
    cpu.trace(9)
    return cpu.wait_stop()


def run_original(cpu, image, decode, entry, arguments, registers):
    cpu.write(STACK,struct.pack(f'<{len(arguments)+1}I',STOP,*arguments))
    cpu.prepare(entry,STACK,registers)
    current = cpu.registers()
    for _ in range(1000):
        if current.rip == STOP:
            assert current.rsp == STACK+4+len(arguments)*4
            return current.rax
        current = advance(cpu,image,decode,current)
    raise AssertionError((hex(entry),hex(current.rip)))


def initialize_children(cpu, image, decode, root, seed, pool):
    extra = pool+0x5000
    cpu.write(extra,bytes(0x1000))
    borrowed = extra+0x100
    borrowed_sibling = extra+0x300

    def allocate(size):
        result = run_original(cpu,image,decode,0x1a398b,(size,),{})
        assert pool+0x200 <= result-0x10 and result+size <= pool+0x4200
        return result

    def attach(owner, child):
        run_original(cpu,image,decode,0x235535,(),{'rsi':owner,'rax':child})
        assert struct.unpack('<I',cpu.read(child+0x10,4))[0] == owner

    def base_child(address):
        assert run_original(cpu,image,decode,0x259a43,(0x0060+seed,),{'rax':address}) == address
        assert cpu.read(address,4) == struct.pack('<I',0x466890)

    def extended_child():
        ctor,vtable,size = TYPES[seed&1]
        address = allocate(size)
        assert run_original(cpu,image,decode,ctor,(4,4,0x0060+seed),{'rax':address}) == address
        assert cpu.read(address,4) == struct.pack('<I',vtable)
        return address

    base_child(borrowed)
    base_child(borrowed_sibling)
    base = allocate(0x74)
    base_child(base)
    embedded = allocate(0x2b8)
    assert run_original(cpu,image,decode,0x23602a,(0x0060+seed,),{'rsi':embedded}) == embedded
    assert cpu.read(embedded,4) == struct.pack('<I',0x464ad8)
    nested = extended_child()
    owned = (base,embedded,nested)
    for address in owned:
        cpu.write(address+0x6c,b'\1')
    attach(root,borrowed)
    attach(root,borrowed_sibling)
    attach(borrowed,nested)
    attach(root+0x80,base)
    attach(root+0x338,embedded)

    ledger = extra+0x800
    neighbors = [extended_child() for _ in range((0,1,2,1)[seed&3])]
    nodes = list(neighbors)
    nodes.insert((0,0,1,1)[seed&3],root)
    for address in nodes:
        run_original(cpu,image,decode,0x235ad4,(),{'rcx':ledger,'rdx':address+0x5fc})
        assert struct.unpack('<I',cpu.read(address+0x604,4))[0] == ledger
    remaining = [address+0x5fc for address in neighbors]
    return owned,(borrowed,borrowed_sibling),extra,ledger,remaining


def capture(cpu, image, decode, seed, table, vtables, published, populated):
    banks, gp = inputs(table,vtables,image.read(0x46a0d0,4),'presentation-table',seed&3)
    pool = PRESENTATION_POOL
    pool_bytes = bytearray(0x4200)
    struct.pack_into('<III',pool_bytes,0x28,pool+0x200,0x4000,0x4000)
    pool_bytes[0x3c] = seed&1
    cpu.write(pool,bytes(pool_bytes))
    cpu.write(0x52be2c,struct.pack('<I',pool))
    count = 1 if seed == 0 else 3
    target_index = seed-1 if 1 <= seed <= 3 else 0
    selected_indices = (0,2) if seed>=4 else (target_index,)
    attachment = 0x3c if seed&1 and len(selected_indices)==1 else 0x38
    selected_types = (0,1) if len(selected_indices)==2 else (int(attachment==0x3c),)
    chosen_types = dict(zip(selected_indices,selected_types,strict=True))
    resources = []
    for index in range(count):
        init, type_table, size = TYPES[chosen_types.get(index,(seed+index)&1)]
        resource = run_original(cpu,image,decode,0x1a398b,(size,),{})
        assert pool+0x200 <= resource-0x10 and resource+size <= pool+0x4200
        result = run_original(cpu,image,decode,init,(4,4,0x0040+seed),{'rax':resource})
        assert result == resource and cpu.read(resource,4) == struct.pack('<I',type_table)
        resources.append(resource)

    chosen = resources[target_index]
    selected = [resources[index] for index in selected_indices]
    related = next((address for address in resources if address not in selected),0)
    owned_children, borrowed = (), ()
    populated_index = (seed>>1)&1 if len(selected)==2 else 0
    if populated:
        populated_root = selected[populated_index]
        owned_children,borrowed,extra,ledger,remaining = initialize_children(cpu,image,decode,populated_root,seed,pool)
        banks[extra] = cpu.read(extra,0x1000)
    pool_before = bytearray(cpu.read(pool,len(pool_bytes)))
    def resource_word(address,value):
        struct.pack_into('<I',pool_before,address-pool,value)
    for index,resource in enumerate(selected):
        pool_before[resource-pool+0x5f2] = (seed+index)&1
    link = chosen
    if seed in (1,2,3,5,7):
        assert related
        link = related
        if seed in (1,5):
            resource_word(related+0x10,chosen)
        elif seed == 2:
            middle = next(address for address in resources if address not in (chosen,related))
            resource_word(related+0x10,middle)
            resource_word(middle+0x10,chosen)
        elif seed == 3:
            resource_word(related+4,6)
    if seed in (4,6):
        link = 0
    records = bytearray(banks[PRESENTATION_RECORDS])
    start = CTX-PRESENTATION_RECORDS
    owner_slots = ((8,0),(0xc,0),(0x30,chosen),(0x34,link)) if published else (
        (8,chosen),(0xc,0 if seed&1 else chosen),(0x30,chosen),(0x34,link))
    for offset,value in owner_slots:
        struct.pack_into('<I',records,start+offset,value)
    if published:
        primary_slot = (8,0xc,0x30,0x30)[seed&3]
        struct.pack_into('<I',records,PRIMARY-PRESENTATION_RECORDS+primary_slot,chosen)
        if len(selected)==2:
            queue = QUEUE+(seed&3)*0x40
            struct.pack_into('<I',records,queue-PRESENTATION_RECORDS+8,selected[1])
        struct.pack_into('<II',records,0x55ca70-PRESENTATION_RECORDS,chosen,0x3456012f)
        struct.pack_into('<I',records,0x55caf8-PRESENTATION_RECORDS,selected[-1])
    else:
        struct.pack_into('<I',records,start+attachment,selected[0])
        if len(selected)==2:
            struct.pack_into('<I',records,start+0x3c,selected[1])
    banks.update({PRESENTATION_RECORDS:bytes(records), pool:bytes(pool_before), 0x52be2c:struct.pack('<I',pool)})
    for _,address,_ in TYPES:
        raw = image.read(address,0x58)
        methods = struct.unpack('<22I',raw)
        assert [methods[index] for index in (0,2,20,21)] == [0x237f84,0x234d52,0x236bcd,0x19214e]
        banks[address] = raw
    if populated:
        for address,destructor in ((0x464ad8,0x236048),(0x466890,0x259a21)):
            raw = image.read(address,12)
            assert struct.unpack('<III',raw)[::2] == (destructor,0x234d52)
            banks[address] = raw
    for address,value in banks.items():
        cpu.write(address,value)

    cpu.prepare(0x13a7e0,STACK,gp)
    initial = fp_packet(cpu)
    for lane in range(32):
        struct.pack_into('<I',initial,160+lane*4,0x3f300000+seed*32+lane)
    cpu.trace(15,0,ctypes.addressof(initial))
    current = cpu.registers()
    writes, frames, retired, freed_resources = [], [], [], []
    roots, quiesced, child_quiesces, list_detachments = 0, 0, 0, 0
    for _ in range(5000):
        pc = current.rip
        if pc == STOP:
            break
        has_store = pc in SITES and (pc not in REPEATED_STORES or current.rcx)
        if has_store:
            reg, offset, width = SITES[pc]
            address = offset+((getattr(current,reg)&NONE) if reg else 0)
            old = cpu.read(address,width)
        current = advance(cpu,image,decode,current)
        if has_store:
            writes.append([pc,address,old.hex(),cpu.read(address,width).hex()])
        if pc == 0x13a7f8:
            frames.append([[getattr(current,name)&NONE for name in REGISTER_ORDER],current.eflags&0x8c5])
        if pc in (0x23c2f7,0x23c39b,0x14aca5):
            assert current.rip == 0x23bbcf
            retired.append(struct.unpack('<I',cpu.read(current.rsp+4,4))[0])
        if pc in (0x23bc20,0x234d8e):
            assert current.rip == 0x1a39b4
            freed_resources.append(struct.unpack('<I',cpu.read(current.rsp+4,4))[0])
        roots += pc == 0x23bbfd
        quiesced += pc == 0x23bc15
        child_quiesces += pc == 0x234d5c
        list_detachments += pc == 0x235ab7
    assert current.rip == STOP and retired == selected and len(frames) == 1
    assert quiesced == sum((seed+i)&1 for i in range(len(selected)))
    assert sorted(freed_resources) == sorted([*selected,*owned_children])
    if populated:
        assert list_detachments == 1
        assert child_quiesces == (3 if (seed+populated_index)&1 else 0)
        assert struct.unpack('<I',cpu.read(ledger,4))[0] == (remaining[0] if remaining else 0)
        for index,address in enumerate(remaining):
            links = struct.unpack('<III',cpu.read(address,12))
            assert links == (remaining[index-1] if index else 0,
                             remaining[index+1] if index+1<len(remaining) else 0,ledger)
        for address in borrowed:
            assert cpu.read(address,4) == struct.pack('<I',0x466890)
            assert cpu.read(address+0x14,4) == bytes(4)
    reference_clears = sum(pc==0x14ad4f for pc,*_ in writes)
    if published:
        assert reference_clears == 2
        assert cpu.read(0x55ca74,4) == struct.pack('<I',0x3456012f)
    supply = struct.unpack_from('<I',pool_before,0x30)[0]
    freed = sum(struct.unpack_from('<I',pool_before,resource-pool-0x10)[0] for resource in freed_resources)
    assert struct.unpack('<I',cpu.read(pool+0x30,4))[0] == supply + freed
    after = {address:bytearray(initial) for address,initial in banks.items()}
    for pc,address,old,new in writes:
        data = bytes.fromhex(new)
        bank = next(start for start,raw in after.items() if start <= address and address+len(data) <= start+len(raw))
        offset = address-bank
        assert after[bank][offset:offset+len(data)].hex() == old, (seed,hex(pc))
        after[bank][offset:offset+len(data)] = data
    cases = []
    for address,value in banks.items():
        final = cpu.read(address,len(value))
        assert final == after[address], (seed,hex(address),'unobserved original store')
        cases.append(dict(address=address,before=value.hex(),after=final.hex()))
    route = 'published' if published else 'extended'
    shape = 'populated' if populated else 'existing'
    return dict(name=f'{route}-{shape}-presentation-{seed}',phase='map-retirement',banks=cases,pending=None,stack=STACK,mxcsr=0x1f80,
        expected_writes=writes,callback_frames=frames,callback_boundary=0,callback_boundary_site=0,
        initial_registers=[gp[name] for name in REGISTER_ORDER],
        final_registers=[getattr(current,name)&NONE for name in REGISTER_ORDER], final_flags=current.eflags,
        defined_flags=0x8d5,initial_xmm=xmm(initial),final_xmm=xmm(fp_packet(cpu)),
        physically_destroyed=len(selected),physically_released_bytes=freed,root_searches=roots,
        quiesced_resources=quiesced,published=published,published_reference_clears=reference_clears,
        owned_child_releases=len(owned_children),borrowed_children=len(borrowed),
        child_quiesces=child_quiesces,list_detachments=list_detachments,
        inactive_flag_clears=sum(pc==0x14ad3d for pc,*_ in writes))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    parent = 'src/campaign/native_campaign_presentation_retirement_tu15.hpp'
    canonical = 'src/campaign/source_campaign_activation_tu15_generated.cpp'
    derived = scratch/'source_campaign_activation_tu15.cpp'
    specializer = 'tools/specialize_native_operands.py'
    units = ['tests/native_campaign_bsp_requests_tu15_tests.cpp',
        'src/campaign/native_campaign_bsp_player_reset_tu15.cpp',
        'src/campaign/scripting/native_campaign_script_builtins_tu15.cpp',
        'src/campaign/scripting/native_campaign_script_presentation_tu15.cpp',
        'src/physics/native_tu15_object_deletion.cpp','src/physics/native_tu15_object_detachment.cpp']
    names = [*units,canonical,specializer,parent,str(Path(__file__).relative_to(ROOT)),
             'src/campaign/native_campaign_extended_resource_retirement_tu15.hpp',
             'src/campaign/native_campaign_published_resource_retirement_tu15.hpp',
             'src/campaign/native_campaign_map_callbacks_tu15.hpp',
             'src/campaign/native_campaign_map_geometry_retirement_tu15.hpp',
             'src/campaign/native_campaign_map_object_retirement_tu15.hpp',
             'src/campaign/native_campaign_map_rule_retirement_tu15.hpp',
             'src/campaign/native_campaign_map_user_retirement_tu15.hpp',
             'src/campaign/native_campaign_map_retirement_tu15.hpp',
             'src/runtime/native_tu15_memory_pool_release.hpp',
             'tools/validate_native_campaign_map_retirement_tu15.py']
    def pins():
        return {name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in names}
    source = pins()
    parent_source = (ROOT/parent).read_text()
    assert all(f'{entry}(s,retire).run()' in parent_source for entry in
               ('ExtendedResourceRetirement','PublishedResourceRetirement'))
    image = Xbe(NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    table = image.read(TABLE,TABLE_BYTES)
    decode = _Code(image,'.text')
    with OriginalAudioCpu(image,scratch/'extended-present.elf',0x27f,0x1f80,source_bank_bytes=0x40000) as cpu:
        cpu.trace(6,cpu.debug_offset+7*8,0)
        vtables = image.read(PRESENTATION_VTABLES,PRESENTATION_VTABLE_BYTES)
        profiles = [capture(cpu,image,decode,seed,table,vtables,published,populated)
                    for populated in (False,True) for published in (False,True) for seed in range(8)]
    fixtures = scratch/'fixture.json'
    fixtures.write_text(json.dumps(profiles,separators=(',',':')))
    subprocess.run([sys.executable,'-B',specializer,'--source',canonical,'--output',str(derived)],
                   cwd=ROOT,check=True,stdout=subprocess.DEVNULL)
    binding = json.loads(derived.with_suffix('.operands.json').read_text())
    assert 'Native map-retirement' in binding['native_partial_frame_owners']['13a7e0']
    results = {}
    for compiler in ('g++','clang++'):
        output = scratch/compiler
        subprocess.run([compiler,'-std=c++20','-O2','-fno-fast-math','-ffp-contract=off','-frounding-math',
            '-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-Iinclude','-Isrc',
            '-DHALO2_TEST_LINK_MAP_RETIREMENT',*units,str(derived),'-o',str(output)],cwd=ROOT,check=True)
        results[compiler] = subprocess.check_output([str(output),str(fixtures)],text=True).strip()
        print(compiler,results[compiler],flush=True)
    current = pins()
    assert current == source, [name for name in source if source[name] != current[name]]
    args.report.write_text(json.dumps(dict(passed=True,original_sha256=NEW_PIN,
        original_table_sha256=hashlib.sha256(table).hexdigest(),
        original_instructions_patched=False,linked_production_dispatch=True,
        presentation_binding_sha256=hashlib.sha256(parent_source.encode()).hexdigest(),
        specialized_sha256=binding['specialized_sha256'],compilers=results,complete_returns=len(profiles),
        original_resource_releases=sum(row['physically_destroyed'] for row in profiles),
        owned_child_releases=sum(row['owned_child_releases'] for row in profiles),
        borrowed_children=sum(row['borrowed_children'] for row in profiles),
        child_quiesces=sum(row['child_quiesces'] for row in profiles),
        list_detachments=sum(row['list_detachments'] for row in profiles),
        published_resource_releases=sum(row['physically_destroyed'] for row in profiles if row['published']),
        published_reference_clears=sum(row['published_reference_clears'] for row in profiles),
        inactive_flag_clears=sum(row['inactive_flag_clears'] for row in profiles),
        original_resource_bytes_reclaimed=sum(row['physically_released_bytes'] for row in profiles),
        original_parent_chain_searches=sum(row['root_searches'] for row in profiles),
        original_quiesce_calls=sum(row['quiesced_resources'] for row in profiles),
        ordered_stores=sum(len(row['expected_writes']) for row in profiles),source_sha256=source,
        owned_scratch=str(scratch),retained_large_artifacts=[]),indent=2)+'\n')


if __name__ == '__main__':
    main()
