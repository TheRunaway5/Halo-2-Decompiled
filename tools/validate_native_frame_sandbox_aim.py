#!/usr/bin/env python3
"""Check TU1.5 Sandbox aim and firing against the exact production installation."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import native_frame_sandbox_aim as binding
from native_model_marker_lookup_replacements import digest, function
import native_tu15_sse_test_oracle as oracle
from validate_native_update_actions_tu15 import memory_arithmetic

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'src/gameplay/objects/source_sandbox_special_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_frame_sandbox_aim_tests.cpp'
CODE = {
    '1ad7f0': (0x1adc84, '00b15895461833a4e8e94f636018bdd40f832eea0cbf932f1971fa1c3dbbf69e'),
    '1af670': (0x1af7d2, '12dc18c18e52434dda38cc7cf6ffadba26b66b9e48f4ce6703fe321bc0507937'),
    '1af920': (0x1af96b, '60d551731c1e07633824b217a068a7610ed8e8ad33c8a7e1a916e1bba7b90644'),
    '109220': (0x10a680, '31c1a0c90d66f72e1d02b379e2c2c1b2c37d698ade23a93f198d590f0856b4bf'),
    'ff100': (0xff165, 'dcc5600beb9492d1e1b35d2598a4abf5f03f24b821602cadbe93f7aac3750962'),
    '10a680': (0x10a80f, 'a2bd5465ca2ebf1bf0d42aa3898700fa017a0805da77a4b27d89ae0f21b2d88b'),
}
PARTS = (('10a114', '10a13b'), ('10a2b0', '10a2c9'), ('10a379', '10a387'), ('10a395', '10a39a'))


def canonical_source(source, image, sites):
    def part(pc):
        body = re.sub(r'selected\((0x[0-9a-f]+u),s.image\)', r'\1', binding.body(source, pc))
        if pc in ('1ad7f0', '10a680'):
            regs, memory = (19, 4) if pc == '1ad7f0' else (13, 11)
            body = oracle.original_arithmetic(body, image, sites, regs)
            body = memory_arithmetic(body, image, sites, memory)
        return body

    out = ['namespace canonical {', part('1af920'), part('10a680'), part('ff100')]
    # Positive-range cases supply the candidate service result explicitly.
    # Negative and unordered ranges execute the complete authenticated body.
    out += [part('1af670').replace('void run_1af670', 'void range_query', 1),
            'void run_1af670(WorldState &s) { if (!selected_candidate(s)) range_query(s); }', part('1ad7f0')]
    caller = part('109220')
    for start, stop in PARTS:
        fragment = caller[caller.index('if(s.services.instruction){s.services.instruction(0x' + start):
                          caller.index('if(s.services.instruction){s.services.instruction(0x' + stop)]
        out.append(f'void run_{start}(WorldState &s) {{\n' + fragment.rstrip() +
                   ('\nL10a49e:' if start == '10a2b0' else '') + '\nreturn; }')
    out.append('}')
    return '\n'.join(out)


def production_source(output):
    out = ['namespace installed {', binding.body(output, '1af920'), binding.body(output, '10a680'),
           binding.body(output, 'ff100'), binding.body(output, '1af670').replace(
               'void run_1af670', 'void range_query', 1),
           'void run_1af670(WorldState &s) { if (!selected_candidate(s)) range_query(s); }',
           binding.body(output, '1ad7f0')]
    caller = binding.body(output, '109220')
    for (pc, _), marker in zip(PARTS, ('rotate_spread_axis', '::invoke_factory', '::activate_if_requested', '::launch(')):
        line, = [l for l in caller.splitlines() if marker in l]
        out.append(f'void run_{pc}(WorldState &s) {{')
        if pc == '10a114':
            event = 'case 0x10a680u: run_10a680(value); return;'
            assert caller.count(event) == 1
            out.append('halo2::native_tu15_projectile_launch_frame::LaunchFrame launch_frame{s,'
                       '[](WorldState &value, Word target, Word){switch(target){' + event +
                       'default: throw std::logic_error("spread target");}}};')
        out += [line, ('L10a49e: ' if pc == '10a2b0' else '') + 'return; }']
    out.append('}')
    return '\n'.join(out)


def fixture(work, image, sites, env):
    source = SOURCE.read_text()
    for entry, (end, pin) in CODE.items():
        pc = int(entry, 16)
        assert hashlib.sha256(image.read(pc, end - pc)).hexdigest() == pin
    dest = work / 'sandbox.cpp'
    command = [sys.executable, '-B', str(ROOT / 'tools/native_object_lookup_production.py'),
               '--source', str(SOURCE), '--specialize', '--output', str(dest)]
    subprocess.run(command, check=True, cwd=ROOT, env=env)
    output = dest.read_text()
    receipt = json.loads(dest.with_suffix('.operands.json').read_text())
    assert digest(output) == receipt['specialized_sha256']
    assert receipt['native_frame_owners'].items() >= binding.OWNERS.items()
    assert binding.install(source, output) == (output, binding.OWNERS)
    for raw, bound in (
            (source.replace('0x1ad916u', '0x1ad917u'), output),
            (source.replace(binding.STATE, binding.STATE + 'int field;\n'), output),
            (source, output.replace(binding.ALIAS, '')),
            (source, output.replace('case 0x1adbf3u: goto L1adbf3;', 'case 0x1adbf3u: goto L1adc1e;')),
            (source, output.replace('run_ff100(live);', 'run_ff100(live); return;')),
            (source, output.replace('case 0x10a680u: run_10a680(value);', 'case 0x10a680u: run_1af920(value);'))):
        try:
            binding.install(raw, bound)
        except ValueError:
            continue
        raise AssertionError('Changed Sandbox owner accepted')
    constants = ','.join(f'{{{p},{int.from_bytes(image.read(p, 4), "little")}}}'
                         for p in (0x46a0cc, 0x46a0d0, 0x46a0e8, 0x46a0ec, 0x46a270))
    bodies = ['constexpr Word constants[][2]{' + constants + '};']
    bodies += [function(source, pc) for pc in ('native_fcos', 'native_fsin', 'native_single_spill')]
    # Existing hardware-qualified prologue PUSHes commit ESP after an
    # accepted write. The generated canonical body debits it earlier.
    # For interrupted accesses compare against the exact pre-change caller.
    retained = output.replace(binding.hook(), '')
    for pc in binding.CONTINUATIONS:
        retained = retained.replace(binding.label(pc), binding.label(pc).split('\n')[1], 1)
    assert digest(binding.body(retained, '1ad7f0')) == binding.PINS['1ad7f0'][1]
    bodies += [canonical_source(source, image, sites), production_source(output),
               production_source(retained).replace('namespace installed', 'namespace retained')]
    return '\n'.join(bodies), digest(output)


def main():
    if not __debug__:
        raise RuntimeError('Requires Python assertions')
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler', default=os.environ.get('CXX', 'c++'))
    p.add_argument('--xbe', type=Path, required=True)
    p.add_argument('--cases', type=int, default=2048)
    p.add_argument('--sanitize', action='store_true')
    p.add_argument('--summary', type=Path)
    p.add_argument('--negative-control', action='store_true')
    args = p.parse_args()
    if args.cases < 64:
        p.error('Requires at least 64 directed cases')
    image = oracle.authenticated_image(args.xbe)
    paths = [TEST, SOURCE, Path(__file__), Path(binding.__file__), Path(oracle.__file__)]
    paths += [ROOT / 'src/gameplay/weapons' / ('native_tu15_' + name + '.hpp') for name in (
        'frame_firing', 'frame_aim', 'frame_launch', 'projectile_birth', 'projectile_player_aim_entry',
        'projectile_launch_frame', 'instant_projectile_launch', 'projectile_spread_angle')]
    report = dict(inputs={str(path.relative_to(ROOT)): hashlib.sha256(path.read_bytes()).hexdigest() for path in paths},
                  xbe=oracle.IMAGE_SHA256, code=CODE, scalar_sites={}, runs={})
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as scratch:
        work = Path(scratch)
        env = dict(os.environ, TMPDIR=scratch)
        env.pop('HALO2_REFERENCE_FRAME_FIRING', None)
        fixture_text, report['production'] = fixture(work, image, report['scalar_sites'], env)
        (work / 'firing.inc').write_text(fixture_text)
        report['fixture'] = digest(fixture_text)
        flags = ['-O1', '-fno-omit-frame-pointer', '-fsanitize=address,undefined',
                 '-fno-sanitize-recover=all'] if args.sanitize else ['-O2']
        binary = work / 'test'
        command = [args.compiler, '-std=c++20', '-ffp-contract=off', '-fno-fast-math', *flags,
                   '-I', str(work), '-I', str(ROOT / 'src'), '-I', str(ROOT / 'include'), str(TEST),
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-o', str(binary)]
        report['command'] = [arg.replace(scratch, '$SCRATCH') for arg in command]
        subprocess.run(command, check=True, env=env)
        for mode in ('native', 'reference'):
            result = subprocess.run([binary, str(args.cases), mode], env=env, capture_output=True, text=True, cwd=work)
            if result.stderr:
                print(result.stderr, file=sys.stderr)
            result.check_returncode()
            print(mode, result.stdout.strip(), flush=True)
            report['runs'][mode] = json.loads(result.stdout)
        if args.negative_control:
            report['rejected'] = []
            for name, good, bad in (('aim', 'Field{0x1ad916, 0x88, 4, 0x1ad91b}',
                                     'Field{0x1ad916, 0x88, 4, 0x1ad91c}'),
                                    ('launch', 'Field{0xff125, 0, 4, g[esi]}', 'Field{0xff125, 0, 4, g[edi]}')):
                src = ROOT / 'src/gameplay/weapons' / ('native_tu15_frame_' + name + '.hpp')
                target = work / src.relative_to(ROOT / 'src')
                target.parent.mkdir(exist_ok=True, parents=True)
                text = src.read_text()
                assert text.count(good) == 1
                target.write_text(text.replace(good, bad))
                subprocess.run(command, check=True, env=env)
                result = subprocess.run([binary, '64', 'native'], env=env, capture_output=True, text=True, cwd=work)
                assert result.returncode and 'firing mismatch' in result.stderr
                target.unlink()
                report['rejected'].append(name)
    if args.summary:
        args.summary.parent.mkdir(exist_ok=True, parents=True)
        args.summary.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
