#!/usr/bin/env python3
"""Compare four native TU1.5 control and selection routes with the authenticated code."""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_frame_misc_replacements as bindings
import native_frame_control_projection as control
from native_model_marker_lookup_replacements import function
from validate_native_frame_multiplayer_tick import arithmetic, digest
import native_tu15_sse_test_oracle as oracle

ROOT = Path(__file__).resolve().parents[1]
UNIT = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
LOGIC = Path('physics/runtime/native_tu15_frame_control_projection.hpp')
TEST = ROOT / 'tests/native_tu15_frame_control_projection_tests.cpp'
CODE = {
    'e8a30': (798, '1332a0552265cb51189822a12f26f91ea57d513c7cc71f1a017ad17f3453de8d'),
    '14f8f0': (611, 'e94d3ca9d099a9ec38bf06acea5629e40d043efc37157f373b18ca7dc2f3b200'),
    '13b590': (122, '25bb4cc276afe6ad7541970f63b8b364bfc01a1334e73f74118064f763b6f020'),
    'e8f10': (84, '208d18a7ee0d9509551ffff77ad98ce665f761b82d0493819cdc21068fddf811'),
    '30bd0': (109, '4f4c2d45c01d134bfeb13a241868b18f6448b804f7af06c285206cd9c3a94db9'),
    '122b60': (125, 'e263726c998e7972b229ba1c45d1893a1fac962834cc8b4bd890ab1124c3c3f5'),
}
CONSTANTS = {
    0x456918: '9a99993e', 0x46a0cc: '0000003f', 0x46a0d0: '0000803f',
    0x46a0ec: '17b7d138', 0x46a194: '6666663f', 0x46a240: 'cdcccc3e',
    0x474d04: 'ecab4400', 0x474d10: '40ac4400',
    0x44abec: '00000000', 0x44abf0: '00000000', 0x44abf4: '00000000',
    0x44ac40: '00000000', 0x44ac44: '00000000', 0x44ac48: '0000803f',
}


def fixture(image, sites, specialized):
    constants = []
    for address, hex_data in CONSTANTS.items():
        data = image.read(address, 4)
        assert data == bytes.fromhex(hex_data)
        constants.append(f'{{0x{address:x},0x{int.from_bytes(data, "little"):x}}}')
    unit = UNIT.read_text()
    lines = ['constexpr Word constants[][2]{' + ','.join(constants) + '};',
             function(unit, 'sign_extend')]
    for name, (size, expected) in CODE.items():
        assert digest(image.read(int(name, 16), size)) == expected
    for name, owner in control.owners().items():
        assert bindings.OWNERS[name] == owner and name in bindings.BOUND and bindings.admitted(unit, name)
        assert not bindings.admitted(unit.replace(f'instruction(0x{name}u);', 'instruction(0u);'), name)
    if specialized:
        import specialize_native_operands
        installed, receipt = specialize_native_operands.specialize(unit)
        assert all(receipt['native_spatial_owners'].count(n) == 1 for n in control.PINS)
    else:
        installed, names = bindings.install(unit, unit, control.PINS.keys())
        assert names == list(control.PINS)
    for child in sorted(set().union(*control.DIRECT.values())):
        code = bindings.body(unit, child)[0]
        returns = set(re.findall(r's\.pop\(\);s\.gp\[4\]\+=(\d+)u;return;', code))
        assert len(returns) == 1, child
        if child in ('30bd0', '122b60'):
            code = arithmetic(code, image, sites, 4)
            lines.append(code.replace(f'void run_{child}', f'void normalize_{child}', 1))
        lines.append(f'static void run_{child}(WorldState &s) {{service(s,0x{child},0,{returns.pop()});}}')
    for name in control.PINS:
        original = bindings.body(unit, name)[0]
        original = arithmetic(original, image, sites, 32 if name == 'e8a30' else 0)
        first, last, marker, _ = bindings.markers(name)
        replay = installed.split(first, 1)[1].split(last, 1)[0]
        native = bindings.body(installed, name, complete_cfg=True)[0]
        assert marker in native and all(native.count(f'L{pc}:') == 1 for pc in control.RESUME[name])
        lines.extend(['namespace original {', original, '}', 'namespace native {', replay, native, '}'])
    for ns in ('original', 'native'):
        lines.append(f'namespace {ns} {{ void run(WorldState &s,Word entry) {{switch(entry) {{')
        for name in control.PINS:
            lines.append(f'case 0x{name}:return run_{name}(s);')
        lines.append('default:throw std::logic_error("unbound control owner");}}}')
    continuations = sorted(set().union(*control.RESUME.values()))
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
    parser.add_argument('--specialized', action='store_true', help='Extract the full production installer output')
    parser.add_argument('--negative-control', action='store_true')
    parser.add_argument('--summary', type=Path)
    args = parser.parse_args()
    image = oracle.authenticated_image(args.xbe)
    paths = [UNIT, ROOT / 'src' / LOGIC, TEST, Path(__file__), Path(control.__file__), Path(oracle.__file__),
             ROOT / 'src/physics/runtime/native_tu15_frame_player_boundary.hpp',
             ROOT / 'src/physics/runtime/native_tu15_frame_animation_boundary.hpp',
             ROOT / 'src/physics/runtime/native_tu15_object_tick.hpp',
             ROOT / 'tools/validate_native_frame_multiplayer_tick.py']

    def hashes():
        return {str(path.relative_to(ROOT)): digest(path.read_bytes()) for path in paths}

    inputs = hashes()
    sites = {}
    source = fixture(image, sites, args.specialized)
    report = dict(inputs=inputs, xbe=oracle.IMAGE_SHA256, code=CODE, arithmetic=sites,
                  fixture=digest(source.encode()), options=vars(args).copy(), runs={})
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as temporary:
        work = Path(temporary)
        (work / 'control_fixture.inc').write_text(source)
        binary = work / 'control'
        flags = ['-O1', '-g0', '-fsanitize=address,undefined', '-fno-sanitize-recover=all'] if args.sanitize else ['-O2']
        command = [args.compiler, '-std=c++20', '-ffp-contract=off', '-fno-fast-math', *flags,
                   '-I', str(work), '-I', str(ROOT / 'src'), '-I', str(ROOT / 'include'), str(TEST),
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-o', str(binary)]
        report['compiler'] = [part.replace(str(work), '$SCRATCH') for part in command]
        subprocess.run(command, cwd=work, check=True)
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
        for mode in ('native', 'verify', 'reference'):
            current = env.copy()
            if mode != 'native':
                current[f'HALO2_{mode.upper()}_FRAME_CONTROL_PROJECTION'] = '1'
            run = subprocess.run([binary, str(args.cases), mode], env=current, cwd=work,
                                 text=True, stdout=subprocess.PIPE, check=True)
            print(mode, run.stdout.strip())
            report['runs'][mode] = json.loads(run.stdout)
        if args.negative_control:
            changed = work / LOGIC
            changed.parent.mkdir(parents=True)
            logic = (ROOT / 'src' / LOGIC).read_text()
            assert logic.count('gp[eax] = flags.cf ? 3 : 2;') == 1
            changed.write_text(logic.replace('gp[eax] = flags.cf ? 3 : 2;', 'gp[eax] = flags.cf ? 2 : 3;'))
            subprocess.run(command, cwd=work, check=True)
            run = subprocess.run([binary, '1', 'native'], env=env, cwd=work, text=True,
                                 stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            assert run.returncode == 1 and 'mismatch' in run.stderr, run.stderr[:500]
            report['negative_control'] = run.stderr[:500]
            print('Incorrect side-axis selection rejected')
    assert hashes() == inputs, 'A validation input changed while running'
    if args.summary:
        args.summary.parent.mkdir(parents=True, exist_ok=True)
        args.summary.write_text(json.dumps(report, indent=2, default=str) + '\n')


if __name__ == '__main__':
    main()
