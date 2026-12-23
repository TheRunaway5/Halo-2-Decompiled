#!/usr/bin/env python3
"""Compare both installed TU1.5 object-field owners and the genuine damage children."""

import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_frame_object_fields as rules
import native_tu15_sse_test_oracle as oracle
import specialize_native_operands as specialize

ROOT = Path(__file__).resolve().parents[1]
COMBAT = ROOT / 'src/gameplay/units/source_combat_action_tu15_generated.cpp'
DAMAGE = ROOT / 'src/gameplay/units/source_damage_delivery_runtime_generated.cpp'
LOGIC = Path('gameplay/units/native_tu15_frame_object_fields.hpp')
TEST = ROOT / 'tests/native_tu15_frame_object_fields_tests.cpp'
CODE = {
    0xb87d0: (0xb87ed, '3f56ec5ebec83c84f3a2795945ed3260569297443769b79db478622a3ab63bfe'),
    0xd33a0: (0xd3468, '844dc781e4d325b4eb6df8fe8b89f5abf0aa50e47f98aa8a53912886c72fbea3'),
    0xb7e50: (0xb7e9d, 'ecc763161da7cf16405242ece689fcc116bb41ca9e15560f74a4f42e3d87defb'),
    0xc7c20: (0xc7d66, '81995310c8800b6e2456cbeb8caf7a432066a48efc4af53fbe4b4799f0898b3d'),
}


def digest(data):
    return sha256(data).hexdigest()


def fixture(image):
    for start, (end, expected) in CODE.items():
        assert digest(image.read(start, end-start)) == expected
    for site, op, target in ((0xd33c9, 0xe8, 0xc7c20), (0xd3463, 0xe9, 0xb7e50)):
        call = image.read(site, 5)
        assert call[0] == op and site + 5 + int.from_bytes(call[1:], 'little', signed=True) == target
    for address, expected in ((0x46a0e8, 0), (0x46a130, 0x3e800000), (0x46a12c, 0x3d4ccccd),
                              (0x46a110, 0x41200000), (0x46a178, 0x3dcccccd)):
        assert int.from_bytes(image.read(address, 4), 'little') == expected
    lines = []
    for name, path, namespace in (('b87d0', COMBAT, 'combat'), ('d2310', DAMAGE, 'damage')):
        unit = path.read_text()
        output, receipt = specialize.specialize(unit)
        _, state, entry, description, _, _, _ = rules.SIGNATURES[name]
        assert output.count(rules.INCLUDE) == 1 and receipt['native_frame_owners'][entry] == description
        assert entry not in receipt.get('native_partial_frame_owners', {})
        original = rules.body(unit, name, state)
        installed = rules.body(output, name, state)
        assert installed.count(rules.BRIDGES[name]) == 1
        lines.append('namespace ' + namespace + ' {')
        lines.append(re.search(r'^std::uint32_t selected\([^\n]+', unit, re.M)[0])
        if name == 'd2310':
            lines.extend([rules.observed_state(unit),
                          re.search(r'^__m128 damage_mulss\([^\n]+\n.*?\n}', unit, re.M | re.S)[0]])
            for child, expected in (('c6aa0', '639483e0f1034c3ae1f018f1ce9f5472b3d71946af4e9399b5e0f6ab6d194765'),
                                    ('b6760', 'b52f1313e029ffe4759ccd4b9065aa2fcdd8027db6e9f302b133b0d06161f1e6')):
                source = rules.body(unit, child, state)
                assert rules.digest(source) == expected
                lines.append(source.replace(f'run_{child}(', f'child_{child}(', 1))
                lines.append(f'void run_{child}({state} &s) {{ enter(s,0x{child}); child_{child}(s); leave(s); }}')
        lines.append(original.replace(f'run_{name}(', 'original(', 1))
        lines.append(installed.replace(f'run_{name}(', 'native(', 1))
        lines.append('}')
    return '\n'.join(lines)


def main():
    if not __debug__:
        raise RuntimeError('Validation requires Python assertions')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--cases', type=int, default=4096)
    parser.add_argument('--compiler', default=os.environ.get('CXX', 'c++'))
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--negative-control', action='store_true')
    parser.add_argument('--summary', type=Path)
    args = parser.parse_args()
    image = oracle.authenticated_image(args.xbe)
    paths = [COMBAT, DAMAGE, ROOT / 'src' / LOGIC, TEST, Path(__file__), Path(rules.__file__),
             Path(oracle.__file__), ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
             ROOT / 'src/physics/runtime/native_tu15_frame_world_queries_boundary.hpp',
             ROOT / 'src/gameplay/units/native_tu15_unit_camouflage_systems.hpp',
             ROOT / 'src/physics/runtime/native_tu15_object_tick.hpp']

    def hashes():
        return {str(path.relative_to(ROOT)): digest(path.read_bytes()) for path in paths}

    inputs = hashes()
    source = fixture(image)
    report = dict(inputs=inputs, xbe=oracle.IMAGE_SHA256, code=CODE,
                  fixture=digest(source.encode()), options=vars(args).copy(), runs={})
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as temporary:
        work = Path(temporary)
        (work / 'object_fields_fixture.inc').write_text(source)
        binary = work / 'object_fields'
        flags = ['-O1', '-g0', '-fsanitize=address,undefined', '-fno-sanitize-recover=all'] if args.sanitize else ['-O2']
        command = [args.compiler, '-std=c++20', '-ffp-contract=off', '-fno-fast-math', *flags,
                   '-I', str(work), '-I', str(ROOT / 'src'), '-I', str(ROOT / 'include'), str(TEST),
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-o', str(binary)]
        report['compiler'] = [part.replace(str(work), '$SCRATCH') for part in command]
        subprocess.run(command, cwd=work, check=True)
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
        for mode in ('native', 'reference'):
            current = env.copy()
            if mode != 'native':
                current['HALO2_REFERENCE_FRAME_OBJECT_FIELDS'] = '1'
            run = subprocess.run([binary, str(args.cases), mode], env=current, cwd=work,
                                 text=True, stdout=subprocess.PIPE, check=True)
            print(mode, run.stdout.strip())
            report['runs'][mode] = json.loads(run.stdout)
        if args.negative_control:
            report['negative_control'] = {}
            for path, expected, incorrect, failure in (
                    (LOGIC, 'frame.store(0xd3405, rate,', 'frame.store(0xd3405, rate + 4,', 'stores'),
                    (LOGIC, 'return frame.admit() ? finish() : 0xd233e;', 'return finish();', 'trace')):
                changed = work / path
                changed.parent.mkdir(parents=True, exist_ok=True)
                logic = (ROOT / 'src' / path).read_text()
                assert logic.count(expected) == 1
                changed.write_text(logic.replace(expected, incorrect))
                subprocess.run(command, cwd=work, check=True)
                run = subprocess.run([binary, '1', 'native'], env=env, cwd=work, text=True,
                                     stdout=subprocess.PIPE, stderr=subprocess.PIPE)
                assert run.returncode == 1 and 'mismatch ' + failure in run.stderr, run.stderr[:500]
                report['negative_control'][failure] = run.stderr[:500]
                changed.unlink()
                print('Rejected incorrect', failure)
    assert hashes() == inputs, 'A validation input changed while running'
    if args.summary:
        args.summary.parent.mkdir(parents=True, exist_ok=True)
        args.summary.write_text(json.dumps(report, indent=2, default=str) + '\n')


if __name__ == '__main__':
    main()
