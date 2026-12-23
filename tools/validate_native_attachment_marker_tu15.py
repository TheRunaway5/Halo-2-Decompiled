#!/usr/bin/env python3
"""Compare the 41970 marker handoff against the original caller and dispatched native owners."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import statistics
import subprocess
import tempfile

import native_frame_misc_replacements as misc

ROOT = Path(__file__).resolve().parents[1]
MODEL = 'src/rendering/models/source_model_render_tu15_generated.cpp'
WORLD = 'src/physics/physics_live_world_tu15.cpp'
TEST = 'tests/native_tu15_frame_attachment_marker_tests.cpp'
RUNTIME = ('src/gameplay/weapons/native_weapon_effect_dispatch_tu15.cpp',
           'src/runtime/source_runtime_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
           'src/assets/cache_file_snapshot.cpp', 'src/rendering/models/native_tu15_render_object_ownership.cpp',
           'src/rendering/models/native_tu15_render_object_ownership_binding.cpp')
SOURCES = (MODEL, WORLD, TEST, *RUNTIME, 'tools/validate_native_attachment_marker_tu15.py',
           'tools/native_frame_misc_replacements.py', 'src/physics/runtime/native_tu15_frame_attachment.hpp',
           'src/physics/runtime/native_tu15_frame_attachment_kernel.hpp',
           'src/physics/runtime/native_tu15_attachment_schedule.hpp',
           'src/physics/runtime/native_tu15_attachment_schedule_systems.hpp',
           'src/physics/runtime/native_tu15_required_owner_policy.hpp',
           'src/physics/runtime/native_tu15_object_tick.hpp',
           'src/physics/runtime/physics_contact_runtime_internal.hpp',
           'src/physics/runtime/native_tu15_frame_gather_kernel.hpp',
           'src/physics/runtime/native_tu15_frame_marker_product.hpp',
           'src/physics/runtime/native_tu15_frame_marker_emission.hpp',
           'src/gameplay/weapons/native_tu15_frame_marker.hpp',
           'src/gameplay/weapons/native_tu15_frame_marker_kernel.hpp',
           'src/gameplay/weapons/native_tu15_frame_marker_lookup.hpp',
           'src/gameplay/weapons/native_weapon_marker_matrix_tu15_internal.hpp',
           'src/gameplay/weapons/native_weapon_marker_matrix_kernel_tu15_internal.hpp',
           'src/gameplay/weapons/native_weapon_marker_emit_kernel_tu15_internal.hpp',
           'src/audio/native_tu15_object_sound_transfer.hpp',
           'src/runtime/source_runtime_write_protection.inc')
CONTROLS = ('FRAME_ATTACHMENT_MARKER', 'FRAME_ATTACHMENTS', 'FRAME_MARKERS', 'WEAPON_MARKER_MATRIX',
            'MARKER_OWNER', 'OBJECT_PARENT_MODE', 'FRAME_MARKER_LOOKUP', 'MODEL_MARKER_LOOKUP',
            'FRAME_MARKER_EMISSION', 'WEAPON_MARKER_EMISSION', 'NATIVE_FRAME_TICK')
STATS = 'HALO2_NATIVE_FRAME_TICK_STATS'


def hashes():
    return {path: hashlib.sha256((ROOT / path).read_bytes()).hexdigest() for path in SOURCES}


def prepare(directory):
    model = (ROOT / MODEL).read_text()
    if not misc.admitted(model, '41970'):
        raise ValueError('Changed TU1.5 41970')
    body = misc.body(model, '41970')
    lines = [line for line in body[0].splitlines() if re.match(
        r'^if\(s.services.instruction\)\{s.services.instruction\(0x41a(?:17|19|1a|1b|1d|21)u\);', line)]
    if len(lines) != 6 or 'dispatch(s,target,0x41a21u,false)' not in lines[-1]:
        raise ValueError('Changed marker caller')
    (directory / 'attachment_marker_call.inc').write_text('\n'.join(lines) + '\n')
    world = (ROOT / WORLD).read_text()
    if 'native_frame_attachment::submit_marker' not in world or 'transform_gather.emplace(' not in world:
        raise ValueError('Missing live render binding')
    return misc.digest(body)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cxx', default=os.getenv('CXX', 'c++'))
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--timing', type=int, default=0, help='paired rounds without diagnostic counters')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    report = dict(sources=hashes())
    with tempfile.TemporaryDirectory(dir=os.getenv('HALO2_TEST_SCRATCH')) as work:
        directory = Path(work)
        binary = directory / 'attachment-marker'
        report['caller'] = prepare(directory)
        env = {key: value for key, value in os.environ.items() if not key.startswith('HALO2_')}
        env.update(TMPDIR=work, HALO2_TEST_SCRATCH=work)
        flags = [args.cxx, '-std=c++20', '-DNDEBUG', '-O1' if args.sanitizers else '-O3',
                 '-ffunction-sections', '-fdata-sections', '-pthread', '-fno-fast-math', '-ffp-contract=off',
                 '-frounding-math', '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'), '-I' + work]
        if args.sanitizers:
            flags.extend(['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-fno-sanitize-recover=all'])
        obj = str(directory / 'attachment-marker.o')
        report['commands'] = [[*flags, '-Werror', '-c', str(ROOT / TEST), '-o', obj],
                              [*flags, obj, *(str(ROOT / path) for path in RUNTIME),
                               '-Wl,--gc-sections', '-o', str(binary)]]
        for command in report['commands']:
            subprocess.run(command, env=env, check=True, timeout=540)
        report['cases'] = {}
        for key in ('direct', *CONTROLS):
            options = {} if key == 'direct' else {'HALO2_REFERENCE_' + key: '1'}
            result = subprocess.run([str(binary), '256' if not options else '2'], env={**env, STATS: '1', **options},
                                    text=True, capture_output=True, timeout=90)
            if result.returncode:
                raise RuntimeError(f'{key} failed\n{result.stdout}\n{result.stderr}')
            fields = result.stdout.split()
            counts = dict(zip(fields[::2], map(int, fields[1::2]), strict=True))
            if bool(counts['direct']) != (key == 'direct'):
                raise ValueError(f'unexpected direct entry in {key}')
            report['cases'][key] = dict(counts=counts, stats=result.stderr.splitlines())
            print(key, result.stdout.strip(), flush=True)
        if args.timing:
            result = subprocess.run([str(binary), 'timing', str(args.timing)], env=env, check=True,
                                    text=True, stdout=subprocess.PIPE, timeout=150)
            report['timing_ns_per_call'] = {}
            for label in ('one', 'absent'):
                pairs = []
                for line in result.stdout.splitlines():
                    _, case, ordinary, direct, count = line.split()
                    if case == label:
                        pairs.append([int(ordinary) / int(count), int(direct) / int(count)])
                if len(pairs) != args.timing:
                    raise ValueError('incomplete timing pairs')
                paired = [a - b for a, b in pairs]
                summary = dict(ordinary=statistics.median(a for a, _ in pairs),
                               direct=statistics.median(b for _, b in pairs),
                               paired_savings=statistics.median(paired), faster=sum(p > 0 for p in paired))
                print(label, summary)
                report['timing_ns_per_call'][label] = dict(summary=summary, samples=pairs)
        if report['sources'] != hashes():
            raise ValueError('Sources changed during attachment validation')
    if args.report:
        args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
