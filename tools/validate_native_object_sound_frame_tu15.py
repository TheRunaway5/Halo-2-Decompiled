#!/usr/bin/env python3
"""Exercise 18EE50's two register calls in their original frame and mixer context."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile

import validate_native_object_sound_request_tu15 as request
import validate_native_object_sound_transfer_tu15 as children

ROOT = request.ROOT
UNITS = tuple(dict.fromkeys((
    'tests/native_tu15_object_sound_frame_tests.cpp',
    'src/audio/native_tu15_sound_kernels_object_loop_frame.cpp',
    'src/rendering/effects/source_effect_compiled_symbols_tu15.cpp',
    *request.UNITS[1:], *children.RUNTIME)))
SOURCES = (*UNITS, *request.SOURCES, *children.SOURCES,
           'src/rendering/effects/source_object_function_symbols_tu15.inc',
           *(f'src/gameplay/objects/native_tu15_object_{name}.hpp' for name in (
               'function_scalar_source_owner', 'function_scalar_frame', 'function_scalar_kernel',
               'scalar_transfer', 'scalar_transfer_kernel')),
           'tools/validate_native_object_sound_frame_tu15.py')


def extract(work):
    pins = request.extract(work)
    text = (ROOT / request.SOURCE).read_text()
    frame = request.originals.body(text, '18ee50', complete_cfg=True)
    if not frame or not request.originals.admitted(text, '18ee50'):
        raise ValueError('Changed TU1.5 frame')
    pins['18ee50'] = request.originals.digest(frame)
    (work / 'audio_original_frame.inc').write_text(frame[0] + '\n')
    # Compile both the live BCB70 binding and its full instruction path.
    live = (ROOT / children.LIVE).read_text()
    helpers = []
    for name in ('10de40', '10fb70', 'bcb70'):
        found = request.originals.body(live, name)
        if not found:
            raise ValueError('Missing scalar helper ' + name)
        pins[name] = request.originals.digest(found)
        body = found[0]
        literal = 'static void run_' + name + '(WorldState &s) {\n' + body[body.index('if(s.services.instruction)'):]
        if name == 'bcb70':
            if 'native_object_function_scalar_owner_detail::bridge<' not in body:
                raise ValueError('Missing scalar binding')
            helpers.append('namespace bound {\n' + body + '\n}')
            helpers.append('namespace literal {\n' + literal + '\n}')
        else:
            helpers.append(literal)
    (work / 'audio_scalar.inc').write_text('\n'.join(helpers) + '\n')
    prepared = (children.prepare(work, kind, source, None) for kind, source in (
        ('map', children.MAP), ('model', children.MODEL),
        ('sandbox', children.SANDBOX), ('particle', children.PARTICLE)))
    return dict(original=pins, children=children.extract(work, *prepared))


def hashes():
    return {p: children.digest(ROOT / p) for p in dict.fromkeys(SOURCES)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cxx', default=os.getenv('CXX', 'c++'))
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--output', type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(dir=os.getenv('HALO2_TEST_SCRATCH')) as directory:
        work = Path(directory)
        binary = work / 'audio-frame'
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
        env.update(HALO2_TEST_SCRATCH=directory, TMPDIR=directory, TMP=directory, TEMP=directory)
        flags = ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer',
                 '-fno-sanitize-recover=all'] if args.sanitizers else ['-O3']
        command = [args.cxx, '-std=c++20', '-DNDEBUG', *flags, '-ffunction-sections', '-fdata-sections',
                   '-Wl,--gc-sections', '-pthread', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'), '-I' + directory,
                   *(str(ROOT / unit) for unit in UNITS), '-o', str(binary)]
        report = dict(compiler_command=command, source_sha256=hashes(), bodies=extract(work), checks={})
        subprocess.run(command, env=env, check=True, timeout=480)
        controls = ('', 'HALO2_REFERENCE_FRAME_AUDIO_EMITTERS', 'HALO2_REFERENCE_FRAME_OBJECT_AUDIO',
                    'HALO2_REFERENCE_FRAME_OBJECT_SOUND', 'HALO2_REFERENCE_NATIVE_FRAME_TICK',
                    'HALO2_REFERENCE_FRAME_OBJECT_LEAVES', 'HALO2_REFERENCE_OBJECT_ROOT',
                    'HALO2_VERIFY_OBJECT_ROOT', 'HALO2_REFERENCE_FRAME_OBJECT_MARKER',
                    'HALO2_REFERENCE_INSTRUCTION_CALLBACKS', 'HALO2_REFERENCE_LITERAL_INSTRUCTIONS',
                    'HALO2_REFERENCE_SOURCE_CALL_WORD_STORES', 'HALO2_INSTRUCTION_CENSUS',
                    'HALO2_NATIVE_OBJECT_LOOP_PARTS', 'HALO2_REFERENCE_WRITE_DISPATCH',
                    'HALO2_REFERENCE_PLAYER_RELATION', 'HALO2_REFERENCE_OBJECT_SCALAR_TRANSFER',
                    'HALO2_REFERENCE_OBJECT_FUNCTION_SCALAR')
        for control in controls:
            name = control or 'direct'
            mode = {'': 'direct', 'HALO2_REFERENCE_FRAME_OBJECT_LEAVES': 'leaves',
                    'HALO2_REFERENCE_OBJECT_ROOT': 'root', 'HALO2_VERIFY_OBJECT_ROOT': 'root',
                    'HALO2_REFERENCE_FRAME_OBJECT_MARKER': 'marker',
                    'HALO2_REFERENCE_OBJECT_SCALAR_TRANSFER': 'scalar',
                    'HALO2_REFERENCE_OBJECT_FUNCTION_SCALAR': 'scalar'}.get(control, 'reference')
            result = subprocess.run([binary, mode], text=True, capture_output=True, timeout=120,
                                    env={**env, 'HALO2_NATIVE_FRAME_TICK_STATS': '1',
                                         **({control: '1'} if control else {})})
            if result.returncode:
                raise RuntimeError(f'{name} failed: {result.stdout}\n{result.stderr}')
            report['checks'][name] = dict(result=json.loads(result.stdout), counts=result.stderr.strip())
        if hashes() != report['source_sha256']:
            raise RuntimeError('Source changed during audio frame validation')
        if args.output:
            args.output.write_text(json.dumps(report, indent=2) + '\n')
        print(json.dumps(report['checks']['direct']))


if __name__ == '__main__':
    main()
