#!/usr/bin/env python3
"""Compare installed World factory bodies against authenticated TU1.5 code."""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

from validate_native_frame_multiplayer_tick import digest
import native_frame_world_factory as rules
from validate_native_frame_world_contacts import oracle_order
import native_tu15_sse_test_oracle as oracle
import specialize_native_operands as specialize

ROOT = Path(__file__).resolve().parents[1]
UNIT = ROOT / 'src/physics/runtime/physics_world_runtime_generated.cpp'
LOGIC = Path('physics/runtime/native_tu15_frame_world_factory_shapes.hpp')
TEST = ROOT / 'tests/native_tu15_frame_world_factory_tests.cpp'
CODE = {
    '318100': (0x31bdab, 'fdc73cb92847cd44baa1e6deccb1892c8f1df331363c0c06e2434c5a9f754131'),
    '317ea0': (0x31bc24, '1565929aa745e9eeff43413a9ac280b2f45974768e4d93514f7a1c23a145bae3'),
    '317bf0': (0x31b848, '935e80151c5d37cbf69ee1e7343b45c2fc58d32d75cb582592ecab47ade841ac'),
    '317d10': (0x31b92e, 'c69b60caac49fadfc370f7eadae563538cacf880903446c0f692a85d04df177a'),
    '317e80': (0x31b9e0, '00a70ee530b16451c5c24549b79abb88e6f332215cfa3f1388e23adb9154606b'),
    '312410': (0x315f9d, 'd3e982c37f95fee17f2262e39cbf4c8ab2d96c8c96ffae4b69eddb3546250b28'),
    '317890': (0x31b465, '59eceda9cc1e9b09eba57071f29d77244a3340a7247982c324060383bf1a0884'),
    '318900': (0x31c4da, '1fd6affa4f292f3ee383b1c273ef9bd54761f27bb9b9c7a8f999c82321b9b92a'),
    '31c110': (0x31fcbb, '0999c081dcaa0f33f3ef7eb8bbe246b9955b6c8386bd9d84d26cfdf383474045'),
    '31c1a0': (0x31fd46, '8bf3fdc330f866b7e0d48b485cda7ce85db7df6fa9397d78935b54982ab52632'),
    '31c140': (0x31fcdc, '4a0e4803f2a1b82e14af1ba343eaa97c1e29d12f92fd10f779f5891c4b7cc12b'),
    '31c5a0': (0x32013f, 'f91769e2ff4446f513a07fe1e2f51a25c807d3d9846348463c2309e116f9c5bc'),
    '1d2ca0': (0x1d75a8, '803da56251566940c68fe5971765928862f2d67fa2fb506d018aa8ec651201c7'),
    '318a20': (0x31c5d8, 'f6672442000d455f686c6c7e1a9cdbd44b92a5b500b6738622adea6c9ed99678'),
    '318af0': (0x31c6da, '7098d836880666b30af03fb393619b7c2119114afa9fd0c361a6df3de4cd3a28'),
    '321320': (0x324efd, '7bb270ffd27ad3741cc47dc5292ffa2b2bf0d99ae3b5d600044f9e5afc90edb6'),
    '378ab0': (0x37c6af, '4c4a99314c473d251ae23c57accf82a552096691bc3f6976cf4ad4db884114c3'),
    '317a30': (0x31b60d, '50511f36bdbdae8389fa3f6fd4339f952804b22673457037f23d7dfaa5225631'),
    '31f970': (0x323556, '269cdeeb78ab2d6ae6eb39641f497f7a96853f1c9153f713f6bc20ae49984177'),
    '320cc0': (0x324870, '8cf2e9096bfbe91c5ad614da4421edbff5a5f91d0507550c0fc088517d6671d5'),
    '31fd40': (0x3238aa, 'a639a128feb1ae38b52f55276d7ca51324ce2668e53e1d2073c4282c568521e1'),
    '320e50': (0x3249e0, 'cea8301f2b678872fa3361ac8a6481f8a4bcd1f4c686fbdc6a110bb4bee5bce7'),
    '317df0': (0x31b9b2, '6f269704b5bb514e6e2e9ebd1b630c14641f902ce57d270ed7ac050b7fb6bcba'),
    '31d730': (0x321382, 'b6b51ae36afa8bf4ab07ff632d6546f006954722d01d9724a66f36f7eff9a921'),
    '31d250': (0x320e31, '49c9fe94bd4a834402f8f61bab75e349db9192472b9f5f436ec1b9a1d3b1b30a'),
    '312dd0': (0x316a9d, 'ef3d10c2c90ef1cefec959910e1cf405e2a7cbd4de26caf1c601d96cb9aba84a'),
    '31e610': (0x32220b, '9dae19abe258951a226c475605d335079c9d3be5c1edfe62941b1786548b191c'),
    '31e6f0': (0x3222eb, '7d6bc6271c8dc4d07a1d189f9666564b0c27c51178ad9318b2f0c15fc94cc48c'),
    '3144d0': (0x3181da, 'aa9858b7b29b5550841f25a4282b25e3cc10343d6a9c21cc187f862f237e6fae'),
    '314a00': (0x31867f, '1ae2501f99b0c32080890985b183210a4e6c3d80ca371a1f6a320259debc60b7'),
    '312360': (0x315e81, 'f58c24d4ff35288c23be8a2bac29a040234fabaea7688d2a9d5163a5731c333c'),
    '315820': (0x3193dd, '56eb95c944bfedc26570d4c8885456b13dff07aba34cb750b82cb776ab0a827f'),
    '3123a0': (0x315ec1, '85a9b5c68832412c57662bd04f8e52bde000c524fa38ec08e8ba40b5609cc347'),
    '1d47c0': (0x1d90fd, '0cc982f79eab3bcf06fa5b69806dbc3471562ccd4dbf79c9c6be2ccdf2a95c37'),
    '1d4840': (0x1d918b, '1be54bddec18da4bab056a45bab58fa3b3ccea9919e420814008bdd2fa1640e7'),
    '1d5210': (0x1d9b1e, '25655a11be34569bf70fd917976991d47ede2cb3abe69c87d1c2589c20fbb2d3'),
    '1c7320': (0x1cc5dc, 'e342aa06047f3089dd19ccdbeb575177f3532ff40dc081648d0f3a62fbdc70dd'),
    '1d4f30': (0x1d9ac4, '75d9e312db32860059f3c33b175760641d457c13700712000fc7e61da7485986'),
    '1ee380': (0x1f31dc, 'f6c78d2beaf698e6e9171fd31afaed4443f2fbb086c3f2668cb53a975906097c'),
}
ARITHMETIC = {
    '317d10': 4,
    '1d4f30': 4,
}


def fixture(image, sites):
    assert image.read(0x46a0d0, 4) == bytes.fromhex('0000803f')
    assert image.read(0x46a0cc, 4) == bytes.fromhex('0000003f')
    assert image.read(0x318166, 7) == bytes.fromhex('25ffffff7f7d18')
    assert image.read(0x31bc24, 24) == bytes.fromhex('e0ba310018ba31007cba31004aba3100aeba310085bb3100')
    assert image.read(0x46a178, 4) == bytes.fromhex('cdcccc3d')
    for i, table in enumerate((0x41e458, 0x41f360, 0x41e4d8, 0x41f2e0, 0x41f1e0, 0x41f260)):
        box = i in (1, 3)
        assert [int.from_bytes(image.read(table + k, 4), 'little') for k in (28, 44, 60, 80, 84)] == [
            0x324bc0 if box else 0x323860, 0x324f00 if box else 0x323bb0 if i < 4 else 0x2e4d60,
            0x3238b0, 0x3239f0, 0x323a00]
    return build_fixture(image, sites, rules, CODE, ARITHMETIC)


def build_fixture(image, sites, provider, entries, arithmetic):
    unit = UNIT.read_text()
    installed, receipt = specialize.specialize(unit)
    assert installed.count(provider.INCLUDE) == 1 and provider.OWNERS.keys() == entries.keys()
    selector = re.search(r'^std::uint32_t selected\([^\n]+', unit, re.M)[0]
    relocation = dict(re.findall(r'case 0x([0-9a-f]+)u:return 0x([0-9a-f]+)u;', selector))
    state = unit[unit.index('struct ObservedWorldState'):unit.index('// END authenticated physics world')]
    sign = re.search(r'^std::uint32_t sign_extend\([^\n]+\n.*?\n}', unit, re.M | re.S)[0]
    lines = [state, sign, selector, rules.spill(unit), rules.branch(unit),
             'struct Route {Word site, selected, resume, next, direct;};',
             'constexpr Route routes[]{']
    edges = {name: provider.links(provider.body(unit, name)) for name in entries}
    direct = {name: pair[0] for name, pair in edges.items()}
    returns = {name: pair[1] for name, pair in edges.items()}
    for name, resumes in returns.items():
        body = provider.body(unit, name)
        for resume in resumes:
            (site, pc), = re.findall(r'push\(world_observation_pc\(0x([0-9a-f]+)u,0x([0-9a-f]+)u,s\),'
                                     rf'selected\(0x{resume}u,s\.image\)\)', body)
            next_pc = relocation[resume]
            target = direct.get(name, {}).get(site)
            immediate = re.findall(rf'target=selected\(0x([0-9a-f]+)u,s\.image\);s\.push\(world_observation_pc\(0x{site}u', body)
            destination = target or (immediate[0] if immediate else None)
            start, end = int(pc, 16), int(next_pc, 16)
            code = image.read(start, end - start)
            if destination:
                assert len(code) == 5 and code[0] == 0xe8
                assert end + int.from_bytes(code[1:], 'little', signed=True) == int(relocation[destination], 16)
            else:
                assert len(code) in (2, 3, 6) and code[0] == 0xff and (code[1] >> 3) & 7 == 2
                if start == 0x1f3005:
                    assert code == bytes.fromhex('ff15c01f4600')
            lines.append(f'{{0x{site},0x{pc},0x{resume},0x{next_pc},0x{target or "0"}}},')
    lines += ['};', 'void service(ObservedWorldState &, Word, Word, Word);',
              'void dispatch(ObservedWorldState &, Word, Word, bool);']
    for name, sites_map in provider.TAIL.items():
        for pc, callee in sites_map.items():
            delta = int(provider.OWNERS[name].entry, 16) - int(name, 16)
            start = int(pc, 16) + delta
            code = image.read(start, 5)
            assert code[0] == 0xe9 and start + 5 + int.from_bytes(code[1:], 'little', signed=True) == int(relocation[callee], 16)
    children = {child for group in (direct, provider.TAIL) for targets in group.values() for child in targets.values()}
    for child in sorted(children):
        cleanup = set(re.findall(r's\.pop\(\);s\.gp\[4\]\+=(\d+)u;return;', provider.body(unit, child)))
        if not cleanup and child in provider.TAIL:
            for forwarded in provider.TAIL[child].values():
                cleanup.update(re.findall(r's\.pop\(\);s\.gp\[4\]\+=(\d+)u;return;', provider.body(unit, forwarded)))
        assert len(cleanup) == 1, child
        lines.append(f'static void run_{child}(ObservedWorldState &s) '
                     f'{{service(s,0x{child},0,{cleanup.pop()});}}')
    for name, (end, expected) in entries.items():
        owner = provider.OWNERS[name]
        start = int(owner.entry, 16)
        assert digest(image.read(start, end - start)) == expected
        assert receipt['native_frame_owners'][owner.entry] == 'Native TU1.5 World ' + owner.description
        assert owner.entry not in receipt.get('native_partial_frame_owners', {})
        original = provider.body(unit, name)
        native = provider.body(installed, name)
        assert native.count(provider.bridge(name, original)) == 1
        assert all(native.count(f'L{pc}:') == 1 for pc in returns.get(name, ()))
        if name in arithmetic:
            original = oracle_order(original, image, sites, arithmetic[name])
        if name == '317d10':
            for pc, insn, op, lhs, rhs in [(0x31b8b7, '0f58ca', 'add', 1, 2),
                                            (0x31b8e4, '0f59c1', 'mul', 0, 1)]:
                assert image.read(pc, 3) == bytes.fromhex(insn)
                before = f's.xmm[{lhs}]=_mm_{op}_ps(s.xmm[{lhs}],s.xmm[{rhs}]);'
                after = f'asm volatile("{op}ps %1,%0":"+x"(s.xmm[{lhs}]):"x"(s.xmm[{rhs}]):"memory");'
                assert original.count(before) == 1
                original = original.replace(before, after)
        for ns, code in (('original', original), ('native', native)):
            code = code.replace(f'void run_{name}(', f'void test_{name}(', 1)
            lines.extend([f'namespace {ns} {{', code, '}'])
    for ns in ('original', 'native'):
        lines.append(f'namespace {ns} {{ void run(ObservedWorldState &s,Word entry) {{switch(entry) {{')
        for name in entries:
            lines.append(f'case 0x{name}:return test_{name}(s);')
        lines.append('default:throw std::logic_error("unbound World factory");}}}')
    lines.append('constexpr Word entries[]{' + ','.join(f'0x{n}' for n in entries) + '};')
    return '\n'.join(lines)


def validate(*, provider, test, build, entries, scope, controls, extra=(), support=(), gate=None):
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
    paths = [UNIT, test, Path(__file__), Path(provider.__file__), *extra, *support, Path(rules.__file__), Path(oracle.__file__),
             ROOT / 'src/physics/runtime/native_tu15_frame_world_queries_boundary.hpp',
             ROOT / 'src/physics/runtime/native_tu15_packed_sse.hpp',
             ROOT / 'src/physics/runtime/native_observed_body_property.hpp',
             ROOT / 'tools/native_frame_world_queries.py', ROOT / 'tools/native_frame_world_update.py',
             ROOT / 'tools/validate_native_frame_world_contacts.py',
             ROOT / 'src/physics/runtime/native_tu15_object_tick.hpp',
             *sorted((ROOT / 'src/physics/runtime').glob('native_tu15_frame_world_factory*.hpp')),
             ROOT / 'tools/validate_native_frame_multiplayer_tick.py']

    def hashes():
        return {str(path.relative_to(ROOT)): digest(path.read_bytes()) for path in paths}

    inputs = hashes()
    sites = {}
    source = build(image, sites)
    report = dict(inputs=inputs, xbe=oracle.IMAGE_SHA256, code=entries, arithmetic=sites,
                  fixture=digest(source.encode()), options=vars(args).copy(), runs={})
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as temporary:
        work = Path(temporary)
        (work / f'world_{scope}_fixture.inc').write_text(source)
        binary = work / f'world_{scope}'
        flags = ['-O1', '-g0', '-fsanitize=address,undefined', '-fno-sanitize-recover=all'] if args.sanitize else ['-O2']
        command = [args.compiler, '-std=c++20', '-ffp-contract=off', '-fno-fast-math', *flags,
                   '-I', str(work), '-I', str(ROOT / 'src'), '-I', str(ROOT / 'include'), str(test),
                   *map(str, support), '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-o', str(binary)]
        report['compiler'] = [part.replace(str(work), '$SCRATCH') for part in command]
        subprocess.run(command, cwd=work, check=True)
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
        for mode in ('native', 'reference'):
            current = env.copy()
            if mode != 'native':
                current[gate or f'HALO2_REFERENCE_FRAME_WORLD_{scope.upper()}'] = '1'
            run = subprocess.run([binary, str(args.cases), mode], env=current, cwd=work,
                                 text=True, stdout=subprocess.PIPE, check=True)
            print(mode, run.stdout.strip())
            report['runs'][mode] = json.loads(run.stdout)
        if args.negative_control:
            report['negative_control'] = {}
            for path, expected, incorrect, failure in controls:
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


def main():
    validate(provider=rules, test=TEST, build=fixture, entries=CODE, scope='factory',
             controls=((LOGIC, '0x1f2cbf, row + 0x38', '0x1f2cbf, row + 0x34', 'stores'),
                       (LOGIC, '0x1f2ca4, model', '0x1f2ca5, model', 'access order')))


if __name__ == '__main__':
    main()
