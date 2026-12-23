#!/usr/bin/env python3
"""Check live and lens transition bindings and both post-service continuations."""
import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_frame_misc_replacements as misc
from native_tu15_sse_test_oracle import authenticated_image

ROOT = Path(__file__).resolve().parents[1]
TEST = ROOT / 'tests/native_tu15_frame_authored_transition_tests.cpp'
UNITS = [ROOT / 'src/physics/physics_live_support_tu15_generated.cpp',
         ROOT / 'src/rendering/effects/source_lens_draw_tu15_generated.cpp']
CODE = {'13dee5': ('13df3f', 'ab7425231162cf4dbc96decc1fa1a764db2124ac058499f186b72c430df31290'),
        '13e0a9': ('13e0d2', 'a5f45704b978b979991983c21b7156a9aecfcb4aa5608222274daacf969835f3')}


def make(unit, image):
    raw = unit.read_text()
    assert misc.admitted(raw, '13de70')
    for start, (end, pin) in CODE.items():
        lo, hi = int(start, 16), int(end, 16)
        assert sha256(image.read(lo, hi - lo)).hexdigest() == pin
    for address in (0x13def0, 0x13df24):
        call = image.read(address, 5)
        assert call[0] == 0xe8 and address + 5 + int.from_bytes(call[1:], 'little', signed=True) == 0x17f8a0
    canonical = misc.body(raw, '13de70')[0]
    active = misc.install_authored_transition(canonical)
    assert 'native_authored_transition::evaluate' in misc.install_authored_residuals(canonical)
    selector = re.search(r'^std::uint32_t selected\([^\n]+', raw, re.M)
    parts = [selector[0]] if selector else []
    for mode, body in [('original', canonical), ('candidate', active)]:
        code = ''.join(misc.authored_case(body, entry, end) for entry, (end, _) in CODE.items())
        if mode == 'original':
            # Lock the source/destination order of NaN payloads to the
            # two-address SSE instructions in the authenticated image.
            code = code.replace('_mm_mul_ss(', 'reference_mul(').replace('_mm_add_ss(', 'reference_add(')
        parts += [f'void {mode}(WorldState &s) {{', code, 'L13e0d2: return;', '}']
    return '\n'.join(parts)


def main():
    if not __debug__:
        raise RuntimeError('Assertions must be enabled')
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--xbe', type=Path, required=True)
    cli.add_argument('--cases', type=int, default=4096)
    cli.add_argument('--summary', type=Path, required=True)
    cli.add_argument('--compiler', default='c++')
    cli.add_argument('--sanitize', action='store_true')
    options = cli.parse_args()
    files = UNITS + [TEST, Path(__file__), Path(misc.__file__), ROOT / 'src/core/native_tu15_authored_transition.hpp']
    report = dict(inputs={str(f.relative_to(ROOT)): sha256(f.read_bytes()).hexdigest()
                          for f in files}, code=CODE, runs={})
    image = authenticated_image(options.xbe)
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as folder:
        work = Path(folder)
        source = '\n'.join(f'namespace {name} {{\n{make(f, image)}\n}}'
                           for name, f in zip(('support', 'lens'), UNITS))
        (work / 'transition.inc').write_text(source)
        report['fixture'] = sha256(source.encode()).hexdigest()
        flags = ['-O1', '-g0', '-fsanitize=address,undefined', '-fno-sanitize-recover=all'] if options.sanitize else ['-O2']
        cmd = [options.compiler, '-std=c++20', '-ffp-contract=off', '-fno-fast-math', '-frounding-math', *flags,
               '-I', str(work), '-I', str(ROOT / 'src'), '-I', str(ROOT / 'include'), str(TEST),
               '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-o', str(work / 'transition')]
        report['compiler'] = [part.replace(str(work), '$SCRATCH') for part in cmd]
        subprocess.run(cmd, cwd=work, check=True)
        for mode in ('native', 'reference'):
            env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
            if mode == 'reference':
                env['HALO2_REFERENCE_AUTHORED_TRANSITION'] = '1'
            result = subprocess.check_output([str(work / 'transition'), str(options.cases)], text=True,
                                             cwd=work, env=env)
            report['runs'][mode] = json.loads(result)
            print(mode, result.strip())
    options.summary.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
