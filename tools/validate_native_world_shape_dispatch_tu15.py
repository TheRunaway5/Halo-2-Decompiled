#!/usr/bin/env python3
"""Compare both TU1.5 shape contact parents and their original child ABIs."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile

import native_tu15_sse_test_oracle as sse
import native_world_shape_dispatch_replacements as binding
import validate_native_physics_wake_tu15 as frames

ROOT = frames.ROOT
TEST = ROOT / 'tests/native_tu15_shape_dispatch_frame_tests.cpp'
INPUTS = [Path(sse.__file__), ROOT / 'src/physics/runtime/native_tu15_matrix_leaves.hpp',
          ROOT / 'src/physics/runtime/native_tu15_world_leaves.hpp', TEST, Path(__file__), Path(binding.__file__),
          ROOT / 'src/physics/runtime/native_tu15_shape_dispatch_frame.hpp']


def inputs():
    return frames.inputs() | {str(p.relative_to(ROOT)): frames.hashlib.sha256(p.read_bytes()).hexdigest()
                              for p in INPUTS}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=4096)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--negative-control', action='store_true')
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    image = sse.authenticated_image(args.xbe)
    sites = {}

    def reference(entry, body):
        return sse.original_arithmetic(body, image, sites, 8) if entry == '2e1070' else body

    before = inputs()
    flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math', '-Wno-ignored-attributes']
    if args.sanitize:
        flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as private:
        scratch = Path(private)
        (scratch / 'observed.inc').write_text(frames.fixture(binding, reference))
        binary = scratch / 'contact'
        subprocess.run(['c++', *flags, '-Iinclude', '-Isrc', '-I' + str(scratch), str(TEST),
                        '-o', str(binary)], cwd=ROOT, check=True)
        result = json.loads(subprocess.check_output([str(binary), str(args.cases)], text=True, cwd=scratch))
        if args.negative_control:
            relative = Path('physics/runtime/native_tu15_shape_dispatch_frame.hpp')
            private = scratch / relative
            private.parent.mkdir(parents=True)
            text = (ROOT / 'src' / relative).read_text()
            needle = 'x[2] = native_tu15_leaves::ordered_mul_ps(x[2], x[1]);'
            assert text.count(needle) == 1
            private.write_text(text.replace(needle, 'x[2] = native_tu15_leaves::ordered_mul_ps(x[1], x[2]);'))
            subprocess.run(['c++', *flags, '-I' + str(scratch), '-Iinclude', '-Isrc', str(TEST),
                            '-o', str(binary)], cwd=ROOT, check=True)
            rejected = subprocess.run([str(binary), '15'], cwd=scratch, capture_output=True, text=True)
            assert rejected.returncode and 'case 14 store mismatch' in rejected.stderr, rejected.stderr[:500]
            result['rejected_swapped_operand'] = True
    assert before == inputs()
    assert result['compared'] >= args.cases * 8 and result['faults'] and result['children']
    if args.cases >= 512:
        assert result['sites'] == 2 * (144 + 166), result
    if args.report:
        args.report.write_text(json.dumps(dict(inputs=before, cases=args.cases, flags=flags, result=result,
                                               image=sse.IMAGE_SHA256, arithmetic_sites=sites),
                                          indent=2) + '\n')
    print(result)


if __name__ == '__main__':
    main()
