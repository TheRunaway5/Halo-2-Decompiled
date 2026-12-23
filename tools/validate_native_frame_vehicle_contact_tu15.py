#!/usr/bin/env python3
"""Exercise the two selected TU1.5 wheel calls through the first external predicate or energy request."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import struct
import subprocess
import tempfile

import native_frame_misc_replacements as misc
import native_vehicle_contact_force_20f631_replacements as force
from validate_native_collection_polygon_tu15 import ROOT, STORAGE
from validate_native_node_rebuild_transfer_tu15 import PIN, Xbe, physical_original, sha

VEHICLES = ROOT / 'src/physics/vehicles'
RUNTIME = ROOT / 'src/physics/runtime'
SUPPORT = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
MOTION = VEHICLES / 'physics_vehicle_motion_generated.cpp'
TEST = ROOT / 'tests/native_tu15_frame_vehicle_contact_tests.cpp'
STACK, HEAP = 0x62000000, 0x10000000
REGIONS = ((0x4ec000,4096), (0x52b000,4096), (0x52d000,4096), (HEAP,0x2000), (STACK,0x4000))


def cases():
    rng = random.Random(0x20fbb0)
    for index in range(72):
        row, second = divmod(index,2)
        top = STACK + (0x1002,0x400,0x404,0x40b,0x1038,0x1051)[row % 6]
        pages = {p:bytearray(size) for p,size in REGIONS}
        pages[STACK][:] = rng.randbytes(0x4000)

        def put(address, value, size=4):
            p = next(p for p,b in pages.items() if p <= address < p+len(b))
            struct.pack_into({1:'<B',2:'<H',4:'<I'}[size],pages[p],address-p,value)

        # Real controller return slots are independent of each wheel's
        # scratch. Vary the two controller routes independently of CALL.
        wheel, controller = STACK+0x2000, STACK+0x3800
        put(wheel, 0xf25fe if row%2 == 0 else 0xf2623)
        put(controller, 0x10dd5d)
        objects, physics, effects, lists = HEAP, HEAP+0x100, HEAP+0x200, HEAP+0x300
        slot, body, box = HEAP+0x400, HEAP+0x500, HEAP+0x700
        groups, data = HEAP+0x800, HEAP+0xc00
        put(0x4ecbd0,objects)
        put(objects+0x44,slot)
        put(slot+20,body)
        put(body+0xb4,0x80240002)
        put(box,0xc0910001)
        put(0x52be5c,physics)
        put(physics+0x44,HEAP+0x900)
        put(0x52d68c,effects)
        put(effects+0x44,data)
        put(0x52d690,lists)
        put(lists+0x44,groups)
        # Absent, empty, signed negative or a real nonempty list.
        kind = (row//2 + row%2) % 4
        put(HEAP+0x900+2*160+0x20,0xffffffff if not kind else 0x77770001)
        put(groups+64+2,(1,0,0xffff,1)[kind],2)
        put(groups+64+4,0x43210001)
        put(top+0x30,rng.getrandbits(32))
        put(top+0x5a0,box)
        put(top+0x11c+0x38,int(row%5==1),1)
        put(HEAP+0x1400+0x82,row%3==1,1)
        put(HEAP+0x1400+0x83,row%3==2,1)
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[3],gp[4],gp[7] = box,top,HEAP+0x1400
        yield dict(id=index,name=f'wheel-{index}',kind=kind,second=bool(second),wheel=wheel,
                   motion=0xf35c0 if row%2==0 else 0xf4650,controller=controller,
                   entry=0x20f651 if second else 0x20f631,stop_before_entries=[0x22def0 if kind==3 else 0x230f60],
                   max_steps=220,gp=gp,eflags=0x202 | (rng.getrandbits(32)&0x8d5),
                   xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in gp], live_x87=[],matrix=0,source=0,
                   before_fp=[(0x7f,0x27f,0x37f)[row%3] | ((row%4)<<10),index&63,
                              0x1f80 | ((row%4)<<13) | (index&63) | (0x8040 if row&4 else 0)],
                   banks=[dict(address=p,before=b.hex()) for p,b in pages.items()])


def physical(xbe, work):
    if sha(xbe) != PIN:
        raise ValueError('Wrong TU1.5 image')
    rows = list(cases())
    result, proof = physical_original(Xbe(xbe), rows, work, entries=(0x20e350,0x20fbb0,0x1dd710),
                                      regions=REGIONS, capture_boundary_x87=True)
    stores = 0
    for row,end in zip(rows,result['cases'],strict=True):
        if (not end['completed'] or end['id']!=row['id'] or end['boundary_x87']
                or end['stopped_at']!=row['stop_before_entries'][0]):
            raise ValueError(f'Wheel case {row["id"]} stopped at a different child')
        row.update(final_gp=end['boundary_gp'],final_xmm=end['boundary_xmm'],final_fp=end['after_fp'],
                   final_eflags=end['boundary_eflags'],
                   writes=[[w[k] for k in ('instruction','address','before','written')] for w in end['writes']])
        stores += len(row['writes'])
    proof.update(ordered_stores=stores, cases_sha256=hashlib.sha256(json.dumps(rows,sort_keys=True).encode()).hexdigest(),
                 boundary_cases={hex(pc):sum(row['stop_before_entries']==[pc] for row in rows)
                                 for pc in (0x230f60,0x22def0)})
    return rows,proof


def extract(work):
    support = SUPPORT.read_text()
    motion = MOTION.read_text()
    if not misc.admitted(support,'20fbb0') or sha(MOTION) != force.MOTION_UNIT:
        raise ValueError('TU1.5 vehicle or LiveSupport owner changed')
    chunks = [misc.body(support,'20fbb0')[0]]
    for index,name in enumerate(('first','second')):
        stage = force.atomic_fallback(force.prepared_reference(motion,index),index)
        chunks.append(f'void {name}(MotionState &s) {{\n{stage}}}')
    (work/'wheel_contact.inc').write_text('\n'.join(chunks)+'\n')
    return sha(work/'wheel_contact.inc')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    parser.add_argument('--xbe',type=Path,required=True)
    parser.add_argument('--compiler',default='c++')
    parser.add_argument('--sanitizers',action='store_true')
    args = parser.parse_args()
    files = [Path(__file__).resolve(), TEST, SUPPORT, MOTION, *STORAGE, Path(force.__file__),
             ROOT/'tests/native_tu15_motion_transfer_common.hpp', ROOT/'src/physics/native_tu15_frame_tick.cpp',
             ROOT/'tools/native_convex_pair_replacements.py', ROOT/'tools/native_world_contact_properties_replacements.py',
             ROOT/'src/physics/physics_live_world_tu15.cpp', RUNTIME/'physics_instruction_remap_tu15.hpp']
    files += [VEHICLES / f'native_tu15_{name}.hpp' for name in (
        'frame_steering_power','frame_vehicle_contact','vehicle_controller','vehicle_contact_force_20f631',
        'vehicle_wheel_stage','vehicle_explicit_calls')]
    files += [RUNTIME / f'native_tu15_{name}.hpp' for name in (
        'frame_tick','frame_live_state','frame_vehicle_contact_scope','frame_vehicle_contact_kernel',
        'frame_wheel_distance','frame_wheel_member','aim_clusters_systems',
        'frame_steering_power_scope','frame_inputs','havok_contact_effect','havok_contact_effect_systems',
        'contact_properties_frame','observed_contact_frame','object_tick','required_owner_policy')]

    def hashes():
        return {str(file.relative_to(ROOT)):sha(file) for file in files}

    report = dict(scope='Wheel parent with contact effect and list lookup. Original comparison stops at '
                        '22DEF0 or 230F60. Later children use the same deterministic host fixtures.',
                  source=hashes(), xbe=sha(args.xbe), passed=False, sanitizers=args.sanitizers,
                  retained_large_artifacts=[], modes={})
    args.report.parent.mkdir(parents=True,exist_ok=True)
    try:
        with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as tmp:
            work = Path(tmp)
            report['reference_sha256'] = extract(work)
            rows,report['physical'] = physical(args.xbe,work)
            fixture,binary = work/'cases.json',work/'check'
            fixture.write_text(json.dumps(rows,separators=(',',':')))
            cmd = [args.compiler,'-std=c++20','-DHALO2_NATIVE_FRAME_TICK=1','-DNDEBUG',
                   '-O1' if args.sanitizers else '-O3','-fno-fast-math','-frounding-math','-ffp-contract=off',
                   '-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-pthread','-Wno-ignored-attributes',
                   '-I'+str(ROOT/'include'),'-I'+str(ROOT/'src'),'-I'+tmp,
                   str(TEST),*map(str,STORAGE),'-o',str(binary)]
            if args.sanitizers:
                cmd += ['-fsanitize=address,undefined','-fno-sanitize-recover=all',
                        '-fno-omit-frame-pointer','-fno-pie','-no-pie']
            report['command'] = cmd
            subprocess.run(cmd,check=True,timeout=480)
            base = {k:v for k,v in os.environ.items() if not k.startswith('HALO2_')}
            base['HALO2_NATIVE_FRAME_TICK_STATS'] = '1'
            controls = {'direct':'direct','FRAME_WHEEL_MEMBER':'member',
                        'FRAME_WHEEL_LOOKUP':'lookup','CONTACT_PROPERTIES':'lookup'}
            controls.update({key:'off' for key in (
                'FRAME_VEHICLE_CONTACT','FRAME_VEHICLE_CALLS','NATIVE_FRAME_TICK','VEHICLE_CONTROLLER',
                'VEHICLE_CONTACT_FORCE_20F631','VEHICLE_EXPLICIT_CALLS','PHANTOM_REMAP',
                'INSTRUCTION_CALLBACKS','LITERAL_INSTRUCTIONS','SMALL_MEMORY_TRANSFERS',
                'SOURCE_CALL_WORD_STORES','SCOPED_ACCESS','HAVOK_CONTACT_EFFECT','WRITE_DISPATCH')})
            for key,mode in controls.items():
                env = dict(base)
                if key!='direct':
                    env['HALO2_REFERENCE_'+key]='1'
                run = subprocess.run([str(binary),str(fixture),mode],env=env,text=True,capture_output=True,timeout=240)
                if run.returncode:
                    raise ValueError(f'{key} exited {run.returncode}\n{run.stdout[-1200:]}\n{run.stderr[-3000:]}')
                counts = json.loads(run.stdout)
                if mode=='direct' and (counts['ordered_prefix']!=report['physical']['ordered_stores']
                                       or counts['physical']!=len(rows)*2 or not counts['empty']
                                       or counts['rebound']!=sum(r['kind']==3 for r in rows)
                                       or counts['members']!=6*counts['rebound'] or not counts['members']):
                    raise ValueError('Incomplete direct and original wheel comparison')
                report['modes'][key] = dict(**counts,diagnostics=run.stderr.splitlines())
            if report['source'] != hashes():
                raise ValueError('Contact source changed during comparison')
            report['passed'] = True
            print(json.dumps({k:v for k,v in report['modes']['direct'].items() if k!='diagnostics'}))
    except BaseException as error:
        report['error'] = str(error)
        raise
    finally:
        args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    main()
