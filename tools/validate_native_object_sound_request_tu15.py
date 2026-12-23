#!/usr/bin/env python3
"""Differential validation of 18F9B0 and the 18D7FA mixer request."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_frame_misc_replacements as originals

ROOT = Path(__file__).resolve().parents[1]
WORLD = 'src/physics/physics_live_world_tu15.cpp'
SOURCE = 'src/audio/source_object_loop_audio_tu15_generated.cpp'
RESOLVER = 'src/audio/native_tu15_sound_kernels_object_loop.cpp'
UNITS = (
    'tests/native_tu15_object_sound_request_tests.cpp',
    'src/audio/native_tu15_sound_kernels_object_loop_sources.cpp',
    'src/gameplay/objects/raw_datum_pool_identity.cpp',
    'src/runtime/source_runtime_memory.cpp',
    'src/runtime/source_runtime_snapshot_bytes.cpp',
    'src/runtime/source_execution_inputs.cpp',
    'src/assets/cache_file_snapshot.cpp',
)
SOURCES = (*UNITS, WORLD, SOURCE, RESOLVER,
           'tests/native_tu15_object_sound_request_fixture.hpp',
           'src/audio/native_tu15_object_sound_request.hpp',
           'src/audio/native_tu15_object_sound_request_kernel.hpp',
           'src/audio/native_tu15_object_sound_transfer.hpp',
           'src/audio/native_tu15_object_sound_transfer_kernel.hpp',
           'src/gameplay/objects/native_tu15_object_scalar_transfer.hpp',
           'src/gameplay/objects/native_tu15_object_scalar_transfer_kernel.hpp',
           'src/audio/native_tu15_sound_object_loop.hpp',
           'src/audio/native_tu15_sound_kernel.hpp',
           'src/physics/runtime/native_tu15_frame_tick.hpp',
           'src/physics/runtime/native_tu15_required_owner_policy.hpp',
           'src/physics/runtime/physics_contact_runtime_internal.hpp',
           'src/physics/runtime/physics_world_runtime_internal.hpp',
           'src/runtime/source_runtime_object_lookup.hpp',
           'src/runtime/source_runtime_write_protection.inc',
           'include/halo2/source_runtime_write_protection.hpp',
           'include/halo2/source_loop_sound_request_tu15.hpp',
           'tools/native_frame_misc_replacements.py',
           'tools/validate_native_object_sound_request_tu15.py')


def one(pattern, text):
    found = list(re.finditer(pattern, text, re.S | re.M))
    if len(found) != 1:
        raise ValueError(f'Expected one {pattern!r} fragment, got {len(found)}')
    return found[0][0]


def extract(work):
    world = (ROOT / WORLD).read_text()
    fragments = {
        'word': one(r'^std::uint32_t word\(const SourcePhysicsContactMemory.*?^}', world),
        'world': '\n'.join(one(start + r'.*?^    }', world) for start in (
            r'^    template<class Submit>\n    void deliver_loop_sound_request\(',
            r'^    std::uint32_t record\(std::uint32_t pool,std::uint32_t datum\)',
            r'^    \[\[noreturn\]\] void report_actual_root_failure\(')),
        'ordinary': one(r'^        if\(c\.target==0x220c60u && !c\.tail && loop_sound_request_observer.*?^        }',
                        world),
        'resolver': one(r'^    if\(!c.services.required_owner\)throw FormatError\("Object loop callee has no live owner"\);\n'
                        r'    c.services.required_owner\(c.m,\{u32\(c.m,a.gp\[4\]\)-5u,address,false\},a,c.o\);',
                        (ROOT / RESOLVER).read_text()),
    }
    text = (ROOT / SOURCE).read_text()
    parts = [one(r'^std::uint32_t sign_extend\(.*?^}', text),
             one(r'^std::uint32_t audio_view_read\(.*?^}', text)]
    pins = {}
    for name in ('18b580', '18f9b0', '190460', '1904d0', '220640', '18ffb0', '18d5a0', '220c60'):
        body = originals.body(text, name, complete_cfg=True)
        if not body or not originals.admitted(text, name) or body[0] != originals.body(text, name)[0]:
            raise ValueError('Changed TU1.5 body ' + name)
        parts.append(body[0])
        pins[name] = originals.digest(body)
    fragments['original'] = '\n'.join(parts)
    for name, part in fragments.items():
        (work / ('audio_' + name + '.inc')).write_text(part + '\n')
    return pins


def hashes():
    return {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in SOURCES}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cxx', default=os.getenv('CXX', 'c++'))
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--output', type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(dir=os.getenv('HALO2_TEST_SCRATCH')) as directory:
        work = Path(directory)
        binary = work / 'object-audio'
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
        controls = ('', 'HALO2_REFERENCE_FRAME_OBJECT_AUDIO', 'HALO2_REFERENCE_FRAME_OBJECT_SOUND',
                    'HALO2_REFERENCE_NATIVE_FRAME_TICK', 'HALO2_REFERENCE_INSTRUCTION_CALLBACKS',
                    'HALO2_REFERENCE_LITERAL_INSTRUCTIONS', 'HALO2_REFERENCE_SOURCE_CALL_WORD_STORES',
                    'HALO2_INSTRUCTION_CENSUS', 'HALO2_NATIVE_OBJECT_LOOP_PARTS',
                    'HALO2_REFERENCE_WRITE_DISPATCH', 'HALO2_REFERENCE_WORLD_DATUM_LOOKUP')
        for control in controls:
            name = control or 'direct'
            direct = not control or control == 'HALO2_REFERENCE_WORLD_DATUM_LOOKUP'
            result = subprocess.run([binary, 'direct' if direct else 'reference'], text=True,
                                    capture_output=True, timeout=120,
                                    env={**env, 'HALO2_NATIVE_FRAME_TICK_STATS': '1',
                                         **({control: '1'} if control else {})})
            if result.returncode:
                raise RuntimeError(f'{name} failed: {result.stdout}\n{result.stderr}')
            report['checks'][name] = dict(result=json.loads(result.stdout), counts=result.stderr.strip())
        if hashes() != report['source_sha256']:
            raise RuntimeError('Source changed during object-audio validation')
        if args.output:
            args.output.write_text(json.dumps(report, indent=2) + '\n')
        print(json.dumps(report['checks']['direct']))


if __name__ == '__main__':
    main()
