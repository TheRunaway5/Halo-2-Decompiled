#!/usr/bin/env python3
"""Compare the native World update to its authenticated bodies in tools/run_test.py."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import native_world_collision_update_replacements as binding

ROOT = Path(__file__).resolve().parents[1]
UNIT = ROOT / 'src/physics/runtime/physics_world_runtime_generated.cpp'
REMAP = ROOT / 'src/physics/physics_phantom_world_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_world_collision_update_tests.cpp'
INPUTS = (UNIT, REMAP, TEST, Path(__file__), Path(binding.__file__),
          ROOT / 'tools/native_world_leaves_replacements.py',
          ROOT / 'tools/specialize_native_operands.py',
          ROOT / 'src/physics/runtime/native_tu15_world_collision_update.hpp',
          ROOT / 'src/physics/runtime/native_tu15_world_bound_sweep.hpp',
          ROOT / 'src/physics/runtime/native_tu15_world_leaves.hpp',
          ROOT / 'src/physics/runtime/physics_world_runtime_internal.hpp',
          ROOT / 'src/physics/runtime/physics_contact_runtime_internal.hpp',
          ROOT / 'src/physics/runtime/physics_instruction_remap_tu15.hpp',
          ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
          ROOT / 'tests/native_tu15_world_leaves_remap.hpp')


def inputs():
    return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in INPUTS}


def bodies(scratch):
    target = scratch / 'world.cpp'
    subprocess.run([sys.executable, '-B', str(ROOT / 'tools/specialize_native_operands.py'),
                    '--source', str(UNIT), '--output', str(target)], check=True,
                   cwd=ROOT, stdout=subprocess.PIPE)
    raw = UNIT.read_text()
    product = target.read_text()
    if binding.install(raw, product) != (product, []):
        raise ValueError('World collision specialization is not idempotent')
    world = binding.world_helper()
    source = REMAP.read_text().split(' world_sites={{', 1)[1].split('}};', 1)[0]
    rows = dict(re.findall(r'^\{(0x[0-9a-f]+u),(0x[0-9a-f]+u)\},', source, re.M))
    remap = {}
    definitions = []
    for name, (entry, _, prepared) in binding.PINS.items():
        original = world.body(raw, name)[0]
        block = binding.prefix(name, original)
        emitted = world.body(product, name)[0]
        if emitted.count(block) != 1:
            raise ValueError('Production collision update missing ' + name)
        literal = emitted.replace(block, '')
        if binding.digest(literal.replace('halo2::native_tu15_leaves::ordered_', '_mm_')) != prepared:
            raise ValueError('Unexpected reference body ' + name)
        altered = raw.replace(original, original.replace('{', '{ /* changed */', 1), 1)
        if entry in binding.install(altered, raw)[1]:
            raise ValueError('Accepted changed input ' + name)
        pcs = binding.pcs(original)
        for pc in pcs:
            if int(rows[pc][:-1], 16) != int(pc[:-1], 16) + 0x3ab0:
                raise ValueError('Unexpected remap ' + pc)
            remap[pc] = rows[pc]
        definitions.append('constexpr Word sites_' + name + '[]{' + ','.join(pcs) + '};')
        if name == '2e68d0':
            definitions.append(binding.sweep_replay(literal))
        definitions.append(literal)
    (scratch / 'collision_update_bodies.inc').write_text('\n'.join(definitions))
    (scratch / 'remap_sites.inc').write_text('\n'.join(
        '{' + k + ',' + remap[k] + '},' for k in sorted(remap)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=2048)
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--report', type=Path)
    options = parser.parse_args()
    if options.cases < 192:
        parser.error('At least 192 cases are required to sweep provider faults')
    pins = inputs()
    with tempfile.TemporaryDirectory(prefix='world-update-', dir=os.environ.get('HALO2_TEST_SCRATCH')) as d:
        scratch = Path(d)
        bodies(scratch)
        flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off']
        if options.sanitize:
            flags.extend(['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'])
        binary = scratch / 'compare'
        subprocess.run(['c++', *flags, '-Iinclude', '-Isrc', '-I' + str(scratch), str(TEST),
                        '-o', str(binary)], check=True, cwd=ROOT)
        data = {}
        for mode in ('native', 'verify', 'census', 'remap', 'remap-verify', 'remap-census'):
            env = os.environ.copy()
            for key in ('HALO2_REFERENCE_WORLD_COLLISION_UPDATE', 'HALO2_REFERENCE_PHYSICS_WORLD_LEAVES',
                        'HALO2_CENSUS_NATIVE_BRIDGES', 'HALO2_VERIFY_PHYSICS_WORLD_LEAVES'):
                env.pop(key, None)
            result = subprocess.run([str(binary), str(options.cases), mode], cwd=scratch, env=env,
                                    check=True, stdout=subprocess.PIPE, text=True)
            data[mode] = json.loads(result.stdout)
        if inputs() != pins:
            raise ValueError('World update inputs changed during validation')
        report = dict(passed=True, flags=flags, runs=data, inputs=pins)
        if options.report:
            options.report.write_text(json.dumps(report, indent=2) + '\n')
        print(json.dumps(data))


if __name__ == '__main__':
    main()
