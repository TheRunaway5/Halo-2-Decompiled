#!/usr/bin/env python3
"""Compare the native BA7E0 attachment and partition closure to unchanged i386."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import struct

from generate_physics_live_support_tu15 import complete_body
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import Xbe, _Code
from validate_native_attachment_spatial_detachment_tu15 import (
    U, INNER, OUTER, LIGHTPOOL, OBJECTPOOL, HEADERS, LIGHTS, HEADS, HEAD, OBJECT,
    KEY, state,
)
from validate_native_observed_partition_removal import DATUM_PIN, DRIVER, IMAGE
from validate_native_stack_probe_observed_tu15 import compare, run
from validate_native_tu15_crt_divide import PROFILES, RETURN, fixture


ENTRY = 0xba7e0
PLACEMENT_ENTRY = 0xc3750
NONE = 0xffffffff
SOURCE = {
    ENTRY: (37, 'd6783454db524420f092ce80b355398dc1e9fe72a022ab480bcc345d7bc3c4d2'),
    0xc0f60: (97, 'e05ab562749961f4c1564444ed66d286404f5b17782bb4c2c62e442dc3a2729f'),
    0xbbd10: (19, '7d89e125cad48f3f9d627476f885f4088bbbcd8b81009142946e497f2d8a3fcf'),
    0xc5250: (20, 'cbfc427dc1302041f4f35e18d10bb516076ac6fc0a84a44fe372c959178357ce'),
    PLACEMENT_ENTRY: (73, 'b0c25f369826538ef28784bcf246026a6e9c947257e0757ab0fc65f44379cc6a'),
    0x1d30f0: (50, IMAGE['tu15'][2]),
    0x16e8a0: (62, DATUM_PIN),
}
HEADERS_TO_HASH = tuple(Path(name) for name in (
    'src/physics/runtime/native_tu15_object_disconnect.hpp',
    'src/physics/runtime/native_tu15_object_disconnect_systems.hpp',
    'src/physics/runtime/native_tu15_object_subtree.hpp',
    'src/rendering/native_observed_object_hierarchy_root.hpp',
    'src/physics/runtime/native_tu15_partition_unlink.hpp',
    'src/physics/runtime/native_tu15_object_partition_detach.hpp',
    'src/physics/runtime/native_tu15_object_partition_detach_systems.hpp',
    'src/physics/runtime/native_observed_partition_removal.hpp',
    'src/physics/runtime/native_observed_datum_delete.hpp',
    DRIVER,
))


def corpus():
    rng = random.Random(ENTRY)
    index = 0
    for marked in (False, True):
        for scene in ('empty', 'plain', 'nodes', 'missing', 'blocked_header', 'blocked_object',
                      'ancestor', 'nested', 'ready_child_blocked', 'placement'):
            for variant in range(4):
                length = 0 if scene == 'empty' else (1 if variant & 1 else 3)
                clear = scene in ('nodes', 'nested', 'ready_child_blocked')
                flags = 2 if variant & 1 else 10
                layout = state(flags=flags, length=length, outer_stride=12+(variant&1),
                               inner_stride=24-(variant&1), debug=8 if variant & 2 else 0,
                               kind='missing' if scene=='missing' else 'middle')
                # Populate independent light and object pools. One key in the
                # shared input names the object, the other names the light.
                shift = 0x100000
                bank = bytearray(0x8000)
                light_bank = bytearray(0x8000)
                for offset, value in layout:
                    struct.pack_into('<I', bank, offset, value)
                    value = value+shift if U <= value < U+len(bank) else value
                    struct.pack_into('<I', light_bank, offset, value)

                def put(address, value, width=4):
                    bank[address-U:address-U+width] = value.to_bytes(width, 'little')

                child, grandchild, peer = OBJECT+0x200, OBJECT+0x400, OBJECT+0x600
                for object_index, address in enumerate((OBJECT, child, grandchild, peer), start=2):
                    put(HEADERS+12*object_index+2, 0x40, 1)
                    put(HEADERS+12*object_index+8, address)
                    for offset in (0xc,0x10,0x14):
                        put(address+offset,NONE)
                    put(address+4,0)
                object_flags = 0x100 | (0x200 if marked else 0) | (0x10 if clear else 0)
                if scene=='blocked_header':
                    put(HEADERS+12*2+2, 0x50, 1)
                elif scene=='blocked_object':
                    object_flags |= 1
                elif scene=='ancestor':
                    put(OBJECT+0x14,KEY+1)
                    put(child+0x14,KEY+2)
                    put(grandchild+4,variant&1)
                elif scene in ('nested','ready_child_blocked'):
                    put(OBJECT+0x10,KEY+1)
                    put(child+0x14,KEY)
                    put(child+0xc,KEY+2)
                    put(grandchild+0x14,KEY)
                    put(grandchild+0x10,KEY+3)
                    put(peer+0x14,KEY+2)
                    put(child+4,1 if scene=='ready_child_blocked' else 0)
                elif scene=='placement':
                    object_flags |= 0x40
                    active_bits = U+0x6500
                    for address,value in ((LIGHTPOOL+0x24,0x110),(LIGHTPOOL+0x38,5),
                                          (LIGHTPOOL+0x48,active_bits+shift),(active_bits,0 if variant==0 else 6),
                                          (LIGHTS+0x110+0x58,KEY+1),(LIGHTS+2*0x110+0x58,KEY),
                                          (LIGHTS+2*0x110,(0xa if variant>=2 else 0x8)<<16|0x1234)):
                        struct.pack_into('<I',light_bank,address-U,value)
                put(OBJECT+4,object_flags)
                put(OBJECT+0x60,struct.unpack_from('<I',bank,HEAD-U)[0])
                put(OBJECT+0x11c,24 if clear else 0,2)
                put(OBJECT+0x11e,0x150,2)
                for node,(attached, light) in enumerate(((1,KEY),(0,NONE),(0,KEY))):
                    put(OBJECT+0x150+8*node,attached,1)
                    put(OBJECT+0x154+8*node,light)

                row = fixture(index,ENTRY,0,0)
                index += 1
                row.update(canonical_entry=ENTRY,name=f'{marked}-{scene}-{variant}')
                row['entry_abi']['eflags'] &= ~0x400
                sp = row['entry_abi']['gp'][4]
                stack = rng.randbytes(256) + struct.pack('<II',RETURN,KEY)
                object_partition=(HEADS,INNER,OUTER)
                light_partition=(HEADS+shift,INNER+shift,OUTER+shift)
                global_partitions=((*light_partition,*object_partition) if marked else
                                   (*object_partition,*light_partition))
                row['initial_banks']=[dict(address=address,hex=data.hex()) for address,data in (
                    (sp-256,stack), (U,bank), (U+shift,light_bank),
                    (0x4eaba4,struct.pack('<6I',*global_partitions)),
                    (0x4ecbd0,struct.pack('<6I',OBJECTPOOL,0,0,LIGHTPOOL+shift,*light_partition[:2])),
                    (0x4ecbe8,struct.pack('<I',light_partition[2])),
                )]
                yield row
                if scene=='placement':
                    yield dict(row,id=index,name=row['name']+'-entry-stop',exit_entry=PLACEMENT_ENTRY)
                    index += 1


HARNESS = '''
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_object_disconnect.hpp"
#include "physics/runtime/native_tu15_object_subtree.hpp"
#include "rendering/native_observed_object_hierarchy_root.hpp"
#include "physics/runtime/native_tu15_partition_unlink.hpp"
#include "physics/runtime/native_tu15_object_partition_detach.hpp"
#include "physics/runtime/native_observed_partition_removal.hpp"
#include "physics/runtime/native_observed_datum_delete.hpp"

namespace halo2 {
namespace {
using namespace physics_world_runtime_detail;
using namespace physics_step_detail;
constexpr bool literal = HALO2_TEST_LITERAL_CALLBACKS;
constexpr auto image = SourcePhysicsContactImage::TitleUpdate15;

void remove(WorldState &state) {
    native_observed_partition_removal::remove<literal, image>(state,
        [](WorldState &active, unsigned target, unsigned site) {
            if (target != 0x16e8a0u || (site != 0x1d3121u && site != 0x1d3160u))
                throw std::logic_error("Unexpected datum call from native partition removal");
            native_observed_datum_delete::erase<literal, image>(active);
        });
}

void refresh(WorldState &state) {
    native_object_subtree_detail::run_observed_attachment_refresh<literal>(state,
        [](WorldState &active) { native_observed_object_hierarchy_root::run<literal>(active); },
        [](WorldState &active) { native_partition_unlink_detail::run_observed<literal>(active, remove); },
        [](WorldState &) { throw std::logic_error("Unexpected reconnect from object disconnect"); },
        [](WorldState &active) {
            native_object_partition_detach_detail::run_observed<literal>(active, remove,
                [](WorldState &) { throw std::logic_error("Unexpected placement cleanup from object disconnect"); });
        }, refresh);
}
}

void test_run_title_object_disconnect(SourcePhysicsContactMemory &memory,
    SourcePhysicsContactRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsContactRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observer) {
    FpScope scope(fp);
    WorldState state{memory,observer,services,image};
    state.load(abi);
    try { native_object_disconnect_detail::run_observed<literal>(state, refresh, remove); }
    catch (...) { abi=state.save(); throw; }
    abi=state.save();
}
}
'''


def compile_link(scratch, mode):
    source = scratch/f'host-{mode}.cpp'
    source.write_text(HARNESS)
    exe = scratch/f'host-{mode}'
    literal = mode=='literal'
    command = ['clang++' if literal else 'g++','-std=c++20','-O2','-fno-fast-math','-ffp-contract=off',
               '-frounding-math','-Iinclude','-Isrc','-Itests','-DHALO2_TEST_OBSERVED_OBJECT_DISCONNECT',
               f'-DHALO2_TEST_LITERAL_CALLBACKS={int(literal)}',DRIVER,source,'-o',exe]
    if literal:
        command += ['-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer']
    run(command,timeout=200)
    return exe


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    args=parser.parse_args()
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    file_hashes=lambda: {str(name):sha256(name.read_bytes()).hexdigest() for name in (*HEADERS_TO_HASH,Path(__file__))}
    pins=file_hashes()
    report=dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[],source_sha256=pins)
    try:
        original_path,pin,*_=PROFILES['tu15']
        assert sha256(original_path.read_bytes()).hexdigest()==pin
        code=_Code(Xbe(original_path),'.text')
        sites={}
        for entry,(count,digest) in SOURCE.items():
            instructions=[code.at(pc) for pc in sorted(complete_body(code,entry).code)]
            assert len(instructions)==count and sha256(b''.join(bytes(i.bytes) for i in instructions)).hexdigest()==digest
            sites.update((i.address,i.mnemonic) for i in instructions)
        paired=dict(entries={f'{ENTRY:x}':ENTRY},address_map={},instruction_map={f'{site:x}':site for site in sites})

        with ThreadPoolExecutor(2) as pool:
            compilers={mode:pool.submit(compile_link,scratch,mode) for mode in ('raw','literal')}
            full=list(corpus())
            normal=execute(dict(image='1.5',cases=full),paired,scratch/'returns')
            prefixes={}
            for request,oracle in zip(full,normal['cases'],strict=True):
                for site in oracle['instructions']:
                    if site not in prefixes:
                        prefixes[site]=dict(request,id=100+len(prefixes),exit_entry=site)
            assert set(prefixes)&set(complete_body(code,ENTRY).code)==set(complete_body(code,ENTRY).code)
            boundary=execute(dict(image='1.5',cases=list(prefixes.values())),paired,scratch/'prefixes')
            returns=[row for row in full if row['exit_entry']==RETURN]
            requests=[*full,*prefixes.values(),*(dict(row,mode='quiet') for row in returns)]
            expected=[*normal['cases'],*boundary['cases'],*(row for row in normal['cases'] if row['exit_entry']==RETURN)]
            batch=scratch/'requests.json'
            batch.write_text(json.dumps(requests,separators=(',',':')))
            counts={}
            for mode,exe in compilers.items():
                actual=json.loads(run([exe.result(),'tu15','object-disconnect',batch],timeout=300))
                for request,have,want in zip(requests,actual,expected,strict=True):
                    tag=mode,request['name'],hex(request['exit_entry'])
                    quiet=request.get('mode')=='quiet'
                    if not quiet:
                        assert have['instructions']==want['instructions'],(tag,'instruction stream',have['instructions'],want['instructions'])
                    undefined=0
                    for site in want['instructions']:
                        mnemonic=sites[site]
                        if mnemonic in ('and','or','xor','test'): undefined=0x10
                        elif mnemonic in ('shr','sar','shl'): undefined=0x810
                        elif mnemonic=='imul': undefined=0xd4
                        elif mnemonic in ('cmp','sub','add','inc','dec'): undefined=0
                    if undefined:
                        have['eflags'] &= ~undefined
                        want=dict(want,exit={**want['exit'],'eflags':want['exit']['eflags']&~undefined})
                    compare(have,want,'no-store-observer' if quiet else 'full',tag)
                counts[mode]=len(actual)
        assert pins==file_hashes()
        report.update(passed=True,original_xbe_sha256=pin,original_instruction_patches=[],
                      source_bodies={f'{e:x}':dict(sites=n,sha256=p) for e,(n,p) in SOURCE.items()},
                      visited_each_owner={f'{e:x}':len(set(prefixes)&set(complete_body(code,e).code)) for e in SOURCE},
                      observer_comparisons=counts,returns=len(returns),prefixes=len(prefixes),
                      placement_entry_stops=len(full)-len(returns),harness_sha256=sha256(HARNESS.encode()).hexdigest(),
                      scope='Scoped native adapters. Both partitions, original calls through real datum deletion, complete returns including C3750 placement scans and exact child entry ABI.')
    except BaseException as error:
        report['error']=repr(error)
        raise
    finally:
        args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
