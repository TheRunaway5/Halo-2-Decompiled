#!/usr/bin/env python3
"""Compare World contact frames under both instruction address policies."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_world_contact_creation_replacements as binding
import validate_native_physics_wake_tu15 as frames

ROOT = frames.ROOT
TEST = ROOT / 'tests/native_tu15_contact_creation_frame_tests.cpp'
INPUTS = [TEST, Path(__file__), Path(binding.__file__),
          ROOT / 'src/physics/runtime/native_tu15_contact_creation_frame.hpp']


def inputs():
    return frames.inputs() | {str(p.relative_to(ROOT)): frames.hashlib.sha256(p.read_bytes()).hexdigest()
                              for p in INPUTS}


def child_probes(entry, original):
    # Observe the same child boundary on each side. The ABI, the original
    # return-address store and both instruction PC modes stay in the body.
    if entry != '31f1b0':
        return original
    calls = [('31f21b', '313800', '317350'), ('31f22d', '322410', '325f80'),
             ('31f336', '31e8b0', '322440'), ('31f34f', '31c2e0', '31fe70'),
             ('31f368', '31c2e0', '31fe70')]
    assert re.findall(r'run_([a-f0-9]+)\(s\);', original) == [call[1] for call in calls]
    source = frames.WORLD.read_text()
    for site, name, target in calls:
        assert f'case 0x{name}u:return 0x{target}u;' in source
        assert f'if(target==selected(0x{name}u,s.image)){{run_{name}(s);return;}}' in source
        original = original.replace(f'run_{name}(s);', f'dispatch(s,0x{target}u,0x{site}u,false);', 1)
    return original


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
        fixture = frames.fixture(binding, child_probes)
        # Intercept each generated direct child at its real selected address.
        # The site's route and the virtual calls still run through production code.
        for child, target in (('313800', '317350'), ('322410', '325f80'),
                              ('31e8b0', '322440'), ('31c2e0', '31fe70')):
            marker = f'run_{child}(child);'
            assert fixture.count(marker) == 1
            fixture = fixture.replace(marker, f'dispatch(child, 0x{target}u, site, false);')
        (scratch / 'observed.inc').write_text(fixture)
        binary = scratch / 'contact'
        subprocess.run(['c++', *flags, '-Iinclude', '-Isrc', '-I' + str(scratch), str(TEST),
                        '-o', str(binary)], cwd=ROOT, check=True)
        result = json.loads(subprocess.check_output([str(binary), str(args.cases)], text=True, cwd=scratch))
    assert before == inputs()
    assert result['compared'] >= args.cases * 16 and result['faults'] and result['children']
    if args.cases >= 128:
        assert result['sites'] == 2 * (195 + 47 + 47 + 46), result
    if args.report:
        args.report.write_text(json.dumps(dict(inputs=before, cases=args.cases, flags=flags, result=result),
                                          indent=2) + '\n')
    print(result)


if __name__ == '__main__':
    main()
