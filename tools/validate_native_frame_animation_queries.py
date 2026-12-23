#!/usr/bin/env python3
"""Compare the live TU1.5 animation queries with authenticated bodies."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_frame_misc_replacements as bindings
import native_frame_animation_queries as queries
import validate_native_frame_animation as parent
import native_tu15_sse_test_oracle as oracle

ROOT, LIVE, SYMBOLS, BOUNDARY = parent.ROOT, parent.LIVE, parent.SYMBOLS, parent.BOUNDARY
HEADER = Path('physics/runtime/native_tu15_frame_animation_queries.hpp')
LOGIC = HEADER.with_name('native_tu15_frame_animation_queries_systems.hpp')
TEST = ROOT / 'tests/native_tu15_frame_animation_queries_tests.cpp'
CODE = {
    **parent.CODE,
    '1d5050': (720, '23fef0b0f5ea82ddf727fa2a02c156866697375b4302c2b99c747e4b96fc25d9',
               queries.owners()['1d5050']['pin']),
    '1e58e0': (358, 'fb38a4b4f27ca56f80a7f1faa276460361cdc5245af3d1b74d31c27f27031724',
               queries.owners()['1e58e0']['pin']),
    '1e3090': (51, '8587b2098ece8a510538092ccac73cff2f1ec076c11ee37f3ab44db5da5c33d1',
               '32c47388e28bca686bbd659eece7509af64f80ac367399b75550a55260c08031'),
    '1e3270': (46, 'ce3dc0f0c66d3300331d1593916ebecffb88f330b710b95a1ccb0efd1e4c7220',
               'f6b01064f2d4cb9c3834d0ea5e524631e495f2663406f207a079a382aa47fa62'),
    '1e5880': (88, '59849d08588aa0fd29e12f1a8cbb6a8f6f79481c737f0a5bf3e9d71753ab7b2f',
               'cdb39432f8cb3f2e12003f1dd0eb464297fed3aecb9ac7d8b166bbb9a710d52d'),
}
digest = parent.digest


def fixture(image, sites, specialized):
    live = LIVE.read_text()
    canonical = {}
    for name, (size, expected, pin) in CODE.items():
        assert digest(image.read(int(name, 16), size)) == expected, name
        found = bindings.body(live, name)
        assert bindings.digest(found) == pin, name
        canonical[name] = found[0]
    for pc, data in ((0x46a0d0, '0000803f'), (0x46a0e8, '0000000017b7d138'), (0x46a20c, '0000f041'),
                     (0x46a0c8, '0000804f'), (0x46a160, '80008037'), (0x46a184, '8e06803f72f97f3f'),
                     (0x46a234, 'cdcc0c3f'),
                     (0x47c1b4, '010100001400000a2105000a150000092205000916000009230500091700000a2405000a')):
        assert image.read(pc, len(data) // 2) == bytes.fromhex(data)
    owners = {**queries.owners(), **parent.animation.owners()}
    for name, owner in owners.items():
        assert bindings.OWNERS[name] == owner and name in bindings.BOUND and bindings.admitted(live, name)
        assert not bindings.admitted(live.replace(canonical[name], canonical[name].replace('{', '{ ', 1)), name)
        if name != parent.NAME:
            for child in owner['direct']:
                assert not bindings.admitted(live.replace(bindings.body(live, child)[0], ''), name)
    if specialized:
        import specialize_native_operands
        installed, _ = specialize_native_operands.specialize(live)
    else:
        installed, names = bindings.install(live, live, list(owners))
        assert set(names) == set(owners)

    # Memory-source ADDSS/MULSS retain their original left operand even
    # for distinct quiet NaNs. The independent oracle uses actual opcodes.
    for name, site, op, address, encoded in (
        ('1d5050', '1d507d', 'add', '0x46a0ecu', 'f30f5805eca04600'),
        ('1d5050', '1d50a5', 'mul', '0x46a184u', 'f30f590584a14600'),
        ('1d5320', '1d5645', 'mul', '0x4cu+s.gp[4]', 'f30f5944244c'),
    ):
        assert image.read(int(site, 16), len(encoded) // 2) == bytes.fromhex(encoded)
        sites[site] = encoded
        expr = f's.xmm[0]=_mm_{op}_ss(s.xmm[0],_mm_set_ss(f(r(s.memory,({address}),4))));'
        assert canonical[name].count(f'0x{site}u);}} ' + expr) == 1
        canonical[name] = canonical[name].replace(
            expr, f'{{const auto x=r(s.memory,{address},4); asm volatile("{op}ss %1,%0":"+x"(s.xmm[0]):"m"(x));}}')

    lines = [live[live.index('std::uint32_t sign_extend('):live.index('std::uint32_t selected(')]]
    for name, body in canonical.items():
        if name in owners or name == '1d36c0':
            continue
        if name in ('1e3150', '1e3270', 'b8780'):
            body, count = re.subn(r'^ +if\(halo2::native_[^\n]+::bridge\([^\n]+return;\n', '', body, flags=re.M)
            assert count == 1
        lines.append(body.replace('run_', 'service_'))
    direct = {target for o in owners.values() for target in o['direct']}
    for name in sorted(direct - owners.keys() - {'1d36c0'}):
        lines.append(f'static void run_{name}(WorldState &s) {{call(s,0x{name},service_{name});}}')

    for namespace in ('original', 'native'):
        lines.append(f'namespace {namespace} {{')
        # The actual 1D36C0 caller reaches both managers via 1D3660.
        for name in ('1e58e0', '1d3660', '1d4f80', '1d5050', '1d36c0', '1d5320'):
            body = canonical[name]
            if name == '1d36c0':
                body = body.replace('run_1ce720(s)', 'service_1ce720(s)').replace(
                    'run_1ce810(s)', 'service_1ce810(s)')
            elif namespace == 'native':
                first, last, marker, _ = bindings.markers(name)
                lines.append(installed.split(first, 1)[1].split(last, 1)[0])
                body = bindings.body(installed, name, complete_cfg=True)[0]
                assert marker in body
                assert all(f'L{site}:' in body for site in owners[name]['continuations'])
            lines.append(body.replace('void run_', 'void body_', 1))
            if name != parent.NAME:
                lines.append(f'static void run_{name}(WorldState &s) {{call(s,0x{name},body_{name});}}')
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
    paths = [LIVE, SYMBOLS, Path(parent.__file__), Path(parent.animation.__file__),
             ROOT / 'src' / parent.HEADER, ROOT / 'src' / parent.LOGIC, ROOT / 'src' / HEADER, ROOT / 'src' / BOUNDARY,
             ROOT / 'src' / LOGIC, TEST, Path(__file__),
             Path(queries.__file__), Path(bindings.__file__), Path(oracle.__file__)]
    def hashes():
        return {str(path.relative_to(ROOT)): digest(path.read_bytes()) for path in paths}

    inputs = hashes()
    sites = {}
    source = fixture(image, sites, args.specialized)
    report = dict(inputs=inputs, xbe=oracle.IMAGE_SHA256, code=CODE, arithmetic=sites,
                  fixture=digest(source.encode()), options=vars(args).copy(), runs={})
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as temporary:
        work = Path(temporary)
        (work / 'animation_queries_fixture.inc').write_text(source)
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
                current[f'HALO2_{mode.upper()}_FRAME_ANIMATION_QUERIES'] = '1'
            run = subprocess.run([binary, str(args.cases), mode], env=current, cwd=work,
                                 text=True, stdout=subprocess.PIPE, check=True)
            print(mode, run.stdout.strip())
            report['runs'][mode] = json.loads(run.stdout)
        if args.negative_control:
            changed = work / LOGIC
            changed.parent.mkdir(parents=True)
            logic = (ROOT / 'src' / LOGIC).read_text()
            assert logic.count('0x19660d') == 1
            changed.write_text(logic.replace('0x19660d', '0x19660f'))
            subprocess.run(command, cwd=work, check=True)
            run = subprocess.run([binary, '1', 'native'], env=env, cwd=work, text=True,
                                 stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            assert run.returncode == 1 and 'mismatch' in run.stderr, run.stderr[:500]
            report['negative_control'] = run.stderr[:500]
            print('Incorrect variant seed multiplier rejected')
    assert hashes() == inputs, 'A validation input changed while running'
    if args.summary:
        args.summary.parent.mkdir(parents=True, exist_ok=True)
        args.summary.write_text(json.dumps(report, indent=2, default=str) + '\n')


if __name__ == '__main__':
    main()
