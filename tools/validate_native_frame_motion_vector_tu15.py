#!/usr/bin/env python3
"""Validate the TU1.5 velocity vector inputs, ordered stores and motion setter call boundaries."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile

import random
import native_body_place_2e58f0_replacements as placement
import native_object_motion_tail_replacements as rotation
import validate_native_frame_wheel_children_tu15 as visits
from validate_native_frame_wheel_children_tu15 import (
    ROOT, STORAGE, PIN, Xbe, physical_original, sha, RUNTIME, WORLD,
)

TEST = ROOT / 'tests/native_tu15_frame_motion_vector_tests.cpp'
RENDER = ROOT / 'src/rendering/renderer'
SCENE = RENDER / 'source_scene_device_constructor_tu15_generated.cpp'
MATH = ROOT / 'src/runtime/source_map_world_support_tu15_generated.cpp'
FORCE = ROOT / 'src/physics/physics_phantom_force_tu15_generated.cpp'
LIVE = ROOT / 'src/physics/physics_live_world_tu15.cpp'
HEAP, STACK = 0x10000000, 0x62000000
REGIONS = ((0x46e000,4096), (0x48d000,4096), (0x41c000,4096), (0x461000,4096), (0x46a000,4096), (HEAP,0x2000), (STACK,0x4000))
SITES = (0x2e596d, 0x2e5a46, 0x1d90f3, 0x1d9181)
TARGETS = (0x3239f0, 0x323a00)
PARENTS = (0x2e58f0, 0x1d9080, 0x1d9100)


CONTROLS = ('FRAME_MOTION_VECTOR','BODY_PLACE_2E58F0','ITEM_LIGHT_PLACE','ITEM_LIGHT_AIM',
            'VEHICLE_CONTACT_UPDATES','FRAME_WORDS','SOURCE_CALL_WORD_STORES','WRITE_DISPATCH',
            'SCALAR_VECTOR_READS','SMALL_MEMORY_TRANSFERS','SCALAR_STACK_POPS','EMPTY_FP_TRANSFER',
            'PHANTOM_REMAP','NATIVE_FRAME_TICK','OBJECT_MOTION_TAIL','INSTRUCTION_CALLBACKS',
            'LITERAL_INSTRUCTIONS','VERIFY_ITEM_LIGHT_AIM','VERIFY_ITEM_LIGHT_PLACE','VERIFY_OBJECT_MOTION_TAIL',
            'CENSUS_NATIVE_BRIDGES','INSTRUCTION_CENSUS')


def sources():
    files = [Path(__file__).resolve(), TEST, *STORAGE, SCENE, MATH, FORCE, LIVE,
             visits.GATE, visits.PHANTOM, WORLD, visits.SUPPORT, visits.ENTRIES, visits.WINDOW,
             Path(visits.__file__), Path(visits.live.__file__), Path(visits.motion.__file__),
             Path(placement.__file__), Path(rotation.__file__), ROOT / 'tools/native_selected_operand_binding.py',
             ROOT / 'tools/validate_native_tu15_prt_helpers.py',
             ROOT / 'tools/observe_native_campaign_ai_vector_math_tu15.cpp',
             ROOT / 'tools/oracle_native_campaign_screen_lifecycle_tu15.py',
             ROOT / 'tests/native_tu15_motion_transfer_common.hpp',
             ROOT / 'include/halo2/physics_velocity_observation.hpp',
             ROOT / 'include/halo2/source_runtime_memory.hpp',
             ROOT / 'include/halo2/physics_contact_runtime.hpp',
             ROOT / 'src/runtime/source_runtime_write_protection.inc',
             ROOT / 'src/gameplay/native_tu15_x87_helpers.hpp',
             ROOT / 'src/gameplay/native_tu15_small_queries_common.hpp',
             RUNTIME / 'physics_world_runtime_internal.hpp',
             RUNTIME / 'physics_solver_internal.hpp',
             visits.VEHICLES / 'native_tu15_vehicle_contact_updates.hpp',
             visits.VEHICLES / 'physics_vehicle_motion_math_internal.hpp']
    files += [RUNTIME / f'native_tu15_{name}.hpp' for name in (
        'body_velocity_frame', 'observed_contact_frame', 'motion_transfer_policy', 'frame_motion_vector',
        'crt_angle', 'double_exponent', 'component_transform', 'motion_call', 'rotated_vector', 'packed_sse', 'scalar_sse',
        'object_motion_tail', 'frame_motion_vector_scope', 'object_tick', 'required_owner_policy', 'frame_tick', 'frame_inputs')]
    files += [RENDER / f'native_tu15_{name}.hpp' for name in (
        'body_place_2e58f0', 'item_light_common', 'item_light_systems', 'item_light_place', 'item_light_aim')]
    return {str(file.relative_to(ROOT)): sha(file) for file in files}


def selected(source, body):
    resolver = re.search(r'^std::uint32_t selected\(.*$', source, re.M)[0]
    def bound(match):
        word = match.group(1)
        if resolver.count(f'case {word}:return {word};') != 1:
            raise ValueError(f'Unknown TU1.5 operand {word}')
        return word
    return re.sub(r'selected\((0x[0-9a-f]+u),s\.image\)',bound,body)


def install(work):
    source = SCENE.read_text()
    gate = visits.GATE.read_text()
    for variable,path in (('frame_tick',visits.SUPPORT), ('pair_world',WORLD), ('frame_force',FORCE),
                          ('frame_scene', SCENE), ('frame_center',MATH), ('wheel_phantom',visits.PHANTOM), ('wheel_entries', visits.ENTRIES)):
        if f'{variable}_hash STREQUAL "{sha(path)}"' not in gate:
            raise ValueError(f'Changed CMake binding for {path}')
    binding = 'HALO2_NATIVE_FRAME_MOTION_VECTOR'
    live = LIVE.read_text()
    if ('COMPILE_DEFINITIONS HALO2_NATIVE_FRAME_MOTION_CENTER=1' not in gate or
            'COMPILE_DEFINITIONS '+binding+'=1' not in gate or
            f'#ifdef {binding}\n            motion_vectors.emplace(frame,active,*this,fp);\n#endif' not in live or
            'std::optional<native_frame_motion_vector::Scope<Impl>> motion_vectors;' not in live or
            any(f'{{0x{t:x}u,0x{t:x}u,Module::Phantom}}' not in visits.ENTRIES.read_text() for t in TARGETS)):
        raise ValueError('Changed World motion provider')
    original = placement.function(source, placement.OWNER)
    if placement.digest(original) != placement.CANONICAL_PIN:
        raise ValueError('Scene placement caller changed')
    placement.require_selected_identity(source, original, (placement.SELECTED_PIN,))
    phantom = visits.motion.install(FORCE.name, FORCE.read_text())
    fixtures = [visits.motion.body(phantom,name)[0] for name in ('3239f0','323a00')]
    fixtures.append(source[source.index('struct LiveState :'):source.index('long double native_fldpi()')])
    for helper in ('native_single_spill','source_estimate'):
        index = source.index('std::uint32_t '+helper+'(')
        fixtures.append(source[index:source.index('\n}',index)+2])
    other = MATH.read_text()
    installed, entries = rotation.install(other,other)
    if entries != ['2e5810'] or rotation.install(other.replace('0x2e5810u);}', '0x2e5810u); }',1),other)[1]:
        raise ValueError('MapSupport rotation coverage changed')
    fixtures.append('void dispatch(WorldState &s,Word target,Word site,bool tail);')
    replay = installed.index('void '+rotation.ORIGINAL+'2e5810(')
    fixtures.append(selected(other,installed[replay:installed.index('\n}',replay)+2]))
    fixtures.append(selected(other,rotation.body(installed,'2e5810')[0]))
    children = visits.live.crt_angle_entries(literal=True,ai=False)
    for name in children:
        fixtures.append(f'static void run_{name}(WorldState &);')
    fixtures.append('void dispatch(WorldState &s,Word target,Word site,bool tail) {\n'
                    + ''.join(f'    if (target == 0x{name}u) return run_{name}(s);\n'
                              for name in children if name.startswith('332')) +
                    '    s.required(site,target,tail);\n}')
    # The nonzero-angle arm between the two setters uses the original
    # LiveSupport ST0 classifier, atan evaluation and control restoration.
    support = visits.SUPPORT.read_text()
    for helper in ('native_fldpi','native_extended_load','native_read64','native_double_spill',
                   'native_control_word','native_load_control_word','native_fpatan'):
        fixtures.append(re.search(r'^(?:long double|std::uint(?:64|16)_t|void) '+helper+r'\(.*?\n\}',
                                  support, re.M | re.S)[0])
    fixtures.extend(children.values())
    for name in ('2e56a0','1e1010','2e5760','315c90'):
        body = selected(source, visits.live.body(source,name)[0])
        if name == '315c90':
            fixtures.append(body.replace('run_315c90(', 'settled_original(', 1))
            fixtures.append('void run_315c90(WorldState &s) { settled_original(s); if (after_settled) after_settled(s); }')
        else:
            fixtures.append(body)
    fixtures.append('void run_315cb0(WorldState &s) { if (!wake) throw std::logic_error("Unexpected wake"); wake(s); }')
    fixtures.append(selected(source,placement.pin_packed_operands(original)).replace('{\n','{\n'+placement.HOOK,1))
    for name in ('1d9080','1d9100'):
        if not visits.live.admitted(source,name):
            raise ValueError(f'Unrecognized item-light source {name}')
        found = visits.live.body(source,name)
        body = selected(source,found[0])
        fixtures.append(selected(source,visits.live.reference(name,found)))
        fixtures.append(body.replace('{\n','{\n'+visits.live.prefix(name,found)+'\n',1))
    path = work / 'motion_scene.inc'
    path.write_text('\n'.join(fixtures)+'\n')
    return sha(path)


def cases(image):
    rng = random.Random(0x3239f0)
    for i in range(48):
        banks = {a: bytearray(n) for a,n in REGIONS}
        def put(address, *words):
            base = next(a for a, page in banks.items() if a <= address < a + len(page))
            struct.pack_into('<'+'I'*len(words), banks[base], address-base, *words)
        for addr in (0x41c3b0,0x46a0cc,0x46a0d0,0x46a0e4,0x46a0e8,0x46a180,0x461960):
            put(addr, int.from_bytes(image.read(addr,4), 'little'))
        entry = PARENTS[i//16]
        vector, rotation = HEAP+0x100, HEAP+0x120
        record, rows = HEAP+0x200, HEAP+0x300
        body, motion, table = HEAP+0x600, HEAP+0x800, HEAP+0xa00
        top = STACK + (0x1010 if i&1 else 0x2010) + i%16
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[4] = top
        put(body+0x3c, motion, 0, 0)
        put(motion, table)
        put(table+0x50, *TARGETS)
        put(motion+0x40, *(rng.getrandbits(32) for _ in range(8)))
        put(motion+0x30, 0,0,0,0x3f800000)
        put(motion+0x70, 0x3e800000,0xc0000000,0,0)
        rc = i % 4
        if entry == 0x2e58f0:
            rc = 0
            put(top, 0x63000000, vector, rotation, 0x3f800000, body)
            put(vector, 0x40000000+i, 0x3f800000, 0xc0400000, 0x3f800000)
            put(0x48d4f4, int(i%2 or not 8 <= i < 14))
            banks[0x46e000][0xc98:0xca2] = image.read(0x46ec98,10)
            values = (0x3f000000,0xc0200000,1,0x80000000,0x7f800000,0xff800000,0x7fc0bada,0xff804321)
            put(motion+0x20, *(values[(i+axis)%8] for axis in range(4)))
            if i < 8:
                put(rotation, 0,0,0,0x3f800000)
            else:
                put(rotation, 0x3f800000,0,0,0 if i%2 else 0x3f800000)
            sites = SITES[:2]
        else:
            index = i % 4
            put(top, 0x63000000, record)
            put(record+0x70,rows)
            put(rows + 0x60*index + 0x40,body)
            values = (0x3f800000,0xc0200000,0x3e800000,0,0x80000000,1,0x807fffff,
                      0x7fc01234,0xff807328,0x7f800000,0xff800000,0x7f7fffff)
            put(vector, *(values[(i+d)%len(values)] for d in range(3)))
            gp[0], gp[1] = (vector,index) if entry == 0x1d9080 else (index,vector)
            sites = (SITES[i//16+1],)
        yield dict(id=i, name=f'motion-{entry:x}-{i}', entry=entry, sites=sites, stop_before_entries=[0x63000000],
                   max_steps=2000, strict_writes=True, gp=gp, eflags=0x202 | (rng.getrandbits(32)&0x8d5),
                   xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in gp], live_x87=[], matrix=vector if entry==0x2e58f0 else record,
                   source=rotation if entry==0x2e58f0 else 0,
                   before_fp=[(0x27f if 8 <= i < 14 else (0x7f,0x27f,0x37f)[i%3]) | (rc<<10), i&63,
                              0x1f80 | (rc<<13) | (i&63) | (0x8040 if i&4 else 0)],
                   banks=[dict(address=k,before=data.hex()) for k,data in banks.items()])


def physical(xbe, work):
    if sha(xbe) != PIN:
        raise ValueError('Expected original Xbox TU1.5 image')
    image = Xbe(xbe)
    for index,site in enumerate(SITES):
        local = (0x40,0x20,0x10,0x10)[index]
        target = TARGETS[index%2]
        if (image.read(site-10,13).hex() != f'8b4e3c8b118d4424{local:02x}50ff52{0x50+4*(index%2):02x}' or
                image.read(target,14).hex() != f'8b4424040f28000f2941{0x40+16*(index%2):02x}c20400'):
            raise ValueError(f'Changed original motion call at {site:x}')
    rows = list(cases(image))
    original, proof = physical_original(image, rows, work,
        entries=(*PARENTS,*TARGETS,0x2e5810,0x315c90,0x2e56a0,0x1e1010,0x2e5760,0x32ccd8,0x33210c,0x32ccf5,0x33212f,0x332047,0x332099,0x3320b0,0x332122), regions=REGIONS,
        trace_calls=[dict(entry=target,arguments=1,gp=True,xmm=True) for target in TARGETS], capture_boundary_x87=True)
    stores = calls = 0
    for row,end in zip(rows, original['cases'], strict=True):
        top = row['gp'][4]
        adjust = 4 if row['entry'] == 0x2e58f0 else 8
        if (not end['completed'] or end['id'] != row['id'] or end['boundary_x87'] or
                end['stopped_at'] != 0x63000000 or end['boundary_gp'][4] != top+adjust):
            raise ValueError(f'Incomplete original {row["name"]}')
        events = []
        for w in end['writes']:
            # The host observer sees each MOVAPS as two ordered 64-bit stores.
            for off in range(0, len(w['written'])//2, 8):
                events.append([w['instruction'], w['address'] + off,
                               w['before'][2*off:2*off+16], w['written'][2*off:2*off+16]])
        if row['entry'] == 0x2e58f0:
            transfer = [(r['instruction'],r['address']) for r in end['reads']
                        if r['instruction'] in (0x2e5819,0x2e581f,0x2e58e2)]
            sp = ((top-4)&~15)-0x50
            if transfer != [(0x2e5819,sp-4),(0x2e581f,sp-8),(0x2e58e2,sp-12)]:
                raise ValueError('Placement arguments or RET 8 lost')
        for site,call in zip(row['sites'], end['calls'], strict=True):
            index = SITES.index(site)
            angular = index%2
            target = TARGETS[angular]
            local = (0x40,0x20,0x10,0x10)[index]
            sp = call['gp'][4]
            vector = sp+8+local
            reads = [(r['instruction'],r['address'],r['bytes']) for r in end['reads']
                     if r['instruction'] == site or target <= r['instruction'] < target + 14]
            pair = [(e[0],e[1],e[3]) for e in events if e[0] in (site-1,site,target+7)]
            destination = HEAP+0x840+16*angular
            if (call['entry'] != target or call['gp'][:3] != [vector,HEAP+0x800,HEAP+0xa00] or
                    call['arguments'] != [vector] or reads != [(site,HEAP+0xa50+4*angular,4),
                    (target,sp+4,4), (target+4,vector,16), (target+11,sp,4)] or
                    pair[:2] != [(site-1,sp+4,struct.pack('<I',vector).hex()),
                                 (site,sp,struct.pack('<I',site+3).hex())] or
                    [(pc,p) for pc,p,_ in pair[2:]] != [(target+7,destination),(target+7,destination+8)]):
                raise ValueError(f'Unexpected call effects at {site:x}')
            calls += 1
        row['angle'] = any(event[0] == 0x2e59c8 for event in events)
        row['eligible'] = row['angle'] and row['before_fp'][0] == 0x27f
        row.update(final_gp=end['boundary_gp'], final_xmm=end['boundary_xmm'],
                   final_fp=end['after_fp'], final_eflags=end['boundary_eflags'], writes=events)
        stores += len(events)
    proof.update(ordered_stores=stores, setters=calls, full_entries=len(rows),
                 cases_sha256=hashlib.sha256(json.dumps(rows,sort_keys=True).encode()).hexdigest())
    return rows, proof

def angle_cases(image):
    values = (0, 1, 0x7fffff, 0x800000, 0x349ff050, 0x3d123456, 0x3effffff, 0x3f000000,
              0x3f3504f3, 0x3f7ffffe, 0x3f7fffff, 0x3f800000, 0x80000000, 0xbf000000,
              0x7fc01817, 0x7f804141)
    rng = random.Random(0x32ccd8)
    for i in range(4*len(values)):
        input_bits = values[i%len(values)]
        kind = i//len(values)
        cw = (0x27f,0x27f,0x37f,0x87f)[kind]
        policy = int(kind != 0 or (input_bits & 0x7fffffff) > 0x3f800000)
        top = STACK + (0x1000 if i&1 else 0x2000) + (i%3)*16
        banks = {address:bytearray(size) for address,size in REGIONS}
        banks[0x46e000][0xc98:0xca2] = image.read(0x46ec98,10)
        struct.pack_into('<I',banks[0x48d000],0x4f4,policy)
        struct.pack_into('<I',banks[STACK],top-STACK+28,input_bits)
        struct.pack_into('<III',banks[STACK],top-STACK,0x63000000,0,0)
        gp = [rng.getrandbits(32) for k in range(8)]
        gp[4] = top
        yield dict(id=i+48,name=f'angle-{i}', entry=0x2e59c4, sites=[], angle=True, stop_before_entries=[0x2e59cd],
                   max_steps=300, strict_writes=True, gp=gp, eflags=0x202 | (rng.getrandbits(32)&0x8d5),
                   xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in gp], live_x87=[], matrix=0,source=0,
                   before_fp=[cw,0x100|(i&63),0x1f80 | ((i%4)<<13) | (i&63) | (0x8040 if i&4 else 0)],
                   policy=policy, eligible=cw==0x27f and input_bits<0x3f800000, bits=input_bits,
                   banks=[dict(address=k,before=data.hex()) for k,data in banks.items()])


def angles(image, work):
    if image.read(0x2e59c4,9).hex() != 'd944241ce80b730400':
        raise ValueError('Original angle caller changed')
    rows = list(angle_cases(image))
    home = work / 'angle'
    home.mkdir()
    physical, proof = physical_original(image,rows,home,entries=(0x2e58f0,0x32ccd8,0x33210c,0x32ccf5,0x33212f,
        0x332047,0x332099,0x3320b0,0x332122),regions=REGIONS,return_x87=True,capture_boundary_x87=True,
        trace_calls=[dict(entry=0x32ccd8,arguments=0,gp=True,xmm=True,x87_delta=1)],trace_extended=True)
    for row,end in zip(rows,physical['cases'],strict=True):
        if (not end['completed'] or end['boundary_gp'][4] != row['gp'][4] or
                end['stopped_at'] != 0x2e59cd or end['id'] != row['id'] or len(end['calls']) != 1):
            raise ValueError(f'Original angle did not return: {row["name"]}')
        if row['eligible'] and [i['instruction'] for i in end['writes']] != [
                0x2e59c8,0x32ccdb,0x32ccde,0x32cce3,0x32ccf5,0x32ccf7]:
            raise ValueError('Wrong original angle store path')
        row.update(final_gp=end['boundary_gp'], final_xmm=end['boundary_xmm'],
                   final_fp=end['after_fp'], final_eflags=end['boundary_eflags'], final_x87=end['boundary_x87'],
                   writes=[[w[k] for k in ('instruction','address','before','written')] for w in end['writes']])
    proof.update(ordered_stores=sum(len(row['writes']) for row in rows),
                 direct=sum(row['eligible'] for row in rows),
                 cases_sha256=hashlib.sha256(json.dumps(rows,sort_keys=True).encode()).hexdigest())
    return rows,proof


def check(args, report, work):
    report['scene_fixture'] = install(work)
    rows, proof = physical(args.xbe, work)
    report['physical'] = proof
    more, report['angles'] = angles(Xbe(args.xbe), work)
    rows.extend(more)
    fixture, binary = work / 'cases.json', work / 'check'
    fixture.write_text(json.dumps(rows, separators=(',', ':')))
    cmd = [args.compiler, '-std=c++20', '-DHALO2_NATIVE_FRAME_TICK=1', '-DHALO2_NATIVE_FRAME_MOTION_VECTOR=1', '-DNDEBUG',
           '-O1' if args.sanitizers else '-O3', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
           '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread', '-Wno-ignored-attributes',
           '-I'+str(work), '-I'+str(ROOT/'include'), '-I'+str(ROOT/'src'), '-I'+str(ROOT/'tests'),
           str(TEST), *map(str, STORAGE), '-o', str(binary)]
    if not args.without_center:
        cmd.append('-DHALO2_NATIVE_FRAME_MOTION_CENTER=1')
    if args.sanitizers:
        report['traced_window_sha256'] = visits.instrument(work)
        cmd += ['-DMOTION_DIRECT_TRACE=1', '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                '-fno-omit-frame-pointer', '-no-pie', '-fno-pie']
    report['command'] = cmd
    subprocess.run(cmd, check=True, timeout=480)
    base = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
    base['HALO2_NATIVE_FRAME_TICK_STATS'] = '1'
    for control in ('','FRAME_MOTION_CENTER','FRAME_MOTION_ANGLE','TINY_LEAVES','VERIFY_TINY_LEAVES',*CONTROLS):
        env = dict(base)
        if control:
            key = ('HALO2_' if control.startswith(('VERIFY_', 'CENSUS_', 'INSTRUCTION_CENSUS')) else 'HALO2_REFERENCE_') + control
            env[key] = '1'
        measure = args.benchmark is not None and control in ('','FRAME_MOTION_ANGLE')
        run = ['taskset', '-c', str(args.benchmark)] if measure else []
        vector_on = control in ('','FRAME_MOTION_CENTER','FRAME_MOTION_ANGLE','TINY_LEAVES','VERIFY_TINY_LEAVES')
        center_on = vector_on and control != 'FRAME_MOTION_CENTER' and not args.without_center
        angle_on = control in ('','FRAME_MOTION_CENTER')
        run.extend([str(binary), str(fixture), str(int(vector_on)), str(int(center_on)), str(int(angle_on))])
        if measure:
            run.append('cost')
        p = subprocess.run(run, env=env, timeout=240, capture_output=True, text=True)
        if p.returncode:
            raise RuntimeError(f'Motion vector {control or "direct"} failed ({p.returncode}) {p.stderr[-2000:]}')
        counts = json.loads(p.stdout)
        timing = counts.pop('timing')
        expected = proof['setters'] if vector_on else 0
        centers = 16 if center_on else 0
        active = sum(r['eligible'] for r in rows) if angle_on else 0
        if (counts['angle_direct'] != active or counts['angle_checked']+active != sum(r['angle'] for r in rows)
                or counts['direct'] != expected or counts['calls'] != expected or
                counts['kinds'] != [expected//4]*4 or counts['checked'] + expected != proof['setters']
                or counts['physical'] != len(rows) * (2 if vector_on else 1)
                or counts['center_calls'] != centers or counts['center_direct'] != centers or counts['center_checked'] + centers != 16):
            raise ValueError('Wrong activation or physical count')
        if vector_on:
            if any(counts[k] != proof['ordered_stores'] + report['angles']['ordered_stores'] for k in ('guarded', 'interrupted', 'stores')):
                raise ValueError('Observer or guard coverage incomplete')
            if center_on and not all(counts[k] for k in ('center_policy','center_source','center_refused')):
                raise ValueError('Missing rotation refusal')
            if angle_on and not all(counts[k] for k in ('angle_policy','angle_source','angle_refused')):
                raise ValueError('Missing angle refusal')
            if not all(counts[k] for k in ('callbacks','policy','target','refused','source')):
                raise ValueError('Missing negative control')
            if counts['contexts'] != expected or (args.sanitizers and counts['direct_stores'] != expected*4 + centers*15 + active*6):
                raise ValueError('Missing linear context or direct store')
        report['controls'][control or 'direct'] = counts
        if measure:
            if set(timing) != {f'{i}-{m}' for i in (0,8,16,32,55,71,87) for m in ('setter','changed')}:
                raise ValueError('Timing cases missing')
            report['cost' if not control else 'without_angle_cost'] = dict(cpu=args.benchmark,clock='CLOCK_THREAD_CPUTIME_ID',
                scope='Three full SceneDevice callers and direct CRT windows, minimal required owner. Alternating 700 runs per batch. '
                      'Concurrent activity. No live or frame time estimate.',
                samples={key:visits.analyze(values) for key,values in timing.items()})
    if report['sources'] != sources():
        raise ValueError('Motion vector sources changed during comparison')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--without-center', action='store_true')
    parser.add_argument('--benchmark', nargs='?', type=int, const=4, metavar='CPU')
    args = parser.parse_args()
    if args.benchmark is not None and args.sanitizers:
        parser.error('Run timing separately from the instrumented sanitizer build')
    report = dict(scope='Original TU1.5 full 2E58F0 zero and nonzero angles, 1D9080 and 1D9100 with both motion setters. '
                        'Independent physical i386, ordered checked writes, callbacks and faults.',
                  sources=sources(), xbe=sha(args.xbe), passed=False, sanitized=args.sanitizers, center_bound=not args.without_center,
                  retained_large_artifacts=[], controls={})
    args.report.parent.mkdir(parents=True, exist_ok=True)
    try:
        with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as directory:
            check(args, report, Path(directory))
        report['passed'] = True
        print(json.dumps(report['controls']['direct']))
    finally:
        args.report.write_text(json.dumps(report, indent=2)+'\n')


if __name__ == '__main__':
    main()
