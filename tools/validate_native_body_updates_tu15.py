#!/usr/bin/env python3
"""Check the TU1.5 linear velocity, normalization and component calls against their exact callback and stack contracts."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_body_updates_tu15 as binding

ROOT = Path(__file__).resolve().parents[1]
DEVICE = ROOT / 'src/rendering/renderer/source_scene_device_constructor_tu15_generated.cpp'
LIVE = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_body_updates_tests.cpp'
INPUTS = [DEVICE, LIVE, TEST, Path(__file__), Path(binding.__file__),
          ROOT / 'src/physics/runtime/native_tu15_body_updates.hpp', ROOT / 'src/physics/runtime/native_tu15_body_velocity_frame.hpp',
          ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
          ROOT / 'src/physics/runtime/native_tu15_scalar_sse.hpp',
          ROOT / 'src/physics/runtime/native_tu15_world_leaves.hpp',
          ROOT / 'src/physics/runtime/native_tu15_matrix_leaves.hpp',
          ROOT / 'src/physics/runtime/physics_contact_runtime_internal.hpp',
          ROOT / 'src/physics/runtime/physics_world_runtime_internal.hpp']


def inputs():
    return {str(item.relative_to(ROOT)): hashlib.sha256(item.read_bytes()).hexdigest() for item in INPUTS}


def fixture():
    content = []
    pairs = []
    for source, expected in ((DEVICE, ['1d92c0', '2e5760']), (LIVE, ['2e5f00'])):
        text = source.read_text()
        generated, entries = binding.install(text, text)
        assert entries == expected and binding.install(text, generated) == (generated, [])
        route = re.search(r'^std::uint32_t selected\([^\n]+', text, re.M)[0]
        changed = text.replace(route, route + ' ', 1)
        assert binding.install(changed, changed) == (changed, [])
        if source == DEVICE:
            content.append(re.search(r'^std::uint32_t source_estimate\(WorldState .*?^\}', text, re.M | re.S)[0])
        for entry in entries:
            original = raw = binding.body(text, entry)[0]
            for symbol in set(re.findall(r'selected\((0x[a-f0-9]+u),s.image\)', raw)):
                assert route.count('case ' + symbol + ':return ' + symbol + ';') == 1
            prefix = binding.prefix(entry)
            assert prefix in binding.body(generated, entry)[0]
            if entry == '2e5760':
                # Keep a second untouched comparison. GCC can exchange the
                # operands of _mm_mul_ps, changing which NaN payload survives.
                content.append(raw.replace('run_2e5760(', 'compiler_2e5760(', 1))
                operation = '_mm_mul_ps(s.xmm[0],s.xmm[1])'
                assert raw.count(operation) == 2
                raw = raw.replace(operation, 'xbe_product(s.xmm[0],s.xmm[1])')
            content.extend([raw, f'void native_{entry}(WorldState &s) {{' + prefix +
                            '\nthrow std::runtime_error("Native body update was refused");\n}'])
            pairs.append(f'{{0x{entry}u,run_{entry},native_{entry}}}')
            changed = text.replace(original, original.replace('&s)', '&s )', 1))
            assert changed != text and binding.install(changed, changed) == (changed, [])
            assert binding.install(text, changed) == (changed, [])
    content.append('const Pair updates[] = {' + ','.join(pairs) + '};')
    return '\n'.join(content)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=4096)
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    before = inputs()
    flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math']
    if args.sanitize:
        flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as private:
        scratch = Path(private)
        (scratch / 'body.inc').write_text(fixture())
        binary = scratch / 'body-updates'
        subprocess.run(['c++', *flags, '-Iinclude', '-Isrc', '-I' + str(scratch), str(TEST),
                        '-o', str(binary)], cwd=ROOT, check=True)
        result = json.loads(subprocess.check_output([str(binary), str(args.cases)], text=True, cwd=scratch))
    assert before == inputs()
    assert result['compared'] >= args.cases * 3 and result['faults'] and result['sites']
    if args.cases >= 1024:
        assert result['sites'] == 100, result
    if args.report:
        args.report.write_text(json.dumps(dict(inputs=before, cases=args.cases, flags=flags, result=result),
                                          indent=2) + '\n')
    print(result)


if __name__ == '__main__':
    main()
