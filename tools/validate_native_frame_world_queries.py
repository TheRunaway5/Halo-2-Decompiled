#!/usr/bin/env python3
"""Compare the installed World and MapWorldSupport owners against authenticated TU1.5 bodies."""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

from validate_native_frame_multiplayer_tick import arithmetic, digest
import native_frame_world_queries as rules
import native_frame_world_update as update
import native_tu15_sse_test_oracle as oracle
import specialize_native_operands as specialize

ROOT = Path(__file__).resolve().parents[1]
UNIT = ROOT / 'src/physics/runtime/physics_world_runtime_generated.cpp'
MAP = ROOT / 'src/runtime/source_map_world_support_tu15_generated.cpp'
LOGIC = Path('physics/runtime/native_tu15_frame_world_queries.hpp')
TEST = ROOT / 'tests/native_tu15_frame_world_queries_tests.cpp'
CODE = {
    '1d32a0': (0x1d7bf7, '5d0210f277864aba2e10a4c49a78eecf59f45b28c7ab9d2d512da4713a27e9d7'),
    '1c8f10': (0x1ce210, 'fcde24837e1a2e5aeeb47e705feda99c8539042465672415dbfee8a6fe5b1ff5'),
    '27da90': (0x28154d, 'ed9c95a82f2c5f3e3aef38b9dfca2bd6e77cfb780adde687c5e83a6bb0b80509'),
    '1d3700': (0x1d8091, '605e75fbb56f7c8d369aeb2790d1fa91503298ea5c23cb89f10331d73bb9475c'),
    '31c570': (0x320125, '580df7d317e4d21f182b1639801126bc102bfe897078a02f87ef8491243c52a1'),
    '312a00': (0x316535, 'a3375da38cd39de6d19f53f7671d360ff0b3b80198e8891ee3eeafe938ed2310'),
    '31d2b0': (0x320ea1, '93a2ff8ee91914e0a08b87eb240c539d0167ae11b0e18d5fccf694d9d8818339'),
    '31f4d0': (0x32305a, '8d8f08f743476780045f968ea4fd27d3b6b013f81ab138452c010f5fa64a6db2'),
    '31f4b0': (0x323037, '72c711b2672ded6a86b82fcccc8925a208ff4727ed4fccf75e1711e36e8864a1'),
    '322320': (0x325eee, '742ebb3f98cdd48e0fdf21e3f1cfee50abb8c148dc65243124500bdc6337f25d'),
    '313800': (0x3173ba, 'c0ff42b2af07c61f1e64b4a5f03bf6478c735ca8246aa62da02884150860e34e'),
    '31c620': (0x320254, '885f8e6a06dd19621c2a3ca375556db7e44e0be053ac5523bcc3b79226ca6790'),
    '2f4870': (0x2f82f1, '81a1cba73413acbc8cf0b66f97521dc9f61c56af2a76c85a8d0421dcbb9f8cf2'),
    '2f3700': (0x2fc568, '50538a482b44f991a441f901822095bf93ad31cbc12b4919c083b32179ae7ed0'),
    '312f20': (0x316b20, 'c10c02300000db1d1dbe0fabbd1632e2e770f56d0b8452ae050043ea4d2b5ca0'),
    '31e840': (0x32243b, '23d857da725a1ef7a10761742802a21e41a59ad6dbfe450a87610a4072e56cbb'),
    '308f70': (0x30ca99, '03c5d4ab615af185b56a7e571e45fbd1f92821fe139f73dd415311ca1899569c'),
    '2e00f0': (0x2f7a17, 'dd240a052b68ce55410dbbc640f1b3539edddc16391500b78e57b0411ca21865'),
    '378eb0': (0x37cada, 'b7c25a0fe7b69cda2e84c1d0505a4a9cf787135741f36f5ed16f26247a72cf5e'),
    '379140': (0x37cc40, '7e497210107d60f68adebce7e4b03faf47ce4537fe88b760052f506f7b80f376'),
    '311810': (0x315392, '4eeeddd029a1a8d59e02073e90f78579314edffa74ff5ef8715b99b91062ebcf'),
    '311f80': (0x315aff, '9c954ef1da043b8714f70306029ff4126bd3c92dbfa03c39abfc2a31b8fb6974'),
    '31c430': (0x32003a, 'a154d313fe2c59a1f44ecb703904ca5da0f506717eb9266d2f1bee09cdbab7f8'),
    '27f190': (0x282fca, '7cc674ac875aa7ae2872e9ae1a5722d4ecac626c010d63c529ff73624c0aaa70'),
    '31c4b0': (0x3200a1, '70bf5dd4e2482460054391d1f66517201465ae6a30608a5e3a9a2988c604b85d'),
    '311490': (0x314fd2, 'a17214ac14606be04b16e3c52161e27c4fe7ce4869d498e353300f2371a43d4d'),
    '2e5f50': (0x2e9a4f, 'a197f54b1004b8ee27c72b731094816d054088815258f06f26fe6941a8b2013f'),
    '18c130': (0x18c1e3, 'c1211f97ea980235d80a4af21fca0723407acd8899e9de8425e6094377770d86'),
    '18c090': (0x18c128, '7a30973764b491e52520740834faeeb2e252c707c03fdd2808ad9e2ae8bedcd2'),
}


def fixture(image, sites):
    assert image.read(0x46a238, 4).hex() == '3333b33e'
    assert image.read(0x474c24, 2).hex() == 'ffff'
    units = (UNIT.read_text(), MAP.read_text())
    prepared = [specialize.specialize(unit) for unit in units]
    assert prepared[0][0].count(rules.INCLUDE) == 1
    assert all(text.count(update.INCLUDE) == 1 for text, _ in prepared)
    selectors = [re.search(r'^std::uint32_t selected\([^\n]+', unit, re.M)[0] for unit in units]
    relocations = [dict(re.findall(r'case 0x([0-9a-f]+)u:return 0x([0-9a-f]+)u;', selector))
                   for selector in selectors]
    unit = units[0]
    state = unit[unit.index('struct ObservedWorldState'):unit.index('// END authenticated physics world')]
    sign = re.search(r'^std::uint32_t sign_extend\([^\n]+\n.*?\n}', unit, re.M | re.S)[0]
    lines = [state, sign, selectors[0], 'namespace map_support {', selectors[1], '}',
             'struct Route {Word site, selected, resume, next, direct;};',
             'constexpr Route routes[]{']
    direct = {**rules.DIRECT, **update.DIRECT}
    returns = {**rules.RETURNS, **update.RETURNS}
    for name, resumes in returns.items():
        module = rules if name in rules.OWNERS else update
        is_map = name in update.MAP
        body = module.body(units[is_map], name)
        relocation = relocations[is_map]
        for resume in resumes:
            if is_map:
                site, = re.findall(rf'push\(0x([0-9a-f]+)u,selected\(0x{resume}u,s\.image\)\)', body)
                pc = site
            else:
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
                assert len(code) in (2, 3) and code[0] == 0xff and (code[1] >> 3) & 7 == 2
            lines.append(f'{{0x{site},0x{pc},0x{resume},0x{next_pc},0x{target or "0"}}},')
    lines += ['};', 'void service(ObservedWorldState &, Word, Word, Word);',
              'void dispatch(ObservedWorldState &, Word, Word, bool);',
              'void dispatch(WorldState &s, Word target, Word site, bool tail) {'
              'dispatch(static_cast<ObservedWorldState &>(s),target,site,tail);}']
    for child, is_map in sorted({(child, name in update.MAP) for name, targets in direct.items()
                                 for child in targets.values()}):
        cleanup = set(re.findall(r's\.pop\(\);s\.gp\[4\]\+=(\d+)u;return;', update.body(units[is_map], child)))
        assert len(cleanup) == 1, child
        state_type = 'WorldState' if is_map else 'ObservedWorldState'
        lines.append(f'static void run_{child}({state_type} &s) '
                     f'{{service(static_cast<ObservedWorldState &>(s),0x{child},0,{cleanup.pop()});}}')
    for name, (end, expected) in CODE.items():
        module = rules if name in rules.OWNERS else update
        is_map = name in update.MAP
        unit = units[is_map]
        installed, receipt = prepared[is_map]
        owner = module.OWNERS[name]
        start = int(owner.entry, 16)
        assert digest(image.read(start, end - start)) == expected
        assert receipt['native_frame_owners'][owner.entry] == 'Native TU1.5 World ' + owner.description
        assert owner.entry not in receipt.get('native_partial_frame_owners', {})
        original = module.body(unit, name)
        native = module.body(installed, name)
        assert native.count(module.bridge(name)) == 1
        assert all(native.count(f'L{pc}:') == 1 for pc in returns.get(name, ()))
        if is_map:
            original = original.replace('selected(', 'map_support::selected(')
        if name == '1d3700':
            observed = 'instruction(world_observation_pc(0x1d3787u,0x1d8047u,s))'
            individual = 'instruction(0x1d8047u)'
            original = arithmetic(original.replace(observed, individual), image, sites, 1)
            original = original.replace(individual, observed)
        for ns, code in (('original', original), ('native', native)):
            code = code.replace(f'static void run_{name}(', f'static void test_{name}(', 1)
            lines.extend([f'namespace {ns} {{', code, '}'])
    for ns in ('original', 'native'):
        lines.append(f'namespace {ns} {{ void run(ObservedWorldState &s,Word entry) {{switch(entry) {{')
        for name in CODE:
            lines.append(f'case 0x{name}:return test_{name}(s);')
        lines.append('default:throw std::logic_error("unbound World query");}}}')
    lines.append('constexpr Word entries[]{' + ','.join(f'0x{n}' for n in CODE) + '};')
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
    paths = [UNIT, MAP, Path(update.__file__), ROOT / 'src' / LOGIC, TEST, Path(__file__), Path(rules.__file__), Path(oracle.__file__),
             ROOT / 'src/physics/runtime/native_tu15_frame_world_queries_boundary.hpp',
             ROOT / 'src/physics/runtime/native_tu15_frame_world_queries_contacts.hpp',
             ROOT / 'src/physics/runtime/native_tu15_object_tick.hpp',
             ROOT / 'src/physics/runtime/physics_contact_runtime_internal.hpp',
             ROOT / 'src/rendering/effects/native_tu15_particle_birth_observer.hpp',
             ROOT / 'include/halo2/native_weapon_effect_birth_color_observer.hpp',
             *sorted((ROOT / 'src/physics/runtime').glob('native_tu15_frame_world_update*.hpp')),
             ROOT / 'tools/validate_native_frame_multiplayer_tick.py']

    def hashes():
        return {str(path.relative_to(ROOT)): digest(path.read_bytes()) for path in paths}

    inputs = hashes()
    sites = {}
    source = fixture(image, sites)
    report = dict(inputs=inputs, xbe=oracle.IMAGE_SHA256, code=CODE, arithmetic=sites,
                  fixture=digest(source.encode()), options=vars(args).copy(), runs={})
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as temporary:
        work = Path(temporary)
        (work / 'world_queries_fixture.inc').write_text(source)
        binary = work / 'world_queries'
        flags = ['-O1', '-g0', '-fsanitize=address,undefined', '-fno-sanitize-recover=all'] if args.sanitize else ['-O2']
        command = [args.compiler, '-std=c++20', '-pthread', '-ffp-contract=off', '-fno-fast-math', *flags,
                   '-I', str(work), '-I', str(ROOT / 'src'), '-I', str(ROOT / 'include'), str(TEST),
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-o', str(binary)]
        report['compiler'] = [part.replace(str(work), '$SCRATCH') for part in command]
        subprocess.run(command, cwd=work, check=True)
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
        for mode in ('native', 'reference', 'birth_reference'):
            current = env.copy()
            if mode == 'birth_reference':
                current['HALO2_REFERENCE_PARTICLE_BIRTH_OBSERVER'] = '1'
            elif mode != 'native':
                current[f'HALO2_{mode.upper()}_FRAME_WORLD_QUERIES'] = '1'
                current[f'HALO2_{mode.upper()}_FRAME_WORLD_UPDATE'] = '1'
            run = subprocess.run([binary, str(args.cases), mode], env=current, cwd=work,
                                 text=True, stdout=subprocess.PIPE, check=True)
            print(mode, run.stdout.strip())
            report['runs'][mode] = json.loads(run.stdout)
        if args.negative_control:
            report['negative_control'] = {}
            for path, expected, incorrect, failure in (
                    (LOGIC, '0x320e96, entry + 20,', '0x320e96, entry + 21,', 'stores'),
                    (LOGIC.with_name('native_tu15_frame_world_update_islands.hpp'),
                     '0x282dfa, flags_word', '0x282df7, flags_word', 'access order'),
                    (LOGIC.with_name('native_tu15_frame_world_queries_boundary.hpp'),
                     'if (!admit()) throw Resume', 'if ((delta || !s.observe || '
                     's.services.instruction_cursor.observation_only_stores) && !admit()) throw Resume',
                     'trace')):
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
