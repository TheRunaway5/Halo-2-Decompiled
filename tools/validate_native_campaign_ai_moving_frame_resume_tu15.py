#!/usr/bin/env python3
"""Verify same-frame movement differences and arrival against unchanged TU1.5."""

import argparse
import gzip
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys

from generate_physics_live_support_tu15 import complete_body
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN
import oracle_native_campaign_ai_area_perform_tu15 as original
import oracle_native_campaign_ai_publication_tu15 as publication


DIFFERENCE, ARRIVAL, RESOLVE = 0x218EB0, 0x1FB4F0, 0x218880
ENTRIES = (DIFFERENCE, ARRIVAL, RESOLVE, 0x218F60, 0x218B20, 0x218780, 0x219030, 0x145070, 0x145140)


def inputs(image):
    rows = []
    actor = publication.Scene.row(publication.ACTOR)
    goal, previous = actor + 0x4EC, actor + 0x528

    def scene(frame):
        profile = publication.Scene()
        profile.put(actor + 0x4AE, 1, 1)
        profile.put(actor + 0x539, 1, 1)
        profile.put(actor + 0x53A, 0, 1)
        for index in range(3):
            profile.put(previous + index * 4, 0)
            profile.put(goal + index * 4, publication.f((1., 0., 0.)[index]))
        profile.put(previous + 12, frame, 2)
        profile.put(goal + 12, frame, 2)
        return profile

    for index, fp in enumerate(publication.FP_PROFILES):
        for frame in (0, 1, 2, 3, 0xFFFF):
            profile = scene(frame)
            profile.put(goal + 4, publication.f(-0.75))
            profile.put(goal + 8, publication.f(1.25))
            row = publication.make(image, rows, f'difference_frame_{frame:x}_{index}', DIFFERENCE,
                                   profile, (0, 0), fp=fp, max_steps=4000)
            row['gp'][0], row['gp'][1], row['gp'][3] = actor + 0x600, previous, goal
            row['resolution_expected'] = frame != 0xFFFF
        for name, initial, new_bits in (
                ('valid_to_other', 0, 0x3F800003), ('valid_to_world', 0, 0x3F80FFFF),
                ('world_to_valid', 0xFFFF, 0x3F800000)):
            profile = scene(initial)
            profile.put(goal, new_bits)
            row = publication.make(image, rows, f'aliased_{name}_{index}', DIFFERENCE,
                                   profile, (0, 0), fp=fp, max_steps=4000)
            row['gp'][0], row['gp'][1], row['gp'][3] = previous + 12, previous, goal
            row['resolution_expected'] = new_bits & 0xFFFF != 0xFFFF
        for frame in (0, 1, 2, 3):
            for side in (-5., 5.):
                profile = scene(frame)
                for index_axis in range(3):
                    profile.put(actor + 0x238 + index_axis * 4, publication.f(side))
                row = publication.make(image, rows, f'arrival_frame_{frame}_{side}_{index}', ARRIVAL,
                                       profile, (publication.f(0.5), 0), fp=fp, max_steps=4000)
                row['gp'][0] = publication.ACTOR
                row['resolution_expected'] = True
    for row in rows:
        row['stop_before_entries'] = []
    return rows


def run_compilers(scratch, output, original_fixture, frozen_fixture, test_name='original_moving_frame_returns'):
    sources = ('tests/native_campaign_ai_movement_resume_tu15_tests.cpp',
               'src/campaign/ai/native_campaign_ai_movement_resume_tu15.cpp',
               'src/campaign/ai/native_campaign_ai_frame_geometry_tu15.cpp',
               'src/campaign/ai/native_campaign_ai_vector_math_tu15.cpp',
               'src/campaign/ai/native_campaign_ai_point_geometry_tu15.cpp',
               'src/campaign/ai/native_campaign_ai_action_identity_tu15.cpp',
               'src/campaign/ai/native_campaign_ai_character_property_tu15.cpp',
               'src/campaign/ai/native_campaign_ai_area_perform_tu15.cpp',
               'src/campaign/ai/native_campaign_object_marker_request_tu15.cpp',
               'src/campaign/ai/native_campaign_object_markers_tu15.cpp',
               'src/campaign/ai/native_campaign_object_motion_refs_tu15.cpp',
               'src/campaign/ai/native_campaign_object_world_point_tu15.cpp',
               'src/physics/native_tu15_look_context.cpp',
               'src/campaign/ai/native_campaign_unit_action_support_tu15.cpp',
               'src/gameplay/objects/native_object_factory_deviceanim_tu15.cpp',
               'src/gameplay/objects/native_object_factory_nodebuild_tu15.cpp',
               'src/gameplay/objects/native_object_factory_placement_tu15.cpp',
               'src/gameplay/objects/native_object_factory_core_tu15.cpp',
               'src/gameplay/objects/native_object_factory_havok_tu15.cpp',
               'src/gameplay/objects/native_object_factory_nodes_tu15.cpp',
               'src/gameplay/objects/native_object_factory_attachments_tu15.cpp',
               'src/gameplay/objects/native_object_factory_unitactions_tu15.cpp',
               'src/gameplay/objects/native_object_factory_modelstate_tu15.cpp',
               'src/gameplay/objects/native_object_factory_units_tu15.cpp',
               'src/gameplay/objects/native_object_factory_weapon_tu15.cpp',
               *(f'src/core/native_tu15_{name}.cpp' for name in (
                   'data_array_allocate', 'data_array_delete', 'function_control_point', 'function_curves',
                   'function_evaluation_extended', 'page_allocator')),
               *(f'src/physics/native_tu15_{name}.cpp' for name in (
                   'activation_services', 'array_allocator', 'array_growth', 'array_reserve', 'base_lock',
                   'body_constraint_update', 'body_policy', 'body_properties', 'body_references',
                   'camera_basis', 'centered_shape_bounds', 'component_body_motion_snapshot',
                   'component_reset', 'component_state', 'compound_shape_bounds', 'dirty_island_objects',
                   'gameplay_policy_destruction', 'geometry', 'island_activation', 'island_construction',
                   'island_lifetime', 'object_deletion', 'object_detachment', 'object_motion',
                   'main_heap_release', 'raw_allocator',
                   'object_spatial_packet', 'pair_consumer', 'pair_creation_queues', 'pair_handlers',
                   'phantom_body_velocity', 'phantom_overlap_add', 'phantom_overlap_remove',
                   'phantom_pair_delete', 'shape_bounds',
                   'simple_phantom_overlap_remove', 'sphere_shape_bounds', 'stack_arena')))
    units = ' '.join(f'"{ROOT / path}"' for path in sources)
    (scratch / 'CMakeLists.txt').write_text(f'''
cmake_minimum_required(VERSION 3.20)
project(CampaignMovingFrame LANGUAGES CXX)
include(CTest)
add_executable(moving_frame {units})
target_include_directories(moving_frame PRIVATE "{ROOT}/include" "{ROOT}/src")
target_compile_features(moving_frame PRIVATE cxx_std_20)
target_compile_options(moving_frame PRIVATE -fno-fast-math -ffp-contract=off -frounding-math -ffunction-sections)
target_link_options(moving_frame PRIVATE -Wl,--gc-sections)
add_test(NAME {test_name} COMMAND moving_frame "{original_fixture}")
add_test(NAME frozen_movement_resume COMMAND moving_frame "{frozen_fixture}")
''')
    for compiler in ('g++', 'clang++'):
        subprocess.run([sys.executable, str(ROOT / 'tools/run_tests.py'), '--source', str(scratch),
                        '--scratch-root', str(scratch / 'builds'), '--output', str(output / compiler),
                        '--target', 'moving_frame', '--filter', f'^({test_name}|frozen_movement_resume)$',
                        '--jobs', '5', '--cmake-arg=-DCMAKE_CXX_COMPILER=' + compiler], check=True)
    return sources


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = Xbe(NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    code = _Code(image, '.text')
    assert code.at(0x218EFB).operands[0].imm == RESOLVE
    assert code.at(0x1FB5E1).operands[0].imm == DIFFERENCE
    assert code.at(0x200DAA).operands[0].imm == ARRIVAL
    assert code.at(0x263DEC).operands[0].imm == DIFFERENCE
    metadata = original.metadata(image, ENTRIES)
    owned = original.prepare(image, metadata, scratch)
    rows = original.physical(owned, inputs(image), 'complete-movement')
    for row in rows:
        assert row['completed'] and row['stopped_at'] == original.STOP
        assert (0x218EFB in row['executed_sites']) == row['resolution_expected'], row['name']
    arrivals = [row for row in rows if row['entry'] == ARRIVAL]
    assert {row['boundary_gp'][0] & 255 for row in arrivals} == {0, 1}
    frozen_source = ROOT / 'tests/fixtures/native_campaign_ai_movement_resume_tu15.json.gz'
    frozen_data = frozen_source.read_bytes()
    frozen = scratch / 'frozen-movement.json'
    frozen.write_bytes(gzip.decompress(frozen_data))
    frozen_rows = json.loads(frozen.read_bytes())['cases']
    completed = scratch / 'original-movement.json'
    completed.write_text(json.dumps(dict(
        image_sha256=NEW_PIN, backend='physical-unchanged-i386-offline', instruction_patches=[],
        supplied_original_outcomes=False, bank_encoding='sparse-runs-v1', cases=original.compact(rows))))
    sources = run_compilers(scratch, args.output, completed, frozen)
    assert frozen_data == frozen_source.read_bytes()
    reached = set().union(*(set(row['executed_sites']) for row in rows))
    result = dict(passed=True, original_sha256=NEW_PIN, original_cases=len(rows), arrival_cases=len(arrivals),
                  original_instructions=sum(row['original_instructions'] for row in rows),
                  actual_resolver_calls=sum(row['resolution_expected'] for row in rows),
                  original_resolver_sites_reached=len(set(complete_body(code, RESOLVE).code) & reached),
                  original_resolver_sites=len(complete_body(code, RESOLVE).code),
                  aliased_outputs=sum(row['name'].startswith('aliased_') for row in rows),
                  ordered_stores=sum(len(row['writes']) for row in rows),
                  terminal_decisions={str(x): sum(row['boundary_gp'][0] & 255 == x for row in arrivals) for x in (0, 1)},
                  retained_fixture_cases=len(frozen_rows),
                  retained_frame_prefixes=sum(row['stopped_at'] == RESOLVE for row in frozen_rows),
                  retained_fixture_sha256=hashlib.sha256(frozen_data).hexdigest(),
                  scratch=str(scratch), retained_large_artifacts=[],
                  source_sha256={p: hashlib.sha256((ROOT / p).read_bytes()).hexdigest()
                                 for p in (*sources, str(Path(__file__).relative_to(ROOT)))})
    (args.output / 'report.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result))


if __name__ == '__main__':
    main()
