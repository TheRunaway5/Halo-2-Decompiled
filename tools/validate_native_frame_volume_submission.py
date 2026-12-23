#!/usr/bin/env python3
"""Compare the installed scene volume, class and signed shadow sort entries."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import native_frame_volume_submission as volume
from native_model_marker_lookup_replacements import digest, function
import native_tu15_sse_test_oracle as oracle

ROOT = Path(__file__).resolve().parents[1]
TEST = ROOT / 'tests/native_tu15_frame_volume_submission_tests.cpp'
HEADER = ROOT / 'src/rendering/native_tu15_frame_volume_submission.hpp'
SOURCES = (
    ('renderer/source_scene_device_constructor_tu15_generated.cpp', 'native_object_lookup_production.py',
     '--specialize', ('42840', 'a9be0')),
    ('shadows/source_shadow_frame_tu15_generated.cpp', 'specialize_native_operands.py',
     '--bind-full-stack-probe', ('176240',)),
)
CODE = {
    '42840': (0x4298b, 'cff61c9b42ed363417d91c9d60c7e469fcdce46c214f58ced702119af6eb63cc'),
    'a9be0': (0xa9be6, '4becd086c8729211c845a4bf1497d75a688c76b952462edfe7f7b5a56f63b399'),
    '176240': (0x17626e, '16cf3e3da491a99adc3fda5e3f3989f3d116c456d805bb1a9af38f4c52874707'),
}


def prepare(work, image, report, env):
    parts = []
    for relative, script, option, entries in SOURCES:
        source = ROOT / 'src/rendering' / relative
        generated = work / source.name
        subprocess.run([sys.executable, '-B', ROOT / 'tools' / script, '--source', source, option,
                        '--output', generated], check=True, env=env, cwd=ROOT, stdout=subprocess.DEVNULL)
        canonical = source.read_text()
        output = generated.read_text()
        receipt = json.loads(generated.with_suffix('.operands.json').read_text())
        assert digest(output) == receipt['specialized_sha256']
        report['owners'][relative] = [digest(canonical), digest(output)]
        for name in entries:
            pc = int(name, 16)
            end, sha = CODE[name]
            assert hashlib.sha256(image.read(pc, end - pc)).hexdigest() == sha
            assert receipt['native_frame_owners'][name] == volume.OWNERS[name][1]
            owner = 'run_' + name
            raw = function(canonical, owner)
            assert digest(raw) == volume.OWNERS[name][2]
            raw = re.sub(r'selected\((0x[a-f0-9]+u),s.image\)', r'\1', raw)
            if name == '42840':
                raw = oracle.original_arithmetic(raw, image, report['operations'], 5)
            prepared = function(output, owner)
            hook = f'    if (halo2::native_frame_volume::Frame<WorldState>{{s}}.{volume.OWNERS[name][0]}()) return;\n'
            assert prepared.count(hook) == 1 and digest(prepared.replace(hook, '')) == volume.OWNERS[name][3]
            parts += ['namespace original {', raw, '}', 'namespace installed {', prepared, '}']
    return '\n'.join(parts)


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
    paths = [TEST, HEADER, Path(__file__), Path(volume.__file__), Path(oracle.__file__),
             ROOT / 'src/rendering/renderer/native_tu15_render_table_access.hpp',
             ROOT / 'src/physics/runtime/native_tu15_frame_stores.hpp']
    report = dict(inputs={str(path.relative_to(ROOT)): hashlib.sha256(path.read_bytes()).hexdigest() for path in paths},
                  xbe=oracle.IMAGE_SHA256, code=CODE, operations={}, owners={}, runs={})
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as scratch:
        work = Path(scratch)
        env = dict(os.environ, TMPDIR=scratch)
        env.pop('HALO2_REFERENCE_FRAME_VOLUMES', None)
        source = prepare(work, image, report, env)
        (work / 'volumes.inc').write_text(source)
        report['fixture'] = digest(source)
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
            shadow = work / HEADER.relative_to(ROOT / 'src')
            shadow.parent.mkdir(exist_ok=True, parents=True)
            for good, wrong in (('Field{0x4296d, 0x6c, 4, position.z}', 'Field{0x4296d, 0x6c, 4, position.y}'),
                                ('Word(!flags.zf && flags.sf == flags.of)', 'Word(flags.sf != flags.of)')):
                text = HEADER.read_text()
                assert text.count(good) == 1
                shadow.write_text(text.replace(good, wrong))
                subprocess.run(command, check=True, env=env)
                result = subprocess.run([binary, '64', 'native'], env=env, capture_output=True, text=True, cwd=work)
                assert result.returncode and 'volume mismatch' in result.stderr
                report['rejected'].append(wrong)
    if args.summary:
        args.summary.parent.mkdir(exist_ok=True, parents=True)
        args.summary.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
