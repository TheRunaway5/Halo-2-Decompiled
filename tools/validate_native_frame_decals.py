#!/usr/bin/env python3
"""Compare TU1.5 decal and effects bodies, required services, indirect calls and continuations."""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import native_frame_decals as rules
import native_bsp_packed_normal_replacements as packed
from validate_native_frame_multiplayer_tick import arithmetic, digest
import native_tu15_sse_test_oracle as oracle

ROOT = Path(__file__).resolve().parents[1]
UNITS = {'live': ROOT / 'src/physics/physics_live_support_tu15_generated.cpp',
         'map': ROOT / 'src/runtime/source_map_world_support_tu15_generated.cpp'}
LOGIC = Path(rules.HEADER)
TEST = ROOT / 'tests/native_tu15_frame_decals_tests.cpp'
CODE = {
    '183c10': (0x18468b, '66b887b3d154b34b27fdba27080fc5f1d89e840b76eb8630d57030bf76f669a4', 133),
    '182bb0': (0x1839ef, 'cdf3a581ac06639093f912fc8dc7b2a5fad0e121ab9bd1ed27bf08bfa0b71f3e', 133),
    '181da0': (0x182ba7, '86f71bd4a39b57eded8828192276c2c883d354bda95310d12a7bf147de189998', 157),
    '181500': (0x181bfb, 'ae45009da4a3c8ab9fffbf9154852772f2b3202785376c891f631689a24cb28f', 30),
    '185c00': (0x1864a8, '7b8c1476e4447abbec120e19f83c3290e4a0bbe782ef3d5f6c759f4d7be30955', 36),
    '181320': (0x1814fb, '7ae48684f498bca555aac6431de1ceab2a71864da9540d539e45e9772a4bedec', 10),
    '181cb0': (0x181da0, 'bf7bb7bc4a4bfb62605174adbb866425d25dbce13707d9f29bb1f1bc82a850b6', 0),
    '185910': (0x1859f6, 'c116c557d09b3abd5e27dbf2270ccc55cd87d94ae28ad29a738309674ba7f706', 0),
    '1870c0': (0x187264, '84630cf38ebff1f9b643f644bd132df3f122540c301fa3214efc2cb2f2ce789f', 0),
    '18a850': (0x18a913, '5d56cf292f8b6f8c94f3c6f90ae0d23cbcbaaff63711ea78fb334d4c1c6fbba0', 0),
    '18d540': (0x18d59a, '5bd4d36e4eb704dfbf7787110bf40102acc87024fef1ce6d87f1853860ce578d', 0),
}


def production(group):
    flags = (['--bind-live-support-native-entries', '--bind-bsp-contact-visit']
             if group == 'live' else ['--bind-map-world-crt'])
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as temporary:
        path = Path(temporary, group + '.cpp')
        subprocess.run([sys.executable, '-B', str(ROOT / 'tools/specialize_native_operands.py'),
                        '--source', str(UNITS[group]), '--output', str(path), *flags],
                       cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
        return path.read_text(), json.loads(path.with_suffix('.operands.json').read_text())['native_frame_owners']


def fixture(image, sites, specialized=False):
    assert CODE.keys() == rules.OWNERS.keys()
    assert digest(image.read(0x183af0, 0x112)) == 'abc226a029bbe786068db4f989a6e7856ebca35226c90257daffdc275361da43'
    assert image.read(0x46a338, 8) == bytes.fromhex('00c0ff4300e07f44')
    lines = ['struct Route {Word site, next, kind, target; bool map;};',
             'void service(WorldState&,Word,Word,Word);', 'void dispatch(WorldState&,Word,Word,bool);']
    routes, children, entries, declarations = [], set(), [], []
    for group, path in UNITS.items():
        unit = path.read_text()
        if not specialized:
            installed, receipt = rules.install(unit, unit)
        else:
            installed, receipt = production(group)
        assert rules.install(unit, installed)[0] == installed
        names = [name for name, owner in rules.OWNERS.items() if getattr(owner, group)]
        assert names and all(receipt[n] == 'Native TU1.5 ' + rules.OWNERS[n].description for n in names)
        try:
            rules.install(unit.replace(f'instruction(0x{names[0]}u);', 'instruction(0u);'), installed)
        except ValueError:
            pass
        else:
            raise AssertionError('Unauthenticated source accepted')
        if group == 'live':
            lines.append(re.search(r'^std::uint32_t sign_extend\([^\n]+\n.*?\n}', unit, re.M | re.S)[0])
        lines += [f'namespace {group} {{',
                  *rules.trigonometry(unit),
                  re.search(r'^std::uint32_t selected\([^\n]+', unit, re.M)[0],
                  re.search(r'^std::uint32_t canonical_branch\([^\n]+', unit, re.M)[0]]
        is_map = 'true' if group == 'map' else 'false'
        key = 'source_run_' + ('physics_live_support_tu15' if group == 'live' else 'map_world_support_tu15')
        pack = rules.body(unit, '183af0')
        assert rules.digest(pack) == packed.OWNERS[key]
        lines.append(arithmetic(pack, image, sites, 3).replace('run_183af0(', 'original_pack('))
        if specialized:
            assert 'halo2::native_bsp_packed_normal::pack<true>(s);' in installed
        for name in names:
            entries.append(f'{{0x{name},{is_map}}}')
            end, pin, arithmetic_count = CODE[name]
            start = int(name, 16)
            assert digest(image.read(start, end - start)) == pin
            raw, native = rules.body(unit, name), rules.body(installed, name)
            assert native.count(rules.bridge(name, raw)) == 1
            for site, (resume, kind, target) in rules.calls(raw).items():
                if kind == 'direct':
                    children.add(target)
                assert native.count(f'L{resume}:') == 1
                pc, next_pc = int(site, 16), int(resume, 16)
                data = image.read(pc, next_pc - pc)
                if target:
                    assert data[0] == 0xe8
                    assert next_pc + int.from_bytes(data[1:], 'little', signed=True) == int(target, 16)
                else:
                    assert data[0] == 0xff and (data[1] >> 3) & 7 == 2
                route = ('direct', 'dispatch', 'required').index(kind)
                routes.append(f'{{0x{site},0x{resume},{route},0x{target or "0"},{is_map}}}')
            raw = arithmetic(raw, image, sites, arithmetic_count)
            if name == '185c00':
                assert image.read(0x1862fa, 3) == bytes.fromhex('0f58c8')
                operand = 's.xmm[1]=_mm_add_ps(s.xmm[1],s.xmm[0]);'
                assert raw.count(operand) == 1
                raw = raw.replace(operand, 'asm volatile("addps %1,%0":"+x"(s.xmm[1]):"x"(s.xmm[0]):"memory");')
            for ns, code in (('original', raw), ('native', native)):
                renamed = code.replace(f'static void run_{name}(', f'static void test_{name}(', 1)
                lines.extend([f'namespace {ns} {{', renamed, '}'])
        for ns in ('original', 'native'):
            lines.append(f'namespace {ns} {{ void run(WorldState &s, Word entry) {{switch(entry) {{')
            for name in names:
                lines.append(f'case 0x{name}:return test_{name}(s);')
            lines.append('default:throw std::logic_error("unbound decal entry");}}}')
        lines.append('}')
    for target in sorted(children):
        declarations.append(f'static void run_{target}(WorldState &s) {{service(s,0x{target},0,0);}}')
    lines[3:3] = declarations
    table = image.read(0x1864a8, 49)
    assert [int.from_bytes(table[i:i + 4], 'little') for i in range(0, 28, 4)] == [
        0x185f09, 0x185fa2, 0x1860b0, 0x186187, 0x18626b, 0x186383, 0]
    lines.append('constexpr unsigned char shape_table[]{' + ','.join(str(v) for v in table) + '};')
    lines.append('constexpr Route routes[]{' + ','.join(routes) + '};')
    lines.append('struct Entry {Word address; bool map;}; constexpr Entry entries[]{' + ','.join(entries) + '};')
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
    parser.add_argument('--specialized', action='store_true', help='Test both production preparations')
    parser.add_argument('--summary', type=Path)
    args = parser.parse_args()
    image = oracle.authenticated_image(args.xbe)
    paths = [*UNITS.values(), TEST, Path(__file__), Path(rules.__file__), Path(oracle.__file__),
             Path(packed.__file__), ROOT / 'src/physics/runtime/native_bsp_packed_normal.hpp',
             ROOT / 'src/physics/runtime/native_tu15_frame_world_queries_boundary.hpp',
             ROOT / 'src/physics/runtime/native_tu15_object_tick.hpp',
             *sorted((ROOT / 'src/rendering/effects').glob('native_tu15_frame_decals*.hpp')),
             ROOT / 'tools/native_frame_move_contacts.py', ROOT / 'tools/validate_native_frame_multiplayer_tick.py']

    def hashes():
        return {str(path.relative_to(ROOT)): digest(path.read_bytes()) for path in paths}

    inputs = hashes()
    sites = {}
    source = fixture(image, sites, args.specialized)
    report = dict(inputs=inputs, xbe=oracle.IMAGE_SHA256, code=CODE, arithmetic=sites,
                  fixture=digest(source.encode()), options=vars(args).copy(), runs={})
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as temporary:
        work = Path(temporary)
        (work / 'decals_fixture.inc').write_text(source)
        binary = work / 'decals'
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
                current['HALO2_REFERENCE_FRAME_DECALS'] = '1'
            run = subprocess.run([binary, str(args.cases), mode], env=current, cwd=work,
                                 text=True, stdout=subprocess.PIPE, check=True)
            print(mode, run.stdout.strip())
            report['runs'][mode] = json.loads(run.stdout)
        if args.negative_control:
            report['negative_control'] = {}
            for path, expected, incorrect, failure in (
                    (LOGIC, '0x1814ac, point + found * 4', '0x1814ac, point + 4 + found * 4', 'stores'),
                    (LOGIC, '0x18144f, stack', '0x18144d, stack', 'access order')):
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
