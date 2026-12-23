#!/usr/bin/env python3
"""Differential of three authenticated TU1.5 player command owners."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_frame_misc_replacements as bindings
import native_frame_player_commands as commands
from native_model_marker_lookup_replacements import function
import native_tu15_sse_test_oracle as oracle

ROOT = Path(__file__).resolve().parents[1]
UNITS = {
    '153f20': ROOT / 'src/gameplay/units/source_combat_action_tu15_generated.cpp',
    '1503d0': ROOT / 'src/gameplay/multiplayer/source_multiplayer_engines_tu15_generated.cpp',
    '1522e0': ROOT / 'src/physics/physics_live_support_tu15_generated.cpp',
}
LOGIC = Path('physics/runtime/native_tu15_frame_player_commands.hpp')
HEADERS = [LOGIC.with_name(f'native_tu15_frame_player_{name}.hpp')
           for name in ('commands', 'phase', 'vehicle', 'boundary')]
BSP = ROOT / 'src/campaign/native_campaign_bsp_player_reset_tu15.cpp'
TEST = ROOT / 'tests/native_tu15_frame_player_commands_tests.cpp'
CODE = {
    '153f20': (425, '6ef44dcb5eb48986215ea2e512fc94836cf4dd39374c842170d304128e006ef8'),
    '1503d0': (1287, '1b3c1e963d2cbd5129ad975865186b357aef2df73f1ae7ea5bb7f209070aa83f'),
    '1522e0': (2687, 'f009d19f6f860727a7c086c0ebae8f8dbac35829c1989f2a5979f2e485c3091a'),
}
CONSTANTS = {
    0x46a0cc: '0000003f', 0x46a0d0: '0000803f', 0x46a0e4: '00004040', 0x46a100: '0000a040',
    0x46a164: '35fa8e3c', 0x46a16c: 'cdcc4c3e', 0x46a174: 'abaaaa3e', 0x46a17c: '8988083d',
    0x46a190: 'cdcc8c3f', 0x46ab78: '35fa8ebc', 0x46ab7c: '285c4f3f',
}
CAMPAIGN = ('if(halo2::native_campaign_bsp_trigger_detail::scan(s,[](auto &v){'
            'dispatch(v,0x11eba0u,0x1507deu,false);}))goto L150829;\n')


def digest(data):
    return hashlib.sha256(data).hexdigest()


def arithmetic(body, image, sites, count):
    # Independent SSE oracle. Preserve and authenticate the destination
    # register for two-NaN operands even under a commutative optimizer.
    def ordered(m):
        head, pc, dest, op, operand = m.groups()
        expected = bytes.fromhex({'add': 'f30f58', 'sub': 'f30f5c', 'mul': 'f30f59'}[op])
        code = image.read(int(pc, 16), 4)
        assert code[:3] == expected and (code[3] >> 3) & 7 == int(dest)
        if operand.startswith('s.xmm'):
            assert code[3] == 0xc0 | (int(dest) << 3) | int(operand[6])
        else:
            assert code[3] < 0xc0
        sites[pc] = code.hex()
        return (head + '{const auto operand=' + operand + '; asm volatile("' + op +
                'ss %1,%0":"+x"(s.xmm[' + dest + ']):"x"(operand):"memory");}')
    result, n = re.subn(r'(instruction\(0x([0-9a-f]+)u\);\} )s\.xmm\[(\d)\]=_mm_(mul|add|sub)_ss'
                        r'\(s\.xmm\[\3\],([^\n]+)\);', ordered, body)
    assert n == count
    return result


def fixture(image, sites, specialized):
    constants = []
    for address, hex_data in CONSTANTS.items():
        data = image.read(address, 4)
        assert data == bytes.fromhex(hex_data)
        constants.append(f'{{0x{address:x},0x{int.from_bytes(data, "little"):x}}}')
    lines = ['constexpr Word constants[][2]{' + ','.join(constants) + '};']
    for name, path in UNITS.items():
        size, expected = CODE[name]
        assert digest(image.read(int(name, 16), size)) == expected
        unit = path.read_text()
        owner = commands.owners()[name]
        assert bindings.OWNERS[name] == owner and name in bindings.BOUND and bindings.admitted(unit, name)
        assert not bindings.admitted(unit.replace(f'instruction(0x{name}u);', 'instruction(0u);'), name)
        original = bindings.body(unit, name)[0]
        assert bindings.digest(bindings.body(unit, name)) == owner['pin']
        original = arithmetic(original, image, sites, sum(commands.SCALAR[name]))
        if specialized:
            import specialize_native_operands
            installed, receipt = specialize_native_operands.specialize(unit)
            assert name in receipt['native_spatial_owners']
        else:
            installed, names = bindings.install(unit, unit, [name])
            assert names == [name]
        first, last, marker, _ = bindings.markers(name)
        replay = installed.split(first, 1)[1].split(last, 1)[0]
        native = bindings.body(installed, name, complete_cfg=True)[0]
        assert marker in native and all(f'L{site}:' in native for site in commands.RESUME[name])
        if name == '1503d0':
            # The campaign queue service is pre-existing, installed after
            # the common frame installer. Retain the exact same service on
            # both sides, also for the optional standalone installer check.
            original = original.replace('L150732: ', 'L150732: ' + CAMPAIGN)
            if not specialized:
                native = native.replace('L150732: ', 'L150732: ' + CAMPAIGN)
            assert native.count(CAMPAIGN) == original.count(CAMPAIGN) == 1
        lines.append(f'namespace source_{name} {{')
        lines.append(function(unit, 'sign_extend'))
        if name == '153f20':
            lines.append(function(unit, 'selected'))
        if name == '1522e0':
            lines.append(function(unit, 'native_fpatan'))
        for child in owner['direct']:
            returns = set(re.findall(r's\.pop\(\);s\.gp\[4\]\+=(\d+)u;return;', bindings.body(unit, child)[0]))
            assert len(returns) == 1, child
            lines.append(f'static void run_{child}(WorldState &s) {{service(s,0x{child},0,{returns.pop()});}}')
        lines.extend(['namespace original {', original, '}', 'namespace native {', replay, native, '}', '}'])
    for ns in ('original', 'native'):
        lines.append(f'namespace {ns} {{ void run(WorldState &s,Word entry) {{switch(entry) {{')
        for name in UNITS:
            lines.append(f'case 0x{name}:return source_{name}::{ns}::run_{name}(s);')
        lines.append('default:throw std::logic_error("unbound player owner");}}}')
    continuations = sorted(set().union(*commands.RESUME.values()) - {'150829'})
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
    paths = [*UNITS.values(), BSP, BSP.with_name('native_campaign_bsp_trigger_tu15.hpp'), TEST,
             *(ROOT / 'src' / name for name in HEADERS), Path(__file__), Path(commands.__file__),
             Path(bindings.__file__), Path(oracle.__file__)]
    def hashes():
        return {str(path.relative_to(ROOT)): digest(path.read_bytes()) for path in paths}

    inputs = hashes()
    sites = {}
    source = fixture(image, sites, args.specialized)
    report = dict(inputs=inputs, xbe=oracle.IMAGE_SHA256, code=CODE, arithmetic=sites,
                  fixture=digest(source.encode()), options=vars(args).copy(), runs={})
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as temporary:
        work = Path(temporary)
        (work / 'player_fixture.inc').write_text(source)
        binary = work / 'player'
        flags = ['-O1', '-g0', '-fsanitize=address,undefined', '-fno-sanitize-recover=all'] if args.sanitize else ['-O2']
        command = [args.compiler, '-std=c++20', '-ffp-contract=off', '-fno-fast-math', *flags,
                   '-I', str(work), '-I', str(ROOT / 'src'), '-I', str(ROOT / 'include'), str(TEST), str(BSP),
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-o', str(binary)]
        report['compiler'] = [part.replace(str(work), '$SCRATCH') for part in command]
        subprocess.run(command, cwd=work, check=True)
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
        for mode in ('native', 'verify', 'reference'):
            current = env.copy()
            if mode != 'native':
                current[f'HALO2_{mode.upper()}_FRAME_PLAYER_COMMANDS'] = '1'
            run = subprocess.run([binary, str(args.cases), mode], env=current, cwd=work,
                                 text=True, stdout=subprocess.PIPE, check=True)
            print(mode, run.stdout.strip())
            report['runs'][mode] = json.loads(run.stdout)
        if args.negative_control:
            changed = work / LOGIC
            changed.parent.mkdir(parents=True)
            logic = (ROOT / 'src' / LOGIC).read_text()
            assert logic.count('0x152814, slot(0x44), 0x1b') == 1
            changed.write_text(logic.replace('0x152814, slot(0x44), 0x1b', '0x152814, slot(0x44), 0x1a'))
            subprocess.run(command, cwd=work, check=True)
            run = subprocess.run([binary, '1', 'native'], env=env, cwd=work, text=True,
                                 stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            assert run.returncode == 1 and 'mismatch' in run.stderr, run.stderr[:500]
            report['negative_control'] = run.stderr[:500]
            print('Incorrect player request operation rejected')
    assert hashes() == inputs, 'A validation input changed while running'
    if args.summary:
        args.summary.parent.mkdir(parents=True, exist_ok=True)
        args.summary.write_text(json.dumps(report, indent=2, default=str) + '\n')


if __name__ == '__main__':
    main()
