#!/usr/bin/env python3
"""Physical 17C46C–17C49C comparisons for authored BCB70 effects and child boundaries."""
import argparse
import copy
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import validate_native_object_scalar_transfer_tu15 as baseline
from validate_native_tu15_prt_helpers import PIN, physical_original

ROOT = baseline.ROOT
TICK = 'src/physics/native_tu15_frame_tick.cpp'
WORLD = 'src/physics/physics_live_world_tu15.cpp'
FILES = tuple(p for p in baseline.SOURCES if p != WORLD) + (
    'tests/native_tu15_effect_scalar_entry_tests.hpp', 'tools/validate_native_frame_effect_scalar_tu15.py',
    'src/gameplay/objects/native_tu15_effect_scalar_entry.hpp',
    'src/physics/runtime/native_tu15_frame_live_state.hpp', 'src/physics/runtime/native_tu15_frame_effect_update_kernel.hpp',
    'src/runtime/source_runtime_write_protection.inc', 'tools/validate_native_tu15_prt_helpers.py')
FLAGS = ('REFERENCE_FRAME_EFFECT_SCALAR_TRANSFER', 'REFERENCE_FRAME_EFFECT_TRANSFER',
         'REFERENCE_FRAME_EFFECT_UPDATE', 'REFERENCE_OBJECT_SCALAR_TRANSFER',
         'REFERENCE_OBJECT_FUNCTION_SCALAR', 'REFERENCE_EFFECT_FOLLOW', 'VERIFY_EFFECT_FOLLOW')


def digest(text):
    return hashlib.sha256(text.encode()).hexdigest()


def owner_proof():
    cpp = (ROOT / TICK).read_text()
    block = cpp[cpp.index('namespace halo2::native_object_scalar_transfer {'):]
    block = block[:block.index('\n}\n}') + 4]
    if 'deliver_authored<live::LiveState>' not in block or (
            'live::run_10fb70, live::run_10de40, live::run_bc8f0, live::run_bcb70' not in block):
        raise ValueError('Changed LiveSupport continuation')
    world = (ROOT / WORLD).read_text()
    world = world[world.index('effect_update.emplace('):world.index('effect_event.emplace(')]
    if 'native_frame_effect_update::advance,native_object_scalar_transfer::run_authored);' not in world:
        raise ValueError('Lost bound World route')
    live = (ROOT / baseline.LIVE).read_text()
    if digest(live) != '03215d994704c27fae6d0a4dcae04b5873dec9fd3c600cdca61b79d993e2e022':
        raise ValueError('Different LiveSupport image')
    owners = {key: baseline.binding.body(live, key)[0] for key in ('bcb70', '10fb70', '10de40', 'bc8f0')}
    return dict(frame_tick_sha256=digest(block), world_sha256=digest(world),
                live_support={key: digest(body) for key, body in owners.items()})


def bindings(scratch):
    result = baseline.bindings(scratch)
    path = scratch / 'object_scalar.inc'
    text = path.read_text()
    # Keep the extracted type-query body intact. Exercise callbacks only
    # after the genuine RET 8 in the explicit mutation controls.
    call = 'static void run_10de40(WorldState &s) {'
    if text.count(call) != 1 or text.count('static void run_10fb70(WorldState &s) {') != 1:
        raise ValueError('Changed child definitions')
    text = text.replace(call, call.replace('run_10de40', 'type_query_source'), 1)
    text = text.replace('static void run_10fb70(WorldState &s) {',
        'static void run_10de40(WorldState &s) { type_query_source(s); if(after_type)after_type(s); }\n'
        'static void run_10fb70(WorldState &s) {', 1)
    path.write_text(text)
    result['extracted_sha256'] = digest(text)
    return result


def cases(image):
    seed = baseline.cases(image)[:160]
    rows = []
    for n in range(8):
        for mode in range(11):
            row = copy.deepcopy(seed[(144 if mode == 8 else 128) + n])
            banks = {b['address']: bytearray.fromhex(b['before']) for b in row['banks']}
            sp = 0x62000800 + (1 if mode == 10 else 0)
            row['gp'][4] = sp
            row['before_fp'][1] &= 63
            row['eflags'] &= ~0x400
            row['live_x87'] = []
            stack = banks[0x62000000]
            here = sp - 0x62000000
            row['return_pc'], row['matrix'], row['source'] = struct.unpack_from('<III', stack, here)
            row['stack_arguments'] = []
            struct.pack_into('<I', stack, here + 20, 0 if mode == 7 else 0x179d1d)
            struct.pack_into('<I', stack, here + 48, 0 if mode == 9 else 0x60300000)
            data = banks[0x61000000]

            def put(offset, value):
                struct.pack_into('<I', data, offset, value & 0xffffffff)
            if mode != 8:
                put(0x410, 0x147abbcc)
                put(0x414, 0x30005a6)
                put(0x1b64, {1: -2, 2: 2, 3: 1, 4: 2}.get(mode, 0))
                put(0x1b68, 0x61001c00)
                put(0x1c08, 0x147abbcc if mode == 3 else 0x11223344)
                put(0x1c28, 0x147abbcc if mode == 4 else 0x55667788)
                if mode in (5, 6):
                    put(0x1504, 1 << 26)
                    put(0x1514, 0x92340001 if mode == 5 else -1)
                    put(0x1214, 0x61001700)
                    put(0x1700, 0)
                    put(0x1704, 0)
                    put(0x17a8, 0)
                    put(0x17c0, 0)
            row.update(id=len(rows), name=f'authored-{mode}-{n}', mode=mode, direct=mode < 7,
                       stop_before_entries=[0xbc8f0 if mode in (3, 4) else 0x17c49c], max_steps=1000,
                       banks=[dict(address=base, before=data.hex()) for base, data in banks.items()])
            rows.append(row)
    return rows


def physical(image, rows, scratch):
    observed, proof = physical_original(image, rows, scratch, entries=(0x17c370, 0xbcb70, 0x10de40, 0x10fb70),
        regions=baseline.BANKS, trace_calls=[dict(entry=0xbcb70, arguments=3, gp=True, xmm=True)],
        trace_extended=True, preserve_x87_prefix=True, capture_boundary_x87=True)
    complete = inherited = stopped = 0
    for row, end in zip(rows, observed['cases'], strict=True):
        stop, = row['stop_before_entries']
        if (not end['completed'] or end['stopped_at'] != stop or not end['live_x87_unchanged'] or
                row['mode'] != 8 and len(end['calls']) != (1 if stop == 0xbc8f0 else 3 if row['mode'] == 5 else 2)):
            raise ValueError('Incomplete authored interval ' + row['name'])
        complete += stop == 0x17c49c
        inherited += row['mode'] == 5
        stopped += stop == 0xbc8f0
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'], final_xmm=end['boundary_xmm'],
                   final_fp=end['after_fp'], writes=end['writes'])
        for bank, after in zip(row['banks'], end['banks'], strict=True):
            bank['after'] = after['after']
    proof.update(complete=complete, inherited=inherited, stopped_at_bc8f0=stopped)
    return proof


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--compiler', default='clang++')
    parser.add_argument('--sanitize', action='store_true')
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH') or baseline.sha(args.xbe) != PIN:
        parser.error('Use tools/run_test.py and the original TU1.5 image')
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    evidence = dict(scratch=str(scratch), passed=False, retained_large_artifacts=[], xbe_sha256=PIN,
                    source_sha256={p: baseline.sha(ROOT / p) for p in FILES}, runs=[])
    try:
        evidence['bound'] = owner_proof()
        evidence['bindings'] = bindings(scratch)
        image = baseline.Xbe(args.xbe)
        rows = cases(image)
        evidence['physical'] = physical(image, rows, scratch)
        fixture, exe = scratch / 'rows.json', scratch / 'children'
        fixture.write_text(json.dumps(rows, separators=(',', ':')))
        evidence['fixture_sha256'] = baseline.sha(fixture)
        command = [args.compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread', '-Isrc', '-Iinclude',
                   '-I' + str(scratch), '-DHALO2_TEST_EFFECT_SCALAR_ENTRY=1',
                   baseline.TEST, *baseline.UNITS, '-o', str(exe)]
        if args.sanitize:
            command[1:1] = ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        evidence['build'] = command
        subprocess.run(command, cwd=ROOT, check=True)
        for flag in ('', *FLAGS):
            env = dict(os.environ, HALO2_NATIVE_FRAME_TICK_STATS='1')
            for key in FLAGS:
                env.pop('HALO2_' + key, None)
            if flag:
                env['HALO2_' + flag] = '1'
            argv = [str(exe), str(fixture), 'checked' if flag else 'authored']
            proc = subprocess.run(argv, env=env, cwd=ROOT, text=True, capture_output=True)
            record = dict(command=argv, control=flag, status=proc.returncode, stderr=proc.stderr[-3000:])
            evidence['runs'].append(record)
            if proc.returncode:
                raise ValueError(proc.stderr[-2500:])
            record.update(json.loads(proc.stdout))
            if (record['physical'] != len(rows) or record['changed'] != 2 or record['interrupted'] != 10 or
                    record['ordered'] != sum(len(row['writes']) for row in rows) or
                    bool(record['direct']) == bool(flag)):
                raise ValueError('Missing comparison or negative control ' + flag)
        changed = [p for p, old in evidence['source_sha256'].items() if baseline.sha(ROOT / p) != old]
        if changed or evidence['bound'] != owner_proof():
            raise ValueError('Changed inputs ' + str(changed))
        evidence['passed'] = True
    finally:
        args.report.write_text(json.dumps(evidence, sort_keys=True, indent=2) + '\n')
    print(f"{len(rows)} physical authored intervals, {len(evidence['runs'])} modes, {args.report}")


if __name__ == '__main__':
    main()
