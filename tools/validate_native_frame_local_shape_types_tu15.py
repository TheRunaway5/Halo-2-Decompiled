#!/usr/bin/env python3
"""Test the five local World shape methods against original TU1.5 virtual calls."""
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

import native_collection_agent_replacements as agent
import native_convex_pair_replacements as swept
import native_seat_candidate_replacements as live_entry
import native_world_constant_query_replacements as constants
from validate_native_collection_polygon_tu15 import ROOT, STORAGE
from validate_native_node_rebuild_transfer_tu15 import PIN, Xbe, physical_original, sha

SRC = ROOT / 'src/physics'
RUNTIME = SRC / 'runtime'
WORLD = SRC / 'physics_live_world_tu15.cpp'
LIVE = SRC / 'physics_live_support_tu15_generated.cpp'
UNIT = RUNTIME / 'physics_world_runtime_generated.cpp'
PORT = RUNTIME / 'native_tu15_world_leaves.hpp'
TEST = ROOT / 'tests/native_tu15_frame_local_shape_types_tests.cpp'
SITES = {0x304492: 2, 0x30449a: 0, 0x2e5010: 0, 0x2e512c: 2, 0x2e5292: 2}
TARGETS = {0xa9520: 23, 0xab4b0: 24, 0xad390: 8, 0x2e8cf0: 4, 0xae690: 21}
DATA, STACK = 0x61000000, 0x62000000
REGIONS = ((DATA, 4096), (STACK, 4096))


def bindings(work):
    unit = UNIT.read_text()
    if not agent.admitted(unit) or not swept.admitted(unit, '2e14e0'):
        raise ValueError('Missing selected collection or swept-pair owner')
    rejected = []
    for site in SITES:
        canonical = site - (0x3ae0 if site > 0x300000 else 0x3b00)
        call = f'dispatch(s,target,0x{canonical:x}u,false);'
        if unit.count(call) != 1:
            raise ValueError(f'Missing original call {site:x}')
        changed = unit.replace(call, call.replace('false', 'true'))
        if (agent.admitted(changed) if site > 0x300000 else swept.admitted(changed, '2e14e0')):
            raise ValueError(f'Changed dispatch accepted {site:x}')
        rejected.append(hex(site))
    specialized, leaves = constants.install(unit, unit, specialized=False)
    for symbol, target in (('a0120', 0xa9520), ('9ddc0', 0xab4b0)):
        if (leaves[symbol]['tu15_entry'] != f'{target:x}' or leaves[symbol]['return_value'] != TARGETS[target]):
            raise ValueError('Unexpected World type result')
        raw = constants.function(unit, 'run_' + symbol)
        changed = unit.replace(raw, raw.replace('s.pop();', 's.gp[4]+=4;'))
        try:
            constants.install(changed, changed, specialized=False)
        except ValueError:
            rejected.append(hex(target))
        else:
            raise ValueError('Changed local child accepted')
    state = unit[unit.index('struct ObservedWorldState'):unit.index('// END authenticated physics world')]
    live = LIVE.read_text()
    public = re.search(r'^void source_run_physics_live_support_tu15\(.*?^}', live, re.M | re.S)[0]
    if live_entry.public_digest(live) != live_entry.PUBLIC or live.count(live_entry.ENTRY) != 1:
        raise ValueError('Changed LiveSupport public entry')
    public = public.replace(live_entry.ENTRY, live_entry.NATIVE_ENTRY)
    public = public.replace('source_run_physics_live_support_tu15', 'selected_live', 1)
    public = re.sub(r'^case (?!0xae690u:).*\n', '', public, flags=re.M)
    if public.count('case ') != 1 or 'case 0xae690u:run_ae690(s);break;' not in public:
        raise ValueError('Missing nonlocal AE690 branch')
    live_state = re.search(r'^struct LiveState : .*?^};', live, re.M | re.S)[0]
    live_leaf = re.search(r'^static void run_ae690\(WorldState &s\).*?^}', live, re.M | re.S)[0]
    methods = [constants.function(specialized, 'run_' + k) for k in ('9d8e0', '9d900', '9ddc0', 'a0120')]
    text = '\n'.join([state, *methods, live_state, live_leaf, public])
    (work / 'shape_reference.inc').write_text(text)

    world = WORLD.read_text()
    branch = world.split('if(entry==0x304350u && image==SourcePhysicsContactImage::TitleUpdate15 &&')[1]
    for anchor in ('!actual_store_observer && !physics_store_observer && !observer_is_composed',
                   '!native_collection_exchange::reference()', 'owner.immutable_instruction_cursor.identifies(owner)',
                   'native_collection_exchange::Scope::Access::collection',
                   'native_collection_exchange::Scope::TraversalCalls::world'):
        if branch.split('collection_exchange->bind(*collection);')[0].count(anchor) != 1:
            raise ValueError(f'Missing World gate {anchor}')
    body = PORT.read_text()
    if (body.count('native_frame_local_shape_types::complete(port,pc,target)') != 2 or
            body.count('virtual_call<true>') != 2 or any(body.count(f'virtual_call<true>(0x{k:x}u') != 1
                                                         for k in (0x304492, 0x30449a))):
        raise ValueError('Unexpected set of local methods')
    callback = re.search(r'^        s\.instruction=\[this\]\(auto p\) \{.*?^        };', world, re.M | re.S)[0]
    census = re.search(r'^    static const char \*instruction_census_path\(\) \{.*?^    }', world, re.M | re.S)[0]
    clock = (census + '\n    void actual_callback() {\n        auto &s = services;\n' + callback +
             '\n        services.instruction_cursor.callback_type = &services.instruction.target_type();\n    }\n')
    (work / 'shape_clock.inc').write_text(clock)
    return dict(fixture=hashlib.sha256(text.encode()).hexdigest(), rejected_mutations=rejected,
                instruction_callback=hashlib.sha256(clock.encode()).hexdigest())


def physical(image, work):
    rng = random.Random(0x304492)
    rows = []
    for target, value in TARGETS.items():
        if image.read(target, 6) != b'\xb8' + struct.pack('<I', value) + b'\xc3':
            raise ValueError(f'Wrong original type leaf {target:x}')
    for variant in range(8):
        for site, base in SITES.items():
            if image.read(site, 3) != bytes([0xff, 0x50 + base, 0x14]):
                raise ValueError(f'Wrong original type call {site:x}')
            if site < 0x300000 and image.read(site + 3, 3) != bytes([0x83, 0xf8, 5 if site == 0x2e5292 else 23]):
                raise ValueError(f'Wrong swept-pair comparison {site:x}')
            for target in TARGETS:
                if target == 0xae690 and site != 0x304492:
                    continue
                pages = {p: bytearray(rng.randbytes(n)) for p, n in REGIONS}
                sp = STACK + 0x400 + (variant & 3) * 0x10
                slot = sp - 4 if variant >= 4 else DATA + 0x614
                p = slot & ~4095
                struct.pack_into('<I', pages[p], slot - p, target)
                gp = [rng.getrandbits(32) for _ in range(8)]
                gp[base], gp[4] = slot - 20, sp
                i = len(rows)
                rows.append(dict(id=i, name=f'{site:x}-{target:x}-{variant}', entry=site, site=site, target=target,
                    slot=slot, variant=variant, base=base, gp=gp, eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                    xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in gp],
                    before_fp=[(0x7f, 0x27f, 0x37f)[i % 3] | ((i & 3) << 10),
                               (variant << 11) | (i & 63) | 0x4100,
                               0x1f80 | ((i & 3) << 13) | (i & 63) | (0x8040 if i & 4 else 0)],
                    live_x87=[], matrix=0, source=0, max_steps=16, stop_before_entries=[site + (6 if site < 0x300000 else 3)],
                    banks=[dict(address=p, before=block.hex()) for p, block in pages.items()]))
    results, proof = physical_original(image, rows, work, entries=(0x304350, 0x2e4fe0, *TARGETS), regions=REGIONS,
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


def benchmark(work, build, fixture, clean, cpu):
    # Remove just the hooks in a private header so the control pays no costs
    # for the new admission checks, including for unmatched virtual targets.
    control = work / 'control'
    header = control / PORT.relative_to(ROOT / 'src')
    header.parent.mkdir(parents=True)
    checked = PORT.read_text()
    checked, count = re.subn(r'(?: +if constexpr\(ShapeType\)\n)? +if\(native_frame_local_shape_types::'
                              r'complete\(port,pc,target\)\)return;\n', '', checked)
    if count != 2 or 'if constexpr(ShapeType)' in checked:
        raise ValueError('Incomplete original control')
    header.write_text(checked)
    command = [build[0], '-I' + str(control), *build[1:]]
    binary = build[build.index('-o') + 1]
    command[command.index('-o') + 1] = str(control / 'checked')
    subprocess.run(command, check=True, timeout=480)
    pin = ['taskset', '-c', str(cpu)] if cpu is not None else []
    samples = []
    for i in range(13):
        pair = {}
        for route in (('direct', 'checked') if i & 1 else ('checked', 'direct')):
            env = clean if route == 'direct' else {**clean, 'HALO2_REFERENCE_FRAME_LOCAL_SHAPE_TYPES': '1'}
            exe = binary if route == 'direct' else control / 'checked'
            values = json.loads(subprocess.check_output([*pin, exe, fixture, 'bench'], env=env, timeout=90))
            if {k: len(v) for k, v in values.items()} != dict(collection=4, collection_other=4, collection_required=1,
                                                              swept=6, swept_other=6):
                raise ValueError('Incomplete isolated comparison')
            pair[route] = {k: statistics.mean(v) for k, v in values.items()}
        samples.append(pair)
    medians = {key: {r: statistics.median(s[r][key] for s in samples) for r in ('checked', 'direct')}
               for key in samples[0]['direct']}
    deltas = {key: statistics.quantiles([s['checked'][key] - s['direct'][key] for s in samples],
                                       n=4, method='inclusive') for key in medians}
    return dict(scope='Controlled process CPU. Native local methods and original World instruction callback, '
                      'with unrelated services stubbed and abbreviated dispatcher. AE690 through the selected '
                      'LiveSupport ABI. Excludes full registry and game frames.',
                cpu=cpu, samples_ns_per_call=samples, medians=medians, savings_quartiles_ns=deltas,
                command=command, control_sha256=sha(header), repetitions_per_pair=24000)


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
             WORLD, LIVE, UNIT, PORT, ROOT / 'cmake/NativeOperandSpecialization.cmake', *STORAGE,
             SRC / 'native_tu15_world_integration_residuals.cpp', ROOT / 'src/runtime/source_runtime_write_protection.inc',
             ROOT / 'tools/validate_native_tu15_prt_helpers.py', ROOT / 'tools/validate_native_node_rebuild_transfer_tu15.py',
             ROOT / 'tools/observe_native_campaign_ai_vector_math_tu15.cpp', Path(agent.__file__), Path(swept.__file__),
             Path(live_entry.__file__), Path(constants.__file__)]
    files.extend(ROOT / 'include/halo2' / name for name in (
        'physics_contact_runtime.hpp', 'source_runtime_memory.hpp', 'source_runtime_write_protection.hpp',
        'detail/physics_scalar_memory.hpp'))
    files.extend(RUNTIME / name for name in ('physics_step_internal.hpp', 'physics_contact_runtime_internal.hpp',
                                             'physics_world_runtime_internal.hpp', 'native_world_constant_queries.hpp'))
    files.extend(RUNTIME / f'native_tu15_{name}.hpp' for name in (
        'frame_local_shape_types', 'world_leaves_systems', 'collection_exchange', 'collection_update',
        'live_support_fp_scope', 'matrix_leaves', 'object_tick'))

    def hashes():
        return {str(p.relative_to(ROOT)): sha(p) for p in files}

    report = dict(source_sha256=hashes(), xbe_sha256=PIN, sanitizers=args.sanitizers,
                  scope='Five TU1.5 World shape calls and their selected local MOV/RET owners in a controlled World.',
                  retained_large_artifacts=[], modes={})
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as directory:
        work = Path(directory)
        report['scratch'] = directory
        report['bindings'] = bindings(work)
        rows, report['physical'] = physical(Xbe(args.xbe), work)
        fixture, binary = work / 'cases.json', work / 'types'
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
        for switch in ('', 'REFERENCE_FRAME_LOCAL_SHAPE_TYPES', 'REFERENCE_COLLECTION_EXCHANGE',
                       'REFERENCE_PHYSICS_WORLD_LEAVES', 'VERIFY_PHYSICS_WORLD_LEAVES', 'REFERENCE_OBJECT_QUERIES',
                       'REFERENCE_SOURCE_CALL_WORD_STORES', 'REFERENCE_SCALAR_VECTOR_READS', 'REFERENCE_SCALAR_STACK_POPS',
                       'REFERENCE_WRITE_DISPATCH', 'REFERENCE_SMALL_MEMORY_TRANSFERS', 'REFERENCE_FRAME_WORDS',
                       'REFERENCE_COLLECTION_INPUTS', 'CENSUS_NATIVE_BRIDGES', 'REFERENCE_NATIVE_FRAME_TICK',
                       'REFERENCE_INSTRUCTION_CALLBACKS', 'REFERENCE_LITERAL_INSTRUCTIONS', 'INSTRUCTION_CENSUS'):
            env = {**clean, 'HALO2_NATIVE_FRAME_TICK_STATS': '1'}
            if switch:
                env['HALO2_' + switch] = '1'
            run = subprocess.run([binary, fixture, 'off' if switch else 'direct'], env=env, timeout=120,
                                 capture_output=True, text=True)
            if run.returncode:
                raise ValueError(f'{switch or "direct"}: {run.stderr[-2500:]}')
            result = json.loads(run.stdout)
            if (bool(result['calls']) == bool(switch) or bool(run.stderr) == bool(switch) or
                    any(result[k] != (0 if switch else expected) for k, expected in
                        (('collection', 56), ('swept', 56), ('cache', 28), ('type_23', 70), ('type_24', 70)))):
                raise ValueError(f'Unmatched local counters {switch or "direct"}')
            report['modes'][switch or 'direct'] = result
        if args.benchmark:
            report['benchmark'] = benchmark(work, command, fixture, clean, args.cpu)
        changed = [p for p, h in hashes().items() if h != report['source_sha256'][p]]
        if changed:
            raise ValueError(f'Local shape inputs changed during comparison {changed}')
        print(report['modes']['direct'])
    report['passed'] = True
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
