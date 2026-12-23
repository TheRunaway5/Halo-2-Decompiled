#!/usr/bin/env python3
"""Compare the 168F4E camera product with World dispatch and the TU1.5 caller and leaf."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import statistics
import subprocess
import tempfile

import extract_native_frame_gather_test as gather
from native_tu15_sse_test_oracle import authenticated_image, original_arithmetic, IMAGE_SHA256

ROOT = Path(__file__).resolve().parents[1]
TEST = 'tests/native_tu15_frame_camera_product_tests.cpp'
LIVE = 'src/physics/physics_live_support_tu15_generated.cpp'
RUNTIME = ('src/gameplay/weapons/native_weapon_effect_dispatch_tu15.cpp',
           'src/runtime/source_runtime_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
           'src/assets/cache_file_snapshot.cpp')
SOURCES = (TEST, LIVE, *RUNTIME, str(gather.SANDBOX.relative_to(ROOT)),
           'src/gameplay/objects/native_tu15_first_person_model_preparation.hpp',
           'src/gameplay/objects/native_tu15_frame_gather.hpp',
           'src/physics/runtime/native_tu15_frame_gather_kernel.hpp',
           'src/physics/runtime/native_tu15_frame_marker_product.hpp',
           'src/physics/runtime/native_tu15_matrix_leaves.hpp',
           'src/physics/runtime/native_tu15_object_tick.hpp',
           'src/physics/runtime/native_tu15_required_owner_policy.hpp',
           'src/physics/runtime/physics_world_runtime_internal.hpp',
           'src/physics/runtime/physics_contact_runtime_internal.hpp',
           'src/physics/physics_live_world_tu15.cpp',
           'src/gameplay/weapons/native_weapon_marker_math_tu15_internal.hpp',
           'src/gameplay/weapons/native_tu15_effect_transform_product.hpp',
           'src/runtime/source_runtime_write_protection.inc',
           'include/halo2/source_runtime_write_protection.hpp',
           'tools/native_tu15_sse_test_oracle.py', 'tools/extract_native_frame_gather_test.py',
           'tools/validate_native_frame_camera_product_tu15.py')
REFERENCE = 'HALO2_REFERENCE_FRAME_CAMERA_PRODUCT'
CONTROLS = (REFERENCE, 'HALO2_REFERENCE_FRAME_GATHER', 'HALO2_REFERENCE_EFFECT_TRANSFORM_PRODUCT',
            'HALO2_REFERENCE_TRANSFORM_PRODUCT', 'HALO2_VERIFY_TRANSFORM_PRODUCT',
            'HALO2_REFERENCE_MATRIX_LEAVES', 'HALO2_VERIFY_MATRIX_LEAVES', 'HALO2_REFERENCE_MATRIX_INPUTS',
            'HALO2_REFERENCE_FIRST_PERSON_MODEL_PREPARATION', 'HALO2_VERIFY_FIRST_PERSON_MODEL_PREPARATION',
            'HALO2_REFERENCE_NATIVE_FRAME_TICK', 'HALO2_REFERENCE_SOURCE_CALL_WORD_STORES',
            'HALO2_REFERENCE_INSTRUCTION_CALLBACKS', 'HALO2_REFERENCE_LITERAL_INSTRUCTIONS',
            'HALO2_INSTRUCTION_CENSUS')


def extract(xbe, scratch):
    image = authenticated_image(xbe)
    sandbox = gather.SANDBOX.read_text()
    caller = sandbox[sandbox.index('L168f15: '):sandbox.index('L168f53: ')]
    digest = hashlib.sha256(caller.encode()).hexdigest()
    if digest != '34a6d532f42619f07014c168f2ebe953e903a459301369473f7c5f36ea9e8b20':
        raise ValueError('Review 168F15..168F52 before extracting the camera caller')
    span = image.read(0x168f42, 0x168f53 - 0x168f42).hex()
    if span != '8d45b0508d957cffffff8bc8e80dc6fdff':
        raise ValueError('Unexpected TU1.5 composition site')
    product = gather.body((ROOT / LIVE).read_text(), '145560')
    sites = {}
    product = original_arithmetic(product, image, sites, 23)
    (scratch / 'camera_reference.inc').write_text(
        product + '\nstatic void run_camera(WorldState &s) {\n' + caller + 'L168f53: return;\n}\n')
    return dict(image=IMAGE_SHA256, caller=digest, site=span, leaf=gather.PINS['145560'], arithmetic=sites)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--cxx', default=os.getenv('CXX', 'c++'))
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--timing', type=int, default=0)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(dir=os.getenv('HALO2_TEST_SCRATCH')) as work:
        scratch = Path(work)
        binary = scratch / 'camera-product'
        oracle = extract(args.xbe, scratch)
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
        env.update(TMPDIR=work, HALO2_TEST_SCRATCH=work)
        command = [args.cxx, '-std=c++20', '-DNDEBUG', '-O1' if args.sanitizers else '-O3',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread',
                   '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'), '-I' + work,
                   *(str(ROOT / path) for path in (TEST, *RUNTIME)), '-o', str(binary)]
        if args.sanitizers:
            command.extend(['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-fno-sanitize-recover=all'])
        result = subprocess.run(command, env=env, text=True, capture_output=True, timeout=420)
        if result.returncode:
            raise RuntimeError(result.stderr[:6000] + result.stderr[-900:])
        data = dict(compiler_command=command, oracle=oracle, checks={},
                    source_sha256={p: hashlib.sha256((ROOT / p).read_bytes()).hexdigest() for p in SOURCES})
        for control in ('', *CONTROLS):
            switches = {control: '1'} if control else {}
            result = subprocess.run([binary, 'control' if control else 'direct'],
                                    env={**env, 'HALO2_NATIVE_FRAME_TICK_STATS': '1', **switches},
                                    text=True, capture_output=True, timeout=120)
            if result.returncode:
                raise RuntimeError(f'{control or "direct"} failed: {result.stdout}\n{result.stderr}')
            data['checks'][control or 'direct'] = dict(result=json.loads(result.stdout), counts=result.stderr.strip())
        print(json.dumps(data['checks']['direct']))
        if args.timing:
            pairs = []
            for i in range(args.timing):
                row = {}
                for label in (('direct', 'ordinary') if i % 2 == 0 else ('ordinary', 'direct')):
                    switches = {REFERENCE: '1'} if label == 'ordinary' else {}
                    result = subprocess.run([binary, 'timing'], env={**env, **switches},
                                            text=True, capture_output=True, timeout=120, check=True)
                    row[label] = float(result.stdout)
                pairs.append(row)
            data['timing_ns'] = dict(calls_per_sample=50000, pairs=pairs,
                                     median={k: statistics.median(r[k] for r in pairs) for k in pairs[0]})
            print(json.dumps(data['timing_ns']['median']))
        args.output.write_text(json.dumps(data, indent=2) + '\n')


if __name__ == '__main__':
    main()
