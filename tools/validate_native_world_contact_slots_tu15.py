#!/usr/bin/env python3
"""Compare TU1.5 slot insertion, release and index growth with the observed World frame."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile

import native_world_contact_slots_replacements as binding
import validate_native_physics_wake_tu15 as frames

ROOT = frames.ROOT
TEST = ROOT / 'tests/native_tu15_contact_slots_frame_tests.cpp'
INPUTS = [TEST, Path(__file__), Path(binding.__file__),
          ROOT / 'src/physics/runtime/native_tu15_contact_slots_frame.hpp']


def inputs():
    return frames.inputs() | {str(p.relative_to(ROOT)): frames.hashlib.sha256(p.read_bytes()).hexdigest()
                              for p in INPUTS}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=4096)
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    before = inputs()
    flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math', '-Wno-ignored-attributes']
    if args.sanitize:
        flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as private:
        scratch = Path(private)
        # The real generated unit binds both parents and their nested child.
        # Keep the original insertion calling the unmodified reference child,
        # and route only the replacement insertion through the native wrapper.
        fixture = frames.fixture(binding)
        insert = binding.prefix('ObservedWorldState', '322410')
        assert fixture.count(insert) == 1
        (scratch / 'observed.inc').write_text(fixture.replace(
            insert, insert.replace('run_3223b0', 'publish_slot')))
        binary = scratch / 'contact'
        subprocess.run(['c++', *flags, '-Iinclude', '-Isrc', '-I' + str(scratch), str(TEST),
                        '-o', str(binary)], cwd=ROOT, check=True)
        result = json.loads(subprocess.check_output([str(binary), str(args.cases)], text=True, cwd=scratch))
    assert before == inputs()
    assert result['compared'] >= args.cases * 12 and result['faults'] and result['children']
    if args.cases >= 512:
        # 325F20 executes both alone and nested in 325F80.
        assert result['sites'] == 2 * (85 + 35 + (133 + 35)), result
    if args.report:
        args.report.write_text(json.dumps(dict(inputs=before, cases=args.cases, flags=flags, result=result),
                                          indent=2) + '\n')
    print(result)


if __name__ == '__main__':
    main()
