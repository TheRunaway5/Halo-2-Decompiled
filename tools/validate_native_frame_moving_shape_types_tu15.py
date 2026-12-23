#!/usr/bin/env python3
"""Check the three TU1.5 moving-shape type calls against physical i386 execution."""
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

import native_moving_shape_frame_replacements as moving
import native_world_constant_query_replacements as constants
from validate_native_collection_polygon_tu15 import ROOT, STORAGE
from validate_native_node_rebuild_transfer_tu15 import PIN, Xbe, physical_original, sha

SRC = ROOT / 'src/physics'
RUNTIME = SRC / 'runtime'
WORLD = SRC / 'physics_live_world_tu15.cpp'
LIVE = SRC / 'physics_live_support_tu15_generated.cpp'
UNIT = RUNTIME / 'physics_world_runtime_generated.cpp'
ENTRIES = SRC / 'physics_live_entries_tu15.hpp'
CMAKE = ROOT / 'cmake/PhysicsLiveWorldTu15.cmake'
TEST = ROOT / 'tests/native_tu15_frame_moving_shape_types_tests.cpp'
SITES = {0x2e537b: 2, 0x2e5497: 0, 0x2e55ff: 0}
TARGETS = {0xa9520: 23, 0xad390: 8, 0xab4b0: 24, 0x2e8cf0: 4}
DATA, STACK = 0x61000000, 0x62000000
REGIONS = ((DATA, 4096), (STACK, 4096))


def check_caller(text):
    route = re.search(r'^static void dispatch\(WorldState &s,.*$', text, re.M)[0]
    if ('case 0xa9520u:' in route or 's.required(site,target,tail);' not in route or
            text.count('case 0x2e5320u:run_2e5320(s);break;') != 1):
        raise ValueError('Missing required A9520 boundary')
    for pc, reg in SITES.items():
        line = (f'const auto target=r(s.memory,(0x14u+s.gp[{reg}]),4);'
                f's.push(0x{pc:x}u,0x{pc+3:x}u);dispatch(s,target,0x{pc:x}u,false);')
        if text.count(line) != 1:
            raise ValueError(f'Unexpected shape slot or return at {pc:x}')


def bindings(work):
    source = LIVE.read_text()
    check_caller(source)
    if moving.install(source, source)[1] != ['2e5320']:
        raise ValueError('Unbound moving shape caller')
    rejected = []
    for pc in SITES:
        changed = source.replace(f'dispatch(s,target,0x{pc:x}u,false);', f'dispatch(s,target,0x{pc:x}u,true);')
        try:
            check_caller(changed)
        except ValueError:
            if moving.install(changed, changed)[1]:
                raise ValueError('Changed moving caller accepted')
            rejected.append(hex(pc))
        else:
            raise ValueError('Missed changed dispatch')
    unit = UNIT.read_text()
    specialized, leaves = constants.install(unit, unit, specialized=False)
    raw = constants.function(unit, 'run_a0120')
    changed = unit.replace(raw, raw.replace('0x17u', '0x18u'))
    try:
        constants.install(changed, changed, specialized=False)
    except ValueError:
        rejected.append('0xa9520')
    else:
        raise ValueError('Changed constant query accepted')
    if (leaves['a0120']['tu15_entry'] != 'a9520' or leaves['a0120']['return_value'] != 23 or
            ENTRIES.read_text().count('{0xa9520u,0xa0120u,Module::World}') != 1):
        raise ValueError('Unexpected World shape class')
    state = unit[unit.index('struct ObservedWorldState'):unit.index('// END authenticated physics world')]
    public = re.search(r'^static void source_run_physics_world_runtime_impl\(.*?^}', unit, re.M | re.S)[0]
    public = re.sub(r'^case (?!0x(9ddc0|a0120|9d8e0|9d900)u:).*\n', '', public, flags=re.M)
    symbols = ('9d8e0', '9d900', '9ddc0', 'a0120')
    if public.count('case ') != len(symbols):
        raise ValueError('Missing public World entry')
    # Only A9520 is selected. Use physical equivalents of the other methods
    # to check fallback and table selection in the controlled World.
    text = '\n'.join([state, *(constants.function(specialized, 'run_' + k) for k in symbols), public])
    (work / 'moving_shape_reference.inc').write_text(text)
    world = WORLD.read_text()
    hook = world.split('std::optional<native_frame_moving_shape_types::Scope<Impl>> moving_shape_types;')
    if len(hook) != 2 or hook[0].rsplit('#if ', 1)[1].splitlines()[0] != (
            'defined(HALO2_NATIVE_FRAME_TICK) && defined(HALO2_NATIVE_PAIR_SIMPLEX)'):
        raise ValueError('Unexpected moving-shape gate')
    for anchor in ('if(entry==0x2e5320u && !actual_store_observer && !observer_is_composed &&',
                   '!body_pose_publication_active && unobserved_render_root(a,2) &&',
                   '(a.gp[4]==stack-0x1200u || a.gp[4]==stack-0x2200u)',
                   'const auto *type=live_entry(0xa9520u);',
                   'type->module==physics_live_entries_tu15::Module::World',
                   'type->actual==0xa9520u && type->canonical==0xa0120u',
                   'moving_shape_types.emplace(effect_frame_owner(),services(),*this,fp,a.gp[4]);'):
        if hook[1].split('#endif', 1)[0].count(anchor) != 1:
            raise ValueError(f'Unexpected World ownership at {anchor}')
    if (sha(LIVE) not in CMAKE.read_text() or sha(UNIT) not in CMAKE.read_text() or
            'source_run_physics_live_support_tu15(m,c.target,a,fp,services(),o);return;' not in world or
            'case Module::World:source_run_physics_world_runtime_selected_observations(' not in world):
        raise ValueError('Unmatched LiveSupport or World')
    return dict(fixture=hashlib.sha256(text.encode()).hexdigest(), rejected_mutations=rejected)


def physical(image, work):
    rng = random.Random(0x2e5320)
    rows = []
    for target, value in TARGETS.items():
        if image.read(target, 6) != b'\xb8' + struct.pack('<I', value) + b'\xc3':
            raise ValueError(f'Wrong original type leaf at {target:x}')
    if image.read(0x2e4645, 3) != b'\xc2\x08\x00':
        raise ValueError('Changed 2E4550 stack cleanup')
    for variant in range(8):
        for site, base in SITES.items():
            literal = 5 if site == 0x2e55ff else 23
            if image.read(site, 6) != bytes([0xff, 0x50 + base, 0x14, 0x83, 0xf8, literal]):
                raise ValueError(f'Wrong original type call at {site:x}')
            for target in TARGETS:
                pages = {p: bytearray(rng.randbytes(n)) for p, n in REGIONS}
                sp = STACK + 0x400 + (variant & 3) * 0x10
                slot = sp - 4 if variant >= 4 else DATA + 0x614
                p = slot & ~4095
                struct.pack_into('<I', pages[p], slot - p, target)
                gp = [rng.getrandbits(32) for _ in range(8)]
                gp[base], gp[4] = slot - 20, sp
                i = len(rows)
                rows.append(dict(id=i, name=f'{site:x}-{target:x}-{variant}', entry=site, site=site, target=target,
                    slot=slot, variant=variant, compare=bool(variant & 1), gp=gp,
                    eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                    xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in gp],
                    before_fp=[(0x7f, 0x27f, 0x37f)[i % 3] | ((i & 3) << 10),
                               (variant << 11) | (i & 63) | 0x4100,
                               0x1f80 | ((i & 3) << 13) | (i & 63) | (0x8040 if i & 4 else 0)],
                    live_x87=[], matrix=0, source=0, max_steps=16, stop_before_entries=[site + (6 if variant & 1 else 3)],
                    banks=[dict(address=p, before=block.hex()) for p, block in pages.items()]))
    results, proof = physical_original(image, rows, work, entries=(0x2e5320, *TARGETS), regions=REGIONS,
                                       capture_boundary_x87=True, preserve_x87_prefix=True)
    for row, end in zip(rows, results['cases'], strict=True):
        if (not end['completed'] or end['id'] != row['id'] or len(end['writes']) != 1 or
                end['stopped_at'] != row['stop_before_entries'][0] or end['boundary_x87']):
            raise ValueError(f'Incomplete physical query {row["name"]}')
        store = end['writes'][0]
        if (store['instruction'] != row['site'] or store['address'] != row['gp'][4] - 4 or
                int.from_bytes(bytes.fromhex(store['written']), 'little') != row['site'] + 3):
            raise ValueError('Wrong CALL store')
        row.update(final_gp=end['boundary_gp'], final_xmm=end['boundary_xmm'], final_fp=end['after_fp'],
                   final_eflags=end['boundary_eflags'],
                   write=[store[k] for k in ('instruction', 'address', 'before', 'written')])
    proof.update(ordered_stores=len(rows), cases_sha256=hashlib.sha256(json.dumps(rows, sort_keys=True).encode()).hexdigest())
    return rows, proof


def benchmark(binary, fixture, clean, cpu):
    pin = ['taskset', '-c', str(cpu)] if cpu is not None else []
    samples = []
    for i in range(13):
        pair = {}
        for route in (('direct', 'checked') if i & 1 else ('checked', 'direct')):
            env = clean if route == 'direct' else {**clean, 'HALO2_REFERENCE_FRAME_MOVING_SHAPE_TYPES': '1'}
            result = json.loads(subprocess.check_output([*pin, binary, fixture, 'bench'], env=env, timeout=90))
            if result['per_route'] != 75000:
                raise ValueError('Incomplete CPU comparison')
            pair[route] = result
        samples.append(pair)
    medians = {key: {r: statistics.median(s[r][key] for s in samples) for r in ('checked', 'direct')}
               for key in ('selected', 'other')}
    deltas = {key: statistics.quantiles([s['checked'][key] - s['direct'][key] for s in samples],
                                       n=4, method='inclusive') for key in medians}
    return dict(scope='Isolated process CPU during concurrent build load. Three callers equally weighted. '
                      'Includes CALL, return, and controlled World dispatch. Excludes full registry and game frames. '
                      'AD390 is a negative control using the World equivalent of its original integer result.',
                cpu=cpu, samples_ns_per_call=samples, medians=medians, savings_quartiles_ns=deltas)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--benchmark', action='store_true')
    parser.add_argument('--cpu', type=int)
    args = parser.parse_args()
    if sha(args.xbe) != PIN:
        raise ValueError('Expected original English TU1.5')
    files = [Path(__file__), TEST, TEST.with_name('native_tu15_motion_transfer_common.hpp'),
             WORLD, LIVE, UNIT, ENTRIES, CMAKE, *STORAGE,
             SRC / 'native_tu15_world_integration_residuals.cpp', ROOT / 'src/runtime/source_runtime_write_protection.inc',
             ROOT / 'tools/validate_native_tu15_prt_helpers.py', ROOT / 'tools/validate_native_node_rebuild_transfer_tu15.py',
             ROOT / 'tools/observe_native_campaign_ai_vector_math_tu15.cpp', Path(moving.__file__), Path(constants.__file__)]
    files.extend(ROOT / 'include/halo2' / name for name in (
        'physics_contact_runtime.hpp', 'source_runtime_memory.hpp', 'source_runtime_write_protection.hpp',
        'detail/physics_scalar_memory.hpp'))
    files.extend(RUNTIME / name for name in ('physics_step_internal.hpp', 'physics_contact_runtime_internal.hpp',
                                             'physics_world_runtime_internal.hpp', 'native_world_constant_queries.hpp'))
    files.extend(RUNTIME / f'native_tu15_{name}.hpp' for name in (
        'frame_tick', 'frame_moving_shape_types', 'frame_moving_shape_types_scope', 'moving_shape_frame',
        'observed_contact_frame', 'matrix_leaves', 'motion_transfer_policy', 'required_owner_policy', 'object_tick'))

    def hashes():
        return {str(p.relative_to(ROOT)): sha(p) for p in files}

    report = dict(source_sha256=hashes(), xbe_sha256=PIN, sanitizers=args.sanitizers,
                  scope='TU1.5 moving-shape virtual CALL, selected A9520 World entry and consuming CMP in a controlled World.',
                  retained_large_artifacts=[], modes={})
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as directory:
        work = Path(directory)
        report['scratch'] = directory
        report['bindings'] = bindings(work)
        rows, report['physical'] = physical(Xbe(args.xbe), work)
        fixture, binary = work / 'cases.json', work / 'moving'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler, '-std=c++20', '-DHALO2_NATIVE_FRAME_TICK=1', '-DHALO2_NATIVE_PAIR_SIMPLEX=1',
                   '-DNDEBUG', '-O1' if args.sanitizers else '-O3', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread', '-Wno-ignored-attributes',
                   '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'), '-I' + directory, str(TEST),
                   *map(str, STORAGE), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                            '-fno-omit-frame-pointer', '-fno-pie', '-no-pie'))
        report['command'] = command
        subprocess.run(command, check=True, timeout=480)
        clean = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
        for switch in ('', 'REFERENCE_FRAME_MOVING_SHAPE_TYPES', 'REFERENCE_MOVING_SHAPE_FRAME',
                       'REFERENCE_PHYSICS_WORLD_LEAVES', 'VERIFY_PHYSICS_WORLD_LEAVES', 'REFERENCE_OBJECT_QUERIES',
                       'REFERENCE_SOURCE_CALL_WORD_STORES', 'REFERENCE_SCALAR_VECTOR_READS', 'REFERENCE_SCALAR_STACK_POPS',
                       'REFERENCE_WRITE_DISPATCH', 'REFERENCE_SMALL_MEMORY_TRANSFERS', 'REFERENCE_FRAME_WORDS',
                       'REFERENCE_EMPTY_FP_TRANSFER', 'CENSUS_NATIVE_BRIDGES', 'REFERENCE_NATIVE_FRAME_TICK',
                       'REFERENCE_INSTRUCTION_CALLBACKS', 'REFERENCE_LITERAL_INSTRUCTIONS', 'INSTRUCTION_CENSUS',
                       'REFERENCE_OBJECT_MOTION_TAIL', 'VERIFY_OBJECT_MOTION_TAIL'):
            env = {**clean, 'HALO2_NATIVE_FRAME_TICK_STATS': '1'}
            if switch:
                env['HALO2_' + switch] = '1'
            run = subprocess.run([binary, fixture, 'off' if switch else 'direct'], env=env, timeout=120,
                                 capture_output=True, text=True)
            if run.returncode:
                raise ValueError(f'{switch or "direct"}: {run.stderr[-2500:]}')
            result = json.loads(run.stdout)
            if (bool(result['calls']) == bool(switch) or bool(run.stderr) == bool(switch) or
                    any(result[k] != (0 if switch else 12) for k in ('first', 'second', 'refresh'))):
                raise ValueError(f'Unmatched moving counters {switch or "direct"}')
            report['modes'][switch or 'direct'] = result
        if args.benchmark:
            report['benchmark'] = benchmark(binary, fixture, clean, args.cpu)
        changed = [p for p, h in hashes().items() if h != report['source_sha256'][p]]
        if changed:
            raise ValueError(f'Moving-shape inputs changed during comparison {changed}')
        print(report['modes']['direct'])
    report['passed'] = True
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
