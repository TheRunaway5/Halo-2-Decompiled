#!/usr/bin/env python3
"""Differential for the TU1.5 lens projection, flare decode and bitmap stage."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_lens_frame_projection as binding
from native_model_marker_lookup_replacements import function
import native_tu15_sse_test_oracle as oracle
import specialize_native_operands as operands

ROOT = Path(__file__).resolve().parents[1]
LENS = ROOT / 'src/rendering/effects/source_lens_draw_tu15_generated.cpp'
QUERY = ROOT / 'src/runtime/source_execution_lens.cpp'
TEST = ROOT / 'tests/native_tu15_lens_frame_projection_tests.cpp'
HEADERS = sorted(LENS.parent.glob('native_tu15_lens_frame_projection*.hpp'))
CODE = {
    '47e90': (299, 'e36c67ecd26df1b1382b3e0a964684c0d65d353ab6259bc0a7f43d1bd43786fd'),
    '2e3d0': (322, 'a489e850a1986b9189aa2871972b122190ec5e77e53b12ff261dd796240e568b'),
    '14540': (160, '517e766503131feb6658b8b105819aa1454e8f840b42b9b4838122237ca2c1e5'),
    '134a50': (119, '7fb2c1780d4f9d128c2108abff5fba4ba0ca12f770ab669454a678c0c3dad692'),
    '47fc0': (58, '4bbe034c699b3140dfed44a9c41488dd6540332c734761ff761ccd0331a440b3'),
    '12310': (77, 'e208fb48d5a8f3c134b043a8123bb75e98f1e6c0e91721410d2c3e2bda7de47b'),
    '12360': (77, '357cc91445c3dd8ef6983ab8a555f8935a72720284567380693abcd4a6e80aca'),
    '14370': (46, 'e90bdea3c40eec00402ae43003f35dff2a828a9d6942f5ee2830b1b1c9eca778'),
    '2f2b0': (790, 'accc31c8dd8698e54a9625b0914a79cba8640c47cbb5c9e3b872b3b6432cbc4d'),
    '13a030': (52, '5a0f066dbbf28d8b8d7356b90953f66dd471f99d2673f8b82a81c5be9284f73a'),
    '14460': (107, 'cb3b2918a6de99fd7a6e3e17e326c4cce06c995dd2201b8b4e4948a7a559412e'),
    '1346c0': (105, '8f024f65ec6e49c83517187d8b86526ca48582e467a980b210b448c689fcf3a4'),
}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def arithmetic(image, source, sites, name):
    if name == '2f2b0':
        return oracle.original_arithmetic(source, image, sites, 54)
    if name != '2e3d0':
        return source
    source = oracle.original_arithmetic(source, image, sites, 5)
    raw = image.read(0x2e491, 8)
    assert raw == bytes.fromhex('f30f590dc4a04600')
    sites['2e491'] = raw.hex()
    line = next(line for line in source.splitlines() if 'instruction(0x2e491u)' in line)
    assert 's.xmm[1]=_mm_mul_ss(s.xmm[1],' in line and 'selected(0x46a0c4u,s.image)' in line
    replacement = (line.split(' s.xmm', 1)[0] + ' {const auto operand=r(s.memory,0x46a0c4u,4);'
                   'asm volatile("mulss %1,%0":"+x"(s.xmm[1]):"m"(operand));}')
    return source.replace(line, replacement)


def fixture(image, sites, required):
    canonical = LENS.read_text()
    for name, (size, digest) in CODE.items():
        assert sha(image.read(int(name, 16), size)) == digest, name
    for pc, value in ((0x46a148, '00007f43'), (0x46a268, '8180003c'), (0x46a0c4, '8180803b'),
                      (0x46a4b8, '83f9a23e'), (0x46a0d0, '0000803f'),
                      (0x2f5c8, 'baf50200ccf20200e2f30200fef302000af50200')):
        raw = bytes.fromhex(value)
        assert image.read(pc, len(raw)) == raw, hex(pc)

    prepared, receipt = operands.specialize(canonical)
    registered = binding.INCLUDE in prepared
    if not registered:
        assert not required, 'The projection installer was not called'
        prepared = binding.install(canonical, prepared)
    assert prepared.count(binding.INCLUDE) == 1
    assert sha(canonical.encode()) == binding.CANONICAL
    for name in binding.OWNERS:
        owner = function(prepared, 'run_' + name)
        assert binding.DETAIL + '::Frame<WorldState>' in owner
    # Compile the actual specialized routes and the original, unbound
    # functions in disjoint namespaces. External resource calls retain the
    # real required-owner ABI. Local lookup and RGB services are genuine.
    lines = [function(canonical, name) for name in ('native_single_spill', 'native_fpatan',
                                                   'selected', 'canonical_branch', 'sign_extend')]
    for space in ('original', 'native'):
        lines.append(f'namespace {space} {{')
        for name in CODE:
            lines.append(f'[[maybe_unused]] static void run_{name}(WorldState &s);')
        for name in CODE:
            if space == 'native' and name in binding.OWNERS:
                body = function(prepared, 'run_' + name)
            else:
                body = function(canonical, 'run_' + name)
                if space == 'original':
                    body = arithmetic(image, body, sites, name)
            lines.append(body.replace('void run_', 'void entry_', 1))
            lines.append(f'static void run_{name}(WorldState &s) {{invoke(s,0x{name},entry_{name});}}')
        lines.append('void run(WorldState &s, Word pc) {switch (pc) {')
        for name in binding.OWNERS:
            lines.append(f'case 0x{name}: return entry_{name}(s);')
        lines.append('default: throw std::logic_error("Unknown test entry");}}}')
    draw_view = re.search(r'    std::optional<std::span<const std::byte>> try_read_view\(.*?\n    \}',
                          QUERY.read_text(), re.S)
    assert draw_view and 'ordinary_draw_range' in draw_view[0]
    return ('\n'.join(lines), draw_view[0], registered,
            sorted(set(receipt.get('native_spatial_owners', ())) & set(binding.OWNERS)))


def main():
    if not __debug__:
        raise RuntimeError('Validation requires Python assertions')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--cases', type=int, default=4096)
    parser.add_argument('--compiler', default=os.environ.get('CXX', 'c++'))
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--negative-control', action='store_true')
    parser.add_argument('--require-registered', action='store_true')
    parser.add_argument('--summary', type=Path)
    args = parser.parse_args()
    image = oracle.authenticated_image(args.xbe)
    paths = [LENS, QUERY, TEST, *HEADERS, Path(__file__), Path(binding.__file__), Path(oracle.__file__)]
    def hashes():
        return {str(path.relative_to(ROOT)): sha(path.read_bytes()) for path in paths}

    inputs = hashes()
    sites = {}
    source, draw_view, registered, owners = fixture(image, sites, args.require_registered)
    report = dict(inputs=inputs, xbe=oracle.IMAGE_SHA256, code=CODE, arithmetic=sites, registered=registered,
                  receipt=owners, fixture=sha(source.encode()), options=vars(args).copy(), runs={})
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as temporary:
        work = Path(temporary)
        (work / 'lens_projection_fixture.inc').write_text(source)
        (work / 'lens_draw_view.inc').write_text(draw_view)
        binary = work / 'lens'
        flags = ['-O1', '-g0', '-fsanitize=address,undefined', '-fno-sanitize-recover=all'] if args.sanitize else ['-O2']
        command = [args.compiler, '-std=c++20', '-ffp-contract=off', '-fno-fast-math', *flags,
                   '-I', str(work), '-I', str(ROOT / 'src'), '-I', str(ROOT / 'include'), str(TEST), '-o', str(binary)]
        report['compiler'] = [part.replace(str(work), '$SCRATCH') for part in command]
        subprocess.run(command, cwd=work, check=True)
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
        for mode in ('native', 'reference'):
            current = env.copy()
            if mode == 'reference':
                current['HALO2_REFERENCE_LENS_FRAME_PROJECTION'] = '1'
            run = subprocess.run([binary, str(args.cases), mode], env=current, cwd=work,
                                 text=True, stdout=subprocess.PIPE, check=True)
            print(mode, run.stdout.strip())
            report['runs'][mode] = json.loads(run.stdout)
        if args.negative_control:
            name = Path('rendering/effects/native_tu15_lens_frame_projection_systems.hpp')
            changed = work / name
            changed.parent.mkdir(parents=True)
            logic = (ROOT / 'src' / name).read_text()
            assert logic.count('(flags & 1) ? 4u : 1u') == 1
            changed.write_text(logic.replace('(flags & 1) ? 4u : 1u', '(flags & 1) ? 4u : 2u'))
            subprocess.run(command, cwd=work, check=True)
            run = subprocess.run([binary, '1', 'native'], env=env, cwd=work, text=True,
                                 stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            assert run.returncode == 1 and 'mismatch' in run.stderr, run.stderr[:500]
            report['negative_control'] = run.stderr[:500]
            print('Changed sampler addressing rejected')
    assert hashes() == inputs, 'A validation input changed while running'
    if args.summary:
        args.summary.parent.mkdir(parents=True, exist_ok=True)
        args.summary.write_text(json.dumps(report, indent=2, default=str) + '\n')


if __name__ == '__main__':
    main()
