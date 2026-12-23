#!/usr/bin/env python3
"""Exercise the exact facet entry overlays with real children and trace changes during IO."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

import native_solver_hull_facets_replacements as binding
import validate_native_solver_hull_facet_walk_source_tu15 as walk
import validate_native_solver_hull_facet_ring_source_tu15 as ring
import validate_native_solver_hull_facet_slots_frame_tu15 as slots
import validate_native_solver_hull_tetrahedron_source_tu15 as tetra

ROOT = Path(__file__).resolve().parents[1]
ORIGINAL = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_solver_hull_facet_dispatch_tests.cpp'
FILES = (TEST, ORIGINAL, Path(__file__), Path(binding.__file__), Path(walk.__file__),
         Path(ring.__file__), Path(slots.__file__), ROOT / 'tests/native_tu15_mopp_ray_frame_test_memory.hpp',
         ROOT / 'src/physics/runtime/native_tu15_solver_hull_facets_source_owner.hpp',
         ROOT / 'src/physics/runtime/physics_contact_runtime_internal.hpp',
         Path(tetra.__file__), Path(tetra.tetra.__file__), Path(tetra.seed.__file__),
         ROOT / tetra.FRAME, ROOT / 'src/physics/runtime/native_tu15_solver_hull_tetrahedron_frame.hpp',
         ROOT / 'src/physics/runtime/native_tu15_solver_hull_seed_facets_frame.hpp',
         ROOT / 'include/halo2/native_tu15_solver_hull_tetrahedron_kernel.hpp',
         ROOT / 'include/halo2/native_tu15_solver_hull_seed_facets_kernel.hpp',
         *sorted((ROOT / 'src/physics/runtime').glob('native_tu15_solver_hull_facet*_frame.hpp')),
         *sorted((ROOT / 'include/halo2').glob('native_tu15_solver_hull_facet*_kernel.hpp')))


def digest(data):
    return hashlib.sha256(data).hexdigest()


def inputs():
    return {str(p.relative_to(ROOT)): digest(p.read_bytes()) for p in FILES}


def fixture():
    search, visit, clip = walk.exact_bodies()
    parent, plane, clear, helper = ring.exact_bodies()
    tetrahedron, seed, seed_plane, estimate = tetra.exact_bodies()
    assert (seed_plane, estimate) == (plane, helper)
    actual = [visit, search, parent, slots.actual_body(), seed, tetrahedron]
    canonical = '\n'.join(actual)
    prepared = binding.prepared(canonical)
    emitted, routes = binding.install(canonical, prepared)
    assert routes == list(binding.PINS) and binding.install(canonical, emitted) == (emitted, [])
    assert binding.install(canonical, canonical) == (canonical, [])
    for body in actual:
        def changed(text):
            return text.replace('&s) {', '&s ) {', 1)
        raw = canonical.replace(body, changed(body), 1)
        alias = prepared.replace(binding.prepared(body), changed(binding.prepared(body)), 1)
        assert raw != canonical and alias != prepared
        assert binding.install(raw, prepared) == (prepared, [])
        assert binding.install(canonical, alias) == (alias, [])
    children = '\n'.join([helper, clip, plane, clear])
    # Force the actual operand order in the oracle, including partially
    # resumed runs. A commuted intrinsic picks the other quiet NaN.
    anchor = 's.services.instruction(0x314e4fu);} s.xmm[0]=_mm_mul_ps(s.xmm[0],s.xmm[1]);'
    assert canonical.count(anchor) == 1
    canonical = canonical.replace(anchor, 's.services.instruction(0x314e4fu);} '
                                  'asm volatile("mulps %1,%0":"+x"(s.xmm[0]):"x"(s.xmm[1]):"memory");')
    return ('namespace original {\n' + children + '\n' + canonical +
            '\n}\nnamespace selected {\n' + binding.prepared(children) + '\n' +
            emitted.removeprefix(binding.INCLUDE) + '\n}\n')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitize', action='store_true')
    args = parser.parse_args()
    if 'HALO2_TEST_SCRATCH' not in os.environ:
        parser.error('Run through tools/run_test.py')
    if digest(args.xbe.read_bytes()) != walk.PIN:
        raise ValueError('Wrong TU1.5 executable')
    before = inputs()
    image = walk.Xbe(args.xbe)
    assert image.read(0x314e4f, 3) == bytes.fromhex('0f59c1')
    rows = walk.visit.inputs(image) + walk.search.inputs(image) + ring.inputs() + slots.inputs()
    rows += tetra.seed.inputs(image) + tetra.tetra.inputs(image)
    flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math', '-Wno-ignored-attributes']
    if args.sanitize:
        flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as private:
        scratch = Path(private)
        code = fixture()
        (scratch / 'facet_dispatch.inc').write_text(code)
        binary = scratch / 'facets'
        subprocess.run([args.compiler, *flags, '-Iinclude', '-Isrc', '-I' + str(scratch), str(TEST),
                        '-o', str(binary)], cwd=ROOT, check=True)
        result = json.loads(subprocess.check_output([str(binary)], input=json.dumps(rows), text=True, cwd=scratch))
    assert before == inputs() and result['cases'] == len(rows)
    assert result['native'] == len(binding.PINS) and result['resumed'] and result['rejected']
    args.report.write_text(json.dumps(dict(inputs=before, xbe=walk.PIN, overlay=digest(code.encode()),
                                           ordered_reference={'314e4f': '0f59c1'},
                                           flags=flags, result=result), indent=2) + '\n')
    print(result)


if __name__ == '__main__':
    main()
