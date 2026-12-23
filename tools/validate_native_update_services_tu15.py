#!/usr/bin/env python3
"""Check an authenticated family of TU1.5 LiveSupport child services."""
import argparse
from functools import partial
from pathlib import Path

import native_frame_update_actions as actions
import validate_native_update_actions_tu15 as checks
from validate_native_update_common_tu15 import ROOT, run_validation


def main():
    parser = argparse.ArgumentParser(description=__doc__, add_help=False)
    parser.add_argument('--group', required=True, choices=sorted(actions.GROUPS))
    arguments, options = parser.parse_known_args()
    group = arguments.group
    # Collect the headers of the concrete parent as well as its services.
    test = ROOT / f'tests/native_tu15_update_{group}_tests.cpp'
    sources = (*checks.sources(group), Path(__file__), Path(checks.__file__), Path(actions.__file__),
               ROOT / 'src/physics/runtime/native_tu15_update_service.hpp',
               ROOT / 'src/physics/runtime/native_tu15_packed_sse.hpp',
               ROOT / f'src/physics/runtime/native_tu15_update_{group}.hpp',
               ROOT / 'tests/native_tu15_update_service_harness.hpp')
    if group in ('shape_service', 'collision_service', 'body_service', 'instance_service', 'contact_service',
                 'collector_service', 'collector_release', 'proximity_service', 'assembly_service', 'compound_service',
                 'constraint_service', 'bounds_service', 'property_service', 'lookup_service', 'offer_service',
                 'shape_list_service', 'runtime_control_service', 'mass_service'):
        sources += (ROOT / 'src/physics/runtime/native_tu15_update_shape_base.hpp',)
    if group in ('point_response', 'channel_setup', 'effect_records', 'constraint_frames', 'construction_service', 'placement_service', 'impact_response_service',
                 'model_service', 'bitmap_service', 'light_state_service', 'light_bounds_service',
                 'runtime_control_service', 'feedback_ring_service', 'attribution_service',
                 'cinematic_channels_service', 'equip_action_service', 'inventory_offer_service'):
        sources += (ROOT / 'src/physics/runtime/native_tu15_frame_stores.hpp',)
    if group in ('light_state_service', 'light_bounds_service'):
        sources += (ROOT / 'src/pstencil/native_tu15_light_pool_update_systems.hpp',)
    if group == 'impact_response_service':
        sources += tuple(ROOT / path for path in (
            'include/halo2/source_projectile_effect_observer.hpp',
            'include/halo2/source_effect_compiled_symbols_tu15.hpp',
            'src/rendering/effects/source_effect_compiled_symbols_tu15.cpp',
            'src/rendering/effects/source_object_function_symbols_tu15.inc',
            'src/ui/mcc_frontend_string_ids.inc'))
    if group == 'widget_service':
        sources += (ROOT / 'src/physics/runtime/native_tu15_attachment_update_systems.hpp',)
    if group in ('channel_stopped', 'animation_reset'):
        sources += (ROOT / 'src/physics/runtime/native_tu15_frame_animation_systems.hpp',)
    if group == 'color_service':
        sources += (ROOT / 'tools/native_factory_model_queries_replacements.py',
                    ROOT / 'src/gameplay/objects/native_tu15_factory_colors.hpp',
                    ROOT / 'src/gameplay/objects/native_tu15_factory_reservation.hpp',
                    ROOT / 'src/gameplay/weapons/native_tu15_weapon_reload.hpp')
    if group in ('record_choices', 'graph_fallback'):
        sources += (ROOT / 'src/physics/runtime/native_tu15_frame_search.hpp',)
    if group == 'constraint_axes':
        sources += (ROOT / 'src/physics/runtime/native_tu15_update_estimates.hpp',
                    ROOT / 'src/physics/runtime/native_tu15_update_shape_base.hpp',
                    ROOT / 'src/physics/runtime/native_tu15_packed_sse.hpp')
    if group == 'effect_rotation':
        sources += (ROOT / 'src/gameplay/weapons/native_tu15_projectile_spread_perturbation.hpp',
                    ROOT / 'src/gameplay/weapons/native_tu15_weapon_reload.hpp')
    if group in ('combat_contact', 'effect_records', 'effect_binding', 'constraint_frames', 'point_response'):
        sources += (ROOT / 'src/physics/runtime/native_tu15_update_shape_base.hpp',)
    if group == 'point_response':
        sources += (ROOT / 'src/physics/runtime/native_tu15_isotropic_motion_impulse.hpp',)
    if group == 'combat_spin':
        sources += (checks.SOURCE, ROOT / 'tools/native_projectile_constructor_replacements.py',
                    ROOT / 'src/gameplay/objects/native_tu15_projectile_constructor.hpp',
                    ROOT / 'src/gameplay/weapons/native_tu15_weapon_reload.hpp')
    if group == 'effect_motion':
        sources += (ROOT / 'src/gameplay/weapons/native_tu15_frame_effect_reset.hpp',)
    if group == 'contact_service':
        sources += (ROOT / 'include/halo2/native_tu15_solver_hull_facet_select_kernel.hpp',)
    if group == 'marker_link_service':
        sources += (ROOT / 'include/halo2/source_object_attachment_tu15.hpp',)
    if group == 'equip_pose_service':
        sources += (ROOT / 'include/halo2/source_weapon_animation_query_symbols_tu15.hpp',
                    ROOT / 'src/gameplay/weapons/source_weapon_animation_query_symbols_tu15.cpp')
    if group == 'cinematic_channels_service':
        sources += (ROOT / 'include/halo2/source_unit_speech_channel_symbols_tu15.hpp',
                    ROOT / 'src/campaign/native_tu15_unit_cinematic_reset_systems.hpp')
    if group == 'location_service':
        sources += tuple(ROOT / path for path in (
            'src/gameplay/units/native_tu15_effect_runtime_call.hpp',
            'src/gameplay/units/native_tu15_effect_runtime_locations.hpp',
            'src/gameplay/units/native_tu15_effect_combat.hpp',
            'src/physics/runtime/native_tu15_move_contacts.hpp',
            'src/physics/runtime/native_tu15_motion_call.hpp',
            'include/halo2/source_effect_compiled_symbols_tu15.hpp',
            'src/rendering/effects/source_effect_compiled_symbols_tu15.cpp',
            'src/rendering/effects/source_object_function_symbols_tu15.inc',
            'src/ui/mcc_frontend_string_ids.inc'))
    if group in ('radial_target_service', 'radial_service'):
        sources += (ROOT / 'include/halo2/source_physics_entry_observation.hpp',
                    ROOT / 'tests/native_tu15_update_radial_harness.hpp')
    support = ()
    if group == 'effect_impulse':
        support = (ROOT / 'src/physics/native_tu15_activation_services.cpp',)
        sources += (ROOT / 'include/halo2/native_tu15_activation_services.hpp',
                    ROOT / 'src/physics/runtime/native_tu15_frame_stores.hpp',
                    ROOT / 'src/physics/runtime/native_tu15_update_shape_base.hpp',
                    ROOT / 'src/physics/runtime/native_tu15_frame_callbacks.hpp',
                    *(ROOT / 'src/gameplay/units' / f'native_tu15_biped_{part}.hpp'
                      for part in ('impulse_receiver', 'attached_impulse', 'impulse_component',
                                   'impulse_mass', 'impulse_body', 'impulse_selection')))
    run_validation(__doc__, test, partial(checks.fixtures, group=group), sources, options, support=support)


if __name__ == '__main__':
    main()
