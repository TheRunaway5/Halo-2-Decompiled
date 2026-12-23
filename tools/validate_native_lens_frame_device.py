#!/usr/bin/env python3
"""Run the authenticated TU1.5 Lens Draw device differential in managed scratch."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

import native_lens_frame_device as device
from native_model_marker_lookup_replacements import digest, function
from specialize_native_operands import specialize


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'src/rendering/effects/source_lens_draw_tu15_generated.cpp'
HEADER = ROOT / 'src/rendering/effects/native_tu15_lens_frame_device.hpp'
TEST = ROOT / 'tests/native_tu15_lens_frame_device_tests.cpp'


def fixtures(work):
    source = SOURCE.read_text()
    installed, _ = specialize(source)
    if installed.count(device.INCLUDE) != 1:
        raise ValueError('Missing installed lens device owners')
    code = [function(source, name) for name in ('selected', 'canonical_branch', 'native_single_spill')]
    for namespace, text in [('original', source), ('candidate', installed)]:
        code.append(f'namespace {namespace} {{')
        for key in ('40d440', '406fe0', '402400', '1cf30', '409ee0', '4054c0', '409b60', '40d4e0'):
            owner = function(text, 'run_' + key)
            if namespace == 'original' and key in device.PINS and digest(owner) != device.PINS[key][0]:
                raise ValueError(f'Changed original {key}')
            if namespace == 'candidate' and key in device.PINS:
                call = device.DETAIL + '::' + device.CALLS[key]
                # A declined native entry must never pass via the fallback.
                # Keep the installed switch, labels and cold continuations.
                anchor = 'case 0: break;' if key in device.CONTINUATIONS else f'if ({call}) return;'
                if owner.count(call) != 1 or owner.count(anchor) != 1:
                    raise ValueError(f'Unexpected installed lens device entry {key}')
                replacement = 'case 0: throw Declined{};' if key in device.CONTINUATIONS else anchor + ' throw Declined{};'
                owner = owner.replace(anchor, replacement, 1)
            code.append(owner)
        code.append('}')
    (work / 'lens_device.inc').write_text('\n'.join(code))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=512)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--sanitize', action='store_true')
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH') or args.cases < 32:
        parser.error('Run through tools/run_test.py with at least 32 cases')
    inputs = (SOURCE, HEADER, TEST, Path(device.__file__), Path(__file__),
              ROOT / 'tools/specialize_native_operands.py', ROOT / 'tests/native_tu15_frame_misc_harness.hpp')
    hashes = {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in inputs}
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as scratch:
        work = Path(scratch)
        fixtures(work)
        binary = work / 'lens_device'
        flags = [os.environ.get('CXX', 'c++'), '-std=c++20', '-O2', '-ffp-contract=off',
                 '-fno-fast-math', '-frounding-math', '-Iinclude', '-Isrc']
        if args.sanitize:
            flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        subprocess.run([*flags, '-I' + scratch, TEST, '-o', binary], cwd=ROOT, check=True)
        env = os.environ.copy()
        switches = ('HALO2_REFERENCE_LENS_FRAME_DEVICE', 'HALO2_CENSUS_NATIVE_BRIDGES')
        for key in (*switches, 'HALO2_CENSUS_COUNT_NATIVE_REPORTS'):
            env.pop(key, None)
        report = {'sha256': hashes, 'compile': flags, 'cases': args.cases}
        for mode, switch in [('direct', ''), ('reference', switches[0]), ('census', switches[1])]:
            result = subprocess.run([binary, mode, str(args.cases)], text=True, stdout=subprocess.PIPE,
                                    check=True, env={**env, **({switch: '1'} if switch else {})})
            report[mode] = result.stdout.splitlines()
            print(mode, result.stdout, flush=True)
        if args.report:
            args.report.parent.mkdir(parents=True, exist_ok=True)
            args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
