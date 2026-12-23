#!/usr/bin/env python3
"""Compare LiveSupport ray setup and DeathCycle's first opcode with English TU1.5."""
import argparse
import json
import os
from pathlib import Path
import random
import re
import subprocess
import tempfile

from validate_native_object_scalar_transfer_tu15 import ROOT, STATS, UNITS, Xbe, sha
from validate_native_tu15_prt_helpers import PIN, physical_original
from validate_native_mopp_ray_setup_frame_tu15 import REGIONS

TEST = 'tests/native_tu15_frame_ray_program_tests.cpp'
CALLER = 'src/physics/physics_live_support_tu15_generated.cpp'
CALLEE = 'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp'
FILES = (TEST, CALLER, CALLEE, *UNITS[:3], 'tests/native_tu15_motion_transfer_common.hpp',
         'src/physics/physics_live_world_tu15.cpp', 'src/runtime/source_runtime_write_protection.inc',
         'include/halo2/source_runtime_write_protection.hpp', 'tools/specialize_native_operands.py',
         'tools/native_mopp_ray_traversal_replacements.py', 'tools/native_frame_effect_update.py',
         'tools/validate_native_frame_ray_program_tu15.py', 'tools/validate_native_tu15_prt_helpers.py',
         'tools/validate_native_mopp_ray_setup_frame_tu15.py',
         *(f'src/physics/runtime/native_tu15_{item}.hpp' for item in (
             'frame_ray_program', 'frame_mopp_ray', 'frame_mopp_ray_kernel', 'frame_effect_update_state',
             'frame_update_entry', 'frame_live_state', 'mopp_ray_traversal', 'mopp_ray_setup_provider',
             'mopp_ray_caller_frame', 'mopp_ray_dispatch', 'mopp_ray_dispatch_tables')))
BEFORE = ('REFERENCE_SCOPED_ACCESS', 'REFERENCE_MOPP_RAY_SETUP', 'REFERENCE_MOPP_RAY_TRAVERSAL')
READ = ('REFERENCE_SMALL_MEMORY_TRANSFERS', 'REFERENCE_SCALAR_VECTOR_READS')
UNBOUND = ('REFERENCE_FRAME_MOPP_RAY', 'REFERENCE_FRAME_COLLECTION_ARGUMENTS')
SWITCHES = (
    'REFERENCE_FRAME_RAY_PROGRAM', 'REFERENCE_FRAME_WORDS', 'REFERENCE_LIVE_ENTRY_SCAN',
    'REFERENCE_DIRECT_WRITE_FUSION', 'CENSUS_NATIVE_BRIDGES', 'LIVE_DISPATCH_STATS',
    'REFERENCE_NATIVE_FRAME_TICK', 'REFERENCE_OBJECT_MOTION_TAIL', 'VERIFY_OBJECT_MOTION_TAIL',
    'REFERENCE_INSTRUCTION_CALLBACKS', 'REFERENCE_LITERAL_INSTRUCTIONS', 'INSTRUCTION_CENSUS',
    'REFERENCE_SOURCE_CALL_WORD_STORES', 'REFERENCE_WARM_SCALAR_STORE', 'REFERENCE_WRITE_DISPATCH',
    *UNBOUND, *BEFORE, *READ,
)


def sources():
    return {name: sha(ROOT / name) for name in FILES}


def owners():
    # Both installers verify their selected, fully prepared bodies. Also
    # check the link across owners and the observed and unobserved arms.
    from specialize_native_operands import specialize
    world = (ROOT / 'src/physics/physics_live_world_tu15.cpp').read_text()
    if (world.count('native_frame_mopp_ray::enter_collector,mopp_program_call());') != 2
            or world.count('source_death_cycle_runtime_tu15_owns_entry(0x30aa70u)') != 1):
        raise ValueError('Missing World MOPP program binding')
    owners = {}
    for path, required in (
        (CALLER, ('switch(setup_provider<true>(s,[&]{dispatch(s,0x30aa70u,0x30b952u,false);}',
                  'if (halo2::native_mopp_ray_setup_detail::observed_setup_provider(s,',
                  'L_native_setup_30b952: s.instruction_literal(0x30b952u);')),
        (CALLEE, ('#define HALO2_FRAME_RAY_PROGRAM 1', 'static void run_30aa70(WorldState &s) {',
                  'if (halo2::native_mopp_ray_traversal_detail::bridge_instanced_ray(s,',
                  'switch(entry_prefix<EntryOwner::death>(s))', 'case 0x30aa70u:run_30aa70(s);break;',
                  '#include "physics/runtime/native_tu15_frame_update_entry.hpp"')),
    ):
        body, receipt = specialize((ROOT / path).read_text())
        for marker in required:
            if body.count(marker) != 1:
                raise ValueError(f'{path} lost its selected MOPP path at {marker}')
        owners[path] = receipt['specialized_sha256']
    return owners


def cases(image, scratch):
    rng = random.Random(0x30b952)
    rows = []
    values = (0, 0x80000000, 1, 0x00800000, 0x3f800001, 0xbf800000, 0x3eaaaaab, 0x7f7fffff,
              0xff7fffff, 0x7f800000, 0xff800000, 0x7fc12345, 0x7f812345, 0xffc23456, 0xff823456, 0x40000000)
    for n in range(128):
        banks = {base: bytearray(rng.randbytes(size)) for base, size in REGIONS}
        for base in (0x41c000, 0x46a000):
            banks[base][:] = image.read(base, 4096)

        def put(at, value, width=4):
            base = next(b for b, size in REGIONS if b <= at and at + width <= b + size)
            banks[base][at - base:at - base + width] = value.to_bytes(width, 'little')

        cache, code, ray = 0x61000200, 0x61000600, 0x61000900
        top = 0x62006000 + n % 16
        for lane in range(4):
            put(code + lane * 4, values[(n + lane) % 16])
            put(ray + lane * 4, values[(n + lane + 3) % 16])
            put(ray + 16 + lane * 4, values[(n + lane + 7) % 16])
        put(code + 12, (0x3f800000, 0x40000000, 0x3f000000, 0, 0x7fc12345, 0x7f812345, 0x7f800000, 1)[n % 8])
        opcode = n if n <= 0x6b else (0x6c, 0xff, 0xfe, 0x70, 0)[min(n - 108, 4)]
        put(code + 0x30, opcode, 1)
        put(0x61000d04, values[(n + 4) % 16])
        put(ray + 32, rng.getrandbits(32))
        put(ray + 36, 0)
        for k, value in enumerate((0x63000000, 0x61000b00, code, ray, 0x61000c00, 0x61000d00)):
            put(top + 4 * k, value)
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[1], gp[4] = cache, top
        end = 0x63000000 if n >= 112 else 0x30aaa0 if opcode <= 0x6b else 0x30ae16
        rows.append(dict(id=n, name=f'program-{n}', entry=0x30b890, gp=gp, opcode=opcode,
                         eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                         xmm=[[rng.getrandbits(32) for _ in gp] for _ in gp],
                         before_fp=[(0x7f, 0x27f, 0x37f)[n % 3] | ((n % 4) << 10), (n * 0x101) & 0x473f,
                                    0x1f80 | ((n % 4) << 13) | (0, 0x40, 0x8000, 0x8040)[(n // 4) % 4] | (n % 64)],
                         live_x87=[], banks=[dict(address=b, before=data.hex()) for b, data in banks.items()],
                         matrix=0x61000b00, source=code, max_steps=500, stop_before_entries=[end], stop=end,
                         table=image.read(0x30b000, 4096).hex() if end == 0x63000000 else ''))
    observed, proof = physical_original(image, rows, scratch, entries=(0x30b890, 0x30aa70), regions=REGIONS,
                                        trace_extended=True, preserve_x87_prefix=True, capture_boundary_x87=True)
    for row, end in zip(rows, observed['cases'], strict=True):
        if (row['id'] != end['id'] or not end['completed'] or end['stopped_at'] != row['stop']
                or not end['live_x87_unchanged']):
            raise ValueError('Wrong MOPP program endpoint')
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=end['writes'])
        for initial, measured in zip(row['banks'], end['banks'], strict=True):
            if initial['address'] != measured['address']:
                raise ValueError('Original input bank moved')
            initial['after'] = measured['after']
    proof.update(normal_returns=sum(row['stop'] == 0x63000000 for row in rows),
                 ordered_stores=sum(len(row['writes']) for row in rows))
    return rows, proof


def exercise(binary, fixture, env, report):
    report['results'] = {}
    env[STATS] = '1'
    for option in ('', *SWITCHES):
        launch = env.copy()
        command = [binary, fixture]
        if option:
            launch['HALO2_' + option] = '1'
            command.append('before' if option in BEFORE else 'first_read' if option in READ else 'reference')
        run = subprocess.run(command, env=launch, capture_output=True, text=True, timeout=120)
        if run.returncode:
            raise RuntimeError(f'MOPP program {option} exited {run.returncode}\n{run.stderr}')
        values = json.loads(run.stdout)
        lines = re.findall(r'^Native MOPP programs: (.+)$', run.stderr, re.MULTILINE)
        counters = [{k: int(v) for k, v in re.findall(r'(\w+)=(-?\d+)', line)} for line in lines]
        if option:
            entered = 0 if option in BEFORE + READ + UNBOUND else 128
            expected = dict(calls=entered, comparisons=128, declined=128 if option in BEFORE + READ else 0,
                            direct=0, faults=0, inputs=0, policy=entered, returns=0, stores=0, writes=0)
        else:
            expected = dict(calls=272, comparisons=280, declined=0, direct=132, faults=24, inputs=36,
                            policy=32, returns=16, stores=1848, writes=72)
        # The fixture stops 116 admitted calls at the first class selection.
        # The other 24 interruptions are write-guard stops on the checked path.
        events = {k: v for k, v in expected.items() if k not in ('comparisons', 'returns', 'declined')}
        events['faults'] = 0 if option else 116
        if values != expected or counters != ([events] if events['calls'] else []):
            raise ValueError(f'Unexpected MOPP program admission for {option}: {values}, {counters}')
        report['results'][option or 'direct'] = dict(comparison=values, counters=counters)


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
                      source_sha256=sources(), owners=owners())
        rows, report['physical'] = cases(Xbe(args.xbe), scratch)
        fixture, binary = scratch / 'rays.json', scratch / 'compare'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler, '-std=c++20', '-O1' if args.sanitizers else '-O2', '-DNDEBUG',
                   '-fno-fast-math', '-frounding-math', '-ffp-contract=off', '-pthread',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
                   '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'),
                   *(str(ROOT / path) for path in (TEST, *UNITS[:3])), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'))
        subprocess.run(command, check=True, timeout=360)
        report['compiler_command'] = command
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
        exercise(binary, fixture, env, report)
        if sources() != report['source_sha256'] or sha(args.xbe) != PIN:
            raise ValueError('Ray inputs changed during comparison')
    report['passed'] = not scratch.exists()
    if not report['passed']:
        raise RuntimeError('Ray fixture was retained')
    if args.report:
        args.report.parent.mkdir(exist_ok=True, parents=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report['results']['direct']))


if __name__ == '__main__':
    main()
