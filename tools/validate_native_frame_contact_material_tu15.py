#!/usr/bin/env python3
"""Check 185578 through 185592 and the genuine 1F66D0 query against English TU1.5."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import re
import statistics
import struct
import subprocess
import tempfile

from validate_native_collection_polygon_tu15 import ROOT, STORAGE
from validate_native_node_rebuild_transfer_tu15 import PIN, Xbe, physical_original, sha
import native_frame_misc_replacements as misc
import native_world_object_queries_replacements as queries

RUNTIME = ROOT / 'src/physics/runtime'
DATA, STACK = 0x61000000, 0x62000000
REGIONS = ((0x4ec000, 4096), (0x4f0000, 4096), (0x55d000, 4096), (DATA, 4096), (STACK, 8192))
REFERENCE = 'REFERENCE_FRAME_CONTACT_MATERIAL'


def physical(image, work):
    rng = random.Random(0x18557e)
    if image.read(0x18557e, 5) != b'\xe8' + struct.pack('<i', 0x1f66d0 - 0x185583):
        raise ValueError('Unexpected original 18557E CALL')
    rows = []
    for i in range(96):
        pages = {p: bytearray(rng.randbytes(n)) for p, n in REGIONS}
        def put(at, value, size=4):
            base = next(b for b, n in REGIONS if b <= at and at + size <= b + n)
            pages[base][at-base:at-base+size] = value.to_bytes(size, 'little')
        sp = STACK + 0x400 + (i & 3)
        shape, collector, outputs = DATA + 0x100, DATA + 0x200, DATA + 0x300
        variant = i // 12
        tag = 0xdabe0002 if i % 3 == 0 else 0xffffffff
        key = 0xffff if i % 3 == 2 else (0xfffe if i & 4 else (i % 4))
        offset = (key if key < 0x8000 else key-0x10000)*20
        material = 0x600 if variant == 3 else rng.getrandbits(16)
        if variant == 1: shape = sp - 8 - 28   # initial tag aliases future saved ESI
        if variant == 2: shape = sp + 20 - 24  # material output overwrites the consumed key
        if variant == 3: collector = sp + 20 - 8  # forwarded C+8 changes after the child
        if variant == 4: outputs = sp - 16     # publication overlaps saved ESI
        if variant == 5: outputs = sp - 12     # publication overlaps the CALL residue
        if variant == 6: outputs = sp + 12     # publication aliases the two-byte result
        if variant == 7: sp = STACK + 4092 + (i & 3)  # valid accesses on separate pages
        slot = 60 * (i % 4) if variant < 4 else 0
        put(shape + 28, tag)
        put(shape + 24, key, 2)
        put(collector + 8, outputs)
        put(0x55d728, material if i % 3 == 2 else rng.getrandbits(16), 2)
        put(0x4f0414, DATA + 0xa00)
        put(DATA + 0xa28, DATA + 0xb00)
        put(DATA + 0xb5c, DATA + 0xc00)
        put(0x4ecc18, DATA + 0xd00)
        put(DATA + 0xd10, DATA + 0xe00)
        put(DATA + 0xc00 + offset + 16, material, 2)
        put(DATA + 0xe00 + offset + 8, material, 2)
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[3], gp[4], gp[5], gp[7] = shape, sp, collector, slot
        rows.append(dict(id=i, name=f'material-{variant}-{i}', entry=0x185578, gp=gp, variant=variant,
            eflags=0x202 | (rng.getrandbits(12) & 0x8d5), xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in gp],
            before_fp=[(0x7f,0x27f,0x37f)[i % 3] | ((i & 3) << 10), ((i % 8) << 11) | (i & 63) | 0x4100,
                       0x1f80 | ((i & 3) << 13) | (i & 63) | (0x8040 if i & 4 else 0)],
            live_x87=[], matrix=0, source=0, max_steps=64, stop_before_entries=[0x18558e],
            banks=[dict(address=p,before=block.hex()) for p,block in pages.items()]))
    # At the first cut the instance branch still carries SHL ECX,4's undefined AF.
    # The real parent TEST overwrites it without reading it before its ZF branch.
    if image.read(0x1f66ec, 3) != b'\xc1\xe1\x04' or image.read(0x185592, 2) != b'\x84\xc0':
        raise ValueError('Material flag producers changed')
    rows += [dict(row,id=row['id']+96,stop_before_entries=[0x185594]) for row in rows]
    result, proof = physical_original(image, rows, work, entries=(0x185190,0x1f66d0),
        regions=REGIONS, capture_boundary_x87=True, preserve_x87_prefix=True)
    for row, end in zip(rows, result['cases'], strict=True):
        if (not end['completed'] or end['id'] != row['id'] or len(end['writes']) != 4 or
                end['stopped_at'] != row['stop_before_entries'][0] or end['boundary_x87']):
            raise ValueError('Physical caller did not reach expected boundary at ' + row['name'])
        out = end['writes']
        if [x['instruction'] for x in out] != [0x18557e,0x1f66d6,(0x1f6702,0x1f6725,0x1f672a)[row['id']%3],0x185589]:
            raise ValueError('Physical store order changed at ' + row['name'])
        row.update(final_gp=end['boundary_gp'], final_xmm=end['boundary_xmm'], final_fp=end['after_fp'],
                   final_eflags=end['boundary_eflags'],
                   writes=[[x[k] for k in ('instruction','address','before','written')] for x in out])
    for before,after in zip(rows[:96],rows[96:],strict=True):
        # Between the two cuts only AL and the arithmetic flags change.
        if (any(before[k] != after[k] for k in ('writes', 'final_xmm', 'final_fp')) or
                before['final_gp'][1:] != after['final_gp'][1:] or
                (before['final_gp'][0] ^ after['final_gp'][0]) & ~255):
            raise ValueError('Publication differs across physical boundaries')
        after['publication_flags'] = before['final_eflags']
        after['publication_eax'] = before['final_gp'][0]
    proof.update(ordered_stores=4*len(rows), original_cases=len(rows),
                 flag_boundaries=['18558e before acceptance load','185594 before JE'],
                 cases_sha256=hashlib.sha256(json.dumps(rows,sort_keys=True).encode()).hexdigest())
    return rows[96:], proof


def bindings(work):
    live = (ROOT/'src/physics/physics_live_support_tu15_generated.cpp').read_text()
    canonical = (RUNTIME/'physics_world_runtime_generated.cpp').read_text()
    registry = (ROOT/'src/physics/physics_live_entries_tu15.hpp').read_text()
    world = (ROOT/'src/physics/physics_live_world_tu15.cpp').read_text()
    installed, names = queries.install(canonical, canonical)
    if ('1f1de0' not in names or 'native_object_queries::Material<ObservedWorldState>{{s}}.material()' not in installed or
            registry.count('{0x1f66d0u,0x1f1de0u,Module::World}') != 1):
        raise ValueError('Wrong selected World material owner')
    for anchor in ('#include "physics/runtime/native_tu15_frame_contact_material_scope.hpp"',
                   'std::optional<native_frame_contact_material::Scope<Impl>> contact_material;',
                   'contact_material.emplace(frame,active,*this,fp);',
                   'case Module::World:source_run_physics_world_runtime_selected_observations('):
        if world.count(anchor) != 1:
            raise ValueError('Missing World binding ' + anchor)
    route = re.search(r'^static void dispatch\(.*\)\{.*$', live, re.M)[0]
    if ('case 0x1f66d0u:' in route or 's.required(site,target,tail);' not in route or
            not misc.admitted(live, '185190') or
            live.count('s.push(0x18557eu,0x185583u);dispatch(s,target,0x18557eu,false);') != 1):
        raise ValueError('Missing original 18557E parent route')
    parent = (RUNTIME/'native_tu15_physics_capsule_sweep_systems.hpp').read_text()
    first = parent.index('const auto mat_ptr = frame.call_1f66d0(kept);')
    last = parent.index('if (!frame.bsp_accepted(acc))', first)
    snippet = parent[first:last]
    if snippet.count('memory.load') != 3 or snippet.count('memory.store16') != 1:
        raise ValueError('Unexpected material publication')
    if snippet.count('const auto acc = ') != 1:
        raise ValueError('Missing parent acceptance load')
    snippet = snippet.replace('const auto acc = ',
        'publication_eax = frame.gp[0]; publication_flags = state.other_flags | frame.flags.bits();\n        const auto acc = ')
    (work/'contact_material_publication.inc').write_text(snippet + '(void)frame.bsp_accepted(acc);\n')


def benchmark(binary, fixture, clean, cpu):
    samples = []
    pin = ['taskset','-c',str(cpu)] if cpu is not None else []
    for i in range(11):
        pair = {}
        for mode in (('direct','required') if i % 2 else ('required','direct')):
            env = clean if mode == 'direct' else {**clean, 'HALO2_' + REFERENCE:'1'}
            record = json.loads(subprocess.check_output([*pin,binary,fixture,'bench'],env=env,timeout=90))
            if record['calls'] != 120000 or record['direct'] != (mode == 'direct'):
                raise ValueError('Incomplete material comparison')
            pair[mode] = record['ns']
        samples.append(pair)
    return dict(scope='Original parent CALL through material and publication and acceptance TEST. Three branches equally weighted. '
                      'Standalone services and World validation double. Excludes the World registry and frame time.',
                calls_per_run=120000, cpu=cpu, samples_ns_per_call=samples,
                branches=['instance','global','default'],
                median_ns_per_call={k:[statistics.median(p[k][i] for p in samples) for i in range(3)]
                                    for k in ('required','direct')},
                direct_minus_required_quartiles_ns=[statistics.quantiles(
                    [p['direct'][i] - p['required'][i] for p in samples], n=4, method='inclusive') for i in range(3)],
                wins=[sum(p['direct'][i] < p['required'][i] for p in samples) for i in range(3)])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',required=True,type=Path)
    parser.add_argument('--xbe',required=True,type=Path)
    parser.add_argument('--compiler',default='c++')
    parser.add_argument('--sanitizers',action='store_true')
    parser.add_argument('--benchmark',action='store_true')
    parser.add_argument('--cpu',type=int)
    args = parser.parse_args()
    if sha(args.xbe) != PIN:
        raise ValueError('Expected original English TU1.5')
    test = ROOT/'tests/native_tu15_frame_contact_material_tests.cpp'
    files = [Path(__file__).resolve(),test,test.with_name('native_tu15_motion_transfer_common.hpp'),
             Path(misc.__file__),Path(queries.__file__),*STORAGE]
    files.extend(ROOT/x for x in (
        'src/physics/physics_live_support_tu15_generated.cpp','src/physics/physics_live_world_tu15.cpp',
        'src/physics/physics_live_entries_tu15.hpp','src/runtime/source_runtime_write_protection.inc',
        'include/halo2/detail/physics_scalar_memory.hpp','include/halo2/physics_contact_record.hpp',
        'include/halo2/physics_contact_runtime.hpp','include/halo2/source_runtime_memory.hpp',
        'include/halo2/source_runtime_write_protection.hpp','tools/validate_native_tu15_prt_helpers.py',
        'tools/observe_native_campaign_ai_vector_math_tu15.cpp','tools/native_physics_wake_replacements.py'))
    files.extend(RUNTIME/x for x in ('physics_contact_runtime_internal.hpp','physics_step_internal.hpp',
        'physics_world_runtime_internal.hpp','physics_world_runtime_generated.cpp'))
    files.extend(RUNTIME/('native_tu15_'+x+'.hpp') for x in ('frame_tick','frame_contact_material',
        'frame_contact_material_scope','object_queries_frame','observed_contact_frame','motion_transfer_policy',
        'object_tick','required_owner_policy','physics_capsule_sweep','physics_capsule_sweep_systems'))
    def hashes():
        return {str(p.relative_to(ROOT)):sha(p) for p in files}
    report = dict(passed=False,source_sha256=hashes(),xbe_sha256=PIN,sanitizers=args.sanitizers,
                  modes={},retained_large_artifacts=[])
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as directory:
        work = Path(directory)
        report['scratch'] = directory
        print('Material tests',directory,flush=True)
        bindings(work)
        rows, report['physical'] = physical(Xbe(args.xbe),work)
        fixture,binary = work/'cases.json',work/'material'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler,'-std=c++20','-DHALO2_NATIVE_FRAME_TICK=1','-DNDEBUG',
                   '-O1' if args.sanitizers else '-O3','-fno-fast-math','-frounding-math','-ffp-contract=off',
                   '-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-pthread','-Wno-ignored-attributes',
                   '-I'+str(ROOT/'include'),'-I'+str(ROOT/'src'),'-I'+directory,str(test),
                   *map(str,STORAGE),'-o',str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined','-fno-sanitize-recover=all',
                            '-fno-omit-frame-pointer','-fno-pie','-no-pie'))
        report['command'] = command
        subprocess.run(command,check=True,timeout=480)
        clean = {k:v for k,v in os.environ.items() if not k.startswith('HALO2_')}
        for switch in ('',REFERENCE,'REFERENCE_PHYSICS_CAPSULE_SWEEP','VERIFY_PHYSICS_CAPSULE_SWEEP',
                       'REFERENCE_OBJECT_QUERIES','REFERENCE_NATIVE_FRAME_TICK','REFERENCE_INSTRUCTION_CALLBACKS',
                       'REFERENCE_LITERAL_INSTRUCTIONS','REFERENCE_SOURCE_CALL_WORD_STORES',
                       'REFERENCE_SCALAR_VECTOR_READS','INSTRUCTION_CENSUS','CENSUS_NATIVE_BRIDGES'):
            env = {**clean,'HALO2_NATIVE_FRAME_TICK_STATS':'1'}
            if switch:
                env['HALO2_'+switch] = '1'
            run = subprocess.run([binary,fixture,'check'],env=env,timeout=120,capture_output=True,text=True)
            if run.returncode:
                raise ValueError(f'{switch or "direct"} {run.stderr[-2500:]}')
            result = json.loads(run.stdout)
            if bool(result['calls']) == bool(switch) or bool(run.stderr) == bool(switch):
                raise ValueError(f'Unexpected material counters for {switch or "direct"}')
            report['modes'][switch or 'direct'] = result
        if args.benchmark:
            report['benchmark'] = benchmark(binary,fixture,clean,args.cpu)
        changed = [p for p,h in hashes().items() if h != report['source_sha256'][p]]
        if changed:
            raise ValueError(f'Inputs changed during comparison {changed}')
        print(report['modes']['direct'])
    report['passed'] = True
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    main()
