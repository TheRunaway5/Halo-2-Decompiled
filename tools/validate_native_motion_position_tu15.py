#!/usr/bin/env python3
"""Check 323B69 motion transfers against the retained World owner and original i386."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import re
import statistics
import subprocess
import tempfile

import native_frame_misc_replacements as misc
import native_object_motion_tail_replacements as motion
import native_world_position_transform_2e4690_replacements as world
from validate_native_object_scalar_transfer_tu15 import ROOT, STATS, UNITS, Xbe, sha
from validate_native_tu15_prt_helpers import PIN, physical_original

LIVE = 'src/physics/physics_live_support_tu15_generated.cpp'
WORLD = 'src/physics/runtime/physics_world_runtime_generated.cpp'
DISPATCHER = 'src/physics/physics_live_world_tu15.cpp'
TEST = 'tests/native_tu15_motion_position_tests.cpp'
REFERENCE = 'HALO2_REFERENCE_MOTION_POSITION'
BANKS = ((0x41b000, 4096), (0x46a000, 4096), (0x61000000, 8192), (0x62000000, 8192))


def samples(image):
    rng = random.Random(0x323b69)
    rows = []
    for n in range(128):
        sp = 0x62001000 + (n % 8) * 4
        motion = 0x61000f60 if n & 8 else 0x61000200
        source = motion + 0x80 if n % 11 == 3 else 0x61000800
        banks = {addr: bytearray(size) for addr, size in BANKS}

        def put(at, values):
            for start, data in banks.items():
                if start <= at and at + 4 * len(values) <= start + len(data):
                    data[at-start:at-start+4*len(values)] = b''.join(v.to_bytes(4, 'little') for v in values)
                    return
            raise ValueError('Escaped motion banks')

        for address in (0x41bf00, 0x46a0cc, 0x46a0d0, 0x46a0e8):
            put(address, [int.from_bytes(image.read(address, 4), 'little')])
        # Exercise both quaternion branches and all three negative-trace diagonals.
        unit, neg = 0x3f800000, 0xbf800000
        xyz = ([unit] * 3 if n % 4 == 0 else [unit if axis == n % 4 - 1 else neg for axis in range(3)])
        transform = [0] * 12 + [rng.getrandbits(32) for _ in range(4)]
        for i in range(3):
            transform[i * 5] = xyz[i]
            transform[4 * i + 3] = rng.getrandbits(32)
        point = [rng.getrandbits(32) for _ in range(4)]
        point[n % 3] = (0, 0x80000000, 1, 0x7f800001, 0xffc00001, unit, neg, 0xff800000)[n % 8]
        put(motion + 0x20, point)
        put(motion + 0x6c, [unit if n & 1 else 0])
        put(source, transform)
        put(sp, [0x63000000, source, 0])
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[1], gp[4] = motion, sp
        rows.append(dict(id=n, name=f'motion-position-{n}', entry=0x323b20, gp=gp,
                         xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                         eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                         before_fp=[(0x7f, 0x27f, 0x37f)[n % 3] | (n % 4 << 10),
                                    0x4100 | ((n % 8) << 11) | (n & 31),
                                    0x1f80 | ((n // 4 % 4) << 13) | (n & 63) | ((n >> 6) << 15)],
                         live_x87=[], matrix=source, source=0, max_steps=256,
                         banks=[dict(address=addr, before=data.hex()) for addr, data in banks.items()]))
    return rows


def physical(image, rows, directory):
    for pc, target in ((0x323b5c, 0x2e4350), (0x323b69, 0x2e4690)):
        call = image.read(pc, 5)
        if call[0] != 0xe8 or pc + 5 + int.from_bytes(call[1:], 'little', signed=True) != target:
            raise ValueError(f'Unexpected original {pc:x} target')
    trace = [0x323b69, 0x2e4690, 0x323b6e]
    result, proof = physical_original(image, rows, directory,
        entries=(0x323b20, 0x2e4350, 0x2e4690), regions=BANKS,
        trace_calls=[dict(entry=pc, arguments=2 if pc == 0x2e4690 else 0, gp=True, xmm=True) for pc in trace],
        trace_extended=True, preserve_x87_prefix=True, capture_boundary_x87=True)
    count, stores = 0, 0
    for row, end in zip(rows, result['cases'], strict=True):
        if (row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged'] or
                [c['entry'] for c in end['calls']] != trace):
            raise ValueError('Incomplete original motion path ' + row['name'])
        _, child, resume = end['calls']
        motion, sp = row['gp'][1], row['gp'][4]
        if (child['arguments'] != [motion + 0x80, motion + 0x20] or child['gp'][1] != motion + 0x70 or
                child['gp'][4] != sp - 20 or resume['gp'][4] != sp - 8):
            raise ValueError('Original motion address or stack disagreement')
        writes = []
        banks = {b['address']: bytearray.fromhex(b['before']) for b in row['banks']}
        for write in end['writes']:
            data = bytes.fromhex(write['written'])
            base = next(a for a, bank in banks.items() if a <= write['address'] < a + len(bank))
            offset = write['address'] - base
            if banks[base][offset:offset+len(data)].hex() != write['before']:
                raise ValueError('Original write preimage changed')
            banks[base][offset:offset+len(data)] = data
            for start in range(0, len(data), 8):
                part = data[start:start+8]
                writes.append([write['instruction'], write['address'] + start, len(part), int.from_bytes(part, 'little')])
        count += len(end['writes'])
        stores += len(writes)
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=writes)
        for source, measured in zip(row['banks'], end['banks'], strict=True):
            if source['address'] != measured['address'] or banks[source['address']].hex() != measured['after']:
                raise ValueError('Physical bank moved')
            source['after'] = measured['after']
    proof.update(scope='323B20 including original 2E4350 and 2E4690', original_stores=count,
                 ordered_stores=stores, store_partition='MOVAPS committed as low and high 8-byte writes')
    return proof


def bindings(directory, aliases=None):
    live = (ROOT / LIVE).read_text()
    source = (ROOT / WORLD).read_text()
    if aliases:
        prepared = (aliases / Path(LIVE).relative_to('src')).read_text()
        observed = (aliases / Path(WORLD).relative_to('src')).read_text()
    else:
        prepared = motion.install(live, misc.install(live, live, ['2e4350'])[0])[0]
        observed = source.replace('if(target==selected(0x2e0ba0u,s.image)){run_2e0ba0(s);return;}',
            'if(target==(s.image==SourcePhysicsContactImage::MapPack11?0x2e0ba0u:0x2e4690u)){run_2e0ba0(s);return;}')
    observed = world.install(source, observed)[0]
    parent = motion.body(prepared, '323b20')[0]
    child = misc.body(prepared, '2e4350', complete_cfg=True)[0]
    leaf = world.BODY.search(observed)[0]
    original = motion.body(live, '323b20')[0]
    if (hashlib.sha256(original.encode()).hexdigest() != motion.PINS['323b20'] or
            motion.prefix(original, '323b20') not in parent or
            'native_rotation_quaternion_detail::bridge(s,' not in child):
        raise ValueError('Missing authenticated motion owner')
    dispatch = re.search(r'^static void dispatch\(WorldState &s,.*', prepared, re.M)[0]
    if ('0x2e4690u' in dispatch or 's.required(site,target,tail)' not in dispatch or
            '{0x2e4690u,0x2e0ba0u,Module::World},' not in
            (ROOT / 'src/physics/physics_live_entries_tu15.hpp').read_text()):
        raise ValueError('LiveSupport no longer requires World 2E4690')
    fragments = [
        source[source.index('struct ObservedWorldState :'):source.index('// END authenticated physics world observation')],
        leaf,
        'namespace original {', motion.body(live, '2e4350')[0], original, '}',
        'namespace prepared { namespace rotation {',
        re.search(r'^void native_frame_misc_reference_2e4350\(.*?^\}', prepared, re.M | re.S)[0],
        child, '}',
        'static void run_2e4350(WorldState &s) { rotation::run_2e4350(s); if(after_rotation) after_rotation(s); }',
        re.search(r'^void native_motion_reference_323b20\(.*?^\}', prepared, re.M | re.S)[0],
        parent, '}']
    (directory / 'motion_position.inc').write_text('\n'.join(fragments) + '\n')
    return dict(full_alias=bool(aliases), **{name: hashlib.sha256(block.encode()).hexdigest()
                for name, block in [('323b20', parent), ('2e4350', child), ('2e4690', leaf)]})


SOURCES = (LIVE, WORLD, TEST, *UNITS[:3], 'include/halo2/source_runtime_write_protection.hpp',
           'tests/native_tu15_motion_transfer_common.hpp', 'src/physics/runtime/native_tu15_body_island_transfer.hpp',
           'src/runtime/source_runtime_write_protection.inc', 'include/halo2/native_tu15_geometry_leaf_kernel.hpp',
           'src/physics/physics_live_entries_tu15.hpp', 'src/physics/runtime/physics_contact_runtime_internal.hpp',
           'tools/validate_native_motion_position_tu15.py', 'tools/validate_native_tu15_prt_helpers.py',
           'tools/native_object_motion_tail_replacements.py', 'tools/native_frame_misc_replacements.py',
           'tools/native_world_position_transform_2e4690_replacements.py',
           *(f'src/physics/runtime/native_tu15_{name}.hpp' for name in
             ('component_transform', 'motion_position', 'motion_position_kernel', 'motion_transfer_policy', 'object_motion_tail',
              'motion_call', 'object_tick', 'geometry_leaf_frame', 'rotation_quaternion',
              'world_position_transform_2e4690', 'required_owner_policy')))


def owner_proof():
    dispatcher = (ROOT / DISPATCHER).read_text()
    captures = ['#include "physics/runtime/native_tu15_motion_position_kernel.hpp"',
                'const native_motion_position::Scope position(frame,active,*this,&lease);',
                'motion_position.emplace(frame,active,*this);',
                'case Module::World:source_run_physics_world_runtime_selected_observations(']
    if any(dispatcher.count(pattern) != 1 for pattern in captures):
        raise ValueError('Unexpected motion World binding')
    return {name: sha(ROOT / name) for name in SOURCES}


def exercise(binary, fixture, report, env):
    modes = [('direct', ''), ('reference', REFERENCE), ('world', 'HALO2_REFERENCE_WORLD_POSITION_TRANSFORM_2E4690'),
             ('parent', 'HALO2_REFERENCE_OBJECT_MOTION_TAIL'), ('quaternion', 'HALO2_REFERENCE_ROTATION_QUATERNION'),
             ('verify', 'HALO2_VERIFY_OBJECT_MOTION_TAIL'), ('dispatch', 'HALO2_REFERENCE_WRITE_DISPATCH'),
             ('scalar', 'HALO2_REFERENCE_WARM_SCALAR_STORE'), ('fusion', 'HALO2_REFERENCE_DIRECT_WRITE_FUSION')]
    for mode, flag in modes:
        settings = {flag: '1'} if flag else {}
        result = subprocess.run([binary, fixture, mode], env={**env, STATS: '1', **settings},
                                capture_output=True, text=True, timeout=100)
        if result.returncode:
            raise RuntimeError(mode + ': ' + result.stderr[-4000:])
        measured = json.loads(result.stdout)
        report[mode] = measured
        if measured['ordered'] != report['physical']['ordered_stores'] or measured['physical'] != 128:
            raise ValueError('Incomplete original caller replay')
        if mode == 'direct':
            match = re.fullmatch(r'Native motion position: ((?:[a-z_]+=\d+\s*)+)', result.stderr)
            if not match:
                raise ValueError('Missing direct counters: ' + result.stderr)
            stats = {k: int(v) for k, v in re.findall(r'([a-z_]+)=(\d+)', match[1])}
            if (stats['calls'] != stats['direct'] + stats['declined'] or not all(stats.values()) or
                    stats['direct'] != measured['direct'] or stats['presented'] != measured['presented'] or
                    stats['faults'] != measured['direct_faults']):
                raise ValueError('Mismatched direct counters')
            report['statistics'] = stats
        else:
            baseline = report['direct']
            if (measured['direct'] or measured['external'] != baseline['external'] + baseline['direct'] or
                    any(measured[k] != baseline[k] for k in ('comparisons', 'faults', 'ordered', 'physical'))):
                raise ValueError(f'Forced owner changed behavior in {mode}')
        if mode == 'verify':
            if 'ordered accesses' not in result.stderr or 'identical' not in result.stderr:
                raise ValueError('The motion caller was not verified')
            report['verification'] = result.stderr.strip()


def benchmark(binary, fixture, env, cpu):
    samples = {'direct': [], 'reference': []}
    command = ['taskset', '-c', str(cpu)] if cpu is not None else []
    for index in range(13):
        for mode in (('direct', 'reference') if index % 2 else ('reference', 'direct')):
            result = subprocess.check_output([*command, binary, fixture, 'bench'], text=True, timeout=45,
                                             env={**env, REFERENCE: '1' if mode == 'reference' else ''})
            samples[mode].append(json.loads(result)['ns'])
    paired = [a-b for a, b in zip(samples['direct'], samples['reference'], strict=True)]
    return dict(scope='Isolated 323B20 in SourceRuntimeMemory using the selected World leaf and packet boundary. '
                      'Excludes the full World dispatcher lookup, game and renderer.',
                iterations_per_process=100000, cpu=cpu, samples_ns=samples,
                medians_ns={m: statistics.median(v) for m, v in samples.items()},
                direct_minus_reference_quartiles_ns=statistics.quantiles(paired, n=4, method='inclusive'))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--prepared-root', type=Path, help='Optional build/native-operands directory')
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--benchmark', action='store_true')
    parser.add_argument('--cpu', type=int)
    args = parser.parse_args()
    if sha(args.xbe) != PIN:
        raise ValueError('Expected the English TU1.5 executable')
    image = Xbe(args.xbe)
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as work:
        scratch = Path(work)
        report = dict(source_sha256=owner_proof(), dispatcher_sha256=sha(ROOT / DISPATCHER),
                      retained_large_artifacts=[], scratch=work, sanitizers=args.sanitizers, xbe_sha256=PIN,
                      owners=bindings(scratch, args.prepared_root))
        rows = samples(image)
        report['physical'] = physical(image, rows, scratch)
        fixture, binary = scratch / 'cases.json', scratch / 'check'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler, '-std=c++20', '-O1' if args.sanitizers else '-O2', '-fno-fast-math',
                   '-frounding-math', '-ffp-contract=off', '-ffunction-sections', '-fdata-sections',
                   '-Wl,--gc-sections', '-pthread', '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'),
                   '-I' + str(scratch), *(str(ROOT / path) for path in (TEST, *UNITS[:3])), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'))
        subprocess.run(command, check=True, timeout=300)
        report['compiler_command'] = command
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
        exercise(binary, fixture, report, env)
        if args.benchmark:
            report['benchmark'] = benchmark(binary, fixture, env, args.cpu)
        if owner_proof() != report['source_sha256']:
            raise ValueError('A compiled source changed during the comparison')
        report['dispatcher_after_sha256'] = sha(ROOT / DISPATCHER)
        report['passed'] = True
        if args.report:
            args.report.parent.mkdir(exist_ok=True, parents=True)
            args.report.write_text(json.dumps(report, indent=2) + '\n')
        print(json.dumps({k: report[k] for k in ('direct', 'reference', 'statistics', 'verification')}))


if __name__ == '__main__':
    main()
