#!/usr/bin/env python3
"""Compare installed map collision routines against the authenticated TU1.5 bodies."""

import argparse
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile

from validate_native_frame_multiplayer_tick import digest
from inspect_multiplayer import Cache
import native_frame_map_support as rules
import native_tu15_sse_test_oracle as oracle
import specialize_native_operands as specialize

ROOT = Path(__file__).resolve().parents[1]
UNIT = ROOT / 'src/runtime/source_map_world_support_tu15_generated.cpp'
LOGIC = Path('physics/runtime/native_tu15_frame_map_support.hpp')
TEST = ROOT / 'tests/native_tu15_frame_map_support_tests.cpp'
ZANZIBAR = '2000bfc26fa38929e3ae8792618465ca5a60cc6bbeb753426e9d3a99954bdafb'
CODE = {
    '50680': (0x507cc, 'fa3b9b047a7e933616960b356319386c39c1997edbe4e037b73d79bc97c9db01'),
    'c5b00': (0xc5cf0, '9de2b5d8b9a1b3ddf358b06d0154f937b1bb4b38f95a41b8040d0ba690ea7e0f'),
    '1f7330': (0x1f7697, 'ea441e22ffd79b3f2df9ce9bd1d7072a3e21bc9d86182f887151d342f42b5b23'),
    '2f75f0': (0x2f7718, '4dc6a3c229b8c849f279aa8fe772737a28f4242ef3eefee1171c28447d611585'),
    '1806f0': (0x180784, 'b9dc588afaaf2ed72342a8db990fd5177d2cef2b5c2e83e3b9b48819ce736445'),
    '2e88b0': (0x2e88ff, '55a6a5aa34e0988ad431d3812a12e46a0ae37fad2db4765efe4c49350f8054fc'),
    '2f5e60': (0x2f5f63, '0cedf49cb83043ea7cc84b02e489d981e8218ae54afc08f8d666063c300dc1b3'),
    '2f2930': (0x2f298e, '25f3e19cac057b42acd1f74f71c14add779adc3cfccb16b61b17b220588dd679'),
    '2f6390': (0x2f63ee, 'a8262145d300c90c91fabad487931ecb7d6b2a9d5b4edb6c3582a686a99ab849'),
    '2e4820': (0x2e4866, '6fd727fe5fc61a45d035e4cbafe5a0257bed214d07ff4a6518be59d6283f3155'),
    '30a960': (0x30aa35, '47b2e6ad6e6b2c5364ac1c0a5d2481e47f93411fe4bc3cfad94419e8cb233b88'),
    '315e10': (0x315e47, 'e92aba51d3348ade492f355a76a1cac536148921185247ab6285c6a6f8945254'),
    '30a320': (0x30a86d, 'd7fad440777040022d22ac39965cc36ff93de3b1e200c2d30d91454adb5a1f94'),
    '325bd0': (0x325c31, 'b64b381ae1e5478fb2b7ed53da423940c772e0f43051cda03f5c87be49c526c9'),
    '325c40': (0x325ca1, '10a35ce7a6964110c4abd0e3f3a6f0ec72b0a86d40eea1dd60d0691be8bda22b'),
    '2e9610': (0x2e9634, '6195609b35f46bea5ff9f8781972f95a0ad2b215743531de4f3b16fb8e654b6e'),
}


def fixture(image, sites):
    unit = UNIT.read_text()
    installed, receipt = specialize.specialize(unit)
    assert installed.count(rules.INCLUDE) == 1 and CODE.keys() == rules.OWNERS.keys()
    selector = image.read(0x30a8f0, 108)
    targets = struct.unpack('<32I', image.read(0x30a870, 128))
    assert set(selector) == set(range(32))
    sphere = rules.body(unit, '30a320')
    assert all(f'case 0x{pc:x}u:goto L{pc:x};' in sphere for pc in targets)
    lines = ['constexpr unsigned char selector[]{' + ','.join(str(v) for v in selector) + '};',
             'constexpr Word targets[]{' + ','.join(hex(v) for v in targets) + '};',
             re.search(r'^std::uint32_t sign_extend\([^\n]+\n.*?\n}', unit, re.M | re.S)[0],
             re.search(r'^std::uint32_t selected\([^\n]+', unit, re.M)[0],
             re.search(r'^std::uint32_t canonical_branch\([^\n]+', unit, re.M)[0],
             'void service(WorldState&,Word,Word);', 'void dispatch(WorldState&,Word,Word,bool);',
             'struct Route {Word site, next, direct;};', 'constexpr Route routes[]{']
    for name, resumes in rules.RETURNS.items():
        body = rules.body(unit, name)
        for resume in resumes:
            site, = re.findall(rf's\.push\(0x([0-9a-f]+)u,selected\(0x{resume}u,s.image\)\)', body)
            target = rules.DIRECT.get(name, {}).get(site)
            immediate = re.findall(rf'target=selected\(0x([0-9a-f]+)u,s\.image\);s\.push\(0x{site}u', body)
            destination = target or (immediate[0] if immediate else None)
            start, end = int(site, 16), int(resume, 16)
            code = image.read(start, end - start)
            if destination:
                assert len(code) == 5 and code[0] == 0xe8
                assert end + int.from_bytes(code[1:], 'little', signed=True) == int(destination, 16)
            else:
                assert code[0] == 0xff and (code[1] >> 3) & 7 == 2
            sites[site] = (resume, destination)
            lines.append(f'{{0x{site},0x{resume},0x{target or "0"}}},')
    lines.append('};')
    unlink = rules.body(unit, '1806f0')
    for site in (0x180740, 0x180760, 0x18077f):
        code = image.read(site, 5)
        assert code[0] == 0xe9 and site + 5 + int.from_bytes(code[1:], 'little', signed=True) == 0x16e8a0
        assert f'dispatch(s,selected(0x16e8a0u,s.image),0x{site:x}u,true);return;' in unlink
        sites[f'{site:x}'] = ('tail', '16e8a0')
    for site in (0x2f5e83, 0x2f5f46):
        assert image.read(site, 2) == b'\x0f\x31'
    for site in (0x30a6a0, 0x30a6d0, 0x30a712, 0x30a786):
        assert image.read(site, 2) == b'\xf3\xa5'
    assert image.read(0x5068b, 2) == b'\xf3\xab'
    for child in sorted({child for group in rules.DIRECT.values() for child in group.values()}):
        lines.append(f'static void run_{child}(WorldState &s) {{service(s,0x{child},0);}}')
    for name, (end, expected) in CODE.items():
        start = int(name, 16)
        assert digest(image.read(start, end - start)) == expected
        assert receipt['native_frame_owners'][name] == 'Native TU1.5 MapWorldSupport ' + rules.OWNERS[name].description
        assert name not in receipt.get('native_partial_frame_owners', {})
        original = rules.body(unit, name)
        native = rules.body(installed, name)
        assert native.count(rules.bridge(name)) == 1
        assert all(native.count(f'L{pc}:') == 1 for pc in rules.continuations(name))
        for ns, code in (('original', original), ('native', native)):
            code = code.replace(f'static void run_{name}(', f'static void test_{name}(', 1)
            lines.extend([f'namespace {ns} {{', code, '}'])
    for ns in ('original', 'native'):
        lines.append(f'namespace {ns} {{ void run(WorldState &s,Word entry) {{switch(entry) {{')
        for name in CODE:
            lines.append(f'case 0x{name}:return test_{name}(s);')
        lines.append('default:throw std::logic_error("unknown map test entry");}}}')
    lines.append('constexpr Word entries[]{' + ','.join(f'0x{n}' for n in CODE) + '};')
    return '\n'.join(lines)


def collision_program(path):
    """Read the original Xbox BSP's sphere program and scenario player starts."""
    cache = Cache(path)
    try:
        assert digest(cache.data) == ZANZIBAR
        descriptor, = cache.block(cache.scenario + 0x210, 0x44)
        base = cache.u(descriptor)
        relocation = cache.u(descriptor + 8) - base
        assert cache.data[base + 12:base + 16] == b'psbs'
        bsp = cache.u(base + 4) - relocation
        size = cache.u(bsp + 0x1e0)
        address = cache.u(bsp + 0x1e4)
        start = address - relocation
        assert base <= start < start + size <= base + cache.u(descriptor + 4)
        assert (cache.u(start + 32) + 15) & ~15 == size
        program = cache.data[start:start + size]
        assert digest(program) == '4f40d28ee0ac9dc6835e2ba70b82bf3cacc6f1ffe2faab1cae2d8f1809d494dc'
        starts = [struct.unpack_from('<3I', cache.data, row)
                  for row in cache.block(cache.scenario + 0x100, 0x34)]
        assert len(starts) == 59
        lines = [f'constexpr Word authored_code = {address}u;',
                 f'std::array<std::byte,{size}> scene;',
                 'constexpr Word starts[][3]{']
        lines.extend('{' + ','.join(hex(v) for v in pos) + '},' for pos in starts)
        lines.append('};')
        return program, '\n'.join(lines), dict(cache=ZANZIBAR, file_offset=start, address=address,
                                                size=size, digest=digest(program), starts=len(starts))
    finally:
        cache.data.close()
        cache.stream.close()


def main():
    if not __debug__:
        raise RuntimeError('Validation requires Python assertions')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--zanzibar', type=Path, default=ROOT / 'assets/disc/maps/zanzibar.map')
    parser.add_argument('--cases', type=int, default=4096)
    parser.add_argument('--compiler', default=os.environ.get('CXX', 'c++'))
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--negative-control', action='store_true')
    parser.add_argument('--summary', type=Path)
    args = parser.parse_args()
    image = oracle.authenticated_image(args.xbe)
    paths = [UNIT, Path(rules.__file__), TEST, Path(__file__), Path(oracle.__file__),
             ROOT / 'src/physics/runtime/native_tu15_frame_stores.hpp',
             ROOT / 'src/physics/runtime/native_tu15_frame_world_queries_boundary.hpp',
             ROOT / 'src/physics/runtime/native_tu15_frame_constraint_listeners.hpp',
             ROOT / 'src/physics/runtime/native_tu15_object_tick.hpp',
             *sorted((ROOT / 'src/physics/runtime').glob('native_tu15_frame_map_support*.hpp')),
             ROOT / 'tools/validate_native_frame_multiplayer_tick.py',
             ROOT / 'tools/inspect_multiplayer.py',
             ROOT / 'tools/native_frame_world_queries.py', ROOT / 'tools/native_frame_world_update.py']

    def hashes():
        return {str(path.relative_to(ROOT)): digest(path.read_bytes()) for path in paths}

    inputs = hashes()
    sites = {}
    program, header, zanzibar = collision_program(args.zanzibar)
    source = fixture(image, sites) + '\n' + header
    report = dict(inputs=inputs, xbe=oracle.IMAGE_SHA256, code=CODE, children=sites, zanzibar=zanzibar,
                  fixture=digest(source.encode()), options=vars(args).copy(), runs={})
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as temporary:
        work = Path(temporary)
        (work / 'map_support_fixture.inc').write_text(source)
        (work / 'zanzibar.bin').write_bytes(program)
        binary = work / 'map_support'
        flags = ['-O1', '-g0', '-fsanitize=address,undefined', '-fno-sanitize-recover=all'] if args.sanitize else ['-O2']
        command = [args.compiler, '-std=c++20', '-ffp-contract=off', '-fno-fast-math', '-frounding-math', *flags,
                   '-I', str(work), '-I', str(ROOT / 'src'), '-I', str(ROOT / 'include'), str(TEST),
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-o', str(binary)]
        report['compiler'] = [part.replace(str(work), '$SCRATCH') for part in command]
        subprocess.run(command, cwd=work, check=True)
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
        for mode in ('native', 'reference'):
            current = env.copy()
            if mode != 'native':
                current['HALO2_REFERENCE_FRAME_MAP_SUPPORT'] = '1'
            run = subprocess.run([binary, str(args.cases), mode], env=current, cwd=work,
                                 text=True, stdout=subprocess.PIPE, check=True)
            print(mode, run.stdout.strip())
            report['runs'][mode] = json.loads(run.stdout)
        if args.negative_control:
            report['negative_control'] = {}
            for path, expected, incorrect, failure in (
                    (LOGIC, '0x2e4860, destination + 36', '0x2e4860, destination + 37', 'stores'),
                    (LOGIC.with_name('native_tu15_frame_map_support_sphere.hpp'),
                     '0x30a856, query', '0x30a853, query', 'access order')):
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
