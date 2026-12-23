#!/usr/bin/env python3
"""Compare private strip rendering and live weather lookups with Xbox TU1.5."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

import native_frame_contrail as binding
from native_model_marker_lookup_replacements import digest, function
from native_selected_operand_binding import require_selected_identity
import native_tu15_sse_test_oracle as oracle
from native_vehicle_remainder_replacements import SOURCE as MATH, SOURCE_PIN as MATH_PIN

ROOT = Path(__file__).resolve().parents[1]
TEST = ROOT / 'tests/native_tu15_frame_contrail_tests.cpp'
HEADER = ROOT / 'src/rendering/effects/native_tu15_frame_contrail.hpp'
SOURCE = HEADER.parent / 'source_contrail_geometry_tu15_generated.cpp'
LIVE = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
FIXTURE = ROOT / 'tests/fixtures/contrail_geometry_tu15_original.json'
FIXTURE_SHA = '03c1c49febcf13a2cd5c8fc7c461533885c1eedae6dd11417406e1141170f6c4'
# End-exclusive original extent, register SSE checks and original code.
CODE = {
    '42ce0': (0x436ee, 35, '962ae0a4fc6214152cc03c28ac7808c85c8fa6e293af388fc7e63b2e825b84f3'),
    '42c40': (0x42cd1, 0, 'e6a2ca0aa4690fc88d58544ea4e0f759c55d083c955d38527c044372beb50175'),
    'bcd80': (0xbcde1, 0, 'caa4325084e26b5ef9e90dd05aa66ec700608ffd5c2e647ddacc3922e5a2ac8f'),
    '17f8a0': (0x17f990, 5, 'd93b60638524076a34556081c9efa7e2db3fde016c179a433d123a003d92189e'),
    '219330': (0x2198c4, 36, 'e7bac8523818a84fed711bf5d347aa4bfbcd49c2c77ac281b7873b8a13d191c3'),
    '219e00': (0x219e3c, 0, 'ff11474a01ccfb0aedf65a67647295c2edd4bc65e81f69916ef2170afa2da086'),
    '219e40': (0x219f89, 4, 'de38826dbb7444e74bcb55454f523783a6cc7decb2f3b63d286cdea6787f24de'),
    '21a2a0': (0x21a3cd, 5, '7f5c3c990c87848a18f6fbea57862a77b25145b48c5dbd957d3e96f9dbc51b3b'),
    '11e600': (0x11e656, 0, '8a36c397882acdbb0d746a7adf23512e42d8f6dc5a9217f4ee0bd701f4c88a1b'),
    '14cdb0': (0x14ce2b, 2, '1767d1a475f732a5dbffddb319a4109ad30f21e88b0f2af70b3bf75961ebf041'),
}
EXTRA = {
    '17f8a0': '925b7891ae29f5273d4d6de69afd58d7b6ceaefbd9cee215e6002171cb6a11a0',
    '21a2a0': 'a1405fd96e4b95b56c481d442267c9f4834a45465639be8860f44d03156cc265',
    '11e600': 'd858ebbe82775ad8e8fed77aa83bb7790a781a4bef9a0c6dc2a4e2d3d48dc30d',
    '14cdb0': 'ae6e28e1fe04b4c93b8268867d938250adfdf54426c0296f815db0d74de106b8',
}


def fixture(work):
    raw = FIXTURE.read_bytes()
    assert hashlib.sha256(raw).hexdigest() == FIXTURE_SHA
    data = json.loads(raw)
    assert data['entry'] == 0x42ce0 and data['original_sha256'] == oracle.IMAGE_SHA256
    assert len(data['cases']) == 229
    # Keep only the input banks and independently captured output for the
    # strict fixture. The runner also compares the whole relocated stack.
    strips = work / 'strips.bin'
    with strips.open('wb') as stream:
        def words(*values):
            stream.write(struct.pack(f'<{len(values)}I', *values))
        words(len(data['cases']))
        for c in data['cases']:
            initial = {x['address']: bytes.fromhex(x['hex']) for x in c['initial_banks']}
            expected = {x['address']: bytes.fromhex(x['hex']) for x in c['final_banks']}
            words(*c['entry_gp'], *c['exit_gp'], c['eflags'])
            for lane in c['exit_xmm']:
                stream.write(bytes.fromhex(lane)[::-1])
            words(c['instructions'].count(0x430c7), c['instructions'].count(0x43573),
                  c['instructions'].count(0x17f8e9), len(initial))
            for address, bank in initial.items():
                words(address, len(bank))
                stream.write(bank)
            vertices = expected[0x2408000]
            words(len(vertices))
            stream.write(vertices)
    return strips


def prepare(work, image, report, env):
    generated = work / SOURCE.name
    subprocess.run([sys.executable, '-B', ROOT / 'tools/specialize_native_operands.py', '--source', SOURCE,
                    '--output', generated], check=True, env=env, cwd=ROOT, stdout=subprocess.DEVNULL)
    canonical = SOURCE.read_text()
    output = generated.read_text()
    receipt = json.loads(generated.with_suffix('.operands.json').read_text())
    assert digest(output) == receipt['specialized_sha256'] and binding.install(canonical, output) == output
    for pc, description in binding.OWNERS.items():
        assert receipt['native_frame_owners'][pc] == description and pc not in receipt['native_partial_frame_owners']
    for pc, description in binding.PARTIAL.items():
        assert receipt['native_partial_frame_owners'][pc] == description
    report['prepared'] = digest(output)

    live = LIVE.read_text()
    math = (ROOT / MATH).read_text()
    assert digest(math) == MATH_PIN
    prologue = canonical[canonical.index('using namespace physics_world_runtime_detail;'):
                         canonical.index('static void run_42c40(')]
    assert prologue in output
    headers = [line for line in output.splitlines() if line.startswith('#include "rendering/effects/')]
    text = headers + ['#include "physics/vehicles/physics_vehicle_motion_math_internal.hpp"',
                      'namespace test_math {', 'using namespace halo2;',
                      math[math.index('using namespace physics_vehicle_motion_math_detail;'):
                           math.index('} // namespace\nvoid source_run_')], '}',
                      'namespace comparison {', 'using namespace halo2;', prologue]
    original, prepared, services = [], [], []
    for name, (stop, count, pin) in CODE.items():
        start = int(name, 16)
        assert hashlib.sha256(image.read(start, stop - start)).hexdigest() == pin
        service = name in ('11e600', '14cdb0')
        raw = function(live if service else canonical, 'run_' + name)
        assert digest(raw) == (EXTRA[name] if name in EXTRA else binding.PINS[name][0])
        if not service:
            require_selected_identity(canonical, raw, {binding.RESOLVER})
        raw = oracle.original_arithmetic(raw, image, report['operations'], count)
        if service:
            services.append(raw)
        else:
            original.append(raw)
            prepared.append(function(output, 'run_' + name))
    for mode, entries in (('original', original), ('installed', prepared), ('location', services)):
        text.append('namespace ' + mode + ' {')
        text += [entry.split(' &s) {')[0] + ' &);' for entry in entries]
        # For this subset all local children are static calls. The only
        # dispatcher edges leave this unit for the required World services.
        text.append('static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {'
                    's.required(site, target, tail);}')
        text.extend(entries)
        text.append('}')
    text.append('}')
    return '\n'.join(text)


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
    paths = [TEST, HEADER, Path(__file__), Path(binding.__file__), Path(oracle.__file__),
             SOURCE, ROOT / MATH, FIXTURE, HEADER.parent / 'native_tu15_contrail_draw_memory.hpp',
             HEADER.parent / 'native_tu15_contrail_effect_launch.hpp', HEADER.parent / 'source_contrail_draw.cpp',
             ROOT / 'src/physics/runtime/native_tu15_frame_stores.hpp']
    report = dict(inputs={str(path.relative_to(ROOT)): hashlib.sha256(path.read_bytes()).hexdigest() for path in paths},
                  xbe=oracle.IMAGE_SHA256, code=CODE, operations={}, runs={})
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as scratch:
        work = Path(scratch)
        env = dict(os.environ, TMPDIR=scratch)
        for var in list(env):
            if var.startswith('HALO2_REFERENCE_CONTRAIL') or var == 'HALO2_REFERENCE_FRAME_CONTRAIL':
                env.pop(var)
        strips = fixture(work)
        source = prepare(work, image, report, env)
        (work / 'contrails.inc').write_text(source)
        report['fixture'] = digest(source)
        flags = ['-O1', '-fno-omit-frame-pointer', '-fsanitize=address,undefined',
                 '-fno-sanitize-recover=all'] if args.sanitize else ['-O2']
        binary = work / 'test'
        command = [args.compiler, '-std=c++20', '-ffp-contract=off', '-fno-fast-math', '-frounding-math', *flags,
                   '-I', str(work), '-I', str(ROOT / 'src'), '-I', str(ROOT / 'include'), str(TEST),
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-o', str(binary)]
        report['command'] = [arg.replace(scratch, '$SCRATCH') for arg in command]
        subprocess.run(command, check=True, env=env)
        for mode in ('native', 'reference'):
            result = subprocess.run([binary, str(args.cases), mode, strips], env=env, capture_output=True, text=True, cwd=work)
            if result.stderr:
                print(result.stderr, file=sys.stderr)
            result.check_returncode()
            print(mode, result.stdout.strip(), flush=True)
            report['runs'][mode] = json.loads(result.stdout)
        if args.negative_control:
            report['rejected'] = []
            shadow = work / HEADER.relative_to(ROOT / 'src')
            shadow.parent.mkdir(exist_ok=True, parents=True)
            for good, wrong in (('q.disabled ? 0x219f56 : 0x219f74, 0x48, x',
                                 'q.disabled ? 0x219f56 : 0x219f74, 0x48, y'),
                                ('std::bit_cast<float>(unity)', 'std::bit_cast<float>(unity ^ 0x800000u)')):
                text = HEADER.read_text()
                assert text.count(good) == 1
                shadow.write_text(text.replace(good, wrong))
                subprocess.run(command, check=True, env=env)
                result = subprocess.run([binary, '64', 'native', strips], env=env, capture_output=True, text=True, cwd=work)
                assert result.returncode and 'contrail mismatch' in result.stderr
                report['rejected'].append(wrong)
    if args.summary:
        args.summary.parent.mkdir(exist_ok=True, parents=True)
        args.summary.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
