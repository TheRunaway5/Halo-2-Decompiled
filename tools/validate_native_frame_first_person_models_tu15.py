#!/usr/bin/env python3
"""Compare the 3D31C local player lookup and 168DED model call with unchanged TU1.5 instructions."""
import argparse
import copy
import struct
import hashlib
import json
import os
from pathlib import Path
import random
import re
import subprocess
import sys
import tempfile

import native_frame_misc_replacements as frame_misc
from validate_native_object_scalar_transfer_tu15 import ROOT, STATS, UNITS, Xbe, sha
from validate_native_tu15_prt_helpers import PIN, physical_original

TEST = 'tests/native_tu15_frame_first_person_models_tests.cpp'
CALLER = 'src/rendering/effects/source_first_person_light_pose_tu15_generated.cpp'
CALLEE = 'src/gameplay/objects/source_sandbox_special_tu15_generated.cpp'
REGIONS = ((0x4ce000, 4096), (0x4ec000, 4096), (0x4f3000, 4096), (0x4f5000, 8192), (0x502000, 4096),
           (0x61000000, 12288), (0x62000000, 8192))
SOURCES = (CALLER, CALLEE, TEST, *UNITS[:3], 'tests/native_tu15_motion_transfer_common.hpp',
           'src/runtime/source_runtime_write_protection.inc', 'include/halo2/source_runtime_write_protection.hpp',
           'src/physics/physics_live_world_tu15.cpp', 'cmake/PhysicsLiveWorldTu15.cmake', 'tools/validate_native_frame_first_person_models_tu15.py',
           'src/gameplay/animation/native_tu15_first_person_unit_systems.hpp', 'src/gameplay/animation/native_tu15_first_person_unit.hpp', 'src/gameplay/objects/native_tu15_first_person_model_preparation.hpp', 'src/gameplay/objects/native_tu15_frame_first_person_models.hpp',
           'src/physics/runtime/native_tu15_frame_first_person_models_kernel.hpp', 'src/gameplay/objects/native_tu15_frame_first_person_models_entry.hpp', 'tools/native_frame_misc_replacements.py',
           'tools/validate_native_tu15_prt_helpers.py', 'tools/native_object_lookup_production.py',
           'tools/specialize_native_operands.py', 'src/gameplay/native_tu15_small_queries_common.hpp',
           *(f'src/physics/runtime/{p}.hpp' for p in ('native_tu15_object_tick', 'native_tu15_frame_live_state',
             'native_tu15_motion_transfer_policy', 'native_tu15_required_owner_policy',
             'physics_contact_runtime_internal', 'physics_world_runtime_internal')))


def bindings(scratch):
    caller, callee = ((ROOT / path).read_text() for path in (CALLER, CALLEE))
    if not frame_misc.admitted(caller, '3d2b0') or not frame_misc.admitted(callee, '168ded'):
        raise ValueError('Unexpected TU1.5 first-person bodies')
    program = ROOT / 'tools/native_object_lookup_production.py'
    prepared = scratch / 'prepared.cpp'
    subprocess.run([sys.executable, '-B', program, '--source', ROOT / CALLEE, '--output', prepared,
                    '--specialize'], check=True)
    world = (ROOT / 'src/physics/physics_live_world_tu15.cpp').read_text()
    if (sha(ROOT / CALLEE) not in (ROOT / 'cmake/PhysicsLiveWorldTu15.cmake').read_text()
            or prepared.read_text().count('#include "gameplay/objects/native_tu15_frame_first_person_models_entry.hpp"') != 1
            or world.count('first_person_models.emplace(effect_frame_owner(), owner, *this,') != 1
            or world.count('native_frame_first_person_models::prepare_display(') != 1
            or world.count('native_frame_first_person_models::deliver_display(') != 1):
        raise ValueError('Missing direct model entry')
    return {'prepared': sha(prepared), 'caller': frame_misc.OWNERS['3d2b0']['pin'],
            'callee': frame_misc.OWNERS['168ded']['pin']}


def cases(image, scratch):
    rows = []
    rng = random.Random(0x3d35a)
    for n in range(96):
        banks = {base: bytearray(rng.randbytes(size)) for base, size in REGIONS}

        def put(address, value, size=4):
            for base, data in banks.items():
                if base <= address <= base + len(data) - size:
                    data[address-base:address-base+size] = value.to_bytes(size, 'little')
                    return
            raise ValueError(f'Unknown model address {address:x}')

        top = 0x62000ff0 + (n % 20) * 4
        put(top, 0x63000000)
        put(top + 4, 0)
        put(top + 8, 0)
        kind, view = n % 8, (n // 8) % 4
        player = 0xffffffff if kind == 4 or (n % 3 == 0 and kind < 3) else 0x83000001
        unit = 0xffffffff if player == 0xffffffff else 0x81000020 + n
        put(0x4f54f0, 0x61000000)
        put(0x6100000c + view * 4, player)
        put(0x4f54f4, 0x61000100)
        put(0x61000144, 0x61000400)
        put(0x61000400 + 0x21c + 0x2c, unit)
        put(0x4f3218, 0x61000080)
        put(0x61000088, 1 if kind == 0 else 2)
        put(0x5020ba, 255)
        slots = 0x61001000
        put(0x4f6498, slots - 0x20cc * view)
        for index in range(2):
            put(slots + 12 + 0x1010 * index, int(kind != 1 and index == n % 2), 1)
            put(slots + 16 + 0x1010 * index, 0xffffffff if kind == 2 else 1)
        put(slots + 4, unit ^ int(kind == 3))
        put(slots + 8, 0xffffffff if kind == 5 else n + 10)
        put(0x4ecc1c, 0x61000900)
        put(0x61000a38, n + 10 - int(kind == 7))
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[4], gp[6] = top, view
        rows.append(dict(id=n, name=f'model-input-{n}', entry=0x3d31c, gp=gp, unit=unit, kind=kind,
                         xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                         eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                         before_fp=[(0x7f, 0x27f, 0x37f)[n % 3] | ((n % 4) << 10),
                                    0x4100 | ((n % 8) << 11) | (n & 31),
                                    0x1f80 | (((n // 4) % 4) << 13) | (n & 63)],
                         live_x87=[], matrix=0, source=0, max_steps=240, stop_before_entries=[0x3d364],
                         banks=[dict(address=a, before=b.hex()) for a, b in banks.items()]))
    result, proof = physical_original(image, rows, scratch, entries=(0x3d2b0, 0x168ded), regions=REGIONS,
        trace_calls=[dict(entry=0x168ded, arguments=4, gp=True, xmm=True)], trace_extended=True,
        preserve_x87_prefix=True, capture_boundary_x87=True)
    for row, end in zip(rows, result['cases'], strict=True):
        if (row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged']
                or end.get('stopped_at') != 0x3d364 or len(end['calls']) != 1):
            raise ValueError('Incomplete first-person model comparison')
        entry = end['calls'][0]
        expected = [row['gp'][6], row['unit'], 4, 0x4ce3f8]
        if (entry['arguments'] != expected or entry['gp'][4] != row['gp'][4] - 20
                or end['boundary_gp'][4] != row['gp'][4] or end['boundary_gp'][0] != 0):
            raise ValueError('Unexpected first-person model entry')
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=end['writes'])
        for initial, measured in zip(row['banks'], end['banks'], strict=True):
            if initial['address'] != measured['address']:
                raise ValueError('Model input bank moved')
            initial['after'] = measured['after']
    proof.update(scope='3D31C to 3D364 with 168DED, before publication of populated models',
                 ordered_stores=sum(len(row['writes']) for row in rows))
    return rows, proof


def display_cases(image, scratch, models):
    """Start at 168DED with the standalone view's actual frame layout."""
    rows = []
    regions = (*REGIONS[:-1], (0x600ef000, 8192))
    top = 0x600f0000
    for original in models:
        row = copy.deepcopy(original)
        row['name'] = f"display-model-{row['id']}"
        row.update(entry=0x168ded, stop_before_entries=[0x60300000])
        row['view'] = row['gp'][6]
        # The physical driver writes RET and the first two caller words
        # after restoring the banks. Give it the same five-word frame.
        row.update(return_pc=0x60300000, matrix=row['view'], source=row['unit'],
                   stack_arguments=[4, 0x60050000])
        row['gp'][4] = top
        if row['id'] % 2 == 0:
            row['gp'] = [0] * 8
            row['gp'][4] = top
        for bank in row['banks']:
            bank.pop('after', None)
        frame = row['banks'][-1]
        frame['address'] = regions[-1][0]
        data = bytearray.fromhex(frame['before'])
        struct.pack_into('<5I', data, top - frame['address'], 0x60300000, row['view'], row['unit'], 4, 0x60050000)
        frame['before'] = data.hex()
        for name in ('final_gp', 'final_eflags', 'final_xmm', 'final_fp', 'writes'):
            row.pop(name, None)
        rows.append(row)
    scratch.mkdir()
    result, proof = physical_original(image, rows, scratch, entries=(0x168ded,), regions=regions,
                                      preserve_x87_prefix=True, capture_boundary_x87=True)
    for row, end in zip(rows, result['cases'], strict=True):
        if (row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged']
                or end.get('stopped_at') != 0x60300000 or end['boundary_gp'][4] != top + 20
                or end['boundary_gp'][0] != 0):
            raise ValueError('Incomplete standalone model comparison')
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=end['writes'])
        for initial, measured in zip(row['banks'], end['banks'], strict=True):
            if initial['address'] != measured['address']:
                raise ValueError('Standalone model input bank moved')
            initial['after'] = measured['after']
    proof.update(scope='Standalone 168DED through RET 16 at 16910F with the live output address, '
                       'through all eight empty-view exits. Populated views covered separately.',
                 ordered_stores=sum(len(row['writes']) for row in rows))
    return rows, proof


def sources():
    return {name: sha(ROOT / name) for name in SOURCES}


def exercise(binary, fixture, env, report):
    expected = dict(comparisons=256, direct=96, interrupted=8, ordered=1368, physical=96, faults=48)
    counters = dict(calls=248, direct=104, policy=56, inputs=8, writes=80, faults=8)
    report['results'] = {}
    for control in ('', 'REFERENCE_FRAME_FIRST_PERSON_MODELS', 'REFERENCE_NATIVE_FRAME_TICK',
                    'REFERENCE_FIRST_PERSON_MODEL_PREPARATION', 'REFERENCE_FIRST_PERSON_UNIT',
                    'VERIFY_FIRST_PERSON_UNIT', 'VERIFY_FIRST_PERSON_MODEL_PREPARATION',
                    'REFERENCE_FRAME_GATHER', 'REFERENCE_INSTRUCTION_CALLBACKS',
                    'REFERENCE_LITERAL_INSTRUCTIONS', 'INSTRUCTION_CENSUS'):
        options = {'HALO2_' + control: '1'} if control else {}
        result = subprocess.run([binary, fixture], env={**env, STATS: '1', **options}, text=True,
                                capture_output=True, timeout=90)
        if result.returncode != 0:
            raise RuntimeError(f'{control} comparison exited {result.returncode}\n{result.stderr}')
        values = json.loads(result.stdout)
        lines = re.findall(r'^Native first person models: (.+)$', result.stderr, re.MULTILINE)
        stats = [{k: int(v) for k, v in re.findall(r'(\w+)=(-?\d+)', line)} for line in lines]
        if values != {**expected, 'direct': 0 if control else 96, 'interrupted': 0 if control else 8} or stats != ([] if control else [counters]):
            raise ValueError(f'Unexpected {control} result {values}, {stats}')
        report['results'][control or 'direct'] = dict(comparison=values, counters=stats)


def exercise_display(binary, fixture, env, report):
    expected = dict(comparisons=216, physical=96, faults=8, ordered=696)
    report['display'] = {}
    for control in ('', 'REFERENCE_FRAME_VIEW_MODELS', 'REFERENCE_FRAME_FIRST_PERSON_MODELS',
                    'REFERENCE_NATIVE_FRAME_TICK', 'REFERENCE_FIRST_PERSON_MODEL_PREPARATION',
                    'VERIFY_FIRST_PERSON_MODEL_PREPARATION', 'REFERENCE_FRAME_GATHER',
                    'REFERENCE_INSTRUCTION_CALLBACKS', 'REFERENCE_LITERAL_INSTRUCTIONS',
                    'INSTRUCTION_CENSUS', 'REFERENCE_SOURCE_CALL_WORD_STORES',
                    'REFERENCE_LIVE_RENDER_DISPATCH', 'LIVE_DISPATCH_STATS', 'REFERENCE_WRITE_DISPATCH'):
        options = {'HALO2_' + control: '1'} if control else {}
        result = subprocess.run([binary, fixture], env={**env, STATS: '1', **options},
                                text=True, capture_output=True, timeout=90)
        if result.returncode:
            raise RuntimeError(f'{control} display comparison exited {result.returncode}\n{result.stderr}')
        values = json.loads(result.stdout)
        lines = re.findall(r'^Native view model roots: (.+)$', result.stderr, re.MULTILINE)
        stats = [{k: int(v) for k, v in re.findall(r'(\w+)=(-?\d+)', line)} for line in lines]
        if values != {**expected, 'direct': 0 if control else 96, 'interrupted': 0 if control else 8}:
            raise ValueError(f'Unexpected {control} display result {values}, {stats}')
        counters = dict(calls=208, published=176, direct=104, faults=8, stores=880)
        if stats != ([] if control else [counters]):
            raise ValueError(f'Unexpected {control} display counters {stats}')
        report['display'][control or 'direct'] = dict(comparison=values, counters=stats)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    if sha(args.xbe) != PIN:
        raise ValueError('Expected the English TU1.5 executable')
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as work:
        scratch = Path(work)
        report = dict(scratch=work, sanitizers=args.sanitizers, retained_large_artifacts=[], xbe_sha256=PIN,
                      source_sha256=sources(), owners=bindings(scratch))
        rows, report['physical'] = cases(Xbe(args.xbe), scratch)
        display, report['display_original'] = display_cases(Xbe(args.xbe), scratch / 'display', rows)
        binary, fixture = scratch / 'check', scratch / 'cases.json'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler, '-std=c++20', '-O1' if args.sanitizers else '-O2', '-fno-fast-math',
                   '-frounding-math', '-ffp-contract=off', '-ffunction-sections', '-fdata-sections',
                   '-Wl,--gc-sections', '-pthread', '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'),
                   '-I' + str(scratch), *(str(ROOT / path) for path in (TEST, *UNITS[:3])), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'))
        subprocess.run(command, check=True, timeout=360)
        report['compiler_command'] = command
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
        exercise(binary, fixture, env, report)
        fixture.write_text(json.dumps(display))
        exercise_display(binary, fixture, env, report)
        if sources() != report['source_sha256'] or sha(args.xbe) != PIN:
            raise ValueError('Inputs changed during comparison')
    report['passed'] = not scratch.exists()
    if not report['passed']:
        raise RuntimeError('Model fixture was retained')
    if args.report:
        args.report.parent.mkdir(exist_ok=True, parents=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report['results']['direct']))


if __name__ == '__main__':
    main()
