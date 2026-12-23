#!/usr/bin/env python3
"""Compare the live TU1.5 animation manager with authenticated bodies."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_frame_misc_replacements as bindings
import native_frame_animation as animation
import native_tu15_sse_test_oracle as oracle

ROOT = Path(__file__).resolve().parents[1]
LIVE = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
SYMBOLS = ROOT / 'src/gameplay/weapons/source_weapon_animation_query_symbols_tu15.cpp'
NAMES = ROOT / 'tests/source_weapon_animation_query_symbols_tu15_tests.cpp'
HEADER = Path('physics/runtime/native_tu15_frame_animation.hpp')
BOUNDARY = HEADER.with_name('native_tu15_frame_animation_boundary.hpp')
LOGIC = HEADER.with_name('native_tu15_frame_animation_systems.hpp')
TEST = ROOT / 'tests/native_tu15_frame_animation_tests.cpp'
NAME = '1d5320'
# Bytes, XBE function digest, canonical translated body digest. Include the
# concrete animation services used on both sides of the differential.
CODE = {
    NAME: (1133, '84867ebbde5f9fea330822a4df54c2fb2d66d16c4c9cb1144c29a8c24ddb5c84',
           animation.owners()[NAME]['pin']),
    '1e3150': (134, '8e214e69474958f83bb59e71f7a763b48fb58b284351b03f75c8a03e7615bb22',
               'c0c68f440b4025f0a20a037699cc62c6c9bf2491633c4b848aff206050e323d1'),
    'b8780': (39, 'e5e45648c7b253a49546f7b9e3ee1771208ec90e46f84a750fad6357ad5c8832',
               '9faeda8bb70b567dab4c5e96a9dcb2fe418ec761e9f9289d434d1092cd42a452'),
    '1d4e50': (172, '656b0aa906451b07007ba2ffc7b22c3d77f76433a2cd760ba85231a2aebea369',
               '319ddb80da2abe94071070b0cfed954fe59f292afb5a73359eb7205a720abcbc'),
    '1ce720': (134, 'fe702435ac6970b1cb4fd106f21a9098ed32d9d649998cfc6f37430f4eabed19',
               '3f2d75fb175e92df944a1c706c82ccd4d7572b9fd23caf9415cb233e2c23daf3'),
    'b8760': (21, '921d3204e805de9bd23d8e293ff32fc430c5ab576bf0c1293084456c1c3fc2e2',
               '43aa328165aaf0fb85c3197fd948f64a2509bc0e09fec9a8287a05c57f497f7e'),
    '1cf5b0': (53, '0da6b9d245894e40211d4436181510ceaa4a3178f7510e3d630f80be0e580d02',
               '6cf96e8d9c9a3f16e1555f93428350c41e8df509a0715d7fe48c536172ea5612'),
    '1ce810': (177, '1360127ac131963a2ff387de6fa47bcf4ae2fd91f04df44e841d279ac7cc25e6',
               '6fe05cd089151bf0e6a97caa320133ab6d410af1cd1ebabfc117e3c70d53788b'),
    '1d3660': (82, 'd757067ad99d75f1011dca4b773a1c4129f8d9422e4390e7d199d5cd845356c4',
               '9b024fe29dd4014857b468f519de9795c3f8eaf4e6af2ead903a2a1e58bf2691'),
    '1d36c0': (124, 'f5b12a3fa09e68deb4718ec52e2263f18b8f082619f8da3e39af1cee73bcbabc',
               'e175f7dbb04d556df3ba2fcd99d7c61bbc63fa983faa46c6af990afbf83ee4d5'),
    '1d4f80': (197, 'ee932884b5f52b1ff370a7ebfc91ded28e74f2eaebdf379abd63730017760dc8',
               '904055fd6146548439158fe66fa75e183db38a8db4527621068cba2cb964db7e'),
}


def digest(data):
    return hashlib.sha256(data).hexdigest()


def fixture(image, sites, specialized):
    live = LIVE.read_text()
    canonical = {}
    for name, (size, expected, pin) in CODE.items():
        assert digest(image.read(int(name, 16), size)) == expected, name
        found = bindings.body(live, name)
        assert bindings.digest(found) == pin, name
        canonical[name] = found[0]
    for pc, data in ((0x46a0d0, '0000803f'), (0x46a0e8, '0000000017b7d138'), (0x46a20c, '0000f041'),
                     (0x47c1b4, '010100001400000a2105000a150000092205000916000009230500091700000a2405000a')):
        assert image.read(pc, len(data) // 2) == bytes.fromhex(data)
    owner = animation.owners()[NAME]
    assert bindings.OWNERS[NAME] == owner and NAME in bindings.BOUND and bindings.admitted(live, NAME)
    assert not bindings.admitted(live.replace(canonical[NAME], canonical[NAME].replace(animation.PROLOGUE, '')), NAME)
    for child in owner['direct']:
        assert not bindings.admitted(live.replace(bindings.body(live, child)[0], ''), NAME)
    assert not bindings.admitted(live + '\nstatic void run_e8d50(WorldState &s) {\n}\n', NAME)
    if specialized:
        import specialize_native_operands
        installed, _ = specialize_native_operands.specialize(live)
    else:
        installed, names = bindings.install(live, live, [NAME])
        assert names == [NAME]

    # Keep operand order and high lanes independent of the compiler's
    # commutative intrinsic lowering. The original reads [esp + 0x4c].
    opcode = image.read(0x1d5645, 6)
    assert opcode.hex() == 'f30f5944244c'
    sites['1d5645'] = opcode.hex()
    mul = 's.xmm[0]=_mm_mul_ss(s.xmm[0],_mm_set_ss(f(r(s.memory,(0x4cu+s.gp[4]),4))));'
    assert canonical[NAME].count('0x1d5645u);} ' + mul) == 1
    original = canonical[NAME].replace(mul, '{const auto x=r(s.memory,s.gp[4]+0x4c,4);'
                                       ' asm volatile("mulss %1,%0":"+x"(s.xmm[0]):"m"(x));}')
    first, last, marker, _ = bindings.markers(NAME)
    replay = installed.split(first, 1)[1].split(last, 1)[0]
    # Operand specialization can insert column-zero braces before later
    # labels. Extract through the authenticated CFG's terminal throw.
    native = bindings.body(installed, NAME, complete_cfg=True)[0]
    assert marker in native and all(f'L{site}:' in native for site in animation.RESUME[NAME])
    assert native.count(animation.PROLOGUE) == 1 and animation.PROLOGUE not in replay
    assert native.index(animation.PROLOGUE) < native.index('native_frame_animation::set_state(')

    names = NAMES.read_text()
    lines = [live[live.index('std::uint32_t sign_extend('):live.index('std::uint32_t selected(')],
             names[names.index('struct ShiftedActivity'):names.index('template<class F>void rejects')],
             'constexpr Word continuations[]{' + ','.join('0x' + h for h in animation.RESUME[NAME]) + '};']
    # Run literal, pinned child bodies, bypassing any pre-existing native
    # lookup bridge. Script only the graph search results and event sinks.
    for name, body in canonical.items():
        if name == NAME:
            continue
        if name in ('1e3150', 'b8780'):
            body, count = re.subn(r'^ +if\(halo2::native_[^\n]+::bridge\([^\n]+return;\n', '', body, flags=re.M)
            assert count == 1
        lines.append(body.replace('run_', 'service_'))
    for name in owner['direct']:
        lines.append(f'static void run_{name}(WorldState &s) {{call(s,0x{name},service_{name});}}')
    lines.extend(['namespace original {', original, '}', 'namespace native {', replay, native, '}'])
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
    paths = [LIVE, SYMBOLS, NAMES, ROOT / 'src' / HEADER, ROOT / 'src' / BOUNDARY,
             ROOT / 'src' / LOGIC, TEST, Path(__file__),
             Path(animation.__file__), Path(bindings.__file__), Path(oracle.__file__)]
    def hashes():
        return {str(path.relative_to(ROOT)): digest(path.read_bytes()) for path in paths}

    inputs = hashes()
    sites = {}
    source = fixture(image, sites, args.specialized)
    report = dict(inputs=inputs, xbe=oracle.IMAGE_SHA256, code=CODE, arithmetic=sites,
                  fixture=digest(source.encode()), options=vars(args).copy(), runs={})
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as temporary:
        work = Path(temporary)
        (work / 'animation_fixture.inc').write_text(source)
        binary = work / 'animation'
        flags = ['-O1', '-g0', '-fsanitize=address,undefined', '-fno-sanitize-recover=all'] if args.sanitize else ['-O2']
        command = [args.compiler, '-std=c++20', '-ffp-contract=off', '-fno-fast-math', *flags,
                   '-I', str(work), '-I', str(ROOT / 'src'), '-I', str(ROOT / 'include'), str(TEST), str(SYMBOLS), '-o', str(binary)]
        report['compiler'] = [part.replace(str(work), '$SCRATCH') for part in command]
        subprocess.run(command, cwd=work, check=True)
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
        for mode in ('native', 'verify', 'reference'):
            current = env.copy()
            if mode != 'native':
                current[f'HALO2_{mode.upper()}_FRAME_ANIMATION'] = '1'
            run = subprocess.run([binary, str(args.cases), mode], env=current, cwd=work,
                                 text=True, stdout=subprocess.PIPE, check=True)
            print(mode, run.stdout.strip())
            report['runs'][mode] = json.loads(run.stdout)
        if args.negative_control:
            changed = work / LOGIC
            changed.parent.mkdir(parents=True)
            logic = (ROOT / 'src' / LOGIC).read_text()
            assert logic.count('keep_keys = 4') == 1
            changed.write_text(logic.replace('keep_keys = 4', 'keep_keys = 8'))
            subprocess.run(command, cwd=work, check=True)
            run = subprocess.run([binary, '1', 'native'], env=env, cwd=work, text=True,
                                 stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            assert run.returncode == 1 and 'mismatch' in run.stderr, run.stderr[:500]
            report['negative_control'] = run.stderr[:500]
            print('Incorrect key publication flag rejected')
    assert hashes() == inputs, 'A validation input changed while running'
    if args.summary:
        args.summary.parent.mkdir(parents=True, exist_ok=True)
        args.summary.write_text(json.dumps(report, indent=2, default=str) + '\n')


if __name__ == '__main__':
    main()
