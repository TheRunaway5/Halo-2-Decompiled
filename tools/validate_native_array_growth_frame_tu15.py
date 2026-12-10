#!/usr/bin/env python3
"""Compare native World growth and copy ABI with the unchanged TU1.5 image."""

import argparse
from collections import Counter
from hashlib import sha256
import json
import os
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory

from generate_physics_live_support_tu15 import complete_body
import native_havok_primary_pool_inputs_tu15 as pool_inputs
from oracle_smg_firing_1_1 import Xbe, _Code
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN
from specialize_native_operands import leaf_body, specialize
from validate_native_vehicle_motion_prologue_tu15 import format_abi, original_execution
from validate_native_vehicle_wheel_offset_20e414 import ROOT, run


COPY = 0x2e2e30
GROWTH = 0x2e3250
ALLOCATE = 0x149da0
FIXTURE = ROOT / 'tests/native_tu15_array_growth_frame_tests.cpp'
GROWTH_IMPL = ROOT / 'src/physics/native_tu15_array_growth.cpp'
FRAME = ROOT / 'src/physics/runtime/native_tu15_array_growth_frame.hpp'
WORLD_SOURCE = ROOT / 'src/physics/runtime/physics_world_runtime_generated.cpp'
BINDER = ROOT / 'tools/specialize_native_operands.py'
ALLOCATOR_IMPL = ROOT / 'src/physics/native_tu15_array_allocator.cpp'


def compare(native, reference):
    covered = set()
    repeats = {0x2e2e43, 0x2e2e4a}
    for expected, actual in zip(native, reference['cases'], strict=True):
        case = actual['id']
        abi = dict(actual['exit'], fs_base=expected['exit']['fs_base'])
        abi['eflags'] &= 0xcd5
        wanted = format_abi(expected['exit'])
        if actual['exit_entry'] == ALLOCATE:
            # The only condition codes defined by the final IMUL are OF/CF.
            abi['eflags'] &= 0xc01
            wanted['eflags'] &= 0xc01
        if abi != wanted:
            mismatch = {key: (value, wanted[key]) for key, value in abi.items() if value != wanted[key]}
            raise ValueError(f'Array case {case} exit ABI differs (original, native): {mismatch}')
        if actual['writes'] != expected['native_writes'] or actual['final_banks'] != expected['final_banks']:
            raise ValueError(f'Array case {case} ordered stores or retained banks differ')
        actual_pcs = actual['instructions']
        native_pcs = expected['native_instructions']
        if actual_pcs != native_pcs:
            def group(pcs):
                # A hardware single-step can omit the trailing REP callback
                # when the completed repeat advances directly to the next PC.
                return [pc for i, pc in enumerate(pcs) if pc not in repeats or not i or pcs[i - 1] != pc]
            if group(actual_pcs) != group(native_pcs):
                raise ValueError(f'Array case {case} instruction sites differ (original, native): {actual_pcs}, {native_pcs}')
        covered.update(actual_pcs)
    return covered


def compare_initialized_pool(args, scratch, binary, image, code):
    heap = pool_inputs.HEAP
    allocator = pool_inputs.ALLOCATOR
    header = 0x60011000
    data = header + 0x100
    release = 0x149e00
    pool_allocate = pool_inputs.POOL_ALLOCATE
    pool_release = 0x233420
    fixture, retained, read_word = pool_inputs.fixture, pool_inputs.retained, pool_inputs.read_word
    initialized, boot = pool_inputs.initialize(scratch / 'pool-bootstrap', args.xbe, image, code)
    pool = int(boot['initial_pool_address'], 16)

    sizes = ((0, 4, False), (4, 4, False), (3, 3, False), (7, 128, False),
             (1, 4, True), (3, 3, True), (4, 128, True))
    owners = (ALLOCATE, pool_allocate)
    preparation_rows = [fixture(i, ALLOCATE, initialized, (count*stride, 0x12), allocator)
                        for i, (count, stride, owned) in enumerate(sizes) if owned]
    prepared = {row['id']: row for row in pool_inputs.hardware(scratch / 'pool-original-buffer', args.xbe, code,
                                                               preparation_rows, owners, (ALLOCATE,))}
    growth_rows = []
    for i, (count, stride, owned) in enumerate(sizes):
        state = initialized.copy()
        source = data
        pattern = bytes(offset & 0xff for offset in range(count*stride))
        records = bytearray(4096)
        if owned:
            state = retained(prepared[i])
            source = prepared[i]['exit']['gp'][0]
            if not pool + 0x330 <= source or source + len(pattern) > heap + len(state[heap]):
                raise ValueError('Original owned buffer did not come from the initialized primary pool')
            state[heap][source-heap:source-heap+len(pattern)] = pattern
        else:
            records[data-header:data-header+len(pattern)] = pattern
        struct.pack_into('<III', records, 0, source, count, count if owned else count | 0x80000000)
        state[header] = records
        growth_rows.append(fixture(i, GROWTH, state, (header, stride)))

    all_owners = (GROWTH, COPY, *owners, release, pool_release)
    actual = pool_inputs.hardware(scratch / 'pool-original-growth', args.xbe, code, growth_rows, all_owners, (GROWTH,))
    result = subprocess.run([binary, 'pool'], input=json.dumps(growth_rows), text=True, capture_output=True, cwd=scratch)
    if result.returncode:
        raise ValueError(f'Initialized-pool native testing failed: {result.stderr[-3500:]}')
    native = json.loads(result.stdout)
    for (count, stride, owned), original_row, native_row in zip(sizes, actual, native, strict=True):
        case = original_row['id']
        original_banks = retained(original_row)
        native_banks = retained(native_row)
        expected_capacity = count*2 if count else 1
        destination = read_word(header, original_banks)
        contents = original_banks[heap][destination-heap:destination-heap+count*stride]
        original_pages = {address+offset: raw[offset:offset+4096] for address, raw in original_banks.items()
                          for offset in range(0, len(raw), 4096)}
        expected_owners = [ALLOCATE, pool_allocate] + ([release, pool_release] if owned else [])
        if (read_word(header + 8, original_banks) != expected_capacity or
                contents != bytes(offset & 0xff for offset in range(count*stride)) or
                native_row['owners'] != expected_owners):
            raise ValueError(f'Initialized-pool growth case {case} did not execute the expected owners and publication')
        original_abi = original_row['exit'].copy()
        original_abi['eflags'] &= 0xcd5
        original_abi['fs_base'] = 0
        native_abi = format_abi(native_row['exit'])
        if original_abi != native_abi:
            different = {key: (value, native_abi[key]) for key, value in original_abi.items() if value != native_abi[key]}
            raise ValueError(f'Initialized-pool growth case {case} differs at return ABI: {different}')
        if original_pages != native_banks:
            different = [hex(p) for p in sorted(original_pages.keys()|native_banks.keys()) if original_pages.get(p) != native_banks.get(p)]
            raise ValueError(f'Initialized-pool growth case {case} differs in final pages {different}')
        if original_row['writes'] != native_row['writes']:
            for i, (a, b) in enumerate(zip(original_row['writes'], native_row['writes'])):
                if a != b:
                    raise ValueError(f'Initialized-pool growth case {case} differs at store {i} (original, native): {a}, {b}')
            raise ValueError(f'Initialized-pool growth case {case} has a different number of stores')
    return dict(composed_native_returns=len(sizes), owned_buffer_releases=len(prepared),
                ordered_stores=sum(len(row['writes']) for row in actual), **boot,
                router_and_pool_bodies=list(map(hex, (ALLOCATE, pool_allocate, release, pool_release))))


def qualify(args, scratch):
    if sha256(args.xbe.read_bytes()).hexdigest() != NEW_PIN:
        raise ValueError('TU1.5 executable hash differs')
    inputs = {str(path.relative_to(ROOT)): sha256(path.read_bytes()).hexdigest()
              for path in (FIXTURE, GROWTH_IMPL, ALLOCATOR_IMPL, FRAME, WORLD_SOURCE, BINDER,
                           Path(pool_inputs.__file__), Path(__file__).resolve())}
    image = Xbe(args.xbe)
    code = _Code(image, '.text')
    if int.from_bytes(image.read(0x45f4dc, 4), 'little') != ALLOCATE:
        raise ValueError('Original array allocator table differs')
    documented_sites = set(complete_body(code, COPY).code)
    growth_prefix = {pc for pc in complete_body(code, GROWTH).code if pc <= 0x2e327b}
    sites = documented_sites | growth_prefix
    binary = scratch / 'array-growth-tests'
    flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
             *(f'-I{path}' for path in (ROOT / 'include', ROOT / 'src', ROOT / 'tests'))]
    world, binding = specialize(WORLD_SOURCE.read_text())
    if sorted(binding['native_array_growth_world_entries']) != ['2e2e30', '2e3250']:
        raise ValueError('World array growth or copy native binding missing or repeated')
    for entry, operation in (('2df360', 'copy'), ('2df780', 'grow')):
        body = leaf_body(world, entry)[0]
        if body.count(f'native_tu15_array_growth_frame::{operation}(s,') != 1:
            raise ValueError(f'World {operation} entry does not reach the native frame')
    if args.production_syntax:
        path = scratch / 'world.cpp'
        path.write_text(world)
        run([args.compiler, *flags, '-fsyntax-only', path], scratch)
    run([args.compiler, *flags, FIXTURE, GROWTH_IMPL, ALLOCATOR_IMPL, '-o', binary], scratch)
    selected = json.loads(run([binary, 'selected'], scratch))
    if json.loads(run([binary, 'canonical'], scratch)) != selected:
        raise ValueError('Canonical and selected array observation routes differ')
    for expected, cursor in zip(selected, json.loads(run([binary, 'cursor'], scratch)), strict=True):
        if cursor.pop('native_instructions') or cursor != {key: value for key, value in expected.items()
                                                           if key != 'native_instructions'}:
            raise ValueError('Array cursor and tracing routes differ')
    original = original_execution(selected, (COPY, GROWTH), sites, scratch, args.xbe)
    covered = compare(selected, original)
    if sites != covered:
        raise ValueError(f'Original/native array cases missed source sites {[hex(pc) for pc in sorted(sites - covered)]}')
    pool = compare_initialized_pool(args, scratch, binary, image, code)
    for filename, digest in inputs.items():
        if sha256((ROOT / filename).read_bytes()).hexdigest() != digest:
            raise ValueError(f'Array proof input changed: {filename}')
    return dict(passed=True, compiler=args.compiler, cases=len(selected), whole_copy_sites=len(documented_sites),
                growth_prefix_sites=len(growth_prefix), original_cpu=original['oracle_backend'],
                original_sha256=original['original_sha256'], original_instruction_patches=original['original_instruction_patches'],
                source_sha256=inputs, routes=['selected', 'canonical', 'cursor'],
                installed_world_entries=binding['native_array_growth_world_entries'],
                production_syntax_checked=args.production_syntax,
                initialized_pool=pool,
                boundaries=dict(Counter(f'{row["exit_entry"]:x}' for row in original['cases'])),
                ordered_stores=sum(len(row['writes']) for row in original['cases']),
                owned_scratch=str(scratch), retained_large_artifacts=[])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--xbe', type=Path, default=NEW_DEFAULT)
    parser.add_argument('--production-syntax', action='store_true')
    parser.add_argument('--report', required=True, type=Path)
    args = parser.parse_args()
    with TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH'], prefix='growth-frame-') as directory:
        result = qualify(args, Path(directory))
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(result, indent=2) + '\n')
    print(f'PASS: {result["cases"]} original TU1.5 array growth-prefix and copy comparisons')


if __name__ == '__main__':
    main()
