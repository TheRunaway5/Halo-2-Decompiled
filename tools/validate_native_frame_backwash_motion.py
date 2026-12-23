#!/usr/bin/env python3
"""Verify direct and Phantom TU1.5 MotionState callbacks under tools/run_test.py."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import native_frame_backwash_motion as binding
import native_tu15_sse_test_oracle as oracle
import native_vehicle_transforms_replacements as transforms
from validate_native_frame_callbacks_tu15 import ROOT, accounting, command

SOURCE = ROOT / 'src/physics/vehicles/physics_vehicle_motion_generated.cpp'
PHANTOM = ROOT / 'src/physics/physics_phantom_world_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_backwash_motion_tests.cpp'
INPUTS = (SOURCE, PHANTOM, TEST, Path(binding.__file__), Path(transforms.__file__), Path(__file__),
          ROOT / 'src' / binding.HEADER, Path(oracle.__file__),
          ROOT / 'tools/validate_native_tu15_prt_helpers.py',
          ROOT / 'tools/observe_native_campaign_ai_vector_math_tu15.cpp',
          ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
          ROOT / 'tests/native_tu15_movement_differential.hpp',
          ROOT / 'src/physics/runtime/native_tu15_frame_world_queries_boundary.hpp',
          ROOT / 'src/physics/vehicles/native_tu15_motion_transforms.hpp',
          ROOT / 'src/physics/runtime/native_tu15_normalize_vector_bridge.hpp',
          ROOT / 'src/rendering/renderer/native_tu15_rotation_product_systems.hpp',
          ROOT / 'src/rendering/renderer/native_tu15_rotation_product.hpp')
DELTAS = {'144620': 0x1390, '11eeb0': 0x12a0}


def hashes():
    return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in INPUTS}


def ordered_rotation(original, image, arithmetic):
    # The direct unit's observation keys are canonical, while the raw
    # rotation in the supplied executable begins at 1459B0.
    class Physical:
        @staticmethod
        def read(pc, size):
            return image.read(pc + DELTAS['144620'], size)

    text = oracle.original_arithmetic(original, Physical, arithmetic, 18)

    def memory_product(match):
        pc, lane, offset, gp = match.groups()
        # All products use EBX or EDX with no displacement or a disp8.
        address = int(offset, 16)
        modrm = int(lane) << 3 | int(gp) | (64 if address else 0)
        code = bytes.fromhex('f30f59') + bytes([modrm]) + (bytes([address]) if address else b'')
        if int(gp) not in (2, 3) or Physical.read(int(pc, 16), len(code)) != code:
            raise ValueError('Unexpected rotation product at ' + pc)
        arithmetic[pc] = code.hex()
        return (match[0].split(' s.xmm', 1)[0] +
                f' {{const auto v=r(s.memory,0x{offset}u+s.gp[{gp}],4); '
                f'asm volatile("mulss %1,%0":"+x"(s.xmm[{lane}]):"m"(v));}}')

    text, count = re.subn(r'instruction\(0x([0-9a-f]+)u\);\} s.xmm\[(\d)\]=_mm_mul_ss\(s.xmm\[\2\],'
                          r'_mm_set_ss\(f\(r\(s.memory,\(0x([0-9a-f]+)u\+s.gp\[(\d)\]\),4\)\)\)\);', memory_product, text)
    if count != 27:
        raise ValueError('Incomplete rotation operand validation')
    return text


def fixtures(scratch, image):
    output = scratch / SOURCE.name
    command(sys.executable, '-B', 'tools/specialize_native_operands.py', '--source', SOURCE, '--output', output)
    raw, installed = SOURCE.read_text(), output.read_text()
    receipt = json.loads(output.with_suffix('.operands.json').read_text())
    if (receipt['canonical_sha256'] != binding.SOURCE or receipt['specialized_sha256'] != binding.digest(installed)
            or any(receipt['native_spatial_owners'].count(k) != 1 for k in DELTAS)):
        raise ValueError('Invalid motion preparation receipt')
    if binding.install(raw, installed)[0] != installed or transforms.install(raw, installed)[0] != installed:
        raise ValueError('Motion specialization drift')
    for name in binding.PREPARED:
        original, alias = binding.body(raw, name), binding.body(installed, name)
        for source, prepared in ((raw.replace(original, original + '\n ', 1), installed),
                                 (raw, installed.replace(alias, alias.replace('{\n', '{\n ', 1), 1))):
            try:
                binding.install(source, prepared)
            except ValueError:
                continue
            raise ValueError('Accepted mutated MotionState ' + name)
    remap = dict(re.findall(r'^\{(0x[0-9a-f]+u),(0x[0-9a-f]+u)\},', PHANTOM.read_text(), re.M))
    selected, = re.findall(r'^std::uint32_t selected\([^\n]+', raw, re.M)
    texts = [selected, 'namespace linked {', binding.body(installed, '30bd0'), '}']
    arithmetic = {}
    for name, delta in DELTAS.items():
        original = binding.body(raw, name)
        sites = binding.sites(original)
        for site in sites:
            if int(remap[site][:-1], 16) != int(site[:-1], 16) + delta:
                raise ValueError('Invalid motion instruction mapping at ' + site)
        texts.append('constexpr PhysicsInstructionRemapTu15::Binding sites_' + name + '[]{' +
                     ''.join(f'{{{k},{remap[k]}}},' for k in sites) + '};')
        if name == '144620':
            original = ordered_rotation(original, image, arithmetic)
        signature = f'static void run_{name}(MotionState &s) {{'
        texts.append(original.replace(signature, f'void authority_{name}(MotionState &s) {{', 1))
        prepared = binding.body(installed, name)
        candidate = prepared.replace(signature, f'bool candidate_{name}(MotionState &s) {{', 1)
        if name == '144620':
            at = candidate.index('s.instruction_literal(0x144620u);')
            candidate = candidate[:at].replace('))return;', '))return true;') + 'return false;\n}'
        else:
            candidate = candidate.replace('Result::reference: break;', 'Result::reference: return false;')
            candidate = candidate.replace('return;', 'return true;')
        texts.append(candidate)
    (scratch / 'motion.inc').write_text('\n'.join(texts))
    return output, arithmetic


def physical(xbe, binary, env, scratch):
    from oracle_smg_firing_1_1 import Xbe
    from validate_native_tu15_prt_helpers import physical_original
    output = subprocess.check_output([binary, 'physical'], cwd=scratch, env=env, text=True)
    rows = [json.loads(line) for line in output.splitlines()]
    candidates = [row.pop('result') for row in rows]
    entries = (0x1459b0, 0x120150, 0x30bd0)
    proof, report = physical_original(Xbe(xbe), rows, scratch, entries=entries,
                                      regions=((0x46a000, 4096), (0x556000, 4096), (0x62000000, 4096)))
    sites = set()
    for row, actual, expected in zip(rows, candidates, proof['cases'], strict=True):
        if (row['id'] != expected['id'] or expected['stopped_at'] != row['stop_pc'] or
                not expected['completed'] or not expected['live_x87_unchanged']):
            raise ValueError('Missed motion frame return')
        for key, value in actual.items():
            if expected[key] != value:
                pair = (value, expected[key])
                if key in ('banks', 'writes'):
                    pair = next(((a, b) for a, b in zip(*pair) if a != b), tuple(map(len, pair)))
                raise ValueError(f"Physical mismatch at {row['name']} in {key}: {str(pair)[:600]}")
        sites.update(expected['executed_sites'])
    if len(rows) != 96 or not set(entries).issubset(sites):
        raise ValueError('Missing motion hardware coverage')
    report.update(writes=sum(len(row['writes']) for row in candidates), sites=len(sites),
                  checked_sha256=hashlib.sha256(output.encode()).hexdigest())
    print('Physical i386', len(rows), 'complete calls,', report['original_instructions'], 'instructions,',
          report['writes'], 'ordered writes')
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--cases', type=int, default=512)
    parser.add_argument('--compiler', default=os.environ.get('CXX', 'c++'))
    parser.add_argument('--physical', action='store_true')
    parser.add_argument('--syntax', action='store_true')
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    if not os.getenv('HALO2_TEST_SCRATCH') or args.cases < 48:
        parser.error('Use tools/run_test.py and at least 48 cases')
    before = hashes()
    image = oracle.authenticated_image(args.xbe)
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as directory:
        scratch = Path(directory)
        alias, arithmetic = fixtures(scratch, image)
        flags = ['-std=c++20', '-O2', '-ffp-contract=off', '-frounding-math', '-fno-fast-math']
        if args.sanitize:
            flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        binary = scratch / 'motion'
        build = [args.compiler, *flags, '-Iinclude', '-Isrc', '-I' + directory, str(TEST.relative_to(ROOT)), '-o', binary]
        command(*build)
        env = {k: v for k, v in os.environ.items() if not k.startswith(('HALO2_REFERENCE_', 'HALO2_CENSUS_'))}
        output = subprocess.check_output([binary, str(args.cases)], text=True, cwd=scratch, env=env)
        rows = [json.loads(line) for line in output.splitlines()]
        if [row['entry'] for row in rows] != list(DELTAS):
            raise ValueError('Missing motion owners')
        for row in rows:
            if (not row['faults'] or not row['fast_pages'] or not row['views'] or
                    not row['trace_fallbacks'] or row['refused_maps'] < 40 or
                    (row['entry'] == '11eeb0' and row['resumed'] < 6)):
                raise ValueError('Missing motion coverage')
        proof = physical(args.xbe, binary, env, scratch) if args.physical else None
        literals = accounting(SOURCE, alias, scratch, args.compiler, DELTAS) if args.syntax else None
    if before != hashes():
        raise ValueError('Motion inputs changed during validation')
    print(sum(row['compared'] for row in rows), 'motion comparisons,', sum(row['faults'] for row in rows),
          'injected faults,', sum(row['resumed'] for row in rows), 'resumptions')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(
            passed=True, cases=args.cases, source_sha256=before, xbe_sha256=oracle.IMAGE_SHA256, i386=proof,
            arithmetic=arithmetic, accounting=literals, results=rows, compiler=command(args.compiler, '--version').splitlines()[0],
            command=[str(s).replace(directory, '@SCRATCH@') for s in build]), indent=2) + '\n')


if __name__ == '__main__':
    main()
