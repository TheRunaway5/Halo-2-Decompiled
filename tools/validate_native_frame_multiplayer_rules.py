#!/usr/bin/env python3
"""Compare the installed multiplayer rules against authenticated TU1.5 bodies."""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

from native_frame_misc_replacements import body
from validate_native_frame_multiplayer_tick import arithmetic, digest
import native_frame_multiplayer_rules as rules
from native_model_marker_lookup_replacements import function
import native_tu15_sse_test_oracle as oracle
import specialize_native_operands as specialize

ROOT = Path(__file__).resolve().parents[1]
UNIT = ROOT / 'src/gameplay/multiplayer/source_multiplayer_engines_tu15_generated.cpp'
LOGIC = Path('gameplay/multiplayer/native_tu15_frame_multiplayer_rules.hpp')
TEST = ROOT / 'tests/native_tu15_frame_multiplayer_rules_tests.cpp'
CODE = {
    '2c5fb0': (0x2c5fea, '124b09f67d53372bf3c8b096850e7cdfdf3b6f6b301f3c8643bd370d5b69f7a8'),
    '15f450': (0x15f5d3, '9389dac0bef4bbcb746cfb417b4855bc562346f8b31c856bcc2f755de5670721'),
    '25c250': (0x25c28a, 'b736a80783c89a435571bca41dcc8796d62ee889c8abdfbe35031781e77cd2f7'),
    '2c5f80': (0x2c5fb0, '90889408f6612520988c65a7e779b463244a60740e668878ccba70696f9d9a55'),
    '15ba10': (0x15ba6c, '8992b290b75d2bc7dfcb0ee8f1e615cb20b4eaea52e7e58f088223d510457e13'),
    '15efa0': (0x15f13b, '49c9e8dabfe29d136cae0f5a536ac3fd93a6b8c670a474a736ec10c0103d6480'),
    '31d520': (0x31d526, '7140f35dee6220b79b12aecc27acf5105bf3b77d1588e89fce345de7c16c72b7'),
    '13b990': (0x13b9e8, '57366739271a45c549b33a1982df6e2bffccdff0c00dc64c196f4c090e63b597'),
    'ce940': (0xcea64, 'e3a5e83a557cc6a9a47cf258a80f0cb1e9a95b94b87e4bf71c7681d2dde4f0ea'),
    '25bd70': (0x25bd7d, '04b295482b2032f3ad8f0202a2db8946c3d2ef96f7bb5d8ebba3f0f297416f63'),
    '1f1030': (0x1f1158, '730b56b82656873bbcb6afe54024aa32f899621a3023a7cbc5b6cd0840ce05e6'),
    '25bc50': (0x25bc59, '41e8e16650d13eca78a62b7611096104482c707cdd173fc250c0dd1b3014a9cd'),
    '25bc40': (0x25bc47, 'd40e99e9c8cd12675033837c77fcb46e2f954edda81423587aa03246c892ea50'),
}
CONSTANTS = {0x46a0d0: '0000803f', 0x46a11c: '00000040'}


def fixture(image, sites):
    constants = []
    for address, hex_data in CONSTANTS.items():
        data = image.read(address, 4)
        assert data == bytes.fromhex(hex_data)
        constants.append(f'{{0x{address:x},0x{int.from_bytes(data, "little"):x}}}')
    unit = UNIT.read_text()
    assert digest(unit.encode()) == rules.CANONICAL
    installed, receipt = specialize.specialize(unit)
    assert installed.count(rules.INCLUDE) == 1
    lines = ['constexpr Word constants[][2]{' + ','.join(constants) + '};',
             function(unit, 'sign_extend')]
    for child in sorted(set().union(*rules.DIRECT.values())):
        returns = set(re.findall(r's\.pop\(\);s\.gp\[4\]\+=(\d+)u;return;', body(unit, child)[0]))
        assert len(returns) == 1, child
        lines.append(f'static void run_{child}(WorldState &s) {{service(s,0x{child},0,{returns.pop()});}}')
    for name, (end, expected) in CODE.items():
        start = int(name, 16)
        assert digest(image.read(start, end - start)) == expected
        assert receipt['native_spatial_owners'].count(name) == 1
        assert name not in receipt.get('native_partial_frame_owners', {})
        original = body(unit, name)[0]
        native = body(installed, name, complete_cfg=True)[0]
        assert native.count(rules.bridge(name)) == 1
        assert all(native.count(f'L{pc}:') == 1 for pc in rules.RETURNS.get(name, ()))
        original = arithmetic(original, image, sites, int(name == '13b990'))
        # Rename just the definition so both direct recursion and the call
        # through 15F450 can run either real children or their stop scripts.
        for ns, code in (('original', original), ('native', native)):
            code = code.replace(f'static void run_{name}(', f'static void test_{name}(', 1)
            lines.extend([f'namespace {ns} {{', code, '}'])
    for ns in ('original', 'native'):
        lines.append(f'namespace {ns} {{ void run(WorldState &s,Word entry) {{switch(entry) {{')
        for name in CODE:
            lines.append(f'case 0x{name}:return test_{name}(s);')
        lines.append('default:throw std::logic_error("unbound multiplayer rules owner");}}}')
    continuations = sorted(set().union(*rules.RETURNS.values()))
    lines.append('constexpr Word continuations[]{' + ','.join('0x' + n for n in continuations) + '};')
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
    paths = [UNIT, ROOT / 'src' / LOGIC, TEST, Path(__file__), Path(rules.__file__), Path(oracle.__file__),
             ROOT / 'src/physics/runtime/native_tu15_frame_player_boundary.hpp',
             ROOT / 'src/physics/runtime/native_tu15_frame_animation_boundary.hpp',
             ROOT / 'src/physics/runtime/native_tu15_object_tick.hpp',
             ROOT / 'tools/validate_native_frame_multiplayer_tick.py']

    def hashes():
        return {str(path.relative_to(ROOT)): digest(path.read_bytes()) for path in paths}

    inputs = hashes()
    sites = {}
    source = fixture(image, sites)
    report = dict(inputs=inputs, xbe=oracle.IMAGE_SHA256, code=CODE, arithmetic=sites,
                  fixture=digest(source.encode()), options=vars(args).copy(), runs={})
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as temporary:
        work = Path(temporary)
        (work / 'multiplayer_rules_fixture.inc').write_text(source)
        binary = work / 'multiplayer'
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
                current[f'HALO2_{mode.upper()}_FRAME_MULTIPLAYER_RULES'] = '1'
            run = subprocess.run([binary, str(args.cases), mode], env=current, cwd=work,
                                 text=True, stdout=subprocess.PIPE, check=True)
            print(mode, run.stdout.strip())
            report['runs'][mode] = json.loads(run.stdout)
        if args.negative_control:
            changed = work / LOGIC
            changed.parent.mkdir(parents=True)
            logic = (ROOT / 'src' / LOGIC).read_text()
            assert logic.count('0x25c283, gp[eax] + 16,') == 1
            changed.write_text(logic.replace('0x25c283, gp[eax] + 16,', '0x25c283, gp[eax] + 17,'))
            subprocess.run(command, cwd=work, check=True)
            run = subprocess.run([binary, '1', 'native'], env=env, cwd=work, text=True,
                                 stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            assert run.returncode == 1 and 'mismatch' in run.stderr, run.stderr[:500]
            report['negative_control'] = run.stderr[:500]
            print('Incorrect rule sentinel offset rejected')
    assert hashes() == inputs, 'A validation input changed while running'
    if args.summary:
        args.summary.parent.mkdir(parents=True, exist_ok=True)
        args.summary.write_text(json.dumps(report, indent=2, default=str) + '\n')


if __name__ == '__main__':
    main()
