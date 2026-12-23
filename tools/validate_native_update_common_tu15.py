#!/usr/bin/env python3
"""Differential check of the TU1.5 cross-unit update services."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_frame_misc_replacements as binding
import native_frame_update_common as common
import native_tu15_sse_test_oracle as sse
from specialize_native_operands import group_literal_stack_pops
from validate_native_update_queries_tu15 import literal


ROOT = Path(__file__).resolve().parents[1]
SOURCES = {
    '2b3e0': ROOT / 'src/gameplay/multiplayer/source_multiplayer_engines_tu15_generated.cpp',
    '106ff0': ROOT / 'src/physics/physics_live_support_tu15_generated.cpp',
    '18f1a0': ROOT / 'src/physics/physics_live_support_tu15_generated.cpp',
    '2e12a0': ROOT / 'src/campaign/ai/source_campaign_ai_actor_behavior_tu15_generated.cpp',
}
TEST = ROOT / 'tests/native_tu15_update_common_tests.cpp'


def live_case(source, originals, candidates, helpers, channels):
    if channels:
        name, child = '115af0', '116a10'
        install, marker = common.install_live_channels, common.CHANNEL_BRIDGE
        helpers.append(re.search(r'^std::uint32_t canonical_branch\([^\n]*', source, re.M)[0])
    else:
        name, child = '33216d', '332047'
        install, marker = common.install_live_math, common.MATH_BRIDGE
        for helper in ('native_read64', 'native_double_spill', 'native_fscale', 'native_load_control_word'):
            helpers.append(re.search(rf'^[^\n]* {helper}\(.*?\n\}}', source, re.M | re.S)[0])
    original = binding.body(source, name)[0]
    originals.append(original)
    prepared = group_literal_stack_pops(literal(original))[0]
    installed = install(source, prepared)
    assert install(source, installed) == installed
    for before, after in ((source.replace(original, original.replace('s.', 'v.', 1)), prepared),
                          (source, prepared.replace('s.', 'v.', 1)),
                          (source.replace(binding.body(source, child)[0], ''), prepared)):
        try:
            install(before, after)
        except ValueError:
            continue
        raise ValueError(f'Changed {name} source accepted')
    candidate = binding.body(installed, name, complete_cfg=True)[0]
    replay = common.reference(original, channels)
    assert replay in candidate and marker in candidate
    candidate = candidate.replace('static void run_', 'static bool run_', 1)
    candidate = candidate.replace(replay, 'REPLAY').replace('return;', 'return true;').replace('REPLAY', replay)
    candidates.append(candidate.replace('case 0xffffffffu:break;', 'case 0xffffffffu:return false;'))


def fixtures(work, image, sites):
    originals, candidates, helpers = [], [], []
    for name, entry in common.owners().items():
        source = SOURCES[name].read_text()
        owned = binding.body(source, name)
        if binding.OWNERS[name] != entry or not binding.admitted(source, name):
            raise ValueError(f'Missing update service {name}')
        for changed in (source.replace(owned[0], ''), source.replace(owned[0], owned[0].replace('s.', 'v.', 1))):
            if binding.admitted(changed, name):
                raise ValueError(f'Accepted changed update service {name}')
        installed, names = binding.install(source, source, [name])
        candidate = binding.body(installed, name)[0]
        replay = binding.reference(name, owned)
        if names != [name] or replay not in installed or binding.prefix(name, owned) not in candidate:
            raise ValueError(f'Incomplete update service binding {name}')
        helpers.append(replay)
        original = owned[0]
        if name == '2b3e0':
            helpers.insert(0, re.search(r'^std::uint32_t native_single_spill\(.*?\n\}', source, re.M | re.S)[0])
            original = sse.original_arithmetic(original, image, sites, 1)
        if name == '106ff0':
            for channels in (False, True):
                live_case(source, originals, candidates, helpers, channels)
        if name == '18f1a0':
            original = sse.original_arithmetic(original, image, sites, 15)
            for target in entry['direct']:
                if binding.admitted(source.replace(binding.body(source, target)[0], ''), name):
                    raise ValueError('Missing sound service child admitted')
                helpers.append(f'void run_{target}(WorldState &s){{sound_child(s,0x{target}u);}}')
        originals.append(original)
        candidate = literal(candidate).replace('static void run_', 'static bool run_', 1).replace('return;', 'return true;')
        if entry['continuations']:
            candidate = candidate.replace('case 0xffffffffu:break;', 'case 0xffffffffu:return false;')
        else:
            candidate = candidate.replace('==0)return true;', '==0)return true;else return false;')
        candidates.append(candidate)
    code = '\n'.join([*helpers, 'namespace original {', *originals, '}', 'namespace candidate {', *candidates, '}'])
    (work / 'update_common.inc').write_text(code.replace('source_weapon_animation_body_query_symbol_tu15',
                                                          'fixture_symbol'))


def main():
    inputs = (*SOURCES.values(), Path(common.__file__),
              ROOT / 'src/physics/runtime/native_tu15_update_math_range.hpp',
              ROOT / 'src/audio/native_tu15_update_attached_sound.hpp',
              ROOT / 'src/gameplay/units/native_tu15_update_channels.hpp',
              ROOT / 'src/campaign/native_tu15_crt_x87_math_range_check.hpp',
              ROOT / 'src/campaign/native_tu15_crt_x87_math_range_check_systems.hpp')
    run_validation(__doc__, TEST, fixtures, inputs)


def run_validation(description, test, generate, sources, options=None, *, support=()):
    parser = argparse.ArgumentParser(description=description)
    parser.add_argument('--cases', type=int, default=512)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--xbe', type=Path, required=True)
    args = parser.parse_args(options)
    if not os.environ.get('HALO2_TEST_SCRATCH') or args.cases < 32:
        parser.error('Run through tools/run_test.py with at least 32 cases')
    inputs = (*sources, *support, test, Path(binding.__file__), Path(__file__), Path(sse.__file__),
              ROOT / 'src/physics/runtime/native_tu15_update_common.hpp', ROOT / 'src/gameplay/native_tu15_x87_helpers.hpp',
              ROOT / 'src/physics/runtime/native_tu15_move_queries.hpp', ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
              ROOT / 'tests/native_tu15_update_query_harness.hpp', ROOT / 'tools/validate_native_update_queries_tu15.py')
    image = sse.authenticated_image(args.xbe)
    hashes = {str(path.relative_to(ROOT)): hashlib.sha256(path.read_bytes()).hexdigest() for path in inputs}
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as scratch:
        work = Path(scratch)
        sites = {}
        generate(work, image, sites)
        binary = work / test.stem
        flags = [os.environ.get('CXX', 'c++'), '-std=c++20', '-O2', '-fno-fast-math',
                 '-ffp-contract=off', '-frounding-math', '-Iinclude', '-Isrc']
        if args.sanitize:
            flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        subprocess.run([*flags, '-I' + scratch, test, *support, '-o', binary], cwd=ROOT, check=True)
        env = os.environ.copy()
        for key in ('HALO2_REFERENCE_UPDATE_COMMON', 'HALO2_VERIFY_UPDATE_COMMON', 'HALO2_CENSUS_NATIVE_BRIDGES'):
            env.pop(key, None)
        results = {}
        for mode in ('normal', 'verify', 'census', 'reference'):
            output = subprocess.run([binary, str(args.cases), mode], cwd=work, env=env,
                                    text=True, stdout=subprocess.PIPE, check=True).stdout
            results[mode] = json.loads(output)
            print(mode, output.strip())
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(flags=flags, sha256=hashes, cases=args.cases, results=results,
                                               image_sha256=sse.IMAGE_SHA256, arithmetic=sites),
                                          indent=2, sort_keys=True) + '\n')


if __name__ == '__main__':
    main()
