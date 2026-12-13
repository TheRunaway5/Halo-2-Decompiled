#!/usr/bin/env python3
"""Compare both observed sphere-tree parent ABI and its child to original i386."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import re
import struct

from generate_physics_live_support_tu15 import complete_body
from build_launcher_engine import freeze_source, source_hashes
from native_bsp_contact_visit_replacements import digest, owner_body
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import Xbe, _Code
from validate_native_observed_partition_removal import DRIVER
from validate_native_observed_partition_removal import configure
from validate_native_stack_probe_observed_tu15 import compare, run
from validate_native_tu15_crt_divide import PROFILES, RETURN, fixture
from validate_native_tu15_segment_sphere_production import PROVIDERS as SEGMENT_PROVIDERS, link as link_segment
from validate_native_mappack_segment_sphere import prove_image as verify_segment


ROOT = Path(__file__).resolve().parents[1]
HEADER = 'src/physics/runtime/native_bsp_contact_tree.hpp'
DATA = 0x61000000
WALK, BSP, NODES, PLANES, LEAVES, REFERENCES, PROJECTED, CENTER, OUT = (
    DATA+offset for offset in (0x100,0x400,0x500,0x1800,0x1900,0x1950,0x1a00,0x1b00,0x2000))
OWNERS = {
    'tu15': (0x1e6150,0x1e64d0,0x1e6570,0x44ac8c,'WorldState',
        'src/physics/physics_live_support_tu15_generated.cpp',
        'f132f5f95d82c0a1e03d854e0281bbaec11c452b08b62b6425e1bc82f32abeb6',
        '5799ce713f0eb0771f11bc2d7359cfd1fc717e18298416b6bc30ddc0d63202d4'),
    'mappack11': (0x1e1890,0x1e1c10,0x1e1cb0,0x4471e4,'State',
        'src/gameplay/units/death_startup_runtime_generated.cpp',
        '01e736f009de019531c3c6009b1468d76575079dddfe1431eb3eb4fd7a03d3df',
        '9b91eda1e148a63d09e4d4590328374235eafb85b45bfc1e29ed6353da3bc28c'),
}


HARNESS = '''
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_bsp_contact_tree.hpp"
#include "physics/runtime/native_tu15_observed_segment_sphere.hpp"

namespace halo2 {
namespace {
using namespace physics_world_runtime_detail;
using namespace physics_step_detail;
using namespace native_bsp_contact_visit_detail;

template<bool Literal, SourcePhysicsContactImage Image>
void visit(WorldState &state) {
    visit_sphere_tree<Literal,Image>(state,[](WorldState &active) {
        visit_projected_tree<Literal,Image>(active,[](WorldState &leaf) {
            native_bsp_contact_visit_detail::visit<Literal,Image>(leaf,[](WorldState &segment, auto, auto) {
                native_tu15_observed_segment_sphere::test<ImageLayout<Image>::intersects,Literal>(segment);
            });
        });
    });
}
}

void test_run_bsp_sphere_tree(M &memory, SourcePhysicsContactRuntimeAbi &abi,
    SourcePhysicsContactImage image, FP fp, const SourcePhysicsContactRuntimeServices &services, const O &observer) {
    FpScope scope(fp);
    WorldState state{memory,observer,services,image};
    state.load(abi);
    try {
        if (image==tu15) visit<HALO2_TEST_LITERAL_CALLBACKS,tu15>(state);
        else visit<false,map_pack>(state);
    } catch (...) { abi=state.save(); throw; }
    abi=state.save();
}
}
'''

PROVIDERS = {
    'title': (OWNERS['tu15'][5].removeprefix('src/'),'1e6150','source_run_physics_live_support_tu15'),
    'fixed': (OWNERS['mappack11'][5].removeprefix('src/'),'1e1890','source_run_death_startup_bodies_1_1'),
}
TREE_RECEIPT = 'native_bsp_sphere_tree_entries'
SEGMENT_RECEIPT = 'native_tu15_segment_sphere_entries'
SPATIAL_COMPANIONS = {'145070':'native_observed_point_transform_entries',
                      'bc330':'native_observed_root_location_entries'}


def configured_harness(source, aliases):
    replacements={}
    for image,label in (('tu15','title'),('mappack11','fixed')):
        parent,branch,leaf,_,_,_,_,_=OWNERS[image]
        text=aliases[label].read_text()
        functions=[]
        for entry in (parent,branch,leaf):
            match=re.search(rf'^(?:\[\[gnu::noinline\]\] )?static void run_{entry:x}\((?:State|WorldState) &s\) \{{.*?^}}',
                            text,re.M|re.S)
            assert match and 'native_bsp_contact_visit_detail::' in match[0]
            body=match[0].replace('(State &s)','(WorldState &s)')
            if entry==leaf:
                segment=0x120fa0 if image=='tu15' else 0x11fd00
                direct=f'run_{segment:x}(active);' if image=='tu15' else 'dispatch(active, target, site, false);'
                assert body.count(direct)==1
                body=body.replace(direct,f'native_tu15_observed_segment_sphere::test<0x{segment:x}u, '
                    f'{"true" if "visit<true" in body else "false"}>(active);')
            functions.insert(0,body)
        replacements[image]=f'namespace {label} {{\n'+'\n'.join(functions)+'\n}\n'
    begin=HARNESS.index('template<bool Literal, SourcePhysicsContactImage Image>')
    end=HARNESS.index('}\n\nvoid test_run_bsp_sphere_tree',begin)
    body=HARNESS[:begin]+''.join(replacements.values())+HARNESS[end:]
    return body.replace('visit<HALO2_TEST_LITERAL_CALLBACKS,tu15>(state);','title::run_1e6150(state);').replace(
        'visit<false,map_pack>(state);','fixed::run_1e1890(state);')


def compile_link(scratch, mode, root=ROOT, aliases=None):
    source=scratch/f'host-{mode}.cpp'
    source.write_text(configured_harness(root,aliases) if aliases else HARNESS)
    exe = scratch/f'host-{mode}'
    literal=mode in ('literal','selected')
    command=['clang++' if literal else 'g++','-std=c++20','-O2','-fno-fast-math','-ffp-contract=off',
             '-frounding-math','-I'+str(root/'include'),'-I'+str(root/'src'),'-I'+str(root/'tests'),
             '-DHALO2_TEST_OBSERVED_BSP_TREE',f'-DHALO2_TEST_LITERAL_CALLBACKS={int(literal)}',root/DRIVER,source,'-o',exe]
    if literal:
        command += ['-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer']
    run(command,timeout=230)
    return exe


def corpus(entry,axis_table,original):
    rng=random.Random(0x1e6150)
    scenes=(
        ('nil',dict(root=-1)), ('leaf_no_references',dict(root=-0x800000,refs=0)),
        ('leaf_no_plane',dict(root=-0x800000)), ('leaf_unmatched',dict(root=-0x800000,depth=2,stacked=(1,2))),
        ('leaf_full',dict(root=-0x800000,refs=0,count=256)),
        ('leaf_stop',dict(root=-0x800000,stop=1)),
        ('front_nil',dict(children=(-1,-0x800000),center=(-1,0,0))),
        ('back_nil',dict(children=(-0x800000,-1),center=(1,0,0))),
        ('prefetch_front_node',dict(children=(1,-0x800000),center=(-1,0,0))),
        ('prefetch_back_node',dict(children=(-0x800000,1),center=(1,0,0))),
        ('front_equal',dict(center=(-0.25,0,0))), ('back_equal',dict(center=(0.25,0,0))),
        ('straddle',dict()), ('multi_plane_reference',dict(refs=3)),
        ('axis_y',dict(plane=(0,1,0))), ('axis_z',dict(plane=(0,0,1))),
        ('axis_z_less_than_x',dict(plane=(3,1,2))), ('axis_tie',dict(plane=(-1,1,-1))),
        ('signed_zero',dict(plane=(-0.0,0.0,-0.0),center=(0,-0.0,0))),
        ('nan_plane',dict(root=-0x800000,depth=1,stacked=(-0x8000,),plane=(0,float('nan'),1))),
        ('denormal_plane',dict(plane=(1e-42,0,0))), ('nan_radius',dict(radius=float('nan'))),
        ('negative_radius',dict(radius=-0.25)), ('stop_after_first',dict(depth=128)),
        ('first_leaf_with_preresult',dict(depth=128,children=(-1,-0x800000),count=1)),
        ('stop_after_second',dict(depth=127,children=(-1,1),deep=True,no_leaf_references=True)),
        ('overwrite_projected_slots',dict(depth=129,children=(-1,1),deep=True,no_leaf_references=True)),
        ('stop_without_leaf',dict(depth=128,children=(-1,-1))),
        ('surface_entry',dict(surface=True)),
    )
    idx=0
    for name, options in scenes:
        for variant in range(3):
            data=bytearray(rng.randbytes(0x6000))

            def pack(address, fmt, *values):
                struct.pack_into('<'+fmt,data,address-DATA,*values)

            def node(address, normal, front, back):
                start=address-DATA
                data[start:start+8]=(struct.pack('<H',normal)+(front&0xffffff).to_bytes(3,'little')+
                                     (back&0xffffff).to_bytes(3,'little'))

            depth=options.get('depth',0)
            faces,edges,vertices,breakable = (DATA+offset for offset in (0x3200,0x3400,0x3600,0x3800))
            pack(WALK,'IhHII',BSP,34,0,breakable,CENTER)
            pack(WALK+0x10,'fIi',options.get('radius',0.25),OUT,depth)
            data[WALK-DATA+0x1c:WALK-DATA+0x21c]=bytes(0x200)
            pack(WALK+0x21c,'HBBff',0,0,options.get('stop',0),0,0)
            for pos, word in enumerate(options.get('stacked',())):
                pack(WALK+0x1c+4*pos,'i',word)
            for offset,value in ((4,NODES),(0xc,PLANES),(0x14,LEAVES),(0x1c,REFERENCES),(0x24,PROJECTED),
                                 (0x2c,faces),(0x34,edges),(0x3c,vertices)):
                pack(BSP+offset,'I',value)
            node(NODES,0,*options.get('children',(-0x800000,-0x7fffff)))
            node(NODES+8,1,-0x800000,-1)
            if options.get('deep'):
                node(NODES+8,1,-0x800000,-0x7fffff)
            pack(PLANES,'ffff',*options.get('plane',(1,0,0)),0)
            pack(PLANES+16,'ffff',0,1,0,0)
            pack(CENTER,'fff',*options.get('center',(0,0,0)))
            has_references=not options.get('no_leaf_references')
            pack(LEAVES,'BBH',0,options.get('refs',int(has_references)),0)
            pack(LEAVES+4,'BBH',0,has_references,1)
            pack(REFERENCES,'hhhhhh',-0x8000,-32768 if options.get('surface') else 0,0,0,-0x8000,0)
            pack(PROJECTED,'fffhh',0,0,10,-32768,-32768)
            if options.get('surface'):
                pack(PROJECTED,'fffhh',1,0,0,-32768,-32768)
            pack(faces,'HHBBH',0,0,0,0,0)
            for side,(x,y) in enumerate(((0,0),(1,0),(1,1),(0,1))):
                following=(side+1)%4
                pack(edges+12*side,'6H',side,following,following,0,0,0xffff)
                pack(vertices+16*side,'fff',x,y,0)
            for count in (0,0x404,0x808):
                pack(OUT+count,'I',0)
            out_count=options.get('count',0)
            pack(OUT+0xc0c,'I',out_count)

            row=fixture(idx,entry,0,0)
            idx+=1
            row.update(canonical_entry=entry,name=f'{name}-{variant}')
            row['entry_abi']['eflags'] &= ~0x400
            if variant==2:
                row['entry_abi']['mxcsr']|=0x8040
            sp=row['entry_abi']['gp'][4]
            stack=rng.randbytes(8192)+struct.pack('<IIi',RETURN,WALK,options.get('root',0))
            row['initial_banks']=[dict(address=address,hex=content.hex()) for address,content in (
                (DATA,data),(sp-8192,stack),(axis_table,original.read(axis_table,36)))]
            yield row


def verify(image, scratch, exe):
    entry,branch,leaf,table,frame,cxx,pin,cxx_pin=OWNERS[image]
    path,image_pin,*_=PROFILES[image]
    assert sha256(path.read_bytes()).hexdigest()==image_pin
    original=Xbe(path)
    code=_Code(original,'.text')
    parent={addr:code.at(addr) for addr in sorted(complete_body(code,entry).code)}
    assert len(parent)==260 and sha256(b''.join(bytes(i.bytes) for i in parent.values())).hexdigest()==pin
    assert digest(owner_body((ROOT/cxx).read_text(),f'{entry:x}',frame))==cxx_pin
    segment=0x120fa0 if image=='tu15' else 0x11fd00
    all_sites=parent|{addr:code.at(addr) for child in (branch,leaf,segment) for addr in complete_body(code,child).code}
    paired=dict(entries={f'{entry:x}':entry},address_map={},instruction_map={f'{p:x}':p for p in all_sites})
    def hardware(rows,name):
        try:
            return execute(dict(image='1.5' if image=='tu15' else '1.1',cases=rows),paired,scratch/name)['cases']
        except Exception as error:
            captured=scratch/name/'output.bin'
            if captured.exists():
                completed=captured.stat().st_size
                for row in rows:
                    row_size=280+sum(len(bank['hex'])//2 for bank in row['initial_banks'])
                    if completed<row_size:
                        raise RuntimeError(f'Original {image} {name} stopped in {row["name"]}') from error
                    completed-=row_size
            raise

    rows=list(corpus(entry,table,original))
    physical=hardware(rows,'returns')
    prefixes={}
    for row,want in zip(rows,physical,strict=True):
        for site in want['instructions']:
            if site not in parent and site not in (branch,leaf,segment):
                continue
            if site not in prefixes:
                prefixes[site]=dict(row,id=1000+len(prefixes),exit_entry=site)
    prefix=hardware(list(prefixes.values()),'prefixes')
    requests=[*rows,*prefixes.values(),*(dict(row,mode='quiet') for row in rows if row['exit_entry']==RETURN)]
    expected=[*physical,*prefix,*(row for row in physical if row['exit_entry']==RETURN)]
    batch=scratch/'requests.json'
    batch.write_text(json.dumps(requests,separators=(',',':')))
    checks={}
    for mode,binary in exe.items():
        actual=json.loads(run([binary,image,'sphere-tree',batch],timeout=360))
        for request,have,want in zip(requests,actual,expected,strict=True):
            tag=image,mode,request['name'],hex(request['exit_entry'])
            quiet=request.get('mode')=='quiet'
            if not quiet:
                assert have['instructions']==want['instructions'],(tag,'source callback stream differs',
                    [hex(pc) for pc in have['instructions'][-15:]],[hex(pc) for pc in want['instructions'][-15:]])
            undefined=0
            for site in want['instructions']:
                instruction=all_sites[site]
                if instruction.mnemonic in ('and','or','xor','test'): undefined=0x10
                elif instruction.mnemonic in ('shr','sar','shl'):
                    undefined=0x10 if instruction.operands[1].imm==1 else 0x810
                elif instruction.mnemonic in ('cmp','sub','add','comiss','fcompi'): undefined=0
                elif instruction.mnemonic in ('inc','dec'): undefined=0
            if undefined:
                have['eflags'] &= ~undefined
                want=dict(want,exit={**want['exit'],'eflags':want['exit']['eflags']&~undefined})
            compare(have,want,'no-store-observer' if quiet else 'full',tag)
        checks[mode]=len(actual)
    return dict(image_sha256=image_pin,source_bytes_sha256=pin,canonical_sha256=cxx_pin,physical_returns=len(rows),
                instruction_prefixes=len(prefix),parent_sites_exercised=len(parent.keys()&prefixes.keys()),
                parent_sites_total=len(parent),untested_parent_sites=[hex(site) for site in parent.keys()-prefixes.keys()],
                observer_comparisons=checks)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    parser.add_argument('--configured',action='store_true')
    parser.add_argument('--with-segment',action='store_true',
                        help='qualify both TU1.5 segment providers and record companion spatial owners')
    args=parser.parse_args()
    if args.with_segment and not args.configured:
        parser.error('--with-segment requires --configured')
    args.report=args.report.resolve()
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    report=dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    try:
        with ThreadPoolExecutor(2) as pool:
            root=ROOT
            segment_executables={}
            if args.configured:
                source=scratch/'source'
                pins=freeze_source(ROOT,source)
                root=source
                peer=ROOT/'build-perf-4k60/_seed/halo2_datachannel-src'
                providers=PROVIDERS.copy()
                keys=dict.fromkeys(providers,TREE_RECEIPT)
                companions={}
                if args.with_segment:
                    providers['ai']=SEGMENT_PROVIDERS['ai']
                    providers['sandbox']=('gameplay/objects/source_sandbox_special_tu15_generated.cpp',
                                          '145070','source_run_sandbox_special_tu15')
                    keys.update(ai=SEGMENT_RECEIPT,sandbox=SPATIAL_COMPANIONS['145070'])
                    companions['title']={'120fa0':SEGMENT_RECEIPT,**SPATIAL_COMPANIONS}
                    companions['sandbox']={'bc330':SPATIAL_COMPANIONS['bc330']}
                configured={mode:pool.submit(configure,scratch/mode,source,peer,mode,args.report.parent,
                            providers,keys,companions) for mode in ('raw','selected')}
                report['configured']={}
                compiler={}
                for mode,job in configured.items():
                    aliases,report['configured'][mode]=job.result()
                    compiler[mode]=pool.submit(compile_link,scratch,mode,source,aliases)
                    if args.with_segment:
                        exe=scratch/f'segment-{mode}'
                        report.setdefault('segment_links',{})[mode]=link_segment(
                            exe,source,{name:aliases[name] for name in SEGMENT_PROVIDERS},mode)
                        segment_executables.update({f'{mode}-{name}':exe for name in SEGMENT_PROVIDERS})
            else:
                compiler={mode:pool.submit(compile_link,scratch,mode) for mode in ('raw','literal')}
            report['inputs']={name:sha256((root/name).read_bytes()).hexdigest() for name in (HEADER,DRIVER)}
            binaries={mode:task.result() for mode,task in compiler.items()}
            hardware={image:pool.submit(verify,image,scratch/image,binaries) for image in OWNERS}
            if segment_executables:
                segment=pool.submit(verify_segment,'tu15',scratch/'segment-tu15',segment_executables)
            report['physical']={image:task.result() for image,task in hardware.items()}
            if segment_executables:
                report['segment_physical']=segment.result()
        assert all(sha256((root/name).read_bytes()).hexdigest()==value for name,value in report['inputs'].items())
        if args.configured:
            assert source_hashes(source)==pins
            report.update(removed_production_bodies=2,removed_literal_sites=520)
        report.update(passed=True,scope='Scoped native 3D parent and actual projected-tree, surface, and segment adapters.')
    except BaseException as error:
        report['error']=repr(error)
        raise
    finally:
        args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
