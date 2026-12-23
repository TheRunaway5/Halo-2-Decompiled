#!/usr/bin/env python3
"""Compare the five live 18F9B0 callers with the TU1.5 marker and prepared owners."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import statistics
import subprocess
import sys
import tempfile

import native_frame_misc_replacements as misc
import native_frame_object_sound as binding

ROOT = Path(__file__).resolve().parents[1]
MAP = 'src/runtime/source_map_world_support_tu15_generated.cpp'
MODEL = 'src/rendering/models/source_model_render_tu15_generated.cpp'
SANDBOX = 'src/gameplay/objects/source_sandbox_special_tu15_generated.cpp'
PARTICLE = 'src/rendering/effects/source_effect_particle_frame_tu15_generated.cpp'
LIVE = 'src/physics/physics_live_support_tu15_generated.cpp'
AUDIO = 'src/audio/native_tu15_sound_kernels_object_loop_sources.cpp'
RESOLVER = 'src/audio/native_tu15_sound_kernels_object_loop.cpp'
TEST = 'tests/native_tu15_object_sound_transfer_tests.cpp'
RUNTIME = ('src/gameplay/weapons/native_weapon_effect_dispatch_tu15.cpp',
           'src/runtime/source_runtime_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
           'src/assets/cache_file_snapshot.cpp', 'src/rendering/models/native_tu15_render_object_ownership.cpp',
           'src/rendering/models/native_tu15_render_object_ownership_binding.cpp')
SOURCES = (MAP, MODEL, SANDBOX, PARTICLE, LIVE, AUDIO, RESOLVER, TEST, *RUNTIME, 'src/physics/physics_live_world_tu15.cpp',
           'src/audio/native_tu15_object_sound_leaves.hpp', 'src/audio/native_tu15_sound_object_loop.hpp',
           'src/rendering/native_observed_object_root_location.hpp', 'include/halo2/detail/native_object_root_location.hpp',
           'src/rendering/effects/native_tu15_packed_color.hpp', 'src/rendering/effects/native_tu15_packed_color_systems.hpp',
           'src/physics/runtime/physics_contact_runtime_internal.hpp', 'src/physics/runtime/native_tu15_object_tick.hpp',
           'src/physics/runtime/physics_step_internal.hpp', 'src/physics/runtime/physics_solver_internal.hpp',
           'src/runtime/source_runtime_write_protection.inc', 'include/halo2/source_runtime_write_protection.hpp',
           'src/gameplay/weapons/native_weapon_marker_matrix_tu15_internal.hpp',
           'src/gameplay/weapons/native_weapon_marker_matrix_kernel_tu15_internal.hpp',
           'src/gameplay/weapons/native_tu15_frame_marker_kernel.hpp',
           'src/audio/native_tu15_object_sound_transfer.hpp', 'src/audio/native_tu15_object_sound_transfer_kernel.hpp',
           'src/audio/native_tu15_object_sound_request.hpp', 'src/audio/native_tu15_object_sound_request_kernel.hpp',
           'src/gameplay/objects/native_tu15_object_scalar_transfer.hpp',
           'src/gameplay/objects/native_tu15_object_scalar_transfer_kernel.hpp',
           'src/physics/runtime/native_tu15_player_relation.hpp',
           'src/physics/runtime/native_tu15_player_relation_transfer_kernel.hpp',
           'src/rendering/models/native_tu15_model_light_source.hpp', 'tools/native_frame_object_sound.py',
           'tools/validate_native_object_sound_transfer_tu15.py', 'tools/specialize_native_operands.py')
REFERENCE = 'HALO2_REFERENCE_FRAME_OBJECT_SOUND'
STATS = 'HALO2_NATIVE_FRAME_TICK_STATS'


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def one(pattern, text):
    matches = list(re.finditer(pattern, text, re.S | re.M))
    if len(matches) != 1:
        raise ValueError(f'Expected one authentic fragment {pattern!r}, got {len(matches)}')
    return matches[0][0]


def prepare(directory, kind, source, prepared):
    if prepared:
        return prepared
    output = directory / Path(source).name
    if kind in ('model', 'sandbox'):
        script, flags = 'native_object_lookup_production.py', ['--specialize']
    else:
        script = 'specialize_native_operands.py'
        flags = (['--bind-tu15-crc32-external-parent'] if kind == 'particle' else
                 ['--bind-map-world-crt', '--bind-tu15-crc32-initializer'])
    subprocess.run([sys.executable, '-B', str(ROOT / 'tools' / script), '--source', str(ROOT / source),
                    '--output', str(output), *flags], capture_output=False, stdout=subprocess.DEVNULL,
                   timeout=240, check=True)
    return output


def extract(directory, prepared_map, prepared_model, prepared_sandbox, prepared_particle):
    # Compile the prepared entries and their local dispatch. The fixture
    # uses a common state containing the two independent input slots.
    entries, exports, receipts = [], [], {}
    for name, path, export in [('1902e0', prepared_map, 'map_relation'), ('bc200', prepared_model, 'model_channel')]:
        text = path.read_text()
        caller = one('^void native_object_sound_transfer::' + export + r'\(.*?^\}', text)
        if binding.MEMBER[name] not in text or f'run_{name}(s);' not in caller:
            raise ValueError('Not an object-sound production binding: ' + name)
        body = misc.body(text, name)
        if not body:
            raise ValueError('Missing authenticated entry ' + name)
        if name == '1902e0':
            entries.append(one(r'^void native_frame_misc_reference_1902e0\(.*?^\}', text))
        else:
            entries.append(one(r'^std::uint32_t sign_extend\(.*?^\}', text))
        entries.append(body[0])
        exports.append(caller)
        receipts[name] = dict(prepared=digest(path), body=misc.digest(body))
    for name, path, route in [('bc330', prepared_sandbox, 'native_observed_object_root_location::run<true>'),
                              ('18bbc0', prepared_particle, 'native_packed_color_detail::bridge')]:
        text = path.read_text()
        body = misc.body(text, name)
        if not body or route not in body[0] or f'case 0x{name}u:run_{name}(s);break;' not in text:
            raise ValueError('Missing production leaf ' + name)
        if name == '18bbc0':
            entries.append(one(r'^void native_frame_misc_reference_18bbc0\(.*?^\}', text))
        else:
            original = misc.body((ROOT / SANDBOX).read_text(), name, complete_cfg=True)
            entries.append(original[0].replace('run_bc330(', 'literal_bc330(', 1))
        entries.append(body[0])
        receipts[name] = dict(prepared=digest(path), body=misc.digest(body))
    live = (ROOT / LIVE).read_text()
    ancestry = misc.body(live, 'bcfe0')
    if not misc.admitted(live, 'bcfe0'):
        raise ValueError('Changed BCFE0 original')
    entries.append(ancestry[0])
    (directory / 'object_sound_owners.inc').write_text(
        '\n'.join(entries) + '\n} // anonymous namespace\n' + '\n'.join(exports) + '\n')
    audio = (ROOT / AUDIO).read_text()
    calls = [one(r'^inline std::uint32_t lo8\([^\n]+', audio)]
    for part in ('marker', 'channel', 'relation'):
        fragment = one(r'^    if\(!native_object_sound_transfer::transfer\(m,c.services,a,c.o,'
                       r'native_object_sound_transfer::Call::' + part + r'\)\) \{.*?^    \}', audio)
        calls.append('void test_' + part + '(LoopContext &c, Abi &a) {\n'
                     '    auto &m=c.m;auto &g=a.gp;\n' + fragment + '\n}')
    for part, first in [('direction', r'// The preceding store can change the live source register\.'),
                        ('location', r'const auto object=u8\(m,g\[6\]\+3u\)==1u')]:
        fragment = one(r'^    \{\n        ' + first + r'.*?^    \}', audio)
        calls.append('void test_' + part + '(LoopContext &c, Abi &a) {\n'
                     '    auto &m=c.m;auto &g=a.gp;\n' + fragment + '\n}')
    resolver = one(r'^    if\(!c.services.required_owner\)throw FormatError\("Object loop callee has no live owner"\);\n'
                   r'    c.services.required_owner\(c.m,\{u32\(c.m,a.gp\[4\]\)-5u,address,false\},a,c.o\);',
                   (ROOT / RESOLVER).read_text())
    (directory / 'object_sound_caller.inc').write_text(
        'void object_loop_call(LoopContext &c, Abi &a, std::uint32_t address) {\n' +
        resolver + '\n}\n' + '\n'.join(calls) + '\n')
    return receipts


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--prepared-map', type=Path)
    parser.add_argument('--prepared-model', type=Path)
    parser.add_argument('--prepared-sandbox', type=Path)
    parser.add_argument('--prepared-particle', type=Path)
    parser.add_argument('--output', type=Path)
    parser.add_argument('--cxx', default=os.getenv('CXX', 'c++'))
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--timing', type=int, default=0, help='number of paired timing rounds')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(dir=os.getenv('HALO2_TEST_SCRATCH')) as work:
        scratch = Path(work)
        binary = scratch / 'object-sound'
        hashes = {path: digest(ROOT / path) for path in SOURCES}
        aliases = extract(scratch, prepare(scratch, 'map', MAP, args.prepared_map),
                          prepare(scratch, 'model', MODEL, args.prepared_model),
                          prepare(scratch, 'sandbox', SANDBOX, args.prepared_sandbox),
                          prepare(scratch, 'particle', PARTICLE, args.prepared_particle))
        env = {key: value for key, value in os.environ.items() if not key.startswith('HALO2_')}
        env.update(TMPDIR=work, HALO2_TEST_SCRATCH=work)
        command = [args.cxx, '-std=c++20', '-DNDEBUG', '-O1' if args.sanitizers else '-O3',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread',
                   '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'), '-I' + work,
                   *(str(ROOT / path) for path in (TEST, *RUNTIME)), '-o', str(binary)]
        if args.sanitizers:
            command.extend(['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-fno-sanitize-recover=all'])
        subprocess.run(command, env=env, check=True, timeout=420)
        report = dict(compiler_command=command, aliases=aliases, source_sha256=hashes, checks={})
        marker_controls = ('HALO2_REFERENCE_FRAME_OBJECT_MARKER', 'HALO2_REFERENCE_WEAPON_MARKER_MATRIX',
                           'HALO2_REFERENCE_FRAME_MARKERS', 'HALO2_REFERENCE_MARKER_OWNER',
                           'HALO2_REFERENCE_OBJECT_PARENT_MODE')
        leaf_controls = ('HALO2_REFERENCE_FRAME_OBJECT_LEAVES', 'HALO2_REFERENCE_PACKED_COLOR',
                         'HALO2_VERIFY_PACKED_COLOR', 'HALO2_REFERENCE_OBJECT_ROOT', 'HALO2_VERIFY_OBJECT_ROOT')
        for control in ('', REFERENCE, *marker_controls, *leaf_controls,
                        'HALO2_REFERENCE_NATIVE_FRAME_TICK', 'HALO2_REFERENCE_MODEL_PRT_HELPERS',
                        'HALO2_REFERENCE_PLAYER_RELATION', 'HALO2_VERIFY_PLAYER_RELATION',
                        'HALO2_REFERENCE_SOURCE_CALL_WORD_STORES', 'HALO2_REFERENCE_INSTRUCTION_CALLBACKS',
                        'HALO2_REFERENCE_LITERAL_INSTRUCTIONS', 'HALO2_INSTRUCTION_CENSUS',
                        'HALO2_REFERENCE_PLAYER_ANCESTRY_TRANSFER', 'HALO2_REFERENCE_OBJECT_ANCESTRY'):
            mode = ('direct' if not control else 'disabled' if control == REFERENCE else
                    'leaf' if control in leaf_controls else
                    'marker' if control in marker_controls else 'nested' if 'ANCESTRY' in control else 'control')
            result = subprocess.run([binary, mode], env={**env, STATS: '1', **({control: '1'} if control else {})},
                                    capture_output=True, text=True, timeout=120)
            if result.returncode:
                raise RuntimeError(f'{control or "direct"} failed: {result.stdout}\n{result.stderr}')
            report['checks'][control or 'direct'] = dict(result=json.loads(result.stdout), counts=result.stderr.strip())
        if args.timing:
            paired = []
            for i in range(args.timing):
                row = {}
                for variant in (('direct', 'ordinary') if i % 2 == 0 else ('ordinary', 'direct')):
                    controls = {REFERENCE: '1'} if variant == 'ordinary' else {}
                    result = subprocess.run([binary, 'timing'], env={**env, **controls}, check=True,
                                            capture_output=True, text=True, timeout=180)
                    row[variant] = json.loads(result.stdout)
                paired.append(row)
            report['timing_ns'] = dict(pairs=paired, median={
                variant: {name: statistics.median(x[variant][name] for x in paired)
                          for name in ('channel', 'relation', 'marker', 'direction', 'location')}
                for variant in ('direct', 'ordinary')})
        if any(digest(ROOT / path) != pinned for path, pinned in hashes.items()):
            raise RuntimeError('Source changed during object-sound validation')
        if args.output:
            args.output.write_text(json.dumps(report, indent=2) + '\n')
        print(json.dumps(report['checks']['direct']))
        if args.timing:
            print(json.dumps(report['timing_ns']['median']))


if __name__ == '__main__':
    main()
