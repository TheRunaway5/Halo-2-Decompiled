include_guard(GLOBAL)
option(HALO2_SPECIALIZE_NATIVE_OPERANDS "Fold authenticated literal native executable operands" ON)

# These providers retain the original lookup bodies for comparison. The raw
# owners use their existing operand and callback rules in either configuration.
set(HALO2_NATIVE_OBJECT_LOOKUP_RAW_SOURCES
    gameplay/units/source_direct_damage_runtime_generated.cpp
    gameplay/units/source_vitality_runtime_generated.cpp
    gameplay/units/unit_object_runtime_generated.cpp)
set(HALO2_NATIVE_OBJECT_LOOKUP_SOURCES
    ${HALO2_NATIVE_OBJECT_LOOKUP_RAW_SOURCES}
    campaign/ai/source_ai_frame_tu15_generated.cpp
    gameplay/objects/source_object_material_tu15_generated.cpp
    gameplay/objects/source_sandbox_special_tu15_generated.cpp
    gameplay/units/source_unit_view_reset_tu15_generated.cpp
    gameplay/units/source_damage_delivery_runtime_generated.cpp
    rendering/effects/source_effect_particle_draw_tu15_generated.cpp
    rendering/models/source_model_render_tu15_generated.cpp
    rendering/renderer/source_scene_device_constructor_tu15_generated.cpp)
set(HALO2_NATIVE_COMBAT_ACTION_SOURCE gameplay/units/source_combat_action_tu15_generated.cpp)
set(HALO2_NATIVE_LIVE_SUPPORT_SOURCE physics/physics_live_support_tu15_generated.cpp)
set(HALO2_NATIVE_ACTOR_BEHAVIOR_SOURCE campaign/ai/source_campaign_ai_actor_behavior_tu15_generated.cpp)
set(HALO2_NATIVE_CRT_POW_SOURCE campaign/source_campaign_dof_recipe_tu15_generated.cpp)
set(HALO2_NATIVE_STOCK_HOSTILITY_SOURCES
    rendering/effects/source_lens_query_tu15_generated.cpp
    gameplay/multiplayer/source_multiplayer_engines_tu15_generated.cpp)
set(HALO2_NATIVE_VEHICLE_DIRECTOR_SOURCE gameplay/vehicles/source_vehicle_director_tu15_generated.cpp)
set(HALO2_NATIVE_MAPPACK_RELATED_OBJECT_SOURCE gameplay/units/death_object_phases_generated.cpp)
set(HALO2_NATIVE_CRT_ALLOCATION_WORLD_SOURCE physics/runtime/physics_world_runtime_generated.cpp)
set(HALO2_NATIVE_CONVEX_EXTENT_SOURCES
    ${HALO2_NATIVE_CRT_ALLOCATION_WORLD_SOURCE}
    physics/runtime/physics_contact_runtime_generated.cpp
    physics/vehicles/physics_vehicle_motion_generated.cpp)
set(HALO2_NATIVE_CRT_ALLOCATION_FIXED_SOURCE gameplay/units/death_startup_runtime_generated.cpp)
set(HALO2_NATIVE_DEATH_WORLD_SCHEDULER_SOURCE gameplay/units/death_world_scheduler_generated.cpp)
set(HALO2_NATIVE_MAPPACK_SEGMENT_SOURCE physics/collision/source_segment_collision_generated.cpp)
set(HALO2_NATIVE_LEGACY_CRT_BOUNDED_BYTES_SOURCE physics/physics_pool_startup_runtime_generated.cpp)
set(HALO2_NATIVE_CRT_REVERSE_BYTE_SEARCH_SOURCE campaign/source_campaign_completion_tu15_generated.cpp)
set(HALO2_NATIVE_NETWORK_SEEK_SOURCE network/source_network_session_startup_tu15_generated.cpp)
set(HALO2_NATIVE_CACHE_LANGUAGE_SOURCE assets/source_cache_startup_tu15_generated.cpp)
set(HALO2_NATIVE_ARENA_CRC32_SOURCE physics/physics_game_arena_runtime_generated.cpp)
set(HALO2_NATIVE_TU15_CRC32_EXTERNAL_PARENT_SOURCES
    ${HALO2_NATIVE_LIVE_SUPPORT_SOURCE}
    rendering/effects/source_effect_particle_frame_tu15_generated.cpp)
set(HALO2_NATIVE_TU15_CRC32_INITIALIZER_SOURCES
    campaign/scripting/source_recorded_animation_tu15_generated.cpp
    campaign/source_campaign_cinematic_tu15_generated.cpp
    platform/source_final_startup_storage_tu15_generated.cpp
    rendering/effects/source_lens_draw_tu15_generated.cpp
    rendering/renderer/source_render_object_startup_tu15_generated.cpp
    rendering/renderer/source_renderer_tail_storage_tu15_generated.cpp
    runtime/source_map_world_support_tu15_generated.cpp
    ui/source_ui_script_startup_tu15_generated.cpp)
set(HALO2_NATIVE_MAP_WORLD_CRT_SOURCE runtime/source_map_world_support_tu15_generated.cpp)
set(HALO2_NATIVE_LENS_FLARE_SOURCE rendering/effects/source_lens_flare_tu15_generated.cpp)
set(HALO2_NATIVE_FULL_STACK_PROBE_SOURCES
    gameplay/units/source_player_departure_tu15_generated.cpp
    physics/vehicles/physics_vehicle_runtime_generated.cpp
    rendering/shadows/source_shadow_frame_tu15_generated.cpp)
set(HALO2_NATIVE_BOUNDED_BYTES_SOURCES
    audio/source_startup_sound_storage_tu15_generated.cpp
    campaign/scripting/source_recorded_animation_tu15_generated.cpp
    campaign/source_level_handles_new_map_tu15_generated.cpp
    platform/source_final_startup_storage_tu15_generated.cpp
    rendering/renderer/source_render_object_startup_tu15_generated.cpp
    rendering/renderer/source_renderer_debug_storage_tu15_generated.cpp
    rendering/renderer/source_renderer_transparent_storage_tu15_generated.cpp
    ui/source_ui_script_startup_tu15_generated.cpp)

function(halo2_native_operand_source output source)
    get_filename_component(original "${source}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    file(RELATIVE_PATH relative "${CMAKE_CURRENT_SOURCE_DIR}/src" "${original}")
    if(NOT HALO2_SPECIALIZE_NATIVE_OPERANDS AND NOT relative IN_LIST HALO2_NATIVE_OBJECT_LOOKUP_SOURCES AND
       NOT relative STREQUAL HALO2_NATIVE_COMBAT_ACTION_SOURCE AND NOT relative STREQUAL HALO2_NATIVE_LIVE_SUPPORT_SOURCE AND
       NOT relative STREQUAL HALO2_NATIVE_ACTOR_BEHAVIOR_SOURCE AND
       NOT relative STREQUAL HALO2_NATIVE_CRT_POW_SOURCE AND
       NOT relative STREQUAL HALO2_NATIVE_VEHICLE_DIRECTOR_SOURCE AND
       NOT relative STREQUAL HALO2_NATIVE_MAPPACK_RELATED_OBJECT_SOURCE AND
       NOT relative IN_LIST HALO2_NATIVE_CONVEX_EXTENT_SOURCES AND
       NOT relative STREQUAL HALO2_NATIVE_CRT_ALLOCATION_FIXED_SOURCE AND
       NOT relative STREQUAL HALO2_NATIVE_DEATH_WORLD_SCHEDULER_SOURCE AND
       NOT relative STREQUAL HALO2_NATIVE_MAPPACK_SEGMENT_SOURCE AND
       NOT relative STREQUAL HALO2_NATIVE_LEGACY_CRT_BOUNDED_BYTES_SOURCE AND
       NOT relative STREQUAL HALO2_NATIVE_CRT_REVERSE_BYTE_SEARCH_SOURCE AND
       NOT relative STREQUAL HALO2_NATIVE_NETWORK_SEEK_SOURCE AND
       NOT relative STREQUAL HALO2_NATIVE_CACHE_LANGUAGE_SOURCE AND
       NOT relative STREQUAL HALO2_NATIVE_ARENA_CRC32_SOURCE AND
       NOT relative IN_LIST HALO2_NATIVE_TU15_CRC32_EXTERNAL_PARENT_SOURCES AND
       NOT relative IN_LIST HALO2_NATIVE_TU15_CRC32_INITIALIZER_SOURCES AND
       NOT relative STREQUAL HALO2_NATIVE_MAP_WORLD_CRT_SOURCE AND
       NOT relative STREQUAL HALO2_NATIVE_LENS_FLARE_SOURCE AND
       NOT relative IN_LIST HALO2_NATIVE_FULL_STACK_PROBE_SOURCES AND
       NOT relative IN_LIST HALO2_NATIVE_BOUNDED_BYTES_SOURCES AND
       NOT relative IN_LIST HALO2_NATIVE_STOCK_HOSTILITY_SOURCES)
        set(${output} "${original}" PARENT_SCOPE)
        return()
    endif()
    get_filename_component(stem "${source}" NAME_WE)
    set(specialized "${CMAKE_CURRENT_BINARY_DIR}/native-operands/${relative}")
    string(REGEX REPLACE "\\.cpp$" ".operands.json" receipt "${specialized}")
    set(binding_helpers)
    # Standalone miniature projects may stage only the specializer. Real
    # aliases must be regenerated when an installed sibling's policy changes.
    foreach(helper native_page_window_replacements.py native_page_retire_replacements.py native_page_allocate_replacements.py native_stack_probe_replacements.py native_halfword_bit_query_replacements.py native_resource_busy_replacements.py native_mopp_aabb_replacements.py native_mopp_aabb_canonical_replacements.py native_polygon_support_replacements.py native_polygon_features_replacements.py native_polygon_prepared_owners.py native_simplex_triangle_replacements.py native_simplex_triangle_scene_replacements.py native_simplex_face_refine_replacements.py native_simplex_face_select_replacements.py native_closest_segments_replacements.py native_simplex_paired_replacements.py native_simplex_boundary_replacements.py native_model_marker_lookup_replacements.py native_object_node_rebuild_replacements.py native_solver_hull_append_replacements.py native_zero_shape_support_replacements.py native_box_shape_support_replacements.py native_packed_rotation_replacements.py native_packed_rotation_source_inputs.py native_codec_translation_replacements.py native_codec_scale_replacements.py native_codec_rotation_interpolation_replacements.py native_codec_translation_interpolation_replacements.py native_codec_scale_interpolation_replacements.py native_codec_copy_replacements.py native_object_type_query_replacements.py native_object_body_replacements.py native_object_material_lookup_replacements.py native_object_lookup_copies_replacements.py native_object_lookup_canonical_replacements.py native_solver_hull_support_pair_replacements.py native_solver_hull_edge_replacements.py native_solver_hull_initialize_replacements.py native_solver_hull_line_replacements.py native_solver_hull_sample_replacements.py native_solver_hull_minimum_replacements.py native_solver_hull_clear_replacements.py native_solver_hull_clip_replacements.py native_arena_world_initialize_replacements.py native_arena_initialize_replacements.py native_arena_initialize_continuation_replacements.py native_arena_owner_policy_prototype.py native_arena_world_policy_prototype.py native_arena_world_producer_inputs.py native_projectile_function_query_replacements.py native_object_definition_mode_query_replacements.py native_object_table_ratio_replacements.py native_map_world_property_query_replacements.py native_device_property_query_replacements.py native_node_progress_query_replacements.py native_node_function_progress_replacements.py native_object_function_query_replacements.py native_object_function_scalar_replacements.py native_vehicle_render_root_replacements.py native_flight_property_query_replacements.py native_object_record_ratio_replacements.py native_object_ratio_caller_replacements.py native_indexed_datum_gate_replacements.py native_particle_type_filter_replacements.py native_particle_envelope_replacements.py native_particle_record_replacements.py native_death_cycle_flight_query_replacements.py native_contact_predicate_replacements.py native_vehicle_effect_ratio_replacements.py native_selected_operand_binding.py native_pvs_flood_replacements.py native_object_sphere_query_replacements.py native_object_tick_replacements.py native_object_subtree_replacements.py native_cluster_distance_replacements.py native_collision_ray_replacements.py native_device_update_replacements.py native_campaign_ai_workspace_replacements.py native_live_support_leaves_replacements.py native_object_hierarchy_root_replacements.py native_frame_misc_replacements.py native_effect_owner_replacements.py native_world_leaves_replacements.py native_contact_array_replacements.py native_local_buffers_replacements.py native_collection_agent_replacements.py native_manifold_replacements.py native_key_sort_replacements.py native_shape_key_filter_replacements.py native_convex_pair_replacements.py native_phantom_island_replacements.py native_bsp_child_shape_replacements.py native_structure_aabb_query_replacements.py native_child_agents_replacements.py native_object_flag_update_replacements.py native_body_motion_snapshot_replacements.py
        native_particle_observer_lod_replacements.py native_particle_location_emitters_replacements.py native_particle_location_entry_replacements.py native_particle_birth_prefix_replacements.py native_particle_birth_placement_replacements.py native_particle_birth_interface_replacements.py native_emitter_transform_replacements.py native_emitter_emission_replacements.py native_emitter_orientation_replacements.py native_collection_filter_world_replacements.py native_soa_support_world_replacements.py native_swept_support_world_replacements.py
        native_particle_system_update_replacements.py native_particle_system_attachment_replacements.py native_particle_system_selection_replacements.py native_particle_system_contact_basis_replacements.py native_particle_system_velocity_basis_replacements.py native_particle_drain_counts_replacements.py native_particle_contact_walk_replacements.py native_particle_contact_flags_replacements.py native_particle_contact_query_replacements.py native_particle_contact_response_replacements.py native_particle_contact_actions_replacements.py native_particle_location_update_replacements.py
        native_particle_location_prepare_replacements.py
        native_frame_attachment_lens.py
        native_frame_move_unit.py native_frame_move_11ece0.py native_frame_move_queries.py
        native_frame_animation.py native_frame_move_services.py native_frame_update_axes.py
        native_frame_animation_queries.py native_frame_update_queries.py
        native_frame_display.py native_frame_player_commands.py native_frame_update_motion.py
        native_frame_update_common.py native_frame_control_projection.py
        native_frame_update_actions.py native_frame_world_update.py native_frame_object_fields.py
        native_frame_prediction.py
        native_particle_velocity_properties_replacements.py
        native_particle_velocity_direction_replacements.py
        native_particle_velocity_angles_replacements.py
        native_particle_velocity_remaining_replacements.py
        native_damage_update_entry_replacements.py native_damage_update_return_replacements.py native_damage_update_sections_replacements.py
        native_live_object_damage_tail_replacements.py
        native_object_motion_tail_replacements.py
        native_biped_impulse_mass_replacements.py
        native_biped_marker_selection_replacements.py
        native_damage_update_notification_replacements.py native_damage_update_vitality_gate_replacements.py
        native_damage_descriptor_refresh_replacements.py
        native_damage_due_response_replacements.py native_damage_response_amount_replacements.py
        native_damage_response_secondary_replacements.py
        native_contact_cache_update_30cd00_replacements.py
        native_sphere_center_bounds_replacements.py
        native_two_bone_solve_replacements.py
        native_polygon_intersection_replacements.py
        native_havok_plane_314a30_replacements.py
        native_weapon_animation_selection_replacements.py
        native_bitmap_residency_replacements.py
        native_physical_result_contact_e4dc0_replacements.py
        native_physical_result_decay_e51d6_replacements.py
        native_physical_result_classification_e4b81_replacements.py
        native_physical_result_final_branches_replacements.py
        native_physical_result_activity_replacements.py
        native_pose_setup_c85a0_replacements.py
        native_pose_angle_c8930_replacements.py
        native_pose_completion_c8b65_replacements.py
        native_pose_normalization_c8827_replacements.py
        native_pose_first_axis_c8704_replacements.py
        native_pose_second_axis_c89e3_replacements.py
        native_animation_request_replacements.py
        native_world_position_transform_2e4690_replacements.py
        native_object_heap_pressure_replacements.py
        native_observed_partition_removal_replacements.py
        native_world_object_bitmap_scan_replacements.py
        native_world_object_row_vector_replacements.py
        native_world_object_distance_replacements.py
        native_gsk_closest_points_replacements.py
        native_gsk_dispatch_flag_replacements.py
        native_world_shape_key_compaction_replacements.py
        native_world_shape_properties_replacements.py
        native_gsk_contact_pair_frame_replacements.py
        native_vehicle_x87_dispatch_331ecb_replacements.py
        native_vehicle_remainder_replacements.py
        native_world_float_control_replacements.py
        native_frame_update_support.py
        native_vehicle_controller_replacements.py
        native_vehicle_motion_updates.py
        native_physics_wake_replacements.py
        native_component_updates_tu15.py
        native_world_contact_creation_replacements.py
        native_world_contact_records_replacements.py
        native_world_contact_pair_replacements.py
        native_world_contact_speed_replacements.py
        native_world_contact_surface_replacements.py
        native_world_contact_response_replacements.py
        native_world_shape_dispatch_replacements.py
        native_world_contact_slots_replacements.py
        native_world_shape_vectors_replacements.py
        native_world_object_queries_replacements.py
        native_world_contact_properties_replacements.py
        native_world_contact_notification_replacements.py
        native_world_update_queries_replacements.py
        native_live_hull_update_replacements.py
        native_live_object_update_replacements.py
        native_pose_motion_replacements.py
        native_control_vectors_replacements.py
        native_model_bitmap_instructions.py
        native_model_lightmap_queries.py
        native_model_lightmap_hits.py
        native_render_records.py
        native_shadow_frame_table.py
        native_frame_shadow_culling.py
        native_seat_candidate_replacements.py
        native_effect_vectors_replacements.py
        native_solver_hull_facets_replacements.py
        native_solver_hull_owner_replacements.py
        native_body_updates_tu15.py
        native_vehicle_velocity_bc200_replacements.py
        native_vehicle_motion_prologue_20e350_replacements.py
        native_vehicle_wheel_offset_20e414_replacements.py
        native_vehicle_wheel_cross_product_20e481_replacements.py
        native_vehicle_wheel_force_20e4f4_replacements.py
        native_vehicle_wheel_response_20e6c3_replacements.py
        native_vehicle_wheel_output_20e91f_replacements.py
        native_vehicle_scratch_reset_20ea32_replacements.py
        native_vehicle_wheel_curve_20e84a_replacements.py
        native_vehicle_contact_output_20f6e0_replacements.py
        native_vehicle_contact_projection_20ee92_replacements.py
        native_vehicle_alternate_tangent_20f09a_replacements.py
        native_vehicle_contact_query_20f3a8_replacements.py
        native_vehicle_contact_collection_20ea64_replacements.py
        native_vehicle_contact_impulse_20ecf7_replacements.py
        native_vehicle_contact_surface_20f187_replacements.py
        native_audio_portal_selection_seed_replacements.py
        native_body_place_2e58f0_replacements.py
        native_crt_allocation_replacements.py
        native_world_constant_query_replacements.py
        native_crt_bounded_bytes_legacy_replacements.py
        native_mappack11_crt_replacements.py
        native_mappack11_virtual_alloc_replacements.py
        native_object_function_evaluate_replacements.py
        native_player_lifetime_replacements.py native_frame_multiplayer_tick.py native_frame_multiplayer_rules.py
        native_vehicle_contact_weight_20f209_replacements.py
        native_vehicle_slip_impulse_20f2d7_replacements.py
        native_vehicle_contact_release_call_20f8f4_replacements.py
        native_vehicle_contact_select_20f900_replacements.py
        native_vehicle_contact_force_20f631_replacements.py
        native_vehicle_motion_return_20fb5b_replacements.py
        native_vehicle_explicit_calls_replacements.py
        native_vehicle_contact_filter_20f9a0_replacements.py
        native_vehicle_descriptor_query_20f9b5_replacements.py
        native_vehicle_descriptor_result_20f9fd_replacements.py
        native_vehicle_descriptor_decrement_20fa84_replacements.py
        native_wake_world_frame_replacements.py
        native_body_destruction_replacements.py
        native_vehicle_marker_emission_1e1200_replacements.py
        native_vehicle_pose_update_b9770_replacements.py
        native_vehicle_component_update_replacements.py
        native_vehicle_motion_update_replacements.py
        native_frame_vehicle_flight.py
        native_vehicle_marker_matrix_bad60_replacements.py
        native_damage_update_flag_route_replacements.py native_damage_update_amounts_replacements.py
        native_damage_update_shield_recovery_replacements.py
        native_mopp_ray_traversal_replacements.py native_particle_draw_entry_replacements.py
        native_particle_physics_shapes_replacements.py
        native_particle_transform_basis_replacements.py
        native_particle_transform_projection_replacements.py
        native_particle_transform_matrix_calls_replacements.py
        native_particle_emitter_bound_replacements.py
        native_particle_update_location_transforms_replacements.py
        native_particle_cleanup_251650_replacements.py
        native_live_support_curve_17f8a0_replacements.py
        native_vehicle_function_opening_replacements.py
        native_vehicle_function_values.py native_frame_effect_runtime.py
        native_frame_effect_combat.py
        native_frame_backwash_effect.py
        native_frame_backwash_update.py
        native_frame_backwash_probe.py
        native_frame_waterworks_damage.py
        native_projectile_timer_fdf59_replacements.py
        native_projectile_ricochet_replacements.py
        native_projectile_material_lookup_replacements.py
        native_weapon_reload_replacements.py
        native_first_person_activity_replacements.py
        native_weapon_body_activity_replacements.py
        native_weapon_overlay_query_replacements.py
        native_frame_update_variants.py
        native_weapon_magazine_tick_replacements.py
        native_weapon_clip_lookup_replacements.py
        native_weapon_reserve_spend_replacements.py
        native_weapon_reserve_sum_replacements.py
        native_factory_placement_replacements.py
        native_factory_reservation_replacements.py
        native_factory_body_placement_replacements.py
        native_factory_model_blocks_replacements.py
        native_factory_model_queries_replacements.py
        native_factory_completion_replacements.py
        native_projectile_constructor_replacements.py
        native_projectile_post_collision_replacements.py
        native_projectile_state_transition_replacements.py
        native_projectile_post_collision_update_replacements.py
        native_projectile_post_collision_mark_replacements.py
        native_projectile_post_collision_request_replacements.py
        native_projectile_post_collision_removal_replacements.py
        native_projectile_collision_vector_replacements.py
        native_projectile_contact_object_gate_replacements.py
        native_unit_effect_frame_setup_replacements.py
        native_deae0_vector_source_replacements.py
        native_deae0_effect_vector_replacements.py
        native_deae0_effect_mode_replacements.py
        native_deae0_effect_flag_replacements.py
        native_deae0_difficulty_weight_replacements.py
        native_deae0_attachment_source_replacements.py
        native_deae0_effect_blend_replacements.py
        native_deae0_effect_weight_replacements.py
        native_deae0_effect_arguments_replacements.py
        native_deae0_response_arguments_replacements.py
        native_deae0_effect_dispatch_replacements.py
        native_deae0_response_calls_replacements.py
        native_deae0_effect_dispatch_arguments_replacements.py
        native_deae0_final_effect_return_replacements.py
        native_deae0_linked_effect_return_replacements.py
        native_deae0_flagged_effect_return_replacements.py
        native_deae0_extended_effect_frame_replacements.py
        native_deae0_final_transform_arguments_replacements.py
        native_deae0_transform_return_replacements.py
        native_deae0_root_lookup_replacements.py
        native_deae0_origin_velocity_replacements.py
        native_deae0_contact_arguments_replacements.py
        native_deae0_contact_result_replacements.py
        native_deae0_distance_arguments_replacements.py
        native_deae0_effect_distance_call_replacements.py
        native_deae0_effect_distance_replacements.py
        native_deae0_attachment_lookup_replacements.py
        native_deae0_attachment_scalar_replacements.py
        native_deae0_attachment_record_replacements.py
        native_deae0_attachment_delta_replacements.py
        native_deae0_attachment_orientation_replacements.py
        native_deae0_effect_direction_gate_replacements.py
        native_deae0_ray_arguments_replacements.py
        native_deae0_ray_first_result_replacements.py
        native_deae0_followup_ray_arguments_replacements.py
        native_deae0_ray_second_result_replacements.py
        native_deae0_ray_calls_replacements.py
        native_deae0_default_effect_frame_replacements.py
        native_deae0_effect_scalar_adjustment_replacements.py
        native_effect_knockback_query_e1b40_replacements.py
        native_deae0_publish_return_replacements.py
        native_projectile_impact_vector_gate_replacements.py
        native_projectile_impact_vectors_replacements.py
        native_projectile_impact_vector_rotation_replacements.py
        native_projectile_impact_placement_replacements.py
        native_projectile_contact_object_scale_replacements.py
        native_projectile_contact_separation_replacements.py
        native_projectile_vector_rotation_replacements.py
        native_projectile_response_frame_replacements.py
        native_projectile_contact_notification_replacements.py
        native_projectile_response_selector_replacements.py
        native_projectile_collision_step_replacements.py
        native_projectile_quiet_collision_step_replacements.py
        native_projectile_hit_response_replacements.py
        native_projectile_collision_query_loop_replacements.py
        native_projectile_travel_distance_replacements.py
        native_projectile_response_vector_gate_replacements.py
        native_projectile_deflection_vector_replacements.py
        native_projectile_deflection_projection_replacements.py
        native_projectile_deflection_basis_replacements.py
        native_projectile_deflection_tail_replacements.py
        native_projectile_contact_endpoint_replacements.py
        native_projectile_contact_ray_replacements.py
        native_projectile_contact_result_replacements.py
        native_projectile_contact_motion_replacements.py
        native_projectile_contact_motion_gate_replacements.py
        native_projectile_contact_routes_replacements.py
        native_projectile_contact_length_replacements.py
        native_projectile_contact_length_limit_replacements.py
        native_projectile_motion_inputs_replacements.py
        native_projectile_state_ffa30_replacements.py
        native_projectile_contact_fraction_replacements.py
        native_projectile_contact_fraction_terminal_replacements.py
        native_projectile_impact_context_replacements.py
        native_projectile_incident_vector_replacements.py
        native_projectile_impact_sources_replacements.py
        native_projectile_linked_effect_102460_replacements.py
        native_projectile_contact_damage_replacements.py
        native_projectile_contact_material_replacements.py
        native_projectile_impact_effect_replacements.py
        native_projectile_impact_presentation_replacements.py
        native_projectile_contact_angle_replacements.py
        native_projectile_response_handoff_replacements.py
        native_projectile_contact_speed_replacements.py
        native_projectile_effect_packet_replacements.py
        native_projectile_direct_damage_gate_replacements.py
        native_projectile_impact_scale_replacements.py
        native_projectile_motion_variance_replacements.py
        native_projectile_effect_frame_replacements.py
        native_projectile_direction_basis_replacements.py
        native_projectile_contact_transform_replacements.py
        native_projectile_effect_iteration_replacements.py
        native_projectile_contact_finalization_replacements.py
        native_projectile_follow_up_effects_replacements.py
        native_projectile_ray_query_replacements.py
        native_projectile_update_boundaries_replacements.py
        native_instant_projectile_launch_replacements.py
        native_barrel_fire_admission_replacements.py
        native_shot_publication_replacements.py
        native_placement_request_replacements.py
        native_projectile_birth_replacements.py
        native_projectile_launch_frame_replacements.py
        native_projectile_firing_context_replacements.py
        native_projectile_pending_shots_replacements.py
        native_projectile_spawn_velocity_replacements.py
        native_projectile_spread_angle_replacements.py
        native_projectile_activation_replacements.py
        native_weapon_fire_observation_replacements.py
        native_sniper_firing_leaf_replacements.py
        native_shot_owner_view_feedback_replacements.py
        native_cluster_object_iterator_replacements.py
        native_projectile_spread_perturbation_148e20_replacements.py
        native_weapon_target_admission_10b4b0_replacements.py
        native_projectile_player_aim_entry_1ad7f0_replacements.py
        native_player_possession_cdbb0_replacements.py
        native_effect_record_1eeb00_replacements.py
        native_combat_action_e82a0_opening_replacements.py
        native_combat_action_e82a0_effect_attachment_replacements.py
        native_combat_action_e82a0_effect_delta_replacements.py
        native_combat_action_e82a0_attachment_orientation_replacements.py
        native_combat_action_e82a0_ray_setup_replacements.py
        native_combat_action_e82a0_ray_result_replacements.py
        native_combat_action_e82a0_second_ray_replacements.py
        native_combat_action_e82a0_second_ray_result_replacements.py
        native_combat_action_e82a0_effect_selector_replacements.py
        native_combat_action_e82a0_contact_alternate_replacements.py
        native_combat_action_e82a0_ray_direction_replacements.py
        native_combat_action_e82a0_result_publication_replacements.py
        native_combat_action_e82a0_orientation_tail_replacements.py
        native_combat_action_1864e0_contact_query_replacements.py
        native_combat_action_1864e0_contact_selection_replacements.py
        native_combat_action_1864e0_contact_controls_replacements.py
        native_combat_action_1864e0_mask_call_replacements.py
        native_combat_action_1864e0_shape_dispatch_replacements.py
        native_combat_action_1864e0_agent_call_replacements.py
        native_combat_action_1864e0_pair_cleanup_replacements.py
        native_combat_action_1ce080_fp_mask_replacements.py
        native_combat_action_predicate_e8900_replacements.py
        native_combat_action_melee_admission_e8110_replacements.py
        native_combat_action_melee_queries_e8110_replacements.py
        native_combat_action_melee_result_e8110_replacements.py
        native_weapon_range_admission_1adc90_replacements.py
        native_observed_wake_chain_b9390_replacements.py
        native_projectile_shooter_observers_replacements.py
        native_collision_ray_observed_replacements.py
        native_collision_ray_cluster_plane_replacements.py
        native_collision_ray_cluster_hit_replacements.py
        native_collision_ray_cluster_object_entry_replacements.py
        native_collision_ray_object_shape_replacements.py
        native_collision_ray_cluster_cleanup_replacements.py
        native_collision_ray_clearance_fraction_replacements.py
        native_collision_ray_child_observed_replacements.py
        native_collision_ray_ai_cluster_model_replacements.py
        native_collision_ray_ai_cluster_object_entry_replacements.py
        native_collision_ray_ai_cluster_iteration_replacements.py
        native_collision_ray_ai_clearance_fraction_replacements.py
        native_collision_ray_ai_endpoint_replacements.py
        native_ai_frame_collision_ray_object_shape_replacements.py
        native_ai_frame_collision_ray_opening_replacements.py
        native_ai_frame_collision_ray_structure_result_replacements.py
        native_collision_ray_ai_cluster_selection_replacements.py
        native_ai_frame_collision_ray_object_bounds_replacements.py
        native_collision_ray_ai_cluster_query_replacements.py
        native_weapon_trigger_input_105500_replacements.py
        native_weapon_trigger_release_108040_replacements.py
        native_barrel_recovery_replacements.py
        native_crt_floor_replacements.py
        native_crt_pow_replacements.py
        native_crt_parser_emission_replacements.py
        native_virtual_alloc_wrapper_replacements.py
        native_lens_draw_device_state_replacements.py
        native_lens_draw_packet_publication_replacements.py
        native_lens_draw_device_setup_replacements.py
        native_lens_draw_device_snapshot_replacements.py
        native_lens_draw_packet_return_replacements.py
        native_lens_draw_packet_seam_replacements.py
        native_lens_draw_device_growth_replacements.py
        native_lens_draw_zero_state_replacements.py
        native_lens_frame_setup.py native_lens_frame_projection.py
        native_lens_frame_device.py native_lens_frame_draw.py
        native_lens_frame_texture.py
        native_lens_world_pass_handoff_replacements.py
        native_weapon_owner_107080_replacements.py
        native_weapon_inventory_slot_107020_replacements.py
        native_weapon_action_transition_105200_replacements.py
        native_surface_reference_11e850_replacements.py
        native_weapon_trigger_barrel_admission_107610_replacements.py
        native_effect_observer_unlink_17a4a0_replacements.py
        native_effect_observer_cleanup_17e320_replacements.py
        native_effect_observer_retire_17e250_replacements.py
        native_weapon_hud_status_1055f0_replacements.py
        native_weapon_hud_status_reload_1055f0_replacements.py
        native_lens_query_walk_replacements.py
        native_death_cycle_opening_replacements.py
        native_death_cycle_activity_replacements.py
        native_death_cycle_transition_replacements.py
        native_death_cycle_expiration_replacements.py
        native_death_cycle_motion_replacements.py
        native_death_cycle_motion_records_10387c_replacements.py
        native_death_cycle_timer_tail_replacements.py
        native_death_cycle_object_timer_replacements.py
        native_death_cycle_timer_notification_replacements.py
        native_death_cycle_record_route_replacements.py
        native_death_cycle_record_blend_replacements.py
        native_death_cycle_motion_finalize_replacements.py
        native_death_cycle_motion_cleanup_replacements.py
        native_death_cycle_motion_link_replacements.py
        native_death_cycle_record_effects_replacements.py
        native_player_finished_1f0670_replacements.py
        native_player_finished_angle_slot_replacements.py
        native_player_finished_weapon_slot_replacements.py
        native_player_finished_hot_slots_replacements.py
        native_player_finished_cold_slots_replacements.py
        native_particle_observer_lens_replacements.py
        native_collision_pair_2f88d0_replacements.py
        native_convex_process_prefix_2f8b60_replacements.py
        native_moving_shape_frame_replacements.py
        native_collision_cache_309060_replacements.py
        native_collision_cache_305560_contact_replacements.py
        native_contrail_vertex_emission_replacements.py
        native_contrail_point_sample_replacements.py
        native_contrail_point_update_replacements.py
        native_contrail_camera_facing_replacements.py
        native_contrail_adjacent_sample_replacements.py
        native_contrail_object_tint_replacements.py
        native_contrail_object_color_replacements.py
        native_contrail_orientation_setup_replacements.py
        native_contrail_draw_frame_replacements.py
        native_contrail_planar_facing_replacements.py
        native_contrail_bitmap_selector_replacements.py
        native_contrail_effect_launch_replacements.py
        native_contrail_effect_projection_replacements.py
        native_contrail_effect_tagged_lookup_replacements.py
        native_contrail_effect_default_vector_replacements.py
        native_contrail_effect_authored_vector_replacements.py
        native_contrail_effect_authored_offset_replacements.py
        native_contrail_view_fade_replacements.py
        native_contrail_transition_curve_replacements.py
        native_fog_resolution_replacements.py native_fog_accumulation_replacements.py
        native_fog_projected_merge_replacements.py
        native_fog_cluster_sky_replacements.py
        native_fog_remaining_replacements.py
        native_patchy_fog_replacements.py native_fog_cluster_finish_replacements.py
        native_fog_plane_classifier_replacements.py native_fog_plane_projection_replacements.py
        native_fog_plane_output_replacements.py native_fog_plane_transform_replacements.py
        native_fog_plane_call_replacements.py
        native_mopp_quantized_aabb_30a1e0_replacements.py)
        set(helper_path "${CMAKE_CURRENT_SOURCE_DIR}/tools/${helper}")
        if(EXISTS "${helper_path}")
            list(APPEND binding_helpers "${helper_path}")
        endif()
    endforeach()
    set(preparation_script "${CMAKE_CURRENT_SOURCE_DIR}/tools/specialize_native_operands.py")
    if(relative STREQUAL "physics/vehicles/physics_vehicle_motion_generated.cpp")
        list(APPEND binding_helpers
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_vehicle_transforms_replacements.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_backwash_motion.py")
    elseif(relative STREQUAL HALO2_NATIVE_CRT_ALLOCATION_WORLD_SOURCE)
        list(APPEND binding_helpers "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_world_collision_update_replacements.py")
    endif()
    set(preparation_flags)
    if(relative STREQUAL "physics/vehicles/physics_vehicle_contact_state_tu15_generated.cpp" OR
       relative STREQUAL "physics/physics_phantom_force_tu15_generated.cpp")
        # These TU1.5-only providers have no selected() relocation table.
        set(preparation_script "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_vehicle_contact_updates_tu15.py")
        set(binding_helpers
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_phantom.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_turf_forces.py")
    elseif(relative IN_LIST HALO2_NATIVE_OBJECT_LOOKUP_SOURCES)
        list(APPEND binding_helpers "${preparation_script}")
        set(preparation_script "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_object_lookup_production.py")
        if(HALO2_SPECIALIZE_NATIVE_OPERANDS AND NOT relative IN_LIST HALO2_NATIVE_OBJECT_LOOKUP_RAW_SOURCES)
            list(APPEND preparation_flags --specialize)
        endif()
    elseif(relative STREQUAL HALO2_NATIVE_COMBAT_ACTION_SOURCE)
        list(APPEND preparation_flags --bind-combat-native-entries)
        list(APPEND binding_helpers "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_observed_weapon_slot_replacements.py")
        if(NOT HALO2_SPECIALIZE_NATIVE_OPERANDS)
            list(APPEND preparation_flags --without-operand-specialization)
        endif()
    elseif(relative STREQUAL HALO2_NATIVE_LIVE_SUPPORT_SOURCE)
        list(APPEND preparation_flags --bind-live-support-native-entries --bind-bsp-contact-visit)
        list(APPEND binding_helpers
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_observed_attachment_refresh_replacements.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_observed_light_reconnect_replacements.py")
        if(NOT HALO2_SPECIALIZE_NATIVE_OPERANDS)
            list(APPEND preparation_flags --without-operand-specialization)
        endif()
    elseif(relative STREQUAL HALO2_NATIVE_ACTOR_BEHAVIOR_SOURCE)
        list(APPEND preparation_flags --bind-actor-behavior-crt-entries)
        if(NOT HALO2_SPECIALIZE_NATIVE_OPERANDS)
            list(APPEND preparation_flags --without-operand-specialization)
        endif()
    elseif(relative STREQUAL HALO2_NATIVE_CRT_POW_SOURCE)
        list(APPEND preparation_flags --bind-crt-pow)
        if(NOT HALO2_SPECIALIZE_NATIVE_OPERANDS)
            list(APPEND preparation_flags --without-operand-specialization)
        endif()
    elseif(relative IN_LIST HALO2_NATIVE_STOCK_HOSTILITY_SOURCES)
        list(APPEND preparation_flags --bind-stock-hostility-children)
        if(relative STREQUAL "gameplay/multiplayer/source_multiplayer_engines_tu15_generated.cpp")
            list(APPEND binding_helpers "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_world_command.py")
            list(APPEND preparation_flags --bind-file-seek)
        endif()
        if(NOT HALO2_SPECIALIZE_NATIVE_OPERANDS)
            list(APPEND preparation_flags --without-operand-specialization)
        endif()
    elseif(relative STREQUAL HALO2_NATIVE_VEHICLE_DIRECTOR_SOURCE)
        list(APPEND preparation_flags --bind-vehicle-magnification)
        if(NOT HALO2_SPECIALIZE_NATIVE_OPERANDS)
            list(APPEND preparation_flags --without-operand-specialization)
        endif()
    elseif(relative STREQUAL HALO2_NATIVE_MAPPACK_RELATED_OBJECT_SOURCE)
        list(APPEND preparation_flags --bind-mappack-related-object --without-operand-specialization)
    elseif(relative STREQUAL HALO2_NATIVE_DEATH_WORLD_SCHEDULER_SOURCE)
        list(APPEND preparation_flags --bind-object-heap-pressure --without-operand-specialization)
    elseif(relative STREQUAL HALO2_NATIVE_MAPPACK_SEGMENT_SOURCE)
        list(APPEND binding_helpers "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_mappack_segment_sphere_replacements.py")
        list(APPEND preparation_flags --bind-mappack-segment-sphere --without-operand-specialization)
    elseif(relative STREQUAL HALO2_NATIVE_NETWORK_SEEK_SOURCE)
        list(APPEND preparation_flags --bind-file-seek --without-operand-specialization)
    elseif(relative STREQUAL HALO2_NATIVE_CACHE_LANGUAGE_SOURCE)
        list(APPEND preparation_flags --bind-cache-language)
        if(NOT HALO2_SPECIALIZE_NATIVE_OPERANDS)
            list(APPEND preparation_flags --without-operand-specialization)
        endif()
    elseif(relative STREQUAL HALO2_NATIVE_ARENA_CRC32_SOURCE)
        list(APPEND preparation_flags --bind-arena-crc32-table)
        if(NOT HALO2_SPECIALIZE_NATIVE_OPERANDS)
            list(APPEND preparation_flags --without-operand-specialization)
        endif()
    elseif(relative STREQUAL HALO2_NATIVE_MAP_WORLD_CRT_SOURCE)
        list(APPEND preparation_flags --bind-map-world-crt)
        if(NOT HALO2_SPECIALIZE_NATIVE_OPERANDS)
            list(APPEND preparation_flags --without-operand-specialization)
        endif()
    elseif(relative STREQUAL HALO2_NATIVE_LENS_FLARE_SOURCE)
        if(NOT HALO2_SPECIALIZE_NATIVE_OPERANDS)
            list(APPEND preparation_flags --without-operand-specialization)
        endif()
    elseif(relative IN_LIST HALO2_NATIVE_BOUNDED_BYTES_SOURCES)
        list(APPEND preparation_flags --bind-bounded-bytes)
        if(NOT HALO2_SPECIALIZE_NATIVE_OPERANDS)
            list(APPEND preparation_flags --without-operand-specialization)
        endif()
    elseif(relative STREQUAL HALO2_NATIVE_CRT_REVERSE_BYTE_SEARCH_SOURCE)
        list(APPEND preparation_flags --bind-reverse-byte-search)
        if(NOT HALO2_SPECIALIZE_NATIVE_OPERANDS)
            list(APPEND preparation_flags --without-operand-specialization)
        endif()
    elseif(relative IN_LIST HALO2_NATIVE_FULL_STACK_PROBE_SOURCES)
        list(APPEND preparation_flags --bind-full-stack-probe)
        if(NOT HALO2_SPECIALIZE_NATIVE_OPERANDS)
            list(APPEND preparation_flags --without-operand-specialization)
        endif()
    elseif(relative STREQUAL HALO2_NATIVE_CRT_ALLOCATION_WORLD_SOURCE OR
           relative STREQUAL HALO2_NATIVE_CRT_ALLOCATION_FIXED_SOURCE)
        list(APPEND preparation_flags --bind-crt-allocation)
        if(relative STREQUAL HALO2_NATIVE_CRT_ALLOCATION_FIXED_SOURCE)
            list(APPEND preparation_flags --bind-bsp-contact-visit)
        endif()
        if(NOT HALO2_SPECIALIZE_NATIVE_OPERANDS OR relative STREQUAL HALO2_NATIVE_CRT_ALLOCATION_FIXED_SOURCE)
            list(APPEND preparation_flags --without-operand-specialization)
        endif()
    elseif(relative STREQUAL HALO2_NATIVE_LEGACY_CRT_BOUNDED_BYTES_SOURCE)
        list(APPEND preparation_flags --bind-legacy-crt-bounded-bytes)
        if(NOT HALO2_SPECIALIZE_NATIVE_OPERANDS)
            list(APPEND preparation_flags --without-operand-specialization)
        endif()
    endif()
    if(relative IN_LIST HALO2_NATIVE_TU15_CRC32_INITIALIZER_SOURCES)
        list(APPEND binding_helpers "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_crc32_initializer_replacements.py")
        list(APPEND preparation_flags --bind-tu15-crc32-initializer)
        if(NOT HALO2_SPECIALIZE_NATIVE_OPERANDS AND NOT --without-operand-specialization IN_LIST preparation_flags)
            list(APPEND preparation_flags --without-operand-specialization)
        endif()
    endif()
    if(relative IN_LIST HALO2_NATIVE_CONVEX_EXTENT_SOURCES)
        list(APPEND binding_helpers "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_convex_extents_replacements.py")
        if(NOT HALO2_SPECIALIZE_NATIVE_OPERANDS AND NOT --without-operand-specialization IN_LIST preparation_flags)
            list(APPEND preparation_flags --without-operand-specialization)
        endif()
    endif()
    if(relative STREQUAL "physics/runtime/physics_world_runtime_generated.cpp" OR
       relative STREQUAL HALO2_NATIVE_MAP_WORLD_CRT_SOURCE)
        list(APPEND binding_helpers
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_world_command.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_world_queries.py"
        )
    endif()
    if(relative STREQUAL "gameplay/units/source_damage_delivery_runtime_generated.cpp")
        list(APPEND binding_helpers "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_damage_delivery.py")
    endif()
    if(relative STREQUAL "gameplay/objects/source_sandbox_special_tu15_generated.cpp")
        list(APPEND binding_helpers
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_sandbox_aim.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_waterworks_damage.py")
    endif()
    if(relative STREQUAL "rendering/renderer/source_scene_device_constructor_tu15_generated.cpp" OR
       relative STREQUAL "rendering/shadows/source_shadow_frame_tu15_generated.cpp")
        list(APPEND binding_helpers "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_volume_submission.py")
    endif()
    if(relative STREQUAL "rendering/effects/source_contrail_geometry_tu15_generated.cpp")
        list(APPEND binding_helpers "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_contrail.py")
    endif()
    if(relative STREQUAL HALO2_NATIVE_COMBAT_ACTION_SOURCE OR
       relative STREQUAL "gameplay/units/death_cycle_runtime_tu15_generated.cpp")
        list(APPEND binding_helpers
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_effect_update.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/physics/runtime/native_tu15_frame_effect_update_state.hpp")
    endif()
    if(relative STREQUAL "gameplay/units/death_cycle_runtime_tu15_generated.cpp")
        list(APPEND binding_helpers
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_scene_callbacks.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_death_bodies.py")
    endif()
    if(relative STREQUAL "rendering/renderer/source_scene_device_constructor_tu15_generated.cpp" OR
       relative STREQUAL "gameplay/multiplayer/source_multiplayer_engines_tu15_generated.cpp" OR
       relative STREQUAL "gameplay/objects/source_sandbox_special_tu15_generated.cpp")
        list(APPEND binding_helpers "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_scene_callbacks.py")
    endif()
    if(relative STREQUAL HALO2_NATIVE_LIVE_SUPPORT_SOURCE)
        list(APPEND binding_helpers
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_scene_callbacks.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_update_callbacks.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_update_bodies.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_backwash_live.py")
    endif()
    if(relative STREQUAL "gameplay/multiplayer/source_multiplayer_engines_tu15_generated.cpp" OR
       relative STREQUAL "gameplay/units/death_cycle_runtime_tu15_generated.cpp" OR
       relative STREQUAL "gameplay/units/source_combat_action_tu15_generated.cpp" OR
       relative STREQUAL "rendering/effects/source_effect_particle_draw_tu15_generated.cpp" OR
       relative STREQUAL "rendering/renderer/source_scene_device_constructor_tu15_generated.cpp" OR
       relative STREQUAL "runtime/source_map_world_support_tu15_generated.cpp")
        list(APPEND binding_helpers
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_move_contacts.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_effect_runtime.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_decals.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_map_routes.py")
    endif()
    if(relative STREQUAL HALO2_NATIVE_MAP_WORLD_CRT_SOURCE)
        list(APPEND binding_helpers "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_map_support.py")
    endif()
    if(relative STREQUAL "physics/runtime/physics_world_runtime_generated.cpp")
        list(APPEND binding_helpers
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_world_contacts.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_world_factory.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_world_setup.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_world_heap.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_world_observed.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_observed_body_property_replacements.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_observed_world_manager_grid_replacements.py")
    endif()
    if(relative IN_LIST HALO2_NATIVE_TU15_CRC32_EXTERNAL_PARENT_SOURCES)
        list(APPEND binding_helpers "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_crc32_initializer_replacements.py")
        list(APPEND preparation_flags --bind-tu15-crc32-external-parent)
        if(NOT HALO2_SPECIALIZE_NATIVE_OPERANDS AND NOT --without-operand-specialization IN_LIST preparation_flags)
            list(APPEND preparation_flags --without-operand-specialization)
        endif()
    endif()
    if(relative STREQUAL HALO2_NATIVE_LIVE_SUPPORT_SOURCE OR
       relative STREQUAL "rendering/effects/source_lens_draw_tu15_generated.cpp" OR
       relative STREQUAL "rendering/models/source_model_render_tu15_generated.cpp")
        list(APPEND binding_helpers "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_model_color_production.py")
    endif()
    if(relative STREQUAL "rendering/models/source_model_render_tu15_generated.cpp")
        list(APPEND binding_helpers
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_move_contacts.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_model_render.py")
    endif()
    if((relative STREQUAL "rendering/models/source_model_render_tu15_generated.cpp" OR
        relative STREQUAL HALO2_NATIVE_MAP_WORLD_CRT_SOURCE) AND
       EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_object_sound.py")
        list(APPEND binding_helpers "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_object_sound.py")
    endif()
    if(relative STREQUAL HALO2_NATIVE_LIVE_SUPPORT_SOURCE OR
       relative STREQUAL HALO2_NATIVE_CRT_ALLOCATION_FIXED_SOURCE)
        list(APPEND binding_helpers "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_bsp_contact_visit_replacements.py")
        list(APPEND binding_helpers "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_bsp_sphere_tree_replacements.py")
        list(APPEND binding_helpers "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_bsp_contact_query_replacements.py")
    endif()
    if(relative STREQUAL HALO2_NATIVE_LIVE_SUPPORT_SOURCE OR
       relative STREQUAL "campaign/ai/source_ai_frame_tu15_generated.cpp")
        list(APPEND binding_helpers "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_tu15_segment_sphere_replacements.py"
             "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_mappack_segment_sphere_replacements.py"
             "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_observed_bsp_point_leaf_replacements.py"
             "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_bsp_oriented_plane_replacements.py")
    endif()
    if(relative STREQUAL HALO2_NATIVE_LIVE_SUPPORT_SOURCE OR
       relative STREQUAL HALO2_NATIVE_MAPPACK_RELATED_OBJECT_SOURCE OR
       relative STREQUAL "campaign/ai/source_ai_frame_tu15_generated.cpp" OR
       relative STREQUAL "rendering/shadows/source_shadow_frame_tu15_generated.cpp")
        list(APPEND binding_helpers "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_tu15_dominant_axis_replacements.py")
    endif()
    if(relative STREQUAL HALO2_NATIVE_LIVE_SUPPORT_SOURCE)
        list(APPEND binding_helpers
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_vehicle_command.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_impact.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_object_contact.py")
    endif()
    if(relative STREQUAL HALO2_NATIVE_LIVE_SUPPORT_SOURCE OR relative STREQUAL HALO2_NATIVE_MAP_WORLD_CRT_SOURCE)
        list(APPEND binding_helpers
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_bsp_surface_distance_replacements.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_move_contacts.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_frame_decals.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_bsp_polygon_clip_replacements.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_bsp_surface_unproject_replacements.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_bsp_surface_scan_replacements.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_bsp_projected_transform_replacements.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_bsp_packed_normal_replacements.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_bsp_contact_chain_replacements.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_tu15_normalized_direction_angle_replacements.py")
    endif()
    if(relative STREQUAL HALO2_NATIVE_LIVE_SUPPORT_SOURCE OR
       relative STREQUAL "gameplay/objects/source_sandbox_special_tu15_generated.cpp")
        list(APPEND binding_helpers
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_observed_point_transform_replacements.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_observed_object_root_location_replacements.py")
    endif()
    if(relative STREQUAL HALO2_NATIVE_LIVE_SUPPORT_SOURCE)
        list(APPEND binding_helpers
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_observed_location_from_point_replacements.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_scenery_lightmap_lookup_replacements.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_observed_inline_sphere_bounds_replacements.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_observed_havok_record_reset_replacements.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_observed_physics_disconnect_replacements.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_tu15_spatial_marker_filter_replacements.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_tu15_projectile_spin_replacements.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_tu15_contact_material_groups_replacements.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_bsp_contact_orientation_blend_replacements.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_observed_weapon_slot_replacements.py")
    endif()
    add_custom_command(OUTPUT "${specialized}" "${receipt}"
        COMMAND "${Python3_EXECUTABLE}" -B "${preparation_script}"
            --source "${original}" --output "${specialized}" ${preparation_flags}
        DEPENDS "${original}" "${preparation_script}" ${binding_helpers}
        COMMENT "Preparing native compiler input from ${stem}" VERBATIM)
    # Retain any source-specific build contracts; the containing target keeps
    # its original libraries, definitions and strict arithmetic flags.
    foreach(property COMPILE_OPTIONS COMPILE_FLAGS COMPILE_DEFINITIONS INCLUDE_DIRECTORIES)
        get_source_file_property(value "${source}" ${property})
        if(value AND NOT value STREQUAL "NOTFOUND")
            set_source_files_properties("${specialized}" PROPERTIES ${property} "${value}")
        endif()
    endforeach()
    get_filename_component(original_directory "${original}" DIRECTORY)
    set_property(SOURCE "${specialized}" APPEND PROPERTY INCLUDE_DIRECTORIES "${original_directory}")
    set(${output} "${specialized}" PARENT_SCOPE)
endfunction()

function(halo2_specialize_native_target target)
    if(NOT TARGET ${target})
        return()
    endif()
    get_target_property(sources ${target} SOURCES)
    set(specialized_directory "${CMAKE_CURRENT_BINARY_DIR}/native-operands")
    set(updated)
    foreach(source IN LISTS sources)
        get_filename_component(original "${source}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
        file(RELATIVE_PATH relative "${CMAKE_CURRENT_SOURCE_DIR}/src" "${original}")
        # Explicitly specialized sources are already target members. They
        # become readable after the first build and keep their dispatch map.
        cmake_path(IS_PREFIX specialized_directory "${original}" NORMALIZE already_specialized)
        if(relative IN_LIST HALO2_NATIVE_OBJECT_LOOKUP_SOURCES OR relative STREQUAL HALO2_NATIVE_COMBAT_ACTION_SOURCE OR
           relative STREQUAL HALO2_NATIVE_ACTOR_BEHAVIOR_SOURCE OR
           relative STREQUAL HALO2_NATIVE_CRT_POW_SOURCE OR
           relative IN_LIST HALO2_NATIVE_STOCK_HOSTILITY_SOURCES OR
           relative STREQUAL HALO2_NATIVE_VEHICLE_DIRECTOR_SOURCE OR relative STREQUAL HALO2_NATIVE_MAPPACK_RELATED_OBJECT_SOURCE OR
           relative IN_LIST HALO2_NATIVE_CONVEX_EXTENT_SOURCES OR relative STREQUAL HALO2_NATIVE_CRT_ALLOCATION_FIXED_SOURCE OR
           relative STREQUAL HALO2_NATIVE_DEATH_WORLD_SCHEDULER_SOURCE OR
           relative STREQUAL HALO2_NATIVE_MAPPACK_SEGMENT_SOURCE OR
           relative STREQUAL HALO2_NATIVE_LEGACY_CRT_BOUNDED_BYTES_SOURCE OR
           relative STREQUAL HALO2_NATIVE_CRT_REVERSE_BYTE_SEARCH_SOURCE OR
           relative STREQUAL HALO2_NATIVE_CACHE_LANGUAGE_SOURCE OR
           relative STREQUAL HALO2_NATIVE_MAP_WORLD_CRT_SOURCE OR
           relative STREQUAL HALO2_NATIVE_ARENA_CRC32_SOURCE OR
           relative IN_LIST HALO2_NATIVE_TU15_CRC32_EXTERNAL_PARENT_SOURCES OR
           relative IN_LIST HALO2_NATIVE_TU15_CRC32_INITIALIZER_SOURCES OR
           relative STREQUAL HALO2_NATIVE_LENS_FLARE_SOURCE OR
           relative IN_LIST HALO2_NATIVE_FULL_STACK_PROBE_SOURCES OR
           relative IN_LIST HALO2_NATIVE_BOUNDED_BYTES_SOURCES)
            halo2_native_operand_source(specialized "${source}")
            list(APPEND updated "${specialized}")
            continue()
        elseif(HALO2_SPECIALIZE_NATIVE_OPERANDS AND NOT already_specialized AND
            EXISTS "${original}" AND source MATCHES "_generated\\.cpp$")
            file(STRINGS "${original}" mapping LIMIT_COUNT 1
                REGEX "^std::uint32_t selected\\(std::uint32_t p,SourcePhysicsContactImage image\\)")
            if(mapping)
                halo2_native_operand_source(specialized "${source}")
                list(APPEND updated "${specialized}")
                continue()
            endif()
        endif()
        list(APPEND updated "${source}")
    endforeach()
    set_property(TARGET ${target} PROPERTY SOURCES "${updated}")
endfunction()
