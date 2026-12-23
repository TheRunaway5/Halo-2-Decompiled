#!/usr/bin/env python3
"""Compare five TU1.5 frame allocation calls against the original i386 windows."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import statistics
import struct
import subprocess
import tempfile
from validate_native_frame_wheel_children_tu15 import STORAGE, ROOT, PIN, Xbe, physical_original, sha
from validate_native_effect_datum_allocate_tu15 import metadata_with_stack_reads
import oracle_native_campaign_screen_lifecycle_tu15 as oracle

import native_frame_effect_runtime as runtime
import native_particle_birth_prefix_replacements as particles
import native_particle_location_emitters_replacements as emitters
import specialize_native_operands as specialization

import native_effect_datum_allocate_replacements as datum

DEATH=ROOT/'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp'
WEAPON=ROOT/'src/gameplay/weapons/native_weapon_effect_dispatch_tu15.cpp'

def check_owners():
    if sha(DEATH)!='d7539dd9ba2f1f9e13131c1cef6c4779d5e816e416a8029978b84bf74bc4b8fa' or \
       sha(WEAPON)!='00d33da581137ff3eedfc52725459c9a87d8160fa69182104cc60645c5d002c8':
        raise ValueError('Unverified 16E6A0 callers or datum owner')
    src=DEATH.read_text()
    translated,_=specialization.specialize(src)
    for binder in (particles,emitters):
        if translated.count(binder.PREFIX)!=1:
            raise ValueError(f'Missing particle prefix or tail {binder.ENTRY}')
    rejected=0
    for binder in (particles,emitters.observer_helper()):
        world=binder.world_helper()
        owner=world.body(src,binder.ENTRY)[0]
        bad=owner.replace('0x16e6a0u','0x16e6a1u',1)
        if bad==owner or binder.admitted(src.replace(owner,bad,1),world):
            raise ValueError(f'Changed allocator in {binder.ENTRY} accepted')
        rejected+=1
    for site,parent,_ in CALLERS[2:]:
        key=f'{parent:x}'
        original=runtime.authenticate(src,key)
        prefix=runtime.prefix(key,original)
        if 'case 0x16e6a0u:dispatch(v,target,site,false);return;' not in prefix:
            raise ValueError(f'Missing allocation call at {site:x}')
        bad=original.replace('0x16e6a0u','0x16e6a1u',1)
        if bad==original:
            raise ValueError('Missing owner control')
        try:
            runtime.authenticate(src.replace(original,bad,1),key)
        except ValueError:
            rejected+=1
        else:
            raise ValueError('Changed allocator target accepted')
    return rejected

def install(work):
    caller=DEATH.read_text()
    begin=caller.index('struct LiveState : physics_world_runtime_detail::WorldState {')
    end=caller.index('using WorldState=LiveState;', begin)+len('using WorldState=LiveState;')
    (work/'datum-caller.inc').write_text(caller[begin:end])
    effect=(ROOT/'src/gameplay/weapons/native_weapon_effect_dispatch_tu15.cpp').read_text()
    if datum.install_owner(effect) != effect:
        raise ValueError('Unbound TU1.5 allocator')
    helpers=effect[effect.index('using Memory=SourcePhysicsContactMemory;'):effect.index('void call(Memory &m,Abi &a')]
    flags=effect[effect.index('std::uint32_t iterator_flags(IteratorRegisters &a,'):effect.index('void allocate_effect_datum(')]
    owner = '\n'.join((helpers,flags,datum.body(effect,'allocate_effect_datum'),
                     datum.body(effect,'native_weapon_effect_datum_allocate_tu15_run')))
    (work/'datum-owner.inc').write_text(owner)
    return hashlib.sha256(owner.encode()).hexdigest()

CALLERS = ((0x250cb0,0x250c60,0x40),(0x251e73,0x251c80,0x4c),(0x251937,0x251930,0x34),
           (0x176ec8,0x176e70,0x54),(0x17b45e,0x17b450,0x3c))
REGIONS = ((0x1000000,0x4000),(0x62000000,0x2000))
POOL, BITMAP, DATA, STACK = 0x1000100,0x1000500,0x1001000,0x62001508

def cases(image):
    rng = random.Random(0x16e6a0)
    for i, (site, parent, size) in enumerate(CALLERS):
        if image.read(site,5) != b'\xe8'+struct.pack('<i',0x16e6a0-site-5):
            raise ValueError('Changed direct allocator target')
        for k in range(12):
            number = i*12+k
            top = STACK + (number&3 if k == 11 else 0)
            banks = {at:bytearray(rng.randbytes(size)) for at,size in REGIONS}
            pool = POOL
            count,cap,extent,index,stride,bits,salt = 2,16,3,0,size,3,0x8e4a
            data, bitmap = DATA, BITMAP
            if k == 1: extent,cap,bits = 3,3,7
            if k == 2: extent,bits,salt = 0,0,0xfffe
            if k == 3: cap,index,extent,bits = 0,0,0,0
            if k == 4: cap,index,extent,bits,stride = 40,29,36,0xffffffff,7
            if k == 5: data,stride,bits = top-20,4,0
            if k == 6: data,stride,bits = top-12,8,0
            if k == 7: data,stride,bits = pool+0x3c,9,0
            if k == 8: count,salt,stride,bits = 0xffffffff,0x7654,5,0
            if k == 9: cap,index,extent,bits = 3,0xffffffff,1,0
            if k == 10: index,extent,bits = 1,1,1
            if k == 11: data,stride,bits = DATA+1,13,0
            def put(address,value,width=4):
                for start,buf in banks.items():
                    if start <= address <= start+len(buf)-width:
                        off = address-start
                        buf[off:off+width] = value.to_bytes(width,'little')
                        return
                raise ValueError(hex(address))
            for off,v in ((0x20,cap),(0x24,stride),(0x34,index),(0x38,extent),(0x3c,count),
                          (0x44,data),(0x48,bitmap)):
                put(pool+off,v)
            put(pool+0x40,salt,2)
            put(bitmap-4,0x80000000)
            put(bitmap,bits)
            put(bitmap+4,3)
            gp=[rng.getrandbits(32) for _ in range(8)]
            gp[2],gp[4]=pool,top
            if i==1: gp[3],gp[7]=pool,0xffffffff
            if i==3: gp[6]=0xffffffff
            yield dict(id=number,name=f'datum-{site:x}-{k}',entry=site,stop_before_entries=[site+5],
                       max_steps=500,strict_writes=True,gp=gp,eflags=0x202|(rng.getrandbits(16)&0x8d5),
                       xmm=[[rng.getrandbits(32)for _ in range(4)]for _ in gp],live_x87=[],matrix=0,source=0,
                       before_fp=[(0x27f,0x37f,0x77f,0xb7f)[number%4],
                                  0x100|((number&7)<<11)|(number&63),
                                  0x1f80|((number%4)<<13)|(number&63)|(0x8040 if number&4 else 0)],
                       banks=[dict(address=start,before=buf.hex())for start,buf in banks.items()])

def physical(image,work):
    original_metadata=oracle.metadata
    oracle.metadata=lambda x:metadata_with_stack_reads(x,original_metadata)
    rows=list(cases(image))
    try:
        run,proof=physical_original(image,rows,work,entries=tuple(p for _,p,_ in CALLERS)+(0x16e6a0,),
                                    regions=REGIONS,trace_calls=[dict(entry=0x16e6a0,arguments=0,gp=True,xmm=True)])
    finally:
        oracle.metadata=original_metadata
    observed=set()
    for row,end in zip(rows,run['cases'],strict=True):
        if (not end['completed'] or end['boundary_gp'][4]!=row['gp'][4] or end['stopped_at']!=row['entry']+5 or
                end['id']!=row['id'] or len(end['calls'])!=1):
            raise ValueError(f'Caller {row["name"]} failed')
        if (end['writes'][0]['instruction']!=row['entry'] or end['reads'][-1]['instruction']!=0x16e760):
            raise ValueError('Incorrect call and return')
        row.update(final_gp=end['boundary_gp'],final_xmm=end['boundary_xmm'],
                   final_fp=end['after_fp'],final_eflags=end['boundary_eflags'],
                   writes=[[w[k]for k in ('instruction','address','before','written')]for w in end['writes']])
        observed.update(end['executed_sites'])
    proof.update(ordered_stores=sum(len(row['writes'])for row in rows),
                 unique_allocator_sites=len([at for at in observed if 0x16e6a0<=at<=0x16e760]),
                 cases_sha256=hashlib.sha256(json.dumps(rows,sort_keys=True).encode()).hexdigest())
    return rows,proof

TEST = ROOT/'tests/native_tu15_frame_effect_datum_tests.cpp'
LIVE = ROOT/'src/physics/physics_live_world_tu15.cpp'
GATE = ROOT/'cmake/PhysicsLiveWorldTu15.cmake'
RUNTIME = ROOT/'src/physics/runtime'
CONTROLS = (
    'HALO2_REFERENCE_FRAME_EFFECT_DATUM', 'HALO2_REFERENCE_NATIVE_FRAME_TICK',
    'HALO2_REFERENCE_EFFECT_DATUM_ALLOCATE', 'HALO2_REFERENCE_PARTICLE_BIRTH_PREFIX',
    'HALO2_REFERENCE_PARTICLE_LOCATION_EMITTERS', 'HALO2_REFERENCE_EFFECT_RUNTIME',
    'HALO2_REFERENCE_PHYSICS_WORLD_LEAVES', 'HALO2_VERIFY_PHYSICS_WORLD_LEAVES',
    'HALO2_REFERENCE_WRITE_DISPATCH', 'HALO2_REFERENCE_SOURCE_CALL_WORD_STORES',
    'HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS', 'HALO2_REFERENCE_SCALAR_STACK_POPS',
    'HALO2_REFERENCE_INSTRUCTION_CALLBACKS', 'HALO2_REFERENCE_LITERAL_INSTRUCTIONS',
    'HALO2_LIVE_DISPATCH_STATS', 'HALO2_INSTRUCTION_CENSUS', 'HALO2_CENSUS_NATIVE_BRIDGES',
)


def sources():
    files = [Path(__file__).resolve(), TEST, LIVE, GATE, WEAPON, DEATH, *STORAGE]
    files.extend(Path(x.__file__) for x in (particles,emitters,runtime,datum,specialization,oracle))
    files.extend(ROOT/name for name in (
        'tools/native_particle_observer_lod_replacements.py',
        'tools/native_world_leaves_replacements.py',
        'tools/validate_native_effect_datum_allocate_tu15.py',
        'tools/validate_native_tu15_prt_helpers.py',
        'tools/observe_native_campaign_ai_vector_math_tu15.cpp',
        'tools/validate_native_frame_wheel_children_tu15.py',
        'tests/native_tu15_motion_transfer_common.hpp',
        'src/runtime/source_runtime_write_protection.inc',
        'include/halo2/source_runtime_memory.hpp',
        'include/halo2/source_runtime_write_protection.hpp',
        'include/halo2/native_tu15_datum_allocate_kernel.hpp',
        'include/halo2/native_tu15_datum_initialize_kernel.hpp',
        'include/halo2/physics_world_runtime.hpp',
        'src/gameplay/weapons/native_tu15_effect_datum_allocate.hpp',
        'src/gameplay/weapons/native_tu15_effect_slot_scan.hpp',
        'src/rendering/effects/native_tu15_particle_birth_prefix.hpp',
        'src/rendering/effects/native_tu15_particle_location_emitters.hpp',
        'src/rendering/effects/native_tu15_particle_update_systems.hpp',
        'src/rendering/effects/native_tu15_particle_birth_observer.hpp',
        'src/gameplay/units/native_tu15_effect_runtime_call.hpp',
        'src/gameplay/units/native_tu15_effect_runtime_rows.hpp',
        'src/gameplay/units/native_tu15_effect_runtime_locations.hpp',
        'src/gameplay/units/native_tu15_effect_runtime.hpp'))
    files.extend(RUNTIME/f'{name}.hpp' for name in (
        'physics_contact_runtime_internal','physics_world_runtime_internal','physics_solver_internal',
        'physics_step_internal','native_tu15_frame_effect_datum','native_tu15_frame_effect_datum_scope',
        'native_tu15_motion_transfer_policy','native_tu15_required_owner_policy','native_tu15_frame_tick',
        'native_tu15_move_contacts','native_tu15_motion_call','native_tu15_object_tick','native_tu15_world_leaves'))
    return {str(file.relative_to(ROOT)):sha(file) for file in files}


def verify_binding():
    source = LIVE.read_text()
    for hook in ('#include "physics/runtime/native_tu15_frame_effect_datum_scope.hpp"',
                 'std::optional<native_frame_effect_datum::Scope<Impl>> effect_datum;',
                 'effect_datum.emplace(frame,active,*this,fp);'):
        if source.count(hook)!=1 or '#ifdef HALO2_NATIVE_FRAME_EFFECT_DATUM' not in source[:source.index(hook)][-80:]:
            raise ValueError('Changed World scope '+hook)
    cmake=GATE.read_text()
    if ('HALO2_NATIVE_FRAME_EFFECT_DATUM=1' not in cmake or
            any(sha(p) not in cmake for p in (DEATH,WEAPON))):
        raise ValueError('Changed effect owner gate')


def benchmark(timings):
    if len(timings)!=10:
        raise ValueError('Missing paired allocation timing')
    stats={}
    for key,samples in timings.items():
        i,k=divmod(int(key),12)
        name=f'{CALLERS[i][0]:x}-'+('full' if k else 'allocated')
        checked,direct=zip(*samples)
        savings=[a-b for a,b in samples]
        if len(samples)!=16 or any(x<=0 for pair in samples for x in pair):
            raise ValueError('Incomplete timing pair')
        stats[name]=dict(checked_ns=statistics.median(checked),direct_ns=statistics.median(direct),
                         paired_ns_saved=statistics.median(savings),faster=sum(x>0 for x in savings),pairs=samples)
    return dict(scope='Pinned thread CPU, 16 alternating paired batches of 3200 calls at each site. '
                      'Successful batches include three pool reset stores. Minimal required owner. '
                      'Concurrent machine activity can affect the comparison. No frame-time evidence.',sites=stats)


def check(args,report,work):
    verify_binding()
    report['owner_rejections']=check_owners()
    report['allocator_sha256']=install(work)
    rows,proof=physical(Xbe(args.xbe),work)
    if proof['unique_allocator_sites']!=78 or len(rows)!=60 or proof['ordered_stores']!=981:
        raise ValueError('Physical allocation coverage changed')
    report['physical']=proof
    binary,fixture=work/'check',work/'rows.json'
    fixture.write_text(json.dumps(rows,separators=(',',':')))
    cmd=[args.compiler,'-std=c++20','-DHALO2_NATIVE_FRAME_TICK=1','-DHALO2_NATIVE_FRAME_EFFECT_DATUM=1',
         '-DNDEBUG','-O1' if args.sanitizers else '-O3','-Wno-ignored-attributes','-fno-fast-math',
         '-frounding-math','-ffp-contract=off','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
         '-pthread','-I'+str(work),'-I'+str(ROOT/'include'),'-I'+str(ROOT/'src'),'-I'+str(ROOT/'tests'),
         str(TEST),*map(str,STORAGE),'-o',str(binary)]
    if args.sanitizers:
        cmd.extend(['-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer',
                    '-no-pie','-fno-pie'])
    report['compile']=cmd
    compile_result=subprocess.run(cmd,capture_output=True,text=True,timeout=480)
    if compile_result.returncode:
        raise RuntimeError('Datum test compilation failed\n'+compile_result.stderr[-5000:])
    base={k:v for k,v in os.environ.items() if not k.startswith('HALO2_')}
    base['HALO2_NATIVE_FRAME_TICK_STATS']='1'
    total=0
    for control in ('',*CONTROLS):
        env=dict(base)
        if control:
            env[control]='1'
        measure=not control and args.benchmark is not None
        command=['taskset','-c',str(args.benchmark)] if measure else []
        command.extend([str(binary),str(fixture),'0' if control else '1'])
        if measure:
            command.append('cost')
        proc=subprocess.run(command,env=env,capture_output=True,text=True,timeout=240)
        if proc.returncode:
            raise RuntimeError(f'Datum caller failure in {control or "direct"}\n'+proc.stderr[-5000:])
        result=json.loads(proc.stdout)
        samples=result.pop('ns')
        if measure:
            report['timing']=benchmark(samples)
        if result['cases']!=60 or result['ordered']!=981:
            raise ValueError('Missing physical inputs')
        if control:
            if result['direct'] or result['comparisons']!=60 or result['checked']!=60:
                raise ValueError('Control activated direct route '+control)
        elif (result['sites']!=[12]*5 or result['guards']!=981 or result['interrupts']!=981 or
              result['stopped']<900 or result['comparisons']<3900):
            raise ValueError('Lost coverage for direct, stopped or alias cases')
        report['controls'][control or 'direct']=result
        total+=result['comparisons']
    report['comparisons']=total
    if report['sources']!=sources():
        raise RuntimeError('Source changed during the allocation proof')


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    parser.add_argument('--xbe',type=Path,required=True)
    parser.add_argument('--compiler',default='c++')
    parser.add_argument('--sanitizers',action='store_true')
    parser.add_argument('--benchmark',type=int,metavar='CPU')
    args=parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Run through tools/run_test.py')
    if args.sanitizers and args.benchmark is not None:
        parser.error('Run timing and sanitizer checks separately')
    if sha(args.xbe)!=PIN:
        raise ValueError('Original English Xbox TU1.5 image required')
    report=dict(passed=False,sanitized=args.sanitizers,sources=sources(),xbe=PIN,
                scope='Five DeathCycle CALL-through-RET windows to 16E6A0, typed caller boundary and minimal '
                      'checked child. Positive physical windows, complete ordered guard and observer prefixes. '
                      'Decline controls compare against the original checked route.',
                controls={},retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    try:
        with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as scratch:
            check(args,report,Path(scratch))
        report['passed']=True
        print(json.dumps(report['controls']['direct']))
    finally:
        args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
