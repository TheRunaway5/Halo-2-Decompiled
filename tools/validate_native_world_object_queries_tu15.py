#!/usr/bin/env python3
"""Compare TU1.5 object query frames against the original World ABI and cursor."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_world_object_queries_replacements as binding
import native_tu15_sse_test_oracle as sse
import validate_native_physics_wake_tu15 as frames

ROOT = frames.ROOT
TEST = ROOT / 'tests/native_tu15_object_queries_frame_tests.cpp'
LIVE = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
ENGINE = ROOT / 'src/gameplay/multiplayer/source_multiplayer_engines_tu15_generated.cpp'
FIXED = ((LIVE, 'ad740', 1), (ENGINE, '31d520', 2), (ENGINE, '31e2f0', 3),
         (ENGINE, '2e8cf0', 4), (ENGINE, '31dd70', 5), (LIVE, '31edf0', 6),
         (ENGINE, '31ede0', 7), (LIVE, '1cb030', -1))
INPUTS = [TEST, Path(__file__), Path(binding.__file__), Path(sse.__file__), LIVE, ENGINE,
          ROOT / 'src/physics/runtime/native_tu15_object_queries_frame.hpp']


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
    before = inputs()
    image = sse.authenticated_image(args.xbe)
    original = frames.fixture(binding)
    actual = {}
    for path, entry, value in FIXED:
        code = b'\x83\xc8\xff\xc3' if value == -1 else b'\xb8' + value.to_bytes(4, 'little') + b'\xc3'
        assert image.read(int(entry, 16), len(code)) == code
        actual[entry] = code.hex()
        body = re.search(r'^static void run_' + entry + r'\(WorldState &s\) \{.*?^\}',
                         path.read_text(), re.M | re.S)[0]
        original += '\n' + body + '\n'
    flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math', '-Wno-ignored-attributes']
    if args.sanitize:
        flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as private:
        scratch = Path(private)
        (scratch / 'observed.inc').write_text(original)
        binary = scratch / 'contact'
        subprocess.run(['c++', *flags, '-Iinclude', '-Isrc', '-I' + str(scratch), str(TEST),
                        '-o', str(binary)], cwd=ROOT, check=True)
        result = json.loads(subprocess.check_output([str(binary), str(args.cases)], text=True, cwd=scratch))
        if args.negative_control:
            relative = Path('physics/runtime/native_tu15_object_queries_frame.hpp')
            private = scratch / relative
            private.parent.mkdir(parents=True)
            text = (ROOT / 'src' / relative).read_text()
            needle = 'case 0x2e8cf0: return 4;'
            assert text.count(needle) == 1
            private.write_text(text.replace(needle, 'case 0x2e8cf0: return 3;'))
            subprocess.run(['c++', *flags, '-I' + str(scratch), '-Iinclude', '-Isrc', str(TEST),
                            '-o', str(binary)], cwd=ROOT, check=True)
            rejected = subprocess.run([str(binary), '2'], cwd=scratch, capture_output=True, text=True)
            assert rejected.returncode and 'mismatch' in rejected.stderr, rejected.stderr[:500]
            result['rejected_changed_return'] = True
    assert before == inputs()
    assert result['compared'] >= args.cases * 44 and result['faults'] and result['children']
    if args.cases >= 512:
        assert result['sites'] == 2 * (2 + 4 + 3 + 2 + 30 + 20 + 15) + 16, result
    if args.report:
        args.report.write_text(json.dumps(dict(inputs=before, cases=args.cases, flags=flags, result=result,
                                               image=sse.IMAGE_SHA256, instructions=actual),
                                          indent=2) + '\n')
    print(result)


if __name__ == '__main__':
    main()
