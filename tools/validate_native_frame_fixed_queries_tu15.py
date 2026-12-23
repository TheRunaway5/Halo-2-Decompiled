#!/usr/bin/env python3
"""Compare the six live virtual query calls to the original TU1.5 instructions."""
import argparse
import hashlib
import json
import os
import random
import re
import statistics
import struct
import subprocess
import tempfile
from pathlib import Path

import native_frame_misc_replacements as misc
import native_object_component_tick_replacements as tick
import native_particle_birth_interface_replacements as birth
from validate_native_node_rebuild_transfer_tu15 import PIN, Xbe, physical_original, sha
from validate_native_collection_polygon_tu15 import ROOT, STORAGE

RUNTIME = ROOT / 'src/physics/runtime'
COMPONENT = RUNTIME / 'native_tu15_object_component_tick.hpp'
LIVE = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
SCENE = ROOT / 'src/rendering/renderer/source_scene_device_constructor_tu15_generated.cpp'
PARTICLE = ROOT / 'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp'
WORLD = ROOT / 'src/physics/physics_live_world_tu15.cpp'
TEST = ROOT / 'tests/native_tu15_frame_fixed_queries_tests.cpp'
SITES = {
    0x1d705e: (LIVE, 2, 24, (0x2e8cf0, 0x31dd70, 0x31ede0)),
    0x1d721c: (LIVE, 0, 24, (0x2e8cf0, 0x31dd70)),
    0x1d9f87: (LIVE, 2, 24, (0x2e8cf0, 0x31dd70, 0x31ede0)),
    0x11826c: (SCENE, 0, 24, (0x31edf0,)),
    0x1d8ec2: (LIVE, 2, 24, (0x2e8cf0, 0x31dd70)),
    0x25126e: (PARTICLE, 0, 20, (0x1cb030,)),
}
TARGETS = {0x2e8cf0: 4, 0x31dd70: 5, 0x31edf0: 6, 0x31ede0: 7, 0x1cb030: -1}
DATA, STACK = 0x61000000, 0x62000000
REGIONS = ((DATA, 4096), (STACK, 4096))


def validate_dispatch(raw, path):
    route = re.search(r'^static void dispatch\(.*\)\{.*$', raw, re.M)[0]
    if 's.required(site,target,tail);' not in route:
        raise ValueError('Missing required owner')
    if path == LIVE:
        own = {int(s, 16) for s in re.findall(r'case 0x([0-9a-f]+)u:', route)}
    else:
        selector = re.search(r'^std::uint32_t selected\(.*$', raw, re.M)[0]
        actual = {int(x, 16): int(y, 16) for x, y in
                  re.findall(r'case 0x([0-9a-f]+)u:return 0x([0-9a-f]+)u;', selector)}
        own = {actual[int(s, 16)] for s in re.findall(r'if\(target==selected\(0x([0-9a-f]+)u,', route)}
    for site, (source, reg, field, targets) in SITES.items():
        if source != path:
            continue
        def operand(word):
            return f'0x{word:x}u' if source == LIVE else f'selected(0x{word:x}u,s.image)'
        if source != LIVE and (actual[field] != field or actual[site+3] != site+3):
            raise ValueError('Wrong selected field or return PC')
        line = (f'const auto target=r(s.memory,({operand(field)}+s.gp[{reg}]),4);'
                f's.push(0x{site:x}u,{operand(site+3)});dispatch(s,target,0x{site:x}u,false);')
        if not own or any(t in own for t in targets) or raw.count(line) != 1:
            raise ValueError(f'Changed TU1.5 method or caller {site:x}')


def bindings(work):
    world = WORLD.read_text()
    for hook in ('#include "physics/runtime/native_tu15_frame_fixed_queries_scope.hpp"',
                 'std::optional<native_frame_fixed_queries::Scope<Impl>> fixed_queries;',
                 'fixed_queries.emplace(frame,active,*this,fp);',
                 'native_object_queries::required_result(m,a,fp,services(),o,c.target,value);'):
        if world.count(hook) != 1:
            raise ValueError(f'Missing World binding {hook}')
    sources = {p: p.read_text() for p in (LIVE, SCENE, PARTICLE)}
    prefix = birth.prefix_helper()
    if (not tick.replace_object_component_tick(sources[LIVE]) or
            not misc.admitted(sources[LIVE], '1d9f50') or not misc.admitted(sources[LIVE], '1d8eb0') or
            not misc.admitted(sources[SCENE], '1181f0') or not prefix.admitted(sources[PARTICLE], prefix.world_helper())):
        raise ValueError('Missing native frame caller')
    for source, text in sources.items():
        validate_dispatch(text, source)
    controls = []
    for site, (source, _, _, _) in SITES.items():
        changed = sources[source].replace(f'dispatch(s,target,0x{site:x}u,false);',
                                          f'dispatch(s,target,0x{site:x}u,true);')
        try:
            validate_dispatch(changed, source)
        except ValueError:
            controls.append(hex(site))
        else:
            raise ValueError(f'Changed {site:x} admitted')
    # Expose the original call_motion_type body to the standalone fixture.
    component = COMPONENT.read_text()
    if component.count('class Frame {') != 1:
        raise ValueError('Missing component caller')
    (work / 'component_tick.inc').write_text(component.replace('class Frame {', 'struct Frame {'))
    return controls


def physical(image, work):
    rng = random.Random(0x1d705e)
    rows = []
    for target, value in TARGETS.items():
        expected = b'\x83\xc8\xff\xc3' if value == -1 else b'\xb8' + struct.pack('<I', value) + b'\xc3'
        if image.read(target, len(expected)) != expected:
            raise ValueError('Expected the original fixed-result instruction and RET')
    for variant in range(8):
        for site, (_, base, offset, targets) in SITES.items():
            if image.read(site, 3) != bytes([0xff, 0x50 + base, offset]):
                raise ValueError(f'Expected original virtual CALL at {site:x}')
            for target in targets:
                pages = {p: bytearray(rng.randbytes(n)) for p, n in REGIONS}
                sp = STACK + 0x400 + (variant & 3)
                table = sp - 4 - offset if variant >= 4 else DATA + 0x600
                slot = table + offset
                def put(at, value):
                    p = at & ~4095
                    struct.pack_into('<I', pages[p], at-p, value)
                put(slot, target)
                gp = [rng.getrandbits(32) for _ in range(8)]
                gp[base], gp[4] = table, sp
                put(sp, 0x63000000)
                entry = site
                stop = site + (6 if site == 0x1d9f87 else 3)
                if site == 0x1d8ec2:
                    # Include the complete motion-kind caller and its RET.
                    entry, stop = 0x1d8eb0, 0x63000000
                    gp[0], gp[1] = 0, DATA + 0x100
                    put(gp[1] + 0x70, DATA + 0x200)
                    put(DATA + 0x240, DATA + 0x300)
                    put(DATA + 0x33c, DATA + 0x380)
                    put(DATA + 0x380, table)
                i = len(rows)
                rows.append(dict(id=i, name=f'{site:x}-{target:x}-{variant}', entry=entry, site=site, target=target,
                    base=base, slot=slot, gp=gp, eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                    xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in gp],
                    before_fp=[(0x7f,0x27f,0x37f)[i % 3] | ((i & 3) << 10), (variant << 11) | (i & 63) | 0x4100,
                               0x1f80 | ((i & 3) << 13) | (i & 63) | (0x8040 if i & 4 else 0)],
                    live_x87=[], matrix=0, source=0, max_steps=32, stop_before_entries=[stop],
                    banks=[dict(address=p,before=block.hex()) for p,block in pages.items()]))
    owners = (0x1d6fb0, 0x1d9f50, 0x1181f0, 0x1d8eb0, 0x250c60)
    results, proof = physical_original(image, rows, work, entries=(*owners, *TARGETS),
                                       regions=REGIONS, capture_boundary_x87=True, preserve_x87_prefix=True)
    for row, end in zip(rows, results['cases'], strict=True):
        if (not end['completed'] or end['id'] != row['id'] or len(end['writes']) != 1 or
                end['stopped_at'] != row['stop_before_entries'][0] or end['boundary_x87']):
            state = {k:v for k,v in end.items() if k not in ('banks','boundary_xmm','reads','instructions')}
            raise ValueError(f'Incomplete physical query {row["name"]} {str(state)[:1600]}')
        store = end['writes'][0]
        if (store['instruction'] != row['site'] or store['address'] != row['gp'][4] - 4 or
                int.from_bytes(bytes.fromhex(store['written']), 'little') != row['site'] + 3):
            raise ValueError('Wrong CALL store')
        row.update(final_gp=end['boundary_gp'], final_xmm=end['boundary_xmm'], final_fp=end['after_fp'],
                   final_eflags=end['boundary_eflags'],
                   write=[store[k] for k in ('instruction','address','before','written')])
    proof.update(ordered_stores=len(rows), cases_sha256=hashlib.sha256(json.dumps(rows,sort_keys=True).encode()).hexdigest())
    return rows, proof


def benchmark(binary, fixture, clean, cpu):
    samples = []
    pin = ['taskset', '-c', str(cpu)] if cpu is not None else []
    for i in range(11):
        pair = {}
        for route in (('direct','required') if i % 2 else ('required','direct')):
            env = clean if route == 'direct' else {**clean, 'HALO2_REFERENCE_FRAME_FIXED_QUERIES':'1'}
            result = json.loads(subprocess.check_output([*pin, binary, fixture, 'bench'], env=env, timeout=90))
            if result['calls'] != 120000:
                raise ValueError('Incomplete isolated comparison')
            pair[route] = result['ns']
        samples.append(pair)
    return dict(scope='Equal weight on the 12 selected pairs, including the CALL store and selected child. '
                      'Standalone services and World validation double. Excludes the World registry and game frames.',
                calls_per_run=120000, cpu=cpu, samples_ns_per_call=samples,
                median_ns_per_call={k:statistics.median(p[k] for p in samples) for k in ('required','direct')},
                direct_minus_required_quartiles_ns=statistics.quantiles(
                    [p['direct'] - p['required'] for p in samples], n=4, method='inclusive'))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--xbe', required=True, type=Path)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--benchmark', action='store_true')
    parser.add_argument('--cpu', type=int)
    args = parser.parse_args()
    if sha(args.xbe) != PIN:
        raise ValueError('Expected original English TU1.5')
    files = [Path(__file__), TEST, TEST.with_name('native_tu15_motion_transfer_common.hpp'), LIVE, PARTICLE, SCENE, WORLD,
             ROOT / 'src/runtime/source_runtime_write_protection.inc', ROOT / 'include/halo2/detail/physics_scalar_memory.hpp',
             ROOT / 'include/halo2/physics_contact_record.hpp', ROOT / 'tools/validate_native_tu15_prt_helpers.py',
             ROOT / 'src/rendering/renderer/native_tu15_object_lights.hpp',
             ROOT / 'src/rendering/effects/native_tu15_particle_birth_interface.hpp', *STORAGE,
             Path(misc.__file__), Path(birth.__file__), Path(tick.__file__), ROOT / 'tools/native_frame_update_motion.py',
             RUNTIME / 'physics_contact_runtime_internal.hpp', RUNTIME / 'physics_world_runtime_internal.hpp']
    files.extend(ROOT / x for x in ('include/halo2/source_runtime_memory.hpp',
                                    'include/halo2/source_runtime_write_protection.hpp',
                                    'include/halo2/physics_contact_runtime.hpp',
                                    'src/physics/runtime/physics_step_internal.hpp'))
    files.extend(RUNTIME / ('native_tu15_' + x + '.hpp') for x in (
        'frame_tick','frame_fixed_queries','frame_fixed_queries_scope','object_queries_frame','motion_transfer_policy',
        'object_component_tick','entry_kind','update_motion','object_tick','move_queries','world_leaves','required_owner_policy'))
    def hashes():
        return {str(p.relative_to(ROOT)): sha(p) for p in files}
    report = dict(source_sha256=hashes(), xbe_sha256=PIN, sanitizers=args.sanitizers,
                  modes={}, retained_large_artifacts=[])
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as directory:
        work = Path(directory)
        report['scratch'] = directory
        report['rejected_calls'] = bindings(work)
        rows, report['physical'] = physical(Xbe(args.xbe), work)
        fixture, binary = work / 'cases.json', work / 'fixed'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler, '-std=c++20', '-DHALO2_NATIVE_FRAME_TICK=1', '-DNDEBUG',
                   '-O1' if args.sanitizers else '-O3', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread', '-Wno-ignored-attributes',
                   '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'), '-I' + directory, str(TEST),
                   *map(str, STORAGE), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined','-fno-sanitize-recover=all',
                            '-fno-omit-frame-pointer','-fno-pie','-no-pie'))
        report['command'] = command
        subprocess.run(command, check=True, timeout=480)
        clean = {k:v for k,v in os.environ.items() if not k.startswith('HALO2_')}
        for switch in ('', 'REFERENCE_FRAME_FIXED_QUERIES', 'REFERENCE_OBJECT_QUERIES','REFERENCE_NATIVE_FRAME_TICK',
                       'REFERENCE_INSTRUCTION_CALLBACKS', 'REFERENCE_LITERAL_INSTRUCTIONS',
                       'REFERENCE_SOURCE_CALL_WORD_STORES','REFERENCE_SCALAR_VECTOR_READS',
                       'INSTRUCTION_CENSUS', 'CENSUS_NATIVE_BRIDGES'):
            env = {**clean, 'HALO2_NATIVE_FRAME_TICK_STATS':'1'}
            if switch:
                env['HALO2_' + switch] = '1'
            run = subprocess.run([binary, fixture, 'off' if switch else 'direct'], env=env, timeout=120,
                                 capture_output=True, text=True)
            if run.returncode:
                raise ValueError(f'{switch or "direct"}: {run.stderr[-2500:]}')
            result = json.loads(run.stdout)
            if bool(result['calls']) == bool(switch) or bool(run.stderr) == bool(switch):
                raise ValueError(f'Unexpected fixed-query records for {switch or "direct"}')
            report['modes'][switch or 'direct'] = result
        if args.benchmark:
            report['benchmark'] = benchmark(binary, fixture, clean, args.cpu)
        changed = [p for p,h in hashes().items() if h != report['source_sha256'][p]]
        if changed:
            raise ValueError(f'Fixed query inputs changed during comparison {changed}')
        print(report['modes']['direct'])
    report['passed'] = True
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
