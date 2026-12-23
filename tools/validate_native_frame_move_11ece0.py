#!/usr/bin/env python3
"""Compare the live TU1.5 movement trigger chain with authenticated bodies."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_frame_misc_replacements as bindings
import native_frame_move_11ece0 as movement
import native_tu15_sse_test_oracle as oracle

ROOT = Path(__file__).resolve().parents[1]
LIVE = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
AI = ROOT / 'src/campaign/ai/source_ai_frame_tu15_generated.cpp'
HEADER = Path('physics/runtime/native_tu15_move_11ece0.hpp')
LOGIC = HEADER.with_name('native_tu15_move_11ece0_systems.hpp')
TEST = ROOT / 'tests/native_tu15_move_11ece0_tests.cpp'
CODE = {
    '1f47e0': (109, '5d70136d560d17490da33f1668864d1d539ddb278604a1ea6ad4774a030d74d7'),
    '11ece0': (55, '69204d0c6cd4d39ea7d8630f2c080382d930f0add2f58e98746215f3e5130bb9'),
    '11eba0': (318, '50b736f92254bcd0a3cb1af4ce4c4aad14a0b3978658090a3891cce5a5391f12'),
    '11eab0': (232, '42bb28419bba7a577b27494f6c51472be69756fdcfdd79dac7bfddd1a6e7187f'),
    '1708f0': (58, '62dd953a5dd01313bcbdf72f321ad467c1b7c4f5e4311d8c2d60f5f4d1c81896'),
    '144bf0': (178, '70cf324ebfbc402707aea406b727572e20f05ce229f897701a817af46691878a'),
    '145560': (273, '3f83cab8ed77025312ffbb1c425a0c5907affa8c5be1f7f771e594601e251686'),
}
PINS = {
    '1f47e0': '1e98e8d1a175b81676c0631079e95ea7f04f1c25613fcda8e03ba6ad5285023d',
    '1708f0': '135fa15e9f428ac4df0a04545eac74aecc915a476eadc2f20c7092dcc957b086',
    '144bf0': '244fbf0745b9bf9473779613c51c4ded38f292861e31bd47c627af10ba257364',
    '145560': '3ce39c1046f43fec27fe7f65c35755ca56024dcdae65bdebd4ec4e2377171b62',
}


def digest(data):
    return hashlib.sha256(data).hexdigest()


def basis_memory(source, image, sites):
    """Check the six MULSS register/memory pairs, including zero displacements."""
    def operand(match):
        pc, lane, displacement, base = match.groups()
        offset = int(displacement, 16)
        assert pc not in sites and offset in (0, 4)
        modrm = (0x40 if offset else 0) + int(lane) * 8 + int(base)
        encoded = b'\xf3\x0f\x59' + bytes([modrm]) + (bytes([offset]) if offset else b'')
        assert image.read(int(pc, 16), len(encoded)) == encoded
        sites[pc] = encoded.hex()
        return (match[0].split(' s.xmm', 1)[0] +
                f' {{const auto operand=r(s.memory,s.gp[{base}]+{offset},4);'
                f' asm volatile("mulss %1,%0":"+x"(s.xmm[{lane}]):"m"(operand));}}')

    # The 144BF0 body is provided by the selected AI frame unit.
    source = re.sub(r'selected\((0x[a-f0-9]+u),s\.image\)', r'\1', source)
    source, count = re.subn(
        r'instruction\(0x([0-9a-f]+)u\);\} s\.xmm\[(\d)\]=_mm_mul_ss'
        r'\(s\.xmm\[\2\],_mm_set_ss\(f\(r\(s\.memory,\((0x[a-f0-9]+)u\+s\.gp\[(\d)\]\),4\)\)\)\);',
        operand, source)
    assert count == 6 and 'selected(' not in source
    return source


def fixture(image, sites, specialized):
    live = LIVE.read_text()
    ai = AI.read_text()
    for name, (size, expected) in CODE.items():
        assert digest(image.read(int(name, 16), size)) == expected, name
    assert image.read(0x46a0d0, 4) == bytes.fromhex('0000803f')
    canonical = {}
    owners = movement.owners()
    for name in CODE:
        found = bindings.body(ai if name == '144bf0' else live, name)
        assert bindings.digest(found) == (owners[name]['pin'] if name in owners else PINS[name])
        canonical[name] = found[0]
    for name, owner in owners.items():
        assert bindings.OWNERS[name] == owner and name in bindings.BOUND
        assert bindings.admitted(live, name)
        # Changed CFG, missing direct child or a newly local dispatch target
        # must not silently inherit this binding.
        assert not bindings.admitted(live.replace(canonical[name], canonical[name].replace('{', '{ ', 1)), name)
        for child in owner['direct']:
            assert not bindings.admitted(live.replace(canonical[child], ''), name)
        for child in owner['dispatched']:
            assert not bindings.admitted(live + '\n' + canonical[child], name)
    if specialized:
        import specialize_native_operands
        installed, _ = specialize_native_operands.specialize(live)
    else:
        installed, names = bindings.install(live, live, list(owners))
        assert names == list(owners)

    # Genuine lookup, basis and composition services, shared by both runs.
    # The independent comparison uses the Xbox bytes themselves for the
    # register/register instructions whose operands a compiler could exchange.
    canonical['11eba0'] = oracle.original_arithmetic(canonical['11eba0'], image, sites, 18)
    canonical['145560'] = oracle.original_arithmetic(canonical['145560'], image, sites, 23)
    canonical['144bf0'] = basis_memory(canonical['144bf0'], image, sites)
    lines = [live[live.index('__m128 native_load_half('):live.index('long double native_fpatan(')],
             live[live.index('std::uint32_t sign_extend('):live.index('std::uint32_t selected(')]]
    for name in ('1708f0', '145560', '144bf0'):
        lines.append(canonical[name].replace('void run_', 'void service_', 1))
    for name, pc in (('1708f0', '11eb30'), ('145560', '11eb6d')):
        lines.append(f'static void run_{name}(WorldState &s) {{call(s,0x{name},0x{pc},service_{name});}}')
    lines.append('static void dispatch(WorldState &s,Word dest,Word pc,bool tail) {'
                 'if (dest!=0x144bf0 || tail) throw std::logic_error("wrong basis dispatch");'
                 'call(s,dest,pc,service_144bf0);}')

    for namespace in ('original', 'native'):
        lines.append(f'namespace {namespace} {{')
        for name, pc in (('11eab0', '11ebb0'), ('11eba0', '11ed05'), ('11ece0', '1f4840')):
            text = canonical[name]
            if namespace == 'native':
                first, last, marker, _ = bindings.markers(name)
                lines.append(installed.split(first, 1)[1].split(last, 1)[0])
                text = bindings.body(installed, name)[0]
                assert marker in text and all(f'L{site}:' in text for site in movement.RESUME[name])
            lines.append(text.replace('void run_', 'void body_', 1))
            lines.append(f'static void run_{name}(WorldState &s) {{call(s,0x{name},0x{pc},body_{name});}}')
        lines.append(canonical['1f47e0'] if namespace == 'original' else
                     'static void run_1f47e0(WorldState &s) {'
                     'halo2::native_live_object::Update<WorldState>{{s}}.movement_event(run_11ece0);}')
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
    parser.add_argument('--specialized', action='store_true', help='Extract the full production installer output')
    parser.add_argument('--negative-control', action='store_true')
    parser.add_argument('--summary', type=Path)
    args = parser.parse_args()
    image = oracle.authenticated_image(args.xbe)
    paths = [LIVE, AI, ROOT / 'src' / HEADER, ROOT / 'src' / LOGIC, TEST, Path(__file__),
             Path(movement.__file__), Path(bindings.__file__), Path(oracle.__file__)]
    def hashes():
        return {str(path.relative_to(ROOT)): digest(path.read_bytes()) for path in paths}

    inputs = hashes()
    sites = {}
    source = fixture(image, sites, args.specialized)
    report = dict(inputs=inputs, xbe=oracle.IMAGE_SHA256, code=CODE, arithmetic=sites,
                  fixture=digest(source.encode()), options=vars(args).copy(), runs={})
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as temporary:
        work = Path(temporary)
        (work / 'movement_fixture.inc').write_text(source)
        binary = work / 'movement'
        flags = ['-O1', '-g0', '-fsanitize=address,undefined', '-fno-sanitize-recover=all'] if args.sanitize else ['-O2']
        command = [args.compiler, '-std=c++20', '-ffp-contract=off', '-fno-fast-math', *flags,
                   '-I', str(work), '-I', str(ROOT / 'src'), '-I', str(ROOT / 'include'), str(TEST), '-o', str(binary)]
        report['compiler'] = [part.replace(str(work), '$SCRATCH') for part in command]
        subprocess.run(command, cwd=work, check=True)
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
        for mode in ('native', 'verify', 'reference'):
            current = env.copy()
            if mode != 'native':
                current[f'HALO2_{mode.upper()}_MOVE_11ECE0'] = '1'
            run = subprocess.run([binary, str(args.cases), mode], env=current, cwd=work,
                                 text=True, stdout=subprocess.PIPE, check=True)
            print(mode, run.stdout.strip())
            report['runs'][mode] = json.loads(run.stdout)
        if args.negative_control:
            changed = work / LOGIC
            changed.parent.mkdir(parents=True)
            logic = (ROOT / 'src' / LOGIC).read_text()
            assert logic.count('compare.above(up, 0)') == 1
            changed.write_text(logic.replace('compare.above(up, 0)', 'compare.above(0, up)'))
            subprocess.run(command, cwd=work, check=True)
            run = subprocess.run([binary, '1', 'native'], env=env, cwd=work, text=True,
                                 stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            assert run.returncode == 1 and 'mismatch' in run.stderr, run.stderr[:500]
            report['negative_control'] = run.stderr[:500]
            print('Reversed upper-axis comparison rejected')
    assert hashes() == inputs, 'A validation input changed while running'
    if args.summary:
        args.summary.parent.mkdir(parents=True, exist_ok=True)
        args.summary.write_text(json.dumps(report, indent=2, default=str) + '\n')


if __name__ == '__main__':
    main()
