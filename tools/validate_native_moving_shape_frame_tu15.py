#!/usr/bin/env python3
"""Compare the moving shape caller with the complete generated TU1.5 frame."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile

import native_moving_shape_frame_replacements as binding
import native_tu15_sse_test_oracle as sse
import validate_native_physics_wake_tu15 as frames

ROOT = frames.ROOT
TEST = ROOT / 'tests/native_tu15_moving_shape_frame_tests.cpp'
SUPPORT = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
INPUTS = [Path(sse.__file__), SUPPORT, ROOT / 'src/physics/runtime/native_tu15_matrix_leaves.hpp', TEST, Path(__file__), Path(binding.__file__),
          ROOT / 'src/physics/runtime/native_tu15_moving_shape_frame.hpp']


def inputs():
    return frames.inputs() | {str(p.relative_to(ROOT)): frames.hashlib.sha256(p.read_bytes()).hexdigest()
                              for p in INPUTS}


def fixture(image, sites):
    text = SUPPORT.read_text()
    generated, entries = binding.install(text, text)
    assert entries == ['2e5320'] and binding.install(text, generated) == (generated, [])
    body = frames.wake.body(text, 'WorldState', '2e5320')[0]
    prefix = binding.prefix('WorldState', '2e5320')
    assert prefix in frames.wake.body(generated, 'WorldState', '2e5320')[0]
    assert body.count('s.services.instruction(') == 274
    assert all(body.count(call + '(s);') == 1 for call in ('run_309150', 'run_2f8b60'))
    corrupt = text.replace(body, body.replace('0x2e5345u', '0x2e5346u', 1))
    assert corrupt != text and binding.install(corrupt, text) == (text, [])
    assert binding.install(text, corrupt) == (corrupt, [])
    body = sse.original_arithmetic(body, image, sites, 18)
    return body + '\nvoid moving_frame(WorldState &s) {' + prefix + (
        '\nthrow std::runtime_error("Moving shape frame was refused");\n}\n')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=4096)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--negative-control', action='store_true')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    image = sse.authenticated_image(args.xbe)
    sites = {}
    before = inputs()
    flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math', '-Wno-ignored-attributes']
    if args.sanitize:
        flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as private:
        scratch = Path(private)
        (scratch / 'observed.inc').write_text(fixture(image, sites))
        binary = scratch / 'contact'
        subprocess.run(['c++', *flags, '-Iinclude', '-Isrc', '-I' + str(scratch), str(TEST),
                        '-o', str(binary)], cwd=ROOT, check=True)
        result = json.loads(subprocess.check_output([str(binary), str(args.cases)], text=True, cwd=scratch))
        if args.negative_control:
            relative = Path('physics/runtime/native_tu15_moving_shape_frame.hpp')
            private = scratch / relative
            private.parent.mkdir(parents=True)
            text = (ROOT / 'src' / relative).read_text()
            needle = 'x[2] = ordered_mul_ps(x[2], x[1]);'
            assert text.count(needle) == 1
            private.write_text(text.replace(needle, 'x[2] = ordered_mul_ps(x[1], x[2]);'))
            subprocess.run(['c++', *flags, '-I' + str(scratch), '-Iinclude', '-Isrc', str(TEST),
                            '-o', str(binary)], cwd=ROOT, check=True)
            rejected = subprocess.run([str(binary), '4'], cwd=scratch, capture_output=True, text=True)
            assert rejected.returncode and 'case 3 store mismatch' in rejected.stderr, rejected.stderr[:500]
            result['rejected_swapped_operand'] = True
    assert before == inputs()
    assert result['compared'] >= args.cases * 2 and result['faults'] and result['children']
    if args.cases >= 128:
        assert result['sites'] == 274, result
    if args.report:
        args.report.write_text(json.dumps(dict(inputs=before, cases=args.cases, flags=flags, result=result,
                                               image=sse.IMAGE_SHA256, arithmetic_sites=sites),
                                          indent=2) + '\n')
    print(result)


if __name__ == '__main__':
    main()
