#!/usr/bin/env python3
"""Exercise vehicle transform PCs, fault prefixes and arithmetic via tools/run_test.py."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import native_vehicle_transforms_replacements as binding

ROOT = Path(__file__).resolve().parents[1]
UNIT = ROOT / 'src/physics/vehicles/physics_vehicle_motion_generated.cpp'
REMAP = ROOT / 'src/physics/physics_phantom_world_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_vehicle_transform_tests.cpp'
INPUTS = (UNIT, REMAP, TEST, Path(__file__), Path(binding.__file__),
          ROOT / 'tools/specialize_native_operands.py',
          ROOT / 'src/physics/vehicles/native_tu15_motion_transforms.hpp',
          ROOT / 'src/physics/vehicles/native_tu15_motion_contact_setup.hpp',
          ROOT / 'src/physics/vehicles/native_tu15_motion_integration.hpp',
          ROOT / 'src/physics/runtime/physics_solver_internal.hpp',
          ROOT / 'src/physics/runtime/native_tu15_matrix_leaves.hpp',
          ROOT / 'src/rendering/renderer/native_tu15_rotation_product.hpp',
          ROOT / 'src/rendering/renderer/native_tu15_rotation_product_systems.hpp')


def inputs():
    return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in INPUTS}


def bodies(scratch):
    target = scratch / 'motion.cpp'
    subprocess.run([sys.executable, '-B', str(ROOT / 'tools/specialize_native_operands.py'),
                    '--source', str(UNIT), '--output', str(target)], check=True,
                   cwd=ROOT, stdout=subprocess.PIPE)
    raw = UNIT.read_text()
    product = target.read_text()
    if binding.install(raw, product)[0] != product:
        raise ValueError('Transform specialization is not idempotent')
    world = REMAP.read_text()
    rows = dict(re.findall(r'^\{(0x[0-9a-f]+u),(0x[0-9a-f]+u)\},', world, re.M))
    definitions = [re.search(r'std::uint32_t sign_extend\(std::uint32_t x,unsigned n\) \{.*?\n\}', raw, re.S)[0]]
    for name, (_, prepared) in binding.PINS.items():
        original = binding.owner(raw, name)[0]
        block = binding.prefix(name, original)
        emitted = binding.owner(product, name)[0]
        if emitted.count(block) != 1:
            raise ValueError('Production transform was not bound ' + name)
        literal = emitted.replace(block, '')
        if binding.digest(literal) != prepared:
            raise ValueError('Unexpected reference body ' + name)
        pcs = list(dict.fromkeys(re.findall(r's\.instruction_literal\((0x[0-9a-f]+u)\)', literal)))
        delta = 0x4900 if name in ('2095a0', '2090a0') else 0x1390
        for pc in pcs:
            if int(rows[pc][:-1], 16) != int(pc[:-1], 16) + delta:
                raise ValueError('Unexpected live PC ' + pc)
        if name in ('2095a0', '2090a0'):
            route = block[block.index('[](MotionState&'):block.index('))return;')]
            variable = 'contact_route' if name == '2095a0' else 'integration_route'
            definitions.append('constexpr auto ' + variable + '=' + route + ';')
        if name == '144620':
            # The integration comparison controls its two child calls. Test
            # the complete standalone rotation independently under this name.
            literal = literal.replace('static void run_144620(', 'static void original_144620(')
        definitions.append('constexpr Word motion_' + name + '[]{' + ','.join(pcs) + '};')
        # Preserve the original two-operand SSE destination under compiler
        # reassociation (including two distinct NaN payloads).
        for operation in ('add_ss', 'mul_ss', 'sub_ss', 'add_ps', 'mul_ps'):
            literal = literal.replace('_mm_' + operation + '(', 'original_' + operation + '(')
        definitions.append(literal)
    (scratch / 'motion_transform_bodies.inc').write_text('\n'.join(definitions))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=2048)
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--report', type=Path)
    options = parser.parse_args()
    if options.cases < 192:
        parser.error('At least 192 cases are required to sweep provider faults')
    pins = inputs()
    with tempfile.TemporaryDirectory(prefix='vehicle-transforms-', dir=os.environ.get('HALO2_TEST_SCRATCH')) as d:
        scratch = Path(d)
        bodies(scratch)
        flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off']
        if options.sanitize:
            flags.extend(['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'])
        binary = scratch / 'compare'
        subprocess.run(['c++', *flags, '-Iinclude', '-Isrc', '-I' + str(scratch), str(TEST),
                        '-o', str(binary)], check=True, cwd=ROOT)
        data = {}
        for mode in ('native', 'reference'):
            env = os.environ.copy()
            if mode == 'reference':
                env['HALO2_REFERENCE_VEHICLE_TRANSFORMS'] = '1'
            result = subprocess.run([str(binary), str(options.cases), mode], cwd=scratch, env=env,
                                    check=True, stdout=subprocess.PIPE, text=True)
            data[mode] = json.loads(result.stdout)
        if inputs() != pins:
            raise ValueError('Transform inputs changed during validation')
        report = dict(passed=True, flags=flags, runs=data, inputs=pins)
        if options.report:
            options.report.write_text(json.dumps(report, indent=2) + '\n')
        print(json.dumps(data))


if __name__ == '__main__':
    main()
