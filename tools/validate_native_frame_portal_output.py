#!/usr/bin/env python3
"""Compare the installed TU1.5 portal service with its original scene implementation."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_audio_portal_selection_seed_replacements as binding
import native_tu15_sse_test_oracle as oracle
import specialize_native_operands as specialize

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'src/rendering/renderer/source_scene_device_constructor_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_frame_portal_output_tests.cpp'
CODE = 'e445400e4931783c914a96e9bf8e0f8a3ffef4ed006eebdf3df47a1a1cb70fe3'


def fixture(image):
    raw = SOURCE.read_text()
    assert hashlib.sha256(image.read(0x190520, 0x554)).hexdigest() == CODE
    for site, target in ((0x190638, 0x253070), (0x190652, 0x14dd70),
                         (0x19077f, 0x140910), (0x1909b8, 0x220200)):
        code = image.read(site, 5)
        assert code[0] == 0xe8 and site + 5 + int.from_bytes(code[1:], 'little', signed=True) == target
    assert binding.OWNER.search(raw)
    candidate, receipt = specialize.specialize(raw)
    assert '190520' in receipt['native_partial_frame_owners']
    original = binding.OWNER.search(raw)[0]
    modified = binding.OWNER.search(candidate)[0]
    assert modified.count(binding.PUBLISH) == modified.count(binding.LINK) == 1
    assert binding.install(raw, candidate) == (candidate, True)
    for pc in ('190638', '19077f', '1909b8', '190a71'):
        try:
            binding.install(raw.replace('0x' + pc + 'u);}', '0x0u);}', 1), candidate)
        except ValueError:
            continue
        raise AssertionError(f'Accepted a changed portal instruction at {pc}')
    pieces = [re.search(r'^std::uint32_t selected\([^\n]+', raw, re.M)[0]]
    for name in ('sign_extend', 'native_fldl2e', 'native_fscale', 'native_single_spill',
                 'native_frndint', 'native_f2xm1'):
        code = re.search(r'^(?:std::uint32_t|long double) ' + name + r'\([^\n]+\n.*?\n}', raw, re.M | re.S)
        assert code, name
        pieces.append(code[0])
    pieces += ['namespace original {', original, '}', 'namespace active {', modified, '}']
    return '\n'.join(pieces) + '\n'


def main():
    if not __debug__:
        raise RuntimeError('Assertions must be enabled')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--summary', type=Path, required=True)
    parser.add_argument('--cases', type=int, default=4096)
    parser.add_argument('--compiler', default=os.environ.get('CXX', 'c++'))
    parser.add_argument('--sanitize', action='store_true')
    options = parser.parse_args()
    files = [SOURCE, TEST, Path(binding.__file__), Path(specialize.__file__), Path(__file__),
             ROOT / 'src/audio/native_tu15_portal_selection_seed.hpp',
             ROOT / 'src/audio/native_tu15_portal_selection_output.hpp',
             ROOT / 'tests/native_tu15_frame_misc_harness.hpp']
    report = dict(inputs={str(f.relative_to(ROOT)): hashlib.sha256(f.read_bytes()).hexdigest()
                          for f in files}, code=CODE, runs={})
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as folder:
        work = Path(folder)
        source = fixture(oracle.authenticated_image(options.xbe))
        (work / 'portal.inc').write_text(source)
        report['fixture'] = hashlib.sha256(source.encode()).hexdigest()
        flags = ['-O1', '-g0', '-fsanitize=address,undefined', '-fno-sanitize-recover=all'] if options.sanitize else ['-O2']
        cmd = [options.compiler, '-std=c++20', '-ffp-contract=off', '-fno-fast-math', '-frounding-math', *flags,
               '-I', str(work), '-I', str(ROOT / 'src'), '-I', str(ROOT / 'include'), str(TEST),
               '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-o', str(work / 'portal')]
        report['compiler'] = [s.replace(str(work), '$SCRATCH') for s in cmd]
        subprocess.run(cmd, cwd=work, check=True)
        for mode in ('native', 'reference'):
            env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
            if mode == 'reference':
                env['HALO2_REFERENCE_AUDIO_PORTAL_OUTPUT'] = '1'
            result = subprocess.check_output([str(work / 'portal'), str(options.cases)], text=True,
                                             cwd=work, env=env)
            report['runs'][mode] = json.loads(result)
            print(mode, result.strip(), flush=True)
    options.summary.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
