#!/usr/bin/env python3
"""Compare the read-only WORLD location resolver with unchanged TU1.5 instructions."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import subprocess
import tempfile

from validate_native_object_scalar_transfer_tu15 import ROOT, UNITS, Xbe, sha
from validate_native_tu15_prt_helpers import PIN, physical_original

TEST = 'tests/native_tu15_world_effect_locations_tests.cpp'
REGIONS = ((0x474000, 4096), (0x4c6000, 4096), (0x4ec000, 4096),
           (0x61000000, 8192), (0x6fff5000, 4096), (0x6fffe000, 8192))
SOURCES = (TEST, *UNITS[:3], 'tests/native_tu15_motion_transfer_common.hpp',
           'src/runtime/source_runtime_write_protection.inc', 'include/halo2/source_runtime_write_protection.hpp',
           'src/rendering/effects/source_effect_world_locations.cpp', 'tools/validate_native_world_effect_locations_tu15.py', 'src/rendering/effects/native_tu15_world_effect_locations.hpp', 'src/rendering/effects/native_tu15_effect_particle_frame_resolve_event_location_basis_systems.hpp',
           'include/halo2/source_effect_location_admission.hpp', 'include/halo2/native_tu15_indexed_datum_gate_kernel.hpp',
           'src/physics/runtime/native_tu15_matrix_leaves.hpp', 'src/physics/runtime/physics_step_internal.hpp')


def cases(image, scratch):
    rows = []
    rng = random.Random(0x17ba50)
    for n in range(128):
        banks = {base: bytearray(rng.randbytes(size)) for base, size in REGIONS}

        def view(address, size):
            for base, data in banks.items():
                if base <= address <= base + len(data) - size:
                    return memoryview(data)[address-base:address-base+size]
            raise ValueError(f'Unknown location address {address:x}')

        def put(address, value, size=4):
            view(address, size)[:] = value.to_bytes(size, 'little')

        effect, location, table, records, graph = 0x61000000, 0x61000200, 0x61000400, 0x61000500, 0x61000900
        top, result = 0x6ffff000, 0x6fff5000
        handle = 0xffffffff if n % 8 == 1 else 0xfa110003
        node = 0xffff if n % 8 == 0 else n % 7
        copied = handle == 0xffffffff or node == 0xffff
        offset = -384 if n % 2 else 384
        put(location + 2, node, 2)
        put(effect + 0x48, handle)
        put(0x4ecbd0, table)
        put(table + 0x44, records)
        put(records + 3 * 12 + 8, graph)
        put(graph + 0x116, offset & 0xffff, 2)
        # Each exit through 3EB10 that keeps the unmodified WORLD position.
        kind = n // 8 % 7
        put(effect + 0x20, 0xffff if kind == 0 else 0xfff1, 2)
        put(0x4c6709, int(kind != 1), 1)
        put(0x4c670c, 0xffffffff if kind == 2 else 3)
        put(0x474c24, 0xffff if kind == 3 else 51, 2)
        put(0x4ecc18, 0x61001000)
        put(0x610010ac, 0 if kind == 4 else 0xffffffff if kind == 5 else 1)
        put(0x610010b0, 0x61001200)
        put(0x61001206, 0xfff2, 2)
        if not copied and n % 3 == 0:
            values = (0x80000000, 0, 1, 0x7fc000ab, 0xff8000cd, 0x7f800000, 0xff800000)
            for i in range(13):
                put(graph + offset + node * 52 + i * 4, values[(i+n) % len(values)])
                put(location + 8 + i * 4, values[(i+2*n) % len(values)])
        put(top, 0x63000000)
        put(top + 4, 0)
        put(top + 8, 0)
        gp = [0] * 8
        gp[3], gp[4], gp[6], gp[7] = location, top, effect, result
        rows.append(dict(id=n, name=f'world-location-{n}', entry=0x17ba50, gp=gp, effect=effect, location=location,
                         graph=graph, node=node, handle=handle, copy=copied, xmm=[[0] * 4 for _ in range(8)],
                         eflags=0x202, before_fp=[0x27f, 0, 0x1f80], live_x87=[], matrix=0, source=0,
                         max_steps=300, banks=[dict(address=a, before=b.hex()) for a, b in banks.items()]))
    result, proof = physical_original(image, rows, scratch,
        entries=(0x17ba50, 0x17ddc0, 0x17dd50, 0x145560, 0x3eb10), regions=REGIONS,
        trace_calls=[dict(entry=0x145560, arguments=1, gp=True, xmm=True)], trace_extended=True,
        preserve_x87_prefix=True, capture_boundary_x87=True)
    for row, end in zip(rows, result['cases'], strict=True):
        if (row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged']
                or len(end['calls']) != int(not row['copy'])):
            raise ValueError('Incomplete WORLD location comparison')
        address = row['location'] + 8 if row['copy'] else 0x6fff5000
        if end['boundary_gp'][0] != address or end['boundary_gp'][4] != 0x6ffff008:
            raise ValueError('Unexpected WORLD location return')
        for region, after in zip(row['banks'], end['banks'], strict=True):
            base = region['address']
            if base != after['address'] or (base < 0x6fff0000 and region['before'] != after['after']):
                raise ValueError('Unexpected change outside the caller frame')
            if base <= address < base + len(region['before']) // 2:
                i = (address-base) * 2
                row['expected'] = after['after'][i:i+104]
    proof.update(scope='17BA50 mode zero through RET 4, original WORLD/unbound input, no origin adjustment',
                 ordered_stores=sum(len(row['writes']) for row in result['cases']))
    return rows, proof


def sources():
    return {name: sha(ROOT / name) for name in SOURCES}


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
                      source_sha256=sources())
        rows, report['physical'] = cases(Xbe(args.xbe), scratch)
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
        run = subprocess.run([binary, fixture], env=env, text=True, capture_output=True, timeout=120)
        if run.returncode:
            raise RuntimeError(run.stderr)
        report['results'] = json.loads(run.stdout)
        if report['results'] != dict(physical=128, copies=32, products=96, withheld=108):
            raise ValueError(f"Unexpected coverage {report['results']}")
        if sources() != report['source_sha256'] or sha(args.xbe) != PIN:
            raise ValueError('Inputs changed during comparison')
    report['passed'] = not scratch.exists()
    if not report['passed']:
        raise RuntimeError('WORLD location fixture was retained')
    if args.report:
        args.report.parent.mkdir(exist_ok=True, parents=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report['results']))


if __name__ == '__main__':
    main()
