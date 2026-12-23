#!/usr/bin/env python3
"""Compare the installed TU1.5 prediction and model section routes with the authenticated code."""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_frame_misc_replacements as bindings
import native_frame_prediction as rules
from native_model_marker_lookup_replacements import function
from validate_native_frame_multiplayer_tick import digest
import native_tu15_sse_test_oracle as oracle

ROOT = Path(__file__).resolve().parents[1]
UNIT = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
LOGIC = Path('rendering/models/native_tu15_frame_prediction.hpp')
TEST = ROOT / 'tests/native_tu15_frame_prediction_tests.cpp'
CODE = {
    '171440': (359, 'f0b2912beec47c156e3d27465b2ffa8d0c54775d9e7460ef2a8ee5afa9bd9f4c'),
    '1717b0': (270, '887906a0c4bd0a84e74452f51cff135994fd49a9ef39a27c0b978b69cc055f13'),
}
TABLE = (0x17147c, 0x1714e0, 0x171570, 0x1714ee, 0x171522, 0x17155a, 0x171565, 0x171536, 0x171548)


def fixture(image, sites, specialized):
    unit = UNIT.read_text()
    resolver = re.search(r'^std::uint32_t canonical_branch\([^\n]+', unit, re.M)[0]
    assert digest(resolver.encode()) == 'ae5eb187fe637c52b86294e1af52b013ef272673e0acc0e9c668686babe60724'
    for slot, target in enumerate(TABLE):
        assert int.from_bytes(image.read(0x1715a8 + 4*slot, 4), 'little') == target
    lines = ['constexpr Word table[]{' + ','.join(hex(pc) for pc in TABLE) + '};',
             function(unit, 'sign_extend'), resolver]
    for name, (size, expected) in CODE.items():
        assert digest(image.read(int(name, 16), size)) == expected
    for name, owner in rules.owners().items():
        assert bindings.OWNERS[name] == owner and name in bindings.BOUND and bindings.admitted(unit, name)
        assert not bindings.admitted(unit.replace(f'instruction(0x{name}u);', 'instruction(0u);'), name)
        for resume in rules.RESUME[name]:
            next_pc = int(resume, 16)
            call = image.read(next_pc - 5, 5)
            assert call[0] == 0xe8
            target = next_pc + int.from_bytes(call[1:], 'little', signed=True)
            if next_pc == 0x1714b1:
                assert target == 0x3bca0
            else:
                assert f'{target:x}' in rules.DIRECT[name]
            sites[resume] = hex(target)
    if specialized:
        import specialize_native_operands
        installed, receipt = specialize_native_operands.specialize(unit)
        assert all(receipt['native_spatial_owners'].count(n) == 1 for n in rules.PINS)
    else:
        installed, names = bindings.install(unit, unit, rules.PINS.keys())
        assert names == list(rules.PINS)
    for child in sorted(set().union(*rules.DIRECT.values())):
        code = bindings.body(unit, child)[0]
        returns = set(re.findall(r's\.pop\(\);s\.gp\[4\]\+=(\d+)u;return;', code))
        assert len(returns) == 1, child
        lines.append(f'static void run_{child}(WorldState &s) {{service(s,0x{child},{returns.pop()});}}')
    for name in rules.PINS:
        original = bindings.body(unit, name)[0]
        first, last, marker, _ = bindings.markers(name)
        replay = installed.split(first, 1)[1].split(last, 1)[0]
        native = bindings.body(installed, name, complete_cfg=True)[0]
        assert marker in native and all(native.count(f'L{pc}:') == 1 for pc in rules.RESUME[name])
        if name == '171440':
            assert 'v.required(pc,target,false)' in native and 'run_3bca0(' not in native
        lines.extend(['namespace original {', original, '}', 'namespace native {', replay, native, '}'])
    for ns in ('original', 'native'):
        lines.append(f'namespace {ns} {{ void run(WorldState &s,Word entry) {{switch(entry) {{')
        for name in rules.PINS:
            lines.append(f'case 0x{name}:return run_{name}(s);')
        lines.append('default:throw std::logic_error("unbound prediction owner");}}}')
    continuations = sorted(set().union(*rules.RESUME.values()))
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
    paths = [UNIT, ROOT / 'src' / LOGIC, TEST, Path(__file__), Path(rules.__file__), Path(oracle.__file__),
             ROOT / 'src/physics/runtime/native_tu15_frame_player_boundary.hpp',
             ROOT / 'src/physics/runtime/native_tu15_frame_animation_boundary.hpp',
             ROOT / 'src/physics/runtime/native_tu15_object_tick.hpp',
             ROOT / 'tools/validate_native_frame_multiplayer_tick.py']

    def hashes():
        return {str(path.relative_to(ROOT)): digest(path.read_bytes()) for path in paths}

    inputs = hashes()
    sites = {}
    source = fixture(image, sites, args.specialized)
    report = dict(inputs=inputs, xbe=oracle.IMAGE_SHA256, code=CODE, calls=sites,
                  fixture=digest(source.encode()), options=vars(args).copy(), runs={})
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as temporary:
        work = Path(temporary)
        (work / 'prediction_fixture.inc').write_text(source)
        binary = work / 'prediction'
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
                current[f'HALO2_{mode.upper()}_FRAME_PREDICTION'] = '1'
            run = subprocess.run([binary, str(args.cases), mode], env=current, cwd=work,
                                 text=True, stdout=subprocess.PIPE, check=True)
            print(mode, run.stdout.strip())
            report['runs'][mode] = json.loads(run.stdout)
        if args.negative_control:
            changed = work / LOGIC
            changed.parent.mkdir(parents=True)
            logic = (ROOT / 'src' / LOGIC).read_text()
            assert logic.count('write(0x171585, slot(15), 1, 1);') == 1
            changed.write_text(logic.replace('write(0x171585, slot(15), 1, 1);', 'write(0x171585, slot(15), 0, 1);'))
            subprocess.run(command, cwd=work, check=True)
            run = subprocess.run([binary, '1', 'native'], env=env, cwd=work, text=True,
                                 stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            assert run.returncode == 1 and 'mismatch' in run.stderr, run.stderr[:500]
            report['negative_control'] = run.stderr[:500]
            print('Incorrect intermediate success store rejected')
    assert hashes() == inputs, 'A validation input changed while running'
    if args.summary:
        args.summary.parent.mkdir(parents=True, exist_ok=True)
        args.summary.write_text(json.dumps(report, indent=2, default=str) + '\n')


if __name__ == '__main__':
    main()
