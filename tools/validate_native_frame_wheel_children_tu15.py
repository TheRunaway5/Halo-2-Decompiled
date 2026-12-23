#!/usr/bin/env python3
"""Check the selected 20FC19–20FC34 wheel calls and the enclosing 20FBB0 transfer."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import statistics
import struct
import subprocess
import tempfile

from validate_native_frame_vehicle_contact_tu15 import (
    ROOT, STORAGE, PIN, Xbe, physical_original, sha, HEAP, REGIONS as PARENT_REGIONS, cases as wheel_parent_cases,
)
import native_frame_misc_replacements as live
import native_vehicle_contact_updates_tu15 as motion
import native_world_contact_pair_replacements as pairs
import native_world_object_queries_replacements as queries

REGIONS = PARENT_REGIONS + ((0x50e000, 4096),)
TEST = ROOT / 'tests/native_tu15_frame_wheel_children_tests.cpp'
RUNTIME = ROOT / 'src/physics/runtime'
VEHICLES = ROOT / 'src/physics/vehicles'
WORLD = RUNTIME / 'physics_world_runtime_generated.cpp'
MOTION = VEHICLES / 'physics_vehicle_contact_state_tu15_generated.cpp'
SUPPORT = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
TICK = ROOT / 'src/physics/native_tu15_frame_tick.cpp'
WINDOW = ROOT / 'include/halo2/source_runtime_write_protection.hpp'
PHANTOM = ROOT / 'src/physics/physics_phantom_world_tu15_generated.cpp'
ENTRIES = ROOT / 'src/physics/physics_live_entries_tu15.hpp'
GATE = ROOT / 'cmake/PhysicsLiveWorldTu15.cmake'


def sources():
    files = [Path(__file__).resolve(), TEST, WORLD, MOTION, SUPPORT, TICK, WINDOW, *STORAGE,
             ROOT / 'tests/native_tu15_motion_transfer_common.hpp',
             ENTRIES, PHANTOM, GATE,
             ROOT / 'src/runtime/source_runtime_write_protection.inc',
             ROOT / 'include/halo2/source_runtime_memory.hpp',
             ROOT / 'include/halo2/physics_world_runtime.hpp',
             ROOT / 'tools/validate_native_frame_vehicle_contact_tu15.py',
             ROOT / 'tools/validate_native_tu15_prt_helpers.py',
             ROOT / 'tools/observe_native_campaign_ai_vector_math_tu15.cpp',
             Path(live.__file__), Path(motion.__file__), Path(pairs.__file__), Path(queries.__file__)]
    files.extend(VEHICLES / name for name in (
        'native_tu15_vehicle_contact_updates.hpp', 'native_tu15_frame_vehicle_contact.hpp',
        'physics_vehicle_motion_math_internal.hpp', 'physics_vehicle_motion_internal.hpp',
        'physics_vehicle_runtime_internal.hpp'))
    files.extend(RUNTIME / f'native_tu15_{name}.hpp' for name in (
        'frame_vehicle_contact_kernel', 'frame_vehicle_contact_scope', 'frame_live_state', 'frame_inputs',
        'frame_wheel_distance', 'aim_clusters_systems',
        'havok_contact_effect', 'havok_contact_effect_systems', 'observed_contact_frame', 'contact_pair_frame',
        'object_queries_frame', 'required_owner_policy', 'object_tick', 'frame_tick'))
    files.extend(RUNTIME / name for name in (
        'physics_world_runtime_internal.hpp', 'physics_contact_runtime_internal.hpp',
        'physics_instruction_remap_tu15.hpp', 'physics_solver_internal.hpp'))
    return {str(file.relative_to(ROOT)): sha(file) for file in files}


def owners():
    if not live.admitted(SUPPORT.read_text(), '20fbb0'):
        raise ValueError('Wheel caller identity changed')
    if sha(MOTION) != motion.UNITS[MOTION.name][0] or motion.UNITS[MOTION.name][1]['20fcb0'] != 'visit_contacts':
        raise ValueError('Visit owner changed')
    world = WORLD.read_text()
    for unit, entry in ((pairs, '1d8ef0'), (queries, '229490')):
        _, entries = unit.install(world, world)
        if entry not in entries:
            raise ValueError(f'Budget owner changed at {entry}')
    gate = GATE.read_text()
    for variable, path in (('frame_tick', SUPPORT), ('pair_world', WORLD), ('wheel_contacts', MOTION),
                           ('wheel_phantom', PHANTOM), ('wheel_entries', ENTRIES)):
        if f'{variable}_hash STREQUAL "{sha(path)}"' not in gate:
            raise ValueError(f'Changed CMake owner binding for {path}')
    tick = TICK.read_text()
    if ('COMPILE_DEFINITIONS HALO2_NATIVE_FRAME_WHEEL_CHILDREN=1' not in gate or
            '#ifdef HALO2_NATIVE_FRAME_WHEEL_CHILDREN' not in tick or
            tick.count('deliver<live::LiveState,calls>') != 1):
        raise ValueError('Expected one selected child binding')


def cases():
    # Both controller routes, unaligned stack and page boundaries. Vary
    # the signed owner count, capacity, releases and current selection.
    for i, row in enumerate(wheel_parent_cases()):
        top = row['gp'][4] - 40
        box, state = HEAP + 0x700, HEAP + 0xa40
        entries, groups, data = HEAP + 0x200, HEAP + 0x800, HEAP + 0xc00
        banks = {b['address']: bytearray.fromhex(b['before']) for b in row['banks']}
        banks[0x50e000] = bytearray(4096)

        def put(address, value, size=4):
            base = next(p for p, b in banks.items() if p <= address < p+len(b))
            struct.pack_into({1: '<B', 2: '<H', 4: '<I'}[size], banks[base], address-base, value)

        variant = i % 18
        kind = (0x89abcdef, 1, 0xff, 0, 0xfffffffd)[i % 5]
        skip = (1, 0xff, 0x80, 0)[i % 4] if variant in (3, 6, 7, 11, 15, 17) else 0
        energy = (0x80000000, 0, 0x3f800000, 0x7fc00004, 0x7f800005, 0xffffffff, 0x102)[i % 7]
        gp = row['gp']
        gp[:] = [skip, kind, gp[2], top+0x160, top, top+0x144, 0xffffffff, state]
        put(top+20, box)
        put(top+24, energy)
        put(box, 0xc0910001)
        count = (0, 0, 0xffff, 1, 1, 0, 15, 16, 0, 1, 0, 0xffff, 0, 1, 0, 0, 0, 1)[variant]
        missing = variant in (0, 5, 8, 11, 14, 15)
        put(state+0x20, 0xffffffff if missing else 0x77770001)
        put(groups+64+2, count, 2)
        if count in (1, 15, 16):
            for j in range(count):
                put(groups+64+4+4*j, 0x43210001)
        put(data+160+8, 1 if variant == 13 else 0, 2)
        if variant == 13:
            gp[1] = kind = 1
            put(data+160+0xd, 1, 1)
        positive = variant in (8, 9, 10, 11, 13)
        put(entries+0x3c, 31 if positive else (33 if variant in (4, 5, 7) else 32))
        put(0x50ec10, 0xffffffff)
        if variant in (12, 14, 15, 16, 17):
            put(0x50ec10, 2)
            put(0x50ec1c, 0xffffffff if variant == 12 else 0x43210001)
            put(0x50ec18, 0xffffffff)
            put(0x50ec14, 0x43210001)
            put(data+160+4, 0x7fc01234 if variant == 15 else 0xff800000)
        row.update(name=f'visit-budget-{i}', entry=0x20fc19, stop_before_entries=[0x20fc34],
                   max_steps=1900, variant=variant, skip=skip, kind=kind, empty=missing or count in (0, 0xffff),
                   banks=[dict(address=p, before=b.hex()) for p, b in banks.items()])
        yield row


def physical(xbe, work):
    if sha(xbe) != PIN:
        raise ValueError('Expected original Xbox TU1.5 image')
    rows = list(cases())
    original, proof = physical_original(Xbe(xbe), rows, work,
        entries=(0x20fbb0, 0x20fcb0, 0x22e1b0, 0x1dd7b0, 0x22dd90), regions=REGIONS, capture_boundary_x87=True)
    stores = 0
    for row, end in zip(rows, original['cases'], strict=True):
        if (not end['completed'] or end['id'] != row['id'] or end['boundary_x87']
                or end['stopped_at'] != 0x20fc34):
            raise ValueError(f'Original case {row["id"]} did not reach 20FC34')
        row.update(final_gp=end['boundary_gp'], final_xmm=end['boundary_xmm'], final_fp=end['after_fp'],
                   final_eflags=end['boundary_eflags'],
                   writes=[[w[k] for k in ('instruction', 'address', 'before', 'written')] for w in end['writes']])
        stores += len(row['writes'])
    proof.update(ordered_stores=stores, cases_sha256=hashlib.sha256(json.dumps(rows, sort_keys=True).encode()).hexdigest())
    return rows, proof


def instrument(work):
    # On the sanitizer pass, independently observe every write that a
    # selected unobserved call actually commits. Keep timing uninstrumented.
    text = WINDOW.read_text()
    marker = 'class SourceRuntimeNativeWriteWindow final {\npublic:'
    hook = 'if(input.size()==4)std::memmove(block.bytes+offset,input.data(),4);'
    if text.count(marker) != 1 or text.count(hook) != 1:
        raise ValueError('Store boundary changed')
    text = text.replace(marker, marker + '\n    inline static thread_local void '
                        '(*probe)(std::uint32_t,const std::byte *,std::span<const std::byte>){};')
    text = text.replace(hook, 'if(probe)probe(address,block.bytes+offset,input);\n                ' + hook)
    target = work / 'halo2/source_runtime_write_protection.hpp'
    target.parent.mkdir()
    target.write_text(text)
    return sha(target)


def analyze(samples):
    reference, candidate = zip(*samples)
    delta = [a-b for a, b in samples]
    return dict(samples=len(samples), improved=sum(v > 0 for v in delta),
                reference_ns=round(statistics.median(reference), 2),
                candidate_ns=round(statistics.median(candidate), 2), saved_ns=round(statistics.median(delta), 2))


def check(args, report, work):
    owners()
    rows, proof = physical(args.xbe, work)
    report['physical'] = proof
    fixture, binary = work / 'cases.json', work / 'check'
    fixture.write_text(json.dumps(rows, separators=(',', ':')))
    cmd = [args.compiler, '-std=c++20', '-DHALO2_NATIVE_FRAME_TICK=1', '-DNDEBUG',
           '-O1' if args.sanitizers else '-O3', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
           '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread', '-Wno-ignored-attributes',
           '-I'+str(work), '-I'+str(ROOT/'include'), '-I'+str(ROOT/'src'), '-I'+str(ROOT/'tests'),
           str(TEST), *map(str, STORAGE), '-o', str(binary)]
    if args.sanitizers:
        report['traced_window_sha256'] = instrument(work)
        cmd += ['-DWHEEL_DIRECT_TRACE=1', '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                '-fno-omit-frame-pointer', '-no-pie', '-fno-pie']
    report['command'] = cmd
    subprocess.run(cmd, check=True, timeout=480)
    base = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
    base['HALO2_NATIVE_FRAME_TICK_STATS'] = '1'
    for control, mask in (('', 3), ('FRAME_WHEEL_CHILDREN', 0), ('CONTACT_PAIR', 1), ('OBJECT_QUERIES', 1),
                          ('VEHICLE_CONTACT_UPDATES', 2), ('FRAME_VEHICLE_CONTACT', 0)):
        env = dict(base)
        if control:
            env['HALO2_REFERENCE_' + control] = '1'
        measure = args.measure_cpu is not None and not control
        run = ['taskset', '-c', str(args.measure_cpu)] if measure else []
        run.extend([str(binary), str(fixture), str(mask)])
        if measure:
            run.append('cost')
        p = subprocess.run(run, env=env, timeout=240, capture_output=True, text=True)
        if p.returncode:
            raise RuntimeError(f'Wheel comparison {control or "direct"} failed ({p.returncode}) {p.stderr[-2000:]}')
        counts = json.loads(p.stdout)
        timing = counts.pop('timing')
        if control != 'FRAME_VEHICLE_CONTACT' and counts['parents'] != 16:
            raise ValueError('Enclosing wheel submission was not exercised')
        if not control:
            if counts['guarded'] != proof['ordered_stores'] or counts['stores'] != proof['ordered_stores']:
                raise ValueError('Guard or observer coverage is incomplete')
            if not counts['callbacks'] or not counts['declines'] or not counts['visits']:
                raise ValueError('Missing direct or callback case')
            if args.sanitizers and not counts['direct_stores']:
                raise ValueError('Direct stores were not traced')
        report['controls'][control or 'direct'] = counts
        if measure:
            report['cost'] = dict(cpu=args.measure_cpu, clock='CLOCK_PROCESS_CPUTIME_ID',
                scope='Two calls, 700 repetitions per sample in alternating order. Minimal owner. Concurrent system activity.',
                samples={key: analyze(values) for key, values in timing.items()})
    if report['sources'] != sources():
        raise ValueError('Wheel sources changed during comparison')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--measure-cpu', type=int)
    args = parser.parse_args()
    if args.measure_cpu is not None and args.sanitizers:
        parser.error('Run timing separately from the instrumented sanitizer build')
    report = dict(scope='20FC19 through 20FC34 physical. Additional host-only parent submission with an energy '
                        'fixture, service changes, guard stops and selector mutation.',
                  sources=sources(), xbe=sha(args.xbe), passed=False, sanitized=args.sanitizers,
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
