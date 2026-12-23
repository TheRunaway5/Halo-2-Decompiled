#!/usr/bin/env python3
"""Compare the installed multiplayer tick against authenticated TU1.5 bodies."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

from native_frame_misc_replacements import body
import native_frame_multiplayer_tick as tick
from native_model_marker_lookup_replacements import function
import native_tu15_sse_test_oracle as oracle
import specialize_native_operands as specialize

ROOT = Path(__file__).resolve().parents[1]
UNIT = ROOT / 'src/gameplay/multiplayer/source_multiplayer_engines_tu15_generated.cpp'
LOGIC = Path('gameplay/multiplayer/native_tu15_frame_multiplayer_tick.hpp')
TEST = ROOT / 'tests/native_tu15_frame_multiplayer_tick_tests.cpp'
CODE = {
    '15eba0': (0x15ef95, '43cbe46944da5d31b487c5ef8562f76197b48ce8fc779fea31a410efbfe517e7'),
    '15e540': (0x15e863, '373323373f5f6ac79d089ea26feaf22207f91dede69c4f6477f71dccef08ca41'),
    '15ea50': (0x15eb96, 'd376914ce92b32cdbe65486bafa9c968767d92c40207485c9e6fa9a326ef898b'),
    '1649b0': (0x164aab, '086f50e6f217efad1ce93c65c8b61d93df2d08348bb62290d52afc5586278380'),
    '15e440': (0x15e4ac, 'a3cb8225db7415f7b8f18f2e069e386d2375cc424c480729040ede50c7c5e7f6'),
    '1654b0': (0x165585, '5b6d3439674ef1e709fddd1c502c1f273139058f3ec506faec701698f1e7f9a5'),
    '161720': (0x161798, '63da83d6d642753b00ce7173adaf80cc09a31f40193ca47b23c881a95a8ee6a6'),
    '15dc90': (0x15dd0b, '4a080d800134fdab6e432d54a8fbf389d8d9c455f822ddc376d1a815a099d193'),
    '2489f0': (0x248a6a, 'dd8837c35482c0a208ad6e5673903d6f27261513772db63d541ddca142a50f6d'),
    '2482f0': (0x24838d, 'f5217eaf9f46a74212036968fa6a3cc2c153987d444178f8856cd89b342a0807'),
}
SCALARS = {'15eba0': 7, '15e540': 5, '15ea50': 2, '1649b0': 3, '1654b0': 1, '15dc90': 1}
CONSTANTS = {
    0x46a0cc: '0000003f', 0x46a0d0: '0000803f', 0x46a0e4: '00004040', 0x449fd4: '0000c03f',
    0x46a130: '0000803e', 0x46a81c: '00007043', 0x445b20: '00010038', 0x44a8a0: '9a99193e',
    0x46a26c: '00008043',
}
GATES = {
    '15eba0': 'source_observe_gameplay_fade_tu15(s.memory,0u,s.save());',
    '15e540': 'source_observe_player_scoreboard_gate_tu15(s.memory,s.save());',
}


def digest(data):
    return hashlib.sha256(data).hexdigest()


def arithmetic(body, image, sites, count):
    # Independent SSE oracle. Preserve and authenticate the destination
    # register for two-NaN operands even under a commutative optimizer.
    def ordered(m):
        head, pc, dest, op, operand = m.groups()
        expected = bytes.fromhex({'add': 'f30f58', 'sub': 'f30f5c', 'mul': 'f30f59', 'div': 'f30f5e'}[op])
        code = image.read(int(pc, 16), 4)
        assert code[:3] == expected and (code[3] >> 3) & 7 == int(dest)
        if operand.startswith('s.xmm'):
            assert code[3] == 0xc0 | (int(dest) << 3) | int(operand[6])
        else:
            assert code[3] < 0xc0
        sites[pc] = code.hex()
        return (head + '{const auto operand=' + operand + '; asm volatile("' + op +
                'ss %1,%0":"+x"(s.xmm[' + dest + ']):"x"(operand):"memory");}')
    result, n = re.subn(r'(instruction\(0x([0-9a-f]+)u\);\} )s\.xmm\[(\d)\]=_mm_(mul|add|sub|div)_ss'
                        r'\(s\.xmm\[\3\],([^\n]+)\);', ordered, body)
    assert n == count
    return result


def fixture(image, sites):
    constants = []
    for address, hex_data in CONSTANTS.items():
        data = image.read(address, 4)
        assert data == bytes.fromhex(hex_data)
        constants.append(f'{{0x{address:x},0x{int.from_bytes(data, "little"):x}}}')
    unit = UNIT.read_text()
    assert digest(unit.encode()) == tick.CANONICAL
    installed, receipt = specialize.specialize(unit)
    assert installed.count(tick.INCLUDE) == 1
    lines = ['constexpr Word constants[][2]{' + ','.join(constants) + '};',
             function(unit, 'sign_extend'), function(unit, 'native_single_spill')]
    for child in sorted(set().union(*tick.DIRECT.values())):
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
        assert native.count(tick.bridge(name)) == 1
        assert all(native.count(f'L{pc}:') == 1 for pc in tick.RETURNS[name])
        if name in GATES:
            # The observer and its preceding native prefix already own their
            # respective phases. Compare from the live post-observer frame.
            gate = GATES[name]
            assert native.count(gate) == original.count(gate) == 1
            assert native.index(gate) < native.index(tick.bridge(name))
            opening = f'static void run_{name}(WorldState &s) {{\n'
            original = opening + original[original.index(gate) + len(gate):]
            native = opening + native[native.index(tick.bridge(name)):]
            if name == '15eba0':
                assert 'source_observe_player_status_phase_tu15(s.memory,s.save());' in body(installed, name)[0]
                for ns, code in (('original', original), ('native', native)):
                    end_only = 'static void run_15ef91(WorldState &s) {\n' + code.split('L15ef91: ', 1)[1]
                    lines.extend([f'namespace {ns} {{', end_only, '}'])
        original = arithmetic(original, image, sites, SCALARS.get(name, 0))
        lines.extend(['namespace original {', original, '}', 'namespace native {', native, '}'])
    for ns in ('original', 'native'):
        lines.append(f'namespace {ns} {{ void run(WorldState &s,Word entry) {{switch(entry) {{')
        for name in (*CODE, '15ef91'):
            lines.append(f'case 0x{name}:return run_{name}(s);')
        lines.append('default:throw std::logic_error("unbound multiplayer tick owner");}}}')
    continuations = sorted(set().union(*tick.RETURNS.values()))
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
    paths = [UNIT, ROOT / 'src' / LOGIC, TEST, Path(__file__), Path(tick.__file__), Path(oracle.__file__),
             ROOT / 'src/physics/runtime/native_tu15_frame_player_boundary.hpp',
             ROOT / 'src/physics/runtime/native_tu15_frame_animation_boundary.hpp',
             ROOT / 'src/physics/runtime/native_tu15_object_tick.hpp']

    def hashes():
        return {str(path.relative_to(ROOT)): digest(path.read_bytes()) for path in paths}

    inputs = hashes()
    sites = {}
    source = fixture(image, sites)
    report = dict(inputs=inputs, xbe=oracle.IMAGE_SHA256, code=CODE, arithmetic=sites,
                  fixture=digest(source.encode()), options=vars(args).copy(), runs={})
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as temporary:
        work = Path(temporary)
        (work / 'multiplayer_tick_fixture.inc').write_text(source)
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
                current[f'HALO2_{mode.upper()}_FRAME_MULTIPLAYER_TICK'] = '1'
            run = subprocess.run([binary, str(args.cases), mode], env=current, cwd=work,
                                 text=True, stdout=subprocess.PIPE, check=True)
            print(mode, run.stdout.strip())
            report['runs'][mode] = json.loads(run.stdout)
        if args.negative_control:
            changed = work / LOGIC
            changed.parent.mkdir(parents=True)
            logic = (ROOT / 'src' / LOGIC).read_text()
            assert logic.count('0x15ef49, fade_value(),') == 1
            changed.write_text(logic.replace('0x15ef49, fade_value(),', '0x15ef49, fade_value() + 4,'))
            subprocess.run(command, cwd=work, check=True)
            run = subprocess.run([binary, '1', 'native'], env=env, cwd=work, text=True,
                                 stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            assert run.returncode == 1 and 'mismatch' in run.stderr, run.stderr[:500]
            report['negative_control'] = run.stderr[:500]
            print('Incorrect local fade destination rejected')
    assert hashes() == inputs, 'A validation input changed while running'
    if args.summary:
        args.summary.parent.mkdir(parents=True, exist_ok=True)
        args.summary.write_text(json.dumps(report, indent=2, default=str) + '\n')


if __name__ == '__main__':
    main()
