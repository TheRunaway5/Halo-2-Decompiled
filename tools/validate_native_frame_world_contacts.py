#!/usr/bin/env python3
"""Compare installed World contact bodies against authenticated TU1.5 code."""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

from validate_native_frame_multiplayer_tick import arithmetic, digest
import native_frame_world_contacts as rules
import native_frame_world_update as update
import validate_native_frame_world_queries as world
import native_tu15_sse_test_oracle as oracle
import specialize_native_operands as specialize

ROOT = Path(__file__).resolve().parents[1]
UNIT = ROOT / 'src/physics/runtime/physics_world_runtime_generated.cpp'
LOGIC = Path('physics/runtime/native_tu15_frame_world_contacts.hpp')
TEST = ROOT / 'tests/native_tu15_frame_world_contacts_tests.cpp'
CODE = {
    '31d360': (0x321174, 'c97844fe058306f757e7bb59b5416f754dbe7ab576ff1eb0ba069a0f29c055c6'),
    '3136b0': (0x31724f, 'a8208c1c68356238796e65272a6c46e7c67c4a4ef27a8651e49f146455d2eb04'),
    '31d210': (0x320de0, '926c649aaec14fb3187e7ffb7ef4f482d9e078bc71823101d8582488f81993e9'),
    '31d980': (0x3216f7, 'a1e32e929293d6bcc3b4fba6488005fa1b531176c05590b560535ce141dfa0c0'),
    '313ef0': (0x317ad0, '3c514c114930a56e1c7a0aadee23508c63c1ca381c2e0ed5a60c8685b11f14be'),
    '313f80': (0x317b6a, '873a96f0f9956bb12815727167e2daa659e3782c573c23c3f9a6a02a5393d5e6'),
    '312320': (0x315e47, 'e92aba51d3348ade492f355a76a1cac536148921185247ab6285c6a6f8945254'),
    '322060': (0x325c31, 'b64b381ae1e5478fb2b7ed53da423940c772e0f43051cda03f5c87be49c526c9'),
    '3220d0': (0x325ca1, '10a35ce7a6964110c4abd0e3f3a6f0ec72b0a86d40eea1dd60d0691be8bda22b'),
    '31f770': (0x32334d, '262715e122b2a27c3168862310f54434eb6c5a8146869e165aa5dd7f15fc9a53'),
    '31f6c0': (0x3232a6, '0db26efdeb16a589533118980a19bf7339e7d70b1cfeeb03b13628e728e42167'),
    '322590': (0x3261b2, '223f9d2974d95eab3b71e7bdb21fabaac5f61f56f99075178a26fa68908e2001'),
    '312220': (0x315d5b, '76affb11358fd42ac0a0c2edd7bcdb27e74cb70dbf3667dff2958853288d6805'),
    '313240': (0x316e01, '62336f36187b4d62df0a295fc1d3e6d0dfe5192684fa7c718e83796d94b9a44a'),
    '379070': (0x37cbef, 'c39958d15f5c9aa550faec96dcd40d409bf5356e529f2a90045490cdf44b934a'),
    '183910': (0x184d72, '31e64dd7da63d1c10b6abee110749906f7c9fcf29c547e8835eb2e8cd4c6b6c9'),
    '183960': (0x184e1b, '9e82ecbc98c0df725dbc2a4b204347c344648a652505d1b844e1c42bd9f97c5c'),
    '31b8d0': (0x31f4dc, 'a16de7dfe483b7c173b38d5e1a6a9443aeb7b09e7069d897f7fce520b13a6e74'),
    '2295f0': (0x22dffc, '3eefa78962ba14bbf1ec4ed248b8e066a64370308e0b1b12c7418477644402be'),
}
ARITHMETIC = {
    '183910': 1,
    '183960': 5,
    '2295f0': 13,
}
NESTED = ('379140', '378eb0')


def oracle_order(source, image, sites, count):
    """Use the XBE's operand order while retaining both observation addresses."""
    old = dict((selected, call) for call, selected in re.findall(
        r'(instruction\(world_observation_pc\(0x\w+u,0x(\w+)u,s\)\))', source))
    for selected, call in old.items():
        source = source.replace(call, f'instruction(0x{selected}u)')
    source = arithmetic(source, image, sites, count)
    for selected, call in old.items():
        source = source.replace(f'instruction(0x{selected}u)', call)
    return source


def fixture(image, sites):
    unit = UNIT.read_text()
    assert image.read(0x46a180, 4).hex() == '6f12833a'
    assert image.read(0x46a0d0, 4).hex() == '0000803f'
    assert image.read(0x46a130, 4).hex() == '0000803e'
    assert image.read(0x4500b4, 4).hex() == '00008041'
    installed, receipt = specialize.specialize(unit)
    assert installed.count(rules.INCLUDE) == 1 and rules.OWNERS.keys() == CODE.keys()
    selector = re.search(r'^std::uint32_t selected\([^\n]+', unit, re.M)[0]
    relocation = dict(re.findall(r'case 0x([0-9a-f]+)u:return 0x([0-9a-f]+)u;', selector))
    state = unit[unit.index('struct ObservedWorldState'):unit.index('// END authenticated physics world')]
    sign = re.search(r'^std::uint32_t sign_extend\([^\n]+\n.*?\n}', unit, re.M | re.S)[0]
    lines = [state, sign, selector, 'struct Route {Word site, selected, resume, next, direct;};',
             'constexpr Route routes[]{']
    returns = rules.RETURNS | {name: update.RETURNS[name] for name in NESTED}
    direct = rules.DIRECT | {name: update.DIRECT[name] for name in NESTED if name in update.DIRECT}
    for name, resumes in returns.items():
        body = rules.body(unit, name)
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
                assert len(code) in (2, 3) and code[0] == 0xff and (code[1] >> 3) & 7 == 2
            lines.append(f'{{0x{site},0x{pc},0x{resume},0x{next_pc},0x{target or "0"}}},')
    lines += ['};', 'void service(ObservedWorldState &, Word, Word, Word);',
              'void dispatch(ObservedWorldState &, Word, Word, bool);']
    for name, sites_map in rules.TAIL.items():
        for pc, callee in sites_map.items():
            delta = int(rules.OWNERS[name].entry, 16) - int(name, 16)
            start = int(pc, 16) + delta
            code = image.read(start, 5)
            assert code[0] == 0xe9 and start + 5 + int.from_bytes(code[1:], 'little', signed=True) == int(relocation[callee], 16)
    children = {child for group in (direct, rules.TAIL) for targets in group.values() for child in targets.values()}
    for child in sorted(children):
        cleanup = set(re.findall(r's\.pop\(\);s\.gp\[4\]\+=(\d+)u;return;', rules.body(unit, child)))
        assert len(cleanup) == 1, child
        lines.append(f'static void run_{child}(ObservedWorldState &s) '
                     f'{{service(s,0x{child},0,{cleanup.pop()});}}')
    entries = CODE | {name: world.CODE[name] for name in NESTED}
    for name, (end, expected) in entries.items():
        module = update if name in NESTED else rules
        owner = module.OWNERS[name]
        start = int(owner.entry, 16)
        assert digest(image.read(start, end - start)) == expected
        assert receipt['native_frame_owners'][owner.entry] == 'Native TU1.5 World ' + owner.description
        assert owner.entry not in receipt.get('native_partial_frame_owners', {})
        original = rules.body(unit, name)
        native = rules.body(installed, name)
        assert native.count(module.bridge(name)) == 1
        assert all(native.count(f'L{pc}:') == 1 for pc in returns.get(name, ()))
        if name in ARITHMETIC:
            original = oracle_order(original, image, sites, ARITHMETIC[name])
        for ns, code in (('original', original), ('native', native)):
            code = code.replace(f'static void run_{name}(', f'static void test_{name}(', 1)
            lines.extend([f'namespace {ns} {{', code, '}'])
    for ns in ('original', 'native'):
        lines.append(f'namespace {ns} {{ void run(ObservedWorldState &s,Word entry) {{switch(entry) {{')
        for name in entries:
            lines.append(f'case 0x{name}:return test_{name}(s);')
        lines.append('default:throw std::logic_error("unbound World contact");}}}')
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
    paths = [UNIT, TEST, Path(__file__), Path(rules.__file__), Path(oracle.__file__),
             ROOT / 'src/physics/runtime/native_tu15_frame_world_queries_boundary.hpp',
             ROOT / 'src/physics/runtime/native_tu15_frame_constraint_listeners.hpp',
             ROOT / 'tools/native_frame_world_queries.py', ROOT / 'tools/native_frame_world_update.py',
             ROOT / 'tools/validate_native_frame_world_queries.py',
             *sorted((ROOT / 'src/physics/runtime').glob('native_tu15_frame_world_update*.hpp')),
             ROOT / 'src/physics/runtime/native_tu15_object_tick.hpp',
             *sorted((ROOT / 'src/physics/runtime').glob('native_tu15_frame_world_contacts*.hpp')),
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
        (work / 'world_contacts_fixture.inc').write_text(source)
        binary = work / 'world_contacts'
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
                current['HALO2_REFERENCE_FRAME_WORLD_CONTACTS'] = '1'
                current['HALO2_REFERENCE_FRAME_WORLD_UPDATE'] = '1'
            run = subprocess.run([binary, str(args.cases), mode], env=current, cwd=work,
                                 text=True, stdout=subprocess.PIPE, check=True)
            print(mode, run.stdout.strip())
            report['runs'][mode] = json.loads(run.stdout)
        if args.negative_control:
            report['negative_control'] = {}
            for path, expected, incorrect, failure in (
                    (LOGIC, '0x31f4d5, contact, owner', '0x31f4d5, contact + 4, owner', 'stores'),
                    (LOGIC, '0x37cb54, current', '0x37cb50, current', 'access order')):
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
