#!/usr/bin/env python3
"""Compare both BDA50 call paths with physical TU1.5 and the retained Scene ABI."""
import argparse
import hashlib
import json
import os
import random
import re
import statistics
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from validate_native_node_rebuild_transfer_tu15 import PIN, Xbe, physical_original, sha
from validate_native_collection_polygon_tu15 import ROOT, STORAGE

TEST = ROOT / 'tests/native_tu15_frame_wake_tests.cpp'
WORLD = ROOT / 'src/physics/physics_live_world_tu15.cpp'
MODELS = ROOT / 'src/rendering/models'
SUPPORT = [*STORAGE, MODELS / 'native_tu15_render_object_ownership.cpp',
           MODELS / 'native_tu15_render_object_ownership_binding.cpp']


DATA, STACK = 0x61000000, 0x62000000
REGIONS = tuple((p, 4096) for p in (0x46a000, 0x4ec000, 0x51d000, 0x52b000, DATA, STACK))
SITES = (0x1d7003, 0xc8bff)


def physical(image, work, variants=32):
    rng = random.Random(0xbda50)
    rows = []
    for variant in range(variants):
        for site in SITES:
            pages = {p: bytearray(rng.randbytes(n)) for p, n in REGIONS}
            sp = STACK + 0x500 + variant % 4
            top = sp - 8 if site == SITES[0] else sp
            table, pool, objects = DATA, DATA + 0x100, DATA + 0x200
            component = DATA + 0xa00

            def put(addr, value, size=4):
                block = pages[addr & ~4095]
                block[addr & 4095:(addr & 4095) + size] = value.to_bytes(size, 'little')

            put(0x4ecbd0, table)
            put(table + 0x44, pool)
            put(0x51df54, DATA + 0xb00)
            put(0x52be68, DATA + 0xc00)
            put(DATA + 0xb04, 0x3f000000)
            put(DATA + 0xc00, 0x41200000)
            gp = [rng.getrandbits(32) for _ in range(8)]
            gp[4] = sp
            handle = (rng.getrandbits(16) << 16)
            count = (1, 2, 4, 1, 2, 3, 4, 5)[variant % 8]
            indirect = (variant % 8) in (4, 5)
            active = (variant % 8) not in (0, 4)
            for i in range(count):
                row, body = pool + 12*i, objects + 256*i
                flags = ((0x80 if indirect and i == 0 else 0) | int(active) |
                         (2 if variant & 2 else 0) | (4 if variant & 8 else 0))
                put(row+2, flags, 1)
                put(row+3, (0, 1, 3, 12, 31, 32, 33, 255)[(i + variant) % 8], 1)
                put(row+8, body)
                sibling, child = 0xffffffff, 0xffffffff
                if i == 0 and count > 1:
                    child = 1
                elif i and i+1 < count:
                    if variant & 8:
                        child = i+1
                    else:
                        sibling = i+1
                put(body+12, sibling)
                put(body+16, child)
                put(body+20, i-1 if i else 0xffffffff)
            if indirect:
                handle |= 1
                put(pool+14, 0x80 | int(active), 1)
            if site == SITES[0]:
                gp[7] = component
                put(component+8, handle)
                entry, stop = 0x1d6fd1, 0x1d7008
            else:
                gp[5] = component
                put(sp + 0x28, 0x40000000)
                put(sp + 0x90, handle)
                put(sp + 0x8c, 0x63000000)
                put(component + 0x168, 0)
                put(0x46a0ec, 0x3f800000)
                entry, stop = 0xc8b65, 0x63000000
            # The physical observer publishes these three words over the initial stack.
            # Preserve the exact saved registers at each interior caller PC.
            saved = struct.unpack_from("<III", pages[STACK], sp - STACK)
            i = len(rows)
            rows.append(dict(id=i, name=f'{site:x}-{variant}', entry=entry, site=site, handle=handle, top=top,
                             gp=gp, eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                             xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in gp],
                             before_fp=[(0x7f, 0x27f, 0x37f)[i % 3] | ((variant & 3) << 10),
                                        ((variant & 7) << 11) | (i & 63) | 0x4100,
                                        0x1f80 | ((i & 3) << 13) | (i & 63) | (0x8040 if i & 4 else 0)],
                             live_x87=[], return_pc=saved[0], matrix=saved[1], source=saved[2], max_steps=4096, stop_before_entries=[stop],
                             banks=[dict(address=p, before=block.hex()) for p, block in pages.items()]))
    results, proof = physical_original(image, rows, work, entries=(0x1d6fb0, 0xc85a0, 0xbda50, 0xbcfb0, 0xb9390, 0xbe7e0),
                                       regions=REGIONS, capture_boundary_x87=True, preserve_x87_prefix=True)
    for row, end in zip(rows, results['cases'], strict=True):
        if (not end['completed'] or end['id'] != row['id'] or end['boundary_x87'] or
                end['stopped_at'] != row['stop_before_entries'][0]):
            small = {k:v for k,v in end.items() if k not in ('banks','reads','writes','instructions')}
            raise ValueError('Incomplete original wake ' + row['name'] + ' ' + str(small)[:800])
        stores = [[w[k] for k in ('instruction','address','before','written')] for w in end['writes']]
        call, = (w for w in stores if w[0] == row['site'])
        if call[1] != row['top'] or int.from_bytes(bytes.fromhex(call[3]), 'little') != row['site'] + 5:
            raise ValueError('Changed CALL store')
        row.update(final_gp=end['boundary_gp'], final_xmm=end['boundary_xmm'], final_fp=end['after_fp'],
                   final_eflags=end['boundary_eflags'], stores=stores)
    proof.update(ordered_stores=sum(len(r['stores']) for r in rows),
                 cases_sha256=hashlib.sha256(json.dumps(rows, sort_keys=True).encode()).hexdigest())
    return rows, proof


def digest(text):
    return hashlib.sha256(text.encode()).hexdigest()


def owner_files(work, root):
    import specialize_native_operands
    import native_frame_misc_replacements as misc
    unit = 'src/rendering/renderer/source_scene_device_constructor_tu15_generated.cpp'
    canonical = (root / unit).read_text()
    expected = {'bda50': 'c430edddc911599fa222cacaab559401f34e742703e35242ae8ce7f96dc2a11a',
                'be7e0': 'd13fb819be98f95598c08f55ab7a7426b7e1a73653b6dfe9314a4bc59487a393',
                'bcfb0': '099f855f90c7c84252604a222e21864554c5cee380f07776b58b165f4f54490b',
                'b9390': 'a5bb358cd490d76b72a389a3f661677c8cf5d3f5cbea7a07884a90e181eda168'}
    include = '#include "physics/runtime/native_tu15_frame_wake_entry.hpp"'
    if digest(canonical) != 'f517aae9c1e5581dda02dd7d81509f9f1845e4b49e0f71a90739ca802233f61a':
        raise ValueError('Wrong Scene owner')
    admitted = ('bda50', 'be7e0', 'b9390')
    if not misc.admit_frame_wake(canonical, admitted, None) or misc.admit_frame_wake(canonical, admitted, admitted):
        raise ValueError('Unexpected partial wake receipt')
    rejected = checked_callers(root)
    for name in expected:
        body = misc.body(canonical, name)[0]
        if (misc.admit_frame_wake(canonical.replace(body, body + ' '), admitted, None) or
                (name in admitted and misc.admit_frame_wake(canonical, set(admitted) - {name}, None))):
            raise ValueError('Changed Scene wake owner admitted')
        rejected.append(name)
    output = work / 'scene.cpp'
    subprocess.run([sys.executable, '-B', str(root / 'tools/native_object_lookup_production.py'),
                    '--source', str(root / unit), '--output', str(output), '--specialize'],
                   check=True, timeout=120)
    prepared = output.read_text()
    receipt = json.loads(output.with_suffix('.operands.json').read_text())
    if receipt['canonical_sha256'] != digest(canonical) or receipt['specialized_sha256'] != digest(prepared):
        raise ValueError('Wrong Scene production receipt')
    if prepared.count(include) != 1:
        raise ValueError('Unbound Scene wake owner')
    state, = re.findall(r'^struct LiveState : physics_world_runtime_detail::WorldState \{.*?'
                        r'\nusing WorldState=LiveState;', prepared, re.M | re.S)
    selector = specialize_native_operands.MAPPING.search(canonical)[0]
    header = ['#include "halo2/source_scene_device_constructor_tu15.hpp"',
              '#include "physics/runtime/physics_world_runtime_internal.hpp"',
              '#include "gameplay/objects/native_tu15_wake_chain.hpp"',
              '#include "gameplay/objects/native_tu15_observed_wake_chain.hpp"',
              '#include "gameplay/objects/native_tu15_wake_tree.hpp"',
              '#include "gameplay/objects/native_tu15_wake_children.hpp"',
              '#include "rendering/models/native_tu15_render_object_ownership_bridge.hpp"',
              'namespace halo2 { namespace {', 'using namespace physics_world_runtime_detail;', state,
              selector]
    functions = []
    for name, pin in expected.items():
        raw, = re.findall(r'^static void run_' + name + r'\(WorldState &s\) \{.*?^\}', prepared, re.M | re.S)
        if digest(raw) != pin:
            raise ValueError(f'Unexpected Scene wake body {name} {digest(raw)}')
        header.append(f'static void run_{name}(WorldState &);')
        if name != 'bcfb0':
            if not misc.admitted(canonical, name):
                raise ValueError('Unauthenticated Scene child ' + name)
            original, = re.findall(r'^void native_frame_misc_reference_' + name +
                                   r'\(WorldState &s\) \{.*?^\}', prepared, re.M | re.S)
            functions.append(original)
        functions.append(raw)
    # Compile the normal public Scene ABI in a separate translation unit.
    # Retain its original FpScope, packet loads, exceptional exit and BDA50 case.
    public, = re.findall(r'^void source_run_scene_device_constructor_tu15\(.*?^\}', prepared, re.M | re.S)
    remaining = re.sub(r'^case (?!0xbda50u:).*\n', '', public, flags=re.M)
    if remaining.count('case ') != 1 or 'case 0xbda50u:run_bda50(s);break;' not in remaining:
        raise ValueError('Missing normal Scene dispatch')
    footer = ['}', remaining, '}', include]
    (work / 'wake_owners.cpp').write_text('\n'.join(header + functions + footer) + '\n')
    # The callers are unchanged apart from exposing this private method to the fixture.
    component = (root / 'src/physics/runtime/native_tu15_object_component_tick.hpp').read_text()
    marker = 'private:\n    void publish_object_and_acceleration()'
    if component.count(marker) != 1:
        raise ValueError('Unexpected component method')
    (work / 'wake_component.inc').write_text(component.replace(marker, marker.replace('private:', 'public:')))
    return {'rejected': rejected, 'selector': digest(selector), 'scene': digest(canonical),
            'prepared': digest(prepared), 'entries': expected,
            'state': digest(state), 'bounded_unit': sha(work / 'wake_owners.cpp')}


def checked_callers(root):
    import native_object_component_tick_replacements as component
    import native_pose_completion_c8b65_replacements as pose
    live = (root / 'src/physics/physics_live_support_tu15_generated.cpp').read_text()
    dispatch, = re.findall(r'^static void dispatch\(WorldState &s.*$', live, re.M)
    if 's.required(site,target,tail);' not in dispatch or 'case 0xbda50u:' in dispatch:
        raise ValueError('Unexpected LiveSupport wake target')

    def check(source):
        component.replace_object_component_tick(source)
        original = pose.BODY.search(source)
        if not original or digest(original[0]) != pose.CANONICAL:
            raise ValueError('Unexpected pose owner')

    check(live)
    controlled = []
    for site in SITES:
        edge = (f'const auto target=0xbda50u;s.push(0x{site:x}u,0x{site+5:x}u);'
                f'dispatch(s,target,0x{site:x}u,false);')
        if live.count(edge) != 1:
            raise ValueError('Missing original CALL ' + hex(site))
        try:
            check(live.replace(edge, edge.replace('false', 'true')))
        except ValueError:
            controlled.append(hex(site))
        else:
            raise ValueError('Altered original CALL admitted')
    return controlled


def sources():
    files = [Path(__file__).resolve(), TEST, WORLD, *SUPPORT]
    files.extend(ROOT / name for name in (
        'tools/specialize_native_operands.py', 'tools/native_frame_misc_replacements.py',
        'tools/native_object_lookup_production.py', 'cmake/PhysicsLiveWorldTu15.cmake',
        'tools/native_pose_completion_c8b65_replacements.py', 'tools/native_pose_setup_c85a0_replacements.py',
        'tools/native_object_component_tick_replacements.py', 'tools/validate_native_tu15_prt_helpers.py',
        'tools/observe_native_campaign_ai_vector_math_tu15.cpp', 'tests/native_tu15_motion_transfer_common.hpp',
        'src/rendering/renderer/source_scene_device_constructor_tu15_generated.cpp',
        'src/physics/physics_live_support_tu15_generated.cpp',
        'src/runtime/source_runtime_write_protection.inc', 'include/halo2/source_runtime_memory.hpp',
        'include/halo2/source_runtime_write_protection.hpp', 'include/halo2/physics_world_runtime.hpp',
        'src/physics/runtime/physics_step_internal.hpp', 'src/physics/runtime/physics_world_runtime_internal.hpp',
        'src/physics/runtime/physics_contact_runtime_internal.hpp'))
    files.extend(ROOT / 'src/physics/runtime' / f'native_tu15_{x}.hpp' for x in (
        'frame_wake', 'frame_wake_scope', 'frame_wake_entry', 'frame_tick', 'frame_live_state',
        'object_component_tick', 'pose_completion_c8b65', 'pose_setup_c85a0', 'pose_angle_c8930',
        'motion_transfer_policy', 'required_owner_policy', 'object_tick', 'census_admission'))
    files.extend(ROOT / 'src/gameplay/objects' / f'native_tu15_{x}.hpp' for x in (
        'wake_tree', 'wake_children', 'wake_chain', 'observed_wake_chain', 'wake_chain_systems', 'wake_tree_systems'))
    return {str(p.relative_to(ROOT)): sha(p) for p in files}


def verify_world():
    world = WORLD.read_text()
    cmake = (ROOT / 'cmake/PhysicsLiveWorldTu15.cmake').read_text()
    if ('COMPILE_DEFINITIONS HALO2_NATIVE_FRAME_SCENE=1' not in cmake or
            'if(frame_scene_hash STREQUAL "f517aae9c1e5581dda02dd7d81509f9f1845e4b49e0f71a90739ca802233f61a")' not in cmake):
        raise ValueError('Missing World Scene source pin')
    for hook in ('#include "physics/runtime/native_tu15_frame_wake_scope.hpp"',
                 'std::optional<native_frame_wake::Scope<Impl>> wake_tree;',
                 'wake_tree.emplace(frame,active,*this,fp,native_frame_wake::enter);',
                 'if(source_scene_device_constructor_tu15_owns_entry(c.target)) {'):
        if world.count(hook) != 1:
            raise ValueError('Missing World binding ' + hook)
        if 'wake' in hook:
            before = world[:world.index(hook)]
            if before.rfind('#ifdef HALO2_NATIVE_FRAME_SCENE') <= before.rfind('#endif'):
                raise ValueError('Missing World Scene guard ' + hook)


def benchmark(run):
    cases = run('bench')
    if len(cases) != 16:
        raise ValueError('Incomplete wake timing')
    for case in cases:
        pairs = case['pairs']
        if len(pairs) != 11 or case['iterations'] != 2000:
            raise ValueError('Incomplete wake comparison')
        case['wins'] = sum(base > direct for base, direct in pairs)
        case['baseline_median'] = statistics.median(base for base, _ in pairs)
        case['candidate_median'] = statistics.median(direct for _, direct in pairs)
        case['delta_quartiles'] = statistics.quantiles([b-a for a, b in pairs], n=4, method='inclusive')
    return dict(scope='CPU time per call in ns for a minimal required owner and direct entry, in alternating '
                      'order. Separate Scene translation unit. Excludes full World registry, game and display. '
                      'Other builds can affect these measurements.',
                calls_per_sample=2000, rounds=11, cases=cases)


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
        raise ValueError('Expected the original Xbox TU1.5 executable')
    if args.sanitizers and args.benchmark:
        parser.error('Use the release build for timings')
    report = dict(source_sha256=sources(), xbe_sha256=PIN, sanitizers=args.sanitizers, modes={},
                  retained_large_artifacts=[])
    verify_world()
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as directory:
        work = Path(directory)
        report['scratch'] = directory
        report['binding'] = owner_files(work, ROOT)
        rows, report['physical'] = physical(Xbe(args.xbe), work)
        fixture, binary = work / 'cases.json', work / 'wake'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler, '-std=c++20', '-DHALO2_NATIVE_FRAME_TICK=1', '-DNDEBUG',
                   '-O1' if args.sanitizers else '-O3', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread', '-Wno-ignored-attributes',
                   '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'), '-I' + directory, str(TEST),
                   str(work / 'wake_owners.cpp'), *map(str, SUPPORT), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                            '-fno-omit-frame-pointer', '-fno-pie', '-no-pie'))
        report['command'] = command
        report['compiler'] = subprocess.check_output([args.compiler, '--version'], text=True).splitlines()[0]
        subprocess.run(command, check=True, timeout=480)
        clean = {k:v for k,v in os.environ.items() if not k.startswith('HALO2_')}

        def run(mode, switch=None):
            env = dict(clean)
            if mode != 'bench':
                env.update(HALO2_NATIVE_FRAME_TICK_STATS='1', HALO2_LIVE_DISPATCH_STATS='1')
            if switch:
                env['HALO2_' + switch] = '1'
            pin = ['taskset', '-c', str(args.cpu)] if args.cpu is not None and mode == 'bench' else []
            process = subprocess.run([*pin, binary, fixture, mode], env=env, timeout=120,
                                     capture_output=True, text=True)
            if process.returncode:
                raise ValueError(f'{switch or mode}: {process.stderr[-2500:]}')
            result = json.loads(process.stdout)
            if mode != 'bench':
                if (bool(result['calls']) != (mode == 'direct') or
                        ('Native frame wake:' in process.stderr) != bool(result['calls'])):
                    raise ValueError('Wrong wake scope for ' + (switch or mode))
                if switch and (result['comparisons'] != len(rows) or
                               result['stopped'] != (32 if switch == 'REFERENCE_POSE_COMPLETION_C8B65' else 0)):
                    raise ValueError('Unexpected wake refusal ' + switch)
                coverage = ('prefixes', 'component', 'pose', 'faults', 'policy', 'inputs')
                if mode == 'direct' and not all(result[k] for k in coverage):
                    raise ValueError('Missing wake test coverage')
                result['diagnostics'] = process.stderr.splitlines()
            return result

        report['modes']['direct'] = run('direct')
        for switch in ('REFERENCE_FRAME_WAKE', 'REFERENCE_NATIVE_FRAME_TICK', 'REFERENCE_WAKE_TREE',
                       'VERIFY_WAKE_TREE', 'REFERENCE_WAKE_CHAIN', 'VERIFY_WAKE_CHAIN',
                       'REFERENCE_OBJECT_COMPONENT_TICK', 'REFERENCE_POSE_COMPLETION_C8B65',
                       'REFERENCE_SOURCE_CALL_WORD_STORES', 'REFERENCE_SCALAR_VECTOR_READS',
                       'REFERENCE_INSTRUCTION_CALLBACKS', 'REFERENCE_LITERAL_INSTRUCTIONS',
                       'INSTRUCTION_CENSUS', 'CENSUS_NATIVE_BRIDGES'):
            report['modes'][switch] = run('off', switch)
        if args.benchmark:
            report['benchmark'] = benchmark(run)
            report['benchmark']['cpu'] = args.cpu
        changed = [path for path, value in sources().items() if report['source_sha256'][path] != value]
        if changed:
            raise ValueError(f'Wake inputs changed during comparison {changed}')
    report['passed'] = True
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(report['modes']['direct'])


if __name__ == '__main__':
    main()
