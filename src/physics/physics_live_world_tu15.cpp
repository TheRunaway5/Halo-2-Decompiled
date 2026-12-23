#include "physics/runtime/native_tu15_arena_world_publication.hpp"
#include "physics/runtime/native_tu15_collection_exchange.hpp"
#include "physics/runtime/native_tu15_frame_weld.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_frame_cache_clock.hpp"
#include "physics/runtime/native_tu15_collision_ray_arguments.hpp"
#include "gameplay/objects/native_tu15_frame_first_person_models.hpp"
#include "gameplay/objects/native_tu15_object_scalar_transfer.hpp"
#ifdef HALO2_ACCOUNT_REQUIRED_CALLS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#ifdef HALO2_NATIVE_FRAME_TICK
#include "physics/runtime/native_tu15_frame_search_kernel.hpp"
#include "physics/runtime/native_tu15_frame_record_step_kernel.hpp"
#include "physics/runtime/native_tu15_frame_convex_bounds_kernel.hpp"
#include "physics/runtime/native_tu15_frame_hull_support_kernel.hpp"
#include "physics/runtime/native_tu15_frame_iterator_kernel.hpp"
#include "physics/runtime/native_tu15_frame_definition_kernel.hpp"
#include "gameplay/weapons/native_tu15_frame_weapon_dispatch_kernel.hpp"
#include "gameplay/weapons/native_tu15_frame_marker_kernel.hpp"
#include "physics/runtime/native_tu15_frame_descriptor_nodes_kernel.hpp"
#include "physics/runtime/native_tu15_frame_channel_position_kernel.hpp"
#include "physics/runtime/native_tu15_frame_resource_query_kernel.hpp"
#include "physics/runtime/native_tu15_frame_geometry_read_kernel.hpp"
#include "physics/runtime/native_tu15_frame_slots_kernel.hpp"
#ifdef HALO2_NATIVE_FRAME_PLAYER_WALK
#include "physics/runtime/native_tu15_frame_player_walk_kernel.hpp"
#endif
#include "physics/runtime/native_tu15_frame_marked_submission_kernel.hpp"
#include "physics/runtime/native_tu15_frame_effect_update_kernel.hpp"
#include "physics/runtime/native_tu15_frame_effect_systems_kernel.hpp"
#include "physics/runtime/native_tu15_frame_effect_transfer_kernel.hpp"
#include "physics/runtime/native_tu15_frame_effect_event_kernel.hpp"
#include "physics/runtime/native_tu15_frame_effect_iterator_kernel.hpp"
#include "physics/runtime/native_tu15_frame_pair_cache_kernel.hpp"
#include "physics/runtime/native_tu15_frame_simplex_kernel.hpp"
#include "physics/runtime/native_tu15_frame_stores_kernel.hpp"
#include "physics/runtime/native_tu15_frame_collision_ray.hpp"
#include "physics/runtime/native_tu15_frame_particle_root.hpp"
#include "physics/runtime/native_tu15_frame_mopp_ray_kernel.hpp"
#include "physics/runtime/native_tu15_frame_ray_program.hpp"
#include "physics/runtime/native_tu15_frame_bound_sweep_kernel.hpp"
#include "physics/runtime/native_tu15_frame_instance_polygon.hpp"
#include "physics/runtime/native_tu15_frame_steering_power_scope.hpp"
#include "physics/runtime/native_tu15_frame_vehicle_contact_scope.hpp"
#include "physics/runtime/native_tu15_frame_camera_aim_scope.hpp"
#include "physics/runtime/native_tu15_frame_player_sphere_kernel.hpp"
#include "physics/runtime/native_tu15_frame_facing_basis_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_updates_scope.hpp"
#include "physics/runtime/native_tu15_frame_inverse_scope.hpp"
#include "physics/runtime/native_tu15_frame_body_query_scope.hpp"
#include "physics/runtime/native_tu15_frame_orientation_scope.hpp"
#include "physics/runtime/native_tu15_frame_kind_slot_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_override_scope.hpp"
#include "physics/runtime/native_tu15_frame_slot_kinds_scope.hpp"
#include "physics/runtime/native_tu15_frame_emitter_flags_scope.hpp"
#include "physics/runtime/native_tu15_frame_wake_chain_scope.hpp"
#include "physics/runtime/native_tu15_frame_item_notice_scope.hpp"
#include "physics/runtime/native_tu15_frame_motion_kind_scope.hpp"
#include "physics/runtime/native_tu15_frame_resource_resident_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_position_scope.hpp"
#include "physics/runtime/native_tu15_frame_root_point_scope.hpp"
#include "physics/runtime/native_tu15_frame_light_shape_source_scope.hpp"
#include "physics/runtime/native_tu15_frame_hostility_relation_scope.hpp"
#include "physics/runtime/native_tu15_frame_wake_tree_scope.hpp"
#include "physics/runtime/native_tu15_frame_seat_mode_scope.hpp"
#include "physics/runtime/native_tu15_frame_datum_visit_scope.hpp"
#include "physics/runtime/native_tu15_frame_vehicle_contact_active_scope.hpp"
#include "physics/runtime/native_tu15_frame_light_shape_scope.hpp"
#include "physics/runtime/native_tu15_frame_component_velocities_scope.hpp"
#include "physics/runtime/native_tu15_frame_countdown_step_scope.hpp"
#include "physics/runtime/native_tu15_frame_root_flag_scope.hpp"
#include "physics/runtime/native_tu15_frame_root_words_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_velocity_scope.hpp"
#include "physics/runtime/native_tu15_frame_packed_color_scope.hpp"
#include "physics/runtime/native_tu15_frame_vector3_normalize_scope.hpp"
#include "physics/runtime/native_tu15_frame_cluster_pairs_scope.hpp"
#include "physics/runtime/native_tu15_frame_perpendicular_scope.hpp"
#include "physics/runtime/native_tu15_frame_quaternion_matrix_scope.hpp"
#include "physics/runtime/native_tu15_frame_session_variant_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_direction_table_scope.hpp"
#include "physics/runtime/native_tu15_frame_transform_product_scope.hpp"
#include "physics/runtime/native_tu15_frame_basis_matrix_scope.hpp"
#include "physics/runtime/native_tu15_frame_rotation_quaternion_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_chain_scope.hpp"
#include "physics/runtime/native_tu15_frame_charge_gate_scope.hpp"
#include "physics/runtime/native_tu15_frame_variant_option_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_body_scope.hpp"
#include "physics/runtime/native_tu15_frame_affine_inverse_scope.hpp"
#include "physics/runtime/native_tu15_frame_child_unit_scope.hpp"
#include "physics/runtime/native_tu15_frame_datum_try_get_scope.hpp"
#include "physics/runtime/native_tu15_frame_compute_perpendicular_scope.hpp"
#include "physics/runtime/native_tu15_frame_vector_normalize_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_root_scope.hpp"
#include "physics/runtime/native_tu15_frame_stack_probe_scope.hpp"
#include "physics/runtime/native_tu15_frame_body_island_scope.hpp"
#include "physics/runtime/native_tu15_frame_havok_transform_mul_scope.hpp"
#include "physics/runtime/native_tu15_frame_seconds_to_ticks_scope.hpp"
#include "physics/runtime/native_tu15_frame_datum_delete_scope.hpp"
#include "physics/runtime/native_tu15_frame_normalize_vector3_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_hierarchy_root_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_root_flag_scope.hpp"
#include "physics/runtime/native_tu15_frame_record_search_scope.hpp"
#include "physics/runtime/native_tu15_frame_damage_data_init_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_falling_check_scope.hpp"
#include "physics/runtime/native_tu15_frame_datum_allocate_scope.hpp"
#include "physics/runtime/native_tu15_frame_component_island_scope.hpp"
#include "physics/runtime/native_tu15_frame_safe_divide_scope.hpp"
#include "physics/runtime/native_tu15_frame_vehicle_max_speed_scope.hpp"
#include "physics/runtime/native_tu15_frame_cluster_recent_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_seated_check_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_weapon_slot_scope.hpp"
#include "physics/runtime/native_tu15_frame_pack_unit_vector_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_garbage_state_scope.hpp"
#include "physics/runtime/native_tu15_frame_return_eight_scope.hpp"
#include "physics/runtime/native_tu15_frame_noop_ret4_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_has_parent_node_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_attachment_root_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_flagged_weapon_slot_scope.hpp"
#include "physics/runtime/native_tu15_frame_indexed_datum_gate_scope.hpp"
#include "physics/runtime/native_tu15_frame_bsp_point_leaf_scope.hpp"
#include "physics/runtime/native_tu15_frame_point_location_scope.hpp"
#include "physics/runtime/native_tu15_frame_normalize_vector2_scope.hpp"
#include "physics/runtime/native_tu15_frame_noop_ret0_scope.hpp"
#include "physics/runtime/native_tu15_frame_dirty_islands_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_memory_pressure_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_weapon_ready_scope.hpp"
#include "physics/runtime/native_tu15_frame_player_is_active_alive_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_function_value_scope.hpp"
#include "physics/runtime/native_tu15_frame_camera_command_validate_scope.hpp"
#include "physics/runtime/native_tu15_frame_rotate_inverse_vector_scope.hpp"
#include "physics/runtime/native_tu15_frame_return_twenty_scope.hpp"
#include "physics/runtime/native_tu15_frame_lens_resource_scope.hpp"
#include "physics/runtime/native_tu15_frame_page_stride_scope.hpp"
#include "physics/runtime/native_tu15_frame_vector3_length_scope.hpp"
#include "physics/runtime/native_tu15_frame_relative_transform_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_action_bitmask_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_seat_aim_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_action_timer_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_ik_chain_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_phantom_force_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_contact_point_store_scope.hpp"
#include "physics/runtime/native_tu15_frame_receiver_request_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_weapon_action_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_vehicle_ground_effect_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_phantom_overlap_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_broadphase_update_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_simplex_face_refine_scope.hpp"
#include "physics/runtime/native_tu15_frame_cache_bitmap_view_scope.hpp"
#include "physics/runtime/native_tu15_frame_model_light_cache_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_effect_color_blend_scope.hpp"
#include "physics/runtime/native_tu15_frame_effect_system_update_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_effect_event_parts_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_mp_player_flags_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_anim_channel_update_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_mopp_aabb_traversal_scope.hpp"
#include "physics/runtime/native_tu15_frame_u16_ne_ret8_scope.hpp"
#include "physics/runtime/native_tu15_frame_box_support_scope.hpp"
#include "physics/runtime/native_tu15_frame_box_aabb_scope.hpp"
#include "physics/runtime/native_tu15_frame_collector_flush_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_polygon_support_scope.hpp"
#include "physics/runtime/native_tu15_frame_simplex_initialize_scope.hpp"
#include "physics/runtime/native_tu15_frame_effect_event_timers_scope.hpp"
#include "physics/runtime/native_tu15_frame_effect_event_start_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_mp_gametype_slot_scope.hpp"
#include "physics/runtime/native_tu15_frame_weapon_firing_check_scope.hpp"
#include "physics/runtime/native_tu15_frame_havok_collector_init_scope.hpp"
#include "physics/runtime/native_tu15_frame_inverse_transform_point_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_orientation_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_mp_round_timer_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_team_hostility_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_anim_graph_search_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_world_matrix_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_activation_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_quaternion_transform_scope.hpp"
#include "physics/runtime/native_tu15_frame_anim_graph_lookup_scope.hpp"
#include "physics/runtime/native_tu15_frame_mp_team_enabled_scope.hpp"
#include "physics/runtime/native_tu15_frame_datum_iterator_next_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_sync_flag_scope.hpp"
#include "physics/runtime/native_tu15_frame_anim_state_valid_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_try_get_typed_scope.hpp"
#include "physics/runtime/native_tu15_frame_weapon_damage_source_scope.hpp"
#include "physics/runtime/native_tu15_frame_anim_channel_flags_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_phantom_tick_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_scratch_allocator_reset_scope.hpp"
#include "physics/runtime/native_tu15_frame_convex_translate_support_scope.hpp"
#include "physics/runtime/native_tu15_frame_body_constraint_find_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_havok_static_addr_check_scope.hpp"
#include "physics/runtime/native_tu15_frame_mp_variant_property_scope.hpp"
#include "physics/runtime/native_tu15_frame_wcsncmp_crt_scope.hpp"
#include "physics/runtime/native_tu15_frame_mp_engine_data_scope.hpp"
#include "physics/runtime/native_tu15_frame_mp_object_sync_scope.hpp"
#include "physics/runtime/native_tu15_frame_game_stat_add_scope.hpp"
#include "physics/runtime/native_tu15_frame_tls_havok_slot_scope.hpp"
#include "physics/runtime/native_tu15_frame_player_iterator_next_scope.hpp"
#include "physics/runtime/native_tu15_frame_lcg_random_unit_scope.hpp"
#include "physics/runtime/native_tu15_frame_lcg_random_range_scope.hpp"
#include "physics/runtime/native_tu15_frame_unpack_rgb888_scope.hpp"
#include "physics/runtime/native_tu15_frame_pack_rgb888_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_scan_next_scope.hpp"
#include "physics/runtime/native_tu15_frame_havok_body_wake_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_network_event_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_crc32_update_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_game_stat_dual_add_scope.hpp"
#include "physics/runtime/native_tu15_frame_body_transform_copy_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_wcsncpy_crt_scope.hpp"
#include "physics/runtime/native_tu15_frame_wcsncpy_terminate_scope.hpp"
#include "physics/runtime/native_tu15_frame_matrix3x3_to_quaternion_scope.hpp"
#include "physics/runtime/native_tu15_frame_scenario_color_lookup_scope.hpp"
#include "physics/runtime/native_tu15_frame_bsp_cluster_portal_test_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_seat_bytes_valid_scope.hpp"
#include "physics/runtime/native_tu15_frame_game_globals_flag_byte_scope.hpp"
#include "physics/runtime/native_tu15_frame_player_team_store_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_action_clear_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_scenario_team_color_lookup_scope.hpp"
#include "physics/runtime/native_tu15_frame_game_mode_is_client_scope.hpp"
#include "physics/runtime/native_tu15_frame_player_datum_lookup_scope.hpp"
#include "physics/runtime/native_tu15_frame_anim_channel_init_scope.hpp"
#include "physics/runtime/native_tu15_frame_vector3_dominant_axis_scope.hpp"
#include "physics/runtime/native_tu15_frame_sound_class_definition_scope.hpp"
#include "physics/runtime/native_tu15_frame_havok_body_property_pair_scope.hpp"
#include "physics/runtime/native_tu15_frame_game_stat_dual_set_scope.hpp"
#include "physics/runtime/native_tu15_frame_mp_team_index_by_flag_scope.hpp"
#include "physics/runtime/native_tu15_frame_camera_sample_push_scope.hpp"
#include "physics/runtime/native_tu15_frame_havok_inv_transform_vec_scope.hpp"
#include "physics/runtime/native_tu15_frame_wcslen_crt_scope.hpp"
#include "physics/runtime/native_tu15_frame_difficulty_parameter_scope.hpp"
#include "physics/runtime/native_tu15_frame_current_difficulty_parameter_scope.hpp"
#include "physics/runtime/native_tu15_frame_crt_clearfp_scope.hpp"
#include "physics/runtime/native_tu15_frame_crt_controlfp_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_damage_owner_lookup_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_controlling_player_lookup_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_velocity_set_scope.hpp"
#include "physics/runtime/native_tu15_frame_vehicle_effect_ratio_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_bounding_height_get_scope.hpp"
#include "physics/runtime/native_tu15_frame_damage_material_lookup_scope.hpp"
#include "physics/runtime/native_tu15_frame_havok_flag_byte_set_scope.hpp"
#include "physics/runtime/native_tu15_frame_sound_gain_to_db_scope.hpp"
#include "physics/runtime/native_tu15_frame_havok_transform_point_scope.hpp"
#include "physics/runtime/native_tu15_frame_havok_property_find_2001_scope.hpp"
#include "physics/runtime/native_tu15_frame_havok_world_island_iter_next_scope.hpp"
#include "physics/runtime/native_tu15_frame_havok_property_remove_scope.hpp"
#include "physics/runtime/native_tu15_frame_player_slot_mask_next_scope.hpp"
#include "physics/runtime/native_tu15_frame_session_peer_id_find_scope.hpp"
#include "physics/runtime/native_tu15_frame_anim_state_reset_scope.hpp"
#include "physics/runtime/native_tu15_frame_bsp_render_entry_lookup_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_seat_weapon_ready_scope.hpp"
#include "physics/runtime/native_tu15_frame_crt_ftol2_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_placement_data_init_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_sync_flag_by_handle_scope.hpp"
#include "physics/runtime/native_tu15_frame_vector3_normalize_with_fallback_scope.hpp"
#include "physics/runtime/native_tu15_frame_body_linear_velocity_get_scope.hpp"
#include "physics/runtime/native_tu15_frame_body_angular_velocity_get_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_ai_active_flag_get_scope.hpp"
#include "physics/runtime/native_tu15_frame_havok_property_find_2002_scope.hpp"
#include "physics/runtime/native_tu15_frame_strrchr_crt_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_is_vehicle_tag_scope.hpp"
#include "physics/runtime/native_tu15_frame_tls_havok_slot_set_scope.hpp"
#include "physics/runtime/native_tu15_frame_player_spawn_ready_check_scope.hpp"
#include "physics/runtime/native_tu15_frame_anim_slot_triple_reset_scope.hpp"
#include "physics/runtime/native_tu15_frame_anim_channel_has_valid_state_scope.hpp"
#include "rendering/effects/native_tu15_particle_curve_kernel.hpp"
#include "physics/runtime/native_tu15_frame_lift_kernel.hpp"
#include "physics/runtime/native_tu15_frame_gather_kernel.hpp"
#include "physics/runtime/native_tu15_frame_attachment_kernel.hpp"
#include "physics/runtime/native_tu15_light_reconnect_transfer_kernel.hpp"
#include "physics/runtime/native_tu15_node_rebuild_transfer_kernel.hpp"
#include "physics/runtime/native_tu15_first_person_transfer_kernel.hpp"
#include "physics/runtime/native_tu15_sphere_flood_transfer_kernel.hpp"
#include "physics/runtime/native_tu15_type_update.hpp"
#include "physics/runtime/native_tu15_frame_update_scope.hpp"
#include "physics/runtime/native_tu15_move_nodes_transfer_kernel.hpp"
#include "physics/runtime/native_tu15_motion_position_kernel.hpp"
#include "physics/runtime/native_tu15_body_island_transfer_kernel.hpp"
#include "physics/runtime/native_tu15_frame_body_snapshot_kernel.hpp"
#include "physics/runtime/native_tu15_frame_body_rotation_kernel.hpp"
#include "rendering/effects/native_tu15_frame_particle_direction_kernel.hpp"
#include "rendering/effects/native_tu15_frame_swarm_inputs_kernel.hpp"
#include "gameplay/animation/native_tu15_frame_channel_seek_kernel.hpp"
#include "physics/runtime/native_tu15_frame_fixed_queries_scope.hpp"
#include "physics/runtime/native_tu15_frame_contact_material_scope.hpp"
#include "physics/runtime/native_tu15_frame_integer_queries_scope.hpp"
#include "physics/runtime/native_tu15_frame_machine_property_kernel.hpp"
#include "physics/runtime/native_tu15_frame_instance_query_scope.hpp"
#ifdef HALO2_NATIVE_FRAME_EFFECT_DATUM
#include "physics/runtime/native_tu15_frame_effect_datum_scope.hpp"
#endif
#ifdef HALO2_NATIVE_FRAME_SCENE
#include "physics/runtime/native_tu15_frame_wake_scope.hpp"
#include "physics/runtime/native_tu15_frame_light_model_scope.hpp"
#include "physics/runtime/native_tu15_frame_item_detach_scope.hpp"
#ifdef HALO2_NATIVE_FRAME_MOTION_VECTOR
#include "physics/runtime/native_tu15_frame_motion_vector_scope.hpp"
#endif
#endif
#include "physics/runtime/native_tu15_frame_body_matrix_scope.hpp"
#include "physics/runtime/native_tu15_frame_cast_controls_scope.hpp"
#include "physics/runtime/native_tu15_frame_contact_key_scope.hpp"
#ifdef HALO2_NATIVE_PAIR_SIMPLEX
#include "physics/runtime/native_tu15_frame_moving_shape_types_scope.hpp"
#endif
#include "physics/runtime/native_tu15_frame_hud_reserve_scope.hpp"
#include "physics/runtime/native_tu15_frame_emitter_basis_scope.hpp"
#include "physics/runtime/native_tu15_frame_loop_root.hpp"
#include "physics/runtime/native_tu15_frame_query_ray_kernel.hpp"
#include "physics/runtime/native_tu15_frame_aim_targets_kernel.hpp"
#include "physics/runtime/native_tu15_frame_camera_inputs_kernel.hpp"
#include "physics/runtime/native_tu15_frame_attachment_inputs_kernel.hpp"
#include "physics/runtime/native_tu15_frame_curve_remainder_kernel.hpp"
#include "physics/runtime/native_tu15_frame_first_person_models_kernel.hpp"
#include "physics/runtime/native_tu15_player_relation_transfer_kernel.hpp"
#include "gameplay/objects/native_tu15_indexed_gate_transfer_kernel.hpp"
#include "gameplay/objects/native_tu15_object_scalar_transfer_kernel.hpp"
#include "audio/native_tu15_object_sound_transfer_kernel.hpp"
#include "audio/native_tu15_frame_audio_root_scope.hpp"
#include "rendering/shadows/native_tu15_light_scalar_transfer_kernel.hpp"
#include "physics/runtime/native_tu15_frame_node_chain_kernel.hpp"
#include "gameplay/objects/native_tu15_deferred_nodes.hpp"
#include "physics/runtime/native_tu15_frame_codec_kernel.hpp"
#include "physics/runtime/native_tu15_presented_transform_kernel.hpp"
#include "rendering/native_tu15_display_cache_kernel.hpp"
#include "gameplay/weapons/native_tu15_frame_effect_reset_kernel.hpp"
#include "gameplay/weapons/native_tu15_frame_interval_kernel.hpp"
#include "gameplay/weapons/native_tu15_frame_trigger_kernel.hpp"
#include "rendering/models/native_tu15_frame_bitmap_kernel.hpp"
#include "rendering/native_tu15_bitmap_stamp.hpp"
#endif
#include "physics/runtime/native_tu15_animation_channel.hpp"
#include "physics/runtime/native_tu15_animation_descriptor.hpp"
#include "physics/runtime/native_tu15_animation_vector_sample.hpp"
#include "physics/runtime/native_tu15_crt_signed_row_comparator.hpp"
#include "campaign/native_tu15_crt_qsort.hpp"
#include "campaign/native_tu15_dword_binary_search.hpp"
#include "campaign/native_tu15_level_handle_comparator.hpp"
#include "physics/runtime/native_tu15_effect_transform_copy_1eeaa0.hpp"
#include "physics/runtime/native_tu15_effect_transform_e7f30.hpp"
#include "physics/runtime/native_tu15_isotropic_motion_step.hpp"
#include "physics/runtime/native_tu15_presented_placement.hpp"
#include "physics/runtime/rendered_model_nodes_tu15.hpp"
#include "runtime/native_tu15_diagnostic_logger_owner.hpp"
#include "runtime/source_runtime_object_lookup.hpp"
#include "rendering/models/live_object_rows_tu15.hpp"
#include "halo2/native_weapon_effect_birth_color_observer.hpp"
#include "halo2/native_object_factory_core_tu15.hpp"
#include "halo2/native_object_factory_havok_tu15.hpp"
#include "halo2/native_object_factory_nodebuild_tu15.hpp"
#include "halo2/native_object_factory_attachments_tu15.hpp"
#include "halo2/native_object_factory_lights_tu15.hpp"
#include "halo2/native_object_factory_placement_tu15.hpp"
#include "halo2/native_object_factory_services_tu15.hpp"
#include "halo2/native_object_factory_weapon_tu15.hpp"
#include "halo2/native_tu15_object_activation_residuals.hpp"
#include "halo2/mcc_sound_duration_tu15.hpp"
#include "audio/native_campaign_audio_retirement_adapter.hpp"
#include "audio/native_tu15_sound_pcm_media_factory.hpp"
#include "audio/native_tu15_attached_speech_callback.hpp"
#include "audio/native_tu15_utterance.hpp"
#include "audio/native_tu15_object_utterance.hpp"
#include "campaign/ai/native_tu15_authored_utterance.hpp"
#include "halo2/mcc_sound_dat_resources_tu15.hpp"
#include "halo2/source_first_person_action_tu15.hpp"
#include "halo2/source_sound_timing_input_observation_tu15.hpp"
#include "halo2/physics_live_world_tu15.hpp"
#include "halo2/collision.hpp"
#include "halo2/forge_physics.hpp"
#include "halo2/native_tu15_constraint_effect_location.hpp"
#include "physics/runtime/forge_collision_binding.hpp"
#include "halo2/source_objective_waypoint_tu15.hpp"
#include "halo2/native_tu15_command_walk.hpp"
#include "halo2/native_tu15_data_array_delete.hpp"
#include "halo2/native_tu15_data_array_iteration.hpp"
#include "halo2/source_geometry_resource_request.hpp"
#include "halo2/native_tu15_render_lighting.hpp"
#include "halo2/native_tu15_draw_units.hpp"
#include "halo2/detail/native_tu15_model_unit_read.hpp"
#include "halo2/native_tu15_sphere_rectangle.hpp"
#include "halo2/native_tu15_light_parent_biped.hpp"
#include "halo2/native_tu15_light_receiver_flags.hpp"
#include "halo2/effect_light_receiver.hpp"
#include "rendering/native_tu15_receiver_transfers.hpp"
#include "rendering/native_tu15_model_unit_push.hpp"
#include "rendering/shadows/native_tu15_shadow_classify_direct.hpp"
#include "rendering/shadows/native_tu15_shadow_root_setup.hpp"
#include "rendering/models/native_tu15_live_prt.hpp"
#include "rendering/models/native_tu15_model_section_writes.hpp"
#include "rendering/models/native_tu15_model_slot_writes.hpp"
#include "rendering/models/model_page_reads.hpp"
#include "rendering/models/model_cache_link.hpp"
#include "rendering/world/native_tu15_empty_attachments.hpp"
#include "halo2/raw_datum_pool.hpp"
#include "halo2/native_campaign_ai_queries_tu15_binding.hpp"
#include "halo2/native_campaign_ai_save_safety_tu15.hpp"
#include "halo2/native_campaign_bsp_activation_tu15.hpp"
#include "campaign/native_campaign_bsp_object_membership_tu15.hpp"
#include "campaign/native_campaign_bsp_object_retirement_tu15.hpp"
#include "campaign/native_campaign_bsp_object_state_tu15.hpp"
#include "campaign/native_campaign_bsp_pre_switch_object_queries_tu15.hpp"
#include "campaign/native_campaign_bsp_pre_switch_objects_tu15.hpp"
#include "campaign/native_campaign_bsp_trigger_named_point_tu15.hpp"
#include "campaign/native_campaign_bsp_trigger_point_tu15.hpp"
#include "halo2/native_campaign_checkpoint_allocate_tu15.hpp"
#include "halo2/native_campaign_checkpoint_copy_tu15.hpp"
#include "halo2/native_campaign_checkpoint_file_publish_tu15.hpp"
#include "halo2/native_campaign_checkpoint_locations_tu15.hpp"
#include "halo2/native_campaign_checkpoint_prepare_physics_tu15.hpp"
#include "halo2/native_campaign_cinematic_clone_active_cluster_tu15.hpp"
#include "halo2/native_campaign_cinematic_clone_bind_tu15.hpp"
#include "halo2/native_campaign_cinematic_clone_interpolation_tu15.hpp"
#include "halo2/native_campaign_cinematic_clone_marker_tu15.hpp"
#include "halo2/native_campaign_cinematic_clone_physics_tu15.hpp"
#include "halo2/native_campaign_checkpoint_prepare_profiles_tu15.hpp"
#include "halo2/native_campaign_checkpoint_resource_pump_tu15.hpp"
#include "halo2/native_campaign_checkpoint_staging_release_tu15.hpp"
#include "halo2/native_campaign_checkpoint_staging_sweep_tu15.hpp"
#include "halo2/native_campaign_checkpoint_writer_tu15.hpp"
#include "halo2/native_campaign_hs_boolean_publish_tu15.hpp"
#include "halo2/native_campaign_hs_save_evaluator_tu15.hpp"
#include "halo2/native_campaign_hs_save_control_tu15.hpp"
#include "halo2/native_campaign_save_controller_tu15.hpp"
#include "halo2/native_campaign_save_notice_locale_tu15.hpp"
#include "halo2/native_campaign_save_pending_tu15.hpp"
#include "halo2/native_campaign_save_player_heal_tu15.hpp"
#include "halo2/native_campaign_save_request_tu15.hpp"
#include "halo2/native_campaign_save_timer_lifecycle_tu15.hpp"
#include "campaign/native_campaign_map_participants_tu15.hpp"
#include "campaign/native_campaign_map_local_control_tu15.hpp"
#include "campaign/native_campaign_map_player_cold_roster_tu15.hpp"
#include "campaign/native_campaign_scenario_placement_tu15.hpp"
#include "halo2/native_campaign_ai_behavior_reset_tu15_binding.hpp"
#include "halo2/native_campaign_ai_area_tu15_binding.hpp"
#include "halo2/native_campaign_ai_clump_retirement_tu15_binding.hpp"
#include "halo2/native_campaign_ai_combat_reset_tu15_binding.hpp"
#include "halo2/native_campaign_ai_orders_tu15.hpp"
#include "halo2/native_campaign_ai_group_orders_tu15.hpp"
#include "campaign/ai/native_campaign_ai_actor_order_reset_abi_tu15.hpp"
#include "campaign/ai/native_campaign_ai_actor_tracking_cleanup_abi_tu15.hpp"
#include "campaign/ai/native_campaign_ai_group_orders_abi_tu15.hpp"
#include "campaign/ai/native_campaign_ai_query_cancel_abi_tu15.hpp"
#include "campaign/ai/native_campaign_ai_squad_order_abi_tu15.hpp"
#include "campaign/ai/native_campaign_ai_seated_animation_abi_tu15.hpp"
#include "halo2/native_campaign_ai_orders_camouflage_tu15.hpp"
#include "halo2/native_campaign_unit_action_support_tu15_binding.hpp"
#include "halo2/native_campaign_unit_animation_reset_tu15_binding.hpp"
#include "halo2/native_campaign_screen_lifecycle_tu15.hpp"
#include "halo2/native_campaign_screen_lifecycle_tu15_binding.hpp"
#include "halo2/native_campaign_screen_timed_tu15_binding.hpp"
#include "halo2/native_campaign_camera_commands_tu15_binding.hpp"
#include "halo2/native_campaign_camera_startup_tu15_binding.hpp"
#include "halo2/native_campaign_camera_control_tu15_binding.hpp"
#include "halo2/native_campaign_camera_reset_tu15_binding.hpp"
#include "halo2/native_tu15_render_camera_packet_binding.hpp"
#include "halo2/native_campaign_screen_flash_sample_tu15_binding.hpp"
#include "halo2/native_player_effect_tick_tu15.hpp"
#include "halo2/player_screen_flash.hpp"
#include "halo2/native_campaign_model_pose_tu15_binding.hpp"
#include "halo2/native_tu15_camera_bsp_selection_binding.hpp"
#include "halo2/native_campaign_view_rectangle_tu15_binding.hpp"
#include "halo2/native_tu15_camera_view_layout_binding.hpp"
#include "halo2/native_tu15_camera_projection_binding.hpp"
#include "halo2/native_tu15_camera_frame_policy_binding.hpp"
#include "halo2/native_tu15_render_camera_default_binding.hpp"
#include "halo2/native_tu15_render_object_ownership_binding.hpp"
#include "halo2/native_tu15_render_object_ownership.hpp"
#include "halo2/native_tu15_light_up_vector.hpp"
#include "halo2/native_tu15_normalize_vector.hpp"
#include "halo2/native_campaign_ai_awareness_tu15_binding.hpp"
#include "halo2/native_tu15_shadow_inverse_binding.hpp"
#include "halo2/native_tu15_camera_frame_policy_root.hpp"
#include "halo2/native_campaign_level_transition_tu15.hpp"
#include "halo2/native_campaign_session_timers_tu15_binding.hpp"
#include "halo2/native_campaign_ai_area_count_tu15.hpp"
#include "halo2/native_campaign_ai_behavior_score_21_tu15.hpp"
#include "halo2/native_campaign_ai_behavior_score_43_tu15.hpp"
#include "halo2/native_campaign_ai_behavior_score_80_tu15.hpp"
#include "halo2/native_campaign_ai_behavior_score_92_tu15.hpp"
#include "halo2/native_campaign_ai_behavior_score_17_tu15.hpp"
#include "halo2/native_campaign_ai_behavior_start_42_tu15.hpp"
#include "halo2/native_campaign_ai_behavior_45_tu15.hpp"
#include "halo2/native_campaign_ai_damage_stun_tu15.hpp"
#include "halo2/native_campaign_ai_behavior_score_50_tu15.hpp"
#include "halo2/native_campaign_animation_distance_tu15.hpp"
#include "halo2/native_campaign_ai_area_choice_tu15_binding.hpp"
#include "halo2/native_campaign_ai_area_perform_tu15_binding.hpp"
#include "halo2/native_campaign_ai_biped_refresh_tu15.hpp"
#include "halo2/native_campaign_ai_command_lifecycle_tu15.hpp"
#include "halo2/native_campaign_ai_command_movement_tu15.hpp"
#include "halo2/native_campaign_ai_publication_tu15.hpp"
#include "halo2/native_campaign_ai_resource_retirement_tu15.hpp"
#include "halo2/native_campaign_hs_command_builtins_tu15.hpp"
#include "halo2/native_campaign_ai_command_facing_tu15.hpp"
#include "halo2/native_campaign_ai_route_special_link_tu15.hpp"
#include "halo2/native_campaign_ai_movement_link_transition_tu15.hpp"
#include "halo2/native_campaign_ai_vehicle_movement_tu15.hpp"
#include "halo2/native_campaign_ai_vehicle_movement_scale_tu15.hpp"
#include "halo2/native_campaign_ai_actor_path_query_tu15.hpp"
#include "campaign/ai/native_campaign_ai_vehicle_final_waypoint_tu15.hpp"
#include "halo2/native_campaign_ai_target_merge_tu15.hpp"
#include "halo2/native_campaign_ai_behavior_129_tu15.hpp"
#include "halo2/native_campaign_ai_behavior_129_perform_tu15.hpp"
#include "campaign/ai/native_campaign_ai_behavior_129_active_direction.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include "physics/runtime/native_tu15_object_disconnect.hpp"
#include "physics/runtime/native_tu15_object_queries_frame.hpp"
#include "physics/runtime/native_tu15_liquid_widget.hpp"
#include "campaign/ai/native_campaign_ai_workspace_clear.hpp"
#include "campaign/ai/native_campaign_ai_path_edge_ring.hpp"
#include "halo2/native_campaign_ai_goal_scoring_tu15.hpp"
#include "halo2/native_campaign_ai_character_property_tu15.hpp"
#include "halo2/native_campaign_ai_path_distance_tu15_binding.hpp"
#include "halo2/native_campaign_scenario_lookup_tu15.hpp"
#include "halo2/native_tu15_physics_frame_residuals.hpp"
#include "halo2/native_tu15_look_controller_input_observer.hpp"
#include "halo2/native_tu15_look_reorientation_input_observer.hpp"
#include "halo2/native_tu15_look_reorientation_binding.hpp"
#include "halo2/native_tu15_look_initialization_binding.hpp"
#include "halo2/native_tu15_bsp_object_association_binding.hpp"
#include "halo2/native_tu15_look_pipeline_binding.hpp"
#include "halo2/native_tu15_object_velocity_handoff.hpp"
#include "halo2/native_tu15_contact_features_handoff.hpp"
#include "halo2/native_tu15_simplex_helpers_handoff.hpp"
#include "halo2/native_tu15_overlap_query_handoff.hpp"
#include "halo2/native_tu15_support_carrier_handoff.hpp"
#include "halo2/native_tu15_unit_vitality_input.hpp"
#include "halo2/native_custom_mechanics_frame_tu15.hpp"
#include "halo2/native_tu15_vehicle_flip_binding.hpp"
#include "halo2/native_tu15_vehicle_flip_handoff.hpp"
#include "halo2/native_tu15_object_velocity_transport.hpp"
#include "halo2/native_tu15_breakable_contact_damage.hpp"
#include "halo2/source_damage_model_children_tu15.hpp"
#include "halo2/source_runtime_mcc_preparation.hpp"
#include "halo2/source_effect_world_locations.hpp"
#include "halo2/source_receiver_request_tu15.hpp"
#include "halo2/source_vehicle_compiled_symbols_tu15.hpp"
#include "halo2/source_vehicle_bv_agent_tu15.hpp"
#include "halo2/mcc_cpu_bitmap_projection.hpp"
#include "halo2/native_d5610_bitmap_row_tu15.hpp"
#include "halo2/native_tu15_object_recovery.hpp"
#include "rendering/models/source_model_inline_cpu_bitmap_tu15.hpp"
#include "rendering/mcc_cpu_bitmap_owner.hpp"
#include "rendering/source_texture_cache_io_tu15.hpp"
#include "halo2/source_ratio_threshold_crt_tu15.hpp"
#include "halo2/source_environment_crt_pair_tu15.hpp"
#include "audio/mcc_sound_variation_provider_internal.hpp"
#include "campaign/scripting/mcc_script_sound_world_access_internal.hpp"
#include "halo2/source_campaign_lens_restore_tu15.hpp"
#include "halo2/source_campaign_environment_tu15.hpp"
#include "halo2/source_dialogue_admission_tu15.hpp"
#include "halo2/source_targeting_input_tu15.hpp"
#include "halo2/source_input_collection_tu15.hpp"
#include "halo2/source_profile_binding_tu15.hpp"
#include "halo2/source_input_startup_tu15.hpp"
#include "halo2/source_campaign_audio_tu15.hpp"
#include "halo2/source_sound_dsp_image_tu15.hpp"
#include "halo2/simulation.hpp"
#include "core/native_tu15_authored_control_point.hpp"
#include "halo2/physics_live_support_tu15.hpp"
#include "halo2/source_ctf_activation_tu15.hpp"
#include "halo2/source_ai_actor_contact_selector_tu15.hpp"
#include "halo2/source_ctf_configuration_tu15.hpp"
#include "halo2/source_ctf_player_iterator_tu15.hpp"
#include "halo2/source_ctf_activation_spawn_tu15.hpp"
#include "halo2/source_ctf_flag_position_tu15.hpp"
#include "halo2/source_multiplayer_engines_tu15.hpp"
#include "halo2/source_player_status_phase_tu15.hpp"
#include "halo2/source_gameplay_fade_phase_tu15.hpp"
#include "halo2/source_teleporter_tu15.hpp"
#include "halo2/source_unit_view_reset_tu15.hpp"
#include "halo2/source_unit_animation_cancel_tu15.hpp"
#include "halo2/source_vehicle_evasion_tu15.hpp"
#include "halo2/source_havok_static_lifetime_tu15.hpp"
#include "halo2/source_shadow_frame_tu15.hpp"
#include "halo2/source_shadow_array_swap_tu15.hpp"
#include "halo2/source_transparent_group_tu15.hpp"
#include "halo2/source_transparent_collection_tu15.hpp"
#include "halo2/source_cinematic_shadow_control_tu15.hpp"
#include "halo2/source_workshop_script_builtins_tu15.hpp"
#include "halo2/source_object_name_lookup_tu15.hpp"
#include "halo2/source_effect_light_view_tu15.hpp"
#include "halo2/source_first_person_light_pose_tu15.hpp"
#include "halo2/pstencil/native_light_update_tu15.hpp"
#include "halo2/pstencil/native_scenario_lights_tu15.hpp"
#include "halo2/pstencil/native_light_shape_tu15.hpp"
#include "halo2/pstencil/native_light_constants_tu15.hpp"
#include "halo2/pstencil/native_light_portal_tu15.hpp"
#include "halo2/source_renderer_request_tu15.hpp"
#include "halo2/source_renderer_tail_storage_tu15.hpp"
#include "halo2/source_object_velocity_read_only_tu15.hpp"
#include "halo2/source_object_sound_tu15.hpp"
#include "halo2/source_object_loop_audio_tu15.hpp"
#include "halo2/source_weapon_hud_tu15.hpp"
#include "halo2/source_crt_float_tu15.hpp"
#include "campaign/campaign_bsp_callbacks_tu15.hpp"
#include "halo2/native_campaign_bsp_player_reset_tu15.hpp"
#include "halo2/native_campaign_bsp_request_tu15.hpp"
#include "halo2/native_campaign_script_builtins_tu15.hpp"
#include "halo2/native_object_factory_deviceanim_tu15.hpp"
#include "halo2/source_physics_deactivation_tu15.hpp"
#include "halo2/source_vehicle_auxiliary_tu15.hpp"
#include "halo2/source_cloth_tu15.hpp"
#include "halo2/source_constraint_instance_tu15.hpp"
#include "halo2/source_body_impulse_tu15.hpp"
#include "halo2/source_collision_instance_storage_tu15.hpp"
#include "halo2/source_collision_query_tu15.hpp"
#include "halo2/source_damage_receiver_tu15.hpp"
#include "halo2/source_conveyor_tu15.hpp"
#include "halo2/source_physics_entry_observation.hpp"
#include "halo2/source_vehicle_occupancy_tu15.hpp"
#include "halo2/source_vehicle_look_tu15.hpp"
#include "halo2/source_vehicle_input_tu15.hpp"
#include "halo2/source_model_render_tu15.hpp"
#include "halo2/source_object_render_entry.hpp"
#include "halo2/source_object_admission_memory.hpp"
#include "halo2/source_model_build.hpp"
#include "halo2/source_native_store_oracle_tu15.hpp"
#include "halo2/native_tu15_object_lighting_3daf0.hpp"
#include "halo2/source_bsp_part_commands.hpp"
#include "halo2/source_render_cache.hpp"
#include "halo2/source_multiplayer_render_history_tu15.hpp"
#include "halo2/source_native_particle_history_tu15.hpp"
#include "halo2/source_presented_model_pose_tu15.hpp"
#include "halo2/source_geometry_lod.hpp"
#include "halo2/source_scene_device_constructor_tu15.hpp"
#include "halo2/source_map_world_support_tu15.hpp"
#include "halo2/source_ui_script_startup_tu15.hpp"
#include "halo2/physics_phantom_world_tu15.hpp"
#include "halo2/physics_game_arena_native.hpp"
#include "halo2/physics_early_initializer_runtime.hpp"
#include "halo2/physics_renderer_storage_runtime.hpp"
#include "halo2/physics_main_heap_runtime.hpp"
#include "halo2/physics_platform_locks.hpp"
#include "halo2/source_process_heap_platform.hpp"
#include "halo2/native_tu15_heap_data.hpp"
#include "halo2/native_tu15_world_memory.hpp"
#include "halo2/mcc_runtime_delivery.hpp"
#include "halo2/mcc_original_sound_runtime_delivery_tu15.hpp"
#include "halo2/mcc_script_layout.hpp"
#include "halo2/native_mcc_script_builtin.hpp"
#include "halo2/source_runtime_image.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "halo2/detail/source_runtime_word_watch.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#include "runtime/completed_body_pose_fields.hpp"
#include "halo2/source_view_projection.hpp"
#include "halo2/native_threads.hpp"
#include "halo2/cache.hpp"
#include "halo2/content.hpp"
#include "halo2/source_runtime_cache_tags.hpp"
#include "halo2/source_runtime_prepared_cache_tag_file.hpp"
#include "halo2/source_game_variant.hpp"
#include "halo2/source_player_departure_tu15.hpp"
#include "halo2/raw_datum_pool.hpp"
#include "halo2/player_command.hpp"
#include "halo2/source_damage_delivery_runtime.hpp"
#include "halo2/death_cycle_runtime_tu15.hpp"
#include "halo2/source_combat_action_tu15.hpp"
#include "halo2/source_effect_compiled_symbols_tu15.hpp"
#include "halo2/source_weapon_animation_query_symbols_tu15.hpp"
#include "halo2/source_unit_speech_channel_symbols_tu15.hpp"
#include "halo2/source_physics_store_observers_tu15.hpp"
#include "halo2/native_tu15_physics_frame_observation.hpp"
#include "halo2/native_lift_scalar_consumer_tu15.hpp"
#include "halo2/native_campaign_object_marker_request_tu15.hpp"
#include "halo2/native_vehicle_rate_consumer_tu15.hpp"
#include "halo2/native_constraint_schema_emitter_consumer_tu15.hpp"
#include "halo2/native_tu15_world_integration_residuals.hpp"
#include "halo2/native_tu15_object_contact_cleanup.hpp"
#include "halo2/native_tu15_small_contact_factory_handoff.hpp"
#include "halo2/native_tu15_sphere_cleanup_handoff.hpp"
#include "halo2/native_tu15_pool_array_services.hpp"
#include "halo2/source_contrail_geometry_tu15.hpp"
#include "halo2/source_effect_particle_frame_tu15.hpp"
#include "halo2/source_particle_swarm_tu15.hpp"
#include "halo2/source_lens_flare_tu15.hpp"
#include "halo2/source_script_effect_tu15.hpp"
#include "halo2/source_campaign_cinematic_tu15.hpp"
#include "halo2/source_campaign_completion_tu15.hpp"
#include "halo2/source_campaign_activation_tu15.hpp"
#include "halo2/native_campaign_map_recovery_tu15.hpp"
#include "halo2/native_campaign_prepared_cache_queue_tu15.hpp"
#include "campaign/native_campaign_cache_registry_lookup_tu15.hpp"
#include "halo2/prepared_cache_signing_data_tu15.hpp"
#include "platform/native_tu15_cache_header_clock.hpp"
#include "halo2/source_geometry_cache_frame_tu15.hpp"
#include "halo2/native_tu15_renderer_palette.hpp"
#include "halo2/source_campaign_camera_tu15.hpp"
#include "halo2/source_texture_camera_producer_tu15.hpp"
#include "halo2/source_texture_camera_frame_tu15.hpp"
#include "halo2/source_texture_camera_scene_prefix_tu15.hpp"
#include "halo2/source_campaign_screen_tu15.hpp"
#include "halo2/source_animation_composition_tu15.hpp"
#include "halo2/source_object_functions_tu15.hpp"
#include "halo2/source_unit_cinematic_tu15.hpp"
#include "halo2/source_unit_speech_tu15.hpp"
#include "halo2/source_resource_cache_pressure_tu15.hpp"
#include "halo2/source_lens_query_tu15.hpp"
#include "halo2/source_effect_particle_draw_tu15.hpp"
#include "halo2/source_ai_actor_tu15.hpp"
#include "halo2/source_ai_frame_tu15.hpp"
#include "halo2/source_campaign_ai_placement_settings_tu15.hpp"
#include "halo2/source_campaign_ai_conditions_tu15.hpp"
#include "halo2/source_campaign_ai_scalar_defaults_tu15.hpp"
#include "halo2/source_campaign_ai_object_decisions_tu15.hpp"
#include "halo2/native_campaign_ai_movement_resume_tu15.hpp"
#include "halo2/source_campaign_ai_object_callbacks_tu15.hpp"
#include "halo2/source_campaign_birth_query_variants_tu15.hpp"
#include "halo2/source_campaign_ai_actor_behavior_tu15.hpp"
#include "halo2/source_level_handles_startup_tu15.hpp"
#include "halo2/source_level_handles_new_map_tu15.hpp"
#include "halo2/source_render_object_startup_tu15.hpp"
#include "halo2/source_object_material_tu15.hpp"
#include "halo2/source_damage_feedback_tu15.hpp"
#include "halo2/source_recorded_animation_tu15.hpp"
#include "halo2/source_ai_placement.hpp"
#include "halo2/source_campaign_runtime_tu15.hpp"
#include "halo2/source_kill_volumes.hpp"
#include "halo2/source_state_context_startup_tu15.hpp"
#include "halo2/source_sandbox_special_tu15.hpp"
#include "halo2/source_sound_startup_tu15.hpp"
#include "halo2/source_static_registration_tu15.hpp"
#include "halo2/source_runtime_dsp_section.hpp"
#include "halo2/source_runtime_sound_sdk_resources.hpp"
#include "halo2/native_tu15_audio_preference.hpp"
#include "halo2/source_runtime_sound_dma_resources.hpp"
#include "halo2/source_runtime_sound_configuration.hpp"
#include "halo2/source_runtime_sound_reset_resources.hpp"
#include "halo2/source_sound_dma_storage_tu15.hpp"
#include "halo2/source_sound_hardware_storage_tu15.hpp"
#include "halo2/source_sound_cache_io_tu15.hpp"
#include "halo2/source_animation_cache_io_tu15.hpp"
#include "halo2/source_kernel_yield_tu15.hpp"
#include "halo2/source_sound_cache_query_tu15.hpp"
#include "halo2/source_sound_scalar_tu15.hpp"
#include "halo2/native_tu15_sound_manager.hpp"
#include "halo2/native_weapon_effect_dispatch_tu15.hpp"
#include "halo2/source_sound_listener_selection_tu15.hpp"
#include "halo2/source_weather.hpp"
#include "halo2/source_sound_gain_tu15.hpp"
#include "halo2/source_loop_combined_publication_tu15.hpp"
#include "halo2/source_loop_combined_routing_tu15.hpp"
#include "halo2/source_sound_random_scalar_tu15.hpp"
#include "halo2/source_sound_properties_tu15.hpp"
#include "halo2/source_sound_random_short_tu15.hpp"
#include "halo2/source_sound_range_selection_tu15.hpp"
#include "halo2/source_sound_permutation_tu15.hpp"
#include "halo2/source_sound_binding_tu15.hpp"
#include "halo2/source_sound_chunk_readiness_tu15.hpp"
#include "halo2/source_boot_smc_video_mode_input.hpp"
#include "halo2/source_network_session_startup_tu15.hpp"
#include "halo2/source_result_recording_support_tu15.hpp"
#include "halo2/source_sound_sdk_tu15.hpp"
#include "halo2/weapon_effect.hpp"
#include "halo2/fp_registration.hpp"
#include "halo2/math.hpp"
#include "physics/physics_live_entries_tu15.hpp"
#include "platform/native_startup_memory_hints.hpp"
#include <algorithm>
#include <optional>
#include <bit>
#include <chrono>
#include <iostream>
#include <set>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <fstream>
#include <cerrno>
#if defined(__GLIBC__)
#include <malloc.h>
#endif
#include <mutex>
#include <sstream>
#include <thread>
#include <exception>
#include <atomic>
#include "halo2/source_execution_inputs.hpp"
#include "halo2/source_texture_schedule_tu15.hpp"
#include "halo2/source_execution_calls.hpp"
#if defined(__i386__) || defined(__x86_64__)
#include <immintrin.h>
#endif

namespace halo2 {
namespace {
// Image and DSP input buffers have released their allocations. Return only
// unused native heap pages before constructing the original source arenas.
void release_unused_loader_memory() noexcept {
#if defined(__GLIBC__)
    const auto saved_errno=errno;
    (void)::malloc_trim(0);
    errno=saved_errno;
#endif
}
constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;
constexpr bool owns_d3950_node_progress_call(SourcePhysicsContactImage selected_image,
                                               const SourcePhysicsContactRuntimeCall &call) noexcept {
    return selected_image==SourcePhysicsContactImage::TitleUpdate15 && !call.tail &&
        call.target==0x1cf0e0u && (call.instruction==0xd3998u || call.instruction==0xd39b3u);
}
constexpr SourcePhysicsFactoryFloatingPoint fp{0x27f,0x1f80};
constexpr std::uint32_t stack=0x600f0000u,tls=0x60200000u,
    parameters=0x60201000u,process_context=0x60210000u,
    notifications=0x60211000u,allocation_callback=0xf7000001u,
    native_tick_count=0x60212000u,native_thread_context=0x60213000u;
constexpr std::uint32_t replication_tls_table=tls+0x600u,replication_tls_data=tls+0x700u;
struct ReplicationSemaphoreSeed {
    std::uint32_t address,value;
    SourceRuntimeMemory::Access access;
    bool previously_retained=true;
};
constexpr auto replication_semaphore_seed=std::to_array<ReplicationSemaphoreSeed>({
    {0x41b624u,0x800000bbu,SourceRuntimeMemory::Access::ReadOnly},
    {0x41b728u,0x800000c1u,SourceRuntimeMemory::Access::ReadOnly},
    {0x41b72cu,0x800000deu,SourceRuntimeMemory::Access::ReadOnly},
    {0x41b738u,0x800000eau,SourceRuntimeMemory::Access::ReadOnly},
    {0x41b740u,0x80000063u,SourceRuntimeMemory::Access::ReadOnly},
    {0x48c920u,0,SourceRuntimeMemory::Access::ReadWrite},
    {0x48d7d8u,0,SourceRuntimeMemory::Access::ReadWrite},
    {0x48d7dcu,0,SourceRuntimeMemory::Access::ReadWrite},
    // 338F00 publishes these settings only when registering the first lock.
    {0x48d7e0u,0,SourceRuntimeMemory::Access::ReadWrite,false},
    {0x48d7e4u,0,SourceRuntimeMemory::Access::ReadWrite,false},
    {0x48d7e8u,0,SourceRuntimeMemory::Access::ReadWrite,false},
    {0x48d7ecu,0,SourceRuntimeMemory::Access::ReadWrite,false},
    {0x48d7f0u,0,SourceRuntimeMemory::Access::ReadWrite},
});
class NativeWorldClock final:public PhysicsLiveClockSource {
public:
    std::uint32_t milliseconds() const noexcept override {
        return std::uint32_t(std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
    }
    std::uint64_t cycles() const noexcept override {
#if defined(__i386__) || defined(__x86_64__)
        return __rdtsc();
#else
        return std::uint64_t(std::chrono::steady_clock::now().time_since_epoch().count());
#endif
    }
    std::uint64_t utc_filetime() const noexcept override {
        return std::uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count()/100)+116444736000000000ull;
    }
};
struct WorldMutationObserver {
    // Counts every observed source write, as its per-store observer did.
    SourceRuntimeWriteSerial serial;
    explicit WorldMutationObserver(SourceRuntimeMemory &bank):
        serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary) {}
};
std::uint32_t word(const SourcePhysicsContactMemory&m,std::uint32_t p,unsigned bytes=4) {
    if(!bytes || bytes>4)throw FormatError("Invalid native source scalar read size");
    std::array<std::byte,4>b{};m.read(p,std::span(b).first(bytes));std::uint32_t v=0;
    for(unsigned i=0;i<bytes;++i)v|=std::to_integer<std::uint32_t>(b[i])<<(8*i);
    return v;
}
void put(SourcePhysicsContactMemory&m,std::uint32_t p,std::uint32_t v) {
    std::array<std::byte,4>b;
    for(unsigned i=0;i<4;++i)b[i]=std::byte(v>>(8*i));m.write(p,b);
}
constexpr char replication_semaphore_source_owner[]="TU1.5 replication semaphore import or loader counter";

std::array<std::byte,4> replication_semaphore_seed_bytes(std::uint32_t value) {
    return {std::byte(value),std::byte(value>>8u),std::byte(value>>16u),std::byte(value>>24u)};
}

void bind_replication_semaphore_seed(SourceRuntimeMemory &memory) {
    for(const auto &seed:replication_semaphore_seed) {
        bool present=false;
        memory.visit_committed([&](auto address,auto bytes){
            if(seed.address>=address && std::uint64_t(seed.address)+4u<=std::uint64_t(address)+bytes.size())present=true;
        });
        if(!present) {
            const auto bytes=replication_semaphore_seed_bytes(seed.value);
            memory.mount(seed.address,bytes,seed.access,replication_semaphore_source_owner);
        }else if(seed.access==SourceRuntimeMemory::Access::ReadOnly && word(memory,seed.address)!=seed.value) {
            throw FormatError("TU1.5 replication semaphore import identity differs");
        }
    }
}

void bind_replication_semaphore_tls(SourceRuntimeMemory &memory) {
    if(word(memory,tls+4u))return;
    // The authenticated 41BB10 TLS descriptor has a zero template, a
    // 0x90-byte zero fill and index cell 48C920. This retained host
    // executor's one-slot table lives inside its existing TLS reservation.
    if(word(memory,0x48c920u))throw FormatError("Native replication semaphore TLS index differs");
    put(memory,replication_tls_table,replication_tls_data);
    put(memory,tls+4u,replication_tls_table);
}

SourceRuntimeMemory::Checkpoint admit_replication_semaphore_source(
        const SourceRuntimeMemory::Checkpoint &saved,bool has_semaphore_state) {
    auto normalized=saved;
    std::size_t missing_registration_settings=0;
    for(const auto &seed:replication_semaphore_seed) {
        const bool present=std::ranges::any_of(saved.regions,[&](const auto &region) {
            return seed.address>=region.address &&
                std::uint64_t(seed.address)+4u<=std::uint64_t(region.address)+region.bytes.size();
        });
        if(present)continue;
        if(has_semaphore_state && seed.previously_retained)
            throw FormatError("TU1.5 authority lost its replication semaphore import or counter");
        if(!seed.previously_retained)++missing_registration_settings;
        const auto bytes=replication_semaphore_seed_bytes(seed.value);
        normalized.regions.push_back({seed.address,seed.access,replication_semaphore_source_owner,0,
                                      SourceRuntimeSnapshotBytes(bytes),{}});
    }
    if(missing_registration_settings && missing_registration_settings!=4u)
        throw FormatError("TU1.5 authority has incomplete lock registration settings");
    std::ranges::sort(normalized.regions,{},&SourceRuntimeMemory::CheckpointRegion::address);
    return normalized;
}
void intersect_campaign_ai_working_mask(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, const SourcePhysicsContactRecordObserver &observe,
    const std::function<void(std::uint32_t)> &instruction) {
    auto &eax=abi.gp[0], &ecx=abi.gp[1], &edx=abi.gp[2], &esp=abi.gp[4];
    auto &esi=abi.gp[6], &edi=abi.gp[7];
    using physics_step_detail::r;
    using physics_step_detail::w;
    physics_contact_runtime_detail::Flags flags;
    flags.load(abi.eflags);
    const auto at=[&](std::uint32_t pc) {
        abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
        if(instruction)instruction(pc);
    };
    const auto push=[&](std::uint32_t pc,std::uint32_t value) {
        at(pc);
        const auto address=esp-4u;
        if(!observe) {
            w(memory,{},pc,address,4,value);
        } else {
            w(memory,[&](const auto &store) {
                esp=address;
                observe(store);
            },pc,address,4,value);
        }
        esp=address;
    };
    const auto pop=[&](std::uint32_t pc,std::uint32_t &value) {
        at(pc);
        value=r(memory,esp);
        esp+=4u;
    };

    at(0x1caee0u);ecx=flags.plus(ecx,31u,4);
    at(0x1caee3u);ecx=flags.right(ecx,5u,4,true);
    at(0x1caee6u);flags.logic(ecx,4);
    at(0x1caee8u);
    if(!flags.zf && flags.sf==flags.of) {
        push(0x1caeeau,esi);
        at(0x1caeebu);esi=r(memory,esp+8u);
        at(0x1caeefu);edx=flags.minus(edx,eax,4);
        push(0x1caef1u,edi);
        at(0x1caef2u);esi=flags.minus(esi,eax,4);
        do {
            at(0x1caef4u);edi=r(memory,edx+eax);
            at(0x1caef7u);edi=flags.logic(edi&r(memory,eax),4);
            at(0x1caef9u);w(memory,observe,0x1caef9u,esi+eax,4,edi);
            at(0x1caefcu);eax=flags.plus(eax,4u,4);
            at(0x1caeffu);ecx=flags.increment(ecx,4,true);
            at(0x1caf00u);
        } while(!flags.zf);
        pop(0x1caf02u,edi);
        pop(0x1caf03u,esi);
    }
    at(0x1caf04u);
    (void)r(memory,esp);
    esp+=8u;
}
}
namespace detail {
struct MainWorldLife {std::atomic<bool> active{true};};
struct MainReceiptFrame {
    std::weak_ptr<const MainWorldLife> life;const void*owner{};std::atomic<bool> active{true};
    std::uint32_t frame{},tick{},bsp{},clock{};
    MainReceiptFrame(std::weak_ptr<const MainWorldLife> l,const void*o,std::uint32_t f,std::uint32_t t,std::uint32_t b,std::uint32_t c)
        :life(std::move(l)),owner(o),frame(f),tick(t),bsp(b),clock(c){}
};
struct MainCameraObserverBinding {
    SourceCompletedMainCameraObserverTu15 observer;
    std::weak_ptr<MainReceiptFrame> frame;
    explicit MainCameraObserverBinding(SourceCompletedMainCameraObserverTu15 observer):observer(std::move(observer)){}
    ~MainCameraObserverBinding(){if(const auto current=frame.lock())current->active=false;}
};
struct MainReadBorrow {
    std::weak_ptr<const MainWorldLife> life;std::weak_ptr<const MainReceiptFrame> frame;
    const void*owner{};const SourceRuntimeMemory*memory{};const std::thread::id executor;std::atomic<bool> active{true};
    MainReadBorrow(std::weak_ptr<const MainWorldLife> l,std::weak_ptr<const MainReceiptFrame> f,
        const void*o,const SourceRuntimeMemory*m,std::thread::id e)
        :life(std::move(l)),frame(std::move(f)),owner(o),memory(m),executor(e){}
};
struct MainReceiptAuthority {
    SourceRuntimeMemory& bank;
    std::shared_ptr<MainWorldLife> life=std::make_shared<MainWorldLife>();
    std::shared_ptr<MainReceiptFrame> frame;
    const void*owner{};
    bool watching{};
    SourceRuntimeWordWatch writes{[this](auto p,auto n){if(anchors(p,n))retire();}};
    MainReceiptAuthority(SourceRuntimeMemory& memory,const void*owner):bank(memory),owner(owner) {
        static const bool eager_watch=[] {
            const auto *p=std::getenv("HALO2_REFERENCE_EAGER_MAIN_RECEIPT_WATCH");return p && *p;
        }();
        if(eager_watch)watch();
    }
    void watch() {
        // Only actual receipt observers can issue a frame. The ordinary
        // campaign has no receipt anchors to test on its simulation stores.
        if(watching)return;
        static const bool reference=[] {
            const auto *p=std::getenv("HALO2_REFERENCE_MAIN_RECEIPT_WRITES");return p && *p;
        }();
        if(reference)source_runtime_register_write_observer(bank,this,[this](auto p,auto n){writes(p,n);});
        else source_runtime_register_write_observer(bank,this,std::ref(writes));
        try{source_runtime_register_topology_observer(bank,this,[this](auto p,auto n) noexcept {if((!p&&!n) || anchors(p,n))retire();});}
        catch(...){source_runtime_unregister_write_observer(bank,this);throw;}
        watching=true;
    }
    ~MainReceiptAuthority(){
        close();
        if(watching) {
            source_runtime_unregister_topology_observer(bank,this);
            source_runtime_unregister_write_observer(bank,this);
        }
    }
    static auto anchor_words(std::uint32_t clock) noexcept {
        return std::array{0x4c6854u,0x51df54u,0x4ecc18u,clock+8u};
    }
    bool anchors(std::uint32_t p,std::size_t n)const noexcept {
        if(!frame)return false;
        const auto overlaps=[&](std::uint32_t q){return std::uint64_t(p)<std::uint64_t(q)+4 && std::uint64_t(q)<std::uint64_t(p)+n;};
        return std::ranges::any_of(anchor_words(frame->clock),overlaps);
    }
    void retire()noexcept{if(frame){frame->active=false;frame.reset();writes.reset();}}
    void close()noexcept{retire();if(life)life->active=false;life.reset();}
    void begin() {
        retire();const auto clock=word(bank,0x51df54u),bsp=word(bank,0x4ecc18u);
        if(!clock || !bsp)throw FormatError("Actual render frame lacks source clock/BSP ownership");
        (void)bank.native_address(clock,12);(void)bank.native_address(bsp,4);
        watch();
        frame=std::make_shared<MainReceiptFrame>(life,owner,word(bank,0x4c6854u),word(bank,clock+8u),bsp,clock);
        writes.reset(anchor_words(clock));
    }
};
} //detail
bool SourceMainCameraRasterReceiptTu15::expired()const noexcept {
    const auto frame=frame_.lock();if(!frame||!frame->active)return true;
    const auto life=frame->life.lock();return !life||!life->active;
}
namespace detail {
void validate_main_camera_use(const std::shared_ptr<const MainReceiptFrame>& frame,
    const std::shared_ptr<const MainReadBorrow>& scope,unsigned view,unsigned completed_view) {
    // Executor identity is immutable. Reject foreign-thread use before any
    // mutable lifetime state or source-bank access; expired() is separately
    // safe across actual retirement through atomic active flags.
    if(!scope || std::this_thread::get_id()!=scope->executor)
        throw FormatError("Completed main checked use requires its actual retained executor");
    if(!frame||!frame->active.load()||!scope->active.load()||frame->owner!=scope->owner ||
       frame->life.owner_before(scope->life)||scope->life.owner_before(frame->life)||scope->frame.lock()!=frame ||
       view!=completed_view)
        throw FormatError("Completed main receipt lost its actual World/frame/view borrow");
    const auto life=frame->life.lock();
    if(!life||!life->active||!scope->memory || word(*scope->memory,0x4c6854u)!=frame->frame ||
       word(*scope->memory,0x51df54u)!=frame->clock || word(*scope->memory,frame->clock+8u)!=frame->tick ||
       word(*scope->memory,0x4ecc18u)!=frame->bsp)
        throw FormatError("Completed main receipt actual frame/tick/BSP ownership changed");
}
}
const SourceMainCameraOperandsTu15& SourceMainCameraRasterReceiptTu15::operands(const SourceRenderMemoryBorrowTu15& token,unsigned view)const {
    detail::validate_main_camera_use(frame_.lock(),token.scope_.lock(),view,data_.view);
    return data_;
}
SourceMainCameraRasterUseTu15 SourceMainCameraRasterReceiptTu15::bind(const SourceRenderMemoryBorrowTu15& token,unsigned view)const {
    detail::validate_main_camera_use(frame_.lock(),token.scope_.lock(),view,data_.view);
    return SourceMainCameraRasterUseTu15(frame_,token.scope_,data_);
}
const SourceMainCameraOperandsTu15& SourceMainCameraRasterUseTu15::operands()const & {
    detail::validate_main_camera_use(frame_.lock(),scope_.lock(),data_.view,data_.view);
    return data_;
}

namespace {
// Live entry lookup: the generated table's keys are unique (checked at compile
// time), so a binary search over a sorted copy returns the linear scan's row.
// HALO2_REFERENCE_LIVE_ENTRY_SCAN=1 keeps the linear scan.
struct LiveEntryKey {std::uint32_t actual;std::uint16_t index;};
constexpr auto live_entry_index=[] {
    std::array<LiveEntryKey,physics_live_entries_tu15::entries.size()> out{};
    for(std::size_t i=0;i<out.size();++i)out[i]={physics_live_entries_tu15::entries[i].actual,std::uint16_t(i)};
    std::sort(out.begin(),out.end(),[](const LiveEntryKey &a,const LiveEntryKey &b){return a.actual<b.actual;});
    return out;
}();
static_assert(physics_live_entries_tu15::entries.size()<65536);
static_assert([] {
    for(std::size_t i=1;i<live_entry_index.size();++i)if(!(live_entry_index[i-1].actual<live_entry_index[i].actual))return false;
    return true;
}(),"live entry keys must be unique for the sorted lookup to equal the linear scan");
const physics_live_entries_tu15::Entry *live_entry(std::uint32_t target) {
    static const bool reference=[]{const auto *p=std::getenv("HALO2_REFERENCE_LIVE_ENTRY_SCAN");return p && *p;}();
    if(reference) {
        for(const auto &e:physics_live_entries_tu15::entries)if(target==e.actual)return &e;
        return nullptr;
    }
    const auto at=std::lower_bound(live_entry_index.begin(),live_entry_index.end(),target,
        [](const LiveEntryKey &key,std::uint32_t value){return key.actual<value;});
    return at!=live_entry_index.end() && at->actual==target?&physics_live_entries_tu15::entries[at->index]:nullptr;
}
}
struct PhysicsLiveWorldTu15::Impl {
    struct GeometryRequestStats {
        std::uint64_t calls{},acquire{},promote{},yield{},pump{},lighting{},lighting_reference{},bank_bsp{},bank_bsp_reference{};
        std::uint64_t bank_bsp_units{},bank_bsp_reference_units{};
        std::uint64_t bank_model{},bank_model_reference{},bank_model_units{},bank_model_reference_units{};
        std::uint64_t bank_model_early_refusals{},bank_model_geometry_refusals{},bank_model_sections{},bank_model_overrides{};
        std::uint64_t bank_model_rectangles{},bank_model_stack_records{},bank_model_requests{};
        std::uint64_t sphere_rectangles{},sphere_rectangle_roots{};
        std::uint64_t light_parent_tested{},light_parent_taken{},light_parent_none{},light_parent_steps{},light_parent_appended{},light_parent_refused{};
        std::uint64_t light_flags_native{},light_flags_reference{},light_flags_bsp_rows{},light_flags_object_rows{},light_flags_changed{},light_flags_f8{};
        ~GeometryRequestStats(){
            if(const auto* p=std::getenv("HALO2_NATIVE_GEOMETRY_RESOURCE_STATS");p&&*p)
                std::cerr<<"Native130980 stats: calls="<<calls<<" acquire="<<acquire<<" promote="<<promote<<
                    " yield="<<yield<<" pump="<<pump<<'\n';
            if(const auto* p=std::getenv("HALO2_NATIVE_RENDER_ADMISSION_STATS");p&&*p)
                std::cerr<<"Native2CFE0 stats: native="<<lighting<<" reference="<<lighting_reference<<'\n';
            if(const auto* p=std::getenv("HALO2_NATIVE_DRAW_UNIT_STATS");p&&*p)
                std::cerr<<"Native bank BSP stats: native="<<bank_bsp<<" reference="<<bank_bsp_reference<<
                    " native_units="<<bank_bsp_units<<" reference_units="<<bank_bsp_reference_units<<'\n';
            if(const auto* p=std::getenv("HALO2_NATIVE_DRAW_UNIT_STATS");p&&*p)
                std::cerr<<"Native bank model stats: native="<<bank_model<<" reference="<<bank_model_reference<<
                    " native_units="<<bank_model_units<<" reference_units="<<bank_model_reference_units<<
                    " early="<<bank_model_early_refusals<<" geometry="<<bank_model_geometry_refusals<<
                    " sections="<<bank_model_sections<<" overrides="<<bank_model_overrides<<
                    " rectangles="<<bank_model_rectangles<<" stack_records="<<bank_model_stack_records<<
                    " requests="<<bank_model_requests<<'\n';
            if(const auto* p=std::getenv("HALO2_NATIVE_SPHERE_RECTANGLE_STATS");p&&*p)
                std::cerr<<"Native30270 stats: calls="<<sphere_rectangles<<" x87_triples="<<sphere_rectangle_roots<<'\n';
            if(const auto* p=std::getenv("HALO2_NATIVE_LIGHT_PARENT_STATS");p&&*p)
                std::cerr<<"Native31C10 stats: tested="<<light_parent_tested<<" taken="<<light_parent_taken<<" none="<<light_parent_none<<
                    " walk="<<light_parent_steps<<" appended="<<light_parent_appended<<" refused="<<light_parent_refused<<'\n';
            if(const auto* p=std::getenv("HALO2_NATIVE_LIGHT_FLAGS_STATS");p&&*p)
                std::cerr<<"Native31650 stats: native="<<light_flags_native<<" reference="<<light_flags_reference<<
                    " bsp_rows="<<light_flags_bsp_rows<<" object_rows="<<light_flags_object_rows<<
                    " changed="<<light_flags_changed<<" f8="<<light_flags_f8<<'\n';
        }
    } geometry_request_stats;
    bool geometry_resource_request(std::uint32_t flags,std::uint32_t header,NativeTu15PhysicsFrameFp& arithmetic,
        const SourcePhysicsContactRecordObserver& composed_observer={}) {
        // A translated parent already owns its observer tee. Host callers
        // supply none and use the retained registered collector directly.
        const auto observed=composed_observer?composed_observer:physics_store_observer;
        const auto invoke=[&](auto entry,auto& abi) {
            abi.x87_status=arithmetic.status;
            abi.floating_point=SourcePhysicsFactoryFloatingPoint{arithmetic.control_word,arithmetic.mxcsr};
            try{run_actual(entry,abi,observed,true);}
            catch(...){arithmetic={abi.floating_point->x87_control_word,abi.x87_status,abi.floating_point->mxcsr};throw;}
            arithmetic={abi.floating_point->x87_control_word,abi.x87_status,abi.floating_point->mxcsr};
        };
        static const bool reference=[]{const auto* p=std::getenv("HALO2_REFERENCE_GEOMETRY_RESOURCE");return p&&*p;}();
        if(reference){auto abi=frame({});abi.gp[0]=flags;abi.gp[1]=header;invoke(0x130980u,abi);return (abi.gp[0]&255u)!=0;}
        SourceGeometryResourceMemory memory;
        memory.read=[&](auto at,auto size){return bank.view(at,size);};
        memory.write=[&](auto at,auto size){return bank.mutable_view(at,size);};
        memory.store_tu15=[&](auto pc,auto at,std::span<const std::byte> bytes) {
            last_instruction=pc;
            if(!observed){bank.write(at,bytes);return;}
            SourcePhysicsContactRecordStore event{pc,at,std::vector<std::byte>(bytes.size()),
                std::vector<std::byte>(bytes.begin(),bytes.end())};
            bank.read(at,event.before);bank.write(at,bytes);observed(event);
        };
        SourceGeometryResourceRequestServices requests;
        requests.acquire=[&](auto resource,bool blocking,bool selective,std::int32_t priority) {
            ++geometry_request_stats.acquire;
#ifdef HALO2_NATIVE_FRAME_TICK
            static const bool shadow=source_shadow_frame_tu15_owns_entry(0x130eb0u);
            if (shadow && !observed && !body_pose_publication_active && !execution_depth &&
                std::this_thread::get_id()==main_thread && !detail::reference_shadow_dispatch() &&
                unobserved_render_context(0)) {
                require_executor();
                auto direct=caller_abi();direct.gp[0]=std::uint32_t(blocking);
                native_frame_geometry::Root<Impl> call(*this,effect_frame_owner(),services(),direct,
                    {resource,std::uint32_t(selective),std::bit_cast<std::uint32_t>(priority)});
                if (call.publish()) { invoke(0x130eb0u,direct); return; }
            }
#endif
            auto abi=frame(std::array{resource,std::uint32_t(selective),std::bit_cast<std::uint32_t>(priority)});
            abi.gp[0]=std::uint32_t(blocking);invoke(0x130eb0u,abi);
        };
        requests.promote=[&](auto job,std::int32_t priority) {
            ++geometry_request_stats.promote;auto abi=frame(std::array{std::bit_cast<std::uint32_t>(priority)});
            abi.gp[6]=job;invoke(0x1236a0u,abi);
        };
        requests.yield=[&]{++geometry_request_stats.yield;auto abi=frame({});invoke(0x2dbf74u,abi);};
        requests.pump=[&]{++geometry_request_stats.pump;auto abi=frame({});invoke(0x128870u,abi);};
        ++geometry_request_stats.calls;
        return source_geometry_resource_request(header,flags,SourceGeometryResourceGlobals::title_update_1_5(),memory,requests);
    }
    bool geometry_resource_request(std::uint32_t flags,std::uint32_t header) {
        NativeTu15PhysicsFrameFp arithmetic{fp.x87_control_word,0,fp.mxcsr};
        return geometry_resource_request(flags,header,arithmetic);
    }
    // Diagnostics and the services table outlive teardown dispatch owners.
    NativeTu15NormalizeStats normalize_vector_stats;
    std::array<std::uint64_t,std::size_t(SourceRuntimeNativeWriteRefusal::Count)> normalize_policy_refusals{};
    std::array<std::uint64_t,native_tu15_normalize_renderer_sites.size()+1> normalize_required_sites{};
    std::uint64_t normalize_owner_refusals{};
    const bool normalize_vector_diagnostics=[]{
        const auto *p=std::getenv("HALO2_NATIVE_NORMALIZE_STATS");return p&&*p;}();
    // Declared before owners so the table outlives them: translated
    // teardown dispatched while later members are destroyed still reads it.
    // Every cross-unit dispatch passes the services table. Its callbacks
    // capture only this owner and the table copies nothing that changes
    // except the main-thread identity, so one built instance is reused and
    // rebuilt only when that identity differs. Readers take the published
    // pointer without locking; retired instances stay alive for them.
    struct BuiltServices {
        const std::thread::id main_thread;
        const SourcePhysicsWorldRuntimeServices services;
        BuiltServices(std::thread::id thread,SourcePhysicsWorldRuntimeServices draft,bool seal_cursor)
            :main_thread(thread),services(std::move(draft)) {
            if(seal_cursor && services.instruction_cursor.position && services.instruction_cursor.literal_service_sites)
                services.immutable_instruction_cursor.services_=&services;
        }
    };
    std::atomic<const BuiltServices*> built_services{nullptr};
    std::mutex built_services_mutex;std::vector<std::unique_ptr<const BuiltServices>> built_services_retained;
    // The lock services capture only this owner, so one instance serves every
    // call (consumers take const&). Declared here so it outlives the owners
    // whose translated teardown may still ask for it.
    std::once_flag lock_services_once;std::optional<PhysicsPlatformLockServices> lock_services_cached;
    const SourcePhysicsWorldRuntimeServices &services() {
        if(const auto *built=built_services.load(std::memory_order_acquire);built && built->main_thread==main_thread)
            return built->services;
        std::lock_guard guard(built_services_mutex);
        if(const auto *built=built_services.load(std::memory_order_acquire);built && built->main_thread==main_thread)
            return built->services;
        static const bool reference_cursor=[] {
            const auto *p=std::getenv("HALO2_REFERENCE_WORLD_INSTRUCTION_CURSOR");return p && *p;
        }();
        auto fresh=std::make_unique<const BuiltServices>(main_thread,build_services(),!reference_cursor);
        const auto *published=fresh.get();built_services_retained.push_back(std::move(fresh));
        built_services.store(published,std::memory_order_release);
        return published->services;
    }
    // Synchronous read-only observation of actual1A6C0B event payloads. No
    // event or source result is supplied; this borrow cannot survive a call.
    std::vector<std::array<std::byte,36>> *teleporter_event_capture{};
    std::vector<std::uint32_t> *teleporter_blocked_capture{};
    std::vector<SourceHudMessageEvent> *teleporter_notice_capture{};
    std::optional<std::uint32_t> teleporter_notice_recipient;
    std::function<void(const SourceTeleporterEventsTu15 &)> multiplayer_teleporter_observer;
    std::optional<std::pair<std::uint32_t,std::uint32_t>> nested_caller_frame;
    struct CallerFrame {
        Impl& owner;
        const decltype(nested_caller_frame) previous;
        CallerFrame(Impl& owner,std::uint32_t parent):owner(owner),previous(owner.nested_caller_frame) {
            if(!parent)return;
            // Helpers grow down from an independent caller frame. Their
            // argument area must stay below the still-active parent's ESP.
            if(parent<0x60000100u || parent>stack)
                throw FormatError("Nested native output caller escapes the original main stack");
            owner.nested_caller_frame=std::pair{(parent-0x100u)&~15u,parent};
        }
        ~CallerFrame(){owner.nested_caller_frame=previous;}
    };
    const Cache&cache_owner;
    const std::shared_ptr<PhysicsLiveClockSource> clocks;
    // Local original constructor output, deliberately absent from the raw
    // world/authority checkpoint and its prepared imported field bank.
    SourceOriginalCameraSeed original_camera_seed;
    std::optional<MccRuntimeCacheDelivery> canonical_cache;
    struct PreparedLocaleSection {
        std::uint32_t encoded_offset, transfer_bytes, handle;
    };
    struct PreparedLocaleRead {
        const PreparedLocaleSection &section;
        std::uint32_t destination;
    };
    std::optional<SourceRuntimePreparedCacheTagFile::Header> prepared_cache_header;
    std::span<const SourceRuntimePreparedCacheTagStream::Section> prepared_cache_reads;
    std::span<const PreparedLocaleSection> prepared_locale_sections;
    const PreparedLocaleRead *prepared_locale_read{};
    NativeCampaignPreparedCacheQueueTu15* prepared_cache_queue{};
    std::optional<NativeMccScriptBuiltinProfile> mcc_script_profile;
    SourceRuntimeResources resources;
    std::uint32_t tick_adjustment{};
    native_frame_cache_clock::Samples cache_samples;
    std::uint64_t cycle_adjustment{};
    std::uint64_t utc_adjustment{};
    mutable std::recursive_mutex call_gate;
    std::uint64_t authority_backing_revision{};
    const std::shared_ptr<const void> authority_backing_owner=std::make_shared<const unsigned char>(0);
    std::atomic<bool> publication_held{false};
    const void *publication_scope{};
    std::size_t public_calls{},execution_depth{};
    bool staging{},continuation_fault{};
    std::size_t render_read_borrows{};
    SourceCompletedMainCameraObserverTu15 main_camera_observer;
    std::weak_ptr<detail::MainCameraObserverBinding> scoped_main_camera_observer;
    struct PublicCall {
        Impl &owner;
        int exceptions=std::uncaught_exceptions();
        bool mutating;
        std::uint64_t writes{};
        explicit PublicCall(Impl &owner,bool mutating=true):owner(owner),mutating(mutating) {
            if(owner.publication_held.load(std::memory_order_acquire))
                throw FormatError("TU1.5 world call during native publication");
            std::lock_guard gate(owner.call_gate);
            if(owner.publication_held.load(std::memory_order_relaxed) || owner.staging ||
                (mutating && (owner.render_read_borrows || std::this_thread::get_id()!=owner.main_thread)))
                throw FormatError("TU1.5 world mutation requires its available retained executor");
            if(mutating)source_execution_untracked(owner.bank);
            writes=owner.mutations.serial.load();
            ++owner.public_calls;
        }
        ~PublicCall(){std::lock_guard gate(owner.call_gate);if(mutating && std::uncaught_exceptions()>exceptions &&
            owner.mutations.serial.load()!=writes)owner.continuation_fault=true;--owner.public_calls;}
    };
    void require_executor() const {
        if(std::this_thread::get_id()!=main_thread || publication_held.load(std::memory_order_acquire) || staging)
            throw FormatError("TU1.5 world requires its available retained executor");
    }
    struct Execution {
        Impl &owner;
        int exceptions=std::uncaught_exceptions();
        std::optional<SourceRuntimeDspSection::CallScope> dsp_scope;
        std::optional<SourceRuntimeSoundSdkResources::CallScope> sdk_scope;
        std::optional<SourceRuntimeSoundDmaResources::CallScope> sound_dma_scope;
        std::optional<SourceRuntimeSoundResetResources::CallScope> sound_reset_scope;
        std::optional<NativeMccScriptBuiltinBinding> script_scope;
        std::optional<ForgePhysics::Binding> placed_geometry;
        std::optional<ForgeCollisionBinding> forge_scope;
        explicit Execution(Impl &owner):owner(owner){
            owner.require_executor();dsp_scope.emplace(owner.dsp_section.get());sdk_scope.emplace(owner.sound_sdk_resources.get());
            sound_dma_scope.emplace(owner.sound_dma.get());sound_reset_scope.emplace(owner.sound_reset.get());
            if(owner.mcc_script_profile && owner.mcc_script_profile->calls())
                script_scope.emplace(owner.bank,*owner.mcc_script_profile);
            if(owner.forge_solids)
                forge_scope.emplace(owner.bank,[this,&owner](auto start,auto delta,auto result) {
                    if(!owner.trace_forge(start,delta,result))return false;
                    // Some non-physics roots immediately resolve the returned
                    // instance (14DBA8 -> 14D790). Expose its tables through
                    // the end of that call, then restore the authored BSP for
                    // subsequent roots, including first-person streaming.
                    if(!placed_geometry)placed_geometry.emplace(owner.forge_surfaces,owner.bank);
                    return true;
                });
            ++owner.execution_depth;
        }
        ~Execution(){if(std::uncaught_exceptions()>exceptions)owner.continuation_fault=true;--owner.execution_depth;}
    };
    std::size_t vehicle_input_call_depth{};
    std::vector<SourceVehicleInputResetTu15> vehicle_input_resets;
    struct VehicleInputCall {
        Impl &owner;
        int exceptions=std::uncaught_exceptions();
        explicit VehicleInputCall(Impl &owner):owner(owner){++owner.vehicle_input_call_depth;}
        ~VehicleInputCall() noexcept(false) {
            if(--owner.vehicle_input_call_depth)return;
            if(exceptions!=std::uncaught_exceptions()){owner.vehicle_input_resets.clear();return;}
            owner.flush_vehicle_input_resets();
        }
    };
    std::shared_ptr<SourceRuntimeMemory> bank_storage;
    SourceRuntimeMemory &bank;
    std::unique_ptr<NativeTu15InputDevices> native_input_devices;
    bool native_input_initialized{};
    // Declared before every native resource owner: unwind/teardown joins the
    // arena and executes native exits before unbinding, then releases the bank.
    std::shared_ptr<SourceExecutionInputs> execution_inputs;
    std::unique_ptr<SourceExecutionInputBinding> execution_input_binding;
    std::weak_ptr<SourceTextureScheduleTu15> display_texture_schedule;
    std::unique_ptr<SourceEffectCompiledSymbolsTu15> effect_compiled_symbols;
    std::unique_ptr<SourceVehicleCompiledSymbolsTu15> vehicle_compiled_symbols;
    std::unique_ptr<SourceWeaponAnimationQuerySymbolsTu15> weapon_animation_query_symbols;
    std::unique_ptr<SourceUnitSpeechChannelSymbolsTu15> unit_speech_channel_symbols;
    std::unique_ptr<private_cpu_bitmap::WorldProjection> cpu_bitmap_projection;
    private_cpu_bitmap::PredictionRows bitmap_prediction_rows;
    // Canonical runtime root -> full bitmap handle, derived from the
    // immutable MCC Cache for 181DA0's decal residency boundary.
    std::map<std::uint32_t,TagHandle> decal_bitmap_roots;
    std::set<std::uint32_t> decal_bitmap_refusals;
    // MCC canonical bitmaps keep 168-byte rows with no texture-cache
    // partitions. A bound prediction row is a complete original 116-byte
    // row whose partition-0 reads the 1301B0 I/O owner serves from the real
    // MCC resource, exactly as 12F4A0 prediction does. NONE retains the
    // original refusal for a frame that has no deliverable partition.
    std::optional<std::uint32_t> decal_bitmap_frame_row(std::uint32_t root,unsigned image) {
        if(decal_bitmap_roots.empty())
            for(const auto &tag:cache_owner.select_tags({.group=tag_groups::bitmap,.require_address=true}))
                try{decal_bitmap_roots.emplace(canonical_cache->runtime_address(tag.address,tag.size),tag.handle());}
                catch(const FormatError &){}
        const auto found=decal_bitmap_roots.find(root);
        if(found==decal_bitmap_roots.end()) {
            if(decal_bitmap_refusals.insert(root).second)
                std::cerr<<"MCC decal bitmap root has no canonical bitmap tag; original refusal retained\n";
            return std::nullopt;
        }
        try {return bitmap_prediction_rows.bind(bank,cache_owner,found->second,image);}
        catch(const FormatError &error) {
            if(decal_bitmap_refusals.insert(found->second.value).second)
                std::cerr<<"MCC decal bitmap remains unavailable to the original texture cache: "<<error.what()<<'\n';
            return std::nullopt;
        }
    }
    std::unique_ptr<SourceRuntimeDspSection> dsp_section;
    std::unique_ptr<SourceRuntimeSoundSdkResources> sound_sdk_resources;
    std::unique_ptr<NativeTu15AudioPreference> sound_preference;
    std::shared_ptr<SdlSoundPlatform> sound_output;
    std::shared_ptr<SourceRuntimeSoundDmaResources> sound_dma;
    std::unique_ptr<SourceRuntimeSoundResetResources> sound_reset;
    std::unique_ptr<SourceRuntimeSoundConfiguration> sound_configuration;
    void require_sound_quiescent() const {
        sound_sdk_resources->require_quiescent();
        if(sound_preference||sound_dma||sound_reset)
            throw FormatError("Bound native sound resources cannot cross a world authority checkpoint");
    }
    std::unique_ptr<NativeTu15RendererPalette> renderer_palette;
    WorldMutationObserver mutations{bank};
    detail::MainReceiptAuthority main_receipts{bank,this};
    native_receiver_transfers::ShadowSphereCache shadow_spheres;
    SourceRuntimeHostVirtualMemory virtual_memory;
    SourcePhysicsPoolHostStorage pool_storage;
    PhysicsPlatformLocks locks;
    NativeSynchronization events{{0xf6000001u,0xf6010000ull}};
    NativeSynchronizationServices event_services=events.services();
    std::map<std::uint32_t,std::uint32_t> lock_events;
    NativeTu15ReplicationPlatform replication_platform;
    bool body_pose_publication_active{};
    NativeTu15BreakableContactDamageStats breakable_contact_damage_stats;
    std::map<std::thread::id,std::uint32_t> thread_ids;
    std::uint64_t next_thread_token=1;
    std::mutex mutex;
    const std::thread::id main_thread=std::this_thread::get_id();
    std::uint32_t last_instruction{};
    using Allocation=AuthorityCheckpoint::Allocation;
    std::vector<Allocation> allocations;
    using NativeResourceRead=AuthorityCheckpoint::ResourceRead;
    std::map<std::uint32_t,NativeResourceRead> resource_reads;
    std::uint64_t next_resource_read=0xf8000001u;
    SourceRuntimeCacheBspImage bsp;
    std::map<std::uint32_t,std::uint32_t> bipeds;
    bool session_configured{};
    std::function<void(const SourceMultiplayerRoundEndTu15 &)> multiplayer_round_end_observer;
    std::function<void(const SourceGameplayFadeFrameTu15&)> gameplay_fade_observer;
    std::function<void(const SourceGameplayFadeActivationTu15&)> gameplay_fade_activation_observer;
    std::function<void(const SourcePlayerStatusPhaseTu15&)> player_status_observer;
    std::function<void(const SourcePlayerScoreboardEventTu15&)> player_scoreboard_observer;
    std::function<void(const SourceMultiplayerEventTu15 &)> multiplayer_event_observer;
    bool multiplayer_event_dispatch_active=false;
    std::uint32_t delivered_players{};
    std::map<std::pair<unsigned,std::uint32_t>,SourceObjectDrawCollector> model_collectors;
    std::map<std::uint32_t,SourceObjectAttachmentTu15> model_attachments;
    detail::RenderedModelNodesTu15 rendered_model_nodes;
    std::uint64_t next_model_collector=0x62000000u;
    std::function<void(std::uint32_t,float,std::uint32_t,SourceRuntimeMemory&)> model_lighting_correction;
    static constexpr std::uint32_t model_scratch=0x60400000u;
    bool model_scratch_mounted{};
    std::vector<SourceProjectileDetonationTu15> projectile_detonations;
    struct ProjectileEffectCapture {std::uint32_t request;SourceProjectileDetonationTu15* event;};
    std::vector<ProjectileEffectCapture> projectile_effect_captures;
    std::function<void(const SourceBodyImpulseTu15 &)> body_impulse_observer;
    std::function<void(const SourceBodyImpulseTu15 &)> body_impulse_publisher;
    SourcePhantomPhaseObserverTu15 phantom_phase_observer;
    SourcePhysicsContactRecordObserver physics_store_observer;
    bool physics_store_observer_read_only{};
    NativeLiftScalarActivityTu15 native_lift_activity;
    NativeTu15ObjectActivationBindingActivity native_lift_body_wake_activity;
    NativeVehicleRateActivityTu15 native_vehicle_rate_activity;
    NativeTu15ObjectVelocityHandoffActivity native_object_velocity_handoffs;
    NativeTu15ContactFeaturesHandoffActivity native_contact_features_handoffs;
    NativeTu15SimplexHelpersHandoffActivity native_simplex_helpers_handoffs;
    NativeTu15OverlapQueryHandoffActivity native_overlap_query_handoffs;
    NativeTu15SupportCarrierHandoffActivity native_support_carrier_handoffs;
    NativeTu15UnitMaximumVitalityStats native_unit_maximum_vitality_inputs;
    NativeTu15UnitEquipmentProfileStats native_unit_equipment_profiles;
    NativeTu15SmallContactFactoryActivity native_small_contact_factories;
    NativeTu15SphereCleanupHandoffActivity native_sphere_cleanups;
    NativeTu15VehicleFlipHandoffActivity native_vehicle_flip_handoffs;
    NativeTu15VehicleFlipBindingActivity native_vehicle_flips;
    std::uint64_t native_vehicle_flip_unqualified_owners{};
    NativeTu15ObjectVelocityTransportActivity native_object_velocity_transport;
    SourceBodyVelocityInputObserverTu15 body_velocity_input_observer;
    std::function<void(const SourceWeaponEffectEventTu15 &)> weapon_effect_observer;
    struct WeaponEffectCapture {
        SourceWeaponEffectEventTu15 *event;
        std::optional<std::uint32_t> request;
        std::optional<SourceWeaponEffectPresentation> birth;
    };
    std::vector<WeaponEffectCapture> weapon_effect_captures;
    SourceFirstPersonPhaseObserverTu15 weapon_effect_phase_observer;
    bool weapon_effect_phase_active{};
    bool weapon_effect_phase_callback_active{},weapon_effect_instruction_trace=true;
    std::vector<std::uint32_t> weapon_effect_phase_trace;
    std::vector<SourceFirstPersonCpuInputTu15> weapon_effect_phase_cpu;
    SourceEffectDamageObserverTu15 effect_damage_observer;
    // Native lag-compensation owner (borrowed) and the instantaneous
    // projectile whose FF15C -> FDEB0 movement is currently running.
    SourceHitscanRewindOwnerTu15 *hitscan_owner{};
    ForgePhysics forge_surfaces;
    std::shared_ptr<const CollisionWorld> forge_solids;
    std::uint32_t hitscan_projectile=0xffffffffu;
    SourceFirstPersonPhaseObserverTu15 first_person_phase_observer;
    SourceSoundSubmitObserverTu15 sound_submit_observer;
    SourceSoundRequestObserverTu15 sound_request_observer;
    MatchSoundJournal match_sound_journal;
    SourceSoundRequestObserverTu15 multiplayer_sound_observer;
    SourceSoundRequestContextObserverTu15 sound_request_context_observer;
    SourceWeaponZoomResetObserverTu15 weapon_zoom_reset_observer;
    SourceWeaponZoomSoundObserverTu15 weapon_zoom_sound_observer;
    std::optional<std::uint32_t> zoom_sound_unit;
    bool zoom_sound_forced_reset{};
    SourceLoopSoundRequestObserverTu15 loop_sound_request_observer;
    SourceLoopSoundFinishedTu15 loop_sound_finished;
    SourceEffectLightBirthObserverTu15 effect_light_birth_observer;
    bool first_person_phase_active{};
    std::vector<std::uint32_t> first_person_phase_trace;
    std::vector<SourceFirstPersonCpuInputTu15> first_person_phase_cpu;
    std::vector<UnitDamageEffectEvent> unit_damage_effects;
    std::vector<MeleeImpact> melee_impacts;
    std::optional<MccSoundRuntimePlan> sound_runtime_plan;
    std::optional<MccSoundTimingPlan> sound_timing_plan;
    struct ObjectUtteranceCall {
        std::uint32_t object,line;
        native_tu15_utterance::ClockAdmission clock;
    };
    const ObjectUtteranceCall* object_utterance_call{};
    std::shared_ptr<MccSoundTimingMemoryOwner> sound_timing_memory;
    std::optional<MccSoundTimingBoundPlan> sound_timing_bound;
    std::optional<MccSoundTimingResourceProof> sound_timing_resource;
    std::optional<std::tuple<std::uint32_t,unsigned,unsigned>> sound_timing_resource_key;
    bool sound_timing_active{},sound_timing_guard_registered{},sound_timing_observer_registered{};
    bool sound_timing_protected(std::uint32_t at,std::size_t bytes)const noexcept {
        if(!at && !bytes)return true;
        const auto overlaps=[&](std::uint32_t base,std::size_t n){return std::uint64_t(at)<std::uint64_t(base)+n && std::uint64_t(base)<std::uint64_t(at)+bytes;};
        if(canonical_cache && overlaps(canonical_cache->index().region.address,canonical_cache->reservation_bytes()))return true;
        for(const auto [base,n]:std::array<std::pair<std::uint32_t,std::size_t>,7>{{
            {0x60000000u,0x100000u},{0x556d90u,4},{0x4f0414u,4},{0x52d664u,4},
            {0x455aacu,44},{0x46a1dcu,4},{0x46a540u,4}}})if(overlaps(base,n))return true;
        return false;
    }
    void retire_sound_timing()noexcept {
        if(sound_timing_memory)sound_timing_memory->invalidate();
        sound_timing_bound.reset();sound_timing_resource.reset();sound_timing_resource_key.reset();
    }
    struct SoundTimingLifetime {
        Impl &owner;
        ~SoundTimingLifetime() {
            owner.retire_sound_timing();
            if(owner.sound_timing_observer_registered)source_runtime_unregister_topology_observer(owner.bank,this);
            if(owner.sound_timing_guard_registered)source_runtime_unregister_topology_guard(owner.bank,this);
        }
    } sound_timing_lifetime{*this};
    void install_sound_timing() {
        if(!sound_timing_plan)return;
        sound_timing_memory=std::make_shared<MccSoundTimingMemoryOwner>(bank_storage);
        source_runtime_register_topology_guard(bank,&sound_timing_lifetime,[this](auto at,auto bytes) {
            if(!sound_timing_protected(at,bytes))return;
            if(std::this_thread::get_id()!=main_thread)throw FormatError("MCC sound timing topology requires its retained executor");
            if(sound_timing_active)throw FormatError("MCC sound timing topology changed during execution");
        });sound_timing_guard_registered=true;
        source_runtime_register_topology_observer(bank,&sound_timing_lifetime,[this](auto at,auto bytes) {
            if(sound_timing_protected(at,bytes))retire_sound_timing();
        });sound_timing_observer_registered=true;
    }
    std::optional<native_tu15_utterance::ClockAdmission> admit_actor_utterance(
        const SourcePhysicsWorldRuntimeAbi &a) const {
        using native_tu15_utterance::ClockAdmission;
        constexpr auto none=0xffffffffu;
        if(!canonical_cache || !sound_timing_plan || !sound_timing_memory ||
           sound_timing_active || a.gp[0]!=none || a.gp[1]!=0 ||
           !a.floating_point || a.active_mmx || a.x87_depth)
            return std::nullopt;
        try {
            const auto argument=Bytes(bank.view(a.gp[4],16));
            const TagHandle sound{argument.u32(4)};
            if(argument.u32(0)!=0x29bd63u || sound.is_null())return std::nullopt;
            const auto actor=a.gp[2];
            const auto actors=word(bank,0x5020c8u);
            if(actor==none || word(bank,actors+0x24u)!=0x888u ||
               (actor&0xffffu)>=word(bank,actors+0x38u))return std::nullopt;
            const auto row=word(bank,actors+0x44u)+(actor&0xffffu)*0x888u;
            if(Bytes(bank.view(row,2)).u16(0)!=(actor>>16u) ||
               word(bank,row+0x18u)==none)return std::nullopt;

            const auto directory=word(bank,0x4f0414u);
            const Bytes tag(bank.view(directory+std::uint32_t(sound.index())*16u,16));
            if(tag.u32(0)!=TagGroup{"snd!"}.value || tag.u32(4)!=sound.value || tag.u32(12)<20u)
                return std::nullopt;
            const auto root=tag.u32(8);
            const auto header=bank.view(root,20);
            if(header[0xau]!=std::byte{1} || header[0xdu]!=std::byte{0xff})return std::nullopt;
            const auto gestalt=word(bank,0x52d664u);
            const auto pitch_index=Bytes(header).u16(8);
            const auto range=word(bank,gestalt+0x24u)+std::uint32_t(pitch_index)*12u;
            if(pitch_index>=0x8000u || Bytes(bank.view(range,12)).u16(10)!=1u)return std::nullopt;
            const auto binding=std::ranges::find_if(sound_timing_plan->bindings(),[&](const auto &entry) {
                return entry.sound==sound && entry.native_root==root && entry.native_range==range &&
                    entry.relative_pitch==0u && entry.relative_permutation==0u;
            });
            if(binding==sound_timing_plan->bindings().end())return std::nullopt;
            const auto clock=word(bank,0x4f9b58u);
            const Bytes rows(bank.view(clock+0x128u,0x100u));
            if(rows.u32(0)!=none)return admit_utterance_clock(sound,rows);
            for(unsigned n=16;n<0x100u;n+=16u)if(rows.u32(n)!=none)return std::nullopt;
            return ClockAdmission::empty;
        } catch(const std::out_of_range &) {
            return std::nullopt;
        } catch(const FormatError &) {
            return std::nullopt;
        }
    }
    std::uint32_t object_utterance_tag(TagHandle tag,TagGroup group,std::size_t bytes) const {
        const auto index=word(bank,0x556d90u);
        if(tag.is_null() || std::uint32_t(tag.index())>=word(bank,index+24u))
            throw FormatError("TU1.5 object utterance tag escapes its live directory");
        const auto directory=word(bank,0x4f0414u);
        const Bytes row(bank.view(directory+std::uint32_t(tag.index())*16u,16));
        if(row.u32(0)!=group.value || row.u32(4)!=tag.value || row.u32(12)<bytes)
            throw FormatError("TU1.5 object utterance tag lacks its full retained identity");
        return row.u32(8);
    }
    void admit_utterance_duration(TagHandle sound,std::uint16_t selector) const {
        const auto root=object_utterance_tag(sound,TagGroup{"snd!"},20);
        const auto header=bank.view(root,20);
        if((selector&0xffu)==0xffu || (selector>>8u)==0xffu) {
            const auto stored=sound_timing_plan->stored_references();
            if(!std::ranges::any_of(stored,[&](const auto& row){
                return row.sound==sound && row.native_root==root &&
                    std::ranges::equal(row.expected_native_header,header);
            }))throw FormatError("TU1.5 object utterance lacks its original stored duration");
            return;
        }
        // The attached route selects the sole authored pitch and permutation.
        const auto pitch=std::uint32_t(Bytes(header).u16(8));
        const auto gestalt=word(bank,0x52d664u);
        if(selector || header[0xau]!=std::byte{1} || header[0xdu]!=std::byte{0xff} ||
           pitch>=0x8000u || pitch>=word(bank,gestalt+0x20u))
            throw FormatError("TU1.5 object utterance requires a qualified single sound variation");
        const auto range=word(bank,gestalt+0x24u)+pitch*12u;
        const auto permutation=word(bank,range+8u,2);
        if(word(bank,range+0xau,2)!=1u || permutation>=0x8000u || permutation>=word(bank,gestalt+0x28u))
            throw FormatError("TU1.5 object utterance permutation escapes its retained range");
        const auto row=word(bank,gestalt+0x2cu)+permutation*16u;
        const auto bindings=sound_timing_plan->bindings();
        if(std::ranges::count_if(bindings,[&](const auto& entry){
            return entry.sound==sound && entry.native_root==root && entry.native_range==range &&
                entry.native_permutation==row && !entry.relative_pitch && !entry.relative_permutation;
        })!=1)throw FormatError("TU1.5 object utterance lacks its original duration projection");
    }
    native_tu15_utterance::ClockAdmission admit_utterance_clock(TagHandle sound,Bytes slots) const {
        using native_tu15_utterance::ClockAdmission;
        constexpr auto none=0xffffffffu;
        const TagHandle previous{slots.u32(0)};
        if(previous==sound)throw FormatError("TU1.5 utterance requires its matching voice retirement owner");
        for(unsigned offset=0;offset<0x100u;offset+=16u)
            if(slots.u32(offset+8u)!=none || (offset && slots.u32(offset)!=none))
                throw FormatError("TU1.5 utterance requires its other occupied clock owners");
        if(previous.is_null())return ClockAdmission::empty;
        admit_utterance_duration(previous,slots.u16(0xcu));
        return ClockAdmission::first_row_may_expire;
    }
    native_tu15_utterance::ClockAdmission admit_object_utterance(std::uint32_t object,std::uint32_t line) const {
        using native_tu15_utterance::ClockAdmission;
        constexpr auto none=0xffffffffu;
        if(line==none)return ClockAdmission::empty;
        const auto scenario=word(bank,0x4ecc20u);
        if(std::bit_cast<std::int32_t>(word(bank,scenario+0x3b0u))<=0)return ClockAdmission::empty;
        const TagHandle dialogue{word(bank,word(bank,scenario+0x3b4u)+4u)};
        if(dialogue.is_null())return ClockAdmission::empty;
        const auto dialogue_tag=object_utterance_tag(dialogue,TagGroup{"mdlg"},8);
        const auto count=std::bit_cast<std::int32_t>(word(bank,dialogue_tag));
        if(count<=0)return ClockAdmission::empty;
        if(count>0x7fff)throw FormatError("TU1.5 object utterance exceeds its signed dialogue index");
        const auto rows=word(bank,dialogue_tag+4u);
        for(std::int32_t n=0;n<count;++n) {
            const auto row=rows+std::uint32_t(n)*16u;
            if(word(bank,row)!=line)continue;
            if(std::bit_cast<std::int32_t>(word(bank,row+4u))<=0)return ClockAdmission::empty;
            const auto first=word(bank,row+8u),variant_marker=word(bank,first+0xcu);
            const auto marker=variant_marker && variant_marker!=none?variant_marker:word(bank,row+0xcu);
            const TagHandle sound{word(bank,first+8u)};
            if(sound.is_null())return ClockAdmission::empty;
            if(object==none || word(bank,object_body(object)+0xaau,1)!=0u || marker ||
               word(bank,0x44ebd8u)!=0 || !canonical_cache || !sound_runtime_plan ||
               !sound_timing_plan || !sound_timing_memory || sound_timing_active)
                throw FormatError("TU1.5 object utterance requires its qualified attached biped and timing owner");
            const auto system=word(bank,0x4f2c50u);
            if(!system || word(bank,system+0x78u,1) || word(bank,0x52d674u))
                throw FormatError("TU1.5 object utterance requires its enabled streaming and object voice owners");
            const auto options=word(bank,0x4f3218u);
            if(!options || word(bank,options+8u)!=1u || word(bank,options+0x134u,1))
                throw FormatError("TU1.5 object utterance requires its original campaign duration mode");
            admit_utterance_duration(sound,0);
            const auto clock=word(bank,0x4f9b58u);
            return admit_utterance_clock(sound,Bytes(bank.view(clock+0x128u,0x100u)));
        }
        return ClockAdmission::empty;
    }
    void run_sound_duration(const SourcePhysicsContactRuntimeCall &call,
        SourcePhysicsWorldRuntimeAbi &abi,const SourcePhysicsContactRecordObserver &observe) {
        require_executor();
        if(!sound_timing_plan || !sound_timing_memory || sound_timing_active ||
            call.target!=0x21f590u || call.instruction!=0x21f6f3u || call.tail)
            throw FormatError("MCC sound duration requires the authenticated original caller");
        const auto sp=abi.gp[4];
        if(sp<0x60000004u || sp>0x600ffff4u)throw FormatError("MCC sound duration escapes its designated main stack");
        bool exact_stack=false;
        bank.visit_committed([&](auto address,auto bytes){if(address==0x60000000u && bytes.size()==0x100000u)exact_stack=true;});
        if(!exact_stack)throw FormatError("MCC sound duration lost its complete main stack owner");
        bank.validate_mutable_view(sp-4u,16);
        MccSoundTimingEntry entry{0x21f590u,0x21f6f8u,abi.gp[0],abi.gp[3],abi.gp[1],abi.gp[2],abi.gp[6],abi.gp[7],sp,
            {word(bank,sp),word(bank,sp+4u),word(bank,sp+8u)}};
        if(!sound_timing_bound)sound_timing_bound.emplace(bind_mcc_sound_timing_memory(*sound_timing_plan,sound_timing_memory));
        const MccSoundTimingBinding *binding=nullptr;
        const auto permutation=std::uint64_t(entry.edx)+entry.ecx;
        for(const auto &candidate:sound_timing_plan->bindings())if(candidate.native_root==entry.esi && candidate.native_range==entry.edi && candidate.native_permutation==permutation) {
            if(binding)throw FormatError("MCC sound duration has ambiguous actual metadata ownership");
            binding=&candidate;
        }
        if(!binding)throw FormatError("MCC sound duration has no authenticated original timing key");
        const auto key=std::tuple{binding->sound.value,binding->relative_pitch,binding->relative_permutation};
        if(sound_timing_resource_key!=key) {
            std::shared_ptr<const EncodedSound> encoded;
            if(sound_runtime_plan&&sound_runtime_plan->original&&sound_runtime_plan->original->contains(binding->sound)){
                const auto& original=sound_runtime_plan->original;
                if(!canonical_cache||canonical_cache->original_sound_owner()!=original||resources.original_sound_owner()!=original)
                    throw FormatError("Original sound timing lost its exact canonical metadata/resource owner");
                encoded=std::make_shared<const EncodedSound>(original->bank()->encoded(binding->sound,binding->relative_pitch,binding->relative_permutation));
            }else {
                const auto dat=resources.sound_dat_owner();
                if(!dat)throw FormatError("MCC sound timing lost its retained DAT owner");
                encoded=std::make_shared<const EncodedSound>(cache_owner.load_sound(binding->sound.value,binding->relative_pitch,binding->relative_permutation,
                    [&](const auto& request){return dat->read_encoded(cache_owner,request);}));
            }
            auto proof=authenticate_mcc_sound_timing_resource(*sound_timing_bound,sound_timing_memory,binding->sound,binding->relative_pitch,binding->relative_permutation,std::move(encoded));
            sound_timing_resource.emplace(std::move(proof));sound_timing_resource_key=key;
        }
        struct Active {bool &value;explicit Active(bool &value):value(value){value=true;}~Active(){value=false;}} active(sound_timing_active);
        const auto status=with_mcc_sound_original_timing(*sound_timing_bound,sound_timing_memory,entry,*sound_timing_resource,
            [&](const auto &original){
                observe_source_sound_timing_input_tu15(bank,entry,original,*binding);
                run_mcc_sound_duration_read_projection(bank,entry,original,abi,fp,services(),observe);
            });
        if(status!=MccSoundTimingLookupStatus::Reference)throw FormatError("MCC sound duration rejected stale or changed actual ownership");
    }
    struct NativeExitRegistrations {
        Impl &owner;
        std::vector<std::uint32_t> callbacks;
        ~NativeExitRegistrations() noexcept {
            for(auto i=callbacks.rbegin();i!=callbacks.rend();++i) {
                try {owner.call_actual(*i);}
                catch(const std::exception &failure) {
                    owner.continuation_fault=true;
                    if(owner.execution_inputs)try{owner.execution_inputs->invalidate_recording();}catch(...){}
                    std::fprintf(stderr,"TU1.5 native exit callback %08x failed: %s\n",*i,failure.what());
                }catch(...) {
                    owner.continuation_fault=true;
                    if(owner.execution_inputs)try{owner.execution_inputs->invalidate_recording();}catch(...){}
                    std::fprintf(stderr,"TU1.5 native exit callback %08x failed with an unknown exception\n",*i);
                }
            }
        }
    } native_exits{*this,{}};
    // Destroy and join before destroying callbacks, locks or retained memory.
    std::unique_ptr<SourcePhysicsGameArenaNative> arena;

    Impl(const Cache&cache,const std::filesystem::path&xbe,const std::filesystem::path&files,std::size_t selected,
         std::shared_ptr<PhysicsLiveClockSource> clocks,std::shared_ptr<SourceExecutionInputs> inputs={})
        :cache_owner(cache),clocks(std::move(clocks)),resources(cache,[this](auto descriptor,auto bytes) {
            return canonical_cache?canonical_cache->source_address(descriptor,bytes):descriptor;
        }),bank_storage(std::make_shared<SourceRuntimeMemory>(xbe.empty()?
            native_tu15_world_memory(SourceRuntimeKernelTickCount{
                native_tick_count,{},"native monotonic millisecond tick-count data import"}):
            load_source_runtime_image(xbe,image,SourceRuntimeKernelTickCount{
                native_tick_count,{},"native monotonic millisecond tick-count data import"}))),bank(*bank_storage),
         execution_inputs(std::move(inputs)),execution_input_binding([&] {
             if(!execution_inputs)return std::unique_ptr<SourceExecutionInputBinding>{};
             execution_inputs->require_executor();
             if(execution_inputs->tracks_calls())
                 throw FormatError("Native startup accepts an operand tape, not a complete-call journal");
             return std::make_unique<SourceExecutionInputBinding>(bank,*execution_inputs);
         }()),virtual_memory(bank,0x08000000u),
         pool_storage(bank,0x10000000u),bsp(cache.is_mcc()?SourceRuntimeCacheBspImage{}:
             cache.load_source_runtime_cache_bsp_image(selected)) {
        native_constraint_schema_emitter_activity_reset_tu15(bank);
        if(!this->clocks)throw FormatError("TU1.5 world requires local native clock inputs");
        if(xbe.empty()) {
            const auto& signing_data=cache.prepared_cache_signing_data_tu15();
            if(signing_data)signing_data->mount(bank);
        }
        effect_compiled_symbols=std::make_unique<SourceEffectCompiledSymbolsTu15>(
            bank,cache.is_mcc(),[&cache](auto identifier){return cache.string_id(identifier);});
        vehicle_compiled_symbols=std::make_unique<SourceVehicleCompiledSymbolsTu15>(
            bank,cache.is_mcc(),[&cache](auto identifier){return cache.string_id(identifier);});
        weapon_animation_query_symbols=std::make_unique<SourceWeaponAnimationQuerySymbolsTu15>(
            bank,cache.is_mcc(),[&cache](auto identifier){return cache.string_id(identifier);});
        unit_speech_channel_symbols=std::make_unique<SourceUnitSpeechChannelSymbolsTu15>(
            bank,cache.is_mcc(),[&cache](auto identifier){return cache.string_id(identifier);});
        dsp_section=std::make_unique<SourceRuntimeDspSection>(bank,xbe,
            SourceRuntimeDspSection::LoadPolicy::on_demand);
        release_unused_loader_memory();
        bind_campaign_bsp_queue_storage(bank);
        bank.mount(0x60000000u,std::vector<std::byte>(0x100000),
            SourceRuntimeMemory::Access::ReadWrite,"native TU1.5 multiplayer main call stack");
        bank.mount(tls,std::vector<std::byte>(0x2000),SourceRuntimeMemory::Access::ReadWrite,
            "native TU1.5 exception chain and process caller parameters");
        put(bank,tls,0xffffffffu);
        bind_replication_semaphore_seed(bank);
        bind_replication_semaphore_tls(bank);
        sound_sdk_resources=std::make_unique<SourceRuntimeSoundSdkResources>(bank,tls);
        // Retained current-thread input for the original CRT/XAPI consumers.
        // This native executor has no Xbox TLS expansion; the original CRT
        // consequently constructs its main-thread state at573840 itself.
        bank.mount(native_thread_context+0x28u,std::vector<std::byte>(4),
            SourceRuntimeMemory::Access::ReadWrite,"native TU1.5 main-thread CRT TLS policy");
        bank.mount(native_thread_context+0x12cu,std::vector<std::byte>(4),
            SourceRuntimeMemory::Access::ReadWrite,"native TU1.5 retained executor thread identity");
        put(bank,tls+0x28u,native_thread_context);
        put(bank,native_thread_context+0x12cu,lock_services().current_thread());
        bank.mount(process_context+0x250,std::vector<std::byte>(4),SourceRuntimeMemory::Access::ReadWrite,
            "native TU1.5 process allocation notification pointer");
        bank.mount(notifications+0x14,std::vector<std::byte>(4),SourceRuntimeMemory::Access::ReadWrite,
            "native TU1.5 process allocation consumer");
        put(bank,tls+0x20,process_context);put(bank,process_context+0x250,notifications);
        put(bank,notifications+0x14,allocation_callback);
        // Import156 is data, not an address in the map's virtual range. Bind
        // a retained native DWORD so the encoded ordinal cannot alias cache
        // bytes at8000009C. The original33B590 loads and RET still execute.
        if(word(bank,0x41b774u)!=native_tick_count)
            throw FormatError("TU1.5 tick-count import identity differs");

        // The native process invokes actual2DE2EA with the literal caller's
        // 2DBA60..2DBA8C inputs. Publish its returned heap at the consumed CRT
        // binding. Unrun hardware/timer/XAPI startup is not reported complete.
        put(bank,parameters,0x30);
        const auto args=native_tu15_process_heap_arguments(parameters);
        auto a=frame(args);
        source_run_process_heap_with_native_platform(bank,0x2da83a,a,image,fp,
            services(),virtual_memory,locks,lock_services());
        if(!a.gp[0])throw std::runtime_error("TU1.5 native process heap construction failed");
        put(bank,0x56ee28,a.gp[0]);

        // The original CRT creates its static locks before starting other
        // owners. The lock call adapter uses this world's shared lock state.
        a=frame({});
        const auto crt_lock_stack=a.gp[4];
        source_run_physics_live_support_tu15(bank,0x330b6cu,a,fp,services());
        if(a.gp[0]!=1u || a.gp[4]!=crt_lock_stack+4u)
            throw FormatError("TU1.5 native CRT critical-section startup failed");

        // Original initializer row 46D6E8 follows the lock/thread row.
        // It owns the descriptor block through the process heap.
        a=frame({});
        const auto crt_descriptor_stack=a.gp[4];
        source_run_physics_live_support_tu15(bank,0x33042cu,a,fp,services());
        if(a.gp[0]!=0u || a.gp[4]!=crt_descriptor_stack+4u)
            throw FormatError("TU1.5 native CRT descriptor startup failed");

        arena=std::make_unique<SourcePhysicsGameArenaNative>(bank,
            SourcePhysicsGameArenaConfiguration{files,0x60110000u,fp,{}},services());
        for(auto entry:{0x12cb70u,0x1221b0u,0x125280u}) {
            a=frame({});
            if(entry==0x125280u) {
                native_arena_world_publication_detail::Construction published_world_arena{*arena,bank,services(),this};
                arena->run(entry,a);
            }else arena->run(entry,a);
        }
        // Main-thread source construction has exclusive access after the
        // startup worker has retired the real file jobs and is stopped/joined.
        arena->stop();
        // Actual32CBF8 calls this complete FP formatter registration before
        // any original printf consumer. Cold pointers otherwise still select
        //3334E7's genuine "floating point not loaded" fatal CRT owner.
        call_actual(0x32cbc0u);
        // Actual CRT row46DA08 constructs the static Havok scratch owner.
        // Its real native exit registration is retained through bank lifetime.
        // Original CRT rows46D7A0/A4/A8 construct constraint prototypes.
        //31F4E0 compares the live base prototype before installing31F770's
        //moving-surface solver. Unrun prototypes leave that comparison false.
        for(auto entry:{0x383420u,0x383440u,0x383460u})call_actual(entry);
        call_actual(0x3835f0u); // Actual CRT row46D7C8 Havok rigid-body deactivator.
        call_actual(0x381370u);
        call_actual(0x380fa0u); // Actual CRT row46D990 owns portal/object empty bounds.
        call_actual(0x380e70u); // Actual CRT row46D978 owns1024C0's fallback effect records.
        // Actual SDK accounting CRT rows46D7E4..46D7F0; source writes its
        // statistics pointers, not native-assigned pool/capability totals.
        for(auto entry:{0x387baau,0x387bb5u,0x38a988u,0x38a993u})call_actual(entry);
        // CRT rows46DC90/94 own245400's packet limits. Unrun BSS limits
        // clamp every normal camera packet to zero before observer repair.
        for(auto entry:{0x382360u,0x382380u})call_actual(entry);
        call_actual(0x3825d0u); // Actual CRT game-engine class registration.
        // Original forward _cinit rows46D944/46D948 initialize angular wrap.
        call_actual(0x380d50u); // Two-pi source operand into actual5564C4.
        call_actual(0x380d30u); // Pi source operand into actual5564C8.
        call_actual(0x381010u); // Actual _cinit46D98C directional math scalar.
        call_actual(0x3811b0u); // Actual _cinit46D9C4 environment spread scalar.
        call_actual(0x3817f0u); // Actual _cinit46DA84 ratio threshold.
        // Original _cinit row46DC64 owns the cosine threshold read by
        //2296D5 during the ordinary player's first spatial update. Preserve
        //its actual FLD/FCOS/FSTP computation before any gameplay consumer.
        call_actual(0x382230u);
        initialize_game_storage();
        call_actual(0x148d40u); // Actual startup row3 constructs both RNG streams.
        // Actual row4's68BE0 ->680C0 defaults also feed local B2C60 pickup
        // notifications. Execute the complete pure leaf, without starting
        // transport/session services or installing constructed field values.
        call_actual(0x680c0u);
        call_actual(0x1a5410u); // Actual row13 constructs both level-handle pools before their new-map callbacks.
        call_actual(0x149050u); // Actual source clock storage owner, row17.
        call_actual(0x1e7710u); // Actual row18 constructs team relationship state.
        call_actual(0x1f3830u); // Actual source gravity/physics constants, row25.
        call_actual(0x1f4700u); // Actual44B308 scenario kill-volume state owner.
        call_actual(0x219080u); // Actual44B7AC BSP collision-instance mask allocation.
        call(0x133760); // actual134B00: full renderer raw/descriptor construction.
        call(0x1c5f00); // actual1CB130: real pools/main heap/renderer overflow join.
        call_actual(0xb87f0); // Actual source object header/body storage constructors.
        call_actual(0x10e3b0u); // Actual object activation bookkeeping owner, row28.
        call_actual(0x10fa30u); // Literal44B2E4 row29 owns the shader-function arena bank.
        call_actual(0x1789f0u); // Actual body/component datum owners, row40.
        call_actual(0x14dfe0u); // Actual source multiplayer player storage, row19.
        call_actual(0x159f80u); // Actual source game-engine storage, row22.
        // Literal44AED0 row23 publishes the original simulation/world
        // bindings used by pickup and weapon-action notifications. Leaving
        // this constructor unrun makes actualB8180 dereference NULL+8.
        call_actual(0x69220u);
        // Original12560 owns these CPU cold stages once, after the earlier
        // raw draw/object storage owners. The complete GPU/device chain is
        // separate; do not publish its4922A8 successful-initialization flag.
        if(word(bank,0x4922a8u,1) || word(bank,0x515ec0u))
            throw FormatError("TU1.5 renderer CPU cold state was already constructed");
        call_actual(0x169d0u); // Actual12575: authored near/far/config defaults.
        call_actual(0x125c90u); // Actual12054 resource-cache construction.
        call_actual(0x1fb90u); // Actual12813: real arena/CRC, timed-effect/clip state.
        const auto render_effect_state=word(bank,0x515ec0u);
        if(!render_effect_state || bank.native_address(render_effect_state,0x3fcu).value<=0xffffffffu)
            throw FormatError("TU1.5 renderer CPU state lacks its original native arena owner");
        call_actual(0x1303c0u); // Actual12818 model-resource construction.
        call_actual(0x12ebe0u); // Actual1281D texture-cache construction.
        source_renderer_cpu_interface_initialize_tu15(bank,[&](auto entry,auto eax) {
            auto input=frame({});if(eax)input.gp[0]=*eax;
            run_actual(entry,input);return input.gp[0];
        }); // Actual12822: query/interface storage follows model/texture storage.
        call_actual(0x1183f0u); // Actual473A00 antenna datum storage.
        call_actual(0x1800b0u); // Actual44B404 decal pool/global constructor, before44B44C.
        call_actual(0x17e640u); // Actual44B44C effect-instance/location pool storage.
        call_actual(0x186cb0u); // Actual44B398 breakable-surface effect storage.
        call_actual(0x18b5c0u); // Actual startup row44B548 object-looping-sound pool.
        initialize_object_looping_sound_storage();
        initialize_sound_storage();
        call_actual(0x22c440u); // Literal44B56C owns13A9B0's per-frame sound state.
        call_actual(0x2131b0u); // Actual44B524 sound-availability bitmap storage.
        // Actual44B350 owns cached object render states and the color/cache
        // records consumed by projectile attachment creation at17E4AA.
        call_actual(0x2b480u);
        // Actual1410A7 first constructs HUD storage through1976CF, before
        //1410AC constructs the first-person bank. Drop notifications reach
        //197F2C/25AA57 and require that original50EECC allocation.
        call_actual(0x1976cfu);
        call_actual(0x168ba3u); // Actual1410AC first-person view storage owner.
        call_actual(0x168bc5u); // Actual1410C2 resets its real four-view bank.
        call_actual(0x1888a0u); // Original local input/camera storage constructor.
        call_actual(0x1eecf0u); // Literal44B1C4 player/view action-cache constructor.
        call_actual(0x2293e0u); // Literal44B590 per-view feedback request storage.
        call_actual(0x1563a0u); // Literal44B5B4 local player effect/impulse storage.
        call_actual(0x157e10u); // Literal44B3BC original director storage.
        call_actual(0x171e10u); // Actual row36 owns51DF70's arena allocation and CRC update.
        call_actual(0x228260u); // Actual row43 owns50EBF0's cleared feedback storage.
        call_actual(0x380dd0u); // Original_cinit speech-weight normalization constant.
        call_actual(0x380df0u); // Original_cinit facial-weight normalization constant.
        // Actual_cinit slot46D82C (index79) precedes381710 at46DA68
        // (index222). Publish the real copied default angle through its owner.
        call_actual(0x380450u);
        for(auto entry:{0x381710u,0x381730u,0x381750u,0x381770u})call_actual(entry);
        // Literal _cinit table46D768 constructs the static contact agent.
        call_actual(0x383130u);
        // Original _cinit2DBBAD walks this published table in order. These
        // complete callbacks populate71 AI handler masks before AI storage
        // and behavior selection consume them.
        for(std::uint32_t slot=0x46dad8u;slot<0x46dbf4u;slot+=4u)
            call_actual(word(bank,slot));
        // Original _cinit scalar callbacks precede29BE40's AI geometry tables.
        for(std::uint32_t slot=0x46dd00u;slot<0x46dd1cu;slot+=4u)
            call_actual(word(bank,slot));
        call_actual(0x13e9e0u); // Actual44B644 row53 owns cinematic interface storage.
        call_actual(0x2129d0u); // Actual row54 constructs HS syntax, object lists, threads and globals.
        call_actual(0x2035b0u); // Literal44B68C row55 constructs recorded animations.
        call_actual(native_campaign_bsp_object_state_tu15::initialize); // Actual row57 owns the last BSP ordinal.
        call_actual(0x1cfa40u); // Actual44B6F8 complete AI storage initializer.
        release_unused_loader_memory();
        detail::release_native_startup_code_pages();
        call_actual(0x137870u); // Actual44B7D0 row64 environment mixer storage constructor.
        native_campaign_save_timer_initialize_tu15(bank); // Actual44B818 row66 save timer storage.
        {
            if(cache.is_mcc()) {
                // Converted metadata has its own real native allocation.
                // The original physical arena and its resource-cache requests
                // retain their existing owners and exact source procedures.
                // Serialized pointers remain logical32 tokens; the bank owns
                // the host64 backing and includes it in normal checkpoints.
                constexpr std::uint32_t native_base=0x90000000u,native_budget=0x60000000u;
                auto prepared=resources.take_mcc_world_metadata(native_base,native_budget);
                if(!prepared)prepared=take_prepared_mcc_world_metadata(cache,native_base,native_budget);
                if(prepared) {
                    canonical_cache.emplace(std::move(prepared->delivery));
                    sound_runtime_plan.emplace(std::move(prepared->sound));
                    sound_timing_plan.emplace(std::move(prepared->timing));
                } else {
                  canonical_cache.emplace(MccRuntimeCacheDelivery::plan(cache,native_base,native_budget,
                    [this](MccSoundRuntimePlan &&plan){
                        if(sound_runtime_plan)throw FormatError("MCC native delivery produced duplicate sound plans");
                        sound_runtime_plan.emplace(std::move(plan));
                    }));
                if(!sound_runtime_plan)throw FormatError("MCC native delivery lost its sound ownership plan");
                sound_timing_plan.emplace(build_mcc_sound_timing_reference(cache,*sound_runtime_plan,
                    [this](auto address,auto bytes){return canonical_cache->runtime_address(address,bytes);}));
                }
                if(!sound_runtime_plan||canonical_cache->original_sound_owner()!=sound_runtime_plan->original)
                    throw FormatError("Canonical sound metadata lost its complete original resource owner");
                resources.require_sound_plan(*sound_runtime_plan);
                // Strict complete-schema publication precedes every source
                // tag consumer. The unchanged vanilla index/binders own the
                // converted definitions after this native I/O boundary.
                auto tags=canonical_cache->tag_image();
                const auto* scenario=cache.find_tag(cache.scenario_tag(),tag_groups::scenario);
                if(!scenario)throw FormatError("Canonical MCC script conversion lost its scenario");
                const Bytes root(cache.read_tag_bytes(scenario->address,0x240));
                const auto script_block=[&](unsigned at,std::size_t stride) {
                    const auto count=root.u32(at);
                    if(!count)return std::span<const std::byte>{};
                    if(count>0x10000u)throw FormatError("MCC script bank exceeds its serialized datum space");
                    return cache.read_tag_bytes(root.u32(at+4u),std::size_t(count)*stride);
                };
                // Strings have byte offsets, independently of syntax's
                // serialized16-bit datum indices.
                const auto strings=root.u32(0x1b0)?cache.read_tag_bytes(root.u32(0x1b4),root.u32(0x1b0)):
                    std::span<const std::byte>{};
                const auto syntax=project_mcc_script_layout(cache,script_block(0x238,20),
                    strings,script_block(0x1b8,0x28),{true});
                mcc_script_profile.emplace(syntax,strings,true);
                MccScriptLayout unowned;
                for(const auto& requirement:syntax.requirements)
                    if(!mcc_script_profile->owns(requirement))unowned.requirements.push_back(requirement);
                unowned.require_native_ready();
                if(!syntax.nodes.empty()) {
                    const auto target=canonical_cache->runtime_address(root.u32(0x23c),syntax.nodes.size());
                    const auto region=std::ranges::find_if(tags.regions,[&](const auto& allocation) {
                        return target>=allocation.address &&
                            std::uint64_t(target)-allocation.address+syntax.nodes.size()<=allocation.bytes.size();
                    });
                    if(region==tags.regions.end())throw FormatError("Converted MCC syntax has no owned native backing");
                    std::copy(syntax.nodes.begin(),syntax.nodes.end(),
                        region->bytes.begin()+std::ptrdiff_t(target-region->address));
                }
                bsp=canonical_cache->bsp_image(selected);
                // Original11EF70/11F170 protects individual converted tag
                // ranges through MmSetAddressProtect. This native allocation
                // must belong to the same real page/protection/checkpoint
                // owner; a plain mounted byte vector cannot honor that ABI.
                const auto pages=(std::uint64_t(tags.reservation_bytes)+0xfffu)&~std::uint64_t(0xfffu);
                const auto physical_base=native_base&0x7fffffffu;
                if(!pages || physical_base+pages>0x80000000ull || !arena ||
                    arena->allocate_native_pages({tags.reservation_bytes,physical_base,
                        std::uint32_t(physical_base+pages-1u),0x1000u,4u})!=native_base)
                    throw FormatError("Converted MCC metadata requires its exact native page allocation");
                source_bind_runtime_cache_tags_tu15(bank,tags,native_cache_range(),
                    [this,&tags](const auto& stream,std::uint32_t base) {
                        return load_prepared_tag_file(stream,{base,tags.reservation_bytes});
                    });
            } else {
                const auto tags=cache.view_source_runtime_cache_tags();
                reserve_map_pages(tags);
                source_bind_runtime_cache_tags_tu15(bank,tags);
                detail::release_delivered_cache_source_pages(tags);
            }
        } // The independent source bank owns its bytes before definition fixups.
        source_bind_runtime_cache_sound_gestalt_tu15(bank);
        // Original1918D9 prepares every resident collision, biped, creature,
        // physical model and vehicle definition. In particular11F02A passes
        // zero to1F2C70, resolving serialized shape references before birth.
        call_actual(0x11ef70u);
        if(canonical_cache) {
            // Native English is language0. Actual191A50 selects this matg
            // row and calls whole1A9DF0 before gameplay. Its original physical
            // allocations, two actual file reads and final readiness store
            // own publication; serialized offsets are not runtime pointers.
            const auto locale=word(bank,0x4ecc1cu)+0x188u;
            if(std::to_integer<unsigned>(bank.view(locale+0x18u,1)[0]))
                throw FormatError("Native MCC locale was already marked loaded before its resource owner");
            load_prepared_cache_locale(locale);
        }
        for(const auto&tag:cache.select_tags({.group=tag_groups::biped}))bipeds.emplace(tag.datum,runtime_tag_address(tag));
        if(!load_selected_cache_bsp(true))throw FormatError("TU1.5 source BSP publication failed");
        // Original11EA1D/11EA20 prepares the selected BSP's instanced
        // collision MOPP shapes after resource publication and before binding.
        // Their serialized vtables are not covered by the resident tag pass.
        a=frame({});a.gp[0]=bsp.bsp;run_actual(0x171120u,a);
        source_bind_runtime_cache_bsp_tu15(bank,bsp);
        // Actual44B7BC is the BSP-load slot (constructor+10), not a
        // substituted all-visible mask. Complete2190C0 owns initialization,
        // existing object associations and authored noncollidable exclusions.
        update_native_bsp_object_associations(NativeTu15BspObjectAssociationPhase::load);
        call_actual(0x213260u); // Actual44B52C new-map availability reset.
        call_actual(0x10e410u);
        call_actual(0x178ab0u);
        call_actual(0x1cb200u);
        call_actual(0x14e0b0u);
        call_actual(0x125eb0u); // Actual191A57 cache activation/reset.
        call_actual(0x130600u); // Actual191A89 model-resource activation/reset.
        // Complete renderer new-map callback publishes4922A0 from the
        // resident matg Rasterizer Data block.4BCC0's camouflage admission
        // consumes that actual pointer; cold loader backing is not publication.
        call_actual(0x22570u);
        call_actual(0x1f4760u); // Actual44B310 resets scenario kill-volume state.
        call_actual(0x118430u); // Actual473A04 activates/resets antenna storage.
        call_actual(0x180170u); // Actual44B40C activates/resets the decal pool and per-cluster links.
        call_actual(0x17e700u); // Actual44B454 effect-instance/location new-map reset.
        call_actual(0x186d30u); // Actual44B3A0 activates breakable-surface effect storage.
        call_actual(0x2b520u); // Actual44B358 activates/resets cached render states.
        call_actual(0x1976feu); // Actual1410B8 resets HUD storage and selects the resident authored HUD globals.
        install_sound_timing();
        call_actual(0x1378c0u); // Actual44B7D8 row64 new-map environment mixer reset.
        native_campaign_save_timer_new_map_tu15(bank); // Actual44B820 row66 save timer reset.
    }
    void initialize_object_looping_sound_storage() {
        // Literal18B660..18B71C storage prefix. The original2279E0 audio
        // volume/reset and18BB50 profile consumers are separate native audio
        // composition; neither is replaced with a fabricated callee result.
        const auto pool=word(bank,0x4f9b5cu),state=word(bank,0x4f9b58u);
        if(!pool || !state)throw FormatError("TU1.5 looping-sound storage constructor failed");
        const std::array active{std::byte{1}};bank.write(pool+0x29u,active);
        auto a=frame({});a.gp[6]=pool;run_actual(0x16e600u,a);
        for(unsigned i=0;i<8;++i)put(bank,state+i*4u,0xffffffffu);
        put(bank,state+0x20u,0);put(bank,state+0x24u,0);
        for(unsigned i=0;i<0x40;++i)put(bank,state+0x28u+i*4u,0);
        for(unsigned i=0;i<0x40;++i)put(bank,state+0x128u+i*4u,0xffffffffu);
        const auto one=word(bank,0x46a0d0u);
        for(auto offset:{0x228u,0x22cu,0x230u,0x234u})put(bank,state+offset,one);
        put(bank,state+0x238u,0x1f40u);put(bank,state+0x23cu,0);
    }
    void initialize_sound_storage() {
        // Actual12008..12025 supplies this static arena through VirtualAlloc.
        // The native resource owner reserves/commits real zero-filled pages;
        // it does not claim the Xbox kernel's failure-register behavior.
        if(word(bank,0x51db00u) || word(bank,0x4f2c50u))
            throw FormatError("TU1.5 sound storage is already constructed");
        const auto reserved=virtual_memory.allocate({0,0,0x23000u,0x2000u,4u});
        const auto committed=virtual_memory.allocate({reserved.base,0,0x23000u,0x1000u,4u});
        if(reserved.status || committed.status || !committed.base)
            throw FormatError("TU1.5 sound static arena has no native backing");
        put(bank,0x51db00u,committed.base);put(bank,0x51db04u,0);
        const auto allocate=[&](std::uint32_t size) {
            const auto base=word(bank,0x51db00u),cursor=word(bank,0x51db04u);
            const auto address=(std::uint64_t(base)+cursor+3u)&~std::uint64_t(3u);
            const auto end=address+size;
            if(end<std::uint64_t(base) || end-base>0x23000u)
                throw FormatError("TU1.5 sound static arena request exceeds its original backing");
            bank.mutable_view(std::uint32_t(address),size);
            const auto increment=std::uint32_t(end-base)-cursor;
            put(bank,0x51db04u,std::uint32_t(end-base));put(bank,parameters+0x100u,increment);
            const std::array args{0x51db08u};auto a=frame(args);
            a.gp[0]=parameters+0x100u;a.gp[7]=4u;run_actual(0x166a80u,a);
            return std::uint32_t(address);
        };
        // Literal127EF1..12804B storage prefix. The subsequent224EC0 Xbox
        // DirectSound activation belongs to the separate audio device owner.
        // Its unactivated flags remain the constructor's actual zero bytes.
        const auto state=allocate(0x20cu);
        for(unsigned i=0;i<0x83;++i)put(bank,state+i*4u,0);
        put(bank,0x4f2c50u,state);bank.mutable_view(state+0x79u,1)[0]=std::byte{1};
        call_actual(0x21efe0u);
        put(bank,state+0x1b0u,0xffffffffu);put(bank,state+0x1b4u,0);
        put(bank,state+0x1b8u,word(bank,0x44923cu));put(bank,state+0x1ccu,0xffffffffu);
        put(bank,state+0x1d0u,0);put(bank,state+0x1d4u,0);
        const std::array pool_args{0x45f1f8u,0xbcu};auto a=frame(pool_args);a.gp[0]=0x180u;
        run_actual(0x11f5e0u,a);const auto sources=a.gp[0];
        put(bank,0x4f2c4cu,sources);const auto slots=allocate(0x1200u);put(bank,0x4f2c48u,slots);
        if(!sources)throw FormatError("TU1.5 sound source storage construction failed");
        bank.mutable_view(sources+0x29u,1)[0]=std::byte{1};
        a=frame({});a.gp[6]=sources;run_actual(0x16e600u,a);
        for(unsigned i=0;i<0x480;++i)put(bank,slots+i*4u,0);
        for(const auto entry:{0x220550u,0x220ad0u,0x223ea0u})
            if(!(call_actual(entry)&255u))throw FormatError("TU1.5 sound pool construction failed");
        // Original128039 supplies the voice-capacity configuration in EAX.
        a=frame({});a.gp[0]=0x455b20u;run_actual(0x2247b0u,a);
        if(!(a.gp[0]&255u))throw FormatError("TU1.5 sound voice storage construction failed");
    }
    std::uint32_t runtime_tag_address(const Tag& tag) const {
        return canonical_cache?canonical_cache->runtime_address(tag.address,tag.size):tag.address;
    }
    SourceRuntimeCacheBspImage cache_bsp_image(std::size_t selected) const {
        return canonical_cache?canonical_cache->bsp_image(selected):cache_owner.load_source_runtime_cache_bsp_image(selected);
    }
    SourceRuntimeNativeCacheRange native_cache_range() const {
        if(!canonical_cache)throw FormatError("Native cache allocation requires a canonical delivery owner");
        const auto bytes=canonical_cache->reservation_bytes();
        return {bank.native_address(canonical_cache->index().region.address,bytes),bytes};
    }
    bool prepared_tag_uses_unsigned_path(std::uint32_t path) {
#if defined(HALO2_RELOCATED_TAG_CACHE_REFERENCES)
        if(!bank.try_read_view(0x453c28u,0xe38u) || !bank.try_read_view(0x47c730u,0x3cu))return false;
        auto abi=frame(std::array{path});
        native_campaign_map_recovery_tu15_run(bank,0x21b7b0u,abi,fp,services(),{});
        if(abi.gp[0]&0xffu)return false;
        abi=frame({});
        abi.gp[7]=path;
        native_campaign_map_recovery_tu15_run(bank,0x21b8e0u,abi,fp,services(),{});
        return (abi.gp[0]&0xffu)==1u;
#else
        (void)path;
        return false;
#endif
    }
    struct PreparedCacheRegistry {
        static constexpr std::uint32_t selected_handle=0xf6800001u;
        static constexpr std::uint32_t registry=0x566ad8u, record_bytes=0x804u, selected_ordinal=0x569af0u;
        SourceRuntimeMemory &bank;
        const std::uint32_t slot, address, handle;
        std::span<std::byte> record, selected;
        std::array<std::byte,record_bytes> previous_record{};
        std::array<std::byte,4> previous_selected{};

        static std::uint32_t file_slot(SourceRuntimeMemory &bank, std::optional<std::uint32_t> fixed) {
            constexpr auto count=native_campaign_cache_registry_lookup_tu15::slot_count;
            if(fixed && *fixed>=3u)throw FormatError("Shared cache requires a fixed registry slot");
            const auto incoming_handle=fixed?selected_handle+1u+*fixed:selected_handle;
            auto slot=count;
            for(std::uint32_t i=0;i<count;++i) {
                const auto address=registry+i*record_bytes;
                const auto registered=word(bank,address);
                if(registered==incoming_handle)throw FormatError("Prepared cache file handle is already registered");
                // The three shared-file selectors have fixed slots.
                if(i>=3u && slot==count && (registered==0u || registered==0xffffffffu) &&
                    !word(bank,address+0x24u,1))slot=i;
            }
            if(!fixed && slot==count)throw FormatError("No native cache registry slot for prepared file");
            return fixed.value_or(slot);
        }

        explicit PreparedCacheRegistry(SourceRuntimeMemory &memory, std::optional<std::uint32_t> fixed={})
            : bank(memory),slot(file_slot(bank,fixed)),address(registry+slot*record_bytes),
              handle(fixed?selected_handle+1u+slot:selected_handle),
              record(bank.mutable_view(address,record_bytes)),selected(bank.mutable_view(selected_ordinal,4)) {
            std::ranges::copy(record,previous_record.begin());
            std::ranges::copy(selected,previous_selected.begin());
        }
        void bind(const SourceRuntimePreparedCacheTagFile::Header &header) {
            bank.write(address+4u,header);
            put(bank,address,handle);
        }
        void select() { put(bank,selected_ordinal,slot); }
        ~PreparedCacheRegistry() {
            std::ranges::copy(previous_selected,selected.begin());
            std::ranges::copy(previous_record,record.begin());
        }
    };

    struct PreparedCacheReadScope {
        Impl &world;
        NativeCampaignPreparedCacheQueueTu15 queue;
        PreparedCacheReadScope(Impl &owner, SourceRuntimePreparedCacheTagFile &file, const PreparedCacheRegistry &registry,
            std::span<const SourceRuntimePreparedCacheTagStream::Section> sections,SourcePhysicsWorldRuntimeAbi &startup)
            : world(owner),queue(owner.bank,file,registry.handle,registry.slot,startup,fp) {
            world.prepared_cache_reads=sections;
            world.prepared_cache_queue=&queue;
        }
        PreparedCacheReadScope(Impl &owner, std::span<const NativeCampaignPreparedCacheFileTu15> files,
            std::uint32_t active_slot,std::span<const PreparedLocaleSection> sections,
            SourcePhysicsWorldRuntimeAbi &startup)
            : world(owner),queue(owner.bank,files,active_slot,startup,fp) {
            world.prepared_locale_sections=sections;
            world.prepared_cache_queue=&queue;
        }
        ~PreparedCacheReadScope() {
            world.prepared_cache_queue=nullptr;
            world.prepared_cache_reads={};
            world.prepared_locale_sections={};
        }
    };

    void load_prepared_cache_locale(std::uint32_t locale) {
        if(!prepared_cache_header || prepared_cache_queue)
            throw FormatError("Prepared locale requires its admitted cache file");
        // The two high bits select the active map, mainmenu, shared, or campaign shared.
        constexpr std::array shared_slots{2u,0u,1u};
        constexpr std::array<std::string_view,3> shared_names{"mainmenu","shared","single_player_shared"};
        std::array<std::vector<std::byte>,2> bytes;
        std::array<PreparedLocaleSection,2> sections{};
        std::array<std::array<SourceRuntimePreparedCacheTagFile::ResourceRange,2>,4> ranges{};
        std::array<bool,4> used{};
        const auto descriptor=Bytes(bank.view(locale,0x1cu));
        const std::array logical{std::uint64_t(descriptor.u32(8u))*8u,std::uint64_t(descriptor.u32(0xcu))};
        for(std::size_t i=0;i<sections.size();++i) {
            if(logical[i]>UINT32_MAX-511u)throw FormatError("Prepared locale exceeds its cache-sector extent");
            auto &section=sections[i];
            section.encoded_offset=descriptor.u32(0x10u+4u*i);
            section.transfer_bytes=std::uint32_t((logical[i]+511u)&~511ull);
            const auto selector=section.encoded_offset>>30u;
            if(section.transfer_bytes)bytes[i]=cache_owner.load_source_runtime_resource(section.encoded_offset,section.transfer_bytes);
            ranges[selector][i]={section.encoded_offset&0x3fffffffu,bytes[i]};
            used[selector]=true;
        }

        PreparedCacheRegistry active(bank);
        std::array<std::optional<PreparedCacheRegistry>,3> shared;
        std::array<std::optional<SourceRuntimePreparedCacheTagFile>,4> files;
        std::array<NativeCampaignPreparedCacheFileTu15,4> bindings{};
        std::size_t count=0;
        if(!used[0])active.bind(*prepared_cache_header);
        for(std::uint32_t selector=0;selector<used.size();++selector) {
            if(!used[selector])continue;
            auto *registry=&active;
            auto header=*prepared_cache_header;
            if(selector) {
                const auto index=selector-1u;
                registry=&shared[index].emplace(bank,shared_slots[index]);
                // These records describe resource-only files. The existing
                // Cache owner supplied bytes from the matching shared asset.
                header={};
                const auto stamp=[&](std::size_t offset,std::uint32_t value) {
                    for(unsigned i=0;i<4;++i)header[offset+i]=std::byte(value>>(i*8));
                };
                stamp(0,0x68656164u);stamp(4,8u);stamp(0x7fcu,0x666f6f74u);
                const auto name=shared_names[index];
                const auto path=std::string(name)+".map";
                std::ranges::copy(std::as_bytes(std::span(path)),header.begin()+0x20u);
                std::ranges::copy(std::as_bytes(std::span(name)),header.begin()+0x198u);
            }
            auto &file=files[selector].emplace(header,ranges[selector]);
            registry->bind(file.header());
            bindings[count++]={&file,registry->handle,registry->slot};
            for(auto &section:sections)
                if(section.encoded_offset>>30u==selector)section.handle=registry->handle;
        }
        active.select();
        auto startup=frame({});
        PreparedCacheReadScope read(*this,std::span(bindings).first(count),active.slot,sections,startup);
        auto abi=frame({});
        abi.gp[7]=locale;
        run_actual(0x1a9df0u,abi);
        read.queue.finish(sections.size());
    }

    template<class Load>
    bool with_selected_bsp_file(Load load) {
        if(!canonical_cache)return load();
        if(!prepared_cache_header || prepared_cache_queue)
            throw FormatError("Prepared BSP requires its admitted cache file");
        SourceRuntimePreparedCacheTagFile file(bsp,*prepared_cache_header);
        const auto logical=std::uint32_t(bsp.region.bytes.size());
        const std::array sections{SourceRuntimePreparedCacheTagStream::Section{
            bsp.file_offset,bsp.region.address,logical,(logical+511u)&~511u}};
        PreparedCacheRegistry registry(bank);
        registry.bind(file.header());
        registry.select();
        auto startup=frame({});
        PreparedCacheReadScope read(*this,file,registry,sections,startup);
        const auto loaded=load();
        read.queue.finish(sections.size());
        return loaded;
    }
    bool load_selected_cache_bsp(bool initial=false) {
        return with_selected_bsp_file([&] {
            auto abi=frame({});
            abi.gp[0]=bsp.mapping;
            if(initial)native_campaign_map_recovery_tu15_run(bank,0x1255c0u,abi,fp,services(),{});
            else run_actual(0x1255c0u,abi);
            return (abi.gp[0]&255u)!=0u;
        });
    }

    SourceRuntimePreparedCacheTagPublication load_prepared_tag_file(
        const SourceRuntimePreparedCacheTagStream& stream,NativeCampaignPreparedCacheReservationTu15 reservation) {
        if(prepared_cache_queue || nested_caller_frame)throw FormatError("Nested prepared tag file");

        const auto map_file=cache_owner.name()+".map";
        const auto& scenario=cache_owner.scenario();
        if(map_file.size()>=0x100u || scenario.empty() || scenario.size()>=0x100u)
            throw FormatError("Prepared cache path exceeds the source frame");
        auto path_abi=frame({});
        const auto input=path_abi.gp[4]+4u;
        const auto normalized=input+0x100u;
        const auto authored=normalized+0x100u;
        bank.validate_mutable_view(input,0x300u);
        bank.write(input,std::as_bytes(std::span(map_file.c_str(),map_file.size()+1u)));
        bank.write(authored,std::as_bytes(std::span(scenario.c_str(),scenario.size()+1u)));
        path_abi.gp[7]=input;
        path_abi.gp[3]=normalized;
        native_campaign_map_recovery_tu15_run(bank,0x1a51d0u,path_abi,fp,services(),{});
        const auto path=bank.view(normalized,0x100u);
        const auto end=std::ranges::find(path,std::byte{});
        const auto header=stream.registry_header(
            {reinterpret_cast<const char*>(path.data()),std::size_t(end-path.begin())},
            cache_owner.name(),scenario,cache_owner.load_source_geometry_scenario_type());

        SourceRuntimePreparedCacheTagFile file(stream,header);
        PreparedCacheRegistry registry(bank);
        registry.bind(header);
        auto lookup_abi=frame({});
        lookup_abi.gp[0]=input;
        native_campaign_map_recovery_tu15_run(bank,0x1a4e80u,lookup_abi,fp,services(),{});
        if(lookup_abi.gp[0]!=registry.slot)throw FormatError("Native cache registry selected a different tag file");
        auto startup=frame({});
        PreparedCacheReadScope read(*this,file,registry,stream.sections(),startup);

        if(prepared_tag_uses_unsigned_path(authored)) {
            auto abi=frame({});
            const auto entry_stack=abi.gp[4];
            abi.gp[0]=authored;
            native_campaign_activate_prepared_cache_tags_tu15(bank,reservation,abi,fp,services(),{});
            if((abi.gp[0]&0xffu)!=1u || abi.gp[4]!=entry_stack+4u ||
                word(bank,PreparedCacheRegistry::selected_ordinal)!=registry.slot || word(bank,0x55658cu)!=reservation.address ||
                word(bank,0x556588u,1)!=1u)
                throw FormatError("Native unsigned cache activation did not publish its prepared reservation");
            read.queue.finish(stream.sections().size());
            prepared_cache_header=header;
            return SourceRuntimePreparedCacheTagPublication::activated;
        }
        registry.select();
        for(const auto &section:stream.sections()) {
            const std::array args{0xffffffffu,section.offset};
            auto abi=frame(args);
            const auto entry_stack=abi.gp[4];
            abi.gp[2]=section.address;
            abi.gp[6]=section.transfer_bytes;
            native_campaign_map_recovery_tu15_run(bank,0x125870u,abi,fp,services(),{});
            if((abi.gp[0]&0xffu)!=1u || abi.gp[4]!=entry_stack+12u)
                throw FormatError("Native blocking read did not complete its prepared cache sector transfer");
        }
        read.queue.finish(stream.sections().size());
        put(bank,0x55658cu,reservation.address);
        prepared_cache_header=header;
        return SourceRuntimePreparedCacheTagPublication::transferred;
    }
    template<class Image>void reserve_map_pages(const Image &tags) {
        // Original125354..1253A2 reserves the owning delivery's extent from
        // the selected physical lower bound before tag publication. Xbox
        // delivery supplies header+1C. Native MCC metadata uses its separate
        // owned allocation instead of entering this physical-only path.
        // Omitting this reservation lets12ECF0 give map pages to textures.
        const auto requested=tags.reservation_bytes,selected=word(bank,0x4f2cf0u);
        if(!requested || requested>0xfffff000u || selected>=5)
            throw FormatError("Native physical map reservation requires a valid owned extent");
        const auto slot=0x4f2cfcu+selected*4u;
        const auto lower=word(bank,slot),upper=word(bank,0x4f2d10u+selected*4u);
        const auto bytes=(requested+0xfffu)&0xfffff000u;
        if(!lower || lower>=0x80000000u || bytes>0x7fffffffu-lower || lower+bytes>upper ||
            tags.index!=(lower|0x80000000u))
            throw FormatError("Native map does not fit its original selected physical reservation");
        for(const auto &region:tags.regions)
            if(region.address<tags.index || std::uint64_t(region.address)+region.bytes.size()>
                std::uint64_t(tags.index)+bytes)
                throw FormatError("Native map payload escapes its owned physical reservation");
        // Preserve original12538A's allocator store before12539D protection.
        put(bank,slot,lower+bytes);
        arena->protect_pages(tags.index,bytes,4u);
        put(bank,0x55658cu,tags.index); // Actual1253AB publishes the reserved cache base.
    }
    void initialize_game_storage() {
        // Actual13A708..13A756: native subsystem composition owns the later
        // 68 startup callbacks. Preserve this source storage prefix, including
        // the source CRC and null selected-BSP short, without publishing ready.
        const auto base=word(bank,0x4f2950u),cursor=word(bank,0x4f2954u);
        const auto game=base+cursor;
        if(!base || game<base || cursor>0xffffffffu-0x1200u)
            throw FormatError("TU1.5 game-options source arena allocation wraps");
        bank.mutable_view(game,0x1200);
        put(bank,0x4f2954u,cursor+0x1200u);
        put(bank,parameters+0x100u,0x1200u);
        const std::array checksum_args{0x4f295cu};
        auto a=frame(checksum_args);a.gp[0]=parameters+0x100u;a.gp[7]=4u;
        source_run_physics_game_arena_runtime(bank,0x1656a0u,a,image,fp,services());
        for(unsigned i=0;i<0x480;++i)put(bank,game+i*4u,0);
        put(bank,0x4f3218u,game);
        const std::array none{std::byte{0xff},std::byte{0xff}};bank.write(game+2u,none);
    }
    // HALO2_REFERENCE_LOCK_SERVICES=1 builds a fresh instance per call, as before.
    const PhysicsPlatformLockServices &lock_services() {
        static const bool reference=[]{const auto *p=std::getenv("HALO2_REFERENCE_LOCK_SERVICES");return p && *p;}();
        if(reference){thread_local std::optional<PhysicsPlatformLockServices> fresh;fresh.emplace(build_lock_services());return *fresh;}
        std::call_once(lock_services_once,[this]{lock_services_cached.emplace(build_lock_services());});
        return *lock_services_cached;
    }
    PhysicsPlatformLockServices build_lock_services() {
        const auto event=[this](std::uint32_t p) {
            std::lock_guard guard(mutex);
            const auto at=lock_events.find(p);if(at!=lock_events.end())return at->second;
            if(body_pose_publication_active)throw FormatError("Body pose completion cannot create a synchronization owner");
            const auto created=event_services.create_semaphore(0,1);
            if(created.error)throw std::system_error(created.error);
            lock_events.emplace(p,created.handle);return created.handle;
        };
        return {
            [this] {
                std::lock_guard guard(mutex);const auto id=std::this_thread::get_id();
                const auto at=thread_ids.find(id);if(at!=thread_ids.end())return at->second;
                if(body_pose_publication_active)throw FormatError("Body pose completion requires its existing native executor identity");
                if(next_thread_token>UINT32_MAX)throw FormatError("TU1.5 native thread-token namespace exhausted");
                const auto token=std::uint32_t(next_thread_token);thread_ids.emplace(id,token);++next_thread_token;return token;
            },
            [this,event](auto p) {
                if(body_pose_publication_active)throw FormatError("Body pose completion cannot wait on a synchronization owner");
                acquire_native_synchronization(event_services,event(p),0xffffffffu,{},5);},
            [this,event](auto p) {
                if(body_pose_publication_active)throw FormatError("Body pose completion cannot signal a synchronization owner");
                const auto r=event_services.release_semaphore(event(p),1);
                if(r.error)throw std::system_error(r.error);
            }
        };
    }
    struct WorldRequiredOwner {
        Impl*const world;
        void operator()(SourcePhysicsContactMemory&memory,const SourcePhysicsContactRuntimeCall&call,
            SourcePhysicsContactRuntimeAbi&abi,const SourcePhysicsContactRecordObserver&observe)const{
            world->required(memory,call,abi,observe);
        }
        static bool matches(const SourcePhysicsContactRuntimeServices::RequiredOwner&callback,const void*owner)noexcept{
            const auto*body=callback.target<WorldRequiredOwner>();
            return body&&body->world==owner&&std::this_thread::get_id()==body->world->main_thread&&
                !body->world->first_person_phase_active&&!body->world->weapon_effect_phase_active;
        }
    };
    static const char *instruction_census_path() {
        static const char *path=[]{const auto *e=std::getenv("HALO2_INSTRUCTION_CENSUS");return e && *e?e:nullptr;}();
        return path;
    }
    SourcePhysicsWorldRuntimeServices build_services() {
        SourcePhysicsWorldRuntimeServices s;
        static constexpr std::array<std::uint32_t,3> instruction_service_sites{
            0x38846eu,0x21f590u,0x33b595u};
        s.instruction=[this](auto p) {
            // HALO2_INSTRUCTION_CENSUS=<file>: count main-thread instruction
            // observations by source PC and write "pc count" lines at exit.
            // Diagnostic only; complete delivery needs
            // HALO2_REFERENCE_INSTRUCTION_CALLBACKS=1 (the literal cursor
            // otherwise stores the PC without calling this callback).
            if(instruction_census_path() && std::this_thread::get_id()==main_thread) {
                struct Census {
                    std::vector<std::uint32_t> counts=std::vector<std::uint32_t>(0x400000u);
                    ~Census() {
                        if(auto *out=std::fopen(instruction_census_path(),"w")) {
                            for(std::size_t pc=0;pc<counts.size();++pc)if(counts[pc])std::fprintf(out,"%zx %u\n",pc,counts[pc]);
                            std::fclose(out);
                        }
                    }
                };
                static Census census;
                if(p<census.counts.size())++census.counts[p];
            }
            //38846E publishes work for the actual GP and then polls its
            // request word. This graph has no native GP request owner yet;
            // stop before publishing work which no processor can consume.
            if(p==0x38846eu)throw FormatError("Original DSP image publication requires the native GP scratch/DMA execution owner");
            if(canonical_cache && p==0x21f590u && !sound_timing_active)throw FormatError("MCC duration requires authenticated resource timing admission");
            if(std::this_thread::get_id()==main_thread) {
                last_instruction=p;
                if(first_person_phase_active)first_person_phase_trace.push_back(p);
                if(weapon_effect_phase_active)weapon_effect_phase_trace.push_back(p);
            }

            if(p==0x33b595u) {
                if(execution_inputs)execution_inputs->require_executor();
                put(bank,native_tick_count,std::uint32_t(source_execution_input(bank,SourceExecutionInputKind::Milliseconds,0,
                    [this]{return cache_samples.sample([this]{
                        return std::uint32_t(clocks->milliseconds()+tick_adjustment);
                    });} )));
            }
        };
        // The environment is fixed for the process; read these switches once.
        static const bool full_instruction_callbacks=[]{
            const auto *p=std::getenv("HALO2_REFERENCE_INSTRUCTION_CALLBACKS");return p && *p;}();
        static const bool generic_instruction_search=[]{
            const auto *p=std::getenv("HALO2_REFERENCE_LITERAL_INSTRUCTIONS");return p && *p;}();
        if(!full_instruction_callbacks)
            s.instruction_cursor={&last_instruction,&first_person_phase_active,
                &weapon_effect_phase_active,instruction_service_sites,main_thread,&s.instruction.target_type()};
        s.instruction_cursor.literal_service_sites=!generic_instruction_search;
        static const bool reference_ai_workspace_clear=[] {
            const auto *p=std::getenv("HALO2_REFERENCE_CAMPAIGN_AI_WORKSPACE_CLEAR");return p && *p;
        }();
        static const bool reference_ai_path_hash_clear=[] {
            const auto *p=std::getenv("HALO2_REFERENCE_CAMPAIGN_AI_PATH_HASH_CLEAR");return p && *p;
        }();
        if((!reference_ai_workspace_clear || !reference_ai_path_hash_clear) &&
           !full_instruction_callbacks && !generic_instruction_search)
            s.clear_ai_search_workspace=[this](const auto &active,auto &memory,std::uint32_t pc,std::uint32_t workspace) {
                using namespace native_campaign_ai_workspace_clear;
                if(&memory!=&bank || std::this_thread::get_id()!=main_thread || &active!=&services() ||
                   last_instruction!=pc || first_person_phase_active || weapon_effect_phase_active ||
                   execution_inputs || instruction_census_path())
                    return false;
                auto address=workspace;
                std::span<const std::uint32_t> words;
                if(pc==site) {
                    if(reference_ai_workspace_clear || (address&7u) ||
                       address<0x60000000u || std::uint64_t(address)+bytes>stack)
                        return false;
                    words=zero_words;
                } else if(pc==hash_site) {
                    if(reference_ai_path_hash_clear || !owns_path_hash_workspace(bank,workspace))
                        return false;
                    address+=hash_offset;
                    words=empty_hash;
                } else return false;
                if(main_receipts.anchors(address,words.size_bytes()))return false;
                // Other observers or guards retain the literal write sequence.
                const std::array<const void *,1> inert{{&main_receipts}};
                return source_runtime_try_write_words(bank,address,words,mutations.serial,inert);
            };
        static const bool reference_ai_path_edge_ring=[] {
            const auto *p=std::getenv("HALO2_REFERENCE_CAMPAIGN_AI_PATH_EDGE_RING");return p && *p;
        }();
        if(!reference_ai_path_edge_ring && !full_instruction_callbacks && !generic_instruction_search)
            s.run_ai_path_edge_ring=[this](const auto &active,auto &memory,std::uint32_t sp,
                    void *context,SourcePhysicsContactRuntimeServices::AiPathEdgeRingCallback run) {
                using namespace native_campaign_ai_path_edge_ring;
                if(&memory!=&bank || std::this_thread::get_id()!=main_thread || &active!=&services() ||
                   !active.immutable_instruction_cursor.identifies(active) ||
                   active.instruction_cursor.position!=&last_instruction ||
                   first_person_phase_active || weapon_effect_phase_active ||
                   execution_inputs || instruction_census_path() || !owns_frame(bank,sp,stack))
                    return false;
                const SourceRuntimeNativeWriteRange stores{sp+local_store_begin,workspace_bytes-local_store_begin};
                if(main_receipts.anchors(stores.address,stores.bytes))return false;
                const std::array<const void *,1> inert{{&main_receipts}};
                SourceRuntimeNativeWriteLease lease(bank,std::span(&stores,1),inert);
                if(!lease)return false;
                run(context,last_instruction);
                return true;
            };
#if defined(__i386__) || defined(__x86_64__)
        s.timestamp_counter=[this] {
            if(execution_inputs)execution_inputs->require_executor();
            const auto value=source_execution_input(bank,SourceExecutionInputKind::TimestampCounter,0,
                [this]{return clocks->cycles()+cycle_adjustment;});
            if(first_person_phase_active)first_person_phase_cpu.push_back({1,0,value});
            if(weapon_effect_phase_active)weapon_effect_phase_cpu.push_back({1,0,value});
            return value;
        };
        // Explicit host CPU estimate policy; Xbox estimate bits remain a
        // separate hardware comparison. The original Newton steps still run.
        s.reciprocal_sqrt=[this](std::uint32_t bits) {
            if(execution_inputs)execution_inputs->require_executor();
            const auto value=std::uint32_t(source_execution_input(bank,SourceExecutionInputKind::ReciprocalSquareRoot,bits,
                [bits]{return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(
                    _mm_rsqrt_ss(_mm_set_ss(std::bit_cast<float>(bits)))));}));
            if(first_person_phase_active)first_person_phase_cpu.push_back({2,bits,value});
            if(weapon_effect_phase_active)weapon_effect_phase_cpu.push_back({2,bits,value});
            return value;
        };
#endif
        // This immutable dispatcher captures only its World, never the
        // caller's Services. Descendants reacquire published services(), and the
        // audited required-entry trace scopes restore initially-false policy
        // on return/throw. Only this exact World/main-executor owner certifies
        // that contract; wrappers retain their ordinary whole-entry paths.
        s.required_owner=WorldRequiredOwner{this};
        s.required_owner_policy={&s.required_owner.target_type(),main_thread,this,&WorldRequiredOwner::matches};
        static const bool reference_normalize=[]{
            const auto *p=std::getenv("HALO2_REFERENCE_NORMALIZE_VECTOR");
            const auto *all=std::getenv("HALO2_REFERENCE_LITERAL_INSTRUCTIONS");
            const auto *light=std::getenv("HALO2_REFERENCE_FP_LIGHT_UP");
            return (p&&*p)||(all&&*all)||(light&&*light);}();
        if(!reference_normalize)s.normalize_vector_30bd0_guarded=[this](auto&m,auto vector,auto sp,const auto &observe,auto constants)
            ->std::optional<NativeTu15NormalizeOutcome> {
            if(&m!=&bank){if(normalize_vector_diagnostics)++normalize_owner_refusals;return std::nullopt;}
            const std::array<SourceRuntimeNativeWriteRange,2> ranges{{{vector,12},{sp-4u,4}}};
            // This observer only retires host camera receipts when their final
            // source anchors change. Every other callback retains literal
            // stores/fault prefixes; no access guard is invoked or bypassed.
            const std::array<const void*,1> allowed{{&main_receipts}};
            SourceRuntimeNativeWriteLease lease(bank,ranges,allowed);
            if(!lease){
                if(normalize_vector_diagnostics)++normalize_policy_refusals[std::size_t(lease.refusal())];
                return std::nullopt;
            }
            const auto result=native_tu15_normalize_vector_30bd0_resident(m,vector,observe,constants);
            put(m,sp-4u,result.magnitude_bits);return result;
        };
        if(normalize_vector_diagnostics)s.normalize_vector_30bd0_stats=&normalize_vector_stats;
        return s;
    }
    std::uint32_t retain_resource_read(NativeResourceRead read,bool body_pose_animation=false) {
        if(body_pose_publication_active && !body_pose_animation)
            throw FormatError("Body pose completion cannot retain an unrelated resource job");
        if(next_resource_read>UINT32_MAX)throw FormatError("TU1.5 native resource-read namespace exhausted");
        const auto job=std::uint32_t(next_resource_read);
        if(!resource_reads.emplace(job,read).second)throw FormatError("TU1.5 native resource-read alias reused");
        ++next_resource_read;return job;
    }
    // 130F68 publishes a completion byte only after the cache write and
    // resource job both succeed. Keep this order on both calling paths.
    std::uint32_t submit_geometry_read(std::uint32_t descriptor,std::uint32_t tracking,
        std::uint32_t encoded,std::uint32_t destination,std::uint32_t size) {
        const auto bytes=resources.load(encoded,size);
        bank.write(destination,bytes);
        const auto job=retain_resource_read({descriptor,destination,size});
        const std::array done{std::byte{1}};bank.write(tracking+2u,done);
        return job;
    }
    void capture_projectile_effect(SourceProjectileDetonationTu15& event,std::uint32_t instance) {
        const auto effect=record(word(bank,0x4f720cu),instance);
        if(!effect||word(bank,effect+4u)!=event.effect)
            throw FormatError("TU1.5 explosion creation lost its actual full effect identity");
        SourceExecutionObserverScope read_only(bank);
        const auto scalar=[&](auto p){return std::bit_cast<float>(word(bank,p));};
        event.colors={word(bank,effect+0x104u),word(bank,effect+0x108u)};
        event.controls={scalar(effect+0x6cu),scalar(effect+0x70u)};
        event.replica_render=source_effect_replica_render_tu15(bank,instance,event.effect);
        event.effect_locations=source_effect_world_locations_tu15(bank,instance,event.effect);
        if(event.effect_locations.empty())throw FormatError("Actual explosion creation has no completed source location");
        event.effect_instance=instance;
    }
    template<class Run>
    SourceTeleporterEventsTu15 capture_teleporters(Run&& run,bool include_notices,bool rebase_input=false) {
        if(teleporter_event_capture)throw FormatError("Recursive original teleporter phase");
        std::vector<std::array<std::byte,36>> emitted;
        std::vector<std::uint32_t> blocked;
        std::vector<SourceHudMessageEvent> messages;
        struct Capture {
            Impl &owner;
            ~Capture(){owner.teleporter_event_capture=nullptr;owner.teleporter_blocked_capture=nullptr;
                owner.teleporter_notice_capture=nullptr;owner.teleporter_notice_recipient.reset();}
        } capture{*this};
        teleporter_event_capture=&emitted;
        teleporter_blocked_capture=include_notices?&blocked:nullptr;
        teleporter_notice_capture=include_notices?&messages:nullptr;
        const auto parent_stack=run();
        CallerFrame caller(*this,parent_stack);
        teleporter_event_capture=nullptr;
        teleporter_blocked_capture=nullptr;
        SourceTeleporterEventsTu15 result;
        if(include_notices)for(const auto player:blocked) {
            const auto row=record(word(bank,0x4f54f4u),player);
            if(Bytes(bank.view(row+0x28u,2)).u16(0)==0xffffu) {
                // The actual B2CD0 unit event is delivered to this native remote
                // recipient. Resolve its literal through whole1A6530 with the
                // real NONE local index.25AAF1 then leaves the host HUD bank
                // untouched; no player/view identity or lookup result is supplied.
                teleporter_notice_recipient=player;
                auto a=frame({});a.gp[0]=player;run_actual(0x1a6530u,a);
                teleporter_notice_recipient.reset();
            }
            const auto at=std::ranges::find(messages,player,&SourceHudMessageEvent::player);
            if(at==messages.end())throw FormatError("Original blocked event lost its actual localized message");
            result.notices.push_back(std::move(*at));messages.erase(at);
        }
        for(const auto &payload:emitted) {
            const Bytes event(payload);const auto player=event.u32(8);
            // These are the actual1A6BDE..1A6C07 stores, observed before the
            // unchanged1A87A0 call. No replayed event is injected into gameplay.
            if(event.u32(0)!=0 || event.u32(4)!=22 || event.u32(12)!=player ||
               event.u32(16)!=0xffffffffu || event.u32(20)!=0xffffffffu || event.u32(24)!=0xffffffffu)
                throw FormatError("Original teleporter activation payload differs");
            std::uint32_t selected{};
            //1A79A0 tests this event's cause-player role0, then fallback role4;
            // all other player/team comparisons above are NONE. Whole1A7A30
            // retains the actual authored recipient/admission predicates.
            for(const auto role:{0u,4u}) {
                std::array<std::uint32_t,10> arguments;arguments[0]=role;
                for(unsigned n=0;n<9;++n)arguments[n+1]=event.u32(n*4u);
                auto a=frame(arguments);a.gp[0]=player;a.gp[7]=a.gp[4]+8u;
                run_actual(0x1a7a30u,a);selected=a.gp[0];if(selected)break;
            }
            auto sound=0xffffffffu;
            if(selected) {
                // Teleporter event rows in the prepared retail maps have a
                // single immediate sound. Admit that proved native output shape
                // explicitly; alternate/queued choices keep their source owner.
                if(std::bit_cast<std::int32_t>(word(bank,selected+0xa0u))>0 ||
                   std::bit_cast<float>(word(bank,selected+0x3cu))!=0.f ||
                   (word(bank,selected+0x40u)&1u))
                    throw FormatError("Authored teleporter audio needs its alternate/delay/announcer owner");
                sound=word(bank,selected+0x48u);
                if(sound!=0xffffffffu && !cache_owner.find_tag(TagHandle{sound},TagGroup::from_string("snd!")))
                    throw FormatError("Original teleporter activation sound has no actual cache owner");
            }
            result.activations.push_back({player,sound});
        }
        if(rebase_input)for(const auto& event:result.activations) {
            const auto player=record(word(bank,0x4f54f4u),event.player);
            if(!player)throw FormatError("Completed original teleport lost its retained player");
            const auto unit=word(bank,player+0x2cu);
            if(unit==0xffffffffu)throw FormatError("Completed original teleport lost its current unit");
            reorient_player_look(event.player,unit);
        }
        return result;
    }
    // The lifted TU1.5 routine owning a sound entry: the reference the
    // native kernels are checked against (HALO2_SOUND_MANAGER_ORACLE).
    static void run_lifted_sound(SourcePhysicsContactMemory &m,std::uint32_t t,SourcePhysicsWorldRuntimeAbi &a,
        const SourcePhysicsWorldRuntimeServices &services,const SourcePhysicsContactRecordObserver &o) {
        if(t==0x1299d0u) {
            source_run_physics_live_support_tu15(m,t,a,fp,services,o);
            return;
        }
        using Run=void(*)(SourcePhysicsContactMemory&,std::uint32_t,SourcePhysicsWorldRuntimeAbi&,
            SourcePhysicsFactoryFloatingPoint,const SourcePhysicsWorldRuntimeServices&,const SourcePhysicsContactRecordObserver&);
        const std::pair<bool(*)(std::uint32_t),Run> owners[]{
            {source_sound_random_short_tu15_owns_entry,source_run_sound_random_short_tu15},
            {source_sound_random_scalar_tu15_owns_entry,source_run_sound_random_scalar_tu15},
            {source_sound_scalar_tu15_owns_entry,source_run_sound_scalar_tu15},
            {source_sound_range_selection_tu15_owns_entry,source_run_sound_range_selection_tu15},
            {source_sound_permutation_tu15_owns_entry,source_run_sound_permutation_tu15},
            {source_sound_gain_tu15_owns_entry,source_run_sound_gain_tu15},
            {source_loop_combined_publication_tu15_owns_entry,source_run_loop_combined_publication_tu15},
            {source_loop_combined_routing_tu15_owns_entry,source_run_loop_combined_routing_tu15},
            {source_sound_properties_tu15_owns_entry,source_run_sound_properties_tu15},
            {source_sound_listener_selection_tu15_owns_entry,source_run_sound_listener_selection_tu15},
            {source_sound_binding_tu15_owns_entry,source_run_sound_binding_tu15},
            {source_sound_cache_query_tu15_owns_entry,source_run_sound_cache_query_tu15},
            {source_sound_chunk_readiness_tu15_owns_entry,source_run_sound_chunk_readiness_tu15},
            {source_sound_startup_tu15_owns_entry,source_run_sound_startup_tu15},
            {source_sound_sdk_tu15_owns_entry,source_run_sound_sdk_tu15},
        };
        for(const auto &[owns,run]:owners)if(owns(t)){run(m,t,a,fp,services,o);return;}
        throw FormatError("Native sound kernel has no lifted reference owner");
    }
    [[noreturn]] static void require_checkpoint_dependency(const SourcePhysicsContactRuntimeCall &call) {
        std::ostringstream message;
        message<<"Native checkpoint requires the engine owner at "<<std::hex
            <<call.instruction<<" -> "<<call.target;
        throw FormatError(message.str());
    }
    SourcePhysicsWorldRuntimeServices checkpoint_storage_services() {
        auto storage=services();
        storage.required_owner=[this](auto &memory,const auto &child,auto &state,const auto &observe) {
            const bool wait=child.instruction==0x21bba9u && child.target==0x2dbf74u && !child.tail;
            const bool protect=child.instruction==0x2db4d1u && child.target==0x800000b6u && child.tail;
            if(!wait && !protect)require_checkpoint_dependency(child);
            required(memory,child,state,observe);
        };
        return storage;
    }
    static bool cinematic_clone_member_call(SourcePhysicsContactMemory &memory,
        const SourcePhysicsContactRuntimeCall &call,const SourcePhysicsWorldRuntimeAbi &abi) {
        if(call.tail)return false;
        // BAD60 and BB3E0 are shared by ordinary attachments. Verify the
        // retained return to the clone caller above their local frames.
        unsigned offset;
        switch(call.instruction) {
        case 0xb9708u:
            return call.target==0xbc380u && word(memory,abi.gp[4]+0x10u)==0x13f06au;
        case 0xbaf69u:case 0xbaf7bu:offset=0x158u;break;
        case 0xbb861u:
            if(call.target!=0xb92c0u)return false;
            offset=0x1d0u;break;
        case 0xbb894u:case 0xbb8a0u:case 0xbb8a5u:offset=0x1d0u;break;
        case 0xbb89bu:offset=0x1d8u;break;
        case 0xbb802u:case 0x1cc2b9u:case 0x1cc2c4u:case 0x1cc2c9u:offset=0x1e4u;break;
        case 0x1cc2bfu:offset=0x1e8u;break;
        default:return false;
        }
        return word(memory,abi.gp[4]+offset)==0x13f059u;
    }
    NativeTu15DrawUnitDetails draw_model_unit(SourcePhysicsContactMemory& m,std::uint32_t sp,
        const NativeTu15DrawUnitCall& input,NativeTu15PhysicsFrameFp& arithmetic,
        const SourcePhysicsContactRecordObserver& o,native_model_unit_push::ArgumentUpdates* updates) {
        auto& stats=geometry_request_stats;
        ++stats.bank_model;
        CallerFrame nested(*this,sp);
        SourcePhysicsContactRecordObserver observed;
        if(o)observed=[&](const auto& event){last_instruction=event.instruction;o(event);};
        NativeTu15DrawUnitServices calls;
        calls.lighting.request=[&](auto header,auto& state) {
            ++stats.bank_model_requests;return geometry_resource_request(3u,header,state,observed);
        };
        calls.argument_write=[&](auto pc,unsigned index,auto value) {
            last_instruction=pc;
            if(updates){updates->write(index,value);return;}
            const auto at=sp+4u+4u*index;
            std::array<std::byte,4> bytes;for(unsigned n=0;n<4;++n)bytes[n]=std::byte(value>>(8u*n));
            if(!observed){m.write(at,bytes);return;}
            SourcePhysicsContactRecordStore event{pc,at,std::vector<std::byte>(4),std::vector<std::byte>(bytes.begin(),bytes.end())};
            m.read(at,event.before);m.write(at,bytes);observed(event);
        };
        NativeTu15DrawUnitDetails result;last_instruction=0x2cbd0u;
        native_tu15_draw_unit_2cbd0(m,input,arithmetic,calls,observed,&result);
        stats.bank_model_early_refusals+=result.early_refusal;
        stats.bank_model_geometry_refusals+=result.geometry_refusal;
        stats.bank_model_rectangles+=result.rectangle;
        return result;
    }
    NativeTu15DrawUnitDetails submit_model_part(std::uint32_t sp,const NativeTu15DrawUnitCall& input,
        NativeTu15PhysicsFrameFp& arithmetic,native_model_unit_push::ArgumentUpdates& updates) {
        const auto section=input.stack[10]&31u;
        auto& stats=geometry_request_stats;
        stats.bank_model_sections+=section!=31u;
        stats.bank_model_overrides+=section!=31u && input.stack[8]!=0xffffffffu;
        ++stats.bank_model_stack_records;
        const auto result=draw_model_unit(bank,sp,input,arithmetic,{},&updates);
        stats.bank_model_units+=!result.early_refusal && !result.geometry_refusal;
        return result;
    }
    void required(SourcePhysicsContactMemory&m,const SourcePhysicsContactRuntimeCall&c,
        SourcePhysicsWorldRuntimeAbi&a,const SourcePhysicsContactRecordObserver&o) {
        const bool map_roster=c.instruction==native_campaign_map_participants_tu15::call_site &&
            c.target==native_campaign_map_participants_tu15::entry;
        const bool map_structure=c.instruction==0x191e1fu && c.target==0x11e8e0u;
        const bool map_placement=c.instruction==native_campaign_scenario_placement_tu15::call_site &&
            c.target==native_campaign_scenario_placement_tu15::entry;
        if(image==SourcePhysicsContactImage::TitleUpdate15 && (map_roster || map_structure || map_placement)) {
            require_executor();
            if(&m!=&bank || c.tail || word(m,a.gp[4])!=c.instruction+5u)
                throw FormatError("Native campaign activation lost its original map-loader frame");
            if(map_roster)native_campaign_map_participants_tu15::run(m,a,fp,services(),o);
            else if(map_structure)native_campaign_bsp_activation_tu15(m,a,fp,services(),o);
            else native_campaign_scenario_placement_tu15::run(m,a,fp,services(),o);
            return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 &&
           c.instruction==native_campaign_ai_group_orders_abi_tu15::call_site &&
           c.target==native_campaign_ai_group_orders_abi_tu15::entry) {
            require_executor();
            if(&m!=&bank || c.tail)
                throw FormatError("Native campaign orders require the active script evaluator frame");
            native_campaign_ai_group_orders_abi_tu15::run(m,a,fp,services(),o);
            return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && &m==&bank &&
           c.target==native_campaign_ai_squad_order_abi_tu15::entry) {
            require_executor();
            if(native_campaign_ai_squad_order_abi_tu15::try_run(m,c,a,fp,services(),o))return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && &m==&bank &&
           c.target==native_campaign_ai_actor_order_reset_abi_tu15::entry) {
            require_executor();
            if(native_campaign_ai_seated_animation_abi_tu15::try_run_actor_reset(m,c,a,fp,services(),o))return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && &m==&bank && cinematic_clone_member_call(m,c,a)) {
            require_executor();
            auto owners=services();
            owners.required_owner=[this](auto &memory,const auto &child,auto &state,const auto &observe) {
                if(&memory!=&bank || !cinematic_clone_member_call(memory,child,state))
                    throw FormatError("Cinematic clone requires an additional native physics provider");
                required(memory,child,state,observe);
            };
            if(c.instruction==0xbb861u) {
                if(native_campaign_clone_active_cluster_owner_tu15(m,c,a,fp,owners,o))return;
                throw FormatError("Native cinematic clone cluster activation requires its inactive biped without a physics component");
            }
            if(c.instruction==0xbb802u && c.target==0xc0f60u) {
                const auto sp=a.gp[4];
                if(sp<0x18u || a.gp[6]==0xffffffffu || a.active_mmx ||
                   word(m,sp)!=0xbb807u || word(m,sp+4u)!=a.gp[6] ||
                   word(m,sp+8u)!=0u || word(m,sp+12u)!=1u ||
                   word(m,sp+16u)!=0u || word(m,sp+20u)!=0u)
                    throw FormatError("Native cinematic clone refresh lost its original caller");
                last_instruction=c.target;
                source_run_physics_live_support_tu15(m,c.target,a,a.floating_point.value_or(fp),services(),o);
                if(a.gp[4]!=sp+24u)
                    throw FormatError("Native cinematic clone refresh returned an unbalanced frame");
                return;
            }
            if(native_campaign_clone_attachment_marker_owner_tu15(m,c,a,owners,o) ||
               native_campaign_clone_scale_zero_time_interpolation_tu15(m,c,a,fp,owners,o) ||
               native_campaign_clone_weapon_physics_owner_tu15(m,c,a,fp,owners,o) ||
               native_tu15_clone_object_physics_maintenance(m,c,a,fp,owners,o))return;
            throw FormatError("Cinematic clone requires the native owner for its original call frame");
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && &m==&bank &&
           c.instruction==native_campaign_ai_actor_tracking_cleanup_abi_tu15::call_site &&
           c.target==native_campaign_ai_actor_tracking_cleanup_abi_tu15::entry) {
            require_executor();
            if(native_campaign_ai_actor_tracking_cleanup_abi_tu15::try_run(m,c,a,fp,services(),o))return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && &m==&bank &&
           c.target==native_campaign_ai_query_cancel_abi_tu15::entry) {
            require_executor();
            if(native_campaign_ai_query_cancel_abi_tu15::try_run(m,c,a,fp,services(),o))return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 &&
           c.instruction==native_campaign_bsp_pre_switch_objects_tu15::call_site &&
           c.target==native_campaign_bsp_pre_switch_objects_tu15::entry) {
            require_executor();
            if(&m!=&bank || c.tail || word(m,a.gp[4])!=native_campaign_bsp_pre_switch_objects_tu15::continuation)
                throw FormatError("Native BSP object preparation lost its original selector frame");
            native_campaign_bsp_pre_switch_objects_tu15::run(m,a,fp,services(),o);
            return;
        }
        const bool bsp_object_query=(c.instruction==0xd7424u && c.target==0xd77a0u) ||
            (c.instruction==0xd744bu && c.target==0xd7a20u) ||
            (c.instruction==0xd7455u && c.target==0xc0b60u);
        if(image==SourcePhysicsContactImage::TitleUpdate15 && bsp_object_query) {
            require_executor();
            if(&m!=&bank)
                throw FormatError("Native BSP object queries require the active world bank");
            if(native_campaign_bsp_pre_switch_object_queries_tu15::try_run(m,c,a,fp,services(),o))return;
        }
        const bool bsp_membership=c.instruction==0xd7a59u && c.target==0xd79a0u;
        const bool bsp_retirement=c.instruction==0xd7506u && c.target==0xd77f0u;
        if(image==SourcePhysicsContactImage::TitleUpdate15 && (bsp_membership || bsp_retirement)) {
            require_executor();
            if(&m!=&bank || c.tail)
                throw FormatError("Native BSP object membership and retirement require the active call frame");
            if(bsp_membership) {
                native_campaign_bsp_object_membership_tu15::run(m,a,fp,services(),o);
                return;
            }
            if(native_campaign_bsp_object_retirement_tu15::try_run(m,c,a,fp,services(),o))return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && c.instruction==0xd796bu && c.target==0x11eba0u) {
            require_executor();
            if(&m!=&bank)throw FormatError("Native BSP trigger tests require the active world bank");
            if(native_campaign_bsp_trigger_point_tu15::try_run(m,c,a,fp,services(),o) ||
               native_campaign_bsp_trigger_named_point_tu15::try_run(m,c,a,fp,services(),o))return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && c.instruction==0x13a7bau &&
           c.target==native_campaign_bsp_object_state_tu15::reset) {
            require_executor();
            if(&m!=&bank || c.tail || word(m,a.gp[4])!=0x13a7bcu)
                throw FormatError("Native BSP object state lost its original new-map frame");
            native_campaign_bsp_object_state_tu15::run(m,c.target,a,fp,services(),o);
            return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && &m==&bank &&
           c.instruction==native_campaign_map_player_creation_tu15::call_site &&
           c.target==native_campaign_map_player_creation_tu15::entry) {
            require_executor();
            if(native_campaign_map_player_cold_roster_tu15::try_run(m,c,a,fp,services(),o))return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && &m==&bank &&
           c.instruction==native_campaign_map_local_control_tu15::call_site &&
           c.target==native_campaign_map_local_control_tu15::entry) {
            require_executor();
            if(native_campaign_map_local_control_tu15::try_run(m,c,a,fp,services(),o))return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && canonical_cache &&
           c.instruction==0x11ea14u && c.target==0x1255c0u) {
            require_executor();
            if(&m!=&bank || c.tail || word(m,a.gp[4])!=0x11ea19u ||
               a.gp[0]!=bsp.mapping || word(m,0x474c24u,2u)!=bsp.index)
                throw FormatError("Native campaign BSP loader has no matching prepared cache section");
            const CallerFrame worker_startup(*this,a.gp[4]);
            with_selected_bsp_file([&] {
                native_campaign_map_recovery_tu15_run(m,c.target,a,fp,services(),o);
                return (a.gp[0]&255u)!=0u;
            });
            return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && c.instruction==0x12dfd8u && c.target==0x12e630u) {
            require_executor();
            if(&m!=&bank || c.tail || word(m,a.gp[4])!=0x12dfddu || !word(m,0x556e00u,1u))
                throw FormatError("Native checkpoint consumer lost its pending main-loop frame");
            native_campaign_save_consume_pending_tu15(m,a,fp,services(),o);
            return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && c.target==0x126930u &&
           (c.instruction==0x12e64au || c.instruction==0x126c87u)) {
            require_executor();
            if(&m!=&bank || c.tail || word(m,a.gp[4])!=c.instruction+5u)
                throw FormatError("Native checkpoint writer lost its original caller frame");
            auto writer_services=services();
            writer_services.required_owner=[this](auto &memory,const auto &child,auto &state,const auto &observe) {
                if(child.instruction==0x126942u || (child.instruction==0x12698cu && child.target==0x21bc00u)) {
                    required(memory,child,state,observe);
                    return;
                }
                require_checkpoint_dependency(child);
            };
            native_campaign_checkpoint_writer_tu15(m,a,fp,writer_services,o);
            return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && c.instruction==0x126942u) {
            require_executor();
            constexpr std::array callbacks{
                &native_campaign_checkpoint_prepare_physics_tu15,&native_campaign_checkpoint_prepare_activity_tu15,
                &native_campaign_checkpoint_locations_tu15,&native_campaign_checkpoint_prepare_profiles_tu15};
            constexpr std::array entries{0x1cc0e0u,0x69480u,0x171e50u,0x1eeda0u};
            const auto entry=std::ranges::find(entries,c.target);
            if(entry==entries.end())
                throw FormatError("Native checkpoint preparation selected an unowned table callback");
            const auto slot=std::uint32_t(entry-entries.begin());
            const auto row=0x47a8e0u+slot*4u;
            const auto sp=a.gp[4];
            if(&m!=&bank || c.tail || a.gp[6]!=row || a.gp[7]!=4u-slot ||
                word(m,row)!=c.target || word(m,sp)!=0x126944u || word(m,sp+4u)!=0u)
                throw FormatError("Native checkpoint preparation lost its original table frame");
            if(slot==1u || slot==2u) {
                callbacks[slot](m,a,fp,services(),o);
            } else {
                auto checkpoint_services=services();
                checkpoint_services.required_owner=[](auto &,const auto &child,auto &,const auto &) {
                    require_checkpoint_dependency(child);
                };
                callbacks[slot](m,a,fp,checkpoint_services,o);
            }
            return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 &&
            c.instruction==0x171eb2u && c.target==0x11e600u) {
            require_executor();
            if(&m!=&bank || c.tail || word(m,a.gp[4])!=0x171eb7u || a.gp[6]!=a.gp[4]+0x14u)
                throw FormatError("Native checkpoint point lookup lost its original camera frame");
            native_campaign_checkpoint_point_location_tu15(m,a,fp,services(),o);
            return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && &m==&bank && c.target==0x12ef10u &&
           (c.instruction==0x12f110u || c.instruction==0x1499a3u) && word(m,0x50ebbcu)) {
            require_executor();
            if(c.tail || word(m,a.gp[4])!=c.instruction+5u)
                throw FormatError("Native checkpoint staging sweep lost its original caller frame");
            native_campaign_checkpoint_staging_sweep_tu15(m,a,fp,checkpoint_storage_services(),o);
            return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && (
            (c.instruction==0x12698cu && c.target==0x21bc00u) ||
            (c.instruction==0x21bc11u && c.target==0x21bb90u) ||
            (c.instruction==0x21bc34u && c.target==0x12ff10u) ||
            (c.instruction==0x21bc9bu && c.target==0x1aac60u) ||
            ((c.instruction==0x21bba9u || c.instruction==0x21bcc0u) && c.target==0x2dbf74u) ||
            (c.instruction==0x21bcc5u && c.target==0x128870u))) {
            require_executor();
            if(&m!=&bank || c.tail || word(m,a.gp[4])!=c.instruction+5u)
                throw FormatError("Native checkpoint file publication lost its original caller frame");
            switch(c.target) {
            case 0x21bc00u:native_campaign_checkpoint_file_publish_tu15(m,a,fp,services(),o);return;
            case 0x21bb90u:native_campaign_checkpoint_staging_release_tu15(m,a,fp,checkpoint_storage_services(),o);return;
            case 0x12ff10u:native_campaign_checkpoint_allocate_tu15(m,a,fp,checkpoint_storage_services(),o);return;
            case 0x1aac60u:
                if(!arena)throw FormatError("Native checkpoint submission requires its arena file owner");
                arena->submit_checkpoint_write_request(a,o);
                return;
            case 0x2dbf74u:native_campaign_checkpoint_worker_yield_tu15(m,a,fp,services(),o);return;
            case 0x128870u: {
                auto resources=services();
                resources.required_owner=[](auto &,const auto &child,auto &,const auto &) {
                    require_checkpoint_dependency(child);
                };
                native_campaign_checkpoint_resource_pump_tu15(m,a,fp,resources,o);
                return;
            }
            }
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && &m==&bank &&
           c.instruction==0x2dbf74u && c.target==0x800000eeu) {
            const auto sp=a.gp[4];
            const auto parent=word(m,sp+4u);
            if(parent==0x21bbaeu || parent==0x21bcc5u) {
                require_executor();
                if(c.tail || word(m,sp)!=0x2dbf7au || !arena)
                    throw FormatError("Native checkpoint worker yield lost its retained file owner");
                const bool progressed=arena->pump_checkpoint_write_pass(o);
                if(!progressed && !word(m,0x50ebc0u,1u))
                    throw FormatError("Native checkpoint wait has no pending file request or completed transfer");
                if(!source_try_kernel_yield_tu15(m,c,a))
                    throw FormatError("Native checkpoint worker lost its platform yield");
                return;
            }
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 &&
           c.instruction==0x13ab6cu && c.target==0x22ca50u) {
            require_executor();
            if(&m!=&bank || c.tail || word(m,a.gp[4])!=0x13ab71u)
                throw FormatError("Native campaign save controller lost its game tick frame");
            native_campaign_save_controller_tu15(m,a,fp,services(),o);
            return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && c.instruction==0x211c1bu && c.target==0x2b3910u &&
            a.gp[0]==585u && a.gp[2]==0x459808u) {
            require_executor();
            if(&m!=&bank || c.tail || word(m,a.gp[4])!=0x211c1eu)
                throw FormatError("Native campaign save evaluator lost its original HS dispatcher frame");
            native_campaign_hs_save_evaluator_tu15(m,a,services(),o);
            return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && c.instruction==0x2b3927u && c.target==0x211da0u) {
            require_executor();
            if(&m!=&bank || c.tail || word(m,a.gp[4])!=0x2b392cu)
                throw FormatError("Native campaign save result lost its original evaluator frame");
            native_campaign_hs_boolean_publish_tu15(m,a,services(),o);
            return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 &&
            (c.instruction==0x211c1bu || c.target==0x211da0u)) {
            for(const auto &builtin:native_campaign_hs_save_builtins_tu15) {
                const bool evaluator=c.instruction==0x211c1bu && c.target==builtin.entry;
                const bool publish=c.target==0x211da0u && c.instruction==builtin.result_call;
                if(!evaluator && !publish)continue;
                require_executor();
                if(&m!=&bank || c.tail || word(m,a.gp[4])!=(evaluator?0x211c1eu:builtin.result_call+5u))
                    throw FormatError("Native checkpoint script control lost its original call frame");
                if(evaluator)native_campaign_hs_save_control_tu15(builtin,m,a,fp,services(),o);
                else if(builtin.opcode==592u)native_campaign_hs_boolean_publish_tu15(m,a,services(),o);
                else native_campaign_hs_void_publish_tu15(m,a,services(),o);
                return;
            }
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && c.target==0x22cb90u &&
            (c.instruction==0x22cadfu || c.instruction==0x29af3bu || c.instruction==0x29b2e2u ||
             c.instruction==0x2b3918u)) {
            require_executor();
            if(&m!=&bank || c.tail || word(m,a.gp[4])!=c.instruction+5u)
                throw FormatError("Native campaign save safety lost its original caller frame");
            native_campaign_ai_save_safety_tu15(m,a,fp,services(),o);
            return;
        }
        if(c.instruction==0x22cb38u && c.target==0x22ccd0u) {
            require_executor();
            if(&m!=&bank || c.tail || word(m,a.gp[4])!=0x22cb3du)
                throw FormatError("Native campaign save heal lost its original controller frame");
            native_campaign_save_player_heal_tu15(m,a,fp,services(),o);
            return;
        }
        if(c.target==0x12e2a0u && (c.instruction==0x22cb3du || c.instruction==0x22ca90u)) {
            require_executor();
            const bool cinematic=c.instruction==0x22ca90u;
            if(&m!=&bank || c.tail!=cinematic || (!cinematic && word(m,a.gp[4])!=0x22cb42u))
                throw FormatError("Native campaign deferred save lost its original controller frame");
            native_campaign_save_pending_tu15(m,a,fp,services(),o);
            return;
        }
        if(c.target==0x1a9d90u && (c.instruction==0x12e32bu || c.instruction==0x12e6a8u)) {
            require_executor();
            const bool pending=c.instruction==0x12e32bu;
            const auto source_key=pending?0x120006a0u:0x100006a1u;
            if(&m!=&bank || c.tail || word(m,a.gp[4])!=c.instruction+5u || a.gp[7]!=source_key)
                throw FormatError("Native campaign save notice lost its original locale frame");
            std::optional<std::uint32_t> resident_key;
            if(cache_owner.is_mcc()) {
                const auto prepared_key=pending?0x120006acu:0x100006adu;
                const std::string_view name=pending?"hud_autosave_begin":"hud_autosave_end";
                if(cache_owner.string_id(prepared_key)==name)resident_key=prepared_key;
                else if(cache_owner.string_id(source_key)!=name)
                    throw FormatError("Prepared campaign save notice has no authored string ID");
            }
            native_campaign_save_notice_locale_tu15(m,a,fp,services(),o,resident_key);
            return;
        }
        if(c.instruction==0x125888u && c.target==0x1a3b70u &&
           std::this_thread::get_id()==main_thread && prepared_cache_queue) {
            const auto sp=a.gp[4];
            if(image!=SourcePhysicsContactImage::TitleUpdate15 || &m!=&bank || c.tail ||
                word(m,sp)!=0x12588du || word(m,sp+4u)!=a.gp[6] || word(m,sp+8u)!=a.gp[2] ||
                word(m,sp+12u)!=sp+32u || word(m,sp+16u)!=sp+44u ||
                word(m,sp+20u)!=2u || word(m,sp+24u)!=6u ||
                word(m,sp+40u)!=0xffffffffu || word(m,sp+44u)!=a.gp[1])
                throw FormatError("Native prepared cache read request differs from the blocking caller frame");
            native_campaign_map_recovery_tu15_run(m,c.target,a,fp,services(),o);
            return;
        }
        if(c.instruction==0x1a3bf1u && c.target==0x1aab20u &&
           std::this_thread::get_id()==main_thread && prepared_cache_queue) {
            const auto sp=a.gp[4];
            const auto transferred=sp+68u,done=sp+80u;
            const auto *locale=prepared_locale_read;
            const auto handle=locale?locale->section.handle:PreparedCacheRegistry::selected_handle;
            const auto encoded=locale?locale->section.encoded_offset:a.gp[1];
            if(image!=SourcePhysicsContactImage::TitleUpdate15 || &m!=&bank || c.tail ||
                word(m,sp)!=0x1a3bf6u || word(m,sp+4u)!=handle ||
                a.gp[6]!=handle || word(m,sp+8u)!=a.gp[0] ||
                word(m,sp+12u)!=a.gp[1] || word(m,sp+16u)!=2u || word(m,sp+20u)!=6u ||
                word(m,sp+24u)!=transferred || a.gp[3]!=done ||
                word(m,sp+36u)!=0x12588du || word(m,sp+76u)!=0xffffffffu || word(m,done)!=encoded)
                throw FormatError("Native prepared cache request differs from the selected-file frame");
            if(locale) {
                if((encoded&0x3fffffffu)!=a.gp[1] || locale->destination!=a.gp[2] ||
                    locale->section.transfer_bytes!=a.gp[0])
                    throw FormatError("Prepared locale request escaped its admitted file section");
            } else {
                const auto sections=prepared_cache_reads;
                const auto section=std::ranges::find(sections,a.gp[1],&SourceRuntimePreparedCacheTagStream::Section::offset);
                if(section==sections.end() || section->address!=a.gp[2] || section->transfer_bytes!=a.gp[0])
                    throw FormatError("Prepared blocking request escaped its admitted file section");
                bank.validate_mutable_view(section->address,section->transfer_bytes);
            }
            bank.validate_mutable_view(transferred,4);
            bank.validate_mutable_view(done,1);
            prepared_cache_queue->submit(a);
            return;
        }
        if(c.instruction==0x1258a0u && c.target==0x2dbf74u && prepared_cache_queue) {
            if(image!=SourcePhysicsContactImage::TitleUpdate15 || &m!=&bank || c.tail ||
               std::this_thread::get_id()!=main_thread)
                throw FormatError("Prepared cache blocking wait escaped its World caller");
            prepared_cache_queue->wait_for_pass(a);
            return;
        }
        if(c.instruction==0x125424u && c.target==0x1a3ca0u && prepared_cache_queue) {
            if(image!=SourcePhysicsContactImage::TitleUpdate15 || &m!=&bank || c.tail ||
                std::this_thread::get_id()!=main_thread || word(m,a.gp[4])!=0x125429u)
                throw FormatError("Prepared cache drain escaped its loader caller");
            prepared_cache_queue->drain(a);
            return;
        }
        if(&m==&bank && NativeTu15ReplicationPlatform::owns_world_call(bank,c,a)) {
            require_executor();
            if(a.fs_base!=tls || body_pose_publication_active)
                throw FormatError("Native replication semaphore requires its retained World executor");
            if(c.instruction==0x2e0294u) {
                const auto table=word(bank,tls+4u),index=word(bank,0x48c920u);
                const auto data=word(bank,table+4u*index);
                bank.validate_mutable_view(data+8u,4u);
            }
            replication_platform.run(bank,c,a,o);
            return;
        }
        if(normalize_vector_diagnostics&&c.target==0x30bd0u) {
            auto site=native_tu15_normalize_renderer_sites.size();
            for(std::size_t i=0;i<native_tu15_normalize_renderer_sites.size();++i)
                if(native_tu15_normalize_renderer_sites[i]==c.instruction){site=i;break;}
            ++normalize_required_sites[site];
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 &&
            native_tu15_render_object_ownership_owns_entry(c.target)) {
            native_tu15_render_object_ownership_run(m,c.target,a,o);return;
        }
        if(c.target==0x30270u) {
            // Only2CBD0's2CD49 consumes this ABI. Its next scalar loads
            // overwrite every XMM scratch result before use.
            const auto sp=a.gp[4],output=a.gp[6];
            if(image!=SourcePhysicsContactImage::TitleUpdate15 || c.tail || c.instruction!=0x2cd49u ||
                word(m,sp)!=0x2cd4eu || a.gp[1]!=0x4c6634u || a.gp[2]!=0x4c65c0u ||
                output<0x4cdd5cu || output>0x4ce194u || (output-0x4cdd5cu)%36u || a.x87_depth || a.active_mmx)
                throw FormatError("TU1.5 sphere rectangle caller differs");
            auto control=a.floating_point.value_or(fp);
            NativeTu15PhysicsFrameFp arithmetic{control.x87_control_word,a.x87_status,control.mxcsr};
            SourcePhysicsContactRecordObserver observed;
            if(o)observed=[&](const auto& event){last_instruction=event.instruction;o(event);};
            const auto result=native_tu15_sphere_rectangle_30270(m,a.gp[0],a.gp[1],a.gp[2],output,word(m,sp+4u),arithmetic,observed);
            ++geometry_request_stats.sphere_rectangles;geometry_request_stats.sphere_rectangle_roots+=result.x87_triples;
            a.gp[0]=result.eax;a.gp[1]=result.ecx;
            // Every30270 return has these upper lanes zero. 2CBD0 keeps
            // them, and a later child builder can use them for MXCSR status.
            for(unsigned lane=1;lane<4;++lane)a.xmm[1][lane]=0;
            a.eflags=native_tu15_sphere_rectangle_return_flags(sp,a.eflags);a.x87_status=arithmetic.status;
            control.mxcsr=arithmetic.mxcsr;a.floating_point=control;a.gp[4]+=8u;return;
        }
        if(c.target==0x31650u&&(c.instruction==0x31650u||c.instruction==0x31ebdu)) {
            if(image!=SourcePhysicsContactImage::TitleUpdate15||c.tail||std::this_thread::get_id()!=main_thread||
                (c.instruction==0x31ebdu&&word(m,a.gp[4])!=0x31ec2u))
                throw FormatError("TU1.5 light-flag caller differs");
            std::optional<SourcePhysicsEntryObservation> diagnostic;
            if(c.instruction!=c.target)diagnostic.emplace(m,0x31650u,[&]{return a;});
            static const bool reference=[]{const auto* p=std::getenv("HALO2_REFERENCE_LIGHT_FLAGS_31650");return p&&*p&&*p!='0';}();
            static const bool census=[]{const auto* p=std::getenv("HALO2_NATIVE_LIGHT_FLAGS_STATS");return p&&*p&&*p!='0';}();
            auto& stats=geometry_request_stats;SourcePhysicsContactRecordObserver observed;
            if(o||census)observed=[&](const auto& event) {
                last_instruction=event.instruction;
                if(reference) {
                    const auto pc=event.instruction;
                    const bool bsp=pc==0x316bau||pc==0x316eeu||pc==0x31896u;
                    const bool object=pc==0x3172au||pc==0x317b9u||pc==0x31826u;
                    stats.light_flags_bsp_rows+=bsp;stats.light_flags_object_rows+=object;
                    stats.light_flags_changed+=(bsp||object)&&event.before!=event.written;
                    stats.light_flags_f8+=pc==0x31867u;
                }
                if(o)o(event);
            };
            if(reference) {
                ++stats.light_flags_reference;
                pstencil_run_native_light_portal_tu15(m,0x31650u,a,a.floating_point.value_or(fp),services(),observed);return;
            }
            ++stats.light_flags_native;NativeTu15LightReceiverFlagResult result;
            const auto sp=a.gp[4];last_instruction=0x31650u;
            const auto residue=[&]{if(result.f8_written)a.xmm[0]={result.xmm0_word,0,0,0};};
            try{native_tu15_light_receiver_flags_31650(m,{a.gp[0],a.gp[1],a.gp[6],sp},result,observed);}
            catch(...){residue();throw;}
            residue();a.gp[4]=sp+0x14u;
            stats.light_flags_bsp_rows+=result.bsp_rows;stats.light_flags_object_rows+=result.object_rows;
            stats.light_flags_changed+=result.changed_rows;stats.light_flags_f8+=result.f8_written;
            //31EC2 reloads volatile GP/flags. Every XMM0 read is defined by
            //135E00/135EA0 first; still retain the exact MOVSS return residue.
            return;
        }
        if(c.target==0x4b5c0u && (c.instruction==0x136501u || c.instruction==0x136a27u)) {
            // 1362A0/1365C0 light-geometry builds: ECX force-world, EDX caller
            // mode; owner, geometry/lighting metric bits, output, center
            // (unconsumed), rebase; RET18. The ordinary views' native builder
            // owns the whole body over the same current banks.
            const auto sp=a.gp[4];
            if(image!=SourcePhysicsContactImage::TitleUpdate15 || c.tail || word(m,sp)!=c.instruction+5u ||
                a.x87_depth || a.active_mmx || std::this_thread::get_id()!=main_thread)
                throw FormatError("TU1.5 light model builder caller differs");
            // Native by default; HALO2_REFERENCE_LIGHT_MODEL_BUILD=1 runs the
            // original (the oracle route of HALO2_LIGHT_MODEL_BUILD_TRACE).
            // The world is the light-view one: no campaign lighting correction
            // and no rendered-WORLD publication (see model_build_world).
            static const bool reference=[]{
                const auto* p=std::getenv("HALO2_REFERENCE_LIGHT_MODEL_BUILD");return p&&*p&&*p!='0';
            }();
            static std::atomic<std::uint64_t> native_builds{},reference_builds{},traced_builds{};
            static const struct Report {~Report(){if(const auto* p=std::getenv("HALO2_LIGHT_MODEL_BUILD_STATS");p&&*p)
                std::cerr<<"Build4B5C0 light stats: native="<<native_builds<<" reference="<<reference_builds<<
                    " traced="<<traced_builds<<'\n';}} report;
            (void)report;
            // Parity record only: its services commit and re-protect backing,
            // so no undo journal can replay this body. HALO2_LIGHT_MODEL_BUILD_TRACE
            // appends every call's non-stack stores (first-store order, final
            // bytes) for a cross-run comparison of the reference and native routes.
            struct Trace {
                std::ofstream file;
                Trace(){if(const auto* p=std::getenv("HALO2_LIGHT_MODEL_BUILD_TRACE");p&&*p)file.open(p,std::ios::binary|std::ios::trunc);}
            };
            static Trace trace;
            const auto traced=[&](const auto& run) {
                if(!trace.file.is_open()){run();return;}
                // Byte-level final state: each touched non-stack byte with its
                // value before this call's first store and after the call.
                std::map<std::uint32_t,std::byte> before;
                struct Recorder {
                    SourceRuntimeMemory& memory;std::map<std::uint32_t,std::byte>& before;
                    Recorder(SourceRuntimeMemory& b,std::map<std::uint32_t,std::byte>& s):memory(b),before(s) {
                        source_runtime_register_write_observer(memory,this,[this](std::uint32_t at,std::size_t n) {
                            if(at>=SourceNativeStoreOracleTu15::stack_first && at<SourceNativeStoreOracleTu15::stack_end)return;
                            const auto bytes=memory.view(at,n);
                            for(std::size_t k=0;k<n;++k)before.try_emplace(at+std::uint32_t(k),bytes[k]);
                        });
                    }
                    ~Recorder(){source_runtime_unregister_write_observer(memory,this);}
                };
                {Recorder recorder(bank,before);run();}
                const std::array<std::uint32_t,3> head{c.instruction,word(m,sp+4u),std::uint32_t(before.size())};
                trace.file.write(reinterpret_cast<const char*>(head.data()),sizeof(head));
                for(const auto& [at,value]:before) {
                    const std::array<std::byte,6> row{std::byte(at),std::byte(at>>8),std::byte(at>>16),std::byte(at>>24),
                        value,bank.view(at,1)[0]};
                    trace.file.write(reinterpret_cast<const char*>(row.data()),row.size());
                }
                ++traced_builds;
            };
            const auto translated=[&](SourcePhysicsWorldRuntimeAbi& abi){source_run_shadow_frame_tu15(m,0x4b5c0u,abi,fp,services(),o);};
            // The builder's world publishes these same view inputs; refuse
            // before any effect unless they already hold exactly those values.
            const auto view=word(m,0x4c6870u),players=word(m,0x4c686cu);
            const auto modifier_byte=word(m,0x4c6839u,1);const bool modifier=modifier_byte!=0;
            if(reference || view>=4u || !players || players>4u || modifier_byte>1u || !session_configured ||
               word(m,0x4c683cu)!=std::uint32_t(source_geometry_lod_policy(players).ordinary_maximum)) {
                ++reference_builds;traced([&]{translated(a);});return;
            }
            ++native_builds;
            traced([&] {
                with_model_build_world(view,players,modifier,true,[&](const auto &world) {
                    CallerFrame nested(*this,sp);
                    source_model_build(word(m,sp+4u),std::bit_cast<float>(word(m,sp+8u)),std::bit_cast<float>(word(m,sp+12u)),
                        word(m,sp+16u),word(m,sp+24u),a.gp[1],a.gp[2],world);
                });
                a.gp[4]=sp+0x1cu;
            });
            return;
        }
        if(c.target==0x2cbd0u && c.instruction==0x136ce0u) {
            // Sole dynamic-model site. The genuine body remains lowered for
            // both BSP reference callers and this model reference switch.
            const auto sp=a.gp[4];
            if(image!=SourcePhysicsContactImage::TitleUpdate15 || c.tail ||
                word(m,sp)!=0x136ce5u || a.x87_depth || a.active_mmx ||
                std::this_thread::get_id()!=main_thread)
                throw FormatError("TU1.5 dynamic model draw-unit caller differs");
            SourcePhysicsEntryObservation diagnostic(m,0x2cbd0u,[&]{return a;});
            const auto before=word(m,0x4cd398u);
            const auto section=word(m,sp+44u)&31u,override=word(m,sp+36u);
            auto& stats=geometry_request_stats;
            stats.bank_model_sections+=section!=31u;stats.bank_model_overrides+=section!=31u&&override!=0xffffffffu;
            stats.bank_model_stack_records+=a.gp[6]>=0x60000000u&&a.gp[6]<stack;
            static const bool reference=[]{const auto* p=std::getenv("HALO2_REFERENCE_MODEL_DRAW_UNITS");return p&&*p;}();
            if(reference) {
                ++stats.bank_model_reference;
                source_run_shadow_frame_tu15(m,0x2cbd0u,a,fp,services(),o);
                const auto after=word(m,0x4cd398u);if(after>before)stats.bank_model_reference_units+=after-before;
                return;
            }
            auto control=a.floating_point.value_or(fp);
            NativeTu15PhysicsFrameFp arithmetic{control.x87_control_word,a.x87_status,control.mxcsr};
            const auto carry=[&]{a.x87_status=arithmetic.status;control.mxcsr=arithmetic.mxcsr;a.floating_point=control;};
            NativeTu15DrawUnitCall input{a.gp[0],a.gp[1],a.gp[2],{}};
            detail::read_model_unit_arguments_tu15(m,sp,input,&m!=&bank || o || execution_inputs,
                [&](std::uint32_t at){return word(m,at);});
            NativeTu15DrawUnitDetails result;
            try{result=draw_model_unit(m,sp,input,arithmetic,o,nullptr);}
            catch(...){carry();throw;}
            carry();a.gp[0]=result.return_word;a.gp[4]=sp+0x58u;
            // XMM values are dead at136CE5, including the child4B5C0
            // closure. Discarded packed lanes can still affect MXCSR status:
            // retain the original upper-lane zeros from2CDE7 and30270.
            if(!result.early_refusal)for(unsigned lane=1;lane<4;++lane)a.xmm[0][lane]=0;
            if(result.rectangle)for(unsigned lane=1;lane<4;++lane)a.xmm[1][lane]=0;
            // EBX/EBP/ESI/EDI and the live caller frame are preserved;
            // ECX/EDX/EFLAGS are overwritten by the continuation.
            const auto after=word(m,0x4cd398u);if(after>before)stats.bank_model_units+=after-before;
            return;
        }
        if(c.target==0x1e2800u) {
            // Sole TU1.5 caller:1E1980's current0x94-byte stack record.
            // Keep the boundary strict; other images/call frames own no alias.
            const auto sp=a.gp[4],frame=sp+4u,count=word(m,frame+0x38u);
            if(image!=SourcePhysicsContactImage::TitleUpdate15 || c.tail || c.instruction!=0x1e1e4au || std::this_thread::get_id()!=main_thread ||
                word(m,sp)!=0x1e1e4fu || count>=16u || a.gp[6]!=frame+0x32cu+count*0x94u ||
                a.gp[1]!=word(m,frame+0x50u) || a.gp[0]!=word(m,a.gp[5]+8u) ||
                (a.eflags&0x400u) || a.active_mmx)
                throw FormatError("TU1.5 breakable contact damage caller differs");
            auto control=a.floating_point.value_or(fp);
            NativeTu15PhysicsFrameFp native_fp{control.x87_control_word,a.x87_status,control.mxcsr};
            const auto result=native_tu15_build_breakable_contact_damage(m,a.gp[0],a.gp[1],{a.gp[6]},
                native_fp,a.x87_depth,o,&breakable_contact_damage_stats);
            a.gp[0]=result.eax;a.gp[1]=result.ecx;a.gp[2]=result.edx;a.xmm[0]=result.xmm0;
            if(result.normalized){a.xmm[1]=result.xmm1;a.xmm[2]=result.xmm2;}
            // Actual epilogue ADD ESP,0xC after restoring EDI/EBX/EBP.
            const auto left=sp-0xcu,sum=left+0xcu;
            const auto flags=std::uint32_t(sum<left) | (std::uint32_t(!(std::popcount(sum&255u)&1u))<<2) |
                (((left^0xcu^sum)&0x10u)) | (std::uint32_t(sum==0)<<6) | ((sum>>24)&0x80u) |
                (((~(left^0xcu)&(left^sum))>>20)&0x800u);
            a.eflags=(a.eflags&~0x8d5u)|flags;a.x87_status=native_fp.status;
            control.mxcsr=native_fp.mxcsr;a.floating_point=control;a.gp[4]+=4u;return;
        }
        if((match_sound_journal.request || match_sound_journal.zoom ||
            sound_request_context_observer || multiplayer_sound_observer || weapon_zoom_sound_observer) &&
            (c.target==0xcabc0u || (c.target==0x18c000u && c.instruction==0xc8106u && !c.tail))) {
            struct ZoomScope {
                std::optional<std::uint32_t> &unit;
                std::optional<std::uint32_t> previous;
                bool &forced;bool previous_forced;
                ~ZoomScope(){unit=previous;forced=previous_forced;}
            } scope{zoom_sound_unit,zoom_sound_unit,zoom_sound_forced_reset,zoom_sound_forced_reset};
            zoom_sound_unit=c.target==0xcabc0u?a.gp[0]:a.gp[6];
            zoom_sound_forced_reset=c.target==0xcabc0u;
            required_entry(m,c,a,o);return;
        }
        if(native_input_devices && native_input_devices->try_call(m,c,a))return;
        if(body_pose_publication_active && c.target==0x1a3b70u &&
            (c.instruction!=0x126139u || c.tail)) {
            std::ostringstream context;
            context<<"Body pose completion requires already admitted animation resources; source 0x"
                <<std::hex<<c.instruction<<" target 0x"<<c.target<<" stack 0x"<<a.gp[4];
            throw FormatError(context.str());
        }
        if(multiplayer_event_observer && !multiplayer_event_dispatch_active &&
            (c.target==0x1a8740u || c.target==0x1a87a0u)) {
            const auto options=word(m,0x4f3218u),mode=word(m,options+0xcu,1);
            if(c.target==0x1a87a0u && mode==4) {required_entry(m,c,a,o);return;}
            SourceMultiplayerEventTu15 event;
            const auto payload=c.target==0x1a8740u?a.gp[7]:a.gp[0];
            for(unsigned i=0;i<8;++i)event.words[i]=word(m,payload+i*4u);
            event.data=std::uint16_t(word(m,payload+32u,2));event.mode=std::uint8_t(mode);
            event.tick=word(m,word(m,0x51df54u)+8u);
            event.random_seed=word(m,word(m,0x4f3cd8u)+4u);
            event.game_over=word(m,options+0x1128u,1)!=0;
            const auto pool=word(m,0x4f54f4u),rows=word(m,pool+0x44u),bits=word(m,word(m,pool+0x48u));
            if(word(m,pool+0x20u)!=16 || word(m,pool+0x24u)!=0x21c)
                throw FormatError("Original event dispatch player pool schema differs");
            for(unsigned i=0;i<16;++i)if(bits&(1u<<i)) {
                const auto row=rows+i*0x21cu;auto& player=event.players[i];
                player.datum=(word(m,row,2)<<16)|i;player.flags=std::uint16_t(word(m,row+2u,2));
                player.membership=std::bit_cast<std::int8_t>(std::uint8_t(word(m,row+0xc0u,1)));
            }
            multiplayer_event_dispatch_active=true;
            try {required_entry(m,c,a,o);}catch(...) {multiplayer_event_dispatch_active=false;throw;}
            multiplayer_event_dispatch_active=false;
            SourceExecutionObserverScope read_only(bank);multiplayer_event_observer(event);return;
        }
        if(c.instruction==0x15ebeeu && c.target==0x1a6830u && !c.tail && multiplayer_teleporter_observer) {
            const auto events=capture_teleporters([&]{required_entry(m,c,a,o);return a.gp[4];},true,true);
            SourceExecutionObserverScope read_only(bank);
            multiplayer_teleporter_observer(events);return;
        }
        if(c.target!=0x15ddc0u || !multiplayer_round_end_observer) {
            // Nested-owner census (HALO2_NESTED_OWNER_CENSUS=<hex target>):
            // store set and host time of one dispatched callee, so a tick
            // owner's per-type sub-owners can be costed without generated edits.
            if(c.target==nested_owner_census_target && !nested_census_active) {
                nested_census_active=true;
                const auto begin=std::chrono::steady_clock::now();
                try{tick_owner_census([&]{required_entry(m,c,a,o);});}
                catch(...){nested_census_active=false;throw;}
                nested_census_active=false;
                nested_census_ns+=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-begin).count();
                ++nested_census_calls;return;
            }
            required_entry(m,c,a,o);return;
        }
        const auto engine=word(m,0x4f63b8u),options=word(m,0x4f3218u);
        SourceMultiplayerRoundEndTu15 event{a.gp[3],word(m,word(m,0x51df54u)+8u),
            std::bit_cast<std::int16_t>(std::uint16_t(word(m,engine+0x6eu,2))),
            (word(m,options+0x184u,1)&1u)!=0,false};
        required_entry(m,c,a,o);
        event.game_over=word(m,options+0x1128u,1)!=0;
        SourceExecutionObserverScope read_only(bank);
        multiplayer_round_end_observer(event);
    }
    // Snapshot oracle for native sound code that calls into the rest of the
    // live world (so it cannot be predicted over a copy-on-write view): run
    // the lifted reference (every sound entry lifted) under a write journal,
    // roll it back, run the native code, and compare every byte either left
    // below the dead stack scratch. Live callee hooks run twice. Only the
    // outermost call is checked; nested native calls just run.
    unsigned snapshot_depth{};
    void snapshot_oracle(SourcePhysicsWorldRuntimeAbi &abi,
        const std::function<void(SourcePhysicsWorldRuntimeAbi &)> &lifted,
        const std::function<void(SourcePhysicsWorldRuntimeAbi &)> &native,const char *what) {
        if(snapshot_depth){native(abi);return;}
        struct Depth{unsigned &d;explicit Depth(unsigned &x):d(x){++d;}~Depth(){--d;}} depth(snapshot_depth);
        struct Journal {
            SourceRuntimeMemory &bank;std::vector<std::pair<std::uint32_t,std::vector<std::byte>>> undo;
            bool recording=true;
            explicit Journal(SourceRuntimeMemory &b):bank(b) {
                source_runtime_register_write_observer(bank,this,[this](std::uint32_t at,std::size_t bytes) {
                    const auto before=bank.view(at,bytes);undo.emplace_back(at,std::vector<std::byte>(before.begin(),before.end()));
                });
            }
            void stop(){if(recording)source_runtime_unregister_write_observer(bank,this);recording=false;}
            ~Journal(){stop();}
        };
        const auto entry_esp=abi.gp[4];
        const auto dead=[&](std::uint32_t at){return at<entry_esp && at>=entry_esp-0x10000u;};
        std::map<std::uint32_t,std::byte> lifted_bytes;
        auto reference=abi;
        {
            Journal journal(bank);
            {NativeTu15SoundReferenceScope lifted_only;lifted(reference);}
            for(const auto &[at,before]:journal.undo)for(std::size_t i=0;i<before.size();++i)
                lifted_bytes[std::uint32_t(at+i)]=bank.view(std::uint32_t(at+i),1)[0];
            journal.stop();
            for(auto it=journal.undo.rbegin();it!=journal.undo.rend();++it)bank.write(it->first,it->second);
        }
        auto native_abi=abi;
        {
            Journal journal(bank);
            native(native_abi);
            journal.stop();
            for(const auto &[at,before]:journal.undo)for(std::size_t i=0;i<before.size();++i)
                lifted_bytes.try_emplace(std::uint32_t(at+i),before[i]);
        }
        for(const auto &[at,value]:lifted_bytes)if(!dead(at) && bank.view(at,1)[0]!=value) {
            std::ostringstream why;why<<"Native "<<what<<" differs from the lifted original at "<<std::hex<<at
                <<": native="<<std::to_integer<unsigned>(bank.view(at,1)[0])<<" lifted="<<std::to_integer<unsigned>(value);
            throw FormatError(why.str());
        }
        if(native_abi.gp[4]!=reference.gp[4])throw FormatError(std::string("Native ")+what+" returned another stack pointer");
        abi=native_abi;
    }
    // Lag-compensation boundary (SourceHitscanQueryTu15). Without an armed
    // owner both targets take the unchanged path below.
    void required_entry(SourcePhysicsContactMemory&m,const SourcePhysicsContactRuntimeCall&c,
        SourcePhysicsWorldRuntimeAbi&a,const SourcePhysicsContactRecordObserver&o) {
        if(hitscan_owner && !c.tail && (c.target==0xfdeb0u || c.target==0x16c620u) &&
            hitscan_query(m,c,a,o))return;
        required_entry_original(m,c,a,o);
    }
    bool hitscan_query(SourcePhysicsContactMemory&m,const SourcePhysicsContactRuntimeCall&c,
        SourcePhysicsWorldRuntimeAbi&a,const SourcePhysicsContactRecordObserver&o) {
        if(&m!=&bank)throw std::runtime_error("TU1.5 live world bank owner differs");
        if(c.target==0xfdeb0u) {
            // FF100 reaches FF15C only for proj+BC bit5: the projectile's
            // complete first (and only) movement, in this same call.
            if(c.instruction!=0xff15cu || !hitscan_owner->armed())return false;
            if(word(m,a.gp[4])!=0xff161u)throw FormatError("TU1.5 instantaneous projectile move lost its original caller");
            const auto previous=hitscan_projectile;hitscan_projectile=word(m,a.gp[4]+4u);
            try{required_entry_original(m,c,a,o);}catch(...){hitscan_projectile=previous;throw;}
            hitscan_projectile=previous;return true;
        }
        if(hitscan_projectile==0xffffffffu ||
            (c.instruction!=0x1010abu && c.instruction!=0x1012b0u && c.instruction!=0x10130cu))return false;
        const auto sp=a.gp[4];
        if(word(m,sp)!=c.instruction+5u)throw FormatError("TU1.5 projectile path query lost its original caller");
        const auto scalar=[&](std::uint32_t p){return std::bit_cast<float>(word(m,p));};
        const auto vector=[&](std::uint32_t p){return Vec3{scalar(p),scalar(p+4u),scalar(p+8u)};};
        SourceHitscanQueryTu15 q;q.projectile=hitscan_projectile;q.site=c.instruction;q.stack=sp;
        q.flags=word(m,sp+4u);q.origin=vector(word(m,sp+8u));q.delta=vector(word(m,sp+12u));
        q.ignore_object=word(m,sp+16u);q.ignore_unit=word(m,sp+20u);q.result=word(m,sp+24u);
        const auto body=object_body(hitscan_projectile);
        q.definition=word(m,body);q.owner_player=word(m,body+0xc4u);
        const auto entry=a;const auto projectile=hitscan_projectile;
        // Calls nested inside 16C620 are not this projectile's path test.
        hitscan_projectile=0xffffffffu;
        try{hitscan_owner->query(q,bank,[&]{a=entry;required_entry_original(m,c,a,o);});}
        catch(...){hitscan_projectile=projectile;throw;}
        hitscan_projectile=projectile;return true;
    }
    // BE850's per-tick node rebuild calls: BE892 -> BF0C0 (node matrices) and
    // BE941 -> BFF20 (bounds) run the native object factory owners (track
    // nodebuild). The "birth" sites are BF050's callers other than its own
    // child recursion (B959C, B9757, BA295, 10F8B6, 11DD5A, 10BDC7, 118096,
    // BB808, ECB2B, ED006, EE80E, F0BCA, 1DC29F), BF640's
    // BFB90 at BF7E5 (render presentation; BF640 itself is native through
    // deferred_node_matrices, so BF7E5 runs only in the translated mode) and
    // 16A4DD's 1D5840/BF9A0/1CF3B0/1CF210 sites (first-person sampler, reached
    // only in the translated mode) and 169C46's 16A479 -> 16A4DD (the whole
    // sampler with 16AD45/169863, native by default). HALO2_REFERENCE_NODE_REBUILD_TU15=1
    // keeps the translated route for every site (comparison only);
    // HALO2_NODE_REBUILD_DIFFERENTIAL_TU15=1 runs the native on the live bank
    // under a write journal, rolls it back, runs the translated original and
    // compares every byte either wrote (the original's effects are kept;
    // refusals and differences are counted and logged). The native is the
    // default for both groups (2026-11-14: Armory, Coagulation 1p/4p and
    // Containment 4p differentials without a refusal or difference);
    // HALO2_REFERENCE_NODE_BIRTH_TU15=1 keeps only the birth group translated.
    enum class NodeRebuildMode {translated,native,differential};
    static NodeRebuildMode node_rebuild_mode(bool birth) {
        static const auto modes=[] {
            const auto set=[](const char* name){const auto* p=std::getenv(name);return p && *p && *p!='0';};
            using Modes=std::pair<NodeRebuildMode,NodeRebuildMode>;
            if(set("HALO2_REFERENCE_NODE_REBUILD_TU15"))return Modes{NodeRebuildMode::translated,NodeRebuildMode::translated};
            if(set("HALO2_NODE_REBUILD_DIFFERENTIAL_TU15"))return Modes{NodeRebuildMode::differential,NodeRebuildMode::differential};
            if(set("HALO2_REFERENCE_NODE_BIRTH_TU15"))return Modes{NodeRebuildMode::native,NodeRebuildMode::translated};
            // Native by default again (2026-11-15): 283E10, the kind-4 loops,
            // 284090, 296890/2969E0, C3750, 1692E0 and 145070 are native, the
            // object-function callbacks compare through the cache's StringID
            // namespace, and the scripted-input differential sweep (every MP
            // map 1p/4p, campaign 01a..08b as far as they run) shows no
            // refusal and no difference. HALO2_NATIVE_NODE_REBUILD_TU15 is
            // accepted for compatibility.
            return Modes{NodeRebuildMode::native,NodeRebuildMode::native};
        }();
        return birth?modes.second:modes.first;
    }
    // The bound call sites; `birth` selects the group.
    static bool node_rebuild_site(const SourcePhysicsContactRuntimeCall& c,bool& birth) {
        switch(c.instruction) {
        case 0xbe892u:birth=false;return c.target==0xbf0c0u;
        case 0xbe941u:birth=false;return c.target==0xbff20u;
        case 0xb959cu:case 0xb9757u:case 0xba295u:case 0x10f8b6u:case 0x11dd5au:case 0x10bdc7u:case 0x118096u:
        case 0xbb808u:case 0xecb2bu:case 0xed006u:case 0xee80eu:case 0xf0bcau:case 0x1dc29fu:
            birth=true;return c.target==0xbf050u;
        case 0xbf7e5u:birth=true;return c.target==0xbfb90u;
        // 16A4DD, the first-person animation sampler (169C46's update and
        // the 168DED draw): its channel sampling (1D5840, 1CF210, 1CF3B0)
        // and function overlays (BF9A0).
        case 0x16a6e5u:birth=true;return c.target==0x1d5840u;
        case 0x16a6fdu:birth=true;return c.target==0xbf9a0u;
        case 0x16a82au:birth=true;return c.target==0x1cf3b0u;
        case 0x16a796u:case 0x16a7d5u:case 0x16a8fcu:case 0x16a986u:case 0x16aa19u:case 0x16aaa3u:case 0x16aaecu:
        case 0x16ac26u:
            birth=true;return c.target==0x1cf210u;
        // 169C46's 16A479 -> 16A4DD (re-emitted by
        // tools/regenerate_first_person_sampler_boundary_tu15.py): the whole
        // first-person sampler, with its 16AD45 rebuild and 169863 state.
        case 0x16a479u:birth=true;return c.target==0x16a4ddu;
        // 168D55 -> 169C46 (re-emitted by the same tool): the whole
        // first-person update, whose 16A479 calls the native sampler.
        case 0x168d55u:birth=true;return c.target==0x169c46u;
        // The translated callers of the first-person rebuild (16AD45: 168CA1's
        // 168D40, 16B16A's 16B1AD, 16B736's 16B78B, 1693ED's 16940B) and state
        // (169863: 16B736's 16B7F5), dispatched or re-emitted as required
        // boundaries.
        case 0x168d40u:case 0x16b1adu:case 0x16b78bu:case 0x16940bu:birth=true;return c.target==0x16ad45u;
        case 0x16b7f5u:birth=true;return c.target==0x169863u;
        default:return false;
        }
    }
    struct NodeRebuildStats {
        std::uint64_t native{},compared{},matched{},differed{},refused{};
        std::map<std::string,std::uint64_t> refusals;
        std::map<std::uint32_t,std::uint64_t> sites;  // calls per site (native or compared)
        void report(const char* when) const {
            std::fprintf(stderr,"[node-rebuild %s] native=%llu compared=%llu matched=%llu differed=%llu refused=%llu\n",when,
                (unsigned long long)native,(unsigned long long)compared,(unsigned long long)matched,
                (unsigned long long)differed,(unsigned long long)refused);
            for(const auto& [why,n]:refusals)std::fprintf(stderr,"[node-rebuild refusal] x%llu %s\n",(unsigned long long)n,why.c_str());
            for(const auto& [site,n]:sites)std::fprintf(stderr,"[node-rebuild site] %x x%llu\n",site,(unsigned long long)n);
        }
        ~NodeRebuildStats(){if(native || compared || refused)report("final");}
    } node_rebuild_stats;
    bool node_rebuild_bypass=false;  // the next required entry skips the node rebuild sites (translated route)
    // A cache miss reads through the same synchronous animation cache
    // policy as the interception at 0x126139 (1A3B70): descriptor and size
    // checks, payload, retained job, then the completion byte.
    native_object_factory_tu15::AnimationResourceReader node_resource_reader() {
        return [this](SourcePhysicsContactMemory& memory,const native_object_factory_tu15::AnimationResourceRead& read) {
            if(&native_object_factory_tu15::device_animation::position_track_backing(memory)!=&bank)
                throw FormatError("TU1.5 native animation resource read requires the live bank");
            const auto resource=resources.animation(read.row);
            if(!std::ranges::equal(bank.view(read.row,12),std::span(resource.descriptor).first(12)) ||
               read.file_offset!=word(bank,read.row+8u) || read.bytes!=((resource.bytes.size()+511u)&~511u))
                throw FormatError("TU1.5 native animation resource read differs from its actual cache descriptor");
            const auto payload=resources.load(read.file_offset,read.bytes);
            bank.write(read.destination,payload);
            const auto job=retain_resource_read({read.row,read.destination,read.bytes},true);
            constexpr std::array done{std::byte{1}};bank.write(read.completion,done);
            return job;
        };
    }
    // Only 126200 and 1DD9A0 need a copy of the parent registers. A direct
    // B9460 caller can keep its live state until one of them actually runs.
    template<class Parent>
    static SourcePhysicsWorldRuntimeAbi node_parent_packet(const Parent& parent) {
        if constexpr(std::is_same_v<Parent,SourcePhysicsWorldRuntimeAbi>)return parent;
        else return parent.save();
    }
    template<class Parent>
    native_object_factory_tu15::AnimationResourceRequester node_resource_requester(
        const Parent& parent,NativeTu15PhysicsFrameFp& arithmetic,
        SourcePhysicsContactRecordObserver observer={}) {
        return [this,&parent,&arithmetic,observer=std::move(observer)](const SourcePhysicsContactMemory& memory,
            const native_object_factory_tu15::AnimationResourceTouch& touch) {
            if(&memory!=&bank)throw FormatError("TU1.5 native animation resource request requires the live bank");
            using Touch=native_object_factory_tu15::AnimationResourceTouch;
            const bool mode_load=touch.return_address==Touch::mode_load_return;
            const bool mode_unload=touch.return_address==Touch::mode_unload_return;
            if(!mode_load && !mode_unload && touch.return_address!=0x1e5cfeu && touch.return_address!=0x1e5d3du)
                throw FormatError("TU1.5 native animation resource request lost its caller site");
            // The original requests select CL=1 after TEST CL,CL. The
            // mode-unload site instead executes XOR CL,CL. Run the resource
            // controller below the still-active source caller.
            CallerFrame nested(*this,parent.gp[4]);
            auto abi=node_parent_packet(parent);
            const auto sp=caller_abi().gp[4];
            abi.gp[0]=touch.row;abi.gp[1]=(touch.table&0xffffff00u)|(mode_unload?0u:1u);
            abi.gp[2]=touch.graph;abi.gp[4]=sp;
            if(mode_load || mode_unload) {
                abi.gp[2]=touch.mode_entries;
                abi.gp[3]=(abi.gp[3]&0xffffff00u)|(touch.mode_load_requested?1u:0u);
                abi.gp[5]=touch.graph;abi.gp[6]=touch.mode_row;abi.gp[7]=touch.mode_index;
            }
            const auto arithmetic_flags=mode_unload?0x44u:
                (touch.enabled&0x80u)|(std::popcount(touch.enabled)%2==0?4u:0u);
            abi.eflags=(abi.eflags&~0x8d5u)|arithmetic_flags;
            abi.x87_status=arithmetic.status;
            abi.floating_point=SourcePhysicsFactoryFloatingPoint{arithmetic.control_word,arithmetic.mxcsr};
            put(bank,sp,touch.return_address);
            source_run_physics_live_support_tu15(bank,0x126200u,abi,fp,services(),observer);
            if(abi.gp[4]!=sp+4u || abi.x87_depth || abi.active_mmx || !abi.floating_point)
                throw FormatError("TU1.5 native animation resource controller returned an unbalanced call");
            arithmetic={abi.floating_point->x87_control_word,abi.x87_status,abi.floating_point->mxcsr};
        };
    }
    // Differential and body-only publication discard temporary animation
    // jobs along with their bank writes. The real next job retains its ID.
    struct TemporaryAnimationReads {
        Impl& owner;const std::uint64_t first;
        explicit TemporaryAnimationReads(Impl& owner):owner(owner),first(owner.next_resource_read){}
        ~TemporaryAnimationReads() {
            if(first<=UINT32_MAX)owner.resource_reads.erase(
                owner.resource_reads.lower_bound(std::uint32_t(first)),owner.resource_reads.end());
            owner.next_resource_read=first;
        }
    };
    // Every byte write to the bank in order (with its previous value), for
    // the differentials' rollback and comparison.
    struct NodeWriteJournal {
        SourceRuntimeMemory &bank;std::vector<std::pair<std::uint32_t,std::vector<std::byte>>> undo;bool recording=true;
        explicit NodeWriteJournal(SourceRuntimeMemory &b):bank(b) {
            source_runtime_register_write_observer(bank,this,[this](std::uint32_t at,std::size_t bytes) {
                const auto before=bank.view(at,bytes);undo.emplace_back(at,std::vector<std::byte>(before.begin(),before.end()));
            });
        }
        void stop(){if(recording)source_runtime_unregister_write_observer(bank,this);recording=false;}
        void rollback(){stop();for(auto it=undo.rbegin();it!=undo.rend();++it)bank.write(it->first,it->second);}
        ~NodeWriteJournal(){stop();}
    };
    // BF640 (object, selected sections, nodes) for the native model
    // builder's deferred-node service and the completed body publication:
    // track nodebuild's object_deferred_node_matrices, in the birth group's
    // mode (HALO2_REFERENCE_NODE_REBUILD_TU15/HALO2_REFERENCE_NODE_BIRTH_TU15
    // keep the translated entry; HALO2_NODE_REBUILD_DIFFERENTIAL_TU15 runs
    // the native under a write journal, rolls it back and compares every
    // byte and the result with the translated entry, whose effects stay).
    std::uint32_t deferred_node_matrices(std::uint32_t object,std::uint32_t selected,std::uint32_t nodes,
        const std::function<std::uint32_t()>& translated) {
        const auto mode=node_rebuild_mode(true);
        if(mode==NodeRebuildMode::translated)return translated();
        ++node_rebuild_stats.sites[0xbf640u];
        const auto native=[&] {
            const native_object_factory_tu15::ObjectFunctionNamespace function_names(
                source_object_function_compiled_symbol_tu15(bank,0xbcbd9u,0x30005a6u)!=0x30005a6u);
            const auto reader=node_resource_reader();
            const native_object_factory_tu15::AnimationResourceReaderScope reading(reader);
            NativeTu15PhysicsFrameFp arithmetic{fp.x87_control_word,0,fp.mxcsr};
            const auto parent=caller_abi();
            const auto requester=node_resource_requester(parent,arithmetic);
            const native_object_factory_tu15::AnimationResourceRequesterScope requesting(bank,requester,false);
            Execution execution(*this);
#ifdef HALO2_NATIVE_FRAME_TICK
            const native_deferred_nodes::Binding deferred(*this,mode==NodeRebuildMode::native);
#endif
            return native_object_factory_tu15::object_deferred_node_matrices(bank,object,selected,nodes,arithmetic);
        };
        if(mode==NodeRebuildMode::native){last_instruction=0xbf640u;const auto result=native();++node_rebuild_stats.native;return result;}
        const auto caller=caller_abi().gp[4];
        const auto dead=[&](std::uint32_t at){return at<caller+0x200u && at>=caller-0x10000u;};
        std::map<std::uint32_t,std::byte> native_bytes;
        std::optional<std::string> refusal;
        std::uint32_t native_result=0;
        {
            TemporaryAnimationReads reads(*this);
            NodeWriteJournal journal(bank);
            try{native_result=native();}
            catch(const std::exception& e){refusal=e.what();}
            journal.stop();
            if(!refusal)for(const auto& [at,before]:journal.undo)for(std::size_t i=0;i<before.size();++i)
                native_bytes[std::uint32_t(at+i)]=bank.view(std::uint32_t(at+i),1)[0];
            journal.rollback();
        }
        NodeWriteJournal journal(bank);
        const auto result=translated();
        journal.stop();
        if(refusal) {
            ++node_rebuild_stats.refused;
            if(++node_rebuild_stats.refusals[*refusal]==1)
                std::fprintf(stderr,"[node-rebuild refusal] bf640 at tick %u: %s\n",word(bank,word(bank,0x51df54u)+8u),refusal->c_str());
            return result;
        }
        ++node_rebuild_stats.compared;
        for(const auto& [at,before]:journal.undo)for(std::size_t i=0;i<before.size();++i)
            native_bytes.try_emplace(std::uint32_t(at+i),before[i]);
        unsigned differences=0;std::uint32_t first=0;
        for(const auto& [at,value]:native_bytes)
            if(!dead(at) && bank.view(at,1)[0]!=value){if(!differences++)first=at;}
        if(native_result!=result)++differences;
        if(differences) {
            if(++node_rebuild_stats.differed<=16)
                std::fprintf(stderr,"[node-rebuild differs] bf640 object %08x: %u bytes, first %08x native=%02x original=%02x, result %08x/%08x\n",
                    object,differences,first,
                    unsigned(std::to_integer<unsigned>(native_bytes.count(first)?native_bytes[first]:std::byte{})),
                    unsigned(std::to_integer<unsigned>(bank.view(first,1)[0])),native_result,result);
        } else ++node_rebuild_stats.matched;
        if(!(node_rebuild_stats.compared%8192u))node_rebuild_stats.report("progress");
        return result;
    }
    // Original13AB4E: C3430, the light tick, runs track lights'
    // native_object_factory_tu15::lights_update (attachments' C2CB0,
    // placement's C4D30, C5290) on the live bank under the world's FP
    // controls and the cache's object-function namespace.
    // HALO2_REFERENCE_LIGHT_UPDATE_TU15=1 keeps the translated C3430;
    // HALO2_LIGHT_UPDATE_DIFFERENTIAL_TU15=1 runs the native under a write
    // journal, rolls it back, runs the translated C3430 and compares every
    // byte either wrote outside C3430's dead stack (the original's effects
    // are kept; "[light-update ...]" lines count refusals and differences).
    enum class LightUpdateMode {translated,native,differential};
    static LightUpdateMode light_update_mode() {
        static const auto mode=[] {
            const auto set=[](const char* name){const auto* p=std::getenv(name);return p && *p && *p!='0';};
            if(set("HALO2_REFERENCE_LIGHT_UPDATE_TU15"))return LightUpdateMode::translated;
            if(set("HALO2_LIGHT_UPDATE_DIFFERENTIAL_TU15"))return LightUpdateMode::differential;
            // Native by default (2026-11-16): the scripted-input differential
            // sweep (every MP map 1p/4p, campaign 01a..08b as far as they
            // run) shows no difference and no refusal (docs/
            // native_object_factory_tracks/lights.md).
            // HALO2_NATIVE_LIGHT_UPDATE_TU15 is accepted for compatibility.
            return LightUpdateMode::native;
        }();
        return mode;
    }
    struct LightUpdateStats {
        std::uint64_t native{},compared{},matched{},differed{},refused{};
        std::map<std::string,std::uint64_t> refusals;
        void report(const char* when) const {
            std::fprintf(stderr,"[light-update %s] native=%llu compared=%llu matched=%llu differed=%llu refused=%llu\n",when,
                (unsigned long long)native,(unsigned long long)compared,(unsigned long long)matched,
                (unsigned long long)differed,(unsigned long long)refused);
            for(const auto& [why,n]:refusals)std::fprintf(stderr,"[light-update refusal] x%llu %s\n",(unsigned long long)n,why.c_str());
        }
        ~LightUpdateStats(){if(native || compared || refused)report("final");}
    } light_update_stats;
    void light_tick() {
        const auto mode=light_update_mode();
        if(mode==LightUpdateMode::translated){call_actual(0xc3430u);return;}
        // A refusal is caught inside the execution scope: in the
        // differential it must not mark the world's continuation faulted.
        const auto native=[&]()->std::optional<std::string> {
            const native_object_factory_tu15::ObjectFunctionNamespace function_names(
                source_object_function_compiled_symbol_tu15(bank,0xbcbd9u,0x30005a6u)!=0x30005a6u);
            NativeTu15PhysicsFrameFp arithmetic{fp.x87_control_word,0,fp.mxcsr};
            Execution execution(*this);
            last_instruction=0xc3430u;
            try{native_object_factory_tu15::lights_update(bank,arithmetic);}
            catch(const std::exception& e){return std::string(e.what());}
            return std::nullopt;
        };
        if(mode==LightUpdateMode::native) {
            if(const auto refused=native())throw FormatError("TU1.5 native light update refused: "+*refused);
            ++light_update_stats.native;return;
        }
        // C3430 runs on a frame at the caller's stack; its locals (and its
        // callees', 16D740's 0xB96C included) lie below it and are dead.
        const auto caller=caller_abi().gp[4];
        const auto dead=[&](std::uint32_t at){return at<caller+4u && at>=caller-0x10000u;};
        std::map<std::uint32_t,std::byte> native_bytes;
        std::optional<std::string> refusal;
        {
            NodeWriteJournal journal(bank);
            refusal=native();
            journal.stop();
            if(!refusal)for(const auto& [at,before]:journal.undo)for(std::size_t i=0;i<before.size();++i)
                native_bytes[std::uint32_t(at+i)]=bank.view(std::uint32_t(at+i),1)[0];
            journal.rollback();
        }
        NodeWriteJournal journal(bank);
        call_actual(0xc3430u);
        journal.stop();
        const auto tick=word(bank,word(bank,0x51df54u)+8u);
        if(refusal) {
            ++light_update_stats.refused;
            if(++light_update_stats.refusals[*refusal]==1)
                std::fprintf(stderr,"[light-update refusal] c3430 at tick %u: %s\n",tick,refusal->c_str());
            return;
        }
        ++light_update_stats.compared;
        for(const auto& [at,before]:journal.undo)for(std::size_t i=0;i<before.size();++i)
            native_bytes.try_emplace(std::uint32_t(at+i),before[i]);
        unsigned differences=0;std::uint32_t first=0;
        for(const auto& [at,value]:native_bytes)
            if(!dead(at) && bank.view(at,1)[0]!=value){if(!differences++)first=at;}
        if(differences) {
            if(++light_update_stats.differed<=16)
                std::fprintf(stderr,"[light-update differs] c3430 at tick %u: %u bytes, first %08x native=%02x original=%02x\n",
                    tick,differences,first,unsigned(std::to_integer<unsigned>(native_bytes[first])),
                    unsigned(std::to_integer<unsigned>(bank.view(first,1)[0])));
        } else ++light_update_stats.matched;
        if(!(light_update_stats.compared%4096u))light_update_stats.report("progress");
    }
    // The light natives at their other translated callers (2026-11-16):
    // C4D30 (placement's light_reconnect, with 16D740) at C0F60's C100F,
    // C3750's C3810 and C20D0's C2135; C2CB0 (attachments' light_update) at
    // C2260's C2353; BCB70 (attachments' object_function_value, with BC8F0
    // and 10DE40) at C0700's C0756 and at C0910's C09EC and C0A57 (the node
    // lights' weights and scales). The first four are required boundaries
    // re-emitted by tools/regenerate_light_caller_boundaries_tu15.py; C0756
    // reaches BCB70 through the shadow frame unit's dispatch; the native
    // C0910 closure leaves through the required owner at its two sites
    // (tools/native_object_subtree_replacements.py, REQUIRED_CHILDREN).
    // HALO2_REFERENCE_LIGHT_CALLERS_TU15=1 keeps the translated callees;
    // HALO2_LIGHT_CALLERS_DIFFERENTIAL_TU15=1 runs the native under a write
    // journal, rolls it back, runs the translated callee and compares every
    // byte either wrote outside the callee's dead stack ("[light-callers
    // ...]" lines). Otherwise the native runs (the default since 2026-11-16;
    // HALO2_NATIVE_LIGHT_CALLERS_TU15=1 is accepted for compatibility).
    enum class LightCallerMode {translated,native,differential};
    static LightCallerMode light_caller_mode() {
        static const auto mode=[] {
            const auto set=[](const char* name){const auto* p=std::getenv(name);return p && *p && *p!='0';};
            if(set("HALO2_REFERENCE_LIGHT_CALLERS_TU15"))return LightCallerMode::translated;
            if(set("HALO2_LIGHT_CALLERS_DIFFERENTIAL_TU15"))return LightCallerMode::differential;
            // Native by default (2026-11-16): the scripted-input differential
            // sweep (every MP map 1p/4p, campaign 01a..08b as far as they run)
            // shows no difference and no refusal at any of the sites; C0910's
            // C09EC since the continuation's sweep (Cyclotron and Colossus at
            // 4 players), C0A57 unreached (docs/native_object_factory_tracks/lights.md).
            return LightCallerMode::native;
        }();
        return mode;
    }
    static bool light_caller_site(const SourcePhysicsContactRuntimeCall& c) {
        switch(c.instruction) {
        case 0xc100fu:case 0xc3810u:case 0xc2135u:return c.target==0xc4d30u;
        case 0xc2353u:return c.target==0xc2cb0u;
        case 0xc0756u:case 0xc09ecu:case 0xc0a57u:return c.target==0xbcb70u;
        default:return false;
        }
    }
    struct LightCallerStats {
        std::uint64_t native{},compared{},matched{},differed{},refused{};
        std::map<std::string,std::uint64_t> refusals;
        std::map<std::uint32_t,std::uint64_t> sites;
        void report(const char* when) const {
            std::fprintf(stderr,"[light-callers %s] native=%llu compared=%llu matched=%llu differed=%llu refused=%llu\n",when,
                (unsigned long long)native,(unsigned long long)compared,(unsigned long long)matched,
                (unsigned long long)differed,(unsigned long long)refused);
            for(const auto& [why,n]:refusals)std::fprintf(stderr,"[light-callers refusal] x%llu %s\n",(unsigned long long)n,why.c_str());
            for(const auto& [site,n]:sites)std::fprintf(stderr,"[light-callers site] %x x%llu\n",site,(unsigned long long)n);
        }
        ~LightCallerStats(){if(native || compared || refused)report("final");}
    } light_caller_stats;
    // The native callee on the call's ABI: its stack arguments, the live FP
    // controls and the cache's object-function namespace; RET pops them.
    // The callers read no other register the originals return (their next
    // instructions write EAX, ECX, EDX and the flags before reading them):
    // C0910 reads BCB70's AL (the active byte), so BCB70 returns it there.
    void light_caller_native(SourcePhysicsContactMemory&m,const SourcePhysicsContactRuntimeCall&c,
        SourcePhysicsWorldRuntimeAbi&a) {
        if(a.x87_depth || a.active_mmx)throw FormatError("TU1.5 light caller has live x87/MMX state");
        const auto sp=a.gp[4];
        if(word(m,sp)!=c.instruction+5u)throw FormatError("TU1.5 light caller lost its original caller");
        const native_object_factory_tu15::ObjectFunctionNamespace function_names(
            source_object_function_compiled_symbol_tu15(m,0xbcbd9u,0x30005a6u)!=0x30005a6u);
        auto control=a.floating_point.value_or(fp);
        NativeTu15PhysicsFrameFp arithmetic{control.x87_control_word,a.x87_status,control.mxcsr};
        std::uint32_t pops=8u;  // C4D30, C2CB0: RET 4
        switch(c.target) {
        case 0xc4d30u:native_object_factory_tu15::light_reconnect(m,word(m,sp+4u),arithmetic);break;
        case 0xc2cb0u:native_object_factory_tu15::light_update(m,word(m,sp+4u),arithmetic.control_word,arithmetic.mxcsr);break;
        default: {
            // BCB70 (object, name, value): C0700's and C0910's value is their own local.
            native_object_factory_tu15::OriginalOutput value{word(m,sp+12u)};
            const auto active=native_object_factory_tu15::object_function_value(m,word(m,sp+4u),word(m,sp+8u),value,
                arithmetic.control_word,arithmetic.mxcsr);
            a.gp[0]=(a.gp[0]&0xffffff00u)|active;
            pops=16u;  // RET 0xC
        }
        }
        a.x87_status=arithmetic.status;control.mxcsr=arithmetic.mxcsr;a.floating_point=control;
        a.gp[4]=sp+pops;
    }
    // Returns false in the translated mode: the call continues on its
    // ordinary route (the live support unit's callee).
    bool light_caller(SourcePhysicsContactMemory&m,const SourcePhysicsContactRuntimeCall&c,
        SourcePhysicsWorldRuntimeAbi&a,const SourcePhysicsContactRecordObserver&o) {
        const auto mode=light_caller_mode();
        if(mode==LightCallerMode::translated)return false;
        ++light_caller_stats.sites[c.instruction];
        if(mode==LightCallerMode::native) {
            last_instruction=c.target;light_caller_native(m,c,a);++light_caller_stats.native;return true;
        }
        // Below the stack pointer is dead: the callee's locals and, once it
        // returns, its popped return address and arguments (BCB70's 10FB70
        // stores its slot into BCB70's own value argument). a.gp[4] is the
        // entry ESP until the original returns, its return ESP afterwards.
        const auto entry_sp=a.gp[4];
        const auto dead=[&](std::uint32_t at){return at<std::max(entry_sp,a.gp[4]) && at>=entry_sp-0x10000u;};
        std::map<std::uint32_t,std::byte> native_bytes;
        std::optional<std::string> refusal;
        auto native_abi=a;
        {
            NodeWriteJournal journal(bank);
            try{light_caller_native(m,c,native_abi);}
            catch(const std::exception& e){refusal=e.what();}
            journal.stop();
            if(!refusal)for(const auto& [at,before]:journal.undo)for(std::size_t i=0;i<before.size();++i)
                native_bytes[std::uint32_t(at+i)]=bank.view(std::uint32_t(at+i),1)[0];
            journal.rollback();
        }
        NodeWriteJournal journal(bank);
        source_run_physics_live_support_tu15(m,c.target,a,fp,services(),o);
        journal.stop();
        const auto tick=word(bank,word(bank,0x51df54u)+8u);
        if(refusal) {
            ++light_caller_stats.refused;
            if(++light_caller_stats.refusals[*refusal]==1)
                std::fprintf(stderr,"[light-callers refusal] %x at tick %u: %s\n",c.instruction,tick,refusal->c_str());
            return true;
        }
        ++light_caller_stats.compared;
        for(const auto& [at,before]:journal.undo)for(std::size_t i=0;i<before.size();++i)
            native_bytes.try_emplace(std::uint32_t(at+i),before[i]);
        unsigned differences=0;std::uint32_t first=0;
        for(const auto& [at,value]:native_bytes)
            if(!dead(at) && bank.view(at,1)[0]!=value){if(!differences++)first=at;}
        if(native_abi.gp[4]!=a.gp[4])++differences;
        if(c.target==0xbcb70u && (native_abi.gp[0]&0xffu)!=(a.gp[0]&0xffu))++differences;
        if(differences) {
            if(++light_caller_stats.differed<=16) {
                std::fprintf(stderr,"[light-callers differs] %x -> %x at tick %u: %u bytes, first %08x native=%02x original=%02x"
                    " (entry %08x args %08x %08x %08x)\n",
                    c.instruction,c.target,tick,differences,first,unsigned(std::to_integer<unsigned>(native_bytes[first])),
                    unsigned(std::to_integer<unsigned>(bank.view(first,1)[0])),entry_sp,word(m,entry_sp+4u),
                    word(m,entry_sp+8u),word(m,entry_sp+12u));
                // The differing dwords (diagnostic only).
                unsigned shown=0;std::uint32_t last=0xffffffffu;
                for(const auto& [at,value]:native_bytes) {
                    if(dead(at) || bank.view(at,1)[0]==value || (at&~3u)==last || shown>=4)continue;
                    last=at&~3u;++shown;
                    std::uint32_t native_word=0,original_word=word(m,last);
                    for(unsigned k=0;k<4;++k) {
                        const auto found=native_bytes.find(last+k);
                        const auto byte=found!=native_bytes.end()?found->second:bank.view(last+k,1)[0];
                        native_word|=std::uint32_t(std::to_integer<unsigned>(byte))<<(8u*k);
                    }
                    std::fprintf(stderr,"[light-callers differs]   %08x native=%08x original=%08x\n",last,native_word,original_word);
                }
            }
        } else ++light_caller_stats.matched;
        if(!(light_caller_stats.compared%8192u))light_caller_stats.report("progress");
        return true;
    }
    template<class Parent,class Update>
    void with_node_havok(SourcePhysicsContactMemory& m,const Parent& parent,
        const SourcePhysicsContactRecordObserver& o,Update update) {
        const auto sp=parent.gp[4];
        const native_object_factory_tu15::HavokPairContactCleanup cleanup=[&o](auto& memory,
            auto receiver,auto owner,auto scratch_end,auto& state) {
            native_tu15_cleanup_object_factory_contact(memory,receiver,owner,scratch_end,state,
                native_object_factory_tu15::havok_allocator(memory),o);
        };
        const native_object_factory_tu15::HavokModelConstraintRemoval remove_constraint=[&o](
            auto& memory,auto constraint,auto scratch,auto& state) {
            const auto services=native_tu15_bind_model_constraint_removal(memory,0u,scratch,0x200u,o);
            native_tu15_remove_model_constraint(memory,constraint,state,0u,services,o);
        };
        const native_object_factory_tu15::HavokVehicleShapeRefresh refresh_vehicle=[&](
            auto component,auto body,auto rows,bool active,auto& state) {
            constexpr std::uint32_t call_site=0x1d7458u,return_site=0x1d745du;
            // The native callers keep their locals on the host. Reserve
            // source stack space below their frame for the aligned vehicle
            // descriptor and 1DDBF0's 0x4E84-byte group workspace.
            const auto frame=(sp-0x400u)&~15u;
            if(sp<0x60006000u || sp>=0x60100000u)
                throw FormatError("TU1.5 vehicle refresh requires an owned World stack");
            auto child=node_parent_packet(parent);
            child.gp[0]=child.gp[6]=component;
            child.gp[1]=child.gp[2]=1u;
            child.gp[3]=body;
            child.gp[4]=frame-4u;
            child.gp[7]=rows;
            // 1D7416 tests the active header bit before the vehicle jump.
            child.eflags=(child.eflags&~0x8d5u)|(active?0u:0x44u);
            child.x87_status=state.status;
            const SourcePhysicsFactoryFloatingPoint controls{state.control_word,state.mxcsr};
            child.floating_point=controls;
            physics_step_detail::w(m,o,call_site,child.gp[4],4u,return_site);
            source_run_physics_live_support_tu15(m,0x1dd9a0u,child,controls,services(),o);
            if(child.gp[4]!=frame)
                throw FormatError("TU1.5 vehicle refresh returned an unbalanced frame");
            state.status=child.x87_status;
            if(child.floating_point)state.mxcsr=child.floating_point->mxcsr;
        };
        const native_object_factory_tu15::HavokComponentRemovalScope live_havok(
            &cleanup,&remove_constraint,&refresh_vehicle);
        update();
    }
#ifdef HALO2_NATIVE_FRAME_TICK
    // 118096 alone can run the live 2835B0 sampler. WorldState always
    // publishes floating-point controls, so admission needs only its live
    // depth and MMX alias and never has to serialize the register file.
    void node_rebuild_from_device(const physics_world_runtime_detail::WorldState& parent,
        std::uint32_t object,NativeTu15PhysicsFrameFp& arithmetic) {
        with_node_animation(parent,arithmetic,[&] {
            with_node_havok(bank,parent,{},[&] {
                std::optional<native_frame_codec::Scope> sample;
                if(!native_frame_nodes::Provider::current && !native_frame_codec::Provider::current &&
                   !body_pose_publication_active && !parent.fp.count && !parent.active_mmx &&
                   unobserved_render_context(1)) {
                    const auto owner=effect_frame_owner();
                    sample.emplace(native_frame_codec::Owner{bank,mutations.serial,&main_receipts,owner.unwatched});
                }
                native_object_factory_tu15::object_rebuild_nodes(bank,object,arithmetic);
            });
        });
    }
    // B959C and both BE850 calls carry the live object and have already
    // published the source stack. Keep each owner's lookup and request
    // scopes separate across any intervening type or cluster callback.
    template<class Parent>
    void node_rebuild_from_parent(const Parent& parent,std::uint32_t object,
        NativeTu15PhysicsFrameFp& arithmetic) {
        with_node_animation(parent,arithmetic,[&] {
            with_node_havok(bank,parent,{},[&] {
                native_object_factory_tu15::object_rebuild_nodes(bank,object,arithmetic);
            });
        });
    }
    template<class Parent>
    bool move_nodes_from_parent(const Parent& parent,std::uint32_t object,
        NativeTu15PhysicsFrameFp& arithmetic,bool bounds) {
        bool changed=false;
        with_node_animation(parent,arithmetic,[&] {
            if(!bounds)
                native_object_factory_tu15::object_update_node_matrices(bank,object,arithmetic);
            else with_node_havok(bank,parent,{},[&] {
                changed=native_object_factory_tu15::object_update_bounds(bank,object,arithmetic);
            });
        });
        return changed;
    }
    template<class Parent,class Update>
    void with_node_animation(const Parent& parent,NativeTu15PhysicsFrameFp& arithmetic,Update update) {
        const native_object_factory_tu15::ObjectFunctionNamespace function_names(
            source_object_function_compiled_symbol_tu15(bank,0xbcbd9u,0x30005a6u)!=0x30005a6u);
        const native_object_factory_tu15::weapon_animation::QueryNamespace animation_names(cache_owner.is_mcc());
        const auto reader=node_resource_reader();
        const native_object_factory_tu15::AnimationResourceReaderScope reading(reader);
        const auto requester=node_resource_requester(parent,arithmetic);
        const native_object_factory_tu15::AnimationResourceRequesterScope requesting(bank,requester,false);
        update();
    }
#endif
    template<class Parent,class Update>
    void with_first_person_residuals(SourcePhysicsContactMemory& m,const Parent& a,
        const SourcePhysicsContactRecordObserver& o,const SourcePhysicsFactoryFloatingPoint& control,
        NativeTu15PhysicsFrameFp& arithmetic,bool sampling,Update update) {
        const auto sp=a.gp[4];
        // 16A4DD, 16AD45: user, slot; RET 8. 169C46: user; RET 4. 169863:
        // EAX key; user, slot, stop sound; RET 0xC. Their residual
        // owners outside the object factory (17A570 effects, 171440
        // resource prediction, 128E70 sound stop, 18BE50 event sound)
        // run through their own call sites, on a frame below the
        // callers' dead locals, with the native's current FP controls.
        const auto residual=[&](std::uint32_t site,std::uint32_t target,std::initializer_list<std::uint32_t> args,
            const std::function<void(SourcePhysicsWorldRuntimeAbi&)>& registers) {
            auto b=node_parent_packet(a);
            const auto frame=(sp-0x400u)&~15u;
            std::uint32_t at=frame;
            for(const auto arg:args){put(m,at,arg);at+=4u;}
            put(m,frame-4u,site+5u);
            b.gp[4]=frame-4u;
            registers(b);
            b.x87_status=arithmetic.status;
            auto controls=control;controls.mxcsr=arithmetic.mxcsr;controls.x87_control_word=arithmetic.control_word;
            b.floating_point=controls;
            required_entry(m,{site,target,false},b,o);
            if(b.gp[4]!=at)throw FormatError("TU1.5 native first-person residual returned an unbalanced frame");
            arithmetic.status=b.x87_status;
            if(b.floating_point)arithmetic.mxcsr=b.floating_point->mxcsr;
            return b.gp[0];
        };
        native_object_factory_tu15::FirstPersonResiduals residuals;
        residuals.effects=[&](std::uint32_t user,std::uint32_t object,bool attach) {
            residual(attach?0x16b237u:0x16b223u,0x17a570u,{user,object,attach?1u:0u},
                [&](auto& b){b.gp[3]=a.gp[3];b.gp[7]=object;});
        };
        residuals.predict=[&](std::uint32_t block) {
            residual(0x16b30au,0x171440u,{block},[&](auto& b){b.gp[3]=a.gp[3];b.gp[7]=a.gp[7]&0xffff0000u;});
        };
        residuals.sound_stop=[&](std::uint32_t sound) {
            residual(0x169a7du,0x128e70u,{},[&](auto& b){b.gp[3]=sound;b.gp[7]=a.gp[7];});
        };
        // 169BA2's 169C02: EAX [0x474D08], ECX [0x474CE8], EBX sound;
        // object, -1, 1.0; the sound handle in EAX.
        residuals.sound_start=[&](std::uint32_t sound,std::uint32_t object,std::uint32_t position,std::uint32_t direction) {
            return residual(0x169c02u,0x18be50u,{object,0xffffffffu,0x3f800000u},
                [&](auto& b){b.gp[0]=position;b.gp[1]=direction;b.gp[3]=sound;});
        };
        // The translated 16A4DD publishes its inputs to the private FP
        // context's composition observer at entry (169C46's 16A47E
        // return). The native update does the same before each native
        // sampler call, in native mode only (the differential's
        // original run publishes them itself).
        if(sampling)residuals.sampler_entry=[&](std::uint32_t user,std::uint32_t slot) {
            auto b=node_parent_packet(a);
            // The sampler sees the original entry controls even if an
            // intervening resource or sound call changed the host controls.
            if constexpr(!std::is_same_v<Parent,SourcePhysicsWorldRuntimeAbi>)b.floating_point=control;
            const auto frame=(sp-0x400u)&~15u;
            put(m,frame,0x16a47eu);put(m,frame+4u,user);put(m,frame+8u,slot);
            b.gp[4]=frame;
            SourceFirstPersonCompositionObserverTu15::entry(m,b);
        };
        const native_object_factory_tu15::FirstPersonResidualScope binding(residuals);
        update();
    }
    static bool first_person_update_reference() {
        static const bool reference=[]{const auto* p=std::getenv("HALO2_REFERENCE_FIRST_PERSON_UPDATE_TU15");return p && *p && *p!='0';}();
        return reference;
    }
#ifdef HALO2_NATIVE_FRAME_TICK
    void first_person_from_parent(const physics_world_runtime_detail::WorldState& parent,
        const native_first_person_transfer::Arguments& args,NativeTu15PhysicsFrameFp& arithmetic) {
        const SourcePhysicsFactoryFloatingPoint control{arithmetic.control_word,arithmetic.mxcsr};
        const bool sync=args.caller==native_first_person_transfer::Caller::update;
        with_node_animation(parent,arithmetic,[&] {
            with_first_person_residuals(bank,parent,{},control,arithmetic,sync,[&] {
                if(sync)native_object_factory_tu15::first_person_update(bank,args.user,arithmetic);
                else native_object_factory_tu15::first_person_state(bank,parent.gp[0],args.user,args.slot,
                    (args.stop&0xffu)!=0,arithmetic);
            });
        });
    }
#endif
    void node_rebuild_native(SourcePhysicsContactMemory&m,const SourcePhysicsContactRuntimeCall&c,
        SourcePhysicsWorldRuntimeAbi&a,const SourcePhysicsContactRecordObserver&o,bool publish=false) {
        if(a.x87_depth || a.active_mmx)throw FormatError("TU1.5 node rebuild call has live x87/MMX state");
        // The bank's MCC object-function names (the translated callbacks'
        // compiled-literal join): the native callbacks compare through it.
        const native_object_factory_tu15::ObjectFunctionNamespace function_names(
            source_object_function_compiled_symbol_tu15(m,0xbcbd9u,0x30005a6u)!=0x30005a6u);
        // The cache's first-person animation key names (the translated
        // 1D5320's query scopes, SourceWeaponAnimationQuerySymbolsTu15): the
        // native first-person lookups search through them.
        const native_object_factory_tu15::weapon_animation::QueryNamespace animation_names(cache_owner.is_mcc());
        const auto sp=a.gp[4];
        if(word(m,sp)!=c.instruction+5u)throw FormatError("TU1.5 node rebuild lost its original caller");
        const auto object=word(m,sp+4u);
        auto control=a.floating_point.value_or(fp);
        NativeTu15PhysicsFrameFp arithmetic{control.x87_control_word,a.x87_status,control.mxcsr};
        const auto reader=node_resource_reader();
        const native_object_factory_tu15::AnimationResourceReaderScope reading(reader);
        const auto requester=node_resource_requester(a,arithmetic,o);
        const native_object_factory_tu15::AnimationResourceRequesterScope requesting(m,requester,(a.eflags&0x400u)!=0);
        if(c.target==0xbf0c0u)native_object_factory_tu15::object_update_node_matrices(m,object,arithmetic);
        else if(c.target==0xbff20u || c.target==0xbf050u) {
            with_node_havok(m,a,o,[&] {
                if(c.target==0xbf050u) {
#ifdef HALO2_NATIVE_FRAME_TICK
                    // The live device sampler also uses 2835B0, without the
                    // presentation owner or any of its deferred node outputs.
                    std::optional<native_frame_codec::Scope> sample;
                    if(c.instruction==0x118096u && publish && !o && &m==&bank &&
                       !native_frame_nodes::Provider::current && !native_frame_codec::Provider::current &&
                       !body_pose_publication_active && unobserved_render_root(a)) {
                        const auto owner=effect_frame_owner();
                        sample.emplace(native_frame_codec::Owner{bank,mutations.serial,&main_receipts,owner.unwatched});
                    }
#endif
                    native_object_factory_tu15::object_rebuild_nodes(m,object,arithmetic);
                }
                else {
                    const bool changed=native_object_factory_tu15::object_update_bounds(m,object,arithmetic);
                    a.gp[0]=(a.gp[0]&0xffffff00u)|(changed?1u:0u);
                }
            });
        } else if(c.target==0x1d5840u) {
            // 1D5840: manager, -, weight, mask, orientations, -, -; ESI count; RET 0x1C.
            native_object_factory_tu15::animation_sample_channels(m,object,word(m,sp+12u),word(m,sp+16u),word(m,sp+20u),
                a.gp[6],arithmetic);
        } else if(c.target==0xbf9a0u) {
            // BF9A0: object, -, manager, mask, count, orientations; RET 0x18.
            native_object_factory_tu15::object_function_overlays(m,object,word(m,sp+12u),word(m,sp+16u),word(m,sp+20u),
                word(m,sp+24u),arithmetic);
        } else if(c.target==0x1cf3b0u) {
            // 1CF3B0: ESI channel; yaw, pitch, weight, mask, count, orientations; RET 0x18.
            native_object_factory_tu15::animation_aim_channel(m,a.gp[6],word(m,sp+4u),word(m,sp+8u),word(m,sp+12u),
                word(m,sp+16u),word(m,sp+20u),word(m,sp+24u),arithmetic);
        } else if(c.target==0x1cf210u) {
            // 1CF210: EBX channel; weight, mask, count, orientations; RET 0x10.
            native_object_factory_tu15::animation_sample_channel(m,a.gp[3],word(m,sp+4u),word(m,sp+8u),word(m,sp+12u),
                word(m,sp+16u),arithmetic);
        } else if(c.target==0x16a4ddu || c.target==0x169c46u || c.target==0x16ad45u || c.target==0x169863u) {
            with_first_person_residuals(m,a,o,control,arithmetic,publish && c.target==0x169c46u,[&] {
                if(c.target==0x16a4ddu)
                    native_object_factory_tu15::first_person_animation(m,word(m,sp+4u),word(m,sp+8u),arithmetic);
                else if(c.target==0x16ad45u)
                    native_object_factory_tu15::first_person_rebuild(m,word(m,sp+4u),word(m,sp+8u),arithmetic);
                else if(c.target==0x169863u) {
                    native_object_factory_tu15::first_person_state(m,a.gp[0],word(m,sp+4u),word(m,sp+8u),
                        (word(m,sp+12u)&0xffu)!=0,arithmetic);
                }
                else native_object_factory_tu15::first_person_update(m,word(m,sp+4u),arithmetic);
            });
        } else {
            // BFB90: EAX count, ECX mask, EDX object; stack mode, manager,
            // orientations; RET 0xC.
            native_object_factory_tu15::object_sample_animation(m,a.gp[2],word(m,sp+4u),word(m,sp+8u),word(m,sp+12u),
                a.gp[0],a.gp[1],arithmetic);
        }
        a.x87_status=arithmetic.status;control.mxcsr=arithmetic.mxcsr;a.floating_point=control;
        const auto pops=c.target==0xbfb90u?16u:c.target==0x1d5840u?0x20u:c.target==0xbf9a0u || c.target==0x1cf3b0u?0x1cu:
            c.target==0x1cf210u?0x14u:c.target==0x16a4ddu || c.target==0x16ad45u?0xcu:c.target==0x169863u?0x10u:8u;  // 169C46: RET 4
        a.gp[4]=sp+pops;  // RET 0xC / 0x1C / 0x18 / 0x10 / RET 4
    }
    void node_rebuild_call(SourcePhysicsContactMemory&m,const SourcePhysicsContactRuntimeCall&c,
        SourcePhysicsWorldRuntimeAbi&a,const SourcePhysicsContactRecordObserver&o,bool birth) {
        const auto original=[&](SourcePhysicsWorldRuntimeAbi& state) {
            // 16A4DD belongs to the sandbox special unit; every other bound
            // target to the physics live support unit.
            if(c.target==0x16a4ddu || c.target==0x169c46u)source_run_sandbox_special_tu15(m,c.target,state,fp,services(),o);
            else if(c.target==0x16ad45u || c.target==0x169863u) {
                // Their owners' own route (the required entry without this
                // interception).
                node_rebuild_bypass=true;required_entry_original(m,c,state,o);
            }
            else source_run_physics_live_support_tu15(m,c.target,state,fp,services(),o);
        };
        auto mode=node_rebuild_mode(birth);
        // The native first-person update (169C46 at 168D55) and the 16B7F5
        // state entry (169863) are native by default since 2026-11-16: the
        // weapon track's lookups search the cache's first-person key names
        // (weapon_animation::QueryNamespace, opened in node_rebuild_native),
        // and the scripted-input differential sweep shows no difference
        // (docs/native_object_factory_tracks/nodebuild.md).
        // HALO2_REFERENCE_FIRST_PERSON_UPDATE_TU15=1 keeps their translated
        // routes; HALO2_NATIVE_FIRST_PERSON_UPDATE_TU15 is accepted for
        // compatibility. The differential compares them in every mode.
        if(mode==NodeRebuildMode::native && first_person_update_reference() && (c.target==0x169c46u || c.target==0x169863u))
            mode=NodeRebuildMode::translated;
        if(mode==NodeRebuildMode::translated){original(a);return;}
        ++node_rebuild_stats.sites[c.instruction];
        if(mode==NodeRebuildMode::native) {
            // The translated 16A4DD publishes its inputs to the private FP
            // context's composition observer at entry; the native does the
            // same (the differential's original run publishes them itself).
            if(c.target==0x16a4ddu)SourceFirstPersonCompositionObserverTu15::entry(m,a);
            last_instruction=c.target;node_rebuild_native(m,c,a,o,true);++node_rebuild_stats.native;return;
        }
        struct Journal {
            SourceRuntimeMemory &bank;std::vector<std::pair<std::uint32_t,std::vector<std::byte>>> undo;bool recording=true;
            explicit Journal(SourceRuntimeMemory &b):bank(b) {
                source_runtime_register_write_observer(bank,this,[this](std::uint32_t at,std::size_t bytes) {
                    const auto before=bank.view(at,bytes);undo.emplace_back(at,std::vector<std::byte>(before.begin(),before.end()));
                });
            }
            void stop(){if(recording)source_runtime_unregister_write_observer(bank,this);recording=false;}
            void rollback(){stop();for(auto it=undo.rbegin();it!=undo.rend();++it)bank.write(it->first,it->second);}
            ~Journal(){stop();}
        };
        const auto entry_esp=a.gp[4];
        // Below the stack pointer is dead: the callee's locals and, once it
        // returns, its own popped return address and arguments (16A4DD
        // reuses its user slot for the shown rounds). a.gp[4] is the entry
        // ESP until the original returns, its return ESP afterwards.
        const auto dead=[&](std::uint32_t at){return at<std::max(entry_esp,a.gp[4]) && at>=entry_esp-0x10000u;};
        std::map<std::uint32_t,std::byte> native_bytes;
        std::optional<std::string> refusal;
        auto native_abi=a;
        // HALO2_NODE_REBUILD_DIFF_TRACE=1: on a difference, print both
        // ordered store sequences (outside the dead stack) from their first
        // divergence (diagnostic only).
        static const bool trace=[]{const auto* p=std::getenv("HALO2_NODE_REBUILD_DIFF_TRACE");return p && *p && *p!='0';}();
        struct Store{std::uint32_t at;std::vector<std::byte> value;};
        const auto stores=[&](const std::vector<std::pair<std::uint32_t,std::vector<std::byte>>>& undo,
            const std::function<std::byte(std::uint32_t)>& final_byte) {
            std::vector<Store> out;std::map<std::uint32_t,std::byte> later;
            for(auto it=undo.rbegin();it!=undo.rend();++it) {
                Store st{it->first,std::vector<std::byte>(it->second.size())};
                for(std::size_t i=0;i<it->second.size();++i) {
                    const auto at=std::uint32_t(it->first+i);
                    const auto found=later.find(at);
                    st.value[i]=found!=later.end()?found->second:final_byte(at);
                    later[at]=it->second[i];
                }
                if(!dead(it->first))out.push_back(std::move(st));
            }
            std::reverse(out.begin(),out.end());
            return out;
        };
        std::vector<Store> native_stores;
        auto& debug_log=native_object_factory_tu15::node_rebuild_debug_log();
        debug_log.enabled=trace;debug_log.text.clear();
        {
            TemporaryAnimationReads reads(*this);
            Journal journal(bank);
            try{node_rebuild_native(m,c,native_abi,o);}
            catch(const std::exception& e){refusal=e.what();}
            journal.stop();
            if(!refusal)for(const auto& [at,before]:journal.undo)for(std::size_t i=0;i<before.size();++i)
                native_bytes[std::uint32_t(at+i)]=bank.view(std::uint32_t(at+i),1)[0];
            if(trace && !refusal)native_stores=stores(journal.undo,[&](std::uint32_t at){return bank.view(at,1)[0];});
            journal.rollback();
        }
        Journal journal(bank);
        original(a);
        journal.stop();
        const auto print_trace=[&] {
            const auto original_stores=stores(journal.undo,[&](std::uint32_t at){return bank.view(at,1)[0];});
            // Compare byte by byte (store widths may differ: MOVAPS against
            // MOVLPS/MOVHPS), then report the store holding that byte.
            const auto flat=[](const std::vector<Store>& list) {
                std::vector<std::pair<std::uint32_t,std::size_t>> out;
                for(std::size_t i=0;i<list.size();++i)for(std::size_t b=0;b<list[i].value.size();++b)
                    out.emplace_back(std::uint32_t(list[i].at+b),i);
                return out;
            };
            const auto nf=flat(native_stores),of=flat(original_stores);
            std::size_t byte=0;
            const auto value_of=[](const std::vector<Store>& list,const std::pair<std::uint32_t,std::size_t>& e) {
                return list[e.second].value[e.first-list[e.second].at];
            };
            while(byte<nf.size() && byte<of.size() && nf[byte].first==of[byte].first &&
                  value_of(native_stores,nf[byte])==value_of(original_stores,of[byte]))++byte;
            std::size_t k=byte<nf.size()?nf[byte].second:native_stores.size();
            const std::size_t ko=byte<of.size()?of[byte].second:original_stores.size();
            const auto dump=[&](const char* who,const std::vector<Store>& list) {
                for(std::size_t i=k>16?k-16:0;i<list.size() && i<k+12;++i) {
                    std::string bytes;char text[4];
                    for(auto b:list[i].value){std::snprintf(text,sizeof text,"%02x",unsigned(std::to_integer<unsigned>(b)));bytes+=text;}
                    std::fprintf(stderr,"[node-rebuild trace] %s #%zu %08x %s%s\n",who,i,list[i].at,bytes.c_str(),i==k?" <":"");
                }
            };
            std::fprintf(stderr,"[node-rebuild trace] %x first divergence at byte %zu: store %zu of %zu native / %zu of %zu original\n",
                c.target,byte,k,native_stores.size(),ko,original_stores.size());
            dump("native",native_stores);
            k=ko;dump("original",original_stores);
            for(std::size_t at=0;at<debug_log.text.size();) {
                const auto end=debug_log.text.find('\n',at);
                std::fprintf(stderr,"[node-rebuild note] %s\n",debug_log.text.substr(at,end-at).c_str());
                if(end==std::string::npos)break;
                at=end+1;
            }
        };
        if(refusal) {
            ++node_rebuild_stats.refused;
            if(++node_rebuild_stats.refusals[*refusal]==1)
                std::fprintf(stderr,"[node-rebuild refusal] %x at tick %u: %s\n",c.target,word(m,word(m,0x51df54u)+8u),refusal->c_str());
            return;
        }
        ++node_rebuild_stats.compared;
        for(const auto& [at,before]:journal.undo)for(std::size_t i=0;i<before.size();++i)
            native_bytes.try_emplace(std::uint32_t(at+i),before[i]);
        unsigned differences=0;std::uint32_t first=0;
        for(const auto& [at,value]:native_bytes)
            if(!dead(at) && bank.view(at,1)[0]!=value){if(!differences++)first=at;}
        if(c.target==0xbff20u && (native_abi.gp[0]&0xffu)!=(a.gp[0]&0xffu))++differences;
        if(native_abi.gp[4]!=a.gp[4])++differences;
        if(differences) {
            if(++node_rebuild_stats.differed<=16) {
                std::fprintf(stderr,"[node-rebuild differs] %x object %08x: %u bytes, first %08x native=%02x original=%02x\n",
                    c.target,word(m,entry_esp+4u),differences,first,
                    unsigned(std::to_integer<unsigned>(native_bytes.count(first)?native_bytes[first]:std::byte{})),
                    unsigned(std::to_integer<unsigned>(bank.view(first,1)[0])));
                if(trace && node_rebuild_stats.differed<=4)print_trace();
            }
        } else ++node_rebuild_stats.matched;
        if(!(node_rebuild_stats.compared%8192u))node_rebuild_stats.report("progress");
    }
    NativeCampaignAiBipedRefreshScratchBindingTu15 bind_ai_query_scratch(
        const char *gap_error,const char *extent_error) {
        const auto query_data=bank.find_unowned_range(0x60100000u,0x61000000u,
            NativeCampaignAiBipedRefreshScratchBindingTu15::bytes,16u);
        if(!query_data)throw FormatError(gap_error);
        static const bool reference=[] {
            const auto* value=std::getenv("HALO2_REFERENCE_AI_SCRATCH_REGION_SCAN");
            return value && *value && *value!='0';
        }();
        if(!reference)return {bank,*query_data};
        std::vector<NativeTu15ContactPrivateRange> retained;
        bank.visit_region_metadata([&](const auto &region) {
            if(region.bytes>0xffffffffull)throw FormatError(extent_error);
            retained.push_back({region.address,std::uint32_t(region.bytes)});
        });
        return {bank,*query_data,retained};
    }
    // Both the typed request and the World callback capture the same
    // pre-submit location and emitter. Only a successful return may notify
    // the mixer or change the loop's completion byte.
    template<class Submit>
    void deliver_loop_sound_request(SourcePhysicsContactMemory& m,SourcePhysicsWorldRuntimeAbi& a,
        std::uint32_t site,SourceLoopSoundRequestTu15& request,Submit submit) {
        m.read(request.arguments[4],request.location);
        if(site==0x18d7fau || site==0x18d93bu) {
            const auto loop=record(word(m,0x4f9b5cu),request.arguments[2]);
            if(loop && (word(m,loop+3u,1)&15u)==1u) {
                if(word(m,loop+0xcu)!=request.arguments[0])
                    throw FormatError("Original attached loop lost its definition owner");
                request.emitter_owner=word(m,loop+0x10u);
            }
        }
        submit();
        // 18D5A0 frees a row when 220C60 returns true (AL).
        bool finished=false;
        if(loop_sound_finished && (site==0x18d7fau || site==0x18d93bu) && !(a.gp[0]&0xffu)) {
            SourceExecutionObserverScope read_only(bank);finished=loop_sound_finished(request);
        }
        if(finished)a.gp[0]=(a.gp[0]&~0xffu)|1u;
        SourceExecutionObserverScope read_only(bank);
        loop_sound_request_observer(request);
    }
    void required_entry_original(SourcePhysicsContactMemory&m,const SourcePhysicsContactRuntimeCall&c,
        SourcePhysicsWorldRuntimeAbi&a,const SourcePhysicsContactRecordObserver&o) {
#ifdef HALO2_ACCOUNT_REQUIRED_CALLS
        execution_accounting::RequiredCall required_access(c.instruction,c.target,c.tail,&m,a.gp[4],&last_instruction);
        execution_accounting::RequiredRegisters changed_registers(required_access,a);
#endif
        if(&m!=&bank)throw std::runtime_error("TU1.5 live world bank owner differs");
#ifdef HALO2_NATIVE_FRAME_TICK
        // The type walk published both source words before dispatch. Keep
        // required-call accounting and the original per-owner child bindings.
        if(c.instruction==0x10dd5bu && native_type_update::Pending::current &&
           !node_rebuild_bypass && !c.tail && !o && image==SourcePhysicsContactImage::TitleUpdate15) {
            const auto &owner=services();
            const auto permit=effect_frame_owner();
            if(valid_frame_transfer(this,permit,owner) &&
               native_type_update::Pending::enter(m,owner,c,a,last_instruction)) {
                native_frame_updates::with_children(*this,permit,owner,c.target,a.gp[4],fp,[&] {
                    if(c.target==native_type_update::death)
                        source_run_death_cycle_runtime_tu15(m,c.target,a,fp,owner,o);
                    else source_run_scene_device_constructor_tu15(m,c.target,a,fp,owner,o);
                });
                return;
            }
        }
#endif
        if(node_rebuild_bypass)node_rebuild_bypass=false;
        else if(bool birth=false;image==SourcePhysicsContactImage::TitleUpdate15 && !c.tail && node_rebuild_site(c,birth)) {
            node_rebuild_call(m,c,a,o,birth);return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && !c.tail && light_caller_site(c) && light_caller(m,c,a,o))return;
        if(image==SourcePhysicsContactImage::TitleUpdate15) {
            if(!c.tail && (c.target==native_tu15_isotropic_motion::accumulator_entry ||
                           c.target==native_tu15_isotropic_motion::integrate_entry)) {
                last_instruction=c.target;
                physics_step_detail::FpScope controls(a.floating_point.value_or(fp));
                physics_world_runtime_detail::WorldState state(m,o,services(),image);
                state.load(a);
                try {
                    native_tu15_isotropic_motion::MotionStep step(state);
                    if(c.target==native_tu15_isotropic_motion::integrate_entry)step.integrate();
                    else step.build_accumulator();
                } catch(...) {
                    a=state.save();
                    throw;
                }
                a=state.save();
                return;
            }
            // The fixed-result owners have identical call and tail entries.
            // Keep the required-call boundary above, including observation
            // scopes, and avoid searching the remaining provider registry.
            if(const auto value=native_object_queries::result_for(c.target);
               value && native_object_queries::admitted(image)) {
                native_object_queries::required_result(m,a,fp,services(),o,c.target,value);
                return;
            }
            constexpr auto &sort_calls=native_crt_qsort_detail::cmp_sites;
            const bool sort_compare=(c.target==0x26cf00u || c.target==0x1a61e0u) &&
                (c.instruction==c.target || c.instruction==0x32b512u ||
                 std::ranges::find(sort_calls,c.instruction,&native_crt_qsort_detail::CmpCallSite::call_pc)
                    !=std::ranges::end(sort_calls));
            const bool level_lookup=c.target==0x1a5e30u &&
                (c.instruction==c.target || c.instruction==0x1a61e8u || c.instruction==0x1a61f6u);
            const bool binary_search=c.target==0x140850u &&
                (c.instruction==c.target || c.instruction==0x1a6199u);
            const bool search_compare=c.target==0x1a6010u &&
                (c.instruction==c.target || c.instruction==0x140873u);
            if(!c.tail && (sort_compare || level_lookup || binary_search || search_compare)) {
                last_instruction=c.target;
                physics_step_detail::FpScope controls(a.floating_point.value_or(fp));
                physics_world_runtime_detail::WorldState state(m,o,services(),image);
                state.load(a);
                const auto required=[](auto &frame,auto target,auto site){frame.required(site,target,false);};
                try {
                    if(binary_search)native_tu15_dword_binary_search::search<false>(state,required);
                    else if(search_compare)native_tu15_dword_binary_search::subtract_values<false>(state);
                    else if(level_lookup)native_tu15_level_handle_comparator::find_scenario_row<false>(state);
                    else if(c.target==0x1a61e0u)
                        native_tu15_level_handle_comparator::compare_scenario_rows<false>(state,required);
                    else native_tu15_crt_signed_row_comparator::run<false>(state);
                } catch (...) {
                    a=state.save();
                    throw;
                }
                a=state.save();
                return;
            }
            if(!c.tail && !o && !(a.eflags&0x400u) &&
               c.instruction==0x1ec855u && c.target==0x26c600u) {
                const auto &active=services();
                if(active.immutable_instruction_cursor.identifies(active) &&
                   WorldRequiredOwner::matches(active.required_owner,this) &&
                   !execution_inputs && !instruction_census_path()) {
                    last_instruction=c.target;
                    native_campaign_ai_order_reset_assignment_tu15(m,a);return;
                }
            }
            if(!c.tail && !o && c.instruction==0x1ec8acu && c.target==0x1eb590u) {
                last_instruction=c.target;
                native_campaign_ai_order_reset_camouflage_tu15(m,a);return;
            }
            if(!c.tail && !o && c.instruction==0x20b285u && c.target==0x29b450u) {
                last_instruction=c.target;
                native_campaign_ai_squad_order_script_call_tu15(m,a,services().required_owner);return;
            }
            if(c.target==0x2a2aa0u && vehicle_candidates_tu15::admits(m,c,a)) {
                const SourcePhysicsWorldRuntimeServices::RequiredOwner angle =
                    [this](auto &memory,const auto &call,auto &state,const auto &observe) {
                        const auto frame=memory.try_read_view(state.gp[4],4u);
                        if(&memory!=&bank || call.tail || call.target!=0x32ccd8u ||
                           (call.instruction!=0x2a2dc4u && call.instruction!=0x2a2eabu) ||
                           !frame || Bytes(*frame).u32(0)!=call.instruction+5u ||
                           state.x87_depth!=1 || !state.floating_point)
                            throw std::runtime_error("TU1.5 vehicle candidates lost the retained angle call");
                        source_run_ai_frame_tu15(memory,call.target,state,*state.floating_point,services(),observe);
                    };
                last_instruction=c.target;
                const auto resumed=vehicle_candidates_tu15::native_campaign_ai_vehicle_movement_candidates_tu15(m,a,angle,o);
                if(resumed!=0x2a432cu)
                    throw std::runtime_error("TU1.5 vehicle candidates lost the retained 2A432C continuation");
                return;
            }
            if(c.target==0x2a3170u && vehicle_steering_tu15::admits(m,c,a)) {
                const SourcePhysicsWorldRuntimeServices::RequiredOwner steering_child =
                    [this](auto &memory,const auto &call,auto &state,const auto &observe) {
                        const auto frame=memory.try_read_view(state.gp[4],4u);
                        if(&memory!=&bank || call.tail || !frame ||
                           Bytes(*frame).u32(0)!=call.instruction+5u || !state.floating_point)
                            throw std::runtime_error("TU1.5 vehicle steering lost the retained child frame");
                        const auto site=call.instruction;
                        const bool transform=call.target==0x218a40u && (site==0x2a324cu || site==0x2a325eu);
                        const bool sweep=call.target==0x2762a0u &&
                            (site==0x2a3372u || site==0x2a33abu || site==0x2a3870u ||
                             site==0x2a38d0u || site==0x2a3969u);
                        if((transform || sweep) && state.x87_depth==0u) {
                            source_run_ai_frame_tu15(memory,call.target,state,*state.floating_point,services(),observe);
                            return;
                        }
                        if((site==0x2a3575u && call.target==0x32b0c6u && state.x87_depth==0u) ||
                           (site==0x2a357du && call.target==0x32cc0cu && state.x87_depth==1u)) {
                            source_run_physics_live_support_tu15(memory,call.target,state,*state.floating_point,services(),observe);
                            return;
                        }
                        throw std::runtime_error("TU1.5 vehicle steering requires its authentic child owner");
                    };
                last_instruction=c.target;
                if(vehicle_steering_tu15::run(m,a,steering_child,o)!=0x2a4410u)
                    throw std::runtime_error("TU1.5 vehicle steering lost the retained 2A4410 continuation");
                return;
            }
            if(c.target==0x2a3ea0u && !o && !first_person_phase_active && !weapon_effect_phase_active &&
               !execution_inputs && !instruction_census_path() &&
               services().instruction_cursor.position==&last_instruction &&
               std::this_thread::get_id()==main_thread && vehicle_movement_tu15::admits(m,c,a)) {
                const SourcePhysicsWorldRuntimeServices::RequiredOwner movement_child =
                    [this](auto &memory,const auto &call,auto &state,const auto &observe) {
                        const auto frame=memory.try_read_view(state.gp[4],4u);
                        if(&memory!=&bank || call.tail || !frame ||
                           Bytes(*frame).u32(0)!=call.instruction+5u || !state.floating_point)
                            throw std::runtime_error("TU1.5 vehicle motion lost its retained child frame");
                        const auto site=call.instruction;
                        const auto target=call.target;
                        if(site==0x2a3ee6u && target==0x1ed700u) {
                            native_campaign_ai_character_property_call_tu15(memory,target,state);
                            return;
                        }
                        if((site==0x2a4002u && target==0x32ccd8u) ||
                           (site==0x2a4074u && target==0xbbe00u) ||
                           (site==0x2a4634u && target==0x30bd0u) ||
                           (site==0x2a4686u && target==0x2b3e0u)) {
                            source_run_ai_frame_tu15(memory,target,state,*state.floating_point,services(),observe);
                            return;
                        }
                        if(site==0x2a40b5u && target==0x275e90u) {
                            native_campaign_ai_actor_path_query_call_tu15(memory,target,state,observe,
                                [this,&memory,&observe](auto point_site,auto point_target,auto &point_state) {
                                    if(point_site!=0x275d8bu || point_target!=0xf35d0u ||
                                       word(memory,point_state.gp[4])!=0x275d90u)
                                        throw NativeCampaignAiPerformRequiredOwnerTu15(point_site,point_target);
                                    source_run_scene_device_constructor_tu15(memory,point_target,point_state,
                                        point_state.floating_point.value_or(fp),services(),observe);
                                });
                            return;
                        }
                        if(site==0x2a40d5u && target==0x201a20u) {
                            physics_step_detail::FpScope scope(*state.floating_point);
                            physics_world_runtime_detail::WorldState waypoint(memory,observe,services(),image);
                            waypoint.load(state);
                            const auto radius=[this,&memory,&observe](auto &radius_state) {
                                auto packet=radius_state.save();
                                auto radius_services=services();
                                radius_services.required_owner=[this](auto &child_memory,const auto &child,
                                                                     auto &child_state,const auto &child_observe) {
                                    if(&child_memory==&bank && !child.tail && child.instruction==0x1ebc35u &&
                                       child.target==0x1ed700u && word(child_memory,child_state.gp[4])==0x1ebc3au) {
                                        native_campaign_ai_character_property_call_tu15(child_memory,child.target,child_state);
                                        return;
                                    }
                                    required_entry_original(child_memory,child,child_state,child_observe);
                                };
                                source_run_ai_frame_tu15(memory,0x1ebbd0u,packet,*packet.floating_point,
                                    radius_services,observe);
                                radius_state.load(packet);
                            };
                            if(!vehicle_movement_tu15::final_waypoint(waypoint,radius))
                                throw NativeCampaignAiPerformRequiredOwnerTu15(site,target);
                            state=waypoint.save();
                            return;
                        }
                        if((site==0x2a4327u && target==0x2a2aa0u) ||
                           (site==0x2a440bu && target==0x2a3170u)) {
                            required_entry_original(memory,call,state,observe);
                            return;
                        }
                        if(site==0x2a46bau && target==0x202130u &&
                           native_campaign_ai_vehicle_movement_scale_tu15_try(bank,call,state,observe))
                            return;
                        throw NativeCampaignAiPerformRequiredOwnerTu15(site,target);
                    };
                last_instruction=c.target;
                if(vehicle_movement_tu15::run(m,a,movement_child,o)!=0x1fbd08u)
                    throw std::runtime_error("TU1.5 vehicle motion lost the retained 1FBD08 continuation");
                return;
            }
            // 1B0720 intersects the current behavior mask with this retained tag mask.
            constexpr std::uint32_t working_mask=0x56ae84u;
            if(!c.tail && c.instruction==0x1b0842u && c.target==0x1caee0u &&
               a.gp[0]==working_mask && a.gp[1]==0x83u && a.gp[7]==working_mask) {
                const auto sp=a.gp[4];
                // Keep the frame and saved registers in the separate main call stack.
                if(sp>=0x60000008u && sp<=0x600ffff8u) {
                    const auto frame=m.try_read_view(sp,8u);
                    if(frame && Bytes(*frame).u32(0)==0x1b0847u && Bytes(*frame).u32(4)==working_mask) {
                        intersect_campaign_ai_working_mask(m,a,o,services().instruction);
                        return;
                    }
                }
            }
            if(c.target==0x1cacb0u || c.target==0x1cacd0u || c.target==0x1cae70u) {
                last_instruction=c.target;
                native_campaign_ai_behavior_129_call_tu15(m,c.target,a,o);return;
            }
            // 269D70 dispatches the type-4 scoring tables by their actual
            // callback slots. The caller resumes by reloading EAX and flags.
            if(!c.tail && c.instruction==0x269d9du && a.gp[0]==0x10u &&
               ((c.target==0x267a60u && a.gp[6]==0x45681cu) ||
                (c.target==0x2689a0u && a.gp[6]==0x45683cu))) {
                last_instruction=c.target;
                native_campaign_ai_goal_scoring_call_tu15(m,c.target,a,o);return;
            }
            // 269DB0 threads AL from the type-4 candidate evaluator in the
            // last callback slot of the retained 45687C table.
            if(!c.tail && c.instruction==0x269ddeu && c.target==0x269870u &&
               a.gp[2]==c.target && a.gp[5]==0x10u && a.gp[6]==0x4568a4u) {
                last_instruction=c.target;
                native_campaign_ai_goal_scoring_call_tu15(m,c.target,a,o);return;
            }
            if(c.target==0x273290u) {
                last_instruction=c.target;
                native_campaign_ai_target_merge_call_tu15(m,c.target,a,{},o);return;
            }
            if(c.target==0x200420u) {
                last_instruction=c.target;
                native_campaign_ai_movement_link_transition_call_tu15(m,c.target,a,{},o);return;
            }
            if(c.target==0x279100u) {
                last_instruction=c.target;
                native_campaign_ai_route_special_link_call_tu15(m,c.target,a,{},o);return;
            }
            if(c.target==0x280c90u || c.target==0x280d70u) {
                last_instruction=c.target;
                native_campaign_ai_command_facing_call_tu15(m,c.target,a,o);return;
            }
            // The public HS evaluator supplies the original opcode and descriptor.
            const bool forward_velocity=c.target==0x2aba90u && a.gp[0]==0x4eu && a.gp[2]==0x4570e0u;
            const bool script_vehicle_lookup=c.target==0x2afad0u && a.gp[0]==0x153u && a.gp[2]==0x45857cu;
            const bool script_vehicle_speed=c.target==0x2b1530u && a.gp[0]==0x196u && a.gp[2]==0x458ae0u;
            const bool script_shoot_at_actor=c.target==0x2b14b0u && a.gp[0]==0x194u && a.gp[2]==0x458ab8u;
            const bool script_vehicle_boarding=c.target==0x2afcc0u && a.gp[0]==0x159u && a.gp[2]==0x4585fcu;
            const bool script_starting_vehicle=c.target==0x2afb10u && a.gp[0]==0x154u && a.gp[2]==0x458590u;
            const bool script_object_hide=c.target==0x2ab320u && a.gp[0]==0x39u && a.gp[2]==0x456f30u;
            const bool script_actor_object=c.target==0x2aeb30u && a.gp[0]==0x11cu && a.gp[2]==0x458144u;
            const bool script_play_line=c.target==0x2b0140u && a.gp[0]==0x167u && a.gp[2]==0x458714u;
            const bool public_hs_builtin=!c.tail && c.instruction==0x211c1bu &&
                ((c.target==0x2b2340u && a.gp[0]==0x1b8u && a.gp[2]==0x458d9cu) ||
                 (c.target==0x2b01a0u && a.gp[0]==0x168u && a.gp[2]==0x458728u) ||
                 forward_velocity || script_vehicle_lookup || script_vehicle_speed || script_shoot_at_actor ||
                 script_vehicle_boarding || script_starting_vehicle || script_object_hide || script_actor_object ||
                 script_play_line);
            if(public_hs_builtin || c.target==0x2b2470u || c.target==0x2b2670u || c.target==0x210a10u || c.target==0x2b1200u ||
               c.target==0x2b1000u || c.target==0x2b10b0u || c.target==0x2b11b0u || c.target==0x2b1300u ||
               c.target==0x2b2410u || c.target==0x2b0e30u) {
                NativeCampaignHsCommandChildrenTu15 children;
                if(public_hs_builtin)children.instruction=services().instruction;
                children.call=[&](auto site,auto target,auto &state) {
                    if(public_hs_builtin && script_shoot_at_actor && site==0x2b14deu && target==0x280ee0u) {
                        last_instruction=target;
                        native_campaign_hs_command_builtins_call_tu15(m,target,state,children,o);return;
                    }
                    if(public_hs_builtin &&
                       ((c.target==0x2b01a0u && site==0x2b01d0u && target==0x27fee0u) ||
                        (script_play_line && site==0x2b016fu && target==0x27fe70u))) {
                        required_entry_original(m,{site,target,false},state,o);return;
                    }
                    if(target==0x212010u || target==0x211da0u ||
                       (script_vehicle_lookup && site==0x27fb43u && target==0x27c880u) ||
                       (script_actor_object && ((site==0x2aeb6eu && target==0x27caa0u) ||
                                                (site==0x2aeb73u && target==0x27cb30u)))) {
                        source_run_ai_frame_tu15(m,target,state,public_hs_builtin?state.floating_point.value_or(fp):fp,services(),o);return;
                    }
                    if(script_object_hide) {
                        if(site==0x2ab358u && target==0xbbc90u) {
                            native_campaign_hs_command_builtins_call_tu15(m,target,state,children,o);return;
                        }
                        if(((site==0xbbcbau || site==0xbbceeu) && target==0xbbd50u) ||
                           ((site==0xbbcccu || site==0xbbd00u) && target==0xc0f60u) ||
                           ((site==0xbbcd5u || site==0xbbd05u) && target==0xbaba0u)) {
                            source_run_physics_live_support_tu15(m,target,state,state.floating_point.value_or(fp),services(),o);
                            return;
                        }
                    }
                    if(script_vehicle_boarding) {
                        const auto controls=state.floating_point.value_or(fp);
                        if(site==0x2afcf6u && target==0x27e760u) {
                            native_campaign_hs_command_builtins_call_tu15(m,target,state,children,o);return;
                        }
                        if((site==0x27e777u && target==0xbcdf0u) ||
                           (site==0x27e795u && target==0xbbe00u)) {
                            required_entry_original(m,{site,target,false},state,o);return;
                        }
                        if((site==0x27e78au && target==0x1c1860u) ||
                           (site==0x27e917u && target==0xca6e0u)) {
                            source_run_scene_device_constructor_tu15(m,target,state,controls,services(),o);return;
                        }
                        if((site==0x27e7cdu && target==0x27caa0u) ||
                           ((site==0x27e7d2u || site==0x27e87du) && target==0x27cb30u) ||
                           (site==0x27e862u && target==0x1afbd0u)) {
                            source_run_ai_frame_tu15(m,target,state,controls,services(),o);return;
                        }
                        if((site==0x27e9d9u && target==0xe8e10u) ||
                           (site==0x27ea12u && target==0xe8e50u)) {
                            source_run_physics_live_support_tu15(m,target,state,controls,services(),o);return;
                        }
                        if(site==0x27e89du && target==0x32b560u) {
                            auto sort_services=services();
                            const auto required=sort_services.required_owner;
                            sort_services.required_owner=[&](auto &mem,const auto &call,auto &sort_state,
                                const auto &observer) {
                                if(!call.tail && call.target==0x27e720u) {
                                    switch(call.instruction) {
                                    case 0x32b512u:case 0x32b5fau:case 0x32b62cu:case 0x32b65eu:
                                    case 0x32b69cu:case 0x32b6bcu:case 0x32b6d8u:case 0x32b73au:case 0x32b75cu:
                                        native_campaign_hs_command_builtins_call_tu15(mem,call.target,
                                            sort_state,children,observer);return;
                                    }
                                }
                                if(!required)throw NativeCampaignAiPerformRequiredOwnerTu15(call.instruction,call.target);
                                required(mem,call,sort_state,observer);
                            };
                            source_run_combat_action_tu15(m,target,state,controls,sort_services,o);return;
                        }
                    }
                    if(forward_velocity) {
                        if(site==0x2abac5u && target==0x1100c0u) {
                            native_campaign_hs_object_velocity_call_tu15(m,state,children,o);return;
                        }
                        if((site==0x1101d0u && target==0xb9770u) ||
                           (site==0x1101deu && target==0x1cd6a0u) ||
                           (site==0x110220u && target==0xbbbc0u) ||
                           (site==0x110227u && target==0xb9390u) ||
                           (site==0x11022eu && target==0xbda50u)) {
                            required_entry_original(m,{site,target,false},state,o);return;
                        }
                    }
                    if(target==0x211cb0u || target==0x280c90u || target==0x280d70u) {
                        required_entry_original(m,{site,target,false},state,o);return;
                    }
                    throw NativeCampaignAiPerformRequiredOwnerTu15(site,target);
                };
                last_instruction=c.target;
                native_campaign_hs_command_builtins_call_tu15(m,c.target,a,children,o);return;
            }
            const auto lifecycle=[&] {
                switch(c.target) {
                case 0x2801d0u:case 0x280400u:case 0x261be0u:case 0x261a90u:case 0x261d50u:
                case 0x262250u:case 0x262190u:case 0x263b80u:case 0x262870u:case 0x2629d0u:
                case 0x2117e0u:case 0x211a80u:case 0x211cb0u:case 0x211840u:
                case 0x262590u:case 0x262710u:return true;
                default:return false;
                }
            }();
            if(lifecycle) {
                NativeCampaignAiCommandLifecycleServicesTu15 children;
                children.callee=[&](auto site,auto target,auto &state) {
                    // These existing compiled native HS bodies consume their
                    // real retained expression stack. No parser, wake or
                    // command-completion result is supplied by the host VM.
                    if(target==0x211b10u || target==0x211e80u || target==0x212560u) {
                        source_run_ai_frame_tu15(m,target,state,fp,services(),o);return;
                    }
                    if(target==0x262a00u || target==0x263140u || target==0x263aa0u) {
                        required_entry_original(m,{site,target,false},state,o);return;
                    }
                    throw NativeCampaignAiPerformRequiredOwnerTu15(site,target);
                };
                last_instruction=c.target;
                native_campaign_ai_command_lifecycle_call_tu15(m,c.target,a,children,o);return;
            }
            if(c.target==0x262a00u || c.target==0x263140u || c.target==0x263aa0u ||
               c.target==0x263bd0u || c.target==0x264860u || c.target==0x1fc720u || c.target==0x1cace0u) {
                auto query_scratch=bind_ai_query_scratch("Native command query has no disjoint DATA range",
                    "Native command retained extent exceeds32bits");
                struct Protection final:NativeCampaignAiResourceProtectionTu15 {
                    Impl &owner;
                    explicit Protection(Impl &value):owner(value){}
                    void protect_pages(std::uint32_t p,std::uint32_t n,std::uint32_t f)const override {
                        if(!owner.arena)throw FormatError("Native command path requires its retained page owner");
                        owner.arena->protect_pages(p,n,f);
                    }
                } protection(*this);
                NativeCampaignAiPerformServicesTu15 children;children.protection=&protection;
                last_instruction=c.target;
                if(c.target==0x1cace0u) {
                    children.behavior_direction_geometry=[&](auto site,auto target,auto &state) {
                        const bool recorded_owner=
                            (target==0x16c620u && (site==0x1ca661u || site==0x1ca7a5u)) ||
                            (target==0x276e10u && site==0x1ca7c7u) ||
                            (target==0x202970u && site==0x1ca82fu);
                        if(!recorded_owner)throw NativeCampaignAiPerformRequiredOwnerTu15(site,target);
                        required_entry_original(m,{site,target,false},state,o);
                    };
                    native_campaign_ai_behavior_129_perform_call_tu15(m,c.target,a,children,o);
                } else {
                    children.vehicle_navigation_point=[&](auto site,auto target,auto &state) {
                        if(site!=0x275d8bu || target!=0xf35d0u || word(m,state.gp[4])!=0x275d90u)
                            throw NativeCampaignAiPerformRequiredOwnerTu15(site,target);
                        source_run_scene_device_constructor_tu15(m,target,state,state.floating_point.value_or(fp),
                            services(),o);
                    };
                    if(c.target==0x1fc720u)native_campaign_ai_publication_call_tu15(m,c.target,a,children,o);
                    else native_campaign_ai_command_movement_call_tu15(m,c.target,a,children,o);
                }
                return;
            }
        }
        if(!c.tail && c.instruction==0x1fbbe8u && c.target==0x1fb800u) {
            last_instruction=c.target;
            const auto controls=a.floating_point.value_or(fp);
            NativeTu15PhysicsFrameFp active_fp{controls.x87_control_word,a.x87_status,controls.mxcsr};
            native_campaign_ai_update_probe_direction_tu15(m,a,active_fp,o);return;
        }
        if(c.target==0x2e16d0u && native_diagnostic_logger_owner_detail::run(m,c,a,services(),o))return;
        if(c.target==0xc1270u) {
            last_instruction=0xc1270u;
            native_tu15_collect_object_recovery_candidates(m,c,a,o);return;
        }
        if(c.target==0xc12f0u) {
            last_instruction=0xc12f0u;
            native_tu15_finish_empty_object_recovery(m,c,a,o);return;
        }
        if(native_campaign_ai_path_distance_tu15_owns_call(c)) {
            native_campaign_ai_path_distance_tu15_run(m,c,a);return;
        }
        if(c.target==0x1ca160u &&
           native_campaign_ai_behavior_score_21_tu15_try_run(m,image,c,a,services(),o))return;
        if(c.target==0x1b5000u &&
           native_campaign_ai_behavior_score_43_tu15_try_run(m,image,c,a,services(),o))return;
        if(c.target==0x1c8590u &&
           native_campaign_ai_behavior_score_80_tu15_try_run(m,image,c,a,fp,services(),o))return;
        if(c.target==0x1c4e80u &&
           native_campaign_ai_behavior_score_92_tu15_try_run(m,image,c,a,fp,services(),o))return;
        if(c.target==0x1b3600u &&
           native_campaign_ai_behavior_score_17_tu15_try_run(m,image,c,a,fp,services(),o))return;
        if(c.target==0x1c0230u &&
           native_campaign_ai_behavior_start_42_tu15_try_run(m,image,c,a,services(),o))return;
        if(c.target==0x1c02b0u &&
           native_campaign_ai_behavior_update_42_tu15_try_run(m,image,c,a,services(),o))return;
        if(c.target==0x1c0190u &&
           native_campaign_ai_behavior_select_42_tu15_try_run(m,image,c,a,services(),o))return;
        if(c.target==0x1b1fa0u &&
           native_campaign_ai_behavior_select_45_tu15_try_run(m,image,c,a,services(),o))return;
        if(c.target==0x1b1fe0u &&
           native_campaign_ai_behavior_perform_45_tu15_try_run(m,image,c,a,services(),o))return;
        if(c.target==0x1b2090u &&
           native_campaign_ai_behavior_end_45_tu15_try_run(m,image,c,a,services(),o))return;
        if(c.target==0x1d20c0u &&
           native_campaign_ai_damage_stun_tu15_try_run(m,image,c,a,fp,services(),o))return;
        if(c.target==0x1bfbf0u &&
           native_campaign_ai_behavior_score_50_tu15_try_run(m,image,c,a,fp,services(),o))return;
        if(image==SourcePhysicsContactImage::TitleUpdate15 && !c.tail &&
           c.instruction==0x1c4f8fu && c.target==0x1209c0u) {
            source_run_scene_device_constructor_tu15(m,c.target,a,a.floating_point.value_or(fp),services(),o);return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && !c.tail &&
           c.instruction==0x1c4feau && c.target==0xe8e10u) {
            source_run_physics_live_support_tu15(m,c.target,a,a.floating_point.value_or(fp),services(),o);return;
        }
        if(c.target==0x1e2f60u &&
           native_campaign_animation_distance_tu15_try_run(m,image,c,a,fp,services(),o))return;
        if(image==SourcePhysicsContactImage::TitleUpdate15 && !c.tail) {
            if(c.target==0xe7f30u && (c.instruction==0xdf589u || c.instruction==c.target)) {
                last_instruction=c.target;
                native_tu15_effect_transform_e7f30::run(m,a,a.floating_point.value_or(fp),services(),o);
                return;
            }
            if(c.instruction==0xe7f61u && c.target==0x1d5f80u) {
                last_instruction=c.target;
                native_tu15_animation_translation::run_query(m,a,fp,services(),o);
                return;
            }
            if(c.target==0x1d57c0u && (c.instruction==0xdf5a9u || c.instruction==c.target)) {
                last_instruction=c.target;
                native_tu15_animation_descriptor::run(m,a,fp,services(),o);
                return;
            }
            const bool scaled_channel=c.target==0x1ceeb0u &&
                (c.instruction==0x1d5facu || c.instruction==0x1d5ff7u ||
                 c.instruction==0x1d6053u || c.instruction==0x1d6065u);
            const bool vector_channel=c.target==0x1cef30u &&
                (c.instruction==0x1d615fu || c.instruction==0x1ceee5u);
            const bool sample_vector=c.target==0x213010u && c.instruction==0x1cef95u;
            const bool copy_transform=c.target==0x1eeaa0u &&
                (c.instruction==0xdf5bfu || c.instruction==c.target);
            if(scaled_channel || vector_channel || sample_vector || copy_transform) {
                last_instruction=c.target;
                physics_step_detail::FpScope controls(a.floating_point.value_or(fp));
                physics_world_runtime_detail::WorldState state(m,o,services(),image);
                state.load(a);
                native_tu15_animation_translation::Frame frame(state);
                try {
                    if(scaled_channel)native_tu15_animation_channel::sample_scaled(frame);
                    else if(vector_channel)native_tu15_animation_channel::sample_vector(frame);
                    else if(sample_vector)native_tu15_animation_vector_sample::run(state);
                    else native_tu15_effect_transform_copy_1eeaa0::run(state);
                } catch (...) {
                    a=state.save();
                    throw;
                }
                a=state.save();
                return;
            }
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && !c.tail &&
           ((c.instruction==0x1e2f7eu && c.target==0x1e3150u) ||
            ((c.instruction==0x1e2f9bu || c.instruction==0x1cef86u) && c.target==0x1e5df0u))) {
            source_run_ai_frame_tu15(m,c.target,a,a.floating_point.value_or(fp),services(),o);return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && !c.tail &&
           ((c.instruction==0x1bfc26u && c.target==0x1ecfc0u) ||
            (c.instruction==0x1bfc2du && c.target==0x1ed240u) ||
            (c.instruction==0x1bfc55u && c.target==0x1f1950u) ||
            (c.instruction==0x1bfc90u && c.target==0x2673a0u))) {
            source_run_ai_frame_tu15(m,c.target,a,a.floating_point.value_or(fp),services(),o);return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && !c.tail &&
           c.instruction==0x1c02efu && c.target==0x1b05d0u) {
            source_run_ai_frame_tu15(m,c.target,a,a.floating_point.value_or(fp),services(),o);return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && !c.tail &&
           ((c.instruction==0x1b372du && c.target==0x1d2190u) ||
            (c.instruction==0x1b373cu && c.target==0x25980u))) {
            source_run_ai_frame_tu15(m,c.target,a,a.floating_point.value_or(fp),services(),o);return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && !c.tail &&
           ((c.instruction==0xe6686u && c.target==0x111fd0u) ||
            (c.instruction==0x1eab7cu && c.target==0x1eccc0u) ||
            (c.instruction==0x20c12au && c.target==0x20beb0u) ||
            (c.instruction==0x215d3fu && c.target==0x116b20u) ||
            (c.instruction==0x216279u && c.target==0x27c7c0u) ||
            (c.instruction==0x2163cau && c.target==0x116b80u) ||
            (c.instruction==0x216b3cu && c.target==0x1eca20u) ||
            (c.instruction==0x216b43u && c.target==0x1eca80u) ||
            (c.instruction==0x216cd0u && c.target==0x1eca80u) ||
            (c.instruction==0x217806u && c.target==0x116b20u) ||
            (c.instruction==0x217837u && c.target==0x217970u) ||
            (c.instruction==0x24dceeu && c.target==0x2e9790u) ||
            (c.instruction==0x26604du && c.target==0x2669e0u) ||
            (c.instruction==0x26605au && c.target==0x26ddd0u) ||
            (c.instruction==0x26609au && c.target==0x264b50u) ||
            (c.instruction==0x266387u && c.target==0x266490u) ||
            (c.instruction==0x266456u && c.target==0x266150u) ||
            (c.instruction==0x26e229u && c.target==0x2669e0u) ||
            (c.instruction==0x26e2f1u && c.target==0x26f940u) ||
            (c.instruction==0x26e4f5u && c.target==0xcdcc0u) ||
            (c.instruction==0x26e521u && c.target==0x26df70u) ||
            (c.instruction==0x26e5d2u && c.target==0x111fd0u) ||
            (c.instruction==0x26e61fu && c.target==0x26e650u) ||
            (c.instruction==0x274a7bu && c.target==0x274670u))) {
            source_run_ai_frame_tu15(m,c.target,a,a.floating_point.value_or(fp),services(),o);return;
        }
        if(c.target==0x1bbb50u) {
            native_campaign_ai_area_count_tu15_run(m,c,a);return;
        }
        if(c.target==0x1bbec0u) {
            native_campaign_ai_area_choice_tu15_run(m,c,a,o);return;
        }
        if(native_campaign_ai_area_perform_tu15_owns_call(c)) {
            if(&m!=&bank)throw FormatError("Native biped query scratch requires the current world bank");
            auto query_scratch=bind_ai_query_scratch("Native biped query has no disjoint DATA range",
                "Native biped query retained extent exceeds32bits");
            native_campaign_ai_area_perform_tu15_run(m,c,a,[this](auto p,auto n,auto f) {
                if(!arena)throw FormatError("Native 1BBEE0 workspace requires its retained arena owner");
                arena->protect_pages(p,n,f);
            },[&](auto entry,auto &state){source_run_ai_frame_tu15(m,entry,state,fp,services(),o);},o);return;
        }
        if(native_campaign_ai_area_perform_release_tu15_owns_call(c)) {
            native_campaign_ai_area_perform_release_tu15_run(m,c,a,o);return;
        }
        if(native_campaign_ai_character_property_tu15_owns_call(c)) {
            native_campaign_ai_character_property_tu15_run(m,c,a);return;
        }
        if(native_campaign_session_timers_tu15_owns_entry(c.target)) {
            native_campaign_session_timers_tu15_run(m,c,a,[this](std::uint32_t cell) {
                // The native data kernel already read the actual41B774 IAT
                // word. Reuse that operand and the existing adjusted, taped
                // World producer at33B595; do not sample another clock or
                // reread the IAT. Cached and inactive records never get here.
                if(cell!=native_tick_count)throw NativeCampaignSessionTimerClockRequiredTu15(cell);
                services().instruction(0x33b595u);
            },o);return;
        }
        const SourceShadowProfileDirect shadow_inverse{image,c};
        if(native_tu15_shadow_inverse_owns_call(shadow_inverse)) {
            native_tu15_shadow_inverse_run(m,shadow_inverse,a,o);return;
        }
        if(native_campaign_camera_startup_tu15_owns_entry(c.target)) {
            native_campaign_camera_startup_tu15_run(m,c.target,a,o);return;
        }
        if(native_campaign_camera_reset_tu15_owns_entry(c.target)) {
            native_campaign_camera_reset_tu15_run(m,c.target,a,o);return;
        }
        if(c.target==0x380450u || (c.target==0x2f7e0u && a.gp[0]==0u)) {
            // run_actual marks a native root as {entry,entry,false}; the
            // initializer binding uses0 for this explicit bootstrap domain.
            const auto caller=c.target==0x380450u && c.instruction==c.target && !c.tail
                ?0u:c.instruction;
            native_tu15_render_camera_default_run(m,c.target,caller,a,o);return;
        }
        if(native_tu15_render_camera_packet_owns_entry(c.target)) {
            native_tu15_render_camera_packet_run(m,c.target,c.instruction,a,o);return;
        }
        if(native_campaign_ai_awareness_tu15_owns_entry(c.target)) {
            native_campaign_ai_awareness_tu15_run(m,c,a,o);return;
        }
        if(native_campaign_screen_flash_sample_tu15_owns_entry(c.target)) {
            native_campaign_screen_flash_sample_tu15_run(m,c.target,c.instruction,a,o);return;
        }
        if(c.target==0x156480u) {native_player_effect_tick_tu15_run(m,a,o);return;}
        if(native_campaign_model_pose_tu15_owns_entry(c.target)) {
            native_campaign_model_pose_tu15_run(m,c.target,c.instruction,a,o);return;
        }
        if(native_tu15_camera_bsp_selection_owns_entry(c.target)) {
            native_tu15_camera_bsp_selection_run(m,c.target,c.instruction,a,o);return;
        }
        if(native_campaign_view_rectangle_owns_entry_tu15(c.target)) {
            native_campaign_view_rectangle_run_tu15(m,c.target,c.instruction,a,o);return;
        }
        if(native_tu15_camera_view_layout_owns_entry(c.target)) {
            native_tu15_camera_view_layout_run(m,c.target,c.instruction,a,o);return;
        }
        if(native_tu15_camera_projection_owns_call(c.target,c.instruction)) {
            native_tu15_camera_projection_run(m,c.target,c.instruction,a,o);return;
        }
        if(c.target==0x2c470u && c.instruction==0x229b9eu) {
            native_tu15_camera_frame_policy_run(m,c.target,c.instruction,a,o);return;
        }
        if(c.target==0x2c470u && c.instruction==c.target && !c.tail) {
            native_tu15_camera_frame_policy_root_run(m,a,o);return;
        }
        if(native_campaign_camera_control_tu15_owns_entry(c.target)) {
            native_campaign_camera_control_tu15_run(m,c.target,a,o);return;
        }
        if(native_campaign_camera_commands_tu15_owns_entry(c.target)) {
            native_campaign_camera_commands_tu15_run(m,c.target,a,o);return;
        }
        if(source_texture_camera_frame_call_tu15(m,c,a))return;
        if(c.instruction==0x1507deu && c.target==0x11eba0u && !c.tail &&
           image==SourcePhysicsContactImage::TitleUpdate15) {
            if(word(m,a.gp[4])!=0x1507e3u)
                throw FormatError("TU1.5 BSP trigger point caller differs");
            const auto controls=a.floating_point.value_or(fp);
            const NativeCampaignScriptBank volume(m,{}, {controls.x87_control_word,controls.mxcsr});
            const auto contained=native_campaign_script_tu15::trigger_volume_test_point(volume,
                std::bit_cast<std::int16_t>(std::uint16_t(a.gp[0])),a.gp[7]);
            // 1507E3 immediately tests AL. The next loop step reloads the
            // other volatile inputs and preserves the player and row.
            a.gp[0]=(a.gp[0]&0xffffff00u)|std::uint32_t(contained);
            a.gp[4]+=4u;
            return;
        }
        if(native_tu15_sound_census_enabled()) {
            const auto t=c.target;
            const bool native=native_tu15_sound_manager_owns_entry(t) &&
                native_tu15_sound_manager_mode()!=NativeTu15SoundManagerMode::reference;
            if(native || source_sound_dsp_image_tu15_owns_entry(t) || source_object_loop_audio_tu15_owns_entry(t) ||
                source_sound_startup_tu15_owns_entry(t) || source_sound_dma_storage_tu15_owns_entry(t) ||
                source_sound_hardware_storage_tu15_owns_entry(t) || source_sound_cache_query_tu15_owns_entry(t) ||
                source_sound_scalar_tu15_owns_entry(t) || source_sound_listener_selection_tu15_owns_entry(t) ||
                source_sound_gain_tu15_owns_entry(t) || source_loop_combined_publication_tu15_owns_entry(t) ||
                source_loop_combined_routing_tu15_owns_entry(t) || source_sound_random_scalar_tu15_owns_entry(t) ||
                source_sound_properties_tu15_owns_entry(t) || source_sound_random_short_tu15_owns_entry(t) ||
                source_sound_range_selection_tu15_owns_entry(t) || source_sound_permutation_tu15_owns_entry(t) ||
                source_sound_binding_tu15_owns_entry(t) || source_sound_chunk_readiness_tu15_owns_entry(t) ||
                source_sound_sdk_tu15_owns_entry(t) || (t>=0x383d00u && t<0x38f600u))
                native_tu15_sound_census(t,native);
        }
        if(c.instruction==0x1a65dbu && c.target==0x25aaf1u && !c.tail && teleporter_notice_capture) {
            if(word(m,a.gp[4])!=0x1a65e0u)throw FormatError("Original blocked message caller differs");
            const auto view=a.gp[0];
            const auto player=teleporter_notice_recipient?*teleporter_notice_recipient:
                view<4?word(m,word(m,0x4f54f0u)+0xcu+view*4u):0xffffffffu;
            if(player==0xffffffffu || !record(word(m,0x4f54f4u),player))
                throw FormatError("Original blocked message lost its actual player recipient");
            SourceHudMessageEvent event{player,word(m,word(m,0x51df54u)+8u),{}};
            const auto text=word(m,a.gp[4]+4u);
            for(unsigned n=0;n<256;++n) {
                const auto character=word(m,text+n*2u,2);
                if(!character)break;
                if(n==255)throw FormatError("Original blocked message is not terminated");
                event.text+=char16_t(character);
            }
            teleporter_notice_capture->push_back(std::move(event));
        }
        if(c.instruction==0xb2d2du && c.target==0xb8180u && !c.tail && teleporter_blocked_capture) {
            const auto sp=a.gp[4],event=word(m,sp+0x14u);
            if(word(m,sp)!=0xb2d32u || word(m,sp+4u)!=9 || word(m,sp+8u)!=1 ||
               word(m,sp+0x10u)!=12 || word(m,event,2)!=4 ||
               word(m,event+4u)!=0xffffffffu || word(m,event+8u)!=0)
                throw FormatError("Original blocked unit event caller/payload differs");
            const auto unit=word(m,word(m,sp+0xcu)),player=word(m,object_body(unit)+0x13cu);
            if(player==0xffffffffu || !record(word(m,0x4f54f4u),player))
                throw FormatError("Original blocked unit event lost its actual player");
            teleporter_blocked_capture->push_back(player);
        }
        if(c.instruction==0x1a6c0bu && c.target==0x1a87a0u && !c.tail && teleporter_event_capture) {
            if(word(m,a.gp[4])!=0x1a6c10u)throw FormatError("Original teleporter event caller differs");
            std::array<std::byte,36> payload;m.read(a.gp[0],payload);
            teleporter_event_capture->push_back(payload);
        }
        if(c.instruction==0x179063u&&c.target==0x17c6e0u&&!c.tail) {
            //178E30 has completed locations/colors before this first update.
            // A finite one-shot can retire inside17C6E0 and return NONE even
            // though its real creation completed (actual lifecycle v983).
            if(word(bank,a.gp[4])!=0x179068u||a.gp[0]!=a.gp[5])
                throw FormatError("TU1.5 effect first-update caller ABI differs");
            if(!projectile_effect_captures.empty()) {
                const auto& capture=projectile_effect_captures.back();
                if(capture.request==a.gp[7]) {
                    if(capture.event->effect_instance!=0xffffffffu)
                        throw FormatError("TU1.5 explosion repeats its initial effect publication");
                    capture_projectile_effect(*capture.event,a.gp[0]);
                }
            }
            if(!weapon_effect_captures.empty()) {
                auto& capture=weapon_effect_captures.back();
                if(capture.request==a.gp[7]) {
                    auto& event=*capture.event;
                    const auto effect=record(word(bank,0x4f720cu),a.gp[0]);
                    if(capture.birth || !effect ||
                        word(bank,effect+4u)!=event.input.effect)
                        throw FormatError("TU1.5 weapon first update lost its actual birth allocation");
                    SourceExecutionObserverScope read_only(bank);
                    capture.birth=SourceWeaponEffectPresentation{a.gp[0],
                        {word(bank,effect+0x104u),word(bank,effect+0x108u)},true};
                    event.birth_locations=source_effect_world_locations_tu15(bank,a.gp[0],event.input.effect);
                }
            }
            // The birth publication above must finish before the first
            // 17C370 marker pair or 17C5C0 activity check can be admitted.
            const auto &owner=services();
#ifdef HALO2_NATIVE_FRAME_TICK
            std::optional<native_indexed_gate_transfer::Scope> gate;
            std::optional<native_object_scalar_transfer::Scope> scalar;
            if(!o) {
                gate.emplace(effect_frame_owner(),owner,this,valid_frame_transfer,
                             native_indexed_gate_transfer::Unit::death_cycle);
                scalar.emplace(effect_frame_owner(),owner,this,valid_frame_transfer,
                               native_object_scalar_transfer::Unit::effect);
            }
#endif
            source_run_death_cycle_runtime_tu15(m,c.target,a,fp,owner,o);return;
        }
        if(c.instruction==0x1796e5u&&c.target==0x178e30u&&!c.tail&&!weapon_effect_captures.empty()) {
            auto& capture=weapon_effect_captures.back();
            if(!capture.request) {
                const auto request=word(bank,a.gp[4]+4u);
                if(word(bank,a.gp[4])!=0x1796eau || word(bank,request+4u)!=capture.event->input.effect)
                    throw FormatError("TU1.5 scheduled weapon factory lost its exact request owner");
                capture.request=request;
            }
        }
        if(canonical_cache&&c.instruction==0x1714acu&&c.target==0x3bca0u&&!c.tail) {
            //171440 has its own inline bitmap index*116 lookup. Qualify the
            // real type0/full-handle/frame record before crossing this native
            // resource boundary; do not interpret MCC texture offsets as live
            // original cache datums (actual frame32 frontier v925).
            if(word(bank,a.gp[4])!=0x1714b1u||(a.gp[7]&65535u)!=2u)
                throw FormatError("MCC inline bitmap resource caller ABI differs");
            const auto count=word(bank,a.gp[6]),records=word(bank,a.gp[6]+4u),index=a.gp[5];
            if(count>65536u||index>=count||std::uint64_t(records)+std::uint64_t(index)*8u+8u>0x100000000ull)
                throw FormatError("MCC inline bitmap resource record escapes its original array");
            const auto record=records+index*8u;
            const Bytes input(bank.view(record,8));
            const auto frame=std::bit_cast<std::int16_t>(input.u16(2));
            if(input.u16(0)!=0||frame<0||
                std::uint64_t(word(bank,a.gp[1]+0x48u))+unsigned(frame)*116u!=a.gp[0])
                throw FormatError("MCC inline bitmap resource lost its actual typed frame flow");
            if(!cpu_bitmap_projection)cpu_bitmap_projection=std::make_unique<private_cpu_bitmap::WorldProjection>(cache_owner,bank,*canonical_cache);
            a.gp[0]=cpu_bitmap_projection->row_for_canonical_frame(TagHandle{input.u32(4)},a.gp[1],unsigned(frame));
            source_run_physics_live_support_tu15(bank,0x3bca0u,a,fp,services(),o);return;
        }
        if(canonical_cache && (c.instruction==0xd5506u || c.instruction==0x1185f3u) && c.target==0x13a030u && !c.tail) {
            // Both callers use the complete original lookup ABI.118480
            // consumes only width (11860A); D5506 additionally needs the
            // existing owned pixel/header projection for resource access.
            const auto returned=c.instruction==0xd5506u?0xd550bu:0x1185f8u;
            if(word(bank,a.gp[4])!=returned)
                throw FormatError("MCC CPU bitmap lookup lost its exact original caller");
            if(!cpu_bitmap_projection)cpu_bitmap_projection=std::make_unique<private_cpu_bitmap::WorldProjection>(cache_owner,bank,*canonical_cache);
            if(c.instruction==0x1185f3u)cpu_bitmap_projection->lookup_dimensions(a,fp,services(),o);
            else {
#ifdef HALO2_NATIVE_FRAME_TICK
                // D5506 can publish a retained row's cache stamp under one
                // permission lease. The lookup and alias record stay live.
                std::optional<private_cpu_bitmap::StampScope> stamp;
                if(!o && unobserved_render_root(a) &&
                   WorldRequiredOwner::matches(services().required_owner,this))
                    stamp.emplace(*cpu_bitmap_projection,effect_frame_owner());
#endif
                cpu_bitmap_projection->lookup(a,fp,services(),o);
            }
            return;
        }
        if(c.target==0x21f590u && canonical_cache){run_sound_duration(c,a,o);return;}
        if(image==SourcePhysicsContactImage::TitleUpdate15 && c.instruction==0x21f6f3u &&
           c.target==0x21f590u && !c.tail) {
            // The AI caller retains its exact literal leaf without MCC projection.
            source_run_ai_frame_tu15(m,c.target,a,a.floating_point.value_or(fp),services(),o);return;
        }
        if(c.target==0x1d9080u && c.instruction!=c.target && !c.tail && body_velocity_input_observer)
            body_velocity_input_observer(c.instruction,a,bank);
        if(c.target==0x1da750u && c.instruction!=c.target && !c.tail && phantom_phase_observer) {
            const auto observer=phantom_phase_observer;
            observer(true,a,bank);
            required(m,{c.target,c.target,false},a,o);
            observer(false,a,bank);return;
        }
        // The separate sandbox dispatch lacks the inline D91D0 entry
        // observation used by live support. Direct roots already pass
        // through run_bound_entry. Observe the external caller once, even
        // if an effect diagnostic below redispatches the same call.
        if(c.target==0xd91d0u && c.instruction!=c.target)
            SourceAreaDamageBindingTu15::observe(m,[&]{return a;});
        if(c.instruction==0x17d8dau && c.target==0xd91d0u && !c.tail && effect_damage_observer) {
            const auto sp=a.gp[4],effect=a.gp[3],part=a.gp[5];
            const auto pool=word(m,0x4f720cu),rows=word(m,pool+0x44u);
            if(word(m,sp)!=0x17d8dfu || word(m,sp+8u)!=0xffffffffu ||
                word(m,part+8u)!=0x6a707421u || word(m,pool+0x24u)!=400u ||
                effect<rows || (effect-rows)%400u || (effect-rows)/400u>=256u)
                throw FormatError("TU1.5 effect damage differs from its actual part caller");
            const auto index=(effect-rows)/400u,instance=((word(m,effect)&65535u)<<16u)|index;
            if(record(pool,instance)!=effect || !(word(m,word(m,pool+0x48u)+(index/32u)*4u)&(1u<<(index%32u))))
                throw FormatError("TU1.5 effect damage lost its actual effect allocation");
            const SourceEffectDamageCallTu15 event{word(m,word(m,0x51df54u)+8u),
                instance,word(m,effect+4u),word(m,effect+0x48u),word(m,part+0x10u),word(m,sp+4u)};
            effect_damage_observer(true,event,bank);
            required(m,{c.target,c.target,false},a,o);
            effect_damage_observer(false,event,bank);return;
        }
        const bool scheduled_weapon_dispatch=c.target==0x108a70u && c.instruction!=c.target &&
            !c.tail && (weapon_effect_observer || weapon_effect_phase_observer);
        std::optional<std::uint32_t> direct_weapon_request;
        if(c.instruction==0x1798c8u && c.target==0x178e30u && !c.tail && weapon_effect_observer) {
            const auto sp=a.gp[4],request=word(m,sp+4u);
            // The native108A1F call reaches179800 with the firing weapon in
            // EDI. Its local request lies below the actual108A24 return.
            if(request==sp+8u && word(m,request+0x60u)==0x108a24u) {
                if(word(m,sp)!=0x1798cdu)
                    throw FormatError("TU1.5 direct weapon effect lost its original caller");
                direct_weapon_request=request;
            }
        }
        if(scheduled_weapon_dispatch || direct_weapon_request) {
            const auto sp=a.gp[4];
            if(scheduled_weapon_dispatch && word(m,sp)!=c.instruction+5u)
                throw FormatError("TU1.5 scheduled weapon effect lost its original caller");
            const auto request=direct_weapon_request.value_or(0);
            const WeaponEffectInput input=request?
                WeaponEffectInput{word(m,request+4u),a.gp[7],0xffffffffu,
                    word(m,request+0x40u),word(m,request+0x44u)}:
                WeaponEffectInput{a.gp[0],a.gp[1],word(m,sp+4u),word(m,sp+8u),word(m,sp+12u)};
            const auto tag=input.effect==0xffffffffu?nullptr:cache_owner.query_tag({.handle=TagHandle{input.effect}});
            if(tag && tag->group=="effe") {
                const auto body=object_body(input.weapon),unit=word(m,body+0x14u);
                SourceWeaponEffectEventTu15 event;event.tick=word(m,word(m,0x51df54u)+8u)+1u;
                event.unit=unit;event.input=input;
                // BC200 resolves inherited parent motion using private native
                // scratch. Observing this request cannot write gameplay stack
                // bytes, alter the outer ABI or enter another live call scope.
                event.velocity=source_object_linear_velocity_read_only_tu15(bank,input.weapon,fp);
                NativeWeaponEffectBirthColorCollector birth_colors{event.presentation,o};
                const auto&observed=birth_colors.observer();
                const bool capture=scheduled_weapon_dispatch && weapon_effect_phase_observer && !weapon_effect_phase_callback_active;
                if(capture) {
                    weapon_effect_phase_trace.clear();weapon_effect_phase_cpu.clear();
                    weapon_effect_phase_observer(true,a,bank,{},{});weapon_effect_phase_callback_active=true;
                    weapon_effect_phase_active=weapon_effect_instruction_trace;
                }
                struct CaptureLifetime {
                    Impl& owner;
                    ~CaptureLifetime(){
                        auto& capture=owner.weapon_effect_captures.back();
                        // Nested initial-update effects can write their own
                        // colors after this birth. Retain this full generation's
                        // immutable snapshot, including when its return is NONE.
                        if(capture.birth)capture.event->presentation=*capture.birth;
                        owner.weapon_effect_captures.pop_back();
                    }
                };
                try {
                    weapon_effect_captures.push_back({&event,direct_weapon_request,{}});
                    CaptureLifetime lifetime{*this};
                    auto readonly_stores=birth_colors.borrow();
                    required(m,{c.target,c.target,false},a,observed);
                }
                catch(...) {if(capture){weapon_effect_phase_active=false;weapon_effect_phase_callback_active=false;}throw;}
                if(capture) {
                    weapon_effect_phase_active=false;
                    weapon_effect_phase_callback_active=false;
                    weapon_effect_phase_observer(false,a,bank,weapon_effect_phase_trace,weapon_effect_phase_cpu);
                }
                if(a.gp[0]!=0xffffffffu) {
                    const auto effect=record(word(m,0x4f720cu),a.gp[0]);
                    if(!effect || word(m,effect+4u)!=input.effect)
                        throw FormatError("Scheduled TU1.5 weapon effect lost its completed allocation");
                    if(event.presentation.instance!=0xffffffffu && event.presentation.instance!=a.gp[0])
                        throw FormatError("Scheduled TU1.5 weapon effect changed its completed birth generation");
                    event.presentation.instance=a.gp[0];
                    event.presentation.colors={word(m,effect+0x104u),word(m,effect+0x108u)};
                    event.presentation.colors_observed=true;
                }
                if(weapon_effect_observer)weapon_effect_observer(event);return;
            }
        }
        if(c.instruction==0x1d94ceu && c.target==0x324f80u && !c.tail && (body_impulse_observer || body_impulse_publisher)) {
            // The diagnostic observer requires the exact caller/ownership
            // shape. Presentation publication alone leaves an unqualified
            // shape to the ordinary dispatch below; both are read-only.
            const bool strict=bool(body_impulse_observer);
            const auto sp=a.gp[4],list=a.gp[6],index=a.gp[7],motion=a.gp[1];
            std::optional<SourceBodyImpulseTu15> event;
            try {
            if(word(m,sp)!=0x1d94d1u || index>=0x800u ||
                word(m,word(m,list+index*0x60u+0x40u)+0x3cu)!=motion)
                throw FormatError("TU1.5 point impulse differs from its original rigid-body caller");
            const auto pool=word(m,0x52be5cu),rows=word(m,pool+0x44u),stride=word(m,pool+0x24u);
            if(stride!=0xa0u)throw FormatError("TU1.5 point impulse physical-component stride differs");
            std::uint32_t object=0xffffffffu;
            for(unsigned i=0;i<word(m,pool+0x38u);++i) {
                if(!(word(m,word(m,pool+0x48u)+(i>>5)*4u)&(1u<<(i&31u))))continue;
                const auto component=rows+i*stride;
                if(word(m,component+0x70u)==list && index<word(m,component+0x74u)) {
                    if(object!=0xffffffffu)throw FormatError("TU1.5 point impulse has ambiguous component ownership");
                    object=word(m,component+8u);
                }
            }
            if(object==0xffffffffu)throw FormatError("TU1.5 point impulse lacks its actual object component");
            (void)object_body(object);
            event.emplace(SourceBodyImpulseTu15{object,word(m,word(m,0x51df54u)+8u),index,{},{},{},{}});
            m.read(motion,event->before);m.read(word(m,sp+4u),event->impulse);m.read(word(m,sp+8u),event->point);
            }catch(const std::exception &) {
                if(strict)throw;
                event.reset();
            }
            if(event) {
                required(m,{c.target,c.target,false},a,o);
                m.read(motion,event->after);
                if(body_impulse_observer)body_impulse_observer(*event);
                if(body_impulse_publisher){SourceExecutionObserverScope read_only(bank);body_impulse_publisher(*event);}
                return;
            }
        }

        if(c.target==0x220c60u && !c.tail && loop_sound_request_observer &&
            (c.instruction==0x18d7fau || c.instruction==0x18d93bu || c.instruction==0x224342u)) {
            const auto sp=a.gp[4];
            if(word(m,sp)!=c.instruction+5u)throw FormatError("Original loop sound caller differs");
            SourceLoopSoundRequestTu15 request;
            for(unsigned i=0;i<request.arguments.size();++i)request.arguments[i]=word(m,sp+4u+i*4u);
            deliver_loop_sound_request(m,a,c.instruction,request,[&] {
                required(m,{c.target,c.target,false},a,o);
            });
            return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && c.instruction==0x2b0229u &&
            c.target==0x2b0229u && !c.tail) {
            const auto *admitted=object_utterance_call;
            if(!admitted || !a.floating_point || a.active_mmx || a.x87_depth ||
               a.gp[0]!=admitted->object || a.gp[2]!=admitted->line || a.gp[4]!=caller_abi().gp[4])
                throw FormatError("TU1.5 object utterance requires its typed HS caller frame");
            native_tu15_object_utterance::run(m,a,services(),o,admitted->object,admitted->line,admitted->clock);return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && c.instruction==0x2b01d0u &&
            c.target==0x27fee0u && !c.tail) {
            if((a.gp[1]>>30u)!=2u || !a.floating_point || a.active_mmx || a.x87_depth ||
               Bytes(bank.view(a.gp[4],4)).u32(0)!=0x2b01d5u)
                throw NativeCampaignAiPerformRequiredOwnerTu15(c.instruction,c.target);
            native_tu15_authored_utterance::run(m,a,services(),o);return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && c.instruction==0x2b016fu &&
            c.target==0x27fe70u && !c.tail) {
            if(!a.floating_point || a.active_mmx || a.x87_depth ||
               Bytes(bank.view(a.gp[4],4)).u32(0)!=0x2b0174u)
                throw NativeCampaignAiPerformRequiredOwnerTu15(c.instruction,c.target);
            auto utterance_services=services();
            const auto required=utterance_services.required_owner;
            utterance_services.required_owner=[&,required](auto &mem,const auto &call,auto &state,const auto &observer) {
                if(!call.tail && ((call.instruction==0x27fe85u && call.target==0x27caa0u) ||
                                  (call.instruction==0x27fe8au && call.target==0x27cb30u))) {
                    source_run_ai_frame_tu15(mem,call.target,state,*state.floating_point,services(),observer);return;
                }
                required(mem,call,state,observer);
            };
            native_tu15_authored_utterance::run(m,a,utterance_services,o,true);return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && c.instruction==0x29bd5eu &&
            c.target==0x27fdb0u && !c.tail) {
            const auto clock=admit_actor_utterance(a);
            if(!clock)
                throw NativeCampaignAiPerformRequiredOwnerTu15(c.instruction,c.target);
            native_tu15_utterance::run(m,a,services(),o,*clock);return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 &&
            (c.instruction==0x18c1acu || c.instruction==0x12aa67u) &&
            c.target==native_tu15_attached_speech_descriptor.front() && !c.tail &&
            a.gp[7]==native_tu15_attached_speech_descriptor_address) {
            if(!a.floating_point || a.active_mmx || Bytes(bank.view(a.gp[4],4)).u32(0)!=c.instruction+2u)
                throw FormatError("TU1.5 attached speech lost its retained positional callback ABI");
            native_tu15_attached_speech_callback(m,a,*a.floating_point,services(),o);return;
        }
        if(c.instruction==0x18cefcu && c.target==0x223b20u && !c.tail &&
            (match_sound_journal.request || match_sound_journal.zoom || sound_submit_observer ||
             sound_request_observer || sound_request_context_observer ||
             multiplayer_sound_observer || weapon_zoom_sound_observer)) {
            const auto sp=a.gp[4],request=a.gp[0],sound=word(m,sp+4u);
            if(word(m,sp)!=0x18cf01u)throw FormatError("Original sound submit caller differs");
            const auto raw=bank.view(request,160);
            std::array<std::byte,160> caller;
            const bool observe_request=match_sound_journal.request || match_sound_journal.zoom ||
                sound_request_observer || sound_request_context_observer ||
                multiplayer_sound_observer || weapon_zoom_sound_observer;
            if(observe_request)std::copy(raw.begin(),raw.end(),caller.begin());
            const bool was_active=first_person_phase_active;
            if(!was_active){first_person_phase_trace.clear();first_person_phase_cpu.clear();}
            const auto trace_begin=first_person_phase_trace.size(),cpu_begin=first_person_phase_cpu.size();
            if(sound_submit_observer)sound_submit_observer(true,sound,request,a,bank,{},{});
            // Forward the full unchanged request/ABI into the complete source
            // admission owner. Its real result, including NONE, remains final.
            if(sound_submit_observer)first_person_phase_active=true;
            try {required(m,{c.target,c.target,false},a,o);}catch(...) {first_person_phase_active=was_active;throw;}
            first_person_phase_active=was_active;
            if(sound_submit_observer)sound_submit_observer(false,sound,request,a,bank,
                std::span(first_person_phase_trace).subspan(trace_begin),
                std::span(first_person_phase_cpu).subspan(cpu_begin));
            if(observe_request) {
                // The enclosing native call reproduces the match journal
                // during replay. Traces remain read-only, even with a journal.
                if(match_sound_journal.request && !zoom_sound_unit)match_sound_journal.request(sound,caller);
                if(multiplayer_sound_observer || sound_request_observer || sound_request_context_observer) {
                    SourceExecutionObserverScope read_only(bank);
                    if(multiplayer_sound_observer && !zoom_sound_unit)multiplayer_sound_observer(sound,caller);
                    if(sound_request_observer)sound_request_observer(sound,caller);
                    if(sound_request_context_observer)sound_request_context_observer(sound,caller,zoom_sound_unit);
                }
                if((match_sound_journal.zoom || weapon_zoom_sound_observer) && zoom_sound_unit && !zoom_sound_forced_reset) {
                    SourceWeaponZoomSoundEventTu15 event{word(m,word(m,0x51df54u)+8u),*zoom_sound_unit,
                        word(m,object_body(*zoom_sound_unit)+0x13cu),sound,caller};
                    if(match_sound_journal.zoom)match_sound_journal.zoom(event);
                    if(weapon_zoom_sound_observer) {
                        SourceExecutionObserverScope read_only(bank);
                        weapon_zoom_sound_observer(event);
                    }
                }
            }
            return;
        }
        if((c.instruction==0x1a9da2u || c.instruction==0x1a82abu) && c.target==0x33a4a6u && !c.tail) {
            if(word(m,a.gp[4])!=c.instruction+5u)
                throw FormatError("TU1.5 native language caller differs");
            // Current native interface language is English (map language0;
            // campaign_text.cpp uses the same explicit supported locale).
            // XGetLanguage's raw English code is1. Original11F440 performs
            // its own conversion and1A9D90 owns the cached language field.
            // This is a native platform input, not Xbox locale discovery.
            a.gp[0]=1;a.gp[4]+=4u;return;
        }
        if(c.instruction==0x183e17u && c.target==0x439c0u && !c.tail) {
            source_native_cache_vertex_view_tu15(m,a);return;
        }
        if((c.instruction==0x182b17u && c.target==0x12f800u) || (c.instruction==0x182b26u && c.target==0x12f910u)) {
            // 181DA0's decal bitmap residency: 12F800, then the mode-2
            // (blocking) 12F910 request. EBP is the decal state (+100 image,
            // +104 bitmap root); ESI/arg0 is root+48 + image*116, the Xbox
            // row stride. An Xbox cache runs both callees unchanged. An MCC
            // canonical bitmap row has no loadable partition, so the original
            // refuses every decal (blood, holes, scorches); the bound frame
            // row lets the same original callee load the real MCC resource.
            const auto sp=a.gp[4];
            const bool request=c.target==0x12f910u;
            if(c.tail || word(m,sp)!=c.instruction+5u || (request && word(m,sp+8u)!=2u))
                throw FormatError("TU1.5 decal bitmap residency caller differs");
            const auto row=request?word(m,sp+4u):a.gp[6];
            if(canonical_cache) {
                const auto root=word(m,a.gp[5]+0x104u);
                const auto image=std::bit_cast<std::int16_t>(std::uint16_t(word(m,a.gp[5]+0x100u)));
                if(image<0 || std::uint64_t(word(m,root+0x48u))+std::uint64_t(image)*116u!=row)
                    throw FormatError("TU1.5 decal bitmap residency lost its actual decal image row");
                if(const auto bound=decal_bitmap_frame_row(root,unsigned(image))) {
                    if(request)put(bank,sp+4u,*bound);else a.gp[6]=*bound;
                    required(m,{c.target,c.target,false},a,o);
                    if(!request)a.gp[6]=row; // 12F800 preserves the caller's ESI.
                    return;
                }
            }
            required(m,{c.target,c.target,false},a,o);return;
        }
        if(c.instruction==0x1d2eau && c.target==0x407c00u && !c.tail) {
            source_native_cache_bitmap_view_tu15(m,a,fp,services(),o);return;
        }
        if((c.instruction==0xd8889u || c.instruction==0xd9016u || c.instruction==0xdb8b9u) && c.target==0x179610u && !c.tail) {
            const auto sp=a.gp[4],target=a.gp[2],owner=a.gp[3];
            if(word(m,sp)!=c.instruction+5u)
                throw FormatError("TU1.5 shield effect request caller differs");
            (void)object_body(target);
            UnitDamageEffectEvent event;event.target=target;
            event.effect={c.instruction==0xd9016u?UnitDamageEffectKind::ShieldDepleted:
                c.instruction==0xd8889u?UnitDamageEffectKind::ShieldRecharging:
                UnitDamageEffectKind::ShieldDamaged,word(m,sp+4u)};
            if(owner)event.owner={word(m,owner),word(m,owner+4u),
                std::bit_cast<std::int16_t>(std::uint16_t(word(m,owner+8u)))};
            // Run the complete original attached-effect allocator before
            // publishing its actual request, including an authored NONE.
            required(m,{c.target,c.target,false},a,o);
            if(a.gp[0]!=0xffffffffu) {
                const auto effect=record(word(m,0x4f720cu),a.gp[0]);
                if(!effect || word(m,effect+4u)!=event.effect.datum)
                    throw FormatError("TU1.5 shield effect lost its completed allocation");
                event.colors={word(m,effect+0x104u),word(m,effect+0x108u)};
                event.controls={std::bit_cast<float>(word(m,effect+0x6cu)),std::bit_cast<float>(word(m,effect+0x70u))};
            }
            unit_damage_effects.push_back(event);return;
        }
        if(c.instruction==0xd1fbfu && c.target==0xd13d0u && !c.tail) {
            const auto sp=a.gp[4],unit=word(m,sp+4u),body=object_body(unit);
            if(word(m,sp)!=0xd1fc4u)throw FormatError("TU1.5 melee contact caller differs");
            const auto selected=std::bit_cast<std::int8_t>(std::to_integer<std::uint8_t>(bank.view(body+0x212u,1)[0]));
            std::uint32_t weapon=0xffffffffu;
            if(selected>=0 && selected<4) {
                const auto carried=word(m,body+0x218u+std::uint32_t(selected)*4u);
                if(carried!=0xffffffffu)weapon=word(m,object_body(carried));
            }
            auto root=body;
            for(unsigned depth=0;word(m,root+0x14u)!=0xffffffffu;++depth) {
                if(depth>=0x800u)throw FormatError("TU1.5 melee root parent chain cycles");
                root=object_body(word(m,root+0x14u));
            }
            const auto scalar=[&](auto p){return std::bit_cast<float>(word(m,p));};
            const auto vector=[&](auto p){return Vec3{scalar(p),scalar(p+4u),scalar(p+8u)};};
            MeleeImpact event{0,0,unit,weapon,word(m,sp+8u),vector(word(m,sp+0x10u)),
                vector(word(m,sp+0x14u)),vector(root+0x70u),vector(root+0x64u),
                std::bit_cast<std::int16_t>(std::uint16_t(word(m,sp+0xcu)))};
            source_run_combat_action_tu15(m,c.target,a,fp,services(),o);
            melee_impacts.push_back(event);return;
        }
        if((c.instruction==0x17db3bu || c.instruction==0x17db6du) && c.target==0xc2380u && !c.tail) {
            // The literal part birth still executes completeC2380. Observing
            // its real return is the identity producer; no typed-pool remap.
            std::optional<SourceEffectLightBirthTu15> input;
            if(effect_light_birth_observer) {
                input=source_effect_light_birth_before_tu15(bank,c.instruction,a);
                SourceExecutionObserverScope read_only(bank);
                effect_light_birth_observer(true,*input,a,bank);
            }
            source_run_death_cycle_runtime_tu15(m,c.target,a,fp,services(),o);
            if(input) {
                const auto output=source_effect_light_birth_after_tu15(bank,*input,a);
                SourceExecutionObserverScope read_only(bank);
                effect_light_birth_observer(false,output,a,bank);
            }
            return;
        }
        if(c.instruction==0x101db8u && c.target==0x178e30u && !c.tail) {
            //101BC0 preserves its101330 caller's EBP projectile body. Its
            // source-selected effect and four named locations are already
            // complete at this literal call. Observe them without altering
            // the retained ABI, then execute the full original effect owner.
            const auto sp=a.gp[4],request=word(m,sp+4u),body=a.gp[5];
            if(word(m,sp)!=0x101dbdu || word(m,sp+0xd8u)!=0x101a07u ||
                word(m,request)!=4u || word(m,request+0x20u)!=4u)
                throw FormatError("TU1.5 projectile explosion effect caller differs");
            const auto pool=word(m,0x4ecbd0u),rows=word(m,pool+0x44u);
            if(word(m,pool+0x24u)!=12u)throw FormatError("TU1.5 explosion object pool stride differs");
            std::uint32_t projectile=0xffffffffu;
            for(unsigned i=0;i<word(m,pool+0x38u);++i) {
                if(!(word(m,word(m,pool+0x48u)+(i>>5)*4u)&(1u<<(i&31u))))continue;
                const auto header=rows+i*12u;
                if(word(m,header+8u)==body && bank.view(header+3u,1)[0]==std::byte{5}) {
                    if(projectile!=0xffffffffu)throw FormatError("TU1.5 explosion body has multiple live identities");
                    projectile=((word(m,header)&65535u)<<16)|i;
                }
            }
            if(projectile==0xffffffffu || !(word(m,body+0x12cu)&0x1000u))
                throw FormatError("TU1.5 explosion request has no detonating source projectile");
            SourceProjectileDetonationTu15 event{projectile,word(m,body),word(m,request+4u),
                0xffffffffu,word(m,body+0xc4u),word(m,body+0xc8u),{},{},{}};
            m.read(request,event.request);m.read(word(m,request+0x1cu),event.request_locations);
            projectile_effect_captures.push_back({request,&event});
            {
                struct Scope {
                    std::vector<ProjectileEffectCapture>& captures;
                    ~Scope(){captures.pop_back();}
                } scope{projectile_effect_captures};
                required(m,{c.target,c.target,false},a,o);
            }
            if(a.gp[0]!=0xffffffffu) {
                if(event.effect_instance!=0xffffffffu&&event.effect_instance!=a.gp[0])
                    throw FormatError("TU1.5 explosion changed its constructed effect identity");
                capture_projectile_effect(event,a.gp[0]);
            } else if(event.effect_instance!=0xffffffffu&&record(word(m,0x4f720cu),event.effect_instance)) {
                throw FormatError("TU1.5 effect returned NONE without its observed original retirement");
            }
            projectile_detonations.push_back(std::move(event));return;
        }
        if(source_try_kernel_yield_tu15(m,c,a))return;
        if(arena && c.target>=0x80000000u && arena->try_crt_file_call(m,c,a,o))return;
        if(source_try_native_process_heap_memory_call(bank,c,a,image,virtual_memory))return;
        if(image==SourcePhysicsContactImage::TitleUpdate15 && &m==&bank &&
            source_try_native_tu15_heap_free_call(bank,c,a,virtual_memory))return;
        // The complete Process memmove owns this shared entry. Other generated
        // closures contain private copies with incomplete indirect branches;
        // they must not preempt callers outside those closures.
        if(c.target==0x32a990u) {
            source_run_process_heap_with_native_platform(bank,0x326e20u,a,image,fp,
                services(),virtual_memory,locks,lock_services(),o);return;
        }
        if(source_try_native_physics_lock_call(m,c,a,image,locks,lock_services()))return;
        // Actual TU1.5 RtlFreeHeap callers use this world's same native
        // critical-section owner as RtlAllocateHeap. These PCs are already
        // TU1.5 addresses and must not be remapped as canonical TU1.1 PCs.
        constexpr std::array free_heap_locks{
            std::array{0x2deeeeu,0x80000115u,0x2deef4u},
            std::array{0x2df027u,0x80000126u,0x2df02du},
            std::array{0x2df076u,0x80000126u,0x2df07cu}};
        for(const auto &owner:free_heap_locks)if(c.instruction==owner[0] && c.target==owner[1]) {
            const auto sp=a.gp[4],section=word(m,sp+4u);
            const auto heap=word(m,a.gp[5]+8u);
            if(c.tail || word(m,sp)!=owner[2] || section!=word(m,heap+0x580u))
                throw FormatError("TU1.5 native heap-free critical-section frame differs");
            if(c.target==0x80000115u)locks.enter(m,section,lock_services());
            else locks.leave(m,section,lock_services());
            a.gp[4]+=8u;return;
        }
        if(pool_storage.try_call(m,c,a))return;
        if(renderer_palette && renderer_palette->try_call(m,c,a))return;
        if(c.instruction==0x21f4bdu) {
            require_executor();
            const SourceSoundCacheIoTu15Services io{
                [this](const SourceSoundCacheReadTu15& read){return resources.sound_cache(read);},
                [this](auto descriptor,auto destination,auto bytes){return retain_resource_read({descriptor,destination,bytes});}};
            if(source_try_sound_cache_io_tu15(m,c,a,io))return;
        }
        if(c.instruction==0x1301b0u && c.target==0x1a3b70u && !c.tail) {
            if(std::this_thread::get_id()!=main_thread)
                throw FormatError("TU1.5 texture resource I/O requires its World thread");
            if(source_try_texture_cache_io_tu15(m,bank,c,a,
                [this](const SourceTextureCacheReadTu15& read){
                    if(auto bytes=bitmap_prediction_rows.read(bank,cache_owner,read.descriptor,
                            read.partition,read.encoded_offset,read.bytes))return std::move(*bytes);
                    return resources.load(read.encoded_offset,read.bytes);},
                [this](const SourceTextureCacheReadTu15& read){
                    return retain_resource_read({read.descriptor,read.destination,read.bytes});}))return;
        }
        if(c.instruction==0x130f68u && c.target==0x1a3b70u && !c.tail) {
            // Complete130EB0 has reserved its actual geometry-cache pages and
            // allocated the tracking record. This native I/O boundary reads
            // those real cache sectors, then publishes completion at the
            // exact caller-supplied byte. No GPU/residency result is supplied.
            const auto sp=a.gp[4],tracking=a.gp[6],descriptor=a.gp[5];
            const auto pool=word(m,0x4f2d5cu),rows=word(m,pool+0x44u);
            const auto cache=word(m,0x4f2d6cu),pages=word(m,cache+0x64u);
            const auto token=word(m,descriptor+0x20u),index=token&65535u;
            const auto page=word(m,pages+0x44u)+index*0x18u;
            const auto shift=word(m,cache+0x34u)&31u;
            const auto expected=word(m,0x4f2d64u)+(word(m,page+8u)<<shift);
            const auto size=word(m,sp+4u),destination=word(m,sp+8u);
            if(std::this_thread::get_id()!=main_thread || word(m,sp)!=0x130f6du ||
                tracking<rows || (tracking-rows)%12u ||
                (tracking-rows)/12u>=word(m,pool+0x38u) ||
                word(m,tracking+8u)!=descriptor || token==0xffffffffu ||
                index>=word(m,pages+0x38u) || destination!=expected ||
                a.gp[1]!=word(m,descriptor) || size!=((word(m,descriptor+4u)+511u)&~511u) ||
                word(m,sp+12u)!=0 || word(m,sp+16u)!=tracking+2u ||
                word(m,sp+20u)!=4u || word(m,sp+24u)!=a.gp[3])
                throw FormatError("TU1.5 geometry resource I/O differs from its actual source cache allocation");
            a.gp[0]=submit_geometry_read(descriptor,tracking,a.gp[1],destination,size);
            a.gp[4]+=28u;return;
        }
        if(source_try_animation_cache_io_tu15(m,bank,c,a,main_thread,
            [this](auto descriptor){return resources.animation(descriptor);},
            [this](auto descriptor){return bank.view(descriptor,12);},
            [this](const SourceAnimationCacheReadTu15& read){return resources.load(read.encoded_offset,read.bytes);},
            [this](const SourceAnimationCacheReadTu15& read){return retain_resource_read({read.descriptor,read.destination,read.bytes},true);}))return;
        // Keep the existing external XAPI wrapper's platform/correspondence
        // owner. The special module calls its own complete wrapper internally
        // only from the authenticated2131F9 sound-bank constructor.
        if(dsp_section && dsp_section->dispatch(m,c,a))return;
        if(sound_reset && SourceRuntimeSoundConfiguration::owns_call(c)) {
            SourceRuntimeSoundConfiguration::require_call(bank,m,c,a,sound_reset->control_lease());
            if(sound_configuration)throw FormatError("Native audio configuration already owns this World");
            mount_native_tu15_sound_event_port_data(bank);
            sound_configuration=std::make_unique<SourceRuntimeSoundConfiguration>(bank,*sound_reset,sound_dma,sound_output);
            try {
                sound_configuration->configure(a,fp,services(),o);
            } catch(...) {
                // Close the event graph before the enclosing SDK scope can
                // retire the original APU object and its source identities.
                sound_configuration.reset();
                throw;
            }
            return;
        }
        if(sound_reset && sound_reset->try_call(m,c,a,fp,services(),o))return;
        if(sound_dma && sound_dma->dispatch(m,c,a))return;
        if(sound_sdk_resources && sound_sdk_resources->dispatch(m,c,a,o))return;
        if(image==SourcePhysicsContactImage::TitleUpdate15 && !native_tu15_sound_reference_active() &&
            native_tu15_sound_manager_mode()!=NativeTu15SoundManagerMode::reference &&
            (native_tu15_sound::pcm_media_factory::try_slot(bank,m,c,a,o) ||
             native_tu15_sound::pcm_media_factory::try_lock(bank,m,c,a,locks,lock_services())))return;
        if(sound_dma && source_sound_hardware_storage_tu15_owns_entry(c.target)) {
            source_run_sound_hardware_storage_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(sound_dma && source_sound_dma_storage_tu15_owns_entry(c.target)) {
            source_run_sound_dma_storage_tu15(m,c.target,a,fp,services(),o);return;
        }
        // These complete cold CPU owners require no SDK device. Keep their
        // admission narrow: the unrun12560 GPU initializer is not exposed.
        if(c.target==0x169d0u) {
            source_run_renderer_request_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(c.target==0x1fb90u || c.target==0x20e30u || c.target==0x20e90u) {
            source_run_renderer_tail_storage_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_sound_sdk_tu15_owns_entry(c.target)) {
            const bool native_mapping=image==SourcePhysicsContactImage::TitleUpdate15 &&
                !native_tu15_sound_reference_active() &&
                native_tu15_sound_manager_mode()==NativeTu15SoundManagerMode::native;
            if(native_mapping && !c.tail &&
               ((c.target==0x38a33au && c.instruction==0x388758u) ||
                (c.target==0x38a37cu && c.instruction==0x38939bu) ||
                (c.target==0x387a32u && (c.instruction==0x38a39cu || c.instruction==0x3869e3u)))) {
                if(word(m,a.gp[4])!=c.instruction+5u)throw FormatError("Native SDK mapping pool lost its original return frame");
                native_tu15_sound_manager_run(m,c.target,a,fp,o,services());
                return;
            }
            if(native_mapping)source_run_sound_sdk_native_mapping_tu15(m,c.target,a,fp,services(),o);
            else source_run_sound_sdk_tu15(m,c.target,a,fp,services(),o);
            return;
        }
        // The native effect creator's proximity query uses the bound
        // LiveSupport owner and its existing indexed local-view provider.
        if(image==SourcePhysicsContactImage::TitleUpdate15 && c.instruction==0x178e47u &&
            c.target==0x1790a0u && !c.tail && word(m,a.gp[4])==0x178e4cu) {
            source_run_physics_live_support_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(native_weapon_effect_dispatch_tu15_owns_entry(c.target)) {
            NativeWeaponZoomResetObserverTu15 reset;
            if(match_sound_journal.reset || weapon_zoom_reset_observer)reset=[&](const auto &decision) {
                SourceWeaponZoomResetEventTu15 event{decision,word(m,word(m,0x51df54u)+8u)};
                if(decision.player!=0xffffffffu) {
                    if(decision.weapon_scoped && !decision.request) {
                        const auto definition=word(m,object_body(decision.weapon));
                        const auto data=word(m,word(m,0x4f0414u)+(definition&65535u)*16u+8u);
                        event.sound=word(m,data+0x278u);
                    }else event.sound=word(m,word(m,word(m,0x4ecc1cu)+0x134u)+0xd0u);
                    if(event.sound!=0xffffffffu)event.control_bits=word(m,0x46a0d0u);
                }
                if(match_sound_journal.reset)match_sound_journal.reset(event);
                if(weapon_zoom_reset_observer) {
                    SourceExecutionObserverScope read_only(bank);
                    weapon_zoom_reset_observer(event);
                }
            };
            native_weapon_effect_dispatch_tu15_run(m,c.target,a,services(),o,reset);return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && c.target==0x129ea0u &&
            c.instruction==0x129e8au && !c.tail && !native_tu15_sound_reference_active() &&
            native_tu15_sound_manager_mode()==NativeTu15SoundManagerMode::native) {
            if(word(m,a.gp[4])!=0x129e8fu)throw FormatError("Sound source retirement lost its original return frame");
            if(native_tu15_sound_census_enabled())native_tu15_sound_census(c.target,true);
            native_tu15_sound::CampaignContext context{m,fp,o,services()};
            native_tu15_sound::campaign_retirement_adapter::source(context,a);return;
        }
        if(native_tu15_sound_manager_owns_entry(c.target) && !native_tu15_sound_reference_active() &&
            native_tu15_sound_manager_mode()!=NativeTu15SoundManagerMode::reference) {
            // Native sound manager kernels. HALO2_SOUND_MANAGER_ORACLE checks
            // every call against the lifted routine on the live game state.
            if(c.target==0x129500u && native_tu15_sound_manager_mode()==NativeTu15SoundManagerMode::oracle) {
                // The sound clock takes one recorded or host tick at 33B595.
                // Reuse that input after rolling back the reference bank.
                auto clock_services=services();
                std::optional<std::uint32_t> sampled;
                clock_services.instruction=[&](std::uint32_t site) {
                    if(site==0x33b595u && sampled) {
                        put(bank,native_tick_count,*sampled);
                        return;
                    }
                    services().instruction(site);
                    if(site==0x33b595u)sampled=word(bank,native_tick_count);
                };
                const auto required=clock_services.required_owner;
                clock_services.required_owner=[&](auto& memory,const auto& call,auto& abi,const auto& observer) {
                    if(call.instruction==0x129502u && call.target==0x33b590u && !call.tail) {
                        source_run_input_startup_tu15(memory,call.target,abi,fp,clock_services,observer);
                        return;
                    }
                    required(memory,call,abi,observer);
                };
                snapshot_oracle(a,
                    [&](auto& abi){source_run_campaign_audio_tu15(m,c.target,abi,fp,clock_services,o);},
                    [&](auto& abi){native_tu15_sound_manager_run(m,c.target,abi,fp,o,clock_services);},
                    "sound clock");
            } else if(native_tu15_sound_manager_mode()==NativeTu15SoundManagerMode::oracle &&
                native_tu15_sound_manager_calls_out(c.target)) {
                snapshot_oracle(a,
                    [&](SourcePhysicsWorldRuntimeAbi &abi){required_entry(m,c,abi,o);},
                    [&](SourcePhysicsWorldRuntimeAbi &abi){native_tu15_sound_manager_run(m,c.target,abi,fp,o,services());},
                    "sound kernel");
            } else if(native_tu15_sound_manager_mode()==NativeTu15SoundManagerMode::oracle &&
                !native_tu15_sound_manager_calls_out(c.target)) {
                const auto why=native_tu15_sound_manager_compare(m,c.target,a,fp,o,
                    [&](auto &memory,auto &abi,const auto &observer) {
                        run_lifted_sound(memory,c.target,abi,services(),observer);
                    },services());
                if(!why.empty())throw FormatError(why);
            } else native_tu15_sound_manager_run(m,c.target,a,fp,o,services());
            return;
        }
        if(source_sound_cache_query_tu15_owns_entry(c.target)) {
            source_run_sound_cache_query_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(c.target==0x127b20u) {
            source_run_sound_scalar_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(c.target==0x12a810u || c.target==0x12a930u) {
            source_run_sound_listener_selection_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(c.target==0x127cf0u) {
            source_run_sound_gain_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_loop_combined_publication_tu15_owns_entry(c.target)) {
            source_run_loop_combined_publication_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_loop_combined_routing_tu15_owns_entry(c.target)) {
            source_run_loop_combined_routing_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(c.target==0x127d70u) {
            source_run_sound_random_scalar_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(c.target==0x2290c0u) {
            source_run_sound_properties_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(c.target==0x127e00u) {
            source_run_sound_random_short_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(c.target==0x21f960u) {
            source_run_sound_range_selection_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(c.target==0x21fa80u) {
            source_run_sound_permutation_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(c.target==0x12b1c0u) {
            source_run_sound_binding_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(c.target==0x128970u || c.target==0x1293f0u || c.target==0x21f3b0u) {
            source_run_sound_chunk_readiness_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_sound_startup_tu15_owns_entry(c.target)) {
            source_run_sound_startup_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_static_registration_tu15_owns_entry(c.target)) {
            source_run_static_registration_tu15(m,c.target,a,fp,services(),o);return;
        }
        // These camera owners have the current exact FP spill lowering. The
        // older sandbox closure also contains18A300; do not shadow this owner.
        if(source_campaign_environment_tu15_owns_entry(c.target)) {
            source_run_campaign_environment_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_vehicle_look_tu15_owns_entry(c.target)) {
            source_run_vehicle_look_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_dialogue_admission_tu15_owns_entry(c.target)) {
            SourcePhysicsEntryObservation diagnostic(m,c.target,[&]{return a;});
            source_run_dialogue_admission_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_targeting_input_tu15_owns_entry(c.target)) {
            source_run_targeting_input_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_input_collection_tu15_owns_entry(c.target)) {
            source_run_input_collection_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_profile_binding_tu15_owns_entry(c.target)) {
            source_run_profile_binding_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(c.target==0x21ee30u || c.target==0x21e5d0u || c.target==0x1273c0u ||
           c.target==0x127460u || c.target==0x127430u) {
            source_run_input_startup_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_vehicle_director_tu15_owns_entry(c.target)) {
            source_run_vehicle_director_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(c.target!=0x33b3acu && source_sandbox_special_tu15_owns_entry(c.target)) {
#ifdef HALO2_NATIVE_FRAME_TICK
            std::optional<native_frame_camera_aim::Scope> aim;
            if(!o && !c.tail && &m==&bank && c.target==0xcd4a0u &&
               (c.instruction==0x244fa5u || c.instruction==0x2450f8u))
                aim.emplace(effect_frame_owner(),services(),this,valid_frame_transfer,a.gp[4],
                            native_frame_camera_aim::enter).bind_sandbox_basis();
#endif
            source_run_sandbox_special_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_player_departure_tu15_owns_entry(c.target)) {
            source_run_player_departure_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_contrail_geometry_tu15_owns_entry(c.target)) {
            source_run_contrail_geometry_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_combat_action_tu15_owns_entry(c.target)) {
#ifdef HALO2_NATIVE_FRAME_TICK
            std::optional<native_frame_query_ray::Scope> ray;
            if(c.target==0x24fcc0u && !c.tail && !o && &m==&bank &&
               image==SourcePhysicsContactImage::TitleUpdate15 &&
               (c.instruction==0x16de12u || c.instruction==0x16dfaau))
                ray.emplace(effect_frame_owner(),services(),this,valid_frame_transfer,a,c.instruction);
            // Combat owns BD080 both as a root and under 153BA0. Only
            // its pinned BD114 call can stage a Shadow flood.
            std::optional<native_frame_sphere_flood::Scope> sphere;
            if((c.target==0xbd080u || c.target==0x153ba0u) && !c.tail && !o &&
               image==SourcePhysicsContactImage::TitleUpdate15 && &m==&bank &&
               !native_frame_sphere_flood::Provider::current)
                sphere.emplace(effect_frame_owner(),services(),this,valid_frame_transfer,fp);
            std::optional<native_frame_aim_targets::Scope> aim_targets;
            if(c.target==0x1adf60u && c.instruction==c.target && !c.tail && !o && &m==&bank &&
               image==SourcePhysicsContactImage::TitleUpdate15 && a.gp[4]==stack)
                aim_targets.emplace(effect_frame_owner(),services(),this,valid_frame_transfer,a.gp[4]);
            // A created effect can enter 17BA50 inside 17E460. Existing
            // particle roots already cover their own location updates.
            std::optional<native_frame_effect_transfer::Scope> matrix;
            if((c.target==0x17e460u || c.target==0x17ba50u) && !c.tail && !o &&
               !native_frame_effect_transfer::Provider::current && &m==&bank)
                matrix.emplace(effect_frame_owner(),services(),this,valid_frame_transfer);
#endif
            if(canonical_cache && c.target==0x17e460u && c.instruction==0x179012u && !c.tail) {
                if(&m!=&bank || word(m,a.gp[4])!=0x179017u)
                    throw FormatError("D5610 bitmap projection lost its retained 17E460 caller");
                const NativeD5610BitmapRowBindingTu15 binding(bank,[&,this](auto bitmap,auto root,auto raw) {
                    if(word(bank,root+0x48u)!=raw)
                        throw FormatError("D5610 bitmap projection lost its canonical first row");
                    if(!cpu_bitmap_projection)
                        cpu_bitmap_projection=std::make_unique<private_cpu_bitmap::WorldProjection>(cache_owner,bank,*canonical_cache);
#ifdef HALO2_NATIVE_FRAME_TICK
                    using Stamp=private_cpu_bitmap::InlineBitmapStamp;
                    return Stamp::read(*cpu_bitmap_projection,TagHandle{bitmap},root,effect_frame_owner(),
                        Stamp::Caller::combat,!o && last_instruction==0xd563bu && unobserved_render_root(a) &&
                            WorldRequiredOwner::matches(services().required_owner,this)).row;
#else
                    return cpu_bitmap_projection->first_row_for_canonical_root(TagHandle{bitmap},root);
#endif
                });
                source_run_combat_action_tu15(m,c.target,a,fp,services(),o);return;
            }
            source_run_combat_action_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(pstencil_native_light_portal_tu15_owns_entry(c.target)) {
            pstencil_run_native_light_portal_tu15(m,c.target,a,fp,services(),o);return;
        }
        // Complete per-view math has no query/cache publication. Keep the
        // existing16EA60 route; this module owns it only as a private callee.
        if(pstencil_native_light_constants_tu15_owns_entry(c.target)) {
            pstencil_run_native_light_constants_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(pstencil_native_scenario_lights_tu15_owns_entry(c.target)) {
            pstencil_run_native_scenario_lights_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(pstencil_native_light_shape_tu15_owns_entry(c.target)) {
            pstencil_run_native_light_shape_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(pstencil_native_light_update_tu15_owns_entry(c.target)) {
            pstencil_run_native_light_update_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(c.target==0xc2a80u || c.target==0xc3300u || c.target==0xc35d0u) {
            source_run_effect_light_view_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_receiver_request_tu15_owns_entry(c.target)) {
            source_run_receiver_request_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_death_cycle_runtime_tu15_owns_entry(c.target)) {
            const auto &owner=services();
#ifdef HALO2_NATIVE_FRAME_TICK
            // Event publication reaches 17BA50 through the internal
            // 17BB10 owner, without another trip through the World.
            std::optional<native_frame_effect_transfer::Scope> matrix;
            if((c.target==0x17beb0u || c.target==0x17ba50u) && !c.tail && !o &&
               !native_frame_effect_transfer::Provider::current && &m==&bank)
                matrix.emplace(effect_frame_owner(),owner,this,valid_frame_transfer);
            std::optional<native_indexed_gate_transfer::Scope> gate;
            if(!o)gate.emplace(effect_frame_owner(),owner,this,valid_frame_transfer,
                               native_indexed_gate_transfer::Unit::death_cycle);
            std::optional<native_object_scalar_transfer::Scope> scalar;
            if(!o && (c.target==0x17c370u || c.target==0x17c6e0u))
                scalar.emplace(effect_frame_owner(),owner,this,valid_frame_transfer,
                               native_object_scalar_transfer::Unit::effect);
#endif
            source_run_death_cycle_runtime_tu15(m,c.target,a,fp,owner,o);return;
        }
        // Reuse the already-verified compiled CRT leaves used by native startup.
        if(c.target==0x3817f0u) {
            source_run_ratio_threshold_crt_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(c.target==0x380d50u || c.target==0x380d30u ||
           c.target==0x381010u || c.target==0x3811b0u) {
            source_run_environment_crt_pair_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_map_world_support_tu15_owns_entry(c.target)) {
            const auto &owner=services();
#ifdef HALO2_NATIVE_FRAME_TICK
            std::optional<native_player_relation_transfer::Scope> ancestry;
            if(!o && native_player_relation_transfer::entry(c.target))
                ancestry.emplace(effect_frame_owner(),owner,this,valid_frame_transfer);
#endif
            source_run_map_world_support_tu15(m,c.target,a,fp,owner,o);return;
        }
        if(source_ui_script_startup_tu15_owns_entry(c.target)) {
            source_run_ui_script_startup_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(c.target==0x680c0u) {
            source_run_network_session_startup_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_scene_device_constructor_tu15_owns_entry(c.target)) {
#ifdef HALO2_NATIVE_FRAME_TICK
            // 10DD10 enters the machine through its type callback. Only
            // 117CDF inside that frame can hand the query to Shadow.
            std::optional<native_frame_sphere_flood::Scope> machine_query;
            if(c.instruction==0x10dd5bu && c.target==0x1179c0u && !c.tail && !o &&
               image==SourcePhysicsContactImage::TitleUpdate15 && &m==&bank &&
               !native_frame_sphere_flood::Provider::current)
                machine_query.emplace(effect_frame_owner(),services(),this,valid_frame_transfer,fp,
                                      native_frame_sphere_flood::Caller::machine,a.gp[4]);
#endif
            if(c.target==0xf0e70u) {
                SourcePhysicsEntryObservation diagnostic(m,c.target,[&]{return a;});
                source_run_scene_device_constructor_tu15(m,c.target,a,fp,services(),o);return;
            }
            source_run_scene_device_constructor_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_first_person_light_pose_tu15_owns_entry(c.target)) {
            source_run_first_person_light_pose_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_model_render_tu15_owns_entry(c.target)) {
            run_model_entry(c.target,a,o);return;
        }
        if(source_collision_instance_storage_tu15_owns_entry(c.target)) {
            source_run_collision_instance_storage_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_vehicle_occupancy_tu15_owns_entry(c.target)) {
            source_run_vehicle_occupancy_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_conveyor_tu15_owns_entry(c.target)) {
            source_run_conveyor_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_collision_query_tu15_owns_entry(c.target)) {
            source_run_collision_query_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(c.target==0xdc540u) {
            source_run_damage_model_children_tu15(m,a,fp,services(),o);return;
        }
        if(source_damage_receiver_tu15_owns_entry(c.target)) {
            source_run_damage_receiver_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_vehicle_auxiliary_tu15_owns_entry(c.target)) {
            source_run_vehicle_auxiliary_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_vehicle_evasion_tu15_owns_entry(c.target)) {
            source_run_vehicle_evasion_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_constraint_instance_tu15_owns_entry(c.target)) {
            source_run_constraint_instance_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_body_impulse_tu15_owns_entry(c.target)) {
            source_run_body_impulse_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_cloth_tu15_owns_entry(c.target)) {
            source_run_cloth_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(c.target==native_tu15_liquid_widget::retirement_entry) {
            native_tu15_liquid_widget::retire(m,a,fp,services(),o);return;
        }
        if(source_physics_deactivation_tu15_owns_entry(c.target)) {
            source_run_physics_deactivation_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_sound_dsp_image_tu15_owns_entry(c.target)) {
            source_run_sound_dsp_image_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_campaign_audio_tu15_owns_entry(c.target)) {
            source_run_campaign_audio_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_object_sound_tu15_owns_entry(c.target)) {
            source_run_object_sound_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_object_loop_audio_tu15_owns_entry(c.target)) {
            source_run_object_loop_audio_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_weapon_hud_tu15_owns_entry(c.target)) {
            source_run_weapon_hud_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_crt_float_tu15_owns_entry(c.target)) {
            source_run_crt_float_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_object_name_lookup_tu15_owns_entry(c.target)) {
            source_run_object_name_lookup_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_workshop_script_builtins_tu15_owns_entry(c.target)) {
            source_run_workshop_script_builtins_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_cinematic_shadow_control_tu15_owns_entry(c.target)) {
            source_run_cinematic_shadow_control_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_shadow_frame_tu15_owns_entry(c.target)) {
            const auto &owner=services();
#ifdef HALO2_NATIVE_FRAME_TICK
            std::optional<native_light_scalar_transfer::Scope> light_scale;
            if(!o && !c.tail && c.instruction==0x41a31u && c.target==0xc0700u &&
               image==SourcePhysicsContactImage::TitleUpdate15 && light_caller_mode()==LightCallerMode::native)
                light_scale.emplace(effect_frame_owner(),owner,this,valid_frame_transfer,light_caller_stats);
#endif
            source_run_shadow_frame_tu15(m,c.target,a,fp,owner,o);return;
        }
        if(source_shadow_array_swap_tu15_owns_entry(c.target)) {
            source_run_shadow_array_swap_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_transparent_group_tu15_owns_entry(c.target)) {
            source_run_transparent_group_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_transparent_collection_tu15_owns_entry(c.target)) {
            source_run_transparent_collection_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_havok_static_lifetime_tu15_owns_entry(c.target)) {
            source_run_havok_static_lifetime_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_recorded_animation_tu15_owns_entry(c.target)) {
            std::optional<SourcePhysicsEntryObservation> observation;
            if(c.instruction!=c.target)observation.emplace(m,c.target,[&]{return a;});
            source_run_recorded_animation_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_damage_feedback_tu15_owns_entry(c.target)) {
            std::optional<SourcePhysicsEntryObservation> nested;
            if(c.instruction!=c.target)nested.emplace(m,c.target,[&]{return a;});
            source_run_damage_feedback_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_object_material_tu15_owns_entry(c.target)) {
            SourcePhysicsEntryObservation diagnostic(m,c.target,[&]{return a;});
            source_run_object_material_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_level_handles_new_map_tu15_owns_entry(c.target)) {
            source_run_level_handles_new_map_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(c.target==0x171e10u || c.target==0x228260u) {
            source_run_render_object_startup_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_geometry_cache_frame_tu15_owns_entry(c.target)) {
            source_run_geometry_cache_frame_tu15(m,c.target,a,fp,services(),o);return;
        }
        // The general tagged allocator also serves other SDK clients. This
        // path owns only the cache signature's ordinary close frame.
        const bool cache_signature_free=c.instruction==0x2e0778u && c.target==0x122c0u && !c.tail;
        if(image==SourcePhysicsContactImage::TitleUpdate15 &&
           (native_campaign_map_recovery_tu15_owns_entry(c.target) || cache_signature_free)) {
            native_campaign_map_recovery_tu15_run(m,c.target,a,fp,services(),o);
            if(cache_owner.is_mcc() && c.instruction==0x12530au && c.target==0x1a4e80u &&
                a.gp[0]>=native_campaign_cache_registry_lookup_tu15::slot_count)
                throw FormatError("Prepared MCC cache header is absent from the native registry");
            return;
        }
        if(source_campaign_activation_tu15_owns_entry(c.target)) {
            source_run_campaign_activation_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_result_recording_support_tu15_owns_entry(c.target)) {
            source_run_result_recording_support_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_unit_view_reset_tu15_owns_entry(c.target)) {
            source_run_unit_view_reset_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_unit_animation_cancel_tu15_owns_entry(c.target)) {
            source_run_unit_animation_cancel_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(native_authored_control_point::owns_entry(c.target)) {
            native_authored_control_point::run_entry(m,c.target,a,fp,services(),o);return;
        }
        if(c.instruction!=c.target && (c.target==0x335150u || c.target==0x33a1b0u)) {
            const bool class_lock=c.target==0x335150u && (c.instruction==0x335ec2u ||
                c.instruction==0x337749u || c.instruction==0x338b53u || c.instruction==0x338e91u);
            const bool pool_lock=c.target==0x33a1b0u && c.instruction==0x337756u;
            if(&m!=&bank || c.tail || (!class_lock && !pool_lock) || word(m,a.gp[4])!=c.instruction+5u)
                throw FormatError("Native replication semaphore teardown caller differs");
        }
        if(source_try_replication_semaphore_live_support_tu15(m,c.target,a,fp,services(),o))return;
        if(image==SourcePhysicsContactImage::TitleUpdate15 &&
           source_try_replication_entity_allocator_tu15(m,c,a,fp,services(),o))return;
        if(source_physics_live_support_tu15_owns_entry(c.target)) {
#ifdef HALO2_NATIVE_FRAME_TICK
            std::optional<native_frame_camera_aim::Scope> aim;
            if(!o && !c.tail && &m==&bank && c.target==0xcd4a0u &&
               (c.instruction==0x244fa5u || c.instruction==0x2450f8u))
                aim.emplace(effect_frame_owner(),services(),this,valid_frame_transfer,a.gp[4]);
#endif
            source_run_physics_live_support_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_vehicle_bv_agent_tu15_owns_entry(c.target)) {
            source_run_vehicle_bv_agent_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_particle_swarm_tu15_owns_entry(c.target)) {
            source_run_particle_swarm_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(c.target==0x2aa360u && source_script_effect_tu15_owns_entry(c.target)) {
            source_run_script_effect_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_campaign_cinematic_tu15_owns_entry(c.target)) {
            source_run_campaign_cinematic_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_campaign_completion_tu15_owns_entry(c.target)) {
            source_run_campaign_completion_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_texture_camera_producer_tu15_owns_entry(c.target)) {
            source_run_texture_camera_producer_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_campaign_camera_tu15_owns_entry(c.target)) {
            source_run_campaign_camera_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(native_campaign_screen_lifecycle_tu15_owns_entry(c.target)) {
            native_campaign_screen_lifecycle_tu15_run(m,c.target,a,o);return;
        }
        if(native_campaign_screen_timed_tu15_owns_entry(c.target)) {
            native_campaign_screen_timed_tu15_run(m,c.target,a,o);return;
        }
        if(source_animation_composition_tu15_owns_entry(c.target)) {
            source_run_animation_composition_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_object_functions_tu15_owns_entry(c.target)) {
            source_run_object_functions_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_unit_cinematic_tu15_owns_entry(c.target)) {
            source_run_unit_cinematic_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_unit_speech_tu15_owns_entry(c.target)) {
            source_run_unit_speech_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_resource_cache_pressure_tu15_owns_entry(c.target)) {
            source_run_resource_cache_pressure_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_lens_flare_tu15_owns_entry(c.target)) {
            source_run_lens_flare_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_lens_query_tu15_owns_entry(c.target)) {
            source_run_lens_query_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_effect_particle_frame_tu15_owns_entry(c.target)) {
            source_run_effect_particle_frame_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_effect_particle_draw_tu15_owns_entry(c.target)) {
            const auto &owner=services();
#ifdef HALO2_NATIVE_FRAME_TICK
            std::optional<native_indexed_gate_transfer::Scope> gate;
            if(!o)gate.emplace(effect_frame_owner(),owner,this,valid_frame_transfer,
                               native_indexed_gate_transfer::Unit::particle_draw);
#endif
            source_run_effect_particle_draw_tu15(m,c.target,a,fp,owner,o);return;
        }
        if(source_state_context_startup_tu15_owns_entry(c.target)) {
            source_run_state_context_startup_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(native_campaign_ai_queries_tu15_owns_entry(c.target)) {
            native_campaign_ai_queries_tu15_run(m,c.target,a,services(),o);return;
        }
        if(native_campaign_ai_behavior_reset_tu15_owns_entry(c.target)) {
            native_campaign_ai_behavior_reset_tu15_run(m,c.target,a,o);return;
        }
        if(native_campaign_ai_area_tu15_owns_entry(c.target)) {
            native_campaign_ai_area_tu15_run(m,c.target,a,o);return;
        }
        if(native_campaign_ai_clump_retirement_tu15_owns_entry(c.target)) {
            native_campaign_ai_clump_retirement_tu15_run(m,c.target,a,services());return;
        }
        if(native_campaign_ai_combat_reset_tu15_owns_entry(c.target)) {
            native_campaign_ai_combat_reset_tu15_run(m,c.target,a,services());return;
        }
        if(native_campaign_unit_action_support_tu15_owns_call(c.target,a)) {
            native_campaign_unit_action_support_tu15_run(m,c.target,a,services());return;
        }
        if(native_campaign_unit_animation_reset_tu15_owns_entry(c.target)) {
            native_campaign_unit_animation_reset_tu15_run(m,c.target,a,services());return;
        }
        if(source_campaign_ai_conditions_tu15_owns_entry(c.target)) {
            source_run_campaign_ai_conditions_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_campaign_ai_scalar_defaults_tu15_owns_entry(c.target)) {
            source_run_campaign_ai_scalar_defaults_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && !c.tail &&
           c.instruction==0x1eb86cu && c.target==0x1fbb80u && word(m,a.gp[4])==0x1eb871u) {
            last_instruction=c.target;
            a.floating_point=a.floating_point.value_or(fp);
            native_campaign_ai_movement_resume_call_tu15(m,c.target,a,{},o);return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && native_campaign_ai_waypoint_call_tu15(m,c,a)) {
            last_instruction=c.target;
            a.floating_point=a.floating_point.value_or(fp);
            native_campaign_ai_movement_resume_call_tu15(m,c.target,a,{},o);return;
        }
        if(source_campaign_ai_object_decisions_tu15_owns_entry(c.target)) {
            source_run_campaign_ai_object_decisions_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_campaign_ai_object_callbacks_tu15_owns_entry(c.target)) {
            source_run_campaign_ai_object_callbacks_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_campaign_birth_query_variants_tu15_owns_entry(c.target)) {
            source_run_campaign_birth_query_variants_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_campaign_ai_actor_behavior_tu15_owns_entry(c.target)) {
            source_run_campaign_ai_actor_behavior_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_campaign_ai_placement_settings_tu15_owns_entry(c.target)) {
            source_run_campaign_ai_placement_settings_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_campaign_runtime_tu15_owns_entry(c.target)) {
            source_run_campaign_runtime_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_ctf_activation_tu15_owns_entry(c.target)) {
            source_run_ctf_activation_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_ctf_configuration_tu15_owns_entry(c.target)) {
            source_run_ctf_configuration_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_ctf_player_iterator_tu15_owns_entry(c.target)) {
            source_run_ctf_player_iterator_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_ctf_activation_spawn_tu15_owns_entry(c.target)) {
            source_run_ctf_activation_spawn_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_ctf_flag_position_tu15_owns_entry(c.target)) {
            source_run_ctf_flag_position_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_multiplayer_engines_tu15_owns_entry(c.target)) {
#ifdef HALO2_NATIVE_FRAME_TICK
            // Only the player phase enters the bound 15082A search.
            std::optional<native_frame_player_sphere::Scope> player_sphere;
            if(c.target==0x1503d0u && c.instruction==c.target && !c.tail && !o &&
               image==SourcePhysicsContactImage::TitleUpdate15 && &m==&bank)
                player_sphere.emplace(effect_frame_owner(),services(),this,valid_frame_transfer,a.gp[4],fp);
#endif
            source_run_multiplayer_engines_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_teleporter_tu15_owns_entry(c.target)) {
            source_run_teleporter_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_ai_actor_contact_selector_tu15_owns_entry(c.target)) {
            source_run_ai_actor_contact_selector_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(source_ai_actor_tu15_owns_entry(c.target)) {
            source_run_ai_actor_tu15(m,c.target,a,fp,services(),o);return;
        }
        // Complete custom-controller/query bodies already belong to this
        // module. Native campaign callers also enter them directly, outside
        // its usual AI-frame root. Its dispatcher retains their full ABI.
        if(source_level_handles_startup_tu15_owns_entry(c.target)) {
            source_run_level_handles_startup_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(owns_d3950_node_progress_call(image,c)) {
            source_run_ai_frame_tu15(m,c.target,a,fp,services(),o);return;
        }
        if(c.target==0x11dc00u || c.target==0x11dd90u || source_ai_frame_tu15_owns_entry(c.target)) {
            source_run_ai_frame_tu15(m,c.target,a,fp,services(),o);return;
        }
        // Reuse the complete physical wrappers and their retained page owner.
        // These actual TU1.5 entries correspond to the existing internal IDs.
        if(c.target==0x2db45au || c.target==0x2db4cau) {
            if(!arena)throw FormatError("Native physical wrapper requires its retained arena owner");
            arena->run(c.target==0x2db45au?0x2d79aau:0x2d7a1au,a);return;
        }
        const auto sp=a.gp[4];
        if(sound_dma && (c.instruction==0x38b292u || c.instruction==0x38c08fu)) {
            const auto output=word(m,sp+4u);
            const auto expected=c.instruction==0x38b292u?a.gp[5]-8u:a.gp[6]+0x78u;
            if(c.tail || c.target!=0x80000080u || word(m,0x41b668u)!=c.target ||
                word(m,sp)!=c.instruction+6u || output!=expected || std::this_thread::get_id()!=main_thread)
                throw FormatError("Native DirectSound voice clock lost its original import or destination");
            bank.validate_mutable_view(output,8u);
            const auto time=source_execution_input(bank,SourceExecutionInputKind::UtcFiletime,c.instruction,
                [this]{return clocks->utc_filetime()+utc_adjustment;});
            put(m,output,std::uint32_t(time));put(m,output+4u,std::uint32_t(time>>32u));
            a.gp[4]+=8u;return;
        }
        if(c.instruction==0x33a4d3u && c.target==0x80000080u && c.tail) {
            const auto resume=word(m,sp);
            const auto output=word(m,sp+4u);
            const bool crt_time=resume==0x32bbbcu && output==a.gp[5]-8u;
            const bool cache_header_time=image==SourcePhysicsContactImage::TitleUpdate15 &&
                native_tu15_cache_header_clock_frame(a,[&](auto address){return word(m,address);});
            if(std::this_thread::get_id()!=main_thread || (!crt_time && !cache_header_time))
                throw FormatError("TU1.5 native system-time caller differs");
            const auto ticks=source_execution_input(bank,SourceExecutionInputKind::UtcFiletime,0,
                [this]{return clocks->utc_filetime()+utc_adjustment;});
            put(m,output,std::uint32_t(ticks));put(m,output+4u,std::uint32_t(ticks>>32u));
            a.gp[4]+=8u;return;
        }
        if(c.instruction==0x2db4d1u && c.target==0x800000b6u && c.tail) {
            if(word(m,0x41b648u)!=c.target || !arena)
                throw FormatError("TU1.5 resource-cache physical protection import differs");
            arena->protect_pages(word(m,sp+4),word(m,sp+8),word(m,sp+12));
            a.gp[4]+=16;return;
        }
        constexpr std::array native_exit_frames{
            std::pair{0x38313fu,0x383b30u},std::pair{0x381389u,0x383970u},std::pair{0x3835ffu,0x383c90u},
            std::pair{0x38342fu,0x383c10u},std::pair{0x38344fu,0x383c00u},
            std::pair{0x38346fu,0x383bf0u}};
        if(c.target==0x32b0b4u && !c.tail)for(const auto [site,callback]:native_exit_frames) {
            if(c.instruction!=site)continue;
            if(word(m,sp)!=site+5u || word(m,sp+4)!=callback)
                throw FormatError("TU1.5 Havok native exit registration frame differs");
            native_exits.callbacks.push_back(callback);
            // Native C runtime registration retains the actual destructor
            // through this source bank's lifetime and continuation.
            a.gp[0]=0;a.gp[4]+=4;return;
        }
        if((c.instruction==0x1a9e5fu || c.instruction==0x1a9ecdu) && c.target==0x125870u && !c.tail) {
            const auto locale=word(bank,0x4ecc1cu)+0x188u;
            const bool indices=c.instruction==0x1a9e5fu;
            const auto offset=word(m,locale+(indices?0x10u:0x14u));
            if(&m!=&bank || std::this_thread::get_id()!=main_thread || a.gp[7]!=locale ||
               prepared_locale_sections.size()!=2u || prepared_locale_read ||
               word(m,sp)!=c.instruction+5u || word(m,sp+4u)!=0xffffffffu ||
               word(m,sp+8u)!=offset || a.gp[indices?0u:1u]!=offset ||
               a.gp[2]!=word(m,locale+(indices?0u:4u)))
                throw FormatError("Original locale read differs from its actual MCC resource extent");
            const auto &section=prepared_locale_sections[indices?0u:1u];
            if(section.encoded_offset!=offset || section.transfer_bytes!=a.gp[6])
                throw FormatError("Prepared locale request differs from its admitted sector bounds");
            const PreparedLocaleRead request{section,a.gp[2]};
            struct LocaleReadScope {
                const PreparedLocaleRead *&active;
                ~LocaleReadScope() { active=nullptr; }
            } scope{prepared_locale_read};
            prepared_locale_read=&request;
            native_campaign_map_recovery_tu15_run(m,c.target,a,fp,services(),o);
            return;
        }
        if(c.instruction==0x1255e7u && c.target==0x125870u && !c.tail) {
            if(&m!=&bank || std::this_thread::get_id()!=main_thread || word(m,sp)!=0x1255ecu ||
                word(m,sp+4)!=0xffffffffu || word(m,sp+8)!=bsp.file_offset ||
                a.gp[0]!=bsp.file_offset || a.gp[2]!=bsp.region.address ||
                a.gp[6]!=((bsp.region.bytes.size()+511u)&~511u))
                throw FormatError("TU1.5 BSP I/O frame differs from the actual cache resource");
            if(canonical_cache) {
                if(!prepared_cache_queue)throw FormatError("Prepared BSP read has no selected file queue");
                source_deliver_runtime_cache_bsp_tu15(bank,bsp,native_cache_range(),[&] {
                    native_campaign_map_recovery_tu15_run(m,c.target,a,fp,services(),o);
                    return (a.gp[0]&255u)!=0u;
                });
                return;
            }
            source_deliver_runtime_cache_bsp_tu15(bank,bsp);
            a.gp[0]=(a.gp[0]&0xffffff00u)|1u;a.gp[4]+=12;return;
        }
        // Actual fresh-segment and retained-segment commitment frames in the
        // unchanged TU1.5 support bodies. This is the explicit native resource
        // ABI: source owns all free lists, headers, splitting and publication.
        if(c.instruction==0x33b3bfu && c.target==0x800000b8u) {
            // Whole33B3AC is the shared XAPI raw allocation wrapper. Its
            // original callers include the sound bit bank and four-byte
            // decal storage. Preserve the actual requested size; only host
            // page/address selection belongs to this native resource boundary.
            const auto bp=word(m,sp+4u),np=word(m,sp+12u),frame_=a.gp[5];
            if(c.tail || word(m,sp)!=0x33b3c5u || bp!=frame_+8u || np!=frame_+0xcu ||
                word(m,bp)!=0 || !word(m,np) || word(m,sp+8u)!=0 ||
                word(m,sp+16u)!=0x101000u || word(m,sp+20u)!=4u)
                throw FormatError("TU1.5 raw virtual-memory request differs from its original XAPI wrapper");
            const auto requested=word(m,np);
            const auto reservation=virtual_memory.allocate({0,0,requested,0x2000u,4u});
            if(reservation.status) {a.gp[0]=reservation.status;a.gp[4]+=24u;return;}
            const auto result=virtual_memory.allocate({reservation.base,0,reservation.bytes,0x1000u,4u});
            put(m,bp,result.base);put(m,np,result.bytes);a.gp[0]=result.status;a.gp[4]+=24u;return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && &m==&bank &&
            source_try_native_tu15_heap_growth_memory_call(bank,c,a,virtual_memory))return;
        if(c.target==0x184ec0u&&image==SourcePhysicsContactImage::TitleUpdate15) {
            if(sp<0x600c1000u||sp>0x600fffc0u)
                throw FormatError("Native support carrier has no retained caller DATA arena");
            const NativeTu15SupportCarrierHandoffPolicy policy{
                0x600c0000u,0x60100000u,(sp-0x1000u)&~15u,0x100u,
                !o&&(!physics_store_observer||physics_store_observer_read_only),
                &first_person_phase_active,&weapon_effect_phase_active,
                [this](auto pc){last_instruction=pc;}};
            if(native_tu15_handoff_support_carrier(m,c,a,policy,o,&native_support_carrier_handoffs))return;
        }
        if((c.target==0x2f73c0u||c.target==0x2f9ca0u||c.target==0x2fab70u)&&image==SourcePhysicsContactImage::TitleUpdate15) {
            if(sp<0x600c2000u||sp>0x600fffc0u)
                throw FormatError("Native overlap query has no retained caller DATA arena");
            const NativeTu15OverlapQueryHandoffPolicy policy{
                0x600c0000u,0x60100000u,(sp-0x2000u)&~15u,0x2000u,
                !o&&(!physics_store_observer||physics_store_observer_read_only),
                &first_person_phase_active,&weapon_effect_phase_active,
                [this](auto pc){last_instruction=pc;}};
            if(native_tu15_handoff_overlap_query(m,c,a,policy,services().timestamp_counter,
                o,&native_overlap_query_handoffs))return;
        }
        if(c.target==0x2f9990u&&image==SourcePhysicsContactImage::TitleUpdate15) {
            const NativeTu15SmallContactFactoryPolicy policy{0x600c0000u,0x60100000u,
                !o&&(!physics_store_observer||physics_store_observer_read_only),
                &first_person_phase_active,&weapon_effect_phase_active,
                [this](auto pc){last_instruction=pc;}};
            if(native_tu15_handoff_small_contact_factory(m,c,a,policy,
                native_tu15_make_pool_array_services(m,o),o,&native_small_contact_factories))return;
        }
        if(c.target==0x2f9960u&&image==SourcePhysicsContactImage::TitleUpdate15) {
            if(sp<0x600c0100u||sp>0x600fffc0u)
                throw FormatError("Native sphere cleanup has no retained caller DATA arena");
            const NativeTu15SmallContactFactoryPolicy policy{0x600c0000u,0x60100000u,
                !o&&(!physics_store_observer||physics_store_observer_read_only),
                &first_person_phase_active,&weapon_effect_phase_active,
                [this](auto pc){last_instruction=pc;}};
            if(native_tu15_handoff_sphere_cleanup(m,c,a,policy,(sp-0x100u)&~15u,
                native_tu15_make_pool_array_services(m,o),o,&native_sphere_cleanups))return;
        }
        if(const auto *entry=live_entry(c.target)) {
            const auto &e=*entry;
            using Module=physics_live_entries_tu15::Module;
            switch(e.module) {
            case Module::Damage:source_run_damage_delivery_runtime_selected_observations(m,e.canonical,a,image,fp,services(),o);return;
            case Module::World:source_run_physics_world_runtime_selected_observations(m,e.canonical,a,image,fp,services(),o);return;
            case Module::Pool:
                // The generated module already reports the selected image's
                // instruction PC. Mapping it again treats a TU1.5 PC as TU1.1.
                source_run_physics_pool_startup_runtime(m,e.canonical,a,image,fp,services(),o);return;
            case Module::Arena:source_run_physics_game_arena_runtime(m,e.canonical,a,image,fp,services(),o);return;
            case Module::MainHeap:source_run_physics_main_heap_runtime(m,e.canonical,a,image,fp,services(),o);return;
            case Module::Early:source_run_physics_early_initializer_runtime(m,e.canonical,a,image,fp,services(),o);return;
            case Module::Renderer:source_run_physics_renderer_storage_runtime(m,e.canonical,a,image,fp,services(),o);return;
            case Module::Process:
                source_run_process_heap_with_native_platform(bank,e.canonical,a,image,fp,
                    services(),virtual_memory,locks,lock_services(),o);return;
            case Module::Phantom: {
#ifdef HALO2_NATIVE_FRAME_TICK
                std::optional<native_frame_steering_power::Scope> steering;
                std::optional<native_frame_vehicle_contact::Scope> contact;
                if (!o && !c.tail && &m==&bank && c.instruction==0x10dd5bu &&
                    c.target==0xf2340u && e.actual==0xf2340u)
                    steering.emplace(effect_frame_owner(),services(),this,valid_frame_transfer,
                                     a.gp[4],native_frame_steering_power::enter,
                                     native_frame_steering_power::transfer);
                if (steering) contact.emplace(effect_frame_owner(),services(),this,valid_frame_transfer,
                                              a.gp[4],native_frame_vehicle_contact::run,wheel_member_call());
#endif
                auto control=a.floating_point.value_or(fp);
                source_run_physics_phantom_world_tu15_runtime(m,e.actual,a,control,services(),o);
                a.floating_point=control;return;
            }
            }
        }
        if(c.instruction==0x2db3b0u && c.target==allocation_callback && !c.tail) {
            if(std::this_thread::get_id()!=main_thread || word(m,sp)!=0x2dee63u || word(m,sp+4)!=10u)
                throw std::runtime_error("TU1.5 native allocation notification frame differs");
            const auto p=word(m,sp+8);allocations.push_back({word(m,p),word(m,p+4),word(m,p+8)});
            a.gp[4]+=12;return;
        }
        if(c.instruction==0x2deed4u && c.target==allocation_callback && !c.tail) {
            // Original RtlFreeHeap reports the payload before changing its
            // free lists. The log records the notification before the heap
            // owner produces the free result.
            const auto p=word(m,sp+8u);
            if(std::this_thread::get_id()!=main_thread || word(m,sp)!=0x2deed7u ||
                word(m,sp+4u)!=11u || p!=a.gp[5]-0x6cu || word(m,p+4u) || word(m,p+8u))
                throw FormatError("TU1.5 native free notification frame differs");
            const auto payload=word(m,p);
            std::erase_if(allocations,[&](const auto &row){return row.payload==payload;});
            a.gp[4]+=12u;return;
        }
        if(c.target==0xc7d70u && !c.tail) {
            // Native C7D70, the unit's global impulse-sound helper. Campaign
            // C7580 reaches it for the flashlight (AX=5 on, 4 off). The
            // original frame is rebuilt exactly and 18C000 keeps its owner.
            const auto globals=word(m,0x4ecc1cu),sounds=word(m,globals+0x134u);
            const auto sound=word(m,sounds+0xe8u+std::uint32_t(std::int32_t(std::int16_t(a.gp[0])))*8u);
            a.gp[1]=globals;a.gp[2]=sounds;a.gp[0]=sound;
            if(sound!=0xffffffffu) {
                auto frame=a.gp[4]-0x14u;                 // sub esp,10; push edi
                put(m,frame,a.gp[7]);put(m,frame+8u,sound);
                a.gp[0]=0x4000095u;a.gp[7]=frame+4u;
                put(m,frame+4u,0xffffffffu);put(m,frame+0xcu,0x3f800000u);put(m,frame+0x10u,0u);
                put(m,frame-4u,0xc7dbfu);a.gp[4]=frame-4u; // call 18C000
                required_entry(m,{0xc7dbau,0x18c000u,false},a,o);
                if(a.gp[4]!=frame)throw std::runtime_error("TU1.5 native C7D70 sound call returned an unbalanced frame");
                a.gp[7]=word(m,frame);a.gp[4]=frame+0x14u;  // pop edi; add esp,10
            }
            a.gp[4]+=4u;return;
        }
        std::ostringstream message;message<<"TU1.5 live world owner missing at "<<std::hex
            <<c.instruction<<" -> "<<c.target<<" return "<<word(m,sp);
        throw std::runtime_error(message.str());
    }
    SourcePhysicsWorldRuntimeAbi caller_abi() const {
        const auto caller=nested_caller_frame?nested_caller_frame->first:stack;
        SourcePhysicsWorldRuntimeAbi a{};a.eflags=2;a.fs_base=tls;a.gp[4]=caller;
        a.floating_point=fp;return a;
    }
    SourcePhysicsWorldRuntimeAbi frame(std::span<const std::uint32_t>args,std::uint32_t return_address=0x60300000u) {
        require_executor();
        if(std::this_thread::get_id()!=main_thread)
            throw std::runtime_error("TU1.5 live world caller thread differs");
        auto a=caller_abi();const auto caller=a.gp[4];
        if(args.size()>0x1000)throw std::runtime_error("TU1.5 live call arguments exceed native frame");
        if(nested_caller_frame && std::uint64_t(caller)+4u+args.size()*4u>nested_caller_frame->second)
            throw FormatError("Nested native output arguments overlap the active original caller");
        put(bank,caller,return_address);
        // The projected sphere query supplies two 512-word inline arrays.
        // Keep their exact stack bytes and logical store count, with scalar
        // writes for nested callers, taped input and nonordinary backing.
        if(args.size()>=512 && !nested_caller_frame && !execution_inputs &&
           !main_receipts.anchors(caller+4u,args.size_bytes())) {
            static const bool reference=[] {
                const auto* value=std::getenv("HALO2_REFERENCE_SOURCE_CALL_WORD_STORES");return value && *value;
            }();
            const std::array<const void*,1> inert{{&main_receipts}};
            if(!reference && source_runtime_try_write_words(bank,caller+4u,args,mutations.serial,inert))return a;
        }
        for(unsigned i=0;i<args.size();++i)put(bank,caller+4+i*4,args[i]);
        return a;
    }
    void capture_gameplay_fade(unsigned phase,const SourcePhysicsWorldRuntimeAbi& parent) {
        if(phase) {
            if(!gameplay_fade_activation_observer)return;
            //15A7C9 has EAX=the actual initialized player row;14F755
            // has ESI=the actual successfully bound player row. Neither
            // changes source local-view or the separate respawn owner.
            const auto row=phase==1?parent.gp[0]:parent.gp[6];
            const auto pool=word(bank,0x4f54f4u),rows=word(bank,pool+0x44u);
            if(row<rows || (row-rows)%0x21cu || (row-rows)/0x21cu>=16u)
                throw FormatError("Original gameplay fade activation lost its actual player row");
            const auto player=(word(bank,row,2)<<16u)|((row-rows)/0x21cu);
            if(record(pool,player)!=row)throw FormatError("Original gameplay fade activation lost its salted player");
            if(!parent.floating_point)throw FormatError("Original fade activation omitted its active FP context");
            const auto engine=word(bank,0x4f63b8u),clock=word(bank,0x51df54u),kind=word(bank,engine+0xc14u);
            const SourceGameplayFadeActivationTu15 event{player,kind<=10u && word(bank,0x56dfa0u+kind*4u)!=0,
                std::bit_cast<std::int16_t>(std::uint16_t(word(bank,clock+2u,2))),parent.floating_point->x87_control_word,parent.floating_point->mxcsr};
            SourceExecutionObserverScope read_only(bank);gameplay_fade_activation_observer(event);return;
        }
        if(!gameplay_fade_observer)return;
        capture_gameplay_fade_frame(parent.floating_point);
    }
    // Native frame owners publish this actual bank/FP boundary directly.
    // No original CPU register or stack image is reconstructed for observation.
    void capture_gameplay_fade_frame(const std::optional<SourcePhysicsFactoryFloatingPoint>& floating_point) {
        if(!gameplay_fade_observer)return;
        const auto engine=word(bank,0x4f63b8u),game=word(bank,0x4f3218u),clock=word(bank,0x51df54u);
        SourceGameplayFadeFrameTu15 out;
        const auto kind=word(bank,engine+0xc14u);out.engine_present=kind<=10u && word(bank,0x56dfa0u+kind*4u)!=0;
        out.tick=word(bank,clock+8u);out.round_start_tick=word(bank,engine+0x70u);
        out.raw_mode=std::uint8_t(word(bank,game+0xcu,1));
        out.phase=std::bit_cast<std::int16_t>(std::uint16_t(word(bank,engine+0x6cu,2)));
        out.rate=std::bit_cast<std::int16_t>(std::uint16_t(word(bank,clock+2u,2)));
        out.phase_counter_before=std::bit_cast<std::int16_t>(std::uint16_t(word(bank,engine+0xfau,2)));
        out.pending_phase=std::bit_cast<std::int32_t>(word(bank,engine+0xc04u));
        out.life_limit=std::bit_cast<std::int32_t>(word(bank,game+0x1b8u));
        if(!floating_point)throw FormatError("Original gameplay fade observation omitted its active FP context");
        out.x87_control_word=floating_point->x87_control_word;out.mxcsr=floating_point->mxcsr;
        const auto pool=word(bank,0x4f54f4u),rows=word(bank,pool+0x44u);
        if(word(bank,pool+0x20u)!=16u || word(bank,pool+0x24u)!=0x21cu)
            throw FormatError("Original gameplay fade player pool schema differs");
        const auto occupied=word(bank,word(bank,pool+0x48u));
        for(unsigned slot=0;slot<16;++slot)if(occupied&(1u<<slot)) {
            const auto row=rows+slot*0x21cu;out.identities[slot].player=(word(bank,row,2)<<16u)|slot;
            auto &p=out.players[slot];p.present=true;p.current_unit=word(bank,row+0x2cu);
            p.flags=std::uint16_t(word(bank,row+2u,2));p.membership=std::bit_cast<std::int8_t>(std::uint8_t(word(bank,row+0xc0u,1)));
            p.lives=std::bit_cast<std::int16_t>(std::uint16_t(word(bank,row+0x1acu,2)));
            p.respawn_seconds=std::bit_cast<std::int32_t>(word(bank,row+0x170u));
        }
        SourceExecutionObserverScope read_only(bank);gameplay_fade_observer(out);
    }
    void capture_player_scoreboard_gate(const SourcePhysicsWorldRuntimeAbi& parent) {
        if(!player_scoreboard_observer)return;
        const auto pool=word(bank,0x4f54f4u),player=word(bank,parent.gp[4]+0x1cu);
        const auto row=record(pool,player);
        if(!row || row!=parent.gp[6])
            throw FormatError("Original15E6BC scoreboard frame lost its full player owner");
        const auto engine=word(bank,0x4f63b8u),game=word(bank,0x4f3218u),clock=word(bank,0x51df54u);
        SourcePlayerScoreboardGateTu15 gate;
        gate.tick=std::bit_cast<std::int32_t>(word(bank,clock+8u));
        gate.respawn_seconds=std::bit_cast<std::int32_t>(word(bank,row+0x170u));
        gate.life_limit=std::bit_cast<std::int32_t>(word(bank,game+0x1b8u));
        gate.current_unit=word(bank,row+0x2cu);gate.player_flags=std::uint16_t(word(bank,row+2u,2));
        gate.lives_remaining=std::bit_cast<std::int16_t>(std::uint16_t(word(bank,row+0x1acu,2)));
        gate.lifecycle=std::bit_cast<std::int16_t>(std::uint16_t(word(bank,engine+0x6cu,2)));
        gate.options_state=std::uint8_t(word(bank,game+0xcu,1));
        gate.engine_status=std::bit_cast<std::int32_t>(word(bank,engine+0xc04u));
        const auto watched=word(bank,row+0x1b0u);
        if(gate.current_unit==0xffffffffu && watched!=0xffffffffu) {
            const auto target=record(pool,watched);
            // Exact1656D0 exclusion predicate. Its source-owned flag/timer
            // writes still execute in the untouched original caller below.
            if(target && word(bank,target+0xc4u,1) && word(bank,target+0x28u,2)==0xffffu &&
                !(word(bank,target+2u,2)&2u)) {
                const auto elapsed=(gate.player_flags&0x1000u)?
                    std::bit_cast<std::int32_t>(std::uint32_t(gate.tick)-word(bank,row+0x190u)):0;
                const auto rate=std::bit_cast<std::int16_t>(std::uint16_t(word(bank,clock+2u,2)));
                gate.death_observer_excluded=elapsed<std::int32_t(rate)*10;
            }
        }
        SourceExecutionObserverScope read_only(bank);player_scoreboard_observer({player,gate});
    }
    void capture_player_status_phase(const SourcePhysicsWorldRuntimeAbi& parent) {
        capture_player_status_bank(parent.gp[4]);
    }
    void capture_player_status_bank(std::optional<std::uint32_t> caller_stack) {
        if(!player_status_observer)return;
        const auto engine=word(bank,0x4f63b8u),game=word(bank,0x4f3218u);
        const auto kind=word(bank,engine+0xc14u);
        if(kind>10u || !word(bank,0x56dfa0u+kind*4u))return;
        const auto pool=word(bank,0x4f54f4u),rows=word(bank,pool+0x44u);
        if(word(bank,pool+0x20u)!=16u || word(bank,pool+0x24u)!=0x21cu)
            throw FormatError("Original status phase player pool schema differs");
        const auto occupied=word(bank,word(bank,pool+0x48u));
        const auto users=word(bank,0x4f54f0u);
        const auto lifecycle=std::bit_cast<std::int16_t>(std::uint16_t(word(bank,engine+0x6cu,2)));
        const bool special=word(bank,game+0x1128u,1)!=0;
        const auto options_state=std::uint8_t(word(bank,game+0xcu,1));
        const auto engine_status=std::bit_cast<std::int32_t>(word(bank,engine+0xc04u));
        SourcePlayerStatusPhaseTu15 event{word(bank,word(bank,0x51df54u)+8u),{}};
        CallerFrame caller(*this,caller_stack.value_or(0u));
        for(unsigned i=0;i<16;++i)if(occupied&(1u<<i)) {
            const auto row=rows+i*0x21cu;
            const auto player=(word(bank,row,2)<<16u)|i;
            const auto view=std::bit_cast<std::int16_t>(std::uint16_t(word(bank,row+0x28u,2)));
            std::int32_t status;
            if(view>=0 && view<4 && word(bank,users+0xcu+unsigned(view)*4u)==player) {
                // The complete original161610 just published this local
                // descriptor. Preserve its phase rather than querying again.
                status=std::bit_cast<std::int32_t>(word(bank,0x4f63d8u+unsigned(view)*12u));
            } else {
                // Host-remote participants have no host local-view cache.
                // Execute the same complete selector against this exact phase
                // and actual mode/ranking owners, below the active caller ESP.
                auto query=frame(std::array{player});run_actual(0x1618b0u,query);
                status=std::bit_cast<std::int32_t>(query.gp[0]);
            }
            event.players.push_back({player,{status,lifecycle,special,options_state,engine_status}});
        }
        SourceExecutionObserverScope read_only(bank);player_status_observer(event);
    }
    void run(std::uint32_t entry,SourcePhysicsWorldRuntimeAbi&a,
        const SourcePhysicsContactRecordObserver&o={}) {
        source_execution_untracked(bank,entry);Execution execution(*this);
        SourceObjectAttachmentBindingTu15 attachment_events(bank,[this](const auto &event){model_attachments[event.child]=event;});
        VehicleInputCall input_call(*this);
        SourceVehicleInputResetBindingTu15 input_events(bank,[this](const auto &event){vehicle_input_resets.push_back(event);});
        SourceGameplayFadePhaseBindingTu15 fade_phase(bank,[this](unsigned phase,const auto& parent){capture_gameplay_fade(phase,parent);});
        SourcePlayerStatusPhaseBindingTu15 status_phase(bank,[this](const auto& parent){capture_player_status_phase(parent);},
            [this](const auto& parent){capture_player_scoreboard_gate(parent);});
        try {
            if(entry==0x133760u || entry==0x1360f0u || entry==0x165740u)
                source_run_physics_renderer_storage_with_native_pages(bank,entry,a,fp,services(),pool_storage,o);
            else if(entry==0x1c5f00u || entry==0x1f15b0u)
                source_run_physics_early_initializer_with_native_storage(bank,entry,a,fp,services(),pool_storage,o);
            else source_run_physics_world_runtime_selected_observations(bank,entry,a,image,fp,services(),o);
        }catch(const std::exception&e) {
            std::ostringstream message;message<<"TU1.5 live root "<<std::hex<<entry
                <<" at "<<last_instruction<<": "<<e.what();
            throw std::runtime_error(message.str());
        }
    }
    std::uint32_t call(std::uint32_t entry,std::span<const std::uint32_t>args={}) {
        auto a=frame(args);run(entry,a);return a.gp[0];
    }
    std::uint32_t call_actual(std::uint32_t entry,std::span<const std::uint32_t>args={}) {
        auto a=frame(args);
        run_actual(entry,a);return a.gp[0];
    }
    void update_native_bsp_object_associations(NativeTu15BspObjectAssociationPhase phase) {
        const bool loading=phase==NativeTu15BspObjectAssociationPhase::load;
        if(loading)++native_bsp_association_dispatches;
        try {
            source_execution_untracked(bank,loading?0x2190c0u:0x2190e0u);
            Execution execution(*this);
            const auto first=bank.find_unowned_range(0x70000000u,0x100000000ull,32u,16u);
            if(!first) {
                ++native_bsp_association_resource_refusals;
                throw FormatError("Native BSP association requires disjoint logical iterator DATA");
            }
            std::vector<NativeTu15ContactPrivateRange> retained;
            bank.visit_region_metadata([&](const auto&region) {
                // Complete reservations are retained owners too. Copy scalar
                // topology only; no bank payload or borrowed span escapes.
                if(region.bytes>0xffffffffull) {
                    ++native_bsp_association_resource_refusals;
                    throw FormatError("Native BSP association retained extent exceeds32-bit range");
                }
                retained.push_back({region.address,std::uint32_t(region.bytes)});
            });
            SourcePhysicsContactRecordObserver observe;
            if(physics_store_observer)observe=[this](const auto &store) {
                last_instruction=store.instruction;
                physics_store_observer(store);
            };
            native_tu15_update_bound_bsp_object_associations(bank,phase,{*first,32u},retained,
                observe,&native_bsp_associations);
        } catch(...) {++native_bsp_association_refusals;throw;}
    }
    NativeTu15BspObjectAssociationStats native_bsp_associations;
    std::uint64_t native_bsp_association_dispatches{},native_bsp_association_refusals{},
        native_bsp_association_resource_refusals{};
    NativeTu15PhysicsFrameExecutionStats native_physics_frames;
    NativeTu15WorldIntegrationStats native_physics_integrations;
    NativeTu15LookInitializationBindingActivity native_look_initialization;
    NativeTu15LookInitializationBindingActivity native_remote_look_birth_initialization, native_input_collection_look_initialization;
    NativeTu15LookReorientationBindingActivity native_look_reorientation;
    NativeTu15LookPipelineActivity native_look_pipeline;
    std::uint64_t native_world_residual_calls{};
    void step_native_physics_frame() {
        ForgePhysics::Binding placed_geometry(forge_surfaces,bank);
        // The world phase is a genuine standalone host call: no caller reads
        // the old root's volatile registers. Keep the true fresh FP/live-value
        // boundary and marshal only the residual owners' proved arguments.
        auto state=frame({});
        const auto continuation=word(bank,state.gp[4]);
        NativeTu15PhysicsFrameFp context{state.floating_point->x87_control_word,
            state.x87_status,state.floating_point->mxcsr};
        source_execution_untracked(bank,0x1cc8d0u);Execution execution(*this);
        NativeTu15PhysicsFrameObservation diagnostic(bank,context,state);
        // The semantic kernel labels each completed store itself. Publish
        // that diagnostic site before delivering the registered collector;
        // the last residual instruction is not the native write's source PC.
        SourcePhysicsContactRecordObserver observed;
        if(physics_store_observer)observed=[this,collector=physics_store_observer](const auto &store) {
            last_instruction=store.instruction;collector(store);
        };
        native_tu15_step_physics_frame_with_residuals(bank,context,state,
            {stack-0x1000u,0x1000u},
            [this](std::uint32_t entry,auto &actual,const auto &) {
                // run_actual composes the registered collector exactly once.
                // These named residual owners remain explicit migration work.
                run_actual(entry,actual);
            },observed,&native_physics_frames,
            [this,&state,continuation,&observed](auto world,const auto &step,auto &context) {
                // Keep the real collision dependency explicit, then execute
                // native world/island/force algorithms. No old world-step
                // root or manufactured volatile-register result is involved.
                native_tu15_step_physics_world_with_residuals(bank,world,step,context,state,
                    continuation,{stack-0x11000u,0x10000u},
                    [this](std::uint32_t entry,auto &actual,const auto &) {run_actual(entry,actual);},
                    observed,&native_physics_integrations,&native_world_residual_calls,
                    services().timestamp_counter,[this]{
                        return source_execution_input(bank,SourceExecutionInputKind::UtcFiletime,0,
                            [this]{return clocks->utc_filetime()+utc_adjustment;});
                    },[this](const NativeTu15CollectionInputs &inputs,auto &actual) {
                        run_actual(inputs.entry,actual,{},false,nullptr,nullptr,&inputs);
                    });
            });
    }
    void run_model_entry(std::uint32_t entry,SourcePhysicsWorldRuntimeAbi& a,
                         const SourcePhysicsContactRecordObserver& observe) {
        // Both 3DAF0 and its D3D90 query must retain D5610's authenticated
        // first-row projection, physical resource publication and observers.
        if(canonical_cache && (entry==0x3daf0u || entry==0xd3d90u)) {
            if(!cpu_bitmap_projection)cpu_bitmap_projection=std::make_unique<private_cpu_bitmap::WorldProjection>(cache_owner,bank,*canonical_cache);
            private_cpu_bitmap::run_model_3daf0_with_inline_cpu_bitmaps(bank,a,fp,services(),observe,
                [&,this](TagHandle requested,unsigned root) {
#ifdef HALO2_NATIVE_FRAME_TICK
                    // The adapter has just authenticated D45A5, D563B and the
                    // actual directory operand. Never authorize the whole call.
                    using Stamp=private_cpu_bitmap::InlineBitmapStamp;
                    return Stamp::read(*cpu_bitmap_projection,requested,root,effect_frame_owner(),
                        Stamp::Caller::model,!observe && last_instruction==0xd563bu && unobserved_render_root(a) &&
                            WorldRequiredOwner::matches(services().required_owner,this)).row;
#else
                    return cpu_bitmap_projection->first_row_for_canonical_root(requested,root);
#endif
                },entry);
        } else source_run_model_render_tu15(bank,entry,a,fp,services(),observe);
    }

    bool unobserved_render_root(const SourcePhysicsWorldRuntimeAbi& a,std::size_t expected_depth=1) {
        return a.floating_point && !a.x87_depth && !a.active_mmx && unobserved_render_context(expected_depth);
    }
    bool unobserved_render_context(std::size_t expected_depth) {
        if(image!=SourcePhysicsContactImage::TitleUpdate15 || nested_caller_frame ||
           execution_depth!=expected_depth || execution_inputs || physics_store_observer ||
           first_person_phase_active || weapon_effect_phase_active || node_rebuild_bypass ||
           !vehicle_input_resets.empty() || instruction_census_path() || nested_owner_census_target ||
           source_execution_inputs(bank) || source_physics_entry_observers().contains(&bank) ||
           std::endian::native!=std::endian::little)
            return false;
        const auto& owner=services();
        return owner.immutable_instruction_cursor.identifies(owner) &&
               owner.instruction_cursor.position==&last_instruction;
    }
    bool run_shadow_root(std::uint32_t entry,SourcePhysicsWorldRuntimeAbi& a) {
        if(detail::reference_shadow_dispatch() || !unobserved_render_root(a) || a.x87_status ||
           a.floating_point->x87_control_word!=fp.x87_control_word || a.floating_point->mxcsr!=fp.mxcsr)
            return false;
        const auto& g=a.gp;
        const auto& owner=services();
        // Keep the existing TU1.5 native fade, extent and shape owners and
        // their per-owner comparison controls. Only these specific frames
        // come from source_live_shadow_root_frames_tu15.
        if((entry==0x3d7e0u && g[4]==stack-0x110u) ||
           (entry==0x31f40u && g[4]==stack-0x118u) ||
           (entry==0xc3ab0u && g[4]==stack && g[1]==0x48c530u && g[2]==stack-0x100u)) {
            if(word(bank,g[4])!=0x60300000u)return false;
            using Scope=native_model_unit_push::Scope;
            std::optional<Scope> fade;
            if(entry==0x3d7e0u)fade.emplace(bank,mutations.serial,owner,main_receipts,Scope::ShadowFade{g[4]});
            source_run_shadow_frame_tu15(bank,entry,a,fp,owner,{});
            return true;
        }
        if(entry==0x134c00u) {
            if(g[4]!=stack-0x320u || g[0]!=2u || g[1]!=1u ||
               native_receiver_transfers::reference() ||
               !native_receiver_transfers::Scope::owns_shadow_root(bank,g[4]))return false;
            native_receiver_transfers::Scope::ObjectRun run;
            native_receiver_transfers::Scope transfers(bank,mutations.serial,owner,g[4],main_receipts,&shadow_spheres,&run);
            source_run_shadow_frame_tu15(bank,entry,a,fp,owner,{});
            return true;
        }
        if(g[4]!=stack || word(bank,stack)!=0x60300000u)return false;
        if(entry==0x168900u) {
            const auto& frame=main_receipts.frame;
            const auto words=main_receipts.anchor_words(frame?frame->clock:0);
            if(g[7]!=0x5598f8u ||
               !detail::try_shadow_classify_direct(bank,a,&main_receipts,mutations.serial,last_instruction,
                    std::span(words).first(frame?words.size():0)))
                return false;
            if(auto* stats=detail::shadow_collection_stats())++stats->direct_queues;
            return true;
        }
        if(main_receipts.anchors(stack-0x100u,0x100u))return false;
        const detail::ShadowRootSetup setup{bank,a,mutations.serial,&main_receipts,last_instruction};
        switch(entry) {
        case 0x3d7b0u:return setup.eligible();
        case 0x3dc80u:return setup.lighting(owner);
        case 0xc3960u:return setup.project();
        default:return false;
        }
    }
    static bool reset_live_model_slots(void* context) {
        auto& live=*static_cast<Impl*>(context);
        constexpr auto first=model_slot_writes::first,bytes=model_slot_writes::bytes;
        if(live.main_receipts.anchors(first,bytes))return false;
        const std::array ranges{SourceRuntimeNativeWriteRange{first,bytes}};
        SourceRuntimeNativeWriteWindow window(live.bank,ranges,live.mutations.serial,
            std::array<const void*,1>{&live.main_receipts});
        if(!window)return false;
        model_slot_writes::reset([&](auto at,std::uint32_t value,unsigned width,auto) {
            if(!window.store(at,std::as_bytes(std::span(&value,1)).first(width)))
                throw std::logic_error("Model slot reset escaped the retained bank");
        });
        ++live.model_timings.slot_windows;
        return true;
    }

    // Only the render caller constructs these frames. Route them to the
    // same TU1.5 kernels as required_entry_original without installing the
    // simulation event handlers. Children still use the real World services.
    // In particular 136230 must see 4B5C0's secondary model publication and
    // 3D2B0 must complete 168DED before the light and ordinary model passes.
#ifdef HALO2_NATIVE_FRAME_TICK
    static constexpr std::uint32_t frame_stack_floor=0x600c0000u;
#if defined(HALO2_NATIVE_FRAME_UPDATE_CALLS) && (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    static native_frame_mopp_ray::Launch mopp_program_call() {
        static const bool selected=source_death_cycle_runtime_tu15_owns_entry(0x30aa70u);
        return selected ? native_frame_mopp_ray::program::launch : nullptr;
    }
#else
    static native_frame_mopp_ray::Launch mopp_program_call() { return nullptr; }
#endif
#if defined(HALO2_NATIVE_PAIR_SIMPLEX) && (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    static constexpr native_frame_collection::Entry mopp_shape_call=native_frame_collection::enter;
#else
    static constexpr native_frame_collection::Entry mopp_shape_call=nullptr;
#endif
    static native_frame_vehicle_contact::Member wheel_member_call() {
#if defined(HALO2_NATIVE_PAIR_SIMPLEX) && (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        static const bool selected=[] {
            const auto *entry=live_entry(0x1dd710u);
            return entry && entry->module==physics_live_entries_tu15::Module::World &&
                   entry->canonical==0x1d8e50u && !source_physics_live_support_tu15_owns_entry(0x1dd710u) &&
                   !source_sandbox_special_tu15_owns_entry(0x1dd710u);
        }();
        return selected ? native_frame_vehicle_contact::enter_member : nullptr;
#else
        return nullptr;
#endif
    }
    static native_frame_hull_support::Entry swept_support_call() {
        static const bool selected=[] {
            const auto *entry=live_entry(0x2e5db0u);
            return entry && entry->module==physics_live_entries_tu15::Module::World &&
                   entry->canonical==0x2e22b0u && !source_physics_live_support_tu15_owns_entry(0x2e5db0u) &&
                   !source_sandbox_special_tu15_owns_entry(0x2e5db0u);
        }();
        return selected ? native_frame_hull_support::enter_world : nullptr;
    }
    static native_frame_hull_support::Entry box_support_call() {
        static const bool selected=source_physics_live_support_tu15_owns_entry(0x306790u) &&
                                    !source_sandbox_special_tu15_owns_entry(0x306790u);
        return selected ? native_frame_hull_support::enter_box : nullptr;
    }
    static native_frame_convex_bounds::Entry convex_bounds_call() {
        static const bool selected=source_physics_live_support_tu15_owns_entry(0x306760u) &&
                                    !source_sandbox_special_tu15_owns_entry(0x306760u);
        return selected ? native_frame_convex_bounds::enter : nullptr;
    }
    static native_frame_record_step::Entry record_step_call() {
        static const bool selected=source_physics_live_support_tu15_owns_entry(0x1e5250u) &&
                                    !source_sandbox_special_tu15_owns_entry(0x1e5250u);
        return selected ? native_frame_record_step::enter : nullptr;
    }
    static bool valid_frame_transfer(const void *context,const native_frame_tick::Owner &permit,
                                     const SourcePhysicsWorldRuntimeServices &active) noexcept {
        // A preceding child can enter arbitrary services. Check the current
        // World, instruction policy and receipt authority on every transfer.
        const auto &world=*static_cast<const Impl*>(context);
        const auto *current=world.built_services.load(std::memory_order_acquire);
        return current && &current->services==&active && current->main_thread==world.main_thread &&
            &permit.bank==&world.bank && &permit.serial==&world.mutations.serial &&
            permit.receipts==&world.main_receipts && &permit.cursor==&world.last_instruction &&
            active.immutable_instruction_cursor.identifies(active) &&
            WorldRequiredOwner::matches(active.required_owner,&world) &&
            !world.node_rebuild_bypass &&
            !world.execution_inputs && !source_execution_inputs(world.bank) &&
            !world.physics_store_observer && !source_physics_entry_observers().contains(&world.bank) &&
            !world.nested_owner_census_target && !instruction_census_path();
    }
#ifdef HALO2_NATIVE_FRAME_UPDATE_CALLS
    static bool selected_damage_update() {
        static const bool matches=[] {
            const auto *entry=live_entry(native_frame_updates::damage);
            return entry && entry->module==physics_live_entries_tu15::Module::Damage && entry->canonical==0xd73e0u;
        }();
        return matches;
    }
#endif
    native_frame_tick::Owner effect_frame_owner() {
        return {bank,mutations.serial,&main_receipts,last_instruction,frame_stack_floor,0x60100000u,
                [](const void* authority,std::uint32_t at,std::size_t bytes) noexcept {
                    return !static_cast<const detail::MainReceiptAuthority*>(authority)->anchors(at,bytes);
                }};
    }
#endif
    bool run_render_root(std::uint32_t entry,SourcePhysicsWorldRuntimeAbi& a) {
        const auto& g=a.gp;
        switch(entry) {
        case 0x333f0u: // 335D0's output and two arguments, below the main caller
            if(g[4]!=stack-0x298u) return false;
            break;
        case 0x31570u:case 0xc3dc0u:case 0x134c00u:
            if(g[4]!=stack-0x3000u)return false;
            break;
        case 0x1373f0u:case 0x136ea0u:case 0x130890u:
        case 0x17ead0u:case 0x1378e0u:case 0x180520u:case 0x179df0u:
        case 0x20680u:case 0x20700u:case 0x172200u:case 0x174bf0u:
        case 0x179a40u:case 0x179b40u:case 0x1770c0u:case 0x41630u:
        case 0x22830u:case 0x3f3e0u:
        case 0x2c470u:case 0x1be90u:case 0x3d2b0u:case 0xc35d0u:
        case 0x226b0u:case 0x335b0u:case 0x136230u:
        case 0xd7230u:case 0x41970u:case 0xd3d90u:case 0x13de70u:
        case 0x44e80u:case 0x2e7c40u:
            if(g[4]!=stack)return false;
            break;
        default:return false;
        }
        static const bool reference=[] {
            const auto* p=std::getenv("HALO2_REFERENCE_LIVE_RENDER_DISPATCH");
            return p && *p && *p!='0';
        }();
        if(reference || a.fs_base!=tls || !unobserved_render_root(a) ||
           word(bank,g[4])!=0x60300000u)return false;
        const auto& owner=services();
#ifdef HALO2_NATIVE_FRAME_TICK
        // These display roots bypass run_bound_entry. Both use the same
        // TU1.5 World transform product as their ordinary required child.
        std::optional<native_frame_gather::Scope> transform_gather;
        if((entry==0x3d2b0u || entry==0x41970u) &&
           WorldRequiredOwner::matches(owner.required_owner,this))
            transform_gather.emplace(effect_frame_owner(),owner);
        std::optional<native_frame_inverse::Scope<Impl>> display_inverses;
        if(entry==0x3d2b0u && transform_gather)
            display_inverses.emplace(effect_frame_owner(),owner,*this);
#ifdef HALO2_NATIVE_FIRST_PERSON_FRAME
        std::optional<native_frame_first_person_models::Scope<Impl>> first_person_models;
        std::optional<native_frame_record_step::Scope<Impl>> record_step;
        std::optional<native_frame_camera_inputs::Scope<Impl>> camera_inputs;
        std::optional<native_frame_attachment_inputs::Scope<Impl>> attachment_inputs;
        if(entry==0x3d2b0u && transform_gather) {
            record_step.emplace(effect_frame_owner(),owner,*this,record_step_call());
            camera_inputs.emplace(effect_frame_owner(),owner,*this);
            attachment_inputs.emplace(effect_frame_owner(),owner,*this);
        }
        if (entry == 0x3d2b0u && transform_gather)
            first_person_models.emplace(effect_frame_owner(), owner, *this, native_frame_first_person_models::enter);
#endif
#endif
        switch(entry) {
        // The particle view resets the main context in EDX and then
        // supplies it as an argument for BSP admission. Projected views
        // still enter these leaves beneath their own 134C00 receiver.
        case 0x1373f0u:
            if(g[2]!=0x556e18u)return false;
            break;
        case 0x136ea0u:
            if(word(bank,stack+4u)!=0x556e18u)return false;
            break;
        case 0x130890u:
            source_run_geometry_cache_frame_tu15(bank,entry,a,fp,owner,{});return true;
        // 13A9B0 advances contrails, decals and the environment for
        // positive intervals. The effect frame also receives zero.
        case 0x17ead0u:case 0x1378e0u: {
            const auto interval=word(bank,stack+4u);
            if(!interval || interval>=0x7f800000u)return false;
            if(entry==0x17ead0u) {
#ifdef HALO2_NATIVE_FRAME_TICK
                native_object_scalar_transfer::Scope scalar(effect_frame_owner(),owner,this,valid_frame_transfer,
                                                            native_object_scalar_transfer::Unit::contrails,stack,
                                                            native_object_scalar_transfer::run_authored);
#endif
                source_run_contrail_geometry_tu15(bank,entry,a,fp,owner,{});
            } else source_run_campaign_environment_tu15(bank,entry,a,fp,owner,{});
            return true;
        }
        case 0x179df0u: {
            // Only CABC0 consumes the zoom reset observer. 179DF0 calls
            // advance_effect_frame without it, and nested calls still
            // resolve their own observers through the World services.
            if(word(bank,stack+4u)>=0x7f800000u)return false;
#ifdef HALO2_NATIVE_FRAME_TICK
            // This unobserved top-level frame bypasses run_bound_entry.
            // Nested effect births need the same checked write authority.
            native_frame_effect_reset::Scope effects(effect_frame_owner(),native_frame_interval::sample);
            native_frame_effect_transfer::IteratorScope locations(effect_frame_owner(),owner,this,
                valid_frame_transfer,native_frame_effect_transfer::Iterator::run);
            native_frame_effect_systems::Scope systems(effect_frame_owner(),owner,this,valid_frame_transfer,stack);
            native_frame_effect_transfer::Scope transfers(effect_frame_owner(),owner,this,valid_frame_transfer,
                                                          stack,&fp,source_run_effect_particle_frame_tu15);
#endif
            native_weapon_effect_dispatch_tu15_run(bank,entry,a,owner,{});return true;
        }
        case 0x172200u:case 0x180520u:
            if(entry==0x172200u && g[1]>=4u)return false;
            source_run_combat_action_tu15(bank,entry,a,fp,owner,{});return true;
        case 0x20680u:case 0x20700u:case 0x179b40u:
            if(entry==0x20700u && g[0]>=4u)return false;
            source_run_lens_flare_tu15(bank,entry,a,fp,owner,{});return true;
        case 0x174bf0u:case 0x1770c0u: {
            // The lens packet is 0x100 above ESP *after* the 172200 RET.
            if(entry==0x174bf0u ? g[6]!=stack+4u+0x100u : word(bank,stack+4u)>1u)return false;
#ifdef HALO2_NATIVE_FRAME_TICK
            native_indexed_gate_transfer::Scope gate(effect_frame_owner(),owner,this,valid_frame_transfer,
                                                      native_indexed_gate_transfer::Unit::particle_draw);
#endif
            source_run_effect_particle_draw_tu15(bank,entry,a,fp,owner,{});return true;
        }
        // 179A40 is also present in the lens translation. Preserve the
        // precedence used by required_entry_original for the 40E80 caller.
        case 0x179a40u:case 0x41630u:
            break;
        case 0x22830u: {
            model_slot_writes::Scope slots(bank,this,reset_live_model_slots);
            run_model_entry(entry,a,{});return true;
        }
        case 0x3f3e0u:
            source_run_effect_particle_frame_tu15(bank,entry,a,fp,owner,{});return true;
        case 0x2c470u:
            if(!g[0] || g[0]>4u)return false;
            native_tu15_camera_frame_policy_root_run(bank,a,{});return true;
        case 0x3d2b0u:
            source_run_first_person_light_pose_tu15(bank,entry,a,fp,owner,{});return true;
        case 0xc35d0u:
            source_run_effect_light_view_tu15(bank,entry,a,fp,owner,{});return true;
        case 0xd7230u:case 0x41970u:case 0xd3d90u:
            run_model_entry(entry,a,{});return true;
        case 0x13de70u:
            source_run_physics_live_support_tu15(bank,entry,a,fp,owner,{});return true;
        case 0x31570u:
            if(word(bank,g[4]+4u)!=stack-0x100u)return false;
            pstencil_run_native_light_portal_tu15(bank,entry,a,fp,owner,{});return true;
        case 0x134c00u:case 0xc3dc0u: {
            using Scope=native_receiver_transfers::Scope;
            const bool camera=entry==native_receiver_transfers::camera_entry;
            if(native_receiver_transfers::reference())return false;
            if(camera) {
                if(!Scope::owns_camera_root(bank,g[4]))return false;
            } else if(g[0]!=1u || (g[1]!=1u && g[1]!=6u) || word(bank,g[4]+8u)!=stack-0x2000u)
                return false;
            Scope transfers(bank,mutations.serial,owner,g[4],camera?Scope::Root::Camera:Scope::Root::View);
            source_run_shadow_frame_tu15(bank,entry,a,fp,owner,{});return true;
        }
        case 0x333f0u:
            if(word(bank,g[4]+4u)!=stack-0x280u || word(bank,g[4]+8u) ||
               g[3]!=word(bank,0x556e2cu))return false;
            break;
        case 0x136230u: {
            // A shadow append propagates EBX and the BSP pass FP status.
            // The projected light caller instead leaves EBX clear.
            if(g[0]!=0x5598f8u || (g[3] && g[3]!=g[0]) || word(bank,stack+4u)>1u ||
               word(bank,0x4cd3a0u)!=g[0])return false;
            native_model_unit_push::Scope pushes(bank,mutations.serial,owner,main_receipts,
                [this](auto sp,const auto& input,auto& arithmetic,auto& updates) {
                    return submit_model_part(sp,input,arithmetic,updates);
                });
            source_run_shadow_frame_tu15(bank,entry,a,fp,owner,{});return true;
        }
        case 0x1be90u:case 0x226b0u:case 0x335b0u:case 0x44e80u:case 0x2e7c40u:
            break;
        default:return false;
        }
        source_run_shadow_frame_tu15(bank,entry,a,fp,owner,{});return true;
    }

    // Attribute inclusive time to the real root, separately from nested
    // required calls. Disabled runs take no timestamps or counter lookups.
    struct DispatchTimings {
        struct Row { std::uint64_t calls{},direct{},ns{}; };
        std::map<std::uint32_t,Row> rows;
        ~DispatchTimings() {
            for(const auto& [entry,row]:rows)
                std::fprintf(stderr,"Live dispatch entry=%x calls=%llu direct=%llu ns=%llu\n",entry,
                    static_cast<unsigned long long>(row.calls),static_cast<unsigned long long>(row.direct),
                    static_cast<unsigned long long>(row.ns));
        }
    };
    // A sealed WORLD snapshot supplies only the root position to B95D0.
    // Keep all observable effects of B9460, including partition list order,
    // BF050's resource touches and any activation effects. Only the private
    // guest scratch frame and register traffic die at this call boundary.
    bool run_presented_placement(SourcePhysicsWorldRuntimeAbi& a,const void *journal) {
        static const bool reference=[] {
            for(const char *name:{"HALO2_REFERENCE_PRESENTED_PLACEMENT","HALO2_REFERENCE_LIVE_RENDER_DISPATCH",
                "HALO2_REFERENCE_OBJECT_PLACEMENT","HALO2_VERIFY_OBJECT_PLACEMENT",
                "HALO2_REFERENCE_OBJECT_MOTION_UPDATE","HALO2_VERIFY_OBJECT_MOTION_UPDATE",
                "HALO2_REFERENCE_OBJECT_CONNECT","HALO2_VERIFY_OBJECT_CONNECT",
                "HALO2_REFERENCE_OBJECT_DISCONNECT","HALO2_VERIFY_OBJECT_DISCONNECT",
                "HALO2_REFERENCE_OBJECT_SUBTREE","HALO2_VERIFY_OBJECT_SUBTREE",
                "HALO2_REFERENCE_POINT_LOCATION","HALO2_VERIFY_POINT_LOCATION",
                "HALO2_REFERENCE_OBJECT_CLUSTER_TEST","HALO2_VERIFY_OBJECT_CLUSTER_TEST",
                "HALO2_REFERENCE_OBJECT_ACTIVATE","HALO2_VERIFY_OBJECT_ACTIVATE",
                "HALO2_REFERENCE_WAKE_CHAIN","HALO2_VERIFY_WAKE_CHAIN",
                "HALO2_REFERENCE_PARTITION_INSERT","HALO2_VERIFY_PARTITION_INSERT",
                "HALO2_REFERENCE_PARTITION_REMOVAL","HALO2_VERIFY_PARTITION_REMOVAL",
                "HALO2_REFERENCE_CLUSTER_NOTIFY","HALO2_VERIFY_CLUSTER_NOTIFY",
                "HALO2_REFERENCE_BSP_CLUSTER_FLOOD","HALO2_REFERENCE_OBJECT_NODE_REBUILD",
                "HALO2_REFERENCE_NODE_RESOURCE","HALO2_REFERENCE_NODE_RESOURCE_LIFECYCLE",
                "HALO2_REFERENCE_NODE_HIERARCHY","HALO2_VERIFY_NODE_HIERARCHY"})
                if(const auto *value=std::getenv(name);value && *value)return true;
            return false;
        }();
        constexpr std::uint32_t point=0x60060000u;
        if(reference || light_caller_mode()!=LightCallerMode::native || !unobserved_render_root(a) || node_rebuild_mode(true)!=NodeRebuildMode::native ||
           a.gp[4]!=stack || a.gp[0]!=point || a.gp[1] || a.gp[2] || a.eflags!=2u || a.fs_base!=tls || a.x87_status ||
           a.floating_point->x87_control_word!=fp.x87_control_word || a.floating_point->mxcsr!=fp.mxcsr ||
           word(bank,stack)!=0x60300000u || word(bank,stack+8u) || word(bank,stack+12u))return false;
        const auto object=word(bank,stack+4u);
        std::uint32_t pool,header,body,type,flags;
        std::optional<native_presented_placement::PhysicsMove> move;
        try {
            pool=word(bank,0x4ecbd0u);
            if(word(bank,pool+0x24u)!=12u || word(bank,0x46aa04u)!=0xc7000000u ||
               word(bank,0x46a530u)!=0x47000000u)return false;
            header=record(pool,object);
            if(!header || !(word(bank,header+2u,1)&1u) || word(bank,header+4u,2)==0xffffu)return false;
            body=word(bank,header+8u);
            type=word(bank,body+0xaau,1);
            if(word(bank,header+3u,1)!=type)return false;
            flags=word(bank,body+4u);
            if(!(flags&0x100u) || (flags&0x20001u) || (word(bank,header+2u,1)&0x10u) ||
               word(bank,body+0x14u)!=~0u || word(bank,body+0xd4u)!=~0u)return false;
            move=native_presented_placement::inspect(object,body,type,
                [&](std::uint32_t at,unsigned width){return word(bank,at,width);},
                [&](auto table,auto handle){return record(table,handle);});
            if(!move)return false;
            for(unsigned i=0;i<3;++i) {
                const auto magnitude=word(bank,point+i*4u)&0x7fffffffu;
                // Let B9460 perform any comparisons that could set MXCSR's
                // denormal operand flag before entering the motion child.
                if(magnitude>0x47000000u || (magnitude && magnitude<0x800000u))return false;
            }
        }catch(const std::out_of_range&) {
            // A speculative field may be outside an incomplete source
            // bank. Leave the original fault and its prefix to B95D0.
            return false;
        }
        constexpr SourceRuntimeNativeWriteRange scratch{0x60000000u,0x100000u};
        if(main_receipts.anchors(scratch.address,scratch.bytes))return false;
        const std::array<const void*,2> inert{&main_receipts,journal};
        const auto lease=SourceRuntimeNativeWriteLease::for_call_boundary(bank,std::span(&scratch,1),
            mutations.serial,inert);
        if(!lease)return false;

        namespace own=native_object_factory_tu15;
        physics_step_detail::FpScope controls(*a.floating_point);
        NativeTu15PhysicsFrameFp state{fp.x87_control_word,0,fp.mxcsr};
        std::array<std::uint32_t,3> coordinates{};
        constexpr auto local=stack-0x24u;
        for(unsigned i=0;i<3;++i) {
            coordinates[i]=word(bank,point+4u*i);
            put(bank,local+4u*i,coordinates[i]);
        }
        own::PlacementVector position{0,&coordinates};
        own::object_type_relocation(bank,object,position,{},{},state);
        own::object_disconnect_from_map(bank,object,state);
        // B9460 has nine words of arguments and its own saved registers.
        // The typed owner writes the new coordinates. Keep both live call
        // sites at their original stack addresses, including the animation
        // resource controller nested below BF050.
        own::RelocationOptions options;
        options.keep_links=true;options.update_physics=false;options.rebuild_nodes=false;
        if(!own::object_relocate(bank,object,position,{},{},options,state))
            throw FormatError("Presented root escaped its admitted placement bounds");
        auto child=a;
        const auto require_return=[&](std::uint32_t sp) {
            if(child.gp[4]!=sp || !child.floating_point || child.active_mmx || child.x87_depth)
                throw FormatError("Presented placement lost its TU1.5 child return frame");
        };
        const native_presented_placement::Placement pose{stack,object,pool,header,body,flags};
        const auto store=[&](auto at,auto value){put(bank,at,value);};
        child.floating_point=SourcePhysicsFactoryFloatingPoint{state.control_word,state.mxcsr};
        child.x87_status=state.status;
        // The unforced notice itself has no observable stores. Only a
        // moving component needs its child frame. Preserve the actual
        // 1DC270 update, including the biped offset and every body slot.
        pose.prepare_nodes(*move,coordinates[2],child,store,[&] {
            const auto &active=services();
#ifdef HALO2_NATIVE_FRAME_TICK
            const auto frame=effect_frame_owner();
            const native_presented_transform::Scope packed{frame,lease,journal,child.gp[4],move->row};
            const native_frame_object_updates::Scope components(frame,active,this,valid_frame_transfer,
                native_frame_object_updates::Placement{lease,journal,child.gp[4],move->row});
            const native_frame_inverse::Scope<Impl> inverses(frame,active,*this,
                native_frame_inverse::Placement{lease,journal,child.gp[4],move->row});
            const native_frame_body_matrix::Scope<Impl> matrices(frame,active,*this,fp,
                native_frame_body_matrix::Placement{lease,journal,child.gp[4],move->row});
            const native_motion_position::Scope position(frame,active,*this,&lease);
            const native_body_island_transfer::Scope island(frame,active,*this,&lease);
#endif
            source_run_physics_live_support_tu15(bank,0x1dc270u,child,fp,active,{});
            require_return(stack-0x80u);
        });
        {
#ifdef HALO2_NATIVE_FRAME_TICK
            const auto owner=effect_frame_owner();
            const native_frame_nodes::Scope outputs({bank,mutations.serial,lease,journal,&main_receipts,owner.unwatched});
            const native_frame_codec::Scope sample({bank,mutations.serial,&main_receipts,owner.unwatched,&lease,journal});
            const native_node_rebuild_transfer::Scope rebuild(owner,services(),*this);
            if(!rebuild.placement(child,object,stack,lease,journal))
#endif
                required(bank,{0xb959cu,0xbf050u,false},child,{});
        }
        require_return(stack-0x70u);
        state={child.floating_point->x87_control_word,child.x87_status,child.floating_point->mxcsr};

        // Re-read after rebuilding nodes. Preserve the complete live BA630
        // for child/light reconnection and any possible Havok deactivation.
        // Portal-based machines use their actual cluster callback.
        const auto reconnect_presented=[&] {
            const auto current=word(bank,body+4u);
            if((current&0x50u) || word(bank,body+0x10u)!=~0u)return false;
            if(type!=2u && type!=3u && !(current&2u)) {
                const auto active=word(bank,0x4f3218u)+0x11b8u;
                if(type!=7u || std::int16_t(word(bank,body+0x1dcu,2))<=0)
                    return own::reconnect_presented_if_active(bank,object,header,body,active,state);
                if(!own::object_in_active_clusters(bank,object,active))return false;
            }
            own::object_reconnect_to_map(bank,object,0u,state);
            return true;
        };
        if(!reconnect_presented()) {
            pose.prepare_reconnect(child,store);
            const auto &active=services();
#ifdef HALO2_NATIVE_FRAME_TICK
            // The caller already holds the placement journal's scratch
            // exclusion. Recheck each exact C100E/C100F pair within it.
            const native_light_reconnect_transfer::Scope reconnect(
                effect_frame_owner(),active,*this,&lease,journal);
#endif
            source_run_physics_live_support_tu15(bank,0xba630u,child,fp,active,{});
            require_return(stack-0x60u);
        }
        own::object_mark_for_update(bank,object);
        last_instruction=0xb969eu;
        return true;
    }
    // The static emitter caller has a resolved object and consumes only the
    // flag. Keep the caller's original return word and the resource scopes.
    // A refusal after that store resumes inside the same call, so even an
    // observer that changes the header will see the caller store only once.
    bool static_loop_root(std::uint32_t object, std::uint32_t header, std::uint32_t body) {
        constexpr std::uint32_t entry=0xbbd50u;
#ifdef HALO2_NATIVE_FRAME_TICK
        if(!native_frame_loop_root::reference() && unobserved_render_context(0)) {
            require_executor();
            const auto initial_fp=fp;
            put(bank,stack,0x60300000u);
            source_execution_untracked(bank,entry);
            Execution execution(*this);
            const auto owner=effect_frame_owner();
            const bool permitted=unobserved_render_context(1) &&
                valid_frame_transfer(this,owner,services());
            if(const auto active=native_frame_loop_root::query(owner,stack,{object,header,body},permitted))
                return *active;
            auto a=caller_abi();
            a.floating_point=initial_fp;
            a.gp[4]=stack;
            a.gp[0]=object;
            run_entered_actual(entry,a,{},false,nullptr,nullptr,nullptr);
            return (a.gp[0]&255u)!=0;
        }
#else
        (void)header;
        (void)body;
#endif
        auto a=frame({});
        a.gp[0]=object;
        run_actual(entry,a);
        return (a.gp[0]&255u)!=0;
    }
    void run_actual(std::uint32_t entry,SourcePhysicsWorldRuntimeAbi&a,
                    const SourcePhysicsContactRecordObserver&o={},bool observer_is_composed=false,
                    const void *presented_journal=nullptr,
                    [[maybe_unused]] native_object_scalar_transfer::Emitter *emitter=nullptr,
                    const NativeTu15CollectionInputs *collection=nullptr,
                    const native_collision_ray_detail::Arguments *particle_ray=nullptr,
                    const native_frame_first_person_models::DisplayCall *view_models=nullptr) {
        source_execution_untracked(bank,entry);Execution execution(*this);
        if(std::this_thread::get_id()!=main_thread)
            throw FormatError("TU1.5 live entry requires its retained executor thread");
        const auto enter=[&] {
            run_entered_actual(entry,a,o,observer_is_composed,presented_journal,emitter,collection,particle_ray,view_models);
        };
        if(entry==0x12f110u && native_frame_cache_clock::requested() && execution_depth==1 &&
           image==SourcePhysicsContactImage::TitleUpdate15 && !execution_inputs &&
           SourceTextureScheduleTu15::samples_host_clock(bank))
            cache_samples.at_step(enter);
        else enter();
    }
    void run_entered_actual(std::uint32_t entry,SourcePhysicsWorldRuntimeAbi& a,
                    const SourcePhysicsContactRecordObserver& o,bool observer_is_composed,
                    const void *presented_journal,
                    [[maybe_unused]] native_object_scalar_transfer::Emitter *emitter,
                    const NativeTu15CollectionInputs *collection,
                    const native_collision_ray_detail::Arguments *particle_ray=nullptr,
                    const native_frame_first_person_models::DisplayCall *view_models=nullptr) {
        // Full dispatch profiling keeps the shared entry for every root.
        // The placement check only observes B95D0, so unrelated callers
        // can use the same direct calls as an unprofiled frame.
        enum class Timing { off, placement, all };
        static const auto timing=std::getenv("HALO2_LIVE_DISPATCH_STATS") ? Timing::all :
            std::getenv("HALO2_LIVE_PLACEMENT_STATS") ? Timing::placement : Timing::off;
        const bool timed=timing==Timing::all || (timing==Timing::placement && entry==0xb95d0u);
        using Clock=std::chrono::steady_clock;
        const auto start=timed?Clock::now():Clock::time_point{};
        const bool shadow=entry==0x3d7b0u || entry==0x3dc80u || entry==0xc3960u || entry==0xc3ab0u ||
            entry==0x168900u || entry==0x134c00u || entry==0x3d7e0u || entry==0x31f40u;
        bool completed_scale=false,completed_emitter=false;
#ifdef HALO2_NATIVE_FRAME_TICK
        // A B9460 descendant can arrive through either a bound simulation
        // owner or a render root. Revalidate at B959C after every notice.
        std::optional<native_node_rebuild_transfer::Scope<Impl>> node_transfer;
        std::optional<native_first_person_transfer::Scope<Impl>> first_person_transfer;
        std::optional<native_move_nodes::Scope<Impl>> move_nodes;
        std::optional<native_motion_position::Scope<Impl>> motion_position;
        std::optional<native_body_island_transfer::Scope<Impl>> body_island;
        std::optional<native_frame_body_snapshot::Scope<Impl>> body_snapshot;
        std::optional<native_frame_body_rotation::Scope<Impl>> body_rotation;
        std::optional<native_frame_particle_direction::Scope<Impl>> particle_direction;
        std::optional<native_frame_swarm_inputs::Scope<Impl>> swarm_inputs;
        std::optional<native_frame_channel_seek::Scope<Impl>> channel_seek;
        std::optional<native_frame_fixed_queries::Scope<Impl>> fixed_queries;
        std::optional<native_frame_contact_material::Scope<Impl>> contact_material;
        std::optional<native_frame_integer_queries::Scope<Impl>> integer_queries;
        std::optional<native_frame_machine_property::Scope<Impl>> machine_properties;
        std::optional<native_frame_instance_query::Scope<Impl>> instance_query;
        std::optional<native_frame_channel_position::Scope<Impl>> channel_position;
#ifdef HALO2_NATIVE_FRAME_EFFECT_DATUM
        std::optional<native_frame_effect_datum::Scope<Impl>> effect_datum;
#endif
#ifdef HALO2_NATIVE_FRAME_SCENE
        std::optional<native_frame_wake::Scope<Impl>> wake_tree;
        std::optional<native_frame_item_detach::Scope<Impl>> item_detach;
#ifdef HALO2_NATIVE_FRAME_MOTION_VECTOR
        std::optional<native_frame_motion_vector::Scope<Impl>> motion_vectors;
#endif
        std::optional<native_frame_light_model::Scope<Impl>> light_model;
#endif
        std::optional<native_frame_body_matrix::Scope<Impl>> body_matrix;
        std::optional<native_frame_convex_bounds::Scope<Impl>> convex_bounds;
        std::optional<native_frame_hull_support::Scope<Impl>> hull_support;
        std::optional<native_frame_cast_controls::Scope<Impl>> cast_controls;
        std::optional<native_frame_contact_key::Scope<Impl>> contact_key;
        std::optional<native_frame_hud_reserve::Scope<Impl>> hud_reserve;
        std::optional<native_frame_emitter_basis::Scope<Impl>> emitter_basis;
        std::optional<native_frame_unit_override::Scope<Impl>> loop_unit_override;
        std::optional<native_frame_slot_kinds::Scope<Impl>> loop_slot_kinds;
        std::optional<native_frame_wake_chain::Scope<Impl>> loop_wake_chain;
        std::optional<native_frame_item_notice::Scope<Impl>> loop_item_notice;
        std::optional<native_frame_motion_kind::Scope<Impl>> loop_motion_kind;
        std::optional<native_frame_resource_resident::Scope<Impl>> loop_resource_resident;
        std::optional<native_frame_object_position::Scope<Impl>> loop_object_position;
        std::optional<native_frame_root_point::Scope<Impl>> loop_root_point;
        std::optional<native_frame_light_shape_source::Scope<Impl>> loop_light_shape_source;
        std::optional<native_frame_hostility_relation::Scope<Impl>> loop_hostility_relation;
        std::optional<native_frame_wake_tree::Scope<Impl>> loop_wake_tree;
        std::optional<native_frame_seat_mode::Scope<Impl>> loop_seat_mode;
        std::optional<native_frame_datum_visit::Scope<Impl>> loop_datum_visit;
        std::optional<native_frame_vehicle_contact_active::Scope<Impl>> loop_vehicle_contact_active;
        std::optional<native_frame_light_shape::Scope<Impl>> loop_light_shape;
        std::optional<native_frame_component_velocities::Scope<Impl>> loop_component_velocities;
        std::optional<native_frame_countdown_step::Scope<Impl>> loop_countdown_step;
        std::optional<native_frame_root_flag::Scope<Impl>> loop_root_flag;
        std::optional<native_frame_root_words::Scope<Impl>> loop_root_words;
        std::optional<native_frame_object_velocity::Scope<Impl>> loop_object_velocity;
        std::optional<native_frame_packed_color::Scope<Impl>> loop_packed_color;
        std::optional<native_frame_vector3_normalize::Scope<Impl>> loop_vector3_normalize;
        std::optional<native_frame_cluster_pairs::Scope<Impl>> loop_cluster_pairs;
        std::optional<native_frame_perpendicular::Scope<Impl>> loop_perpendicular;
        std::optional<native_frame_quaternion_matrix::Scope<Impl>> loop_quaternion_matrix;
        std::optional<native_frame_session_variant::Scope<Impl>> loop_session_variant;
        std::optional<native_frame_unit_direction_table::Scope<Impl>> loop_unit_direction_table;
        std::optional<native_frame_transform_product::Scope<Impl>> loop_transform_product;
        std::optional<native_frame_basis_matrix::Scope<Impl>> loop_basis_matrix;
        std::optional<native_frame_rotation_quaternion::Scope<Impl>> loop_rotation_quaternion;
        std::optional<native_frame_unit_chain::Scope<Impl>> loop_unit_chain;
        std::optional<native_frame_charge_gate::Scope<Impl>> loop_charge_gate;
        std::optional<native_frame_variant_option::Scope<Impl>> loop_variant_option;
        std::optional<native_frame_object_body::Scope<Impl>> loop_object_body;
        std::optional<native_frame_affine_inverse::Scope<Impl>> loop_affine_inverse;
        std::optional<native_frame_child_unit::Scope<Impl>> loop_child_unit;
        std::optional<native_frame_datum_try_get::Scope<Impl>> loop_datum_try_get;
        std::optional<native_frame_compute_perpendicular::Scope<Impl>> loop_compute_perpendicular;
        std::optional<native_frame_vector_normalize::Scope<Impl>> loop_vector_normalize;
        std::optional<native_frame_object_root::Scope<Impl>> loop_object_root;
        std::optional<native_frame_stack_probe::Scope<Impl>> loop_stack_probe;
        std::optional<native_frame_body_island::Scope<Impl>> loop_body_island;
        std::optional<native_frame_havok_transform_mul::Scope<Impl>> loop_havok_transform_mul;
        std::optional<native_frame_seconds_to_ticks::Scope<Impl>> loop_seconds_to_ticks;
        std::optional<native_frame_datum_delete::Scope<Impl>> loop_datum_delete;
        std::optional<native_frame_normalize_vector3::Scope<Impl>> loop_normalize_vector3;
        std::optional<native_frame_object_hierarchy_root::Scope<Impl>> loop_object_hierarchy_root;
        std::optional<native_frame_object_root_flag::Scope<Impl>> loop_object_root_flag;
        std::optional<native_frame_record_search::Scope<Impl>> loop_record_search;
        std::optional<native_frame_damage_data_init::Scope<Impl>> loop_damage_data_init;
        std::optional<native_frame_unit_falling_check::Scope<Impl>> loop_unit_falling_check;
        std::optional<native_frame_datum_allocate::Scope<Impl>> loop_datum_allocate;
        std::optional<native_frame_component_island::Scope<Impl>> loop_component_island;
        std::optional<native_frame_safe_divide::Scope<Impl>> loop_safe_divide;
        std::optional<native_frame_vehicle_max_speed::Scope<Impl>> loop_vehicle_max_speed;
        std::optional<native_frame_cluster_recent::Scope<Impl>> loop_cluster_recent;
        std::optional<native_frame_unit_seated_check::Scope<Impl>> loop_unit_seated_check;
        std::optional<native_frame_unit_weapon_slot::Scope<Impl>> loop_unit_weapon_slot;
        std::optional<native_frame_pack_unit_vector::Scope<Impl>> loop_pack_unit_vector;
        std::optional<native_frame_object_garbage_state::Scope<Impl>> loop_object_garbage_state;
        std::optional<native_frame_return_eight::Scope<Impl>> loop_return_eight;
        std::optional<native_frame_noop_ret4::Scope<Impl>> loop_noop_ret4;
        std::optional<native_frame_object_has_parent_node::Scope<Impl>> loop_object_has_parent_node;
        std::optional<native_frame_object_attachment_root::Scope<Impl>> loop_object_attachment_root;
        std::optional<native_frame_unit_flagged_weapon_slot::Scope<Impl>> loop_unit_flagged_weapon_slot;
        std::optional<native_frame_indexed_datum_gate::Scope<Impl>> loop_indexed_datum_gate;
        std::optional<native_frame_bsp_point_leaf::Scope<Impl>> loop_bsp_point_leaf;
        std::optional<native_frame_point_location::Scope<Impl>> loop_point_location;
        std::optional<native_frame_normalize_vector2::Scope<Impl>> loop_normalize_vector2;
        std::optional<native_frame_noop_ret0::Scope<Impl>> loop_noop_ret0;
        std::optional<native_frame_dirty_islands_fast::Scope<Impl>> loop_dirty_islands_fast;
        std::optional<native_frame_memory_pressure_fast::Scope<Impl>> loop_memory_pressure_fast;
        std::optional<native_frame_unit_weapon_ready::Scope<Impl>> loop_unit_weapon_ready;
        std::optional<native_frame_player_is_active_alive::Scope<Impl>> loop_player_is_active_alive;
        std::optional<native_frame_object_function_value::Scope<Impl>> loop_object_function_value;
        std::optional<native_frame_camera_command_validate::Scope<Impl>> loop_camera_command_validate;
        std::optional<native_frame_rotate_inverse_vector::Scope<Impl>> loop_rotate_inverse_vector;
        std::optional<native_frame_return_twenty::Scope<Impl>> loop_return_twenty;
        std::optional<native_frame_lens_resource::Scope<Impl>> loop_lens_resource;
        std::optional<native_frame_page_stride::Scope<Impl>> loop_page_stride;
        std::optional<native_frame_vector3_length::Scope<Impl>> loop_vector3_length;
        std::optional<native_frame_relative_transform::Scope<Impl>> loop_relative_transform;
        std::optional<native_frame_unit_action_bitmask_fast::Scope<Impl>> loop_unit_action_bitmask_fast;
        std::optional<native_frame_unit_seat_aim_fast::Scope<Impl>> loop_unit_seat_aim_fast;
        std::optional<native_frame_unit_action_timer_fast::Scope<Impl>> loop_unit_action_timer_fast;
        std::optional<native_frame_ik_chain_fast::Scope<Impl>> loop_ik_chain_fast;
        std::optional<native_frame_phantom_force_fast::Scope<Impl>> loop_phantom_force_fast;
        std::optional<native_frame_contact_point_store::Scope<Impl>> loop_contact_point_store;
        std::optional<native_frame_receiver_request::Scope<Impl>> loop_receiver_request;
        std::optional<native_frame_unit_weapon_action_fast::Scope<Impl>> loop_unit_weapon_action_fast;
        std::optional<native_frame_vehicle_ground_effect_fast::Scope<Impl>> loop_vehicle_ground_effect_fast;
        std::optional<native_frame_phantom_overlap_fast::Scope<Impl>> loop_phantom_overlap_fast;
        std::optional<native_frame_broadphase_update_fast::Scope<Impl>> loop_broadphase_update_fast;
        std::optional<native_frame_simplex_face_refine::Scope<Impl>> loop_simplex_face_refine;
        std::optional<native_frame_cache_bitmap_view::Scope<Impl>> loop_cache_bitmap_view;
        std::optional<native_frame_model_light_cache_fast::Scope<Impl>> loop_model_light_cache_fast;
        std::optional<native_frame_effect_color_blend::Scope<Impl>> loop_effect_color_blend;
        std::optional<native_frame_effect_system_update_fast::Scope<Impl>> loop_effect_system_update_fast;
        std::optional<native_frame_effect_event_parts_fast::Scope<Impl>> loop_effect_event_parts_fast;
        std::optional<native_frame_mp_player_flags_fast::Scope<Impl>> loop_mp_player_flags_fast;
        std::optional<native_frame_anim_channel_update_fast::Scope<Impl>> loop_anim_channel_update_fast;
        std::optional<native_frame_mopp_aabb_traversal::Scope<Impl>> loop_mopp_aabb_traversal;
        std::optional<native_frame_u16_ne_ret8::Scope<Impl>> loop_u16_ne_ret8;
        std::optional<native_frame_box_support::Scope<Impl>> loop_box_support;
        std::optional<native_frame_box_aabb::Scope<Impl>> loop_box_aabb;
        std::optional<native_frame_collector_flush_fast::Scope<Impl>> loop_collector_flush_fast;
        std::optional<native_frame_polygon_support::Scope<Impl>> loop_polygon_support;
        std::optional<native_frame_simplex_initialize::Scope<Impl>> loop_simplex_initialize;
        std::optional<native_frame_effect_event_timers::Scope<Impl>> loop_effect_event_timers;
        std::optional<native_frame_effect_event_start_fast::Scope<Impl>> loop_effect_event_start_fast;
        std::optional<native_frame_mp_gametype_slot::Scope<Impl>> loop_mp_gametype_slot;
        std::optional<native_frame_weapon_firing_check::Scope<Impl>> loop_weapon_firing_check;
        std::optional<native_frame_havok_collector_init::Scope<Impl>> loop_havok_collector_init;
        std::optional<native_frame_inverse_transform_point::Scope<Impl>> loop_inverse_transform_point;
        std::optional<native_frame_object_orientation_fast::Scope<Impl>> loop_object_orientation_fast;
        std::optional<native_frame_mp_round_timer_fast::Scope<Impl>> loop_mp_round_timer_fast;
        std::optional<native_frame_team_hostility_fast::Scope<Impl>> loop_team_hostility_fast;
        std::optional<native_frame_anim_graph_search::Scope<Impl>> loop_anim_graph_search;
        std::optional<native_frame_object_world_matrix::Scope<Impl>> loop_object_world_matrix;
        std::optional<native_frame_object_activation_fast::Scope<Impl>> loop_object_activation_fast;
        std::optional<native_frame_quaternion_transform::Scope<Impl>> loop_quaternion_transform;
        std::optional<native_frame_anim_graph_lookup::Scope<Impl>> loop_anim_graph_lookup;
        std::optional<native_frame_mp_team_enabled::Scope<Impl>> loop_mp_team_enabled;
        std::optional<native_frame_datum_iterator_next::Scope<Impl>> loop_datum_iterator_next;
        std::optional<native_frame_object_sync_flag::Scope<Impl>> loop_object_sync_flag;
        std::optional<native_frame_anim_state_valid::Scope<Impl>> loop_anim_state_valid;
        std::optional<native_frame_object_try_get_typed::Scope<Impl>> loop_object_try_get_typed;
        std::optional<native_frame_weapon_damage_source::Scope<Impl>> loop_weapon_damage_source;
        std::optional<native_frame_anim_channel_flags::Scope<Impl>> loop_anim_channel_flags;
        std::optional<native_frame_object_phantom_tick_fast::Scope<Impl>> loop_object_phantom_tick_fast;
        std::optional<native_frame_scratch_allocator_reset::Scope<Impl>> loop_scratch_allocator_reset;
        std::optional<native_frame_convex_translate_support::Scope<Impl>> loop_convex_translate_support;
        std::optional<native_frame_body_constraint_find_fast::Scope<Impl>> loop_body_constraint_find_fast;
        std::optional<native_frame_havok_static_addr_check::Scope<Impl>> loop_havok_static_addr_check;
        std::optional<native_frame_mp_variant_property::Scope<Impl>> loop_mp_variant_property;
        std::optional<native_frame_wcsncmp_crt::Scope<Impl>> loop_wcsncmp_crt;
        std::optional<native_frame_mp_engine_data::Scope<Impl>> loop_mp_engine_data;
        std::optional<native_frame_mp_object_sync::Scope<Impl>> loop_mp_object_sync;
        std::optional<native_frame_game_stat_add::Scope<Impl>> loop_game_stat_add;
        std::optional<native_frame_tls_havok_slot::Scope<Impl>> loop_tls_havok_slot;
        std::optional<native_frame_player_iterator_next::Scope<Impl>> loop_player_iterator_next;
        std::optional<native_frame_lcg_random_unit::Scope<Impl>> loop_lcg_random_unit;
        std::optional<native_frame_lcg_random_range::Scope<Impl>> loop_lcg_random_range;
        std::optional<native_frame_unpack_rgb888::Scope<Impl>> loop_unpack_rgb888;
        std::optional<native_frame_pack_rgb888::Scope<Impl>> loop_pack_rgb888;
        std::optional<native_frame_object_scan_next::Scope<Impl>> loop_object_scan_next;
        std::optional<native_frame_havok_body_wake_fast::Scope<Impl>> loop_havok_body_wake_fast;
        std::optional<native_frame_network_event_fast::Scope<Impl>> loop_network_event_fast;
        std::optional<native_frame_crc32_update_fast::Scope<Impl>> loop_crc32_update_fast;
        std::optional<native_frame_game_stat_dual_add::Scope<Impl>> loop_game_stat_dual_add;
        std::optional<native_frame_body_transform_copy_fast::Scope<Impl>> loop_body_transform_copy_fast;
        std::optional<native_frame_wcsncpy_crt::Scope<Impl>> loop_wcsncpy_crt;
        std::optional<native_frame_wcsncpy_terminate::Scope<Impl>> loop_wcsncpy_terminate;
        std::optional<native_frame_matrix3x3_to_quaternion::Scope<Impl>> loop_matrix3x3_to_quaternion;
        std::optional<native_frame_scenario_color_lookup::Scope<Impl>> loop_scenario_color_lookup;
        std::optional<native_frame_bsp_cluster_portal_test::Scope<Impl>> loop_bsp_cluster_portal_test;
        std::optional<native_frame_unit_seat_bytes_valid::Scope<Impl>> loop_unit_seat_bytes_valid;
        std::optional<native_frame_game_globals_flag_byte::Scope<Impl>> loop_game_globals_flag_byte;
        std::optional<native_frame_player_team_store::Scope<Impl>> loop_player_team_store;
        std::optional<native_frame_unit_action_clear_fast::Scope<Impl>> loop_unit_action_clear_fast;
        std::optional<native_frame_scenario_team_color_lookup::Scope<Impl>> loop_scenario_team_color_lookup;
        std::optional<native_frame_game_mode_is_client::Scope<Impl>> loop_game_mode_is_client;
        std::optional<native_frame_player_datum_lookup::Scope<Impl>> loop_player_datum_lookup;
        std::optional<native_frame_anim_channel_init::Scope<Impl>> loop_anim_channel_init;
        std::optional<native_frame_vector3_dominant_axis::Scope<Impl>> loop_vector3_dominant_axis;
        std::optional<native_frame_sound_class_definition::Scope<Impl>> loop_sound_class_definition;
        std::optional<native_frame_havok_body_property_pair::Scope<Impl>> loop_havok_body_property_pair;
        std::optional<native_frame_game_stat_dual_set::Scope<Impl>> loop_game_stat_dual_set;
        std::optional<native_frame_mp_team_index_by_flag::Scope<Impl>> loop_mp_team_index_by_flag;
        std::optional<native_frame_camera_sample_push::Scope<Impl>> loop_camera_sample_push;
        std::optional<native_frame_havok_inv_transform_vec::Scope<Impl>> loop_havok_inv_transform_vec;
        std::optional<native_frame_wcslen_crt::Scope<Impl>> loop_wcslen_crt;
        std::optional<native_frame_difficulty_parameter::Scope<Impl>> loop_difficulty_parameter;
        std::optional<native_frame_current_difficulty_parameter::Scope<Impl>> loop_current_difficulty_parameter;
        std::optional<native_frame_crt_clearfp::Scope<Impl>> loop_crt_clearfp;
        std::optional<native_frame_crt_controlfp::Scope<Impl>> loop_crt_controlfp;
        std::optional<native_frame_object_damage_owner_lookup::Scope<Impl>> loop_object_damage_owner_lookup;
        std::optional<native_frame_unit_controlling_player_lookup::Scope<Impl>> loop_unit_controlling_player_lookup;
        std::optional<native_frame_object_velocity_set::Scope<Impl>> loop_object_velocity_set;
        std::optional<native_frame_vehicle_effect_ratio::Scope<Impl>> loop_vehicle_effect_ratio;
        std::optional<native_frame_object_bounding_height_get::Scope<Impl>> loop_object_bounding_height_get;
        std::optional<native_frame_damage_material_lookup::Scope<Impl>> loop_damage_material_lookup;
        std::optional<native_frame_havok_flag_byte_set::Scope<Impl>> loop_havok_flag_byte_set;
        std::optional<native_frame_sound_gain_to_db::Scope<Impl>> loop_sound_gain_to_db;
        std::optional<native_frame_havok_transform_point::Scope<Impl>> loop_havok_transform_point;
        std::optional<native_frame_havok_property_find_2001::Scope<Impl>> loop_havok_property_find_2001;
        std::optional<native_frame_havok_world_island_iter_next::Scope<Impl>> loop_havok_world_island_iter_next;
        std::optional<native_frame_havok_property_remove::Scope<Impl>> loop_havok_property_remove;
        std::optional<native_frame_player_slot_mask_next::Scope<Impl>> loop_player_slot_mask_next;
        std::optional<native_frame_session_peer_id_find::Scope<Impl>> loop_session_peer_id_find;
        std::optional<native_frame_anim_state_reset::Scope<Impl>> loop_anim_state_reset;
        std::optional<native_frame_bsp_render_entry_lookup::Scope<Impl>> loop_bsp_render_entry_lookup;
        std::optional<native_frame_unit_seat_weapon_ready::Scope<Impl>> loop_unit_seat_weapon_ready;
        std::optional<native_frame_crt_ftol2::Scope<Impl>> loop_crt_ftol2;
        std::optional<native_frame_object_placement_data_init::Scope<Impl>> loop_object_placement_data_init;
        std::optional<native_frame_object_sync_flag_by_handle::Scope<Impl>> loop_object_sync_flag_by_handle;
        std::optional<native_frame_vector3_normalize_with_fallback::Scope<Impl>> loop_vector3_normalize_with_fallback;
        std::optional<native_frame_body_linear_velocity_get::Scope<Impl>> loop_body_linear_velocity_get;
        std::optional<native_frame_body_angular_velocity_get::Scope<Impl>> loop_body_angular_velocity_get;
        std::optional<native_frame_unit_ai_active_flag_get::Scope<Impl>> loop_unit_ai_active_flag_get;
        std::optional<native_frame_havok_property_find_2002::Scope<Impl>> loop_havok_property_find_2002;
        std::optional<native_frame_strrchr_crt::Scope<Impl>> loop_strrchr_crt;
        std::optional<native_frame_object_is_vehicle_tag::Scope<Impl>> loop_object_is_vehicle_tag;
        std::optional<native_frame_tls_havok_slot_set::Scope<Impl>> loop_tls_havok_slot_set;
        std::optional<native_frame_player_spawn_ready_check::Scope<Impl>> loop_player_spawn_ready_check;
        std::optional<native_frame_anim_slot_triple_reset::Scope<Impl>> loop_anim_slot_triple_reset;
        std::optional<native_frame_anim_channel_has_valid_state::Scope<Impl>> loop_anim_channel_has_valid_state;
        if(!o && !observer_is_composed && !presented_journal && unobserved_render_root(a)) {
            const auto frame=effect_frame_owner();
            const auto &active=services();
            if(node_rebuild_mode(true)==NodeRebuildMode::native) {
                node_transfer.emplace(frame,active,*this);
                first_person_transfer.emplace(frame,active,*this);
            }
            if(node_rebuild_mode(false)==NodeRebuildMode::native)
                move_nodes.emplace(frame,active,*this);
            motion_position.emplace(frame,active,*this);
            body_island.emplace(frame,active,*this);
            body_snapshot.emplace(frame,active,*this);
            body_rotation.emplace(frame,active,*this);
            particle_direction.emplace(frame,active,*this);
            swarm_inputs.emplace(frame,active,*this);
            channel_seek.emplace(frame,active,*this,native_frame_channel_seek::enter);
            fixed_queries.emplace(frame,active,*this,fp);
            contact_material.emplace(frame,active,*this,fp);
            integer_queries.emplace(frame,active,*this,fp);
            static const bool map_machine=source_map_world_support_tu15_owns_entry(native_frame_machine_property::target) &&
                !source_physics_live_support_tu15_owns_entry(native_frame_machine_property::target);
            if(map_machine)machine_properties.emplace(frame,active,*this);
            instance_query.emplace(frame,active,*this,fp,native_frame_instance_query::enter);
            channel_position.emplace(frame,active,*this);
#ifdef HALO2_NATIVE_FRAME_EFFECT_DATUM
            effect_datum.emplace(frame,active,*this,fp);
#endif
#ifdef HALO2_NATIVE_FRAME_SCENE
            wake_tree.emplace(frame,active,*this,fp,native_frame_wake::enter);
            item_detach.emplace(frame,active,*this,fp);
#ifdef HALO2_NATIVE_FRAME_MOTION_VECTOR
            motion_vectors.emplace(frame,active,*this,fp);
#endif
            light_model.emplace(frame,active,*this,fp);
#endif
            body_matrix.emplace(frame,active,*this,fp);
            convex_bounds.emplace(frame,active,*this,convex_bounds_call());
            hull_support.emplace(frame,active,*this,swept_support_call(),box_support_call());
            cast_controls.emplace(frame,active,*this);
            contact_key.emplace(frame,active,*this);
            hud_reserve.emplace(frame,active,*this,fp);
            emitter_basis.emplace(frame,active,*this,fp);
            loop_unit_override.emplace(frame,active,*this);
            loop_slot_kinds.emplace(frame,active,*this);
            loop_wake_chain.emplace(frame,active,*this);
            loop_item_notice.emplace(frame,active,*this);
            loop_motion_kind.emplace(frame,active,*this);
            loop_resource_resident.emplace(frame,active,*this);
            loop_object_position.emplace(frame,active,*this);
            loop_root_point.emplace(frame,active,*this);
            loop_light_shape_source.emplace(frame,active,*this);
            loop_hostility_relation.emplace(frame,active,*this);
            loop_wake_tree.emplace(frame,active,*this);
            loop_seat_mode.emplace(frame,active,*this);
            loop_datum_visit.emplace(frame,active,*this);
            loop_vehicle_contact_active.emplace(frame,active,*this);
            loop_light_shape.emplace(frame,active,*this);
            loop_component_velocities.emplace(frame,active,*this);
            loop_countdown_step.emplace(frame,active,*this);
            loop_root_flag.emplace(frame,active,*this);
            loop_root_words.emplace(frame,active,*this);
            loop_object_velocity.emplace(frame,active,*this);
            loop_packed_color.emplace(frame,active,*this);
            loop_vector3_normalize.emplace(frame,active,*this);
            loop_cluster_pairs.emplace(frame,active,*this);
            loop_perpendicular.emplace(frame,active,*this);
            loop_quaternion_matrix.emplace(frame,active,*this);
            loop_session_variant.emplace(frame,active,*this);
            loop_unit_direction_table.emplace(frame,active,*this);
            loop_transform_product.emplace(frame,active,*this);
            loop_basis_matrix.emplace(frame,active,*this);
            loop_rotation_quaternion.emplace(frame,active,*this);
            loop_unit_chain.emplace(frame,active,*this);
            loop_charge_gate.emplace(frame,active,*this);
            loop_variant_option.emplace(frame,active,*this);
            loop_object_body.emplace(frame,active,*this);
            loop_affine_inverse.emplace(frame,active,*this);
            loop_child_unit.emplace(frame,active,*this);
            loop_datum_try_get.emplace(frame,active,*this);
            loop_compute_perpendicular.emplace(frame,active,*this);
            loop_vector_normalize.emplace(frame,active,*this);
            loop_object_root.emplace(frame,active,*this);
            loop_stack_probe.emplace(frame,active,*this);
            loop_body_island.emplace(frame,active,*this);
            loop_havok_transform_mul.emplace(frame,active,*this);
            loop_seconds_to_ticks.emplace(frame,active,*this);
            loop_datum_delete.emplace(frame,active,*this);
            if(!normalize_vector_diagnostics)loop_normalize_vector3.emplace(frame,active,*this);
            loop_object_hierarchy_root.emplace(frame,active,*this);
            loop_object_root_flag.emplace(frame,active,*this);
            loop_record_search.emplace(frame,active,*this);
            loop_damage_data_init.emplace(frame,active,*this);
            loop_unit_falling_check.emplace(frame,active,*this);
            loop_datum_allocate.emplace(frame,active,*this);
            loop_component_island.emplace(frame,active,*this);
            loop_safe_divide.emplace(frame,active,*this);
            loop_vehicle_max_speed.emplace(frame,active,*this);
            loop_cluster_recent.emplace(frame,active,*this);
            loop_unit_seated_check.emplace(frame,active,*this);
            loop_unit_weapon_slot.emplace(frame,active,*this);
            loop_pack_unit_vector.emplace(frame,active,*this);
            loop_object_garbage_state.emplace(frame,active,*this);
            loop_return_eight.emplace(frame,active,*this);
            loop_noop_ret4.emplace(frame,active,*this);
            loop_object_has_parent_node.emplace(frame,active,*this);
            loop_object_attachment_root.emplace(frame,active,*this);
            loop_unit_flagged_weapon_slot.emplace(frame,active,*this);
            loop_indexed_datum_gate.emplace(frame,active,*this);
            loop_bsp_point_leaf.emplace(frame,active,*this);
            loop_point_location.emplace(frame,active,*this);
            loop_normalize_vector2.emplace(frame,active,*this);
            loop_noop_ret0.emplace(frame,active,*this);
            loop_dirty_islands_fast.emplace(frame,active,*this);
            loop_memory_pressure_fast.emplace(frame,active,*this);
            loop_unit_weapon_ready.emplace(frame,active,*this);
            loop_player_is_active_alive.emplace(frame,active,*this);
            loop_object_function_value.emplace(frame,active,*this);
            loop_camera_command_validate.emplace(frame,active,*this);
            loop_rotate_inverse_vector.emplace(frame,active,*this);
            loop_return_twenty.emplace(frame,active,*this);
            loop_lens_resource.emplace(frame,active,*this);
            loop_page_stride.emplace(frame,active,*this);
            loop_vector3_length.emplace(frame,active,*this);
            loop_relative_transform.emplace(frame,active,*this);
            loop_unit_action_bitmask_fast.emplace(frame,active,*this);
            loop_unit_seat_aim_fast.emplace(frame,active,*this);
            loop_unit_action_timer_fast.emplace(frame,active,*this);
            loop_ik_chain_fast.emplace(frame,active,*this);
            if(!phantom_phase_observer)loop_phantom_force_fast.emplace(frame,active,*this);
            loop_contact_point_store.emplace(frame,active,*this);
            loop_receiver_request.emplace(frame,active,*this);
            loop_unit_weapon_action_fast.emplace(frame,active,*this);
            loop_vehicle_ground_effect_fast.emplace(frame,active,*this);
            loop_phantom_overlap_fast.emplace(frame,active,*this);
            loop_broadphase_update_fast.emplace(frame,active,*this);
            loop_simplex_face_refine.emplace(frame,active,*this);
            loop_cache_bitmap_view.emplace(frame,active,*this);
            loop_model_light_cache_fast.emplace(frame,active,*this);
            loop_effect_color_blend.emplace(frame,active,*this);
            loop_effect_system_update_fast.emplace(frame,active,*this);
            loop_effect_event_parts_fast.emplace(frame,active,*this);
            loop_mp_player_flags_fast.emplace(frame,active,*this);
            loop_anim_channel_update_fast.emplace(frame,active,*this);
            loop_mopp_aabb_traversal.emplace(frame,active,*this);
            loop_u16_ne_ret8.emplace(frame,active,*this);
            loop_box_support.emplace(frame,active,*this);
            loop_box_aabb.emplace(frame,active,*this);
            loop_collector_flush_fast.emplace(frame,active,*this);
            loop_polygon_support.emplace(frame,active,*this);
            loop_simplex_initialize.emplace(frame,active,*this);
            loop_effect_event_timers.emplace(frame,active,*this);
            loop_effect_event_start_fast.emplace(frame,active,*this);
            loop_mp_gametype_slot.emplace(frame,active,*this);
            loop_weapon_firing_check.emplace(frame,active,*this);
            loop_havok_collector_init.emplace(frame,active,*this);
            loop_inverse_transform_point.emplace(frame,active,*this);
            loop_object_orientation_fast.emplace(frame,active,*this);
            loop_mp_round_timer_fast.emplace(frame,active,*this);
            loop_team_hostility_fast.emplace(frame,active,*this);
            loop_anim_graph_search.emplace(frame,active,*this);
            loop_object_world_matrix.emplace(frame,active,*this);
            loop_object_activation_fast.emplace(frame,active,*this);
            loop_quaternion_transform.emplace(frame,active,*this);
            loop_anim_graph_lookup.emplace(frame,active,*this);
            loop_mp_team_enabled.emplace(frame,active,*this);
            loop_datum_iterator_next.emplace(frame,active,*this);
            loop_object_sync_flag.emplace(frame,active,*this);
            loop_anim_state_valid.emplace(frame,active,*this);
            loop_object_try_get_typed.emplace(frame,active,*this);
            loop_weapon_damage_source.emplace(frame,active,*this);
            loop_anim_channel_flags.emplace(frame,active,*this);
            loop_object_phantom_tick_fast.emplace(frame,active,*this);
            loop_scratch_allocator_reset.emplace(frame,active,*this);
            loop_convex_translate_support.emplace(frame,active,*this);
            loop_body_constraint_find_fast.emplace(frame,active,*this);
            loop_havok_static_addr_check.emplace(frame,active,*this);
            loop_mp_variant_property.emplace(frame,active,*this);
            loop_wcsncmp_crt.emplace(frame,active,*this);
            loop_mp_engine_data.emplace(frame,active,*this);
            loop_mp_object_sync.emplace(frame,active,*this);
            loop_game_stat_add.emplace(frame,active,*this);
            loop_tls_havok_slot.emplace(frame,active,*this);
            loop_player_iterator_next.emplace(frame,active,*this);
            loop_lcg_random_unit.emplace(frame,active,*this);
            loop_lcg_random_range.emplace(frame,active,*this);
            loop_unpack_rgb888.emplace(frame,active,*this);
            loop_pack_rgb888.emplace(frame,active,*this);
            loop_object_scan_next.emplace(frame,active,*this);
            loop_havok_body_wake_fast.emplace(frame,active,*this);
            loop_network_event_fast.emplace(frame,active,*this);
            loop_crc32_update_fast.emplace(frame,active,*this);
            loop_game_stat_dual_add.emplace(frame,active,*this);
            loop_body_transform_copy_fast.emplace(frame,active,*this);
            loop_wcsncpy_crt.emplace(frame,active,*this);
            loop_wcsncpy_terminate.emplace(frame,active,*this);
            loop_matrix3x3_to_quaternion.emplace(frame,active,*this);
            loop_scenario_color_lookup.emplace(frame,active,*this);
            loop_bsp_cluster_portal_test.emplace(frame,active,*this);
            loop_unit_seat_bytes_valid.emplace(frame,active,*this);
            loop_game_globals_flag_byte.emplace(frame,active,*this);
            loop_player_team_store.emplace(frame,active,*this);
            loop_unit_action_clear_fast.emplace(frame,active,*this);
            loop_scenario_team_color_lookup.emplace(frame,active,*this);
            loop_game_mode_is_client.emplace(frame,active,*this);
            loop_player_datum_lookup.emplace(frame,active,*this);
            loop_anim_channel_init.emplace(frame,active,*this);
            loop_vector3_dominant_axis.emplace(frame,active,*this);
            loop_sound_class_definition.emplace(frame,active,*this);
            loop_havok_body_property_pair.emplace(frame,active,*this);
            loop_game_stat_dual_set.emplace(frame,active,*this);
            loop_mp_team_index_by_flag.emplace(frame,active,*this);
            loop_camera_sample_push.emplace(frame,active,*this);
            loop_havok_inv_transform_vec.emplace(frame,active,*this);
            loop_wcslen_crt.emplace(frame,active,*this);
            loop_difficulty_parameter.emplace(frame,active,*this);
            loop_current_difficulty_parameter.emplace(frame,active,*this);
            loop_crt_clearfp.emplace(frame,active,*this);
            loop_crt_controlfp.emplace(frame,active,*this);
            loop_object_damage_owner_lookup.emplace(frame,active,*this);
            loop_unit_controlling_player_lookup.emplace(frame,active,*this);
            loop_object_velocity_set.emplace(frame,active,*this);
            loop_vehicle_effect_ratio.emplace(frame,active,*this);
            loop_object_bounding_height_get.emplace(frame,active,*this);
            loop_damage_material_lookup.emplace(frame,active,*this);
            loop_havok_flag_byte_set.emplace(frame,active,*this);
            loop_sound_gain_to_db.emplace(frame,active,*this);
            loop_havok_transform_point.emplace(frame,active,*this);
            loop_havok_property_find_2001.emplace(frame,active,*this);
            loop_havok_world_island_iter_next.emplace(frame,active,*this);
            loop_havok_property_remove.emplace(frame,active,*this);
            loop_player_slot_mask_next.emplace(frame,active,*this);
            loop_session_peer_id_find.emplace(frame,active,*this);
            loop_anim_state_reset.emplace(frame,active,*this);
            loop_bsp_render_entry_lookup.emplace(frame,active,*this);
            loop_unit_seat_weapon_ready.emplace(frame,active,*this);
            loop_crt_ftol2.emplace(frame,active,*this);
            loop_object_placement_data_init.emplace(frame,active,*this);
            loop_object_sync_flag_by_handle.emplace(frame,active,*this);
            loop_vector3_normalize_with_fallback.emplace(frame,active,*this);
            loop_body_linear_velocity_get.emplace(frame,active,*this);
            loop_body_angular_velocity_get.emplace(frame,active,*this);
            loop_unit_ai_active_flag_get.emplace(frame,active,*this);
            loop_havok_property_find_2002.emplace(frame,active,*this);
            loop_strrchr_crt.emplace(frame,active,*this);
            loop_object_is_vehicle_tag.emplace(frame,active,*this);
            loop_tls_havok_slot_set.emplace(frame,active,*this);
            loop_player_spawn_ready_check.emplace(frame,active,*this);
            loop_anim_slot_triple_reset.emplace(frame,active,*this);
            loop_anim_channel_has_valid_state.emplace(frame,active,*this);
        }
        std::optional<native_object_scalar_transfer::Scope> loop_scale;
        std::optional<native_object_sound_transfer::Scope> loop_sound;
        if(((entry==0xbcb70u && emitter) || entry==0x18f9b0u) && !o && !observer_is_composed &&
           !presented_journal && a.gp[4]==stack && unobserved_render_root(a)) {
            const auto &owner=services();
            loop_scale.emplace(effect_frame_owner(),owner,this,valid_frame_transfer,
                               native_object_scalar_transfer::Unit::object_loop);
            if(entry==0x18f9b0u && !native_tu15_sound_reference_active() && !native_tu15_sound_census_enabled() &&
               native_tu15_sound_manager_mode()==NativeTu15SoundManagerMode::native) {
                loop_sound.emplace(effect_frame_owner(),owner,*this,stack,fp);
                try {
                    completed_emitter=loop_sound->emitter(a);
                } catch(const std::exception& e) {
                    report_actual_root_failure(entry,a,e);
                }
            }
            if(entry==0xbcb70u) {
                emitter->answer=native_object_scalar_transfer::loop_scale<0xbcb70u>(bank,owner,a,o,emitter->input);
                completed_scale=emitter->answer.admitted;
            }
        }
        // The cache-frame and model roots bypass run_bound_entry. Acquisition
        // supplies its observer directly, including the empty observer.
        std::optional<native_frame_definition::Scope> definitions;
        std::optional<native_frame_emitter_flags::Scope> emitter_flags;
        std::optional<native_particle_curve::Scope> particle_curves;
        std::optional<native_frame_marker::Batch> effect_markers;
        if ((entry==0x1770c0u || entry==0x179df0u) && !o && unobserved_render_root(a) &&
            WorldRequiredOwner::matches(services().required_owner,this)) {
            definitions.emplace(effect_frame_owner(),services());
            if (entry==0x179df0u) emitter_flags.emplace(effect_frame_owner(),services());
            if (!observer_is_composed) {
                effect_markers.emplace(effect_frame_owner(),services(),native_frame_marker::Caller::world_root);
                if (entry==0x179df0u) particle_curves.emplace(effect_frame_owner(),services());
            }
        }
        std::optional<native_frame_slots::Scope> active_slots;
        if (!o && unobserved_render_root(a) && WorldRequiredOwner::matches(services().required_owner,this))
            active_slots.emplace(effect_frame_owner(),services());
#ifdef HALO2_NATIVE_FRAME_PLAYER_WALK
        std::optional<native_frame_player_walk::Scope> player_walk;
        if (active_slots && !observer_is_composed && !presented_journal &&
            (entry==0x15eba0u || entry==0x15afb0u || entry==0x14fec0u))
            player_walk.emplace(effect_frame_owner(),services(),this,valid_frame_transfer);
#endif
        std::optional<native_frame_marked_submission::Scope> marked_submission;
        if (entry==0x179a40u && active_slots && !observer_is_composed && a.gp[4]==stack)
            marked_submission.emplace(effect_frame_owner(),services(),this,valid_frame_transfer,
                                      stack,native_frame_marked_submission::submit);
        std::optional<native_frame_effect_update::Scope> effect_update;
        std::optional<native_frame_effect_transfer::EventScope> effect_event;
        if (entry==0x179cd0u && !o && !observer_is_composed && !presented_journal &&
            a.gp[4]==stack && unobserved_render_root(a) &&
            WorldRequiredOwner::matches(services().required_owner,this)) {
            effect_update.emplace(effect_frame_owner(),services(),this,valid_frame_transfer,stack,
                                  native_frame_effect_update::follow,native_frame_effect_update::activity,
                                  native_frame_effect_update::advance,native_object_scalar_transfer::run_authored);
            effect_event.emplace(effect_frame_owner(),services(),this,valid_frame_transfer,stack,
                                 &fp,native_frame_effect_update::parts,source_run_death_cycle_runtime_tu15);
        }
        // The display effect driver and native object-light query can
        // bypass run_bound_entry. The latter can also run below an active
        // model build. Limit its argument packets to that child's stack.
        std::optional<native_frame_collision_ray::Scope> display_rays;
        std::optional<native_frame_mopp_ray::Scope> display_mopp;
        std::optional<native_frame_surface_polygon::Grant> display_polygons;
        if ((entry==0x179df0u || entry==0xd3d90u) && !o && !observer_is_composed &&
            !presented_journal && a.fs_base==tls && a.floating_point && !a.x87_depth &&
            !a.active_mmx && image==SourcePhysicsContactImage::TitleUpdate15 &&
            !first_person_phase_active && !weapon_effect_phase_active && vehicle_input_resets.empty()) {
            const bool nested_probe=entry==0xd3d90u && execution_depth==2 && nested_caller_frame &&
                a.gp[4]==nested_caller_frame->first;
            if (nested_probe || (a.gp[4]==stack && unobserved_render_context(1))) {
                auto permit=effect_frame_owner();
                permit.high=a.gp[4];
                const auto &active=services();
                if (valid_frame_transfer(this,permit,active)) {
                    native_frame_collision_ray::ProbeRoute route{};
                    if (entry==0xd3d90u && canonical_cache)
                        route={&active,private_cpu_bitmap::BitmapInstructions::routes_probe};
                    display_rays.emplace(permit,this,valid_frame_transfer,native_frame_collision_ray::enter_live,route);
                    display_mopp.emplace(permit,this,valid_frame_transfer,mopp_shape_call,
                        native_frame_mopp_ray::enter_collector,mopp_program_call());
                    display_polygons.emplace(permit,this,valid_frame_transfer);
                }
            }
        }
        std::optional<native_frame_resource_query::Scope> resource_query;
        std::optional<native_frame_geometry::Scope<Impl>> geometry_read;
        std::optional<native_frame_resource_resident::Scope<Impl>> nested_resource_resident;
        std::optional<native_frame_datum_visit::Scope<Impl>> nested_datum_visit;
        if ((entry==0x130eb0u || entry==0x130890u || entry==0xd3d90u) && !o && unobserved_render_root(a)) {
            resource_query.emplace(effect_frame_owner(),services(),this,valid_frame_transfer);
            nested_resource_resident.emplace(effect_frame_owner(),services(),*this);
            nested_datum_visit.emplace(effect_frame_owner(),services(),*this);
            if (entry==0x130eb0u && !body_pose_publication_active)
                geometry_read.emplace(*this,effect_frame_owner(),services());
        }
#endif
        const bool direct=!o && !observer_is_composed &&
            (completed_scale || completed_emitter ||
             (presented_journal && entry==0xb95d0u && run_presented_placement(a,presented_journal)) ||
             (shadow && run_shadow_root(entry,a)) || run_render_root(entry,a));
        if(!direct)run_bound_entry(entry,a,o,observer_is_composed,collection,particle_ray,view_models);
        if(timed) {
            const auto elapsed=Clock::now()-start;
            static thread_local DispatchTimings stats;
            auto& row=stats.rows[entry];++row.calls;row.direct+=direct;
            row.ns+=std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count();
        }
    }
    void run_bound_entry(std::uint32_t entry,SourcePhysicsWorldRuntimeAbi& a,
                         const SourcePhysicsContactRecordObserver& o,bool observer_is_composed,
                         [[maybe_unused]] const NativeTu15CollectionInputs *collection,
                         [[maybe_unused]] const native_collision_ray_detail::Arguments *particle_ray,
                         [[maybe_unused]] const native_frame_first_person_models::DisplayCall *view_models) {
        const bool map_structure=entry==0x11e8e0u && word(bank,a.gp[4])==0x191e24u;
        const bool bsp_object_state=entry==native_campaign_bsp_object_state_tu15::initialize ||
            entry==native_campaign_bsp_object_state_tu15::reset;
        const bool campaign_ai_orders=entry==native_campaign_ai_group_orders_abi_tu15::entry &&
            word(bank,a.gp[4])==native_campaign_ai_group_orders_abi_tu15::continuation;
        if(image==SourcePhysicsContactImage::TitleUpdate15 &&
           (entry==0x171120u || map_structure || bsp_object_state || campaign_ai_orders)) {
            SourcePhysicsEntryObservation diagnostic(bank,entry,[&]{return a;});
            const auto observer=observer_is_composed?o:source_physics_store_observers_tu15(o,physics_store_observer);
            last_instruction=entry;
            if(map_structure)required(bank,{0x191e1fu,entry,false},a,observer);
            else if(campaign_ai_orders)
                required(bank,{native_campaign_ai_group_orders_abi_tu15::call_site,entry,false},a,observer);
            else if(bsp_object_state)native_campaign_bsp_object_state_tu15::run(bank,entry,a,fp,services(),observer);
            else native_campaign_bsp_prepare_collision_tu15(bank,a,fp,services(),observer);
            return;
        }
        // Pure ownership leaves need none of the gameplay binding scopes.
        // Retain public-call journaling and nested entry/store observation.
        if(image==SourcePhysicsContactImage::TitleUpdate15 && (entry==0x69480u || entry==0x171e50u)) {
            SourcePhysicsEntryObservation diagnostic(bank,entry,[&]{return a;});
            const auto observer=observer_is_composed?o:source_physics_store_observers_tu15(o,physics_store_observer);
            last_instruction=entry;
            required(bank,{0x126942u,entry,false},a,observer);
            return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && entry==0x12e630u) {
            SourcePhysicsEntryObservation diagnostic(bank,entry,[&]{return a;});
            const auto observer=observer_is_composed?o:source_physics_store_observers_tu15(o,physics_store_observer);
            last_instruction=entry;
            required(bank,{0x12dfd8u,entry,false},a,observer);
            return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && (entry==0x22ca50u || entry==0x22cb90u)) {
            SourcePhysicsEntryObservation diagnostic(bank,entry,[&]{return a;});
            const auto observer=observer_is_composed?o:source_physics_store_observers_tu15(o,physics_store_observer);
            last_instruction=entry;
            if(entry==0x22ca50u)native_campaign_save_controller_tu15(bank,a,fp,services(),observer);
            else native_campaign_ai_save_safety_tu15(bank,a,fp,services(),observer);
            return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 && entry==0x156480u) {
            SourcePhysicsEntryObservation diagnostic(bank,entry,[&]{return a;});
            const auto observer=observer_is_composed?o:source_physics_store_observers_tu15(o,physics_store_observer);
            last_instruction=entry;
            native_player_effect_tick_tu15_run(bank,a,[&](const auto& store){
                last_instruction=store.instruction;if(observer)observer(store);
            });return;
        }
        if(image==SourcePhysicsContactImage::TitleUpdate15 &&
            native_tu15_render_object_ownership_owns_entry(entry)) {
            SourcePhysicsEntryObservation diagnostic(bank,entry,[&]{return a;});
            const auto observer=observer_is_composed?o:source_physics_store_observers_tu15(o,physics_store_observer);
            last_instruction=entry;
            native_tu15_render_object_ownership_run(bank,entry,a,
                [&](const auto& store){last_instruction=store.instruction;if(observer)observer(store);});
            return;
        }
        SourceObjectAttachmentBindingTu15 attachment_events(bank,[this](const auto &event){model_attachments[event.child]=event;});
        VehicleInputCall input_call(*this);
        SourceVehicleInputResetBindingTu15 input_events(bank,[this](const auto &event){vehicle_input_resets.push_back(event);});
        SourceGameplayFadePhaseBindingTu15 fade_phase(bank,[this](unsigned phase,const auto& parent){capture_gameplay_fade(phase,parent);});
        SourcePlayerStatusPhaseBindingTu15 status_phase(bank,[this](const auto& parent){capture_player_status_phase(parent);},
            [this](const auto& parent){capture_player_scoreboard_gate(parent);});
        NativeLiftScalarConsumerScopeTu15 lift_consumer(bank,{0x60000000u,0x60100000u,
            [this](auto pc){last_instruction=pc;},&first_person_phase_active,&weapon_effect_phase_active,
            !o&&(!physics_store_observer||physics_store_observer_read_only),&native_lift_activity,
            [this](auto &memory, const auto &delivery, auto &state, const auto &observer) {
                if (&memory != &bank)
                    throw FormatError("Native lift velocity requires its current world bank");
                // The activation service owns temporary DATA only. Its
                // logical range stays disjoint from every mapped bank and
                // is never mounted in retained memory.
                const auto resource = bank.find_unowned_range(0x60100000u, 0x61000000u, 0x900u, 16u);
                if (!resource)
                    throw FormatError("Native lift velocity has no disjoint wake DATA range");
                const auto base = *resource;
                const std::array<NativeTu15ContactPrivateRange, 1> owned{{{base, 0x900u}}};
                NativeTu15ContactCandidatePrivateData view(memory, owned, {});
                const NativeTu15ObjectActivationScratch scratch{
                    base+0x20u,base+0x24u,base+0x40u,base+0x80u,0x800u};
                const NativeTu15ObjectActivationNativeServices factories;
                native_tu15_deliver_lift_body_velocity(view,delivery,state,scratch,factories,observer,
                                                      &native_lift_body_wake_activity);
            }, native_campaign_object_marker_request_tu15});
        NativeVehicleRateConsumerScopeTu15 rate_consumer(bank,{0x60000000u,0x60100000u,
            [this](auto pc){last_instruction=pc;},&first_person_phase_active,&weapon_effect_phase_active,
            !o&&(!physics_store_observer||physics_store_observer_read_only),&native_vehicle_rate_activity});
        NativeConstraintSchemaEmitterConsumerScopeTu15 schema_consumer(bank,{0x60000000u,0x60100000u,
            [this]{return last_instruction;},[this](auto pc){last_instruction=pc;},
            &first_person_phase_active,&weapon_effect_phase_active,
            !o&&(!physics_store_observer||physics_store_observer_read_only),nullptr});
        const bool velocity_observation_only=
            !o&&(!physics_store_observer||physics_store_observer_read_only);
        // Native kernels publish actual TU1.5 source PCs. Keep this root's
        // owning observer tee before generated compositions wrap canonical
        // PCs, so native stores reach both original observers exactly once.
        const auto actual_store_observer=observer_is_composed?o:source_physics_store_observers_tu15(o,physics_store_observer);
        NativeTu15ContactFeaturesHandoffBinding feature_handoff(bank,
            {0x60000000u,0x60100000u,velocity_observation_only,
                &first_person_phase_active,&weapon_effect_phase_active,
                [this](auto pc){last_instruction=pc;},&last_instruction},&native_contact_features_handoffs);
        NativeTu15SimplexHelpersHandoffBinding simplex_handoff(bank,
            {0x60000000u,0x60100000u,velocity_observation_only,
                &first_person_phase_active,&weapon_effect_phase_active,
                [this](auto pc){last_instruction=pc;}},&native_simplex_helpers_handoffs);
        NativeTu15VehicleFlipHandoffBinding flip_handoff(bank,
            [this,actual_store_observer](auto object,auto sp,const auto&,auto&context,unsigned depth,const auto&){
                if(sp<0x600c2000u||sp>0x600fffc0u)
                    throw FormatError("Native TU1.5 flip has no caller-owned DATA arena");
                const auto bounds=((sp-0x60u)&~15u)-32u,shape_end=(sp-0x100u)&~15u;
                const NativeTu15ObjectActivationResidualCall remaining=[this](auto,auto,auto,unsigned,auto&)->std::uint32_t{
                    ++native_vehicle_flip_unqualified_owners;
                    throw FormatError("Native TU1.5 flip requires an unqualified activation owner");
                };
                const SourcePhysicsContactRecordObserver observed=[this,&actual_store_observer](const auto&store){
                    last_instruction=store.instruction;if(actual_store_observer)actual_store_observer(store);
                };
                last_instruction=0xf1dd0u;
                return native_tu15_flip_vehicle_with_activation(bank,object,context,depth,
                    {sp-0x20u,sp-0x1cu,bounds,shape_end-0x200u,0x200u},remaining,observed,&native_vehicle_flips);
            },{0x60000000u,0x60100000u,&first_person_phase_active,&weapon_effect_phase_active,
                velocity_observation_only},&native_vehicle_flip_handoffs);
        NativeTu15ObjectVelocityHandoffBinding velocity_handoff(bank,
            [this,velocity_observation_only](auto&memory,const auto&call,auto&actual,const auto&observed) {
                // F2091 owns its two source-local vectors above entry ESP.
                // The native service arena stays below that active boundary,
                // including every retained native caller's live data packet.
                const auto sp=actual.gp[4];
                if(sp<0x600c2000u || sp>0x600fffc0u)
                    throw FormatError("Native TU1.5 velocity call has no qualified caller-owned arena");
                NativeTu15ObjectVelocityTransportPolicy policy{
                    0x600c0000u,0x60100000u,sp-0x2000u,0x2000u,
                    velocity_observation_only,&first_person_phase_active,&weapon_effect_phase_active,
                    [this](auto pc){last_instruction=pc;}};
                native_tu15_run_object_velocity_handoff(memory,call,actual,policy,
                    [this](auto owner,auto&state,const auto&){run_actual(owner,state);},
                    observed,&native_object_velocity_transport);
            },&native_object_velocity_handoffs);
        SourcePhysicsEntryObservation diagnostic(bank,entry,[&]{return a;});
        try {
            std::optional<native_receiver_transfers::Scope> receiver_transfers;
            const bool receiver_view=entry==0x134c00u && a.gp[0]==1u && (a.gp[1]==1u || a.gp[1]==6u);
            const bool receiver_camera=entry==native_receiver_transfers::camera_entry;
            const bool shadow_view=entry==0x134c00u && a.gp[0]==2u && a.gp[1]==1u && a.gp[4]==stack-0x320u;
            if(image==SourcePhysicsContactImage::TitleUpdate15 &&
               (shadow_view || ((receiver_view || receiver_camera) && a.gp[4]==stack-0x3000u)) &&
               !nested_caller_frame && !actual_store_observer && !execution_inputs &&
               !first_person_phase_active && !weapon_effect_phase_active && !instruction_census_path() &&
               !native_receiver_transfers::reference()) {
                const auto &owner=services();
                using Root=native_receiver_transfers::Scope::Root;
                if(owner.immutable_instruction_cursor.identifies(owner)) {
                    if(shadow_view) {
                        if(native_receiver_transfers::Scope::owns_shadow_root(bank,a.gp[4]))
                            receiver_transfers.emplace(bank,mutations.serial,owner,a.gp[4],main_receipts);
                    } else if(receiver_view || native_receiver_transfers::Scope::owns_camera_root(bank,a.gp[4]))
                        receiver_transfers.emplace(bank,mutations.serial,owner,a.gp[4],
                            receiver_camera?Root::Camera:Root::View);
                }
            }
#ifdef HALO2_NATIVE_FRAME_TICK
            std::optional<native_frame_effect_reset::Scope> effect_reset;
            std::optional<native_frame_effect_transfer::IteratorScope> effect_locations;
            std::optional<native_frame_trigger::Scope> trigger;
            std::optional<native_frame_bitmap::Scope> bitmap;
            std::optional<native_frame_search::Scope> record_search;
            std::optional<native_frame_record_step::Scope<Impl>> record_step;
            std::optional<native_frame_descriptor_nodes::Scope> descriptor_nodes;
            std::optional<native_frame_iterator::Scope> iterator;
            std::optional<native_frame_stores::Scope> field_groups;
            std::optional<native_frame_collision_ray::Scope> frame_rays;
            std::optional<native_frame_mopp_ray::Scope> frame_mopp;
            std::optional<native_frame_bound_sweep::Scope> frame_sweep;
            std::optional<native_frame_surface_polygon::Grant> frame_polygons;
            std::optional<native_frame_facing_basis::Scope> facing_basis;
            std::optional<native_frame_object_updates::Scope> object_updates;
            std::optional<native_frame_inverse::Scope<Impl>> frame_inverses;
            std::optional<native_frame_body_query::Scope<Impl>> frame_body_queries;
            std::optional<native_frame_orientation::Scope<Impl>> frame_orientation;
            std::optional<native_frame_kind_slot::Scope<Impl>> frame_kind_slot;
            std::optional<native_frame_unit_override::Scope<Impl>> frame_unit_override;
            std::optional<native_frame_slot_kinds::Scope<Impl>> frame_slot_kinds;
            std::optional<native_frame_emitter_flags::Scope> frame_emitter_flags;
            std::optional<native_frame_wake_chain::Scope<Impl>> frame_wake_chain;
            std::optional<native_frame_item_notice::Scope<Impl>> frame_item_notice;
            std::optional<native_frame_motion_kind::Scope<Impl>> frame_motion_kind;
            std::optional<native_frame_resource_resident::Scope<Impl>> frame_resource_resident;
            std::optional<native_frame_object_position::Scope<Impl>> frame_object_position;
            std::optional<native_frame_root_point::Scope<Impl>> frame_root_point;
            std::optional<native_frame_light_shape_source::Scope<Impl>> frame_light_shape_source;
            std::optional<native_frame_hostility_relation::Scope<Impl>> frame_hostility_relation;
            std::optional<native_frame_wake_tree::Scope<Impl>> frame_wake_tree;
            std::optional<native_frame_seat_mode::Scope<Impl>> frame_seat_mode;
            std::optional<native_frame_datum_visit::Scope<Impl>> frame_datum_visit;
            std::optional<native_frame_vehicle_contact_active::Scope<Impl>> frame_vehicle_contact_active;
            std::optional<native_frame_light_shape::Scope<Impl>> frame_light_shape;
            std::optional<native_frame_component_velocities::Scope<Impl>> frame_component_velocities;
            std::optional<native_frame_countdown_step::Scope<Impl>> frame_countdown_step;
            std::optional<native_frame_root_flag::Scope<Impl>> frame_root_flag;
            std::optional<native_frame_root_words::Scope<Impl>> frame_root_words;
            std::optional<native_frame_object_velocity::Scope<Impl>> frame_object_velocity;
            std::optional<native_frame_packed_color::Scope<Impl>> frame_packed_color;
            std::optional<native_frame_vector3_normalize::Scope<Impl>> frame_vector3_normalize;
            std::optional<native_frame_cluster_pairs::Scope<Impl>> frame_cluster_pairs;
            std::optional<native_frame_perpendicular::Scope<Impl>> frame_perpendicular;
            std::optional<native_frame_quaternion_matrix::Scope<Impl>> frame_quaternion_matrix;
            std::optional<native_frame_session_variant::Scope<Impl>> frame_session_variant;
            std::optional<native_frame_unit_direction_table::Scope<Impl>> frame_unit_direction_table;
            std::optional<native_frame_transform_product::Scope<Impl>> frame_transform_product;
            std::optional<native_frame_basis_matrix::Scope<Impl>> frame_basis_matrix;
            std::optional<native_frame_rotation_quaternion::Scope<Impl>> frame_rotation_quaternion;
            std::optional<native_frame_unit_chain::Scope<Impl>> frame_unit_chain;
            std::optional<native_frame_charge_gate::Scope<Impl>> frame_charge_gate;
            std::optional<native_frame_variant_option::Scope<Impl>> frame_variant_option;
            std::optional<native_frame_object_body::Scope<Impl>> frame_object_body;
            std::optional<native_frame_affine_inverse::Scope<Impl>> frame_affine_inverse;
            std::optional<native_frame_child_unit::Scope<Impl>> frame_child_unit;
            std::optional<native_frame_datum_try_get::Scope<Impl>> frame_datum_try_get;
            std::optional<native_frame_compute_perpendicular::Scope<Impl>> frame_compute_perpendicular;
            std::optional<native_frame_vector_normalize::Scope<Impl>> frame_vector_normalize;
            std::optional<native_frame_object_root::Scope<Impl>> frame_object_root;
            std::optional<native_frame_stack_probe::Scope<Impl>> frame_stack_probe;
            std::optional<native_frame_body_island::Scope<Impl>> frame_body_island;
            std::optional<native_frame_havok_transform_mul::Scope<Impl>> frame_havok_transform_mul;
            std::optional<native_frame_seconds_to_ticks::Scope<Impl>> frame_seconds_to_ticks;
            std::optional<native_frame_datum_delete::Scope<Impl>> frame_datum_delete;
            std::optional<native_frame_normalize_vector3::Scope<Impl>> frame_normalize_vector3;
            std::optional<native_frame_object_hierarchy_root::Scope<Impl>> frame_object_hierarchy_root;
            std::optional<native_frame_object_root_flag::Scope<Impl>> frame_object_root_flag;
            std::optional<native_frame_record_search::Scope<Impl>> frame_record_search;
            std::optional<native_frame_damage_data_init::Scope<Impl>> frame_damage_data_init;
            std::optional<native_frame_unit_falling_check::Scope<Impl>> frame_unit_falling_check;
            std::optional<native_frame_datum_allocate::Scope<Impl>> frame_datum_allocate;
            std::optional<native_frame_component_island::Scope<Impl>> frame_component_island;
            std::optional<native_frame_safe_divide::Scope<Impl>> frame_safe_divide;
            std::optional<native_frame_vehicle_max_speed::Scope<Impl>> frame_vehicle_max_speed;
            std::optional<native_frame_cluster_recent::Scope<Impl>> frame_cluster_recent;
            std::optional<native_frame_unit_seated_check::Scope<Impl>> frame_unit_seated_check;
            std::optional<native_frame_unit_weapon_slot::Scope<Impl>> frame_unit_weapon_slot;
            std::optional<native_frame_pack_unit_vector::Scope<Impl>> frame_pack_unit_vector;
            std::optional<native_frame_object_garbage_state::Scope<Impl>> frame_object_garbage_state;
            std::optional<native_frame_return_eight::Scope<Impl>> frame_return_eight;
            std::optional<native_frame_noop_ret4::Scope<Impl>> frame_noop_ret4;
            std::optional<native_frame_object_has_parent_node::Scope<Impl>> frame_object_has_parent_node;
            std::optional<native_frame_object_attachment_root::Scope<Impl>> frame_object_attachment_root;
            std::optional<native_frame_unit_flagged_weapon_slot::Scope<Impl>> frame_unit_flagged_weapon_slot;
            std::optional<native_frame_indexed_datum_gate::Scope<Impl>> frame_indexed_datum_gate;
            std::optional<native_frame_bsp_point_leaf::Scope<Impl>> frame_bsp_point_leaf;
            std::optional<native_frame_point_location::Scope<Impl>> frame_point_location;
            std::optional<native_frame_normalize_vector2::Scope<Impl>> frame_normalize_vector2;
            std::optional<native_frame_noop_ret0::Scope<Impl>> frame_noop_ret0;
            std::optional<native_frame_dirty_islands_fast::Scope<Impl>> frame_dirty_islands_fast;
            std::optional<native_frame_memory_pressure_fast::Scope<Impl>> frame_memory_pressure_fast;
            std::optional<native_frame_unit_weapon_ready::Scope<Impl>> frame_unit_weapon_ready;
            std::optional<native_frame_player_is_active_alive::Scope<Impl>> frame_player_is_active_alive;
            std::optional<native_frame_object_function_value::Scope<Impl>> frame_object_function_value;
            std::optional<native_frame_camera_command_validate::Scope<Impl>> frame_camera_command_validate;
            std::optional<native_frame_rotate_inverse_vector::Scope<Impl>> frame_rotate_inverse_vector;
            std::optional<native_frame_return_twenty::Scope<Impl>> frame_return_twenty;
            std::optional<native_frame_lens_resource::Scope<Impl>> frame_lens_resource;
            std::optional<native_frame_page_stride::Scope<Impl>> frame_page_stride;
            std::optional<native_frame_vector3_length::Scope<Impl>> frame_vector3_length;
            std::optional<native_frame_relative_transform::Scope<Impl>> frame_relative_transform;
            std::optional<native_frame_unit_action_bitmask_fast::Scope<Impl>> frame_unit_action_bitmask_fast;
            std::optional<native_frame_unit_seat_aim_fast::Scope<Impl>> frame_unit_seat_aim_fast;
            std::optional<native_frame_unit_action_timer_fast::Scope<Impl>> frame_unit_action_timer_fast;
            std::optional<native_frame_ik_chain_fast::Scope<Impl>> frame_ik_chain_fast;
            std::optional<native_frame_phantom_force_fast::Scope<Impl>> frame_phantom_force_fast;
            std::optional<native_frame_contact_point_store::Scope<Impl>> frame_contact_point_store;
            std::optional<native_frame_receiver_request::Scope<Impl>> frame_receiver_request;
            std::optional<native_frame_unit_weapon_action_fast::Scope<Impl>> frame_unit_weapon_action_fast;
            std::optional<native_frame_vehicle_ground_effect_fast::Scope<Impl>> frame_vehicle_ground_effect_fast;
            std::optional<native_frame_phantom_overlap_fast::Scope<Impl>> frame_phantom_overlap_fast;
            std::optional<native_frame_broadphase_update_fast::Scope<Impl>> frame_broadphase_update_fast;
            std::optional<native_frame_simplex_face_refine::Scope<Impl>> frame_simplex_face_refine;
            std::optional<native_frame_cache_bitmap_view::Scope<Impl>> frame_cache_bitmap_view;
            std::optional<native_frame_model_light_cache_fast::Scope<Impl>> frame_model_light_cache_fast;
            std::optional<native_frame_effect_color_blend::Scope<Impl>> frame_effect_color_blend;
            std::optional<native_frame_effect_system_update_fast::Scope<Impl>> frame_effect_system_update_fast;
            std::optional<native_frame_effect_event_parts_fast::Scope<Impl>> frame_effect_event_parts_fast;
            std::optional<native_frame_mp_player_flags_fast::Scope<Impl>> frame_mp_player_flags_fast;
            std::optional<native_frame_anim_channel_update_fast::Scope<Impl>> frame_anim_channel_update_fast;
            std::optional<native_frame_mopp_aabb_traversal::Scope<Impl>> frame_mopp_aabb_traversal;
            std::optional<native_frame_u16_ne_ret8::Scope<Impl>> frame_u16_ne_ret8;
            std::optional<native_frame_box_support::Scope<Impl>> frame_box_support;
            std::optional<native_frame_box_aabb::Scope<Impl>> frame_box_aabb;
            std::optional<native_frame_collector_flush_fast::Scope<Impl>> frame_collector_flush_fast;
            std::optional<native_frame_polygon_support::Scope<Impl>> frame_polygon_support;
            std::optional<native_frame_simplex_initialize::Scope<Impl>> frame_simplex_initialize;
            std::optional<native_frame_effect_event_timers::Scope<Impl>> frame_effect_event_timers;
            std::optional<native_frame_effect_event_start_fast::Scope<Impl>> frame_effect_event_start_fast;
            std::optional<native_frame_mp_gametype_slot::Scope<Impl>> frame_mp_gametype_slot;
            std::optional<native_frame_weapon_firing_check::Scope<Impl>> frame_weapon_firing_check;
            std::optional<native_frame_havok_collector_init::Scope<Impl>> frame_havok_collector_init;
            std::optional<native_frame_inverse_transform_point::Scope<Impl>> frame_inverse_transform_point;
            std::optional<native_frame_object_orientation_fast::Scope<Impl>> frame_object_orientation_fast;
            std::optional<native_frame_mp_round_timer_fast::Scope<Impl>> frame_mp_round_timer_fast;
            std::optional<native_frame_team_hostility_fast::Scope<Impl>> frame_team_hostility_fast;
            std::optional<native_frame_anim_graph_search::Scope<Impl>> frame_anim_graph_search;
            std::optional<native_frame_object_world_matrix::Scope<Impl>> frame_object_world_matrix;
            std::optional<native_frame_object_activation_fast::Scope<Impl>> frame_object_activation_fast;
            std::optional<native_frame_quaternion_transform::Scope<Impl>> frame_quaternion_transform;
            std::optional<native_frame_anim_graph_lookup::Scope<Impl>> frame_anim_graph_lookup;
            std::optional<native_frame_mp_team_enabled::Scope<Impl>> frame_mp_team_enabled;
            std::optional<native_frame_datum_iterator_next::Scope<Impl>> frame_datum_iterator_next;
            std::optional<native_frame_object_sync_flag::Scope<Impl>> frame_object_sync_flag;
            std::optional<native_frame_anim_state_valid::Scope<Impl>> frame_anim_state_valid;
            std::optional<native_frame_object_try_get_typed::Scope<Impl>> frame_object_try_get_typed;
            std::optional<native_frame_weapon_damage_source::Scope<Impl>> frame_weapon_damage_source;
            std::optional<native_frame_anim_channel_flags::Scope<Impl>> frame_anim_channel_flags;
            std::optional<native_frame_object_phantom_tick_fast::Scope<Impl>> frame_object_phantom_tick_fast;
            std::optional<native_frame_scratch_allocator_reset::Scope<Impl>> frame_scratch_allocator_reset;
            std::optional<native_frame_convex_translate_support::Scope<Impl>> frame_convex_translate_support;
            std::optional<native_frame_body_constraint_find_fast::Scope<Impl>> frame_body_constraint_find_fast;
            std::optional<native_frame_havok_static_addr_check::Scope<Impl>> frame_havok_static_addr_check;
            std::optional<native_frame_mp_variant_property::Scope<Impl>> frame_mp_variant_property;
            std::optional<native_frame_wcsncmp_crt::Scope<Impl>> frame_wcsncmp_crt;
            std::optional<native_frame_mp_engine_data::Scope<Impl>> frame_mp_engine_data;
            std::optional<native_frame_mp_object_sync::Scope<Impl>> frame_mp_object_sync;
            std::optional<native_frame_game_stat_add::Scope<Impl>> frame_game_stat_add;
            std::optional<native_frame_tls_havok_slot::Scope<Impl>> frame_tls_havok_slot;
            std::optional<native_frame_player_iterator_next::Scope<Impl>> frame_player_iterator_next;
            std::optional<native_frame_lcg_random_unit::Scope<Impl>> frame_lcg_random_unit;
            std::optional<native_frame_lcg_random_range::Scope<Impl>> frame_lcg_random_range;
            std::optional<native_frame_unpack_rgb888::Scope<Impl>> frame_unpack_rgb888;
            std::optional<native_frame_pack_rgb888::Scope<Impl>> frame_pack_rgb888;
            std::optional<native_frame_object_scan_next::Scope<Impl>> frame_object_scan_next;
            std::optional<native_frame_havok_body_wake_fast::Scope<Impl>> frame_havok_body_wake_fast;
            std::optional<native_frame_network_event_fast::Scope<Impl>> frame_network_event_fast;
            std::optional<native_frame_crc32_update_fast::Scope<Impl>> frame_crc32_update_fast;
            std::optional<native_frame_game_stat_dual_add::Scope<Impl>> frame_game_stat_dual_add;
            std::optional<native_frame_body_transform_copy_fast::Scope<Impl>> frame_body_transform_copy_fast;
            std::optional<native_frame_wcsncpy_crt::Scope<Impl>> frame_wcsncpy_crt;
            std::optional<native_frame_wcsncpy_terminate::Scope<Impl>> frame_wcsncpy_terminate;
            std::optional<native_frame_matrix3x3_to_quaternion::Scope<Impl>> frame_matrix3x3_to_quaternion;
            std::optional<native_frame_scenario_color_lookup::Scope<Impl>> frame_scenario_color_lookup;
            std::optional<native_frame_bsp_cluster_portal_test::Scope<Impl>> frame_bsp_cluster_portal_test;
            std::optional<native_frame_unit_seat_bytes_valid::Scope<Impl>> frame_unit_seat_bytes_valid;
            std::optional<native_frame_game_globals_flag_byte::Scope<Impl>> frame_game_globals_flag_byte;
            std::optional<native_frame_player_team_store::Scope<Impl>> frame_player_team_store;
            std::optional<native_frame_unit_action_clear_fast::Scope<Impl>> frame_unit_action_clear_fast;
            std::optional<native_frame_scenario_team_color_lookup::Scope<Impl>> frame_scenario_team_color_lookup;
            std::optional<native_frame_game_mode_is_client::Scope<Impl>> frame_game_mode_is_client;
            std::optional<native_frame_player_datum_lookup::Scope<Impl>> frame_player_datum_lookup;
            std::optional<native_frame_anim_channel_init::Scope<Impl>> frame_anim_channel_init;
            std::optional<native_frame_vector3_dominant_axis::Scope<Impl>> frame_vector3_dominant_axis;
            std::optional<native_frame_sound_class_definition::Scope<Impl>> frame_sound_class_definition;
            std::optional<native_frame_havok_body_property_pair::Scope<Impl>> frame_havok_body_property_pair;
            std::optional<native_frame_game_stat_dual_set::Scope<Impl>> frame_game_stat_dual_set;
            std::optional<native_frame_mp_team_index_by_flag::Scope<Impl>> frame_mp_team_index_by_flag;
            std::optional<native_frame_camera_sample_push::Scope<Impl>> frame_camera_sample_push;
            std::optional<native_frame_havok_inv_transform_vec::Scope<Impl>> frame_havok_inv_transform_vec;
            std::optional<native_frame_wcslen_crt::Scope<Impl>> frame_wcslen_crt;
            std::optional<native_frame_difficulty_parameter::Scope<Impl>> frame_difficulty_parameter;
            std::optional<native_frame_current_difficulty_parameter::Scope<Impl>> frame_current_difficulty_parameter;
            std::optional<native_frame_crt_clearfp::Scope<Impl>> frame_crt_clearfp;
            std::optional<native_frame_crt_controlfp::Scope<Impl>> frame_crt_controlfp;
            std::optional<native_frame_object_damage_owner_lookup::Scope<Impl>> frame_object_damage_owner_lookup;
            std::optional<native_frame_unit_controlling_player_lookup::Scope<Impl>> frame_unit_controlling_player_lookup;
            std::optional<native_frame_object_velocity_set::Scope<Impl>> frame_object_velocity_set;
            std::optional<native_frame_vehicle_effect_ratio::Scope<Impl>> frame_vehicle_effect_ratio;
            std::optional<native_frame_object_bounding_height_get::Scope<Impl>> frame_object_bounding_height_get;
            std::optional<native_frame_damage_material_lookup::Scope<Impl>> frame_damage_material_lookup;
            std::optional<native_frame_havok_flag_byte_set::Scope<Impl>> frame_havok_flag_byte_set;
            std::optional<native_frame_sound_gain_to_db::Scope<Impl>> frame_sound_gain_to_db;
            std::optional<native_frame_havok_transform_point::Scope<Impl>> frame_havok_transform_point;
            std::optional<native_frame_havok_property_find_2001::Scope<Impl>> frame_havok_property_find_2001;
            std::optional<native_frame_havok_world_island_iter_next::Scope<Impl>> frame_havok_world_island_iter_next;
            std::optional<native_frame_havok_property_remove::Scope<Impl>> frame_havok_property_remove;
            std::optional<native_frame_player_slot_mask_next::Scope<Impl>> frame_player_slot_mask_next;
            std::optional<native_frame_session_peer_id_find::Scope<Impl>> frame_session_peer_id_find;
            std::optional<native_frame_anim_state_reset::Scope<Impl>> frame_anim_state_reset;
            std::optional<native_frame_bsp_render_entry_lookup::Scope<Impl>> frame_bsp_render_entry_lookup;
            std::optional<native_frame_unit_seat_weapon_ready::Scope<Impl>> frame_unit_seat_weapon_ready;
            std::optional<native_frame_crt_ftol2::Scope<Impl>> frame_crt_ftol2;
            std::optional<native_frame_object_placement_data_init::Scope<Impl>> frame_object_placement_data_init;
            std::optional<native_frame_object_sync_flag_by_handle::Scope<Impl>> frame_object_sync_flag_by_handle;
            std::optional<native_frame_vector3_normalize_with_fallback::Scope<Impl>> frame_vector3_normalize_with_fallback;
            std::optional<native_frame_body_linear_velocity_get::Scope<Impl>> frame_body_linear_velocity_get;
            std::optional<native_frame_body_angular_velocity_get::Scope<Impl>> frame_body_angular_velocity_get;
            std::optional<native_frame_unit_ai_active_flag_get::Scope<Impl>> frame_unit_ai_active_flag_get;
            std::optional<native_frame_havok_property_find_2002::Scope<Impl>> frame_havok_property_find_2002;
            std::optional<native_frame_strrchr_crt::Scope<Impl>> frame_strrchr_crt;
            std::optional<native_frame_object_is_vehicle_tag::Scope<Impl>> frame_object_is_vehicle_tag;
            std::optional<native_frame_tls_havok_slot_set::Scope<Impl>> frame_tls_havok_slot_set;
            std::optional<native_frame_player_spawn_ready_check::Scope<Impl>> frame_player_spawn_ready_check;
            std::optional<native_frame_anim_slot_triple_reset::Scope<Impl>> frame_anim_slot_triple_reset;
            std::optional<native_frame_anim_channel_has_valid_state::Scope<Impl>> frame_anim_channel_has_valid_state;
            std::optional<native_frame_curve_remainder::Scope<Impl>> curve_remainder;
            std::optional<native_particle_curve::Scope> nested_curves;
            std::optional<native_frame_marker::Batch> nested_markers;
            std::optional<native_frame_lift::Scope> lift_state;
            std::optional<native_frame_gather::Scope> transform_gather;
            std::optional<native_frame_camera_inputs::Scope<Impl>> camera_inputs;
            std::optional<native_frame_attachment_inputs::Scope<Impl>> attachment_inputs;
            std::optional<native_frame_pair_cache::Scope> pair_cache;
            std::optional<native_collection_exchange::Scope> vehicle_traversal;
            std::optional<native_frame_simplex::Scope> simplex;
            std::optional<native_frame_weapon::Scope> weapon_frame;
            if (execution_depth==1 && !nested_caller_frame && image==SourcePhysicsContactImage::TitleUpdate15 &&
                !actual_store_observer && !observer_is_composed && !physics_store_observer &&
                !first_person_phase_active && !weapon_effect_phase_active &&
                !instruction_census_path() && !nested_owner_census_target &&
                !source_physics_entry_observers().contains(&bank)) {
                const auto frame_owner=effect_frame_owner();
                effect_reset.emplace(frame_owner,native_frame_interval::sample);
                effect_locations.emplace(frame_owner,services(),this,valid_frame_transfer,
                                         native_frame_effect_transfer::Iterator::run);
                trigger.emplace(frame_owner);
                bitmap.emplace(frame_owner);
                record_search.emplace(frame_owner);
                descriptor_nodes.emplace(frame_owner);
                iterator.emplace(frame_owner,services());
                field_groups.emplace(frame_owner);
                frame_rays.emplace(frame_owner, this, valid_frame_transfer, native_frame_collision_ray::enter_live);
                frame_mopp.emplace(frame_owner,this,valid_frame_transfer,mopp_shape_call,
                    native_frame_mopp_ray::enter_collector,mopp_program_call());
                frame_sweep.emplace(frame_owner,this,valid_frame_transfer,fp);
                frame_polygons.emplace(frame_owner,this,valid_frame_transfer);
                facing_basis.emplace(frame_owner, services(), this, valid_frame_transfer);
                object_updates.emplace(frame_owner, services(), this, valid_frame_transfer);
                frame_inverses.emplace(frame_owner, services(), *this);
                frame_body_queries.emplace(frame_owner, services(), *this);
                frame_orientation.emplace(frame_owner, services(), *this);
                frame_kind_slot.emplace(frame_owner, services(), *this);
                frame_unit_override.emplace(frame_owner, services(), *this);
                frame_slot_kinds.emplace(frame_owner, services(), *this);
                frame_emitter_flags.emplace(frame_owner, services());
                frame_wake_chain.emplace(frame_owner, services(), *this);
                frame_item_notice.emplace(frame_owner, services(), *this);
                frame_motion_kind.emplace(frame_owner, services(), *this);
                frame_resource_resident.emplace(frame_owner, services(), *this);
                frame_object_position.emplace(frame_owner, services(), *this);
                frame_root_point.emplace(frame_owner, services(), *this);
                frame_light_shape_source.emplace(frame_owner, services(), *this);
                frame_hostility_relation.emplace(frame_owner, services(), *this);
                frame_wake_tree.emplace(frame_owner, services(), *this);
                frame_seat_mode.emplace(frame_owner, services(), *this);
                frame_datum_visit.emplace(frame_owner, services(), *this);
                frame_vehicle_contact_active.emplace(frame_owner, services(), *this);
                frame_light_shape.emplace(frame_owner, services(), *this);
                frame_component_velocities.emplace(frame_owner, services(), *this);
                frame_countdown_step.emplace(frame_owner, services(), *this);
                frame_root_flag.emplace(frame_owner, services(), *this);
                frame_root_words.emplace(frame_owner, services(), *this);
                frame_object_velocity.emplace(frame_owner, services(), *this);
                frame_packed_color.emplace(frame_owner, services(), *this);
                frame_vector3_normalize.emplace(frame_owner, services(), *this);
                frame_cluster_pairs.emplace(frame_owner, services(), *this);
                frame_perpendicular.emplace(frame_owner, services(), *this);
                frame_quaternion_matrix.emplace(frame_owner, services(), *this);
                frame_session_variant.emplace(frame_owner, services(), *this);
                frame_unit_direction_table.emplace(frame_owner, services(), *this);
                frame_transform_product.emplace(frame_owner, services(), *this);
                frame_basis_matrix.emplace(frame_owner, services(), *this);
                frame_rotation_quaternion.emplace(frame_owner, services(), *this);
                frame_unit_chain.emplace(frame_owner, services(), *this);
                frame_charge_gate.emplace(frame_owner, services(), *this);
                frame_variant_option.emplace(frame_owner, services(), *this);
                frame_object_body.emplace(frame_owner, services(), *this);
                frame_affine_inverse.emplace(frame_owner, services(), *this);
                frame_child_unit.emplace(frame_owner, services(), *this);
                frame_datum_try_get.emplace(frame_owner, services(), *this);
                frame_compute_perpendicular.emplace(frame_owner, services(), *this);
                frame_vector_normalize.emplace(frame_owner, services(), *this);
                frame_object_root.emplace(frame_owner, services(), *this);
                frame_stack_probe.emplace(frame_owner, services(), *this);
                frame_body_island.emplace(frame_owner, services(), *this);
                frame_havok_transform_mul.emplace(frame_owner, services(), *this);
                frame_seconds_to_ticks.emplace(frame_owner, services(), *this);
                frame_datum_delete.emplace(frame_owner, services(), *this);
                if(!normalize_vector_diagnostics)frame_normalize_vector3.emplace(frame_owner, services(), *this);
                frame_object_hierarchy_root.emplace(frame_owner, services(), *this);
                frame_object_root_flag.emplace(frame_owner, services(), *this);
                frame_record_search.emplace(frame_owner, services(), *this);
                frame_damage_data_init.emplace(frame_owner, services(), *this);
                frame_unit_falling_check.emplace(frame_owner, services(), *this);
                frame_datum_allocate.emplace(frame_owner, services(), *this);
                frame_component_island.emplace(frame_owner, services(), *this);
                frame_safe_divide.emplace(frame_owner, services(), *this);
                frame_vehicle_max_speed.emplace(frame_owner, services(), *this);
                frame_cluster_recent.emplace(frame_owner, services(), *this);
                frame_unit_seated_check.emplace(frame_owner, services(), *this);
                frame_unit_weapon_slot.emplace(frame_owner, services(), *this);
                frame_pack_unit_vector.emplace(frame_owner, services(), *this);
                frame_object_garbage_state.emplace(frame_owner, services(), *this);
                frame_return_eight.emplace(frame_owner, services(), *this);
                frame_noop_ret4.emplace(frame_owner, services(), *this);
                frame_object_has_parent_node.emplace(frame_owner, services(), *this);
                frame_object_attachment_root.emplace(frame_owner, services(), *this);
                frame_unit_flagged_weapon_slot.emplace(frame_owner, services(), *this);
                frame_indexed_datum_gate.emplace(frame_owner, services(), *this);
                frame_bsp_point_leaf.emplace(frame_owner, services(), *this);
                frame_point_location.emplace(frame_owner, services(), *this);
                frame_normalize_vector2.emplace(frame_owner, services(), *this);
                frame_noop_ret0.emplace(frame_owner, services(), *this);
                frame_dirty_islands_fast.emplace(frame_owner, services(), *this);
                frame_memory_pressure_fast.emplace(frame_owner, services(), *this);
                frame_unit_weapon_ready.emplace(frame_owner, services(), *this);
                frame_player_is_active_alive.emplace(frame_owner, services(), *this);
                frame_object_function_value.emplace(frame_owner, services(), *this);
                frame_camera_command_validate.emplace(frame_owner, services(), *this);
                frame_rotate_inverse_vector.emplace(frame_owner, services(), *this);
                frame_return_twenty.emplace(frame_owner, services(), *this);
                frame_lens_resource.emplace(frame_owner, services(), *this);
                frame_page_stride.emplace(frame_owner, services(), *this);
                frame_vector3_length.emplace(frame_owner, services(), *this);
                frame_relative_transform.emplace(frame_owner, services(), *this);
                frame_unit_action_bitmask_fast.emplace(frame_owner, services(), *this);
                frame_unit_seat_aim_fast.emplace(frame_owner, services(), *this);
                frame_unit_action_timer_fast.emplace(frame_owner, services(), *this);
                frame_ik_chain_fast.emplace(frame_owner, services(), *this);
                if(!phantom_phase_observer)frame_phantom_force_fast.emplace(frame_owner, services(), *this);
                frame_contact_point_store.emplace(frame_owner, services(), *this);
                frame_receiver_request.emplace(frame_owner, services(), *this);
                frame_unit_weapon_action_fast.emplace(frame_owner, services(), *this);
                frame_vehicle_ground_effect_fast.emplace(frame_owner, services(), *this);
                frame_phantom_overlap_fast.emplace(frame_owner, services(), *this);
                frame_broadphase_update_fast.emplace(frame_owner, services(), *this);
                frame_simplex_face_refine.emplace(frame_owner, services(), *this);
                frame_cache_bitmap_view.emplace(frame_owner, services(), *this);
                frame_model_light_cache_fast.emplace(frame_owner, services(), *this);
                frame_effect_color_blend.emplace(frame_owner, services(), *this);
                frame_effect_system_update_fast.emplace(frame_owner, services(), *this);
                frame_effect_event_parts_fast.emplace(frame_owner, services(), *this);
                frame_mp_player_flags_fast.emplace(frame_owner, services(), *this);
                frame_anim_channel_update_fast.emplace(frame_owner, services(), *this);
                frame_mopp_aabb_traversal.emplace(frame_owner, services(), *this);
                frame_u16_ne_ret8.emplace(frame_owner, services(), *this);
                frame_box_support.emplace(frame_owner, services(), *this);
                frame_box_aabb.emplace(frame_owner, services(), *this);
                frame_collector_flush_fast.emplace(frame_owner, services(), *this);
                frame_polygon_support.emplace(frame_owner, services(), *this);
                frame_simplex_initialize.emplace(frame_owner, services(), *this);
                frame_effect_event_timers.emplace(frame_owner, services(), *this);
                frame_effect_event_start_fast.emplace(frame_owner, services(), *this);
                frame_mp_gametype_slot.emplace(frame_owner, services(), *this);
                frame_weapon_firing_check.emplace(frame_owner, services(), *this);
                frame_havok_collector_init.emplace(frame_owner, services(), *this);
                frame_inverse_transform_point.emplace(frame_owner, services(), *this);
                frame_object_orientation_fast.emplace(frame_owner, services(), *this);
                frame_mp_round_timer_fast.emplace(frame_owner, services(), *this);
                frame_team_hostility_fast.emplace(frame_owner, services(), *this);
                frame_anim_graph_search.emplace(frame_owner, services(), *this);
                frame_object_world_matrix.emplace(frame_owner, services(), *this);
                frame_object_activation_fast.emplace(frame_owner, services(), *this);
                frame_quaternion_transform.emplace(frame_owner, services(), *this);
                frame_anim_graph_lookup.emplace(frame_owner, services(), *this);
                frame_mp_team_enabled.emplace(frame_owner, services(), *this);
                frame_datum_iterator_next.emplace(frame_owner, services(), *this);
                frame_object_sync_flag.emplace(frame_owner, services(), *this);
                frame_anim_state_valid.emplace(frame_owner, services(), *this);
                frame_object_try_get_typed.emplace(frame_owner, services(), *this);
                frame_weapon_damage_source.emplace(frame_owner, services(), *this);
                frame_anim_channel_flags.emplace(frame_owner, services(), *this);
                frame_object_phantom_tick_fast.emplace(frame_owner, services(), *this);
                frame_scratch_allocator_reset.emplace(frame_owner, services(), *this);
                frame_convex_translate_support.emplace(frame_owner, services(), *this);
                frame_body_constraint_find_fast.emplace(frame_owner, services(), *this);
                frame_havok_static_addr_check.emplace(frame_owner, services(), *this);
                frame_mp_variant_property.emplace(frame_owner, services(), *this);
                frame_wcsncmp_crt.emplace(frame_owner, services(), *this);
                frame_mp_engine_data.emplace(frame_owner, services(), *this);
                frame_mp_object_sync.emplace(frame_owner, services(), *this);
                frame_game_stat_add.emplace(frame_owner, services(), *this);
                frame_tls_havok_slot.emplace(frame_owner, services(), *this);
                frame_player_iterator_next.emplace(frame_owner, services(), *this);
                frame_lcg_random_unit.emplace(frame_owner, services(), *this);
                frame_lcg_random_range.emplace(frame_owner, services(), *this);
                frame_unpack_rgb888.emplace(frame_owner, services(), *this);
                frame_pack_rgb888.emplace(frame_owner, services(), *this);
                frame_object_scan_next.emplace(frame_owner, services(), *this);
                frame_havok_body_wake_fast.emplace(frame_owner, services(), *this);
                frame_network_event_fast.emplace(frame_owner, services(), *this);
                frame_crc32_update_fast.emplace(frame_owner, services(), *this);
                frame_game_stat_dual_add.emplace(frame_owner, services(), *this);
                frame_body_transform_copy_fast.emplace(frame_owner, services(), *this);
                frame_wcsncpy_crt.emplace(frame_owner, services(), *this);
                frame_wcsncpy_terminate.emplace(frame_owner, services(), *this);
                frame_matrix3x3_to_quaternion.emplace(frame_owner, services(), *this);
                frame_scenario_color_lookup.emplace(frame_owner, services(), *this);
                frame_bsp_cluster_portal_test.emplace(frame_owner, services(), *this);
                frame_unit_seat_bytes_valid.emplace(frame_owner, services(), *this);
                frame_game_globals_flag_byte.emplace(frame_owner, services(), *this);
                frame_player_team_store.emplace(frame_owner, services(), *this);
                frame_unit_action_clear_fast.emplace(frame_owner, services(), *this);
                frame_scenario_team_color_lookup.emplace(frame_owner, services(), *this);
                frame_game_mode_is_client.emplace(frame_owner, services(), *this);
                frame_player_datum_lookup.emplace(frame_owner, services(), *this);
                frame_anim_channel_init.emplace(frame_owner, services(), *this);
                frame_vector3_dominant_axis.emplace(frame_owner, services(), *this);
                frame_sound_class_definition.emplace(frame_owner, services(), *this);
                frame_havok_body_property_pair.emplace(frame_owner, services(), *this);
                frame_game_stat_dual_set.emplace(frame_owner, services(), *this);
                frame_mp_team_index_by_flag.emplace(frame_owner, services(), *this);
                frame_camera_sample_push.emplace(frame_owner, services(), *this);
                frame_havok_inv_transform_vec.emplace(frame_owner, services(), *this);
                frame_wcslen_crt.emplace(frame_owner, services(), *this);
                frame_difficulty_parameter.emplace(frame_owner, services(), *this);
                frame_current_difficulty_parameter.emplace(frame_owner, services(), *this);
                frame_crt_clearfp.emplace(frame_owner, services(), *this);
                frame_crt_controlfp.emplace(frame_owner, services(), *this);
                frame_object_damage_owner_lookup.emplace(frame_owner, services(), *this);
                frame_unit_controlling_player_lookup.emplace(frame_owner, services(), *this);
                frame_object_velocity_set.emplace(frame_owner, services(), *this);
                frame_vehicle_effect_ratio.emplace(frame_owner, services(), *this);
                frame_object_bounding_height_get.emplace(frame_owner, services(), *this);
                frame_damage_material_lookup.emplace(frame_owner, services(), *this);
                frame_havok_flag_byte_set.emplace(frame_owner, services(), *this);
                frame_sound_gain_to_db.emplace(frame_owner, services(), *this);
                frame_havok_transform_point.emplace(frame_owner, services(), *this);
                frame_havok_property_find_2001.emplace(frame_owner, services(), *this);
                frame_havok_world_island_iter_next.emplace(frame_owner, services(), *this);
                frame_havok_property_remove.emplace(frame_owner, services(), *this);
                frame_player_slot_mask_next.emplace(frame_owner, services(), *this);
                frame_session_peer_id_find.emplace(frame_owner, services(), *this);
                frame_anim_state_reset.emplace(frame_owner, services(), *this);
                frame_bsp_render_entry_lookup.emplace(frame_owner, services(), *this);
                frame_unit_seat_weapon_ready.emplace(frame_owner, services(), *this);
                frame_crt_ftol2.emplace(frame_owner, services(), *this);
                frame_object_placement_data_init.emplace(frame_owner, services(), *this);
                frame_object_sync_flag_by_handle.emplace(frame_owner, services(), *this);
                frame_vector3_normalize_with_fallback.emplace(frame_owner, services(), *this);
                frame_body_linear_velocity_get.emplace(frame_owner, services(), *this);
                frame_body_angular_velocity_get.emplace(frame_owner, services(), *this);
                frame_unit_ai_active_flag_get.emplace(frame_owner, services(), *this);
                frame_havok_property_find_2002.emplace(frame_owner, services(), *this);
                frame_strrchr_crt.emplace(frame_owner, services(), *this);
                frame_object_is_vehicle_tag.emplace(frame_owner, services(), *this);
                frame_tls_havok_slot_set.emplace(frame_owner, services(), *this);
                frame_player_spawn_ready_check.emplace(frame_owner, services(), *this);
                frame_anim_slot_triple_reset.emplace(frame_owner, services(), *this);
                frame_anim_channel_has_valid_state.emplace(frame_owner, services(), *this);
                curve_remainder.emplace(frame_owner, services(), *this);
                if (unobserved_render_root(a) && WorldRequiredOwner::matches(services().required_owner,this)) {
                    if (!native_particle_curve::Provider::current)
                        nested_curves.emplace(frame_owner,services());
                    // The dedicated object passes bind their own marker
                    // provider, including the separate vehicle remap.
                    if (!native_frame_marker::Provider::current &&
                        entry!=0xb8f40u && entry!=0xb9090u && entry!=0xb9180u)
                        nested_markers.emplace(frame_owner,services(),native_frame_marker::Caller::world_root);
                    weapon_frame.emplace(frame_owner,services());
                }
                if((entry==0x168dedu || entry==0x3d2b0u || entry==0x41970u ||
                    entry==0xb8f40u || entry==0xb9090u || entry==0xb9180u ||
                    entry==0x153ba0u || entry==0x15eba0u || entry==0xcb3d0u) &&
                   !execution_inputs && !source_execution_inputs(bank) && !node_rebuild_bypass &&
                   vehicle_input_resets.empty()) {
                    const auto& owner=services();
                    if(owner.immutable_instruction_cursor.identifies(owner) &&
                       WorldRequiredOwner::matches(owner.required_owner,this)) {
                        transform_gather.emplace(frame_owner,owner);
                        if(entry==0x168dedu || entry==0x3d2b0u) {
                            record_step.emplace(frame_owner,owner,*this,record_step_call());
                            camera_inputs.emplace(frame_owner,owner,*this);
                            attachment_inputs.emplace(frame_owner,owner,*this);
                        }
                        if(entry==0xb8f40u || entry==0xb9180u)
                            lift_state.emplace(frame_owner,owner);
                        if(entry==0xb8f40u || entry==0xb9180u) {
                            native_frame_collection::Entry collection_call{};
                            native_frame_simplex::PairOwner pair{};
#if defined(HALO2_NATIVE_PAIR_SIMPLEX) && (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
                            pair={this,valid_frame_transfer,native_frame_simplex::continue_pair};
                            collection_call=native_frame_collection::enter;
#endif
                            pair_cache.emplace(frame_owner,owner,this,valid_frame_transfer,collection_call,
                                               native_frame_pair_cache::enter_agent);
                            simplex.emplace(frame_owner,owner,feature_handoff,native_contact_features_handoffs,
                                            native_frame_simplex::Caller::pair,pair);
                        }
                        if(entry==0xb8f40u && !native_collection_exchange::reference())
                            vehicle_traversal.emplace(bank,mutations.serial,owner,main_receipts,
                                native_collection_exchange::Scope::Access::traversal,
                                native_collection_exchange::Scope::TraversalCalls::world);
                    }
                }
            }
            // A queue step can bind the command executor's clock samples
            // for replay on the display executor. Neither cache kernel
            // reads time or crosses a service. Both 33B595 calls stay at
            // the original boundary, outside these bounded write windows.
            std::optional<native_display_cache::Scope> display_cache;
            if(entry==0x12f110u && image==SourcePhysicsContactImage::TitleUpdate15 &&
               execution_depth==1 && !nested_caller_frame && a.gp[4]==stack &&
               !actual_store_observer && !observer_is_composed && !physics_store_observer &&
               !first_person_phase_active && !weapon_effect_phase_active &&
               !nested_owner_census_target && !instruction_census_path() &&
               !source_physics_entry_observers().contains(&bank)) {
                display_cache.emplace(native_frame_tick::Owner{
                    bank,mutations.serial,&main_receipts,last_instruction,stack-0x100u,stack,
                    [](const void* authority,std::uint32_t at,std::size_t bytes) noexcept {
                        return !static_cast<const detail::MainReceiptAuthority*>(authority)->anchors(at,bytes);
                    }},&services());
            }
            // Bind after the live gameplay scopes. A type update can still
            // call the same attachment, movement, timing and resource owners.
            if((entry==0xb8f40u || entry==0xb9090u || entry==0xb9180u) &&
               !actual_store_observer && !observer_is_composed && !physics_store_observer &&
               image==SourcePhysicsContactImage::TitleUpdate15 && execution_depth==1 &&
               !nested_caller_frame && !execution_inputs && !source_execution_inputs(bank) &&
               !first_person_phase_active && !weapon_effect_phase_active &&
               !nested_owner_census_target && !instruction_census_path() &&
               !source_physics_entry_observers().contains(&bank) && a.gp[4]==stack) {
                using enum native_frame_tick::Phase;
                const auto phase=entry==0xb8f40u?update:entry==0xb9090u?move:late;
                const auto &active=services();
                auto frame_owner=effect_frame_owner();
                frame_owner.high=stack+4u;
                std::optional<native_light_reconnect_transfer::Scope> reconnect;
                if(light_caller_mode()==LightCallerMode::native)
                    reconnect.emplace(frame_owner,active,*this);
                const native_frame_updates::Binding *updates=nullptr;
#ifdef HALO2_NATIVE_FRAME_UPDATE_CALLS
                const native_frame_updates::Binding bound{this,native_frame_updates::dispatch<Impl,fp>};
                if((phase==update || phase==late) && !native_frame_updates::reference())updates=&bound;
#endif
                if(native_frame_tick::run(frame_owner,phase,a,fp,active,updates))return;
            }
#endif
            std::optional<native_collection_exchange::Scope> collection_exchange;
#ifdef HALO2_NATIVE_FRAME_TICK
            std::optional<native_frame_weld::Scope> collection_predicate;
#endif
            if(entry==0x304350u && image==SourcePhysicsContactImage::TitleUpdate15 &&
               !actual_store_observer && !physics_store_observer && !observer_is_composed &&
               !execution_inputs && !source_execution_inputs(bank) &&
               !first_person_phase_active && !weapon_effect_phase_active &&
               !nested_owner_census_target && !instruction_census_path() &&
               !source_physics_entry_observers().contains(&bank) && !native_collection_exchange::reference()) {
                const auto &owner=services();
                if(owner.immutable_instruction_cursor.identifies(owner)) {
                    collection_exchange.emplace(bank,mutations.serial,owner,main_receipts,
                        native_collection_exchange::Scope::Access::collection,
                        native_collection_exchange::Scope::TraversalCalls::world);
#ifdef HALO2_NATIVE_FRAME_TICK
                    if(WorldRequiredOwner::matches(owner.required_owner,this)) {
                        collection_predicate.emplace(effect_frame_owner(),this,valid_frame_transfer);
                        if (!frame_polygons) frame_polygons.emplace(effect_frame_owner(),this,valid_frame_transfer);
                        simplex.emplace(effect_frame_owner(),owner,feature_handoff,native_contact_features_handoffs,
                                        native_frame_simplex::Caller::collection);
                        // Only the two island callers supply a typed packet. Keep the
                        // World bindings and the selected TU1.5 instruction mapping.
                        if(collection && !node_rebuild_bypass && collection->stack==a.gp[4] &&
                           collection->receiver==a.gp[1] && !native_collection_exchange::reference_inputs()) {
                            const auto *route=live_entry(entry);
                            if(route && route->module==physics_live_entries_tu15::Module::World &&
                               route->actual==collection->entry && route->canonical==0x300870u) {
                                collection_exchange->bind(*collection);
                                std::optional<native_frame_contact_key::Scope<Impl>> collection_key;
                                std::optional<native_frame_instance_query::Scope<Impl>> collection_instance;
                                if(unobserved_render_root(a,2)) {
                                    const auto frame=effect_frame_owner();
                                    collection_key.emplace(frame,owner,*this,*collection,a);
                                    collection_instance.emplace(frame,owner,*this,*collection,a);
                                }
                                source_run_physics_world_runtime_selected_observations(
                                    bank,route->canonical,a,image,fp,owner,actual_store_observer);
                                return;
                            }
                        }
                    }
#endif
                }
            }
#ifdef HALO2_NATIVE_FRAME_TICK
#ifdef HALO2_NATIVE_FIRST_PERSON_FRAME
            // Install the same World scopes as the checked 168DED entry.
            // The display producer owns this one packet until the first child.
            if (view_models && entry==native_frame_first_person_models::display_entry &&
                !actual_store_observer && !observer_is_composed && !body_pose_publication_active &&
                unobserved_render_root(a) && a.fs_base==tls &&
                native_frame_first_person_models::deliver_display(*this,effect_frame_owner(),services(),
                    a,fp,*view_models,native_frame_first_person_models::enter)) return;
#endif
            // Only the standalone particle query supplies this input. Keep
            // all of the World bindings, including collision and MOPP services.
            if(particle_ray && entry==native_frame_particle_root::entry && frame_rays &&
               a.gp[4]==stack && !actual_store_observer && !observer_is_composed &&
               !body_pose_publication_active && unobserved_render_root(a)) {
                const auto permit=effect_frame_owner();
                const auto &active=services();
                if(valid_frame_transfer(this,permit,active) &&
                   native_frame_particle_root::enter(permit,active,a,fp,*particle_ray))return;
            }
#endif
#if defined(HALO2_NATIVE_FRAME_TICK) && defined(HALO2_NATIVE_PAIR_SIMPLEX)
            // The moving-shape entry uses one of two nested World stacks.
            // Only its original A9520 child may return through the local slot.
            std::optional<native_frame_moving_shape_types::Scope<Impl>> moving_shape_types;
            if(entry==0x2e5320u && !actual_store_observer && !observer_is_composed &&
               !body_pose_publication_active && unobserved_render_root(a,2) &&
               (a.gp[4]==stack-0x1200u || a.gp[4]==stack-0x2200u)) {
                const auto *type=live_entry(0xa9520u);
                if(type && type->module==physics_live_entries_tu15::Module::World &&
                   type->actual==0xa9520u && type->canonical==0xa0120u)
                    moving_shape_types.emplace(effect_frame_owner(),services(),*this,fp,a.gp[4]);
            }
#endif
#ifdef HALO2_NATIVE_FRAME_TICK
            if (entry==0x130eb0u && observer_is_composed && !actual_store_observer &&
                unobserved_render_root(a) && native_frame_geometry::Root<Impl>::enter(*this,a)) {
                source_run_shadow_frame_tu15(bank,entry,a,fp,services(),actual_store_observer);
                return;
            }
#endif
            required(bank,{entry,entry,false},a,actual_store_observer);
        }catch(const std::exception&e) {
            report_actual_root_failure(entry,a,e);
        }
    }
    [[noreturn]] void report_actual_root_failure(std::uint32_t entry,
        const SourcePhysicsWorldRuntimeAbi& a,const std::exception& e) const {
        std::ostringstream message;message<<"TU1.5 live actual root "<<std::hex<<entry
            <<" at "<<last_instruction<<": "<<e.what();
        message<<" [gp";
        for(const auto value:a.gp)message<<' '<<value;
        message<<']';
        if(a.gp[4]>=0x60000000u && a.gp[4]<=0x600fffc0u) {
            message<<" [stack";
            for(unsigned i=0;i<8;++i)message<<' '<<word(bank,a.gp[4]+i*4u);
            message<<']';
        }
        throw std::runtime_error(message.str());
    }
    std::uint32_t record(std::uint32_t pool,std::uint32_t datum) const {
        static const bool reference=std::getenv("HALO2_REFERENCE_WORLD_DATUM_LOOKUP")!=nullptr;
        if(!reference)return detail::source_runtime_object_header(bank,pool,datum);
        SourceRawDatumPoolServices storage{.read=[this](auto p,auto n){return bank.view(p,n);}};
        return source_raw_datum_lookup(pool,datum,storage);
    }
    std::uint32_t object_body(std::uint32_t datum) const {
        const auto header=record(word(bank,0x4ecbd0u),datum);
        if(!header)throw FormatError("TU1.5 body requires a live full source object identity");
        const auto body=word(bank,header+8u);
        if(!body)throw FormatError("TU1.5 object has no source-created body");
        return body;
    }
    std::uint32_t record_player_for_look(std::uint32_t player) const {
        if(player==0xffffffffu || (player&0xffffu)>=16u)return 0;
        return record(word(bank,0x4f54f4u),player);
    }
    DeathCameraPacket player_camera_packet(std::uint32_t player,float seconds,
        SourceCameraControllerState &controller,SourceObserverState &observer,std::uint32_t &camera_random,bool cycle_pressed,std::uint8_t *camera_mode) {
        if(!std::isfinite(seconds) || seconds<0)
            throw FormatError("TU1.5 camera scheduler requires finite elapsed time");
        const auto owner=record_player_for_look(player);
        if(!owner)throw FormatError("TU1.5 camera scheduler requires an actual full player identity");
        const auto unit=word(bank,owner+0x2cu);
        // Bind one private native view to the original globals for the duration
        // of its complete call. Peer views retain their own controller/observer;
        // no player/object result or source routine is substituted.
        struct Context {
            SourceRuntimeMemory &bank;
            std::vector<std::pair<std::uint32_t,std::vector<std::byte>>> saved;
            void save(std::uint32_t p,std::size_t n) {
                std::vector<std::byte> bytes(n);bank.read(p,bytes);
                saved.emplace_back(p,std::move(bytes));
            }
            ~Context(){for(auto i=saved.rbegin();i!=saved.rend();++i)bank.write(i->first,i->second);}
        } context{bank,{}};
        constexpr auto source_controller=0x4f5514u,source_observer=0x4f64a4u;
        const auto users=word(bank,0x4f54f0u)+0xcu;
        const auto input=word(bank,0x4f9b54u)+0x14u;
        context.save(users,16);context.save(input,0x94);context.save(0x4f5508u,12);
        context.save(source_controller,sizeof(controller));context.save(source_observer,sizeof(observer));
        const auto auxiliary=word(bank,0x4f3cd8u)+4u;
        context.save(auxiliary,4);put(bank,auxiliary,camera_random);
        // Native keyboard/controller edges are external inputs. Bind their
        // private slot to the exact247140 controller-handle/present/button
        // fields, then restore the shared platform and roster associations.
        // The original owner still decides when cycling is allowed.
        context.save(owner+0x24u,4);context.save(0x4f2a9cu,4);
        context.save(0x4f2a89u,1);context.save(0x4f2aacu,0x48);
        put(bank,owner+0x24u,0);put(bank,0x4f2a9cu,0x4f2aacu);
        const std::array normal_input{std::byte{0}};bank.write(0x4f2a89u,normal_input);
        const std::array button{std::byte(cycle_pressed?1:0)};bank.write(0x4f2aacu+0x10u,button);
        if(!(controller[0]&255u))bank.read(source_controller,std::as_writable_bytes(std::span(controller)));
        bank.write(source_controller,std::as_bytes(std::span(controller)));
        bank.write(source_observer,std::as_bytes(std::span(observer)));
        put(bank,users,player);for(unsigned i=1;i<4;++i)put(bank,users+4*i,0xffffffffu);
        put(bank,0x4f550cu,0);put(bank,0x4f5510u,0);
        const auto retained=0x60070000u+(player&0xffffu)*0xa0u;
        if(word(bank,retained+0x94u)==player && word(bank,retained)==unit)
            bank.write(input,bank.view(retained,0x94));
        else {
            put(bank,input,0xffffffffu);
            auto a=frame({});
            source_execution_untracked(bank,0x18a0c0u);Execution execution(*this);
            SourcePhysicsContactRecordObserver observed;
            if(physics_store_observer)observed=[this,collector=physics_store_observer](const auto&store){
                last_instruction=store.instruction;collector(store);
            };
            native_tu15_initialize_bound_look_controller(bank,0u,unit,
                {a.floating_point->x87_control_word,a.x87_status,a.floating_point->mxcsr,a.x87_depth},
                !physics_store_observer||physics_store_observer_read_only,observed,&native_look_initialization);
        }
        call_actual(0x157fe0u,std::array{std::bit_cast<std::uint32_t>(seconds)});
        camera_random=word(bank,auxiliary);
        bank.read(source_controller,std::as_writable_bytes(std::span(controller)));
        bank.read(source_observer,std::as_writable_bytes(std::span(observer)));
        DeathCameraPacket packet{};
        bank.read(source_controller+0x5cu,std::as_writable_bytes(std::span(packet)));
        auto mode_abi=frame({});mode_abi.gp[0]=0;run_actual(0x158290u,mode_abi);
        if(camera_mode)*camera_mode=std::uint8_t(mode_abi.gp[0]);
        return packet;
    }
    DeathCameraPacket unit_camera_packet(std::uint32_t unit,float seconds,
        SourceCameraControllerState &controller,SourceObserverState &observer,std::uint8_t *camera_mode) {
        const auto player=word(bank,object_body(unit)+0x13cu);
        const auto owner=record_player_for_look(player);
        if(!owner || word(bank,owner+0x2cu)!=unit)
            throw FormatError("TU1.5 unit camera requires the actual current player unit");
        auto random=word(bank,word(bank,0x4f3cd8u)+4u);
        return player_camera_packet(player,seconds,controller,observer,random,false,camera_mode);
    }
    void prepare_player_look_births() {
        const auto pool=word(bank,0x4f54f4u),rows=word(bank,pool+0x44u);
        if(word(bank,pool+0x20u)!=16u || word(bank,pool+0x24u)!=0x21cu)
            throw FormatError("TU1.5 look birth player pool schema differs");
        const auto occupied=word(bank,word(bank,pool+0x48u));
        for(unsigned slot=0;slot<16u;++slot)if(occupied&(1u<<slot)) {
            const auto row=rows+slot*0x21cu;
            if(word(bank,row+2u,2)&2u)continue;
            const auto player=(word(bank,row,2)<<16u)|slot,unit=word(bank,row+0x2cu);
            if(unit==0xffffffffu)continue;
            object_body(unit);
            const auto retained=0x60070000u+slot*0xa0u;
            const auto baseline=word(bank,retained+0x94u);
            if(word(bank,retained)==unit && (baseline==player || baseline==0xffffffffu))continue;
            const auto input_user=std::bit_cast<std::int16_t>(std::uint16_t(word(bank,row+0x28u,2)));
            if(input_user>=0 && input_user<4) {
                const auto local=word(bank,0x4f9b54u)+0x14u+std::uint32_t(input_user)*0x94u;
                //14F769 already owns the real local birth input, before
                //later object/inventory phases. Retain those exact bytes.
                if(word(bank,local)==unit) {
                    bank.write(retained,bank.view(local,0x94));
                    put(bank,retained+0x94u,0xffffffffu);continue;
                }
            }
            //14F75C publishes a newly bound unit before14F769 constructs its
            // local18A0C0 input. A remote player has no hardware user, but its
            // private FP owner needs the same original birth record before
            // this tick's phase. Borrow logical0 without changing any actual
            // local input, and retain no raw command baseline until delivery.
            const auto input=word(bank,0x4f9b54u)+0x14u;
            struct Restore {
                SourceRuntimeMemory &bank;std::uint32_t address;std::array<std::byte,0x94> bytes;
                ~Restore(){bank.write(address,bytes);}
            } restore{bank,input,{}};
            bank.read(input,restore.bytes);put(bank,input,0xffffffffu);
            auto a=frame({});
            source_execution_untracked(bank,0x18a0c0u);Execution execution(*this);
            SourcePhysicsContactRecordObserver observed;
            if(physics_store_observer)observed=[this,collector=physics_store_observer](const auto&store){
                last_instruction=store.instruction;collector(store);
            };
            native_tu15_initialize_bound_look_controller(bank,0u,unit,
                {a.floating_point->x87_control_word,a.x87_status,a.floating_point->mxcsr,a.x87_depth},
                !physics_store_observer||physics_store_observer_read_only,observed,&native_remote_look_birth_initialization);
            bank.write(retained,bank.view(input,0x94));put(bank,retained+0x94u,0xffffffffu);
        }
    }
    void prepare_player_look(std::uint32_t player,std::uint32_t unit,
        std::span<std::byte,0x5c> command) {
        const auto owner=record_player_for_look(player);
        if(!owner || word(bank,owner+0x2cu)!=unit)
            throw FormatError("TU1.5 look requires the player's actual current unit");
        object_body(unit);
        const Bytes raw(command);const auto yaw=raw.f32(4),pitch=raw.f32(8);
        if(!std::isfinite(yaw) || !std::isfinite(pitch))
            throw FormatError("TU1.5 look requires finite native input");
        // Native caller ABI storage is part of the retained/checkpointed bank:
        // original94-byte input, full player identity, previous raw yaw/pitch.
        // Private player records also cover remote users beyond four local views.
        const auto retained=0x60070000u+(player&0xffffu)*0xa0u;
        const auto input=word(bank,0x4f9b54u)+0x14u;
        const bool existing=word(bank,retained+0x94u)==player && word(bank,retained)==unit;
        // A teleport can construct/reorient the source input before the first
        // native packet. NONE at+94 means its raw yaw baseline is still unset.
        const bool initialized=word(bank,retained)==unit &&
            (existing || word(bank,retained+0x94u)==0xffffffffu);
        // The native accumulator wraps at +/-pi. Deliver the continuous delta
        // across that boundary; a spurious full turn can hit seat yaw limits
        // before18A300's final normalization.
        const auto dy=existing?std::remainder(yaw-std::bit_cast<float>(word(bank,retained+0x98u)),
            std::bit_cast<float>(word(bank,0x44923cu))):0.f;
        const auto dp=existing?pitch-std::bit_cast<float>(word(bank,retained+0x9cu)):0.f;
        struct Restore {
            SourceRuntimeMemory &bank;std::uint32_t address;std::array<std::byte,0x94> bytes;
            ~Restore(){bank.write(address,bytes);}
        } restore{bank,input,{}};
        bank.read(input,restore.bytes);
        if(initialized)bank.write(input,bank.view(retained,0x94));
        else put(bank,input,0xffffffffu); // Original constructor owns new-unit initialization.
        // Native delivery owns an active input context. The source world's
        // hardware input-manager flag is inactive for this PC adapter; calling
        //18A0C0 again under that flag would discard the retained limits/look.
        // Construct only at the actual new-unit boundary.
        if(!initialized) {
            auto a=frame({});
            source_execution_untracked(bank,0x18a0c0u);Execution execution(*this);
            SourcePhysicsContactRecordObserver observed;
            if(physics_store_observer)observed=[this,collector=physics_store_observer](const auto&store){
                last_instruction=store.instruction;collector(store);
            };
            native_tu15_initialize_bound_look_controller(bank,0u,unit,
                {a.floating_point->x87_control_word,a.x87_status,a.floating_point->mxcsr,a.x87_depth},
                !physics_store_observer||physics_store_observer_read_only,observed,&native_look_initialization);
        }
        // Native zoom selection is the same signed input field published by
        //1898A0 at189E34. Preserve it in the retained camera input record.
        bank.write(input+0x2eu,command.subspan(0x24u,2));
        const std::array args{std::bit_cast<std::uint32_t>(dy),std::bit_cast<std::uint32_t>(dp)};
        auto a=frame(args);a.gp[0]=0;
        // Read-only diagnostic at the actual typed Host look boundary,
        // before the qualified native controller consumes its DATA formals.
        (void)native_tu15_observe_look_controller_input(bank,{a.gp[0],args[0],args[1],
          {a.floating_point->x87_control_word,a.x87_status,a.floating_point->mxcsr},
          a.x87_depth,player,unit});
        {
            source_execution_untracked(bank,0x18a300u);Execution execution(*this);
            SourcePhysicsContactRecordObserver observed;
            if(physics_store_observer)observed=[this,collector=physics_store_observer](const auto&store){
                last_instruction=store.instruction;collector(store);
            };
            // Owned Host arithmetic DATA, disjoint from retained player rows,
            // camera/model outputs and the original descending call stack.
            native_tu15_update_bound_look_controller(bank,a.gp[0],args[0],args[1],
                {{0x6005d000u},{0x6005d100u,{0x6005d200u}},{0x600a0000u}},
                {a.floating_point->x87_control_word,a.x87_status,a.floating_point->mxcsr,a.x87_depth},
                !physics_store_observer||physics_store_observer_read_only,observed,&native_look_pipeline);
        }
        bank.write(retained,bank.view(input,0x94));
        put(bank,retained+0x94u,player);put(bank,retained+0x98u,std::bit_cast<std::uint32_t>(yaw));
        put(bank,retained+0x9cu,std::bit_cast<std::uint32_t>(pitch));
        for(unsigned at:{4u,8u}) {
            const auto value=word(bank,input+0xcu+at);
            for(unsigned n=0;n<4;++n)command[at+n]=std::byte(value>>(n*8));
        }
    }
    void reorient_retained_input(std::uint32_t player,std::uint32_t unit,
        std::span<const std::byte,12> completed_forward,bool construct_input) {
        const auto owner=record_player_for_look(player);
        if(!owner || word(bank,owner+0x2cu)!=unit)return;
        const auto retained=0x60070000u+(player&0xffffu)*0xa0u;
        const bool existing=word(bank,retained+0x94u)==player && word(bank,retained)==unit;
        const bool initialized=word(bank,retained)==unit &&
            (existing || word(bank,retained+0x94u)==0xffffffffu);
        if(!initialized && !construct_input)return;
        const auto input=word(bank,0x4f9b54u)+0x14u;
        struct Restore {
            SourceRuntimeMemory &bank;std::uint32_t address;std::array<std::byte,0x94> bytes;
            ~Restore(){bank.write(address,bytes);}
        } restore{bank,input,{}};
        bank.read(input,restore.bytes);
        if(initialized)bank.write(input,bank.view(retained,0x94));
        else {
            put(bank,input,0xffffffffu);
            auto a=frame({});
            source_execution_untracked(bank,0x18a0c0u);Execution execution(*this);
            SourcePhysicsContactRecordObserver observed;
            if(physics_store_observer)observed=[this,collector=physics_store_observer](const auto&store){
                last_instruction=store.instruction;collector(store);
            };
            native_tu15_initialize_bound_look_controller(bank,0u,unit,
                {a.floating_point->x87_control_word,a.x87_status,a.floating_point->mxcsr,a.x87_depth},
                !physics_store_observer||physics_store_observer_read_only,observed,&native_look_initialization);
        }
        constexpr std::uint32_t forward=0x6005e000u;
        bank.write(forward,completed_forward);
        auto a=frame({});
        (void)native_tu15_observe_look_reorientation_input(bank,{0u,forward,
          {Bytes(completed_forward).u32(0),Bytes(completed_forward).u32(4),Bytes(completed_forward).u32(8)},
          {a.floating_point->x87_control_word,a.x87_status,a.floating_point->mxcsr},
          a.x87_depth,player,unit});
        source_execution_untracked(bank,0x18a2a0u);Execution execution(*this);
        SourcePhysicsContactRecordObserver observed;
        if(physics_store_observer)observed=[this,collector=physics_store_observer](const auto&store){
            last_instruction=store.instruction;collector(store);
        };
        native_tu15_reorient_bound_look_controller(bank,0u,forward,
            {a.floating_point->x87_control_word,a.x87_status,a.floating_point->mxcsr,a.x87_depth},
            !physics_store_observer||physics_store_observer_read_only,observed,&native_look_reorientation);
        bank.write(retained,bank.view(input,0x94));
        if(!existing)put(bank,retained+0x94u,0xffffffffu);
    }
    void flush_vehicle_input_resets() {
        auto events=std::move(vehicle_input_resets);vehicle_input_resets.clear();
        for(const auto &event:events)
            reorient_retained_input(event.player,event.unit,event.forward,false);
    }
    void reorient_player_look(std::uint32_t player,std::uint32_t unit) {
        std::array<std::byte,12> forward;
        bank.read(object_body(unit)+0x70u,forward);
        // Both original successful traversal and driver entry publish the
        // completed forward through18A2A0. Reuse the native retained-input
        // adapter; it preserves the independent raw native yaw baseline.
        reorient_retained_input(player,unit,forward,true);
    }
    std::optional<SourcePlayerActionTarget> player_action_target(std::uint32_t player,std::uint32_t unit) const {
        const auto owner=record_player_for_look(player);
        if(!owner || unit==0xffffffffu || word(bank,owner+0x2cu)!=unit)return {};
        const auto retained=0x60070000u+(player&0xffffu)*0xa0u;
        if(word(bank,retained+0x94u)!=player || word(bank,retained)!=unit)return {};
        const Bytes bytes(bank.view(retained+0x6cu,8));
        return SourcePlayerActionTarget{std::bit_cast<std::int16_t>(bytes.u16(0)),
            std::bit_cast<std::int16_t>(bytes.u16(2)),bytes.u32(4)};
    }
    std::optional<Vec2> player_look(std::uint32_t player,std::uint32_t unit) const {
        const auto owner=record_player_for_look(player);
        if(!owner || unit==0xffffffffu || word(bank,owner+0x2cu)!=unit)return {};
        const auto retained=0x60070000u+(player&0xffffu)*0xa0u;
        if(word(bank,retained+0x94u)!=player || word(bank,retained)!=unit)return {};
        return Vec2{std::bit_cast<float>(word(bank,retained+0x10u)),
            std::bit_cast<float>(word(bank,retained+0x14u))};
    }
    void publish_roster_team(unsigned user,std::int8_t team) {
        if(!session_configured || user>=16 || team<0 || team>=8)
            throw FormatError("TU1.5 team roster input requires its admitted session and slot");
        const auto game=word(bank,0x4f3218u);
        if(std::to_integer<unsigned>(bank.view(game+0x184u,1)[0])&1u) {
            // Native roster inputs consumed by original15A2C0: active at
            // options+2DC and signed team at+374, with E4 bytes per slot.
            // Original15A1A0 produces the mask admitted by14E7B0 itself.
            const auto slot=game+0x2dcu+user*0xe4u;
            const std::array active{std::byte{1}},team_input{std::byte(std::uint8_t(team))};
            bank.write(slot,active);bank.write(slot+0x98u,team_input);
            call_actual(0x15a2c0u);call_actual(0x15a470u);
        }
    }
    SourcePlayerConfiguration update_player_configuration(std::uint32_t player,const SourcePlayerConfiguration &configuration) {
        const auto pool=word(bank,0x4f54f4u),owner=record(pool,player);
        if(!session_configured || !owner)throw FormatError("Team update requires its live original player");
        auto call=frame(std::array{player});const auto input=call.gp[4]+8u;
        bank.write(input,std::as_bytes(std::span(configuration)));call.gp[0]=input;
        run_actual(0x14e9e0u,call);
        SourcePlayerConfiguration accepted{};bank.read(owner+0x44u,std::as_writable_bytes(std::span(accepted)));
        return accepted;
    }
    void construct_player(std::uint32_t player,unsigned user,
        const SourcePlayerConfiguration&configuration,const SourceMachineIdentity&machine) {
        const auto pool=word(bank,0x4f54f4u);
        if(!session_configured || !pool || user>=word(bank,pool+0x20u) || !record(pool,player))
            throw FormatError("TU1.5 player construction requires an allocated source player and native roster identity ordinal");
        constexpr std::uint32_t creation=0x60020000u;
        std::array<std::byte,0xac> input{};
        input[2]=input[3]=std::byte{0xff};
        std::fill_n(input.begin()+4,4,std::byte{0xff});
        const auto identity=source_offline_player_identity(machine,std::int32_t(user));
        // Creation+8 is the simulation machine key; creation+E is the
        // separately produced player identity. Original13B120 constructs
        // the local roster's key from options+2CD, while14DF40 derives its
        // player ID from the platform address. The constructed local world
        // publishes the matching key at+0D, consumed by whole69AD0. Using
        // the hardware MAC for both fields makes14FDC0 reject every local
        // player in the original standalone simulation world.
        const auto simulation=word(bank,0x4dc04cu);
        if(!simulation || !word(bank,simulation+8u))
            throw FormatError("TU1.5 local player creation requires its constructed simulation machine");
        const auto simulation_machine=bank.view(simulation+0xdu,machine.size());
        std::copy(simulation_machine.begin(),simulation_machine.end(),input.begin()+8);
        for(unsigned i=0;i<identity.size();++i)input[0xeu+i]=std::byte(identity[i]);
        for(unsigned i=0;i<configuration.size();++i)input[0x1cu+i]=std::byte(configuration[i]);
        bank.write(creation,input);

        // DatumPool has already performed the genuine allocation. Resume
        // whole14E730 at14E73C, immediately after its16E7F0 call, retaining
        //14E736's saved ESI above the caller return address. The original
        // continuation owns fresh-record mode, census, AI notification and
        //15A660's initial lives.14EAD0 is the distinct rejoin continuation.
        auto a=frame({});a.gp[4]-=4u;put(bank,a.gp[4],a.gp[6]);
        a.gp[0]=player;a.gp[3]=creation;run_actual(0x14e73cu,a);
        if(a.gp[0]!=player)
            throw FormatError("Original fresh-player continuation lost its allocated datum");
    }
    bool uses_scenario_player_spawns(std::span<const Spawn> starts) const {
        const auto& authored=cache_owner.spawns();
        return starts.size()==authored.size() && std::equal(starts.begin(),starts.end(),authored.begin(),
            [](const auto&a,const auto&b) {
                return std::bit_cast<std::uint32_t>(a.position.x)==std::bit_cast<std::uint32_t>(b.position.x) &&
                    std::bit_cast<std::uint32_t>(a.position.y)==std::bit_cast<std::uint32_t>(b.position.y) &&
                    std::bit_cast<std::uint32_t>(a.position.z)==std::bit_cast<std::uint32_t>(b.position.z) &&
                    std::bit_cast<std::uint32_t>(a.facing)==std::bit_cast<std::uint32_t>(b.facing) &&
                    a.bsp==b.bsp && a.team==b.team && a.player_type==b.player_type &&
                    a.game_types==b.game_types && a.spawn_types==b.spawn_types;
            });
    }
    std::uint32_t birth_player(std::uint32_t player) {
        const auto row=record(word(bank,0x4f54f4u),player);
        if(!session_configured || !word(bank,0x52be48u) || !row ||
            word(bank,word(bank,0x4f3218u)+8u)!=2u || word(bank,row+0x2cu)!=0xffffffffu)
            throw FormatError("TU1.5 player factory requires an allocated absent multiplayer unit");
        if(!(word(bank,row+2u,2)&1u))call_actual(0x14fdc0u);
        if((word(bank,row+2u,2)&3u)!=1u)return 0xffffffffu;
        const auto created=call_actual(0x151da0u,std::array{player});
        const auto unit=word(bank,row+0x2cu);
        if(!(created&255u))return 0xffffffffu;
        if(unit==0xffffffffu || !object_body(unit))
            throw FormatError("Original player factory completed without its genuine current unit");
        return unit;
    }
    void bind_player(std::uint32_t player,std::uint32_t object) {
        if(!record(word(bank,0x4f54f4u),player))
            throw FormatError("TU1.5 player binding requires a live full source player identity");
        if(object!=0xffffffffu)object_body(object);
        const std::array args{player};auto a=frame(args);a.gp[3]=object;
        run_actual(0x14f620u,a);
    }
    bool depart_player(std::uint32_t player) {
        const auto address=record(word(bank,0x4f54f4u),player);
        if(!address)return false;
        const std::array packet{player&65535u,word(bank,address+4u),word(bank,address+8u),word(bank,address+12u)};
        // Native caller storage is the actual argument area of this owned
        // ABI frame. Original88C50 receives its packet pointer in EAX.
        auto a=frame(packet);a.gp[0]=a.gp[4]+4u;run_actual(0x88c50u,a);
        return (a.gp[0]&255u)!=0;
    }
    void set_local_player(std::uint32_t player,std::int16_t view) {
        if(!session_configured || view<-1 || view>=4 || !record(word(bank,0x4f54f4u),player))
            throw FormatError("TU1.5 local view requires a live source player and original view index");
        const auto locals=word(bank,0x4f54f0u);
        if(view>=0) {
            const auto prior=word(bank,locals+0xcu+unsigned(view)*4u);
            if(prior!=0xffffffffu && prior!=player)
                throw FormatError("TU1.5 local view still belongs to another player");
        }
        const std::array args{player,std::uint32_t(std::int32_t(view))};
        call_actual(0x151c90u,args);
    }
    void set_player_input_user(std::uint32_t player,std::int16_t user) {
        const auto row=record(word(bank,0x4f54f4u),player);
        if(!session_configured || user<-1 || user>=4 || !row)
            throw FormatError("TU1.5 input user requires a live full player and logical index0..3 or NONE");
        const auto locals=word(bank,0x4f54f0u);
        const auto prior=std::bit_cast<std::int32_t>(word(bank,row+0x24u));
        if(!locals || prior < -1 || prior>=4 ||
            (prior>=0 && word(bank,locals+0x1cu+std::uint32_t(prior)*4u)!=player))
            throw FormatError("TU1.5 player input-user reverse ownership differs");
        if(user>=0) {
            const auto occupied=word(bank,locals+0x1cu+unsigned(user)*4u);
            if(occupied!=0xffffffffu && (occupied!=player || prior!=user))
                throw FormatError("TU1.5 logical input user belongs to another player");
        }
        call_actual(0x151d30u,std::array{player,std::uint32_t(std::int32_t(user))});
        if(word(bank,row+0x24u)!=std::uint32_t(std::int32_t(user)) ||
            (user>=0 && word(bank,locals+0x1cu+unsigned(user)*4u)!=player) ||
            (prior>=0 && prior!=user && word(bank,locals+0x1cu+std::uint32_t(prior)*4u)!=0xffffffffu))
            throw FormatError("Original151D30 did not publish the requested logical input-user binding");
    }
    FirstPersonViewBinding first_person_view(unsigned index) const {
        if(index>=4)throw FormatError("Original first-person view index exceeds its four-view bank");
        const auto bank_=word(bank,0x4f6498u);
        if(!bank_)throw FormatError("Original first-person storage was not constructed");
        const auto view=bank_+index*0x20ccu;
        FirstPersonViewBinding result;
        result.unit=word(bank,view+4u);
        result.representation=std::bit_cast<std::int32_t>(word(bank,view+8u));
        bool dual=false;
        if(result.unit!=0xffffffffu) {
            const auto body=object_body(result.unit);
            const auto slot=std::bit_cast<std::int8_t>(std::to_integer<std::uint8_t>(bank.view(body+0x213u,1)[0]));
            if(slot>=0) {
                if(slot>=4)throw FormatError("Original secondary hand selects an invalid inventory slot");
                dual=word(bank,body+0x218u+unsigned(slot)*4u)!=0xffffffffu;
            }
        }
        for(unsigned h=0;h<2;++h) {
            const auto p=view+0xcu+h*0x1010u;auto &hand=result.hands[h];
            hand.flags=word(bank,p);hand.weapon=word(bank,p+4u);
            hand.graph=word(bank,p+8u);hand.animation_identifier=word(bank,p+0xcu);
            hand.channel_delay=std::to_integer<std::uint8_t>(bank.view(p+0x18u,1)[0]);
            hand.channel_flags=std::to_integer<std::uint8_t>(bank.view(p+0x19u,1)[0]);
            const auto short_at=[&](unsigned offset) {return Bytes(bank.view(p+offset,2)).u16(0);};
            hand.channel_options=short_at(0x1au);hand.events=short_at(0x1cu);hand.future_events=short_at(0x1eu);
            hand.rate=std::bit_cast<float>(word(bank,p+0x20u));hand.frame=std::bit_cast<float>(word(bank,p+0x24u));
            hand.activity=word(bank,p+0x84u);hand.fire_ticks=std::bit_cast<std::int16_t>(short_at(0xf2u));
            hand.weapon_node_count=word(bank,p+0xf4u);hand.arms_node_count=word(bank,p+0xf8u);
            if(hand.weapon_node_count>64 || hand.arms_node_count>64)
                throw FormatError("Original first-person node map exceeds its authored64-node bank");
            for(unsigned n=0;n<64;++n) {
                hand.weapon_nodes[n]=std::bit_cast<std::int32_t>(word(bank,p+0xfcu+n*4u));
                hand.arms_nodes[n]=std::bit_cast<std::int32_t>(word(bank,p+0x1fcu+n*4u));
            }
            hand.dual_wield=dual;hand.secondary_hand=h!=0;
        }
        return result;
    }
    std::vector<SourceFirstPersonModelTu15> prepare_first_person_models(unsigned index,
        Vec3 position,Vec3 forward,Vec3 up,const SourceFirstPersonPhaseObserverTu15 &observer) {
        if(index>=4 || !session_configured || first_person_phase_active)
            throw FormatError("Source FP draw requires its actual available view/frame");
        for(const auto v:{position,forward,up})for(float x:{v.x,v.y,v.z})
            if(!std::isfinite(x))throw FormatError("Source FP native camera input is not finite");
        const auto binding=first_person_view(index);
        if(binding.unit==0xffffffffu)return {};
        // Literal3D313/3D31A admits the original director's first-person mode.
        auto camera_mode=frame({});camera_mode.gp[0]=index;run_actual(0x158290u,camera_mode);
        if(camera_mode.gp[0])return {};
        // Native view/camera input at original2BA58 and2BAA6..2BAAB.
        // Original168DED constructs the camera/control root and every matrix.
        put(bank,0x4c66f8u,index);
        for(const auto &[p,v]:std::array<std::pair<std::uint32_t,Vec3>,3>{{
            {0x4c65c0u,position},{0x4c65ccu,forward},{0x4c65d8u,up}}}) {
            put(bank,p,std::bit_cast<std::uint32_t>(v.x));put(bank,p+4u,std::bit_cast<std::uint32_t>(v.y));
            put(bank,p+8u,std::bit_cast<std::uint32_t>(v.z));
        }
        // This is caller scratch in the already-owned native ABI bank, not
        // a new persistent allocation or an independently constructed pose.
        constexpr std::uint32_t output=0x60050000u,capacity=4u,stride=0xd0cu;
        using DisplayCall=native_frame_first_person_models::DisplayCall;
        const DisplayCall *prepared=nullptr;
        SourcePhysicsWorldRuntimeAbi a{};
#if defined(HALO2_NATIVE_FRAME_TICK) && defined(HALO2_NATIVE_FIRST_PERSON_FRAME)
        DisplayCall request{{index,binding.unit,capacity,output}};
        if(!observer && !body_pose_publication_active && !native_frame_first_person_models::display_reference() &&
           std::this_thread::get_id()==main_thread && unobserved_render_context(0)) {
            require_executor();
            a=caller_abi();
            if(native_frame_first_person_models::prepare_display(effect_frame_owner(),request,a.gp[4]))
                prepared=&request;
        }
#endif
        if(!prepared)a=frame(std::array{index,binding.unit,capacity,output});
        if(observer) {
            first_person_phase_trace.clear();first_person_phase_cpu.clear();observer(true,a,bank,{},{});
            first_person_phase_active=true;
            try {run_actual(0x168dedu,a);}catch(...) {first_person_phase_active=false;throw;}
            first_person_phase_active=false;
            observer(false,a,bank,first_person_phase_trace,first_person_phase_cpu);
        } else run_actual(0x168dedu,a,{},false,nullptr,nullptr,nullptr,nullptr,prepared);
        if(a.gp[0]>capacity)throw FormatError("Original FP draw count escapes its caller capacity");
        std::vector<SourceFirstPersonModelTu15> models;
        static_assert(sizeof(Transform)==0x34);
        for(unsigned n=0;n<a.gp[0];++n) {
            const auto p=output+n*stride,model=word(bank,p);
            if(model==0xffffffffu)throw FormatError("Original FP draw has no actual render model");
            const auto metadata=word(bank,word(bank,0x4f0414u)+(model&65535u)*16u+8u);
            const auto count=word(bank,metadata+0x48u);
            if(count>64)throw FormatError("Original FP model exceeds its64-node record");
            SourceFirstPersonModelTu15 result{model,word(bank,p+4u),word(bank,p+8u),{}};
            result.nodes.resize(count);
            const auto bytes=bank.view(p+0xcu,count*sizeof(Transform));
            std::memcpy(result.nodes.data(),bytes.data(),bytes.size());models.push_back(std::move(result));
        }
        return models;
    }
    SourcePlayerEquipmentTu15 player_equipment(std::uint32_t object) const {
        const auto body=object_body(object);
        const auto bytes=bank.view(body+0x210u,0x30u);
        const auto short_at=[&](unsigned at) {
            return std::uint16_t(std::to_integer<unsigned>(bytes[at])|
                (std::to_integer<unsigned>(bytes[at+1])<<8));
        };
        SourcePlayerEquipmentTu15 equipment;
        equipment.inventory_sequence=short_at(0);
        equipment.replicated_sequence=short_at(4);
        for(unsigned i=0;i<2;++i) {
            equipment.current[i]=std::bit_cast<std::int8_t>(std::to_integer<std::uint8_t>(bytes[2+i]));
            equipment.requested[i]=std::bit_cast<std::int8_t>(std::to_integer<std::uint8_t>(bytes[6+i]));
            equipment.grenades[i]=std::to_integer<std::uint8_t>(bytes[0x2eu+i]);
        }
        for(unsigned i=0;i<4;++i) {
            equipment.weapons[i]=word(bank,body+0x218u+i*4u);
            equipment.ready_ticks[i]=word(bank,body+0x228u+i*4u);
            equipment.definitions[i]=equipment.weapons[i]==0xffffffffu?0xffffffffu:
                word(bank,object_body(equipment.weapons[i]));
            if(equipment.weapons[i]!=0xffffffffu) {
                const auto weapon=object_body(equipment.weapons[i]);
                // Complete1046C0 consumes these unchanged runtime fields.
                equipment.shaders[i]={word(bank,weapon+0x12cu),word(bank,weapon+0x16cu),
                    std::bit_cast<float>(word(bank,weapon+0x184u)),std::bit_cast<float>(word(bank,weapon+0x180u))};
            }
        }
        return equipment;
    }
    SourcePlayerEquipmentTu15 initialize_player_equipment(std::uint32_t player,std::uint32_t object) {
        const auto owner=record(word(bank,0x4f54f4u),player);
        if(!session_configured || !owner || word(bank,owner+0x2cu)!=object)
            throw FormatError("TU1.5 equipment requires the bound source player and unit");
        const std::array args{object};call_actual(0xb1a70u,args);
        const std::array action{0x400u};auto a=frame(action);a.gp[0]=object;
        run_actual(0xb1c30u,a);
        a=frame({});a.gp[1]=object;run_actual(0x1613b0u,a);
        return player_equipment(object);
    }
    void deliver_command(std::uint32_t player,std::uint32_t object,
                         std::span<const std::byte,0x5c> command) {
        const auto owner=record(word(bank,0x4f54f4u),player);
        if(!session_configured || !owner || word(bank,owner+0x2cu)!=object)
            throw FormatError("TU1.5 command requires the player's actual current source unit");
        object_body(object);
        if(!source_player_command_valid(command))
            throw FormatError("Native TU1.5 delivered command fails the original validator");
        const auto slot=player&0xffffu;
        if(slot>=16u)throw FormatError("TU1.5 delivered player escapes the original command frame");
        // Native delivered-input boundary of14FEC0: +8 is the admitted
        // player mask and +C contains sixteen literal5C command records.
        constexpr std::uint32_t input=0x60028000u;
        bank.write(input+0xcu+slot*0x5cu,command);
        delivered_players|=1u<<slot;put(bank,input+8u,delivered_players);
    }
    SourceWeaponEffectPresentation request_weapon_effect(const WeaponEffectInput &input) {
        (void)object_body(input.weapon);
        // Complete108A70 owns selection106F90, refresh17DFF0 and attached
        // creation179610. In particular178FF3 calls17E460 for definition
        // bits3/4; lighting colors are never inferred from the tag name.
        auto a=frame(std::array{input.previous_handle,input.a_bits,input.b_bits});
        a.gp[0]=input.effect;a.gp[1]=input.weapon;
        SourceWeaponEffectPresentation result;
        // Visibility may retire the original instance before the creator
        //returns. Retain only its actual completed color stores; this does
        //not replace allocation, visibility, or any original instruction.
        run_actual(0x108a70u,a,[&](const SourcePhysicsContactRecordStore &store) {
            const auto pc=store.instruction;
            const bool color_a=pc==0x17b0a3u || pc==0x17e484u || pc==0x17e4d2u || pc==0x17e58eu;
            const bool color_b=pc==0x17b0a9u || pc==0x17e48du || pc==0x17e4dbu || pc==0x17e594u;
            if((!color_a && !color_b) || store.written.size()!=4)return;
            std::uint32_t value{};for(unsigned n=0;n<4;++n)value|=std::to_integer<std::uint32_t>(store.written[n])<<(n*8);
            (color_a?result.colors.a:result.colors.b)=value;result.colors_observed=true;
        });
        result.instance=a.gp[0];
        if(result.instance!=0xffffffffu) {
            const auto effect=record(word(bank,0x4f720cu),result.instance);
            if(!effect || word(bank,effect+4u)!=input.effect)
                throw FormatError("TU1.5 weapon effect lost its actual allocation");
            result.colors={word(bank,effect+0x104u),word(bank,effect+0x108u)};
            result.colors_observed=true;
        }
        return result;
    }
    void populate_weapon_targeting(std::uint32_t player,std::uint32_t object,
        std::span<std::byte,0x5c> command) {
        const auto owner=record(word(bank,0x4f54f4u),player);
        if(!owner || word(bank,owner+0x2cu)!=object)
            throw FormatError("TU1.5 targeting requires the player's current unit");
        (void)object_body(object);
        // Original1898A0 calls153BA0 directly into its command at+28.
        // Retain all12 bytes: action/index,full interaction object and the
        // independent melee target. Canonical items have no legacy pickup row.
        constexpr std::uint32_t prompt=0x60041000u,parameters_=0x60041100u,
            eye=0x60041200u,velocity=0x60041220u,look=0x60041240u,result=0x60041300u;
        call_actual(0x153ba0u,std::array{player,prompt});
        //1898D4 selects the94-byte per-user input record;189CF5 passes its
        //+6C directly to153BA0. Keep the same completed result in the native
        //producer's retained input,already bound by prepare_player_look.
        const auto retained=0x60070000u+(player&0xffffu)*0xa0u;
        if(word(bank,retained+0x94u)==player && word(bank,retained)==object)
            bank.write(retained+0x6cu,bank.view(prompt,12));
        const auto put_command=[&](unsigned at,std::uint32_t value) {
            for(unsigned n=0;n<4;++n)command[at+n]=std::byte(value>>(8*n));
        };
        put_command(0x28u,word(bank,prompt));
        put_command(0x2cu,word(bank,prompt+4u));
        put_command(0x30u,word(bank,prompt+8u));
        //1ADC90 produces the actual selected weapon's angle/range bank.
        //Native input supplies view direction;1582F0 supplies the actual
        //posed eye. No target, distance, hit or confidence is assigned.
        auto a=frame(std::array{0xffffffffu});a.gp[1]=object;a.gp[6]=parameters_;
        run_actual(0x1adc90u,a);if(!(a.gp[0]&255u))return;
        a=frame(std::array{eye,velocity});a.gp[0]=object;run_actual(0x1582f0u,a);
        const auto command_float=[&](unsigned at) {
            std::uint32_t bits{};for(unsigned n=0;n<4;++n)bits|=std::to_integer<std::uint32_t>(command[at+n])<<(8*n);
            return std::bit_cast<float>(bits);
        };
        const auto aim=direction(command_float(4),command_float(8));
        for(const auto &[at,v]:std::array<std::pair<unsigned,float>,3>{{{0,aim.x},{4,aim.y},{8,aim.z}}})
            put(bank,look+at,std::bit_cast<std::uint32_t>(v));
        a=frame({});a.gp[0]=object;run_actual(0xbcf70u,a);const auto root=a.gp[0];
        const auto team=std::int32_t(std::bit_cast<std::int8_t>(std::to_integer<std::uint8_t>(bank.view(owner+0xc0u,1)[0])));
        a=frame(std::array{parameters_,look,root,std::bit_cast<std::uint32_t>(team),result});a.gp[1]=eye;
        run_actual(0x1adf60u,a);if(!(a.gp[0]&255u))return;
        // Literal1AD664..1AD7DD publishes these fields from the completed
        //query. The original constructor leaves the impact vector untouched.
        const auto primary=word(bank,result+0x4cu),secondary=word(bank,result+0x50u);
        put_command(0x50u,primary);put_command(0x54u,secondary);
        if(std::bit_cast<float>(primary)>0 || std::bit_cast<float>(secondary)>0 ||
            std::to_integer<unsigned>(bank.view(result+0x28u,1)[0])) {
            const auto target=word(bank,result);
            put_command(0x34u,target);put_command(0x38u,word(bank,result+4u));
            if(target!=0xffffffffu) {
                const auto pool=word(bank,0x4ecbd0u),headers=word(bank,pool+0x44u);
                const auto header=headers+(target&65535u)*12u;
                const auto type=std::to_integer<unsigned>(bank.view(header+3u,1)[0]);
                if(type<2u)put_command(0x3cu,word(bank,object_body(target)+0x13cu));
            }
        }
    }
    void populate_weapon_selection(std::uint32_t unit,std::span<std::byte,0x5c> command,bool switch_weapon) {
        const auto body=object_body(unit);
        // Literal1899A1..1899F5 refreshes the local sequence/request record
        // from actual unit+214, then calls complete D0390 with mode NONE.
        const auto selection=word(bank,body+0x214u);
        for(unsigned n=0;n<4;++n)command[0x1eu+n]=std::byte(selection>>(n*8));
        auto primary=std::bit_cast<std::int8_t>(std::uint8_t(selection>>16));
        if(primary==-1)primary=std::bit_cast<std::int8_t>(std::uint8_t(word(bank,body+0x212u,1)));
        const bool cycle=switch_weapon && word(bank,body+0x213u,1)==255u;
        if(cycle || primary==-1) {
            const auto selected=call_actual(0xd0390u,std::array{unit,0xffffffffu,
                std::uint32_t(std::int32_t(primary)),unsigned(cycle)});
            command[0x20u]=std::byte(selected);
        }
        auto forced=frame({});forced.gp[1]=unit;run_actual(0xd2330u,forced);
        if((forced.gp[0]&65535u)!=65535u && word(bank,body+0x212u,1)!=(forced.gp[0]&255u)) {
            command[0x20u]=std::byte(forced.gp[0]);command[0x21u]=std::byte{0xff};
        }
        //189A26..189A32 removes an identical other-hand request.
        if(command[0x20u]==command[0x21u] && command[0x20u]!=std::byte{0xff})command[0x21u]=std::byte{0xff};
    }
    VehicleWeaponHudStatus vehicle_weapon_hud(std::uint32_t unit) {
        (void)object_body(unit);
        VehicleWeaponHudStatus result;
        result.ownership=weapon_hud_ownership(bank,unit,SourcePhysicsContactImage::TitleUpdate15);
        if(result.ownership.vehicle_weapon==0xffffffffu)return result;
        result.definition=word(bank,object_body(result.ownership.vehicle_weapon));
        result.weapon=weapon_hud_state(result.ownership.vehicle_weapon);
        return result;
    }
    SourceWeaponHudState weapon_hud_state(std::uint32_t weapon) {
        (void)object_body(weapon);
        constexpr std::uint32_t output=0x60058000u,tag=output+0x38u;
        std::array<std::byte,0x3c> clear{};bank.write(output,clear);
        auto a=frame(std::array{tag});a.gp[0]=output;a.gp[1]=weapon;
        run_actual(0x13da89u,a);
        SourceWeaponHudState result;
        bank.read(output,std::as_writable_bytes(std::span(&result,1)));
        return result;
    }
    WeaponHudTarget weapon_hud_target(std::uint32_t weapon) {
        const auto body=object_body(weapon);WeaponHudTarget result;
        const auto definition=cache_owner.query_tag({.handle=TagHandle{word(bank,body)},.require_address=true});
        if(!definition)throw FormatError("HUD weapon lost its resident definition");
        const auto definition_address=runtime_tag_address(*definition);
        if(!word(bank,definition_address+0x2c8u) ||
            word(bank,word(bank,definition_address+0x2ccu)+6u,2)!=5u ||
            std::bit_cast<std::int16_t>(std::uint16_t(word(bank,body+0x22cu,2)))<=0)return result;
        const auto mode=word(bank,body+0x20cu,1),target=word(bank,body+0x194u);
        if(target==0xffffffffu)return result;
        std::uint32_t other{};
        try {other=object_body(target);}catch(const FormatError &) {return result;}
        if(mode==0u) {
            //Complete10A410: recent retained target, valid full datum. Tick
            //subtraction and comparison are signed source DWORD operations.
            const auto clock=word(bank,0x51df54u);
            const auto elapsed=std::bit_cast<std::int32_t>(word(bank,clock+8u)-word(bank,body+0x24cu));
            const auto rate=std::bit_cast<std::int16_t>(std::uint16_t(word(bank,clock+2u,2)));
            result.acquired=elapsed<rate;
        } else if(mode==5u || mode==6u) {
            const auto region=std::bit_cast<std::int8_t>(std::uint8_t(word(bank,body+0x177u,1)));
            if(region<0)return result;
            const auto tag=cache_owner.query_tag({.handle=TagHandle{word(bank,other)},.require_address=true});
            if(!tag)throw FormatError("HUD lock target lost its definition");
            const auto model=word(bank,runtime_tag_address(*tag)+0x38u);
            if(model==0xffffffffu)return result;
            const auto model_tag=cache_owner.query_tag({.handle=TagHandle{model},.require_address=true});
            if(!model_tag)throw FormatError("HUD lock target lost its model");
            const auto model_address=runtime_tag_address(*model_tag);
            if(region>=std::bit_cast<std::int32_t>(word(bank,model_address+0x68u)))return result;
            const auto marker=word(bank,word(bank,model_address+0x6cu)+std::uint32_t(region)*0x1cu);
            constexpr std::uint32_t output=0x60057000u;
            auto a=frame(std::array{target,marker,1u});a.gp[1]=0;a.gp[3]=output;
            Execution execution(*this);
        SourceObjectAttachmentBindingTu15 attachment_events(bank,[this](const auto &event){model_attachments[event.child]=event;});
            source_run_damage_delivery_runtime(bank,0xb9c20u,a,image,fp,services());
            if((a.gp[0]&65535u)==1u)result.position=Vec3{
                std::bit_cast<float>(word(bank,output+0x60u)),std::bit_cast<float>(word(bank,output+0x64u)),
                std::bit_cast<float>(word(bank,output+0x68u))};
        }
        return result;
    }
    std::uint32_t weapon_hud_target_flags(std::uint32_t unit) {
        const auto body=object_body(unit);
        constexpr std::uint32_t output=0x6005a000u;
        std::array<std::byte,0xf8> clear{};bank.write(output,clear);
        //The actual primary/secondary HUD status layout consumed by complete
        //13DC44.13DA89 owns charging/target status; no trigger-mode substitute
        //or native hit/region classification reaches the original mask owner.
        for(unsigned hand=0;hand<2;++hand) {
            const auto slot=std::bit_cast<std::int8_t>(std::uint8_t(word(bank,body+0x212u+hand,1)));
            if(slot< -1 || slot>=4)throw FormatError("HUD target hand escapes source inventory");
            const auto weapon=slot==-1?0xffffffffu:word(bank,body+0x218u+unsigned(slot)*4u);
            put(bank,output+0xcu+hand*4u,weapon);
            if(weapon!=0xffffffffu) {
                const auto state=weapon_hud_state(weapon);
                bank.write(output+0x88u+hand*0x38u,std::as_bytes(std::span(&state,1)));
            }
        }
        auto a=frame({});a.gp[0]=unit;a.gp[3]=output;run_actual(0x13dc44u,a);
        return word(bank,output+0x4cu);
    }
    // 16C620 resolved the map, scenery and objects. Its cluster lists
    // contain only map-authored instances. Add the installed collision-only
    // instances using the same output layout as 16C234 and 16B9A5.
    bool trace_forge(std::uint32_t start,std::uint32_t displacement,std::uint32_t result) {
        const auto scalar=[&](std::uint32_t p){return std::bit_cast<float>(word(bank,p));};
        const auto vector=[&](std::uint32_t p){return Vec3{scalar(p),scalar(p+4u),scalar(p+8u)};};
        const auto origin=vector(start),delta=vector(displacement);
        const auto distance=length(delta);
        if(!std::isfinite(distance) || !(distance>1e-8f))return false;
        const auto previous=scalar(result+4u);
        const auto hit=forge_solids->raycast(origin,delta,distance*previous);
        if(!hit)return false;
        const auto fraction=hit->distance/distance;
        if(!(fraction<previous))return false;
        const auto surface=forge_surfaces.hit(hit->triangle);
        const auto structure=word(bank,0x4ecc18u);
        // The installed collision surfaces all use partition zero.
        const auto material=word(bank,structure+12u)?word(bank,structure+16u)+8u:0x48a0b0u;
        const auto store=[&](unsigned offset,float value){put(bank,result+offset,std::bit_cast<std::uint32_t>(value));};
        put(bank,result,3u);
        store(4,fraction);
        store(8,hit->position.x);store(12,hit->position.y);store(16,hit->position.z);
        // Keep the start location, recompute the end location in the map
        // BSP so the game's impact effects belong to the correct cluster.
        NativeTu15PhysicsFrameFp arithmetic;
        native_tu15_constraint_effect_location(bank,result+8u,result+28u,arithmetic);
        put(bank,result+36u,word(bank,material,2));
        store(40,hit->normal.x);store(44,hit->normal.y);store(48,hit->normal.z);
        store(52,dot(hit->normal,hit->position));
        put(bank,result+56u,0xffffffffu);
        put(bank,result+60u,surface.instance);
        put(bank,result+64u,0xffffffffu); // Clear a farther object contact.
        put(bank,result+76u,0xffffffffu); // No local BSP leaf.
        put(bank,result+80u,surface.surface);
        put(bank,result+84u,surface.plane|(hit->backface?0xffff8000u:0u));
        put(bank,result+88u,0x0000ff00u); // Flags, breakable surface, material partition.
        return true;
    }
    std::uint32_t particle_ray_query(std::uint32_t flags,std::uint32_t origin,
                                     std::uint32_t displacement,std::uint32_t result) {
#ifdef HALO2_NATIVE_FRAME_TICK
        require_executor();
        if(!native_frame_particle_root::reference() && !body_pose_publication_active &&
           unobserved_render_context(0)) {
            auto abi=caller_abi();
            const native_collision_ray_detail::Arguments packet{abi.gp[4],flags,origin,displacement,
                                                                0xffffffffu,0xffffffffu,result};
            if(native_frame_particle_root::prepare(effect_frame_owner(),packet)) {
                run_actual(native_frame_particle_root::entry,abi,{},false,nullptr,nullptr,nullptr,&packet);
                return abi.gp[0];
            }
        }
#endif
        return call_actual(0x16c620u,std::array{flags,origin,displacement,0xffffffffu,0xffffffffu,result});
    }
    std::optional<ParticleCollisionHit> particle_collision(std::uint32_t flags,Vec3 origin,Vec3 delta) {
        constexpr std::uint32_t start_=0x60041400u,delta_=0x60041420u,result_=0x60041500u;
        for(const auto &[p,v]:std::array<std::pair<std::uint32_t,Vec3>,2>{{{start_,origin},{delta_,delta}}}) {
            put(bank,p,std::bit_cast<std::uint32_t>(v.x));put(bank,p+4u,std::bit_cast<std::uint32_t>(v.y));
            put(bank,p+8u,std::bit_cast<std::uint32_t>(v.z));
        }
        const auto hit=particle_ray_query(flags,start_,delta_,result_);
        if(!(hit&255u))return {};
        const auto scalar=[&](unsigned at){return std::bit_cast<float>(word(bank,result_+at));};
        const auto vector=[&](unsigned at){return Vec3{scalar(at),scalar(at+4),scalar(at+8)};};
        const auto type=word(bank,result_);
        // Original2C30A0,2C3199 and2C32E3 consume fraction+4, point+8
        //and plane+28. Both terrain1 and instanced terrain3 are structure.
        return ParticleCollisionHit{scalar(4),vector(8),vector(0x28),type==1u || type==3u,
            std::bit_cast<std::int16_t>(std::uint16_t(word(bank,result_+0x24u))),std::int32_t(type)};
    }
    void advance_effect_particles(float seconds,const SourceFirstPersonPhaseObserverTu15& observer) {
        if(!session_configured || !word(bank,0x52be48u) || !std::isfinite(seconds) || seconds<0)
            throw FormatError("TU1.5 particle frame requires a configured source world and finite frame delta");
        if(observer && (first_person_phase_active || weapon_effect_phase_callback_active))
            throw FormatError("TU1.5 particle observation cannot nest a source phase");
        const std::array args{std::bit_cast<std::uint32_t>(seconds)};
        auto a=frame(args);
        if(observer) {
            first_person_phase_trace.clear();first_person_phase_cpu.clear();
            observer(true,a,bank,{},{});first_person_phase_active=true;
        }
        try {run_actual(0x179df0u,a);}
        catch(...) {if(observer)first_person_phase_active=false;throw;}
        if(observer) {
            first_person_phase_active=false;
            observer(false,a,bank,first_person_phase_trace,first_person_phase_cpu);
        }
    }
    const std::uint32_t tick_owner_census_entry=[]{
        const auto* p=std::getenv("HALO2_TICK_OWNER_CENSUS");return p && *p?std::uint32_t(std::strtoul(p,nullptr,16)):0u;}();
    struct TickOwnerCensus {
        std::map<std::uint32_t,std::pair<std::uint64_t,std::uint32_t>> stores;std::uint64_t ticks{},total{};
    } tick_census;
    const std::uint32_t nested_owner_census_target=[]{
        const auto* p=std::getenv("HALO2_NESTED_OWNER_CENSUS");return p && *p?std::uint32_t(std::strtoul(p,nullptr,16)):0u;}();
    bool nested_census_active{};std::uint64_t nested_census_calls{},nested_census_ticks{};double nested_census_ns{};
    void tick_owner_census(const std::function<void()>& translated) {
        struct Observer {
            SourceRuntimeMemory& bank;TickOwnerCensus& census;
            Observer(SourceRuntimeMemory& b,TickOwnerCensus& c):bank(b),census(c) {
                source_runtime_register_write_observer(bank,this,[this](std::uint32_t address,std::size_t bytes) {
                    auto& e=census.stores[address];++e.first;e.second=std::max(e.second,std::uint32_t(bytes));++census.total;
                });
            }
            ~Observer(){source_runtime_unregister_write_observer(bank,this);}
        } observer{bank,tick_census};
        translated();
        static const unsigned every=[]{const auto* p=std::getenv("HALO2_CALL_CENSUS_EVERY");return p && *p?unsigned(std::strtoul(p,nullptr,10)):240u;}();
        if(++tick_census.ticks%every==0 && !nested_owner_census_target)report_tick_census();
    }
    void report_tick_census() {
        std::cerr<<"Tick owner census "<<std::hex<<(tick_owner_census_entry?tick_owner_census_entry:nested_owner_census_target)<<std::dec<<": calls="<<tick_census.ticks<<" stores="<<tick_census.total<<" ranges:";
        std::uint64_t first=0,end=0,hits=0;unsigned ranges=0;
        const auto flush=[&]{if(end){std::cerr<<" ["<<std::hex<<first<<","<<end<<")x"<<std::dec<<hits;++ranges;}};
        for(const auto& [address,e]:tick_census.stores) {
            if(end && address<=end){end=std::max(end,std::uint64_t(address)+e.second);hits+=e.first;continue;}
            flush();first=address;end=std::uint64_t(address)+e.second;hits=e.first;
        }
        flush();std::cerr<<" ("<<ranges<<" ranges)"<<'\n';
    }
    // Per-tick state digest of one translated tick owner's observable
    // write set (HALO2_TICK_OWNER_DIGEST=<hex entry>): the observer learns
    // every non-stack source range the owner stores to; after each call the
    // current bytes of all learned ranges are FNV-hashed. A native replica of
    // that owner must reproduce the identical per-tick digest sequence.
    // Physical-namespace stores are digested by their 4KiB page set.
    const std::uint32_t tick_owner_digest_entry=[]{
        const auto* p=std::getenv("HALO2_TICK_OWNER_DIGEST");return p && *p?std::uint32_t(std::strtoul(p,nullptr,16)):0u;}();
    struct TickOwnerDigest {
        std::map<std::uint32_t,std::uint32_t> ranges; // start → end (non-stack, non-physical)
        std::set<std::uint32_t> physical_pages;
        std::vector<std::uint64_t> digests;
        std::uint64_t ticks{};
    } tick_digest;
    void tick_owner_digest(const std::function<void()>& translated) {
        struct Observer {
            SourceRuntimeMemory& bank;TickOwnerDigest& d;
            Observer(SourceRuntimeMemory& b,TickOwnerDigest& x):bank(b),d(x) {
                source_runtime_register_write_observer(bank,this,[this](std::uint32_t address,std::size_t bytes) {
                    if(address>=0x600e0000u && address<0x60100000u)return;
                    if(address>=0x80000000u){d.physical_pages.insert(address&~4095u);return;}
                    const auto end=std::uint32_t(address+bytes);
                    auto it=d.ranges.lower_bound(address);
                    if(it!=d.ranges.begin() && std::prev(it)->second>=address)it=std::prev(it);
                    std::uint32_t first=address,last=end;
                    while(it!=d.ranges.end() && it->first<=last){first=std::min(first,it->first);last=std::max(last,it->second);it=d.ranges.erase(it);}
                    d.ranges.emplace(first,last);
                });
            }
            ~Observer(){source_runtime_unregister_write_observer(bank,this);}
        } observer{bank,tick_digest};
        translated();
        std::uint64_t h=1469598103934665603ull;
        const auto mix=[&](std::uint32_t first,std::size_t size) {
            for(auto byte:bank.view(first,size))h=(h^std::to_integer<std::uint8_t>(byte))*1099511628211ull;
        };
        for(const auto& [first,last]:tick_digest.ranges)mix(first,last-first);
        for(const auto page:tick_digest.physical_pages)
            try{mix(page,4096);}catch(const std::exception&){h=(h^0xdeadu)*1099511628211ull;}
        tick_digest.digests.push_back(h);
        if(++tick_digest.ticks%240)return;
        std::uint64_t sequence=1469598103934665603ull;
        for(auto x:tick_digest.digests)for(unsigned b=0;b<8;++b)sequence=(sequence^((x>>(b*8))&255u))*1099511628211ull;
        std::cerr<<"Tick owner digest "<<std::hex<<tick_owner_digest_entry<<": ticks="<<std::dec<<tick_digest.ticks<<
            " ranges="<<tick_digest.ranges.size()<<" physical_pages="<<tick_digest.physical_pages.size()<<
            " sequence="<<std::hex<<sequence<<" last="<<tick_digest.digests.back()<<std::dec<<'\n';
    }
    NativeCustomMechanicsFrameStats native_custom_frames;
    void step_custom_mechanics() {
        source_execution_untracked(bank,0x15eba0u);Execution execution(*this);
        NativeTu15PhysicsFrameFp numerical{fp.x87_control_word,0,fp.mxcsr};
        const auto invoke=[&](std::uint32_t owner,auto& abi,NativeTu15PhysicsFrameFp& active) {
            abi.x87_status=active.status;
            abi.floating_point=SourcePhysicsFactoryFloatingPoint{active.control_word,active.mxcsr};
            const auto completed=[&] {
                active={abi.floating_point->x87_control_word,abi.x87_status,abi.floating_point->mxcsr};
            };
            try {run_actual(owner,abi);}catch(...) {completed();throw;}
            completed();
            if(abi.x87_depth || abi.active_mmx)
                throw FormatError("Custom shared mechanics child left an unbalanced numerical context");
        };
        NativeCustomMechanicsFrameServices actions;
        actions.shared=[&](auto owner,std::uint32_t argument,auto& active) {
            const auto entry=std::uint32_t(owner);
            if(owner==NativeCustomMechanicsSharedOwner::netgame_rows_15d890) {
                auto abi=frame(std::array{argument});invoke(entry,abi,active);return;
            }
            auto abi=frame({});
            if(owner==NativeCustomMechanicsSharedOwner::team_lifetime_15e4b0)abi.gp[7]=argument;
            if(owner==NativeCustomMechanicsSharedOwner::teleporters_1a6830 && multiplayer_teleporter_observer) {
                // This typed parent keeps its locals in C++. There is no
                // active original caller stack to protect after RET; the
                // standalone child's completed ESP is above the entry frame.
                const auto events=capture_teleporters([&]{invoke(entry,abi,active);return 0u;},true,true);
                SourceExecutionObserverScope read_only(bank);multiplayer_teleporter_observer(events);
            }else invoke(entry,abi,active);
        };
        actions.player=[&](auto owner,std::uint32_t player,auto& active) {
            const auto entry=std::uint32_t(owner);
            if(owner==NativeCustomMechanicsPlayerOwner::lifecycle_15e540) {
                auto abi=frame(std::array{player});invoke(entry,abi,active);return;
            }
            auto abi=frame({});
            if(owner==NativeCustomMechanicsPlayerOwner::camouflage_15dc90)abi.gp[6]=player;
            else abi.gp[0]=player;
            invoke(entry,abi,active);
        };
        actions.roster_mask=[&](const NativeCustomRosterMaskRequest& input) {
            const auto engine=word(bank,0x4f63b8u);
            if(input.address!=engine+0xc10u ||
                !((input.instruction==0x15ecd0u && input.width==2u && input.and_bits==0xffffu && input.or_bits==1u) ||
                  (input.instruction==0x15ecd9u && input.width==1u && input.and_bits==0xfeu && input.or_bits==0u)))
                throw FormatError("Custom roster mask requires its exact native storage operand");
            // The writable owner admits the entire operand before DATA is
            // read. One committed view owns both sides of the native RMW.
            auto bytes=bank.mutable_view(input.address,input.width);
            NativeTu15RetainedCounterUpdate result;
            std::copy(bytes.begin(),bytes.end(),result.before.begin());
            std::uint32_t value{};
            for(unsigned n=0;n<input.width;++n)value|=std::to_integer<std::uint32_t>(bytes[n])<<(8u*n);
            value=(value&input.and_bits)|input.or_bits;
            for(unsigned n=0;n<input.width;++n)result.written[n]=bytes[n]=std::byte(value>>(8u*n));
            return result;
        };
        actions.phase=[&](auto phase,auto& active) {
            if(phase==NativeCustomMechanicsPhase::player_status_completed)capture_player_status_bank({});
            else capture_gameplay_fade_frame(SourcePhysicsFactoryFloatingPoint{active.control_word,active.mxcsr});
        };
        SourcePhysicsContactRecordObserver observed;
        if(physics_store_observer)observed=[this](const auto& store) {
            last_instruction=store.instruction;physics_store_observer(store);
        };
        native_custom_mechanics_frame_tu15(bank,numerical,0,actions,observed,&native_custom_frames);
    }
    void step_objects(SourceEngineFrameOwnerTu15 engine_owner) {
        if(engine_owner!=SourceEngineFrameOwnerTu15::World && engine_owner!=SourceEngineFrameOwnerTu15::MatchAdapter &&
           engine_owner!=SourceEngineFrameOwnerTu15::CustomRules)
            throw FormatError("TU1.5 world tick requires one engine frame owner");
        main_receipts.retire();
        if(!session_configured || !word(bank,0x52be48u))
            throw FormatError("TU1.5 object tick requires the configured source world");
        // Native source consumers request textures during game ticks. Run the
        // complete original cache lock/load/scale owner at this boundary;
        // its ten-request counter must not accumulate across all game ticks.
        // This is native scheduling, not the complete Xbox render scheduler.
        if(auto display=display_texture_schedule.lock())
            display->capture(bank,[&]{call_actual(0x12f110u);});
        else call_actual(0x12f110u);
        // Original13AAFF applies the complete player/input/action scheduler
        // before PVS and the object/world phases. Its1500C0..1501A8 path
        // produces the player clusters consumed by13B6F0 itself.
        const std::array commands{0x60028000u};call_actual(0x14fec0u,commands);
        delivered_players=0;put(bank,0x60028008u,0);
        // Literal13AB0D owns AI decisions and the actual NPC unit-control
        // producer before PVS/object physics. Its own source AI-enabled byte
        // admits campaign work and returns immediately for an inactive bank.
        call_actual(0x1d0670u);
        // Literal13AB1C runs the selected engine before PVS/object updates.
        // Custom modes replace rule policy while retaining the same shared
        // native mechanics and genuine lifecycle children.
        if(engine_owner==SourceEngineFrameOwnerTu15::World)call_actual(0x15eba0u);
        else if(engine_owner==SourceEngineFrameOwnerTu15::CustomRules)step_custom_mechanics();
        for(auto entry:{0x13b6f0u,0xb8f40u,0x1cc8d0u,0xb9090u,0xb9180u}) {
            // Store census of one translated tick owner (HALO2_TICK_OWNER_CENSUS=
            // <hex entry>): the write set a native kernel must reproduce.
            const auto advance=[&] {
                if(entry==0x1cc8d0u)step_native_physics_frame();
                else if(forge_solids && entry!=0x13b6f0u) {
                    // Projectile updates can resolve an earlier contact's
                    // instance and plane again (FCF5F). Keep the collision
                    // tables bound for the complete object phase, outside
                    // PVS and first-person resource prediction.
                    ForgePhysics::Binding placed_geometry(forge_surfaces,bank);
                    call_actual(entry);
                }
                else call_actual(entry);
            };
            if(tick_owner_census_entry==entry)tick_owner_census(advance);
            else if(tick_owner_digest_entry==entry)tick_owner_digest(advance);
            else advance();
        }
        if(nested_owner_census_target && ++nested_census_ticks%240==0 && nested_census_calls) {
            std::cerr<<"Nested owner census "<<std::hex<<nested_owner_census_target<<std::dec<<": ticks="<<nested_census_ticks<<
                " calls="<<nested_census_calls<<" mean_us="<<nested_census_ns/nested_census_calls/1000.0<<
                " per_tick_us="<<nested_census_ns/nested_census_ticks/1000.0<<'\n';
            report_tick_census();
        }
        // Literal13AB49 advances source effect owners after object retirement.
        // Native presentation/audio remain separate consumers of completed
        // source requests; source instance lifetime and RNG cannot be skipped.
        call_actual(0x179cd0u);
        // Original13AB4E updates every native light, including sleeping
        // owners, after effects and before later player/render phases.
        light_tick();
        // Literal13AB53/13AB58 finalize engine state, then advance later
        // player actions after effects/lights and before first-person work.
        if(engine_owner==SourceEngineFrameOwnerTu15::World) {
            call_actual(0x15f450u);call_actual(0x1503d0u);
            // Literal13AB67 owns the game-over countdown and fade request.
            call_actual(0x13b990u);
        } else if(engine_owner==SourceEngineFrameOwnerTu15::CustomRules)
            call_actual(0x1503d0u); // Shared original13AB58 player actions/powerup timers.
        // Engine birth follows this tick's command delivery. Construct only
        // missing current-unit inputs before private FP publication; do not
        // invent a command, a look delta or another gameplay/animation tick.
        if(SourceFirstPersonActionObserverTu15::phase_bound(bank))prepare_player_look_births();
        // Literal13AB80 observes actual local players and advances their
        // original FP managers/poses, before13ABD3 increments the clock.
        if(!first_person_phase_observer)call_actual(0x168ca1u);
        else {
            auto a=frame({});first_person_phase_trace.clear();first_person_phase_cpu.clear();
            first_person_phase_observer(true,a,bank,{},{});
            first_person_phase_active=true;
            try {run_actual(0x168ca1u,a);}catch(...) {first_person_phase_active=false;throw;}
            first_person_phase_active=false;
            first_person_phase_observer(false,a,bank,first_person_phase_trace,first_person_phase_cpu);
        }
        if(SourceFirstPersonActionObserverTu15::phase_bound(bank)) {
            const auto producer_caller=frame({});
            SourceFirstPersonActionObserverTu15::phase(bank,producer_caller,services());
        }
        // Literal13AB85 advances the actual local flash/rumble/camera slots
        // after first-person requests and before the director/clock owners.
        call_actual(0x156480u);
        // Literal13AB94..13ABBB follows the FP/feedback phases and precedes
        //13ABD3's admitted game-clock increment. Keep the director timer and
        //FOV elapsed input on this same source timeline.
        source_campaign_camera_game_tick_tu15(bank);
        const auto clock=word(bank,0x51df54u);
        if(!clock)throw FormatError("TU1.5 frame has no source clock owner");
        // Literal13ABD3..13ABD8 follows these phases in the original frame.
        put(bank,clock+8u,word(bank,clock+8u)+1u);
    }
    void initialize_map() {
        if(word(bank,0x52be48u))throw FormatError("TU1.5 physics world is already constructed");
        detail::release_native_startup_code_pages();
        call_actual(0x1e7760u); // Actual row18 new-map team relationship reset.
        for(auto entry:{0x37f110u,0x37f130u,0x37f150u,0x37f1e0u,0x37f240u,
            0x37fc70u,0x37fc90u,0x37fcb0u})call(entry);
        call_actual(0xb8a00u);
        call(0x1c5ff0u);
        if(!word(bank,0x52be48u))throw FormatError("TU1.5 new-map world was not published");
        call_actual(0xb8be0u);
        call_actual(0x10fa90u); // Literal44B2EC row29 activates/resets all32 shader-function slots.
        call_actual(0x1eed30u); // Literal44B1CC resets that cache for the new map.
        call_actual(0x229420u); // Literal44B598 resets feedback slots and original gains.
        call_actual(0x1563e0u); // Literal44B5BC new-map local player effect reset.
        call_actual(0x157eb0u); // Literal44B3C4 original director new-map reset.
        //157EB0 initializes the real four140-byte director records. Preserve
        // the first default for locally owned numeric camera initialization;
        // a later received bank must not provide a new dispatcher selector.
        bank.read(0x4f5514u,std::as_writable_bytes(std::span(original_camera_seed.controller_)));
        original_camera_seed.available_=(original_camera_seed.controller_[0]&255u)==1u;
        call_actual(0x22c480u); // Literal44B574 resets that frame state through its real owner.
        call_actual(native_campaign_bsp_object_state_tu15::reset); // Actual row57 resets the object BSP ordinal.
        detail::release_native_startup_code_pages();
    }
    void retire_campaign_bsp_resources() {
        // 11E9AB -> 1256E0 retires the outgoing BSP's cache records before
        // 1255C0 loads new bytes. On re-entry the same section addresses can
        // be reused, so an old 130DA0 callback must never reach a new header.
        // The native renderer owns its submitted Vulkan allocations. The
        // 130C60 rows below own CPU geometry cache backing only.
        constexpr auto none=0xffffffffu;
        const auto tags=word(bank,0x4f0414u);
        const auto inflight=word(bank,0x4f2d5cu),registered=word(bank,0x4f2d60u);
        const auto store=[&](auto pc,auto address,auto bytes,auto value) {
            last_instruction=pc;
            physics_step_detail::w(bank,physics_store_observer,pc,address,bytes,value);
        };
        const auto retire_tag=[&](std::uint32_t tag,std::uint32_t clear_site) {
            if(inflight && word(bank,inflight+0x29u,1)) {
                const auto retire_registrations=[&](const auto& matches) {
                    for(auto slot=native_tu15_data_array_next(bank,registered,0);slot!=none;
                        slot=native_tu15_data_array_next(bank,registered,std::int32_t(slot)+1)) {
                        const auto row=word(bank,registered+0x44u)+slot*word(bank,registered+0x24u);
                        if(!matches(word(bank,row+4u)))continue;
                        const auto datum=(word(bank,row,2)<<16u)|slot;
                        if(physics_store_observer) {
                            auto a=frame({});a.gp[0]=datum;a.gp[2]=registered;
                            native_tu15_data_array_delete_abi(bank,a,physics_store_observer);
                        } else native_tu15_data_array_delete(bank,registered,datum);
                    }
                };
                for(auto slot=native_tu15_data_array_next(bank,inflight,0);slot!=none;
                    slot=native_tu15_data_array_next(bank,inflight,std::int32_t(slot)+1)) {
                    const auto row=word(bank,inflight+0x44u)+slot*word(bank,inflight+0x24u);
                    const auto header=word(bank,row+8u);
                    if(word(bank,header+0x18u)!=tag)continue;
                    if(word(bank,header+0x1fu,1)&4u)
                        retire_registrations([header](auto owner){return owner==header;});
                    store(0x130949u,header+0x1fu,1,word(bank,header+0x1fu,1)&~4u);
                    const auto token=word(bank,header+0x20u);
                    if(token==none)continue;
                    auto a=frame({});a.gp[3]=token;a.gp[7]=word(bank,0x4f2d6cu);
                    run_actual(0x140310u,a);
                    store(0x130960u,header+0x20u,4,none);
                    store(0x130967u,header+0x1eu,1,0u);
                }
                retire_registrations([&](auto owner){return word(bank,owner+0x18u)==tag;});
            }
            store(clear_site,tags+(tag&0xffffu)*16u+8u,4,0u);
        };
        retire_tag(bsp.bsp,0x1256fbu);
        if(bsp.lightmap!=none)retire_tag(bsp.lightmap,0x12571au);
        store(0x12571eu,0x556d94u,4,0u);
    }
    static void bind_campaign_bsp_queue_storage(SourceRuntimeMemory &memory) {
        constexpr auto active=0x556e03u,target=0x556e08u;
        // Both cells are loader-zeroed in the pinned TU1.5 image. The XBE
        // image and local-input owner may already supply a containing bank.
        if(memory.find_unowned_range(active,active+1u,1,1))
            memory.mount(active,std::array<std::byte,1>{},SourceRuntimeMemory::Access::ReadWrite,
                "native TU1.5 campaign BSP request flag");
        else memory.validate_mutable_view(active,1);
        if(memory.find_unowned_range(target,target+2u,2,1)) {
            if(word(memory,active,1))
                throw FormatError("Active native campaign BSP request lacks its retained target");
            memory.mount(target,std::array<std::byte,2>{},SourceRuntimeMemory::Access::ReadWrite,
                "native TU1.5 campaign BSP request target");
        } else memory.validate_mutable_view(target,2);
    }
    void switch_campaign_bsp(std::size_t selected) {
        const auto game=word(bank,0x4f3218u);
        if(!session_configured || word(bank,game+8u)!=1u)
            throw FormatError("Source BSP transition requires its actual campaign session");
        if(selected==bsp.index)return;
        auto next=cache_bsp_image(selected);
        //13A886 unloads in descending subsystem order;13A860 loads in
        //ascending order. These are the original callbacks of this native
        //world's constructed gameplay systems. Rendering has its own owner.
        for(auto at=campaign_bsp_callbacks_tu15.rbegin();at!=campaign_bsp_callbacks_tu15.rend();++at) {
            if(at->unload==0x2190e0u)
                update_native_bsp_object_associations(NativeTu15BspObjectAssociationPhase::unload);
            else if(at->unload && at->unload!=0x31d400u)call_actual(at->unload);
        }
        retire_campaign_bsp_resources();
        SourcePhysicsContactRecordObserver observed;
        if(physics_store_observer)observed=[this](const auto &event) {
            last_instruction=event.instruction;
            physics_store_observer(event);
        };
        native_campaign_stage_bsp_resources_tu15(bank,std::uint16_t(selected),observed);
        bsp=std::move(next);
        if(!load_selected_cache_bsp()) {
            native_campaign_reject_bsp_resources_tu15(bank,observed);
            throw CampaignBspResourceRejectedTu15(std::uint16_t(selected));
        }
        auto a=frame({});a.gp[0]=bsp.bsp;run_actual(0x171120u,a);
        source_bind_runtime_cache_bsp_tu15(bank,bsp,SourceRuntimeCacheBspBinding::staged);
        native_campaign_bsp_reset_visibility_tu15(bank);
        NativeTu15PhysicsFrameFp relocation_fp{fp.x87_control_word,0,fp.mxcsr};
        const NativeCampaignBspPlayerRelocationTu15 relocation{relocation_fp,
            [this,&relocation_fp](std::uint32_t object,const auto &point) {
                place_object_position(object,point,&relocation_fp);
            }};
        for(const auto &entry:campaign_bsp_callbacks_tu15) {
            if(entry.row==60u)native_campaign_bsp_reset_players_tu15(bank,observed,&relocation);
            else if(entry.load==0x2190c0u)
                update_native_bsp_object_associations(NativeTu15BspObjectAssociationPhase::load);
            else if(entry.load && entry.load!=0x31d400u)call_actual(entry.load);
        }
        rendered_model_nodes.clear();
    }
    std::uint32_t create_biped(std::uint32_t definition,const Vec3&position,const Vec3&forward,std::uint32_t player) {
        if(!session_configured)throw FormatError("TU1.5 object birth requires its actual native session options");
        const auto tag=bipeds.find(definition);
        if(tag==bipeds.end())throw FormatError("TU1.5 biped birth requires its actual cache definition");
        constexpr std::uint32_t request=0x60010000u;
        const std::array args{definition,0xffffffffu,0u};
        auto a=frame(args);a.gp[6]=request;
        source_run_physics_live_support_tu15(bank,0xb9960u,a,fp,services());
        for(const auto&[at,v]:std::array<std::pair<unsigned,Vec3>,2>{{{0x1c,position},{0x28,forward}}}) {
            put(bank,request+at,std::bit_cast<std::uint32_t>(v.x));
            put(bank,request+at+4,std::bit_cast<std::uint32_t>(v.y));
            put(bank,request+at+8,std::bit_cast<std::uint32_t>(v.z));
        }
        if(player!=0xffffffffu) {
            const auto owner=record(word(bank,0x4f54f4u),player);
            if(!owner)throw FormatError("TU1.5 player birth requires its live full source identity");
            // Original151FEC..15201F supplies these inputs before B9B70:
            // request+5C is the player, +64 its sign-extended team, +A8
            // the retained configuration value at player+89.
            put(bank,request+0x5cu,player);
            const auto team=std::int32_t(std::bit_cast<std::int8_t>(
                std::to_integer<std::uint8_t>(bank.view(owner+0xc0u,1)[0])));
            put(bank,request+0x64u,std::bit_cast<std::uint32_t>(team));
            put(bank,request+0xa8u,word(bank,owner+0x89u));
        }
        const std::array birth_args{request};return call_actual(0xb9b70u,birth_args);
    }
    // Native B9960 (placement request for an unowned object without a
    // location). Stores reach the live bank in original order; an installed
    // physics store observer sees each one, attributed to B9960.
    void new_placement_request(std::uint32_t request,std::uint32_t definition) {
        struct Observed final:SourcePhysicsContactMemory {
            SourcePhysicsContactMemory& world;const SourcePhysicsContactRecordObserver& observe;
            Observed(SourcePhysicsContactMemory& w,const SourcePhysicsContactRecordObserver& o):world(w),observe(o){}
            void read(std::uint32_t at,std::span<std::byte> out)const override{world.read(at,out);}
            void write(std::uint32_t at,std::span<const std::byte> in)override{
                SourcePhysicsContactRecordStore store{0xb9960u,at,std::vector<std::byte>(in.size()),{in.begin(),in.end()}};
                world.read(at,store.before);world.write(at,in);observe(store);
            }
        };
        if(physics_store_observer) {
            Observed observed(bank,physics_store_observer);
            native_object_factory_tu15::placement_data_new(observed,request,definition,0xffffffffu,0);
        } else native_object_factory_tu15::placement_data_new(bank,request,definition,0xffffffffu,0);
    }
    std::uint32_t equip_weapon(std::uint32_t unit,std::uint32_t definition) {
        (void)object_body(unit);
        const auto tag=cache_owner.query_tag({.handle=TagHandle{definition},.group=tag_groups::weapon,.require_address=true});
        if(!tag)throw FormatError("Source equipment input requires a resident weapon definition");
        call_actual(0xcf4d0u,std::array{unit});
        constexpr std::uint32_t request=0x60010000u;
        new_placement_request(request,definition);
        // Literal1A8CAB sets request+C to zero before original object birth.
        put(bank,request+0xcu,0u);
        const auto weapon=call_actual(0xb9b70u,std::array{request});
        if(weapon==0xffffffffu)return weapon;
        call_actual(0xcf5a0u,std::array{unit,weapon,1u});
        const auto inventory=player_equipment(unit);
        return std::find(inventory.weapons.begin(),inventory.weapons.end(),weapon)!=inventory.weapons.end()?weapon:0xffffffffu;
    }
    SourcePlayerEquipmentTu15 apply_equipment_profile(std::uint32_t unit,
        const SourceUnitEquipmentProfileInputTu15& input) {
        if(!session_configured || !std::isfinite(input.health_damage) || !std::isfinite(input.shield_damage) ||
            input.grenades[0]>4u || input.grenades[1]>4u)
            throw FormatError("Equipment profile requires its source session, finite scalars and grenade counts0..4");
        const auto body=object_body(unit); // Validate full generation before any loadout mutation.
        if((word(bank,body+0xaau)&255u)>1u)
            throw FormatError("Equipment profile requires a live source unit body");
        for(const auto& weapon:input.weapons) {
            if(weapon.definition==0xffffffffu)continue;
            if(weapon.rounds_loaded<0 || weapon.rounds_total<weapon.rounds_loaded ||
                !cache_owner.query_tag({.handle=TagHandle{weapon.definition},.group=tag_groups::weapon,.require_address=true}))
                throw FormatError("Equipment profile requires resident weapon definitions and declared loaded/total ammo inputs");
        }
        // Declared content is ordinary INPUT, never an immutable scenario-row
        // edit. This bank is disjoint from public scalar/position requests.
        constexpr std::uint32_t request=0x60060100u;
        const auto bytes=source_unit_equipment_profile_bytes_tu15(input);
        bank.write(request,bytes);
        struct DeclaredProfile final:NativeTu15UnitEquipmentProfileInput {
            explicit DeclaredProfile(std::uint32_t at):address(at){}
            bool selected()const override{return true;}
            std::uint32_t data()const override{return address;}
            std::uint32_t address;
        } profile(request);
        SourcePhysicsContactRecordObserver observed;
        if(physics_store_observer)observed=[this](const auto& store){
            last_instruction=store.instruction;physics_store_observer(store);
        };
        const auto invoke=[&](auto owner,auto& abi,NativeTu15PhysicsFrameFp& arithmetic) {
            abi.x87_status=arithmetic.status;
            abi.floating_point=SourcePhysicsFactoryFloatingPoint{arithmetic.control_word,arithmetic.mxcsr};
            try{run_actual(owner,abi,observed,true);}
            catch(...){arithmetic={abi.floating_point->x87_control_word,abi.x87_status,abi.floating_point->mxcsr};throw;}
            arithmetic={abi.floating_point->x87_control_word,abi.x87_status,abi.floating_point->mxcsr};
        };
        NativeTu15UnitEquipmentProfileServices actions;
        actions.clear=[&](auto object,auto& arithmetic){
            auto abi=frame(std::array{object});invoke(0xcf4d0u,abi,arithmetic);
        };
        actions.create=[&](auto object,auto weapon_input,bool garbage,auto& arithmetic){
            auto abi=frame(std::array{object,std::uint32_t(garbage)});abi.gp[3]=weapon_input;
            // Real CF240 owns B9960/B9B70 and106A50. Its request+C is not
            // overwritten with the different1A8CAB runtime-item caller input.
            invoke(0xcf240u,abi,arithmetic);return abi.gp[0];
        };
        actions.carry=[&](auto object,auto weapon,auto& arithmetic){
            auto abi=frame(std::array{object,weapon,1u});invoke(0xcf5a0u,abi,arithmetic);return (abi.gp[0]&255u)!=0;
        };
        actions.retire=[&](auto weapon,auto& arithmetic){
            auto abi=frame(std::array{weapon});invoke(0xba570u,abi,arithmetic);
        };
        NativeTu15PhysicsFrameFp arithmetic{fp.x87_control_word,0,fp.mxcsr};
        native_tu15_apply_unit_equipment_profile(bank,unit,profile,true,input.mark_garbage,
            arithmetic,actions,observed,&native_unit_equipment_profiles);
        return player_equipment(unit);
    }
    void set_unit_maximum_vitality(std::uint32_t unit,std::optional<float> health,
                                  std::optional<float> shield) {
        if(!session_configured || (health&&!std::isfinite(*health)) || (shield&&!std::isfinite(*shield)))
            throw FormatError("Unit maximum vitality input requires its configured source world and finite scalars");
        if(unit==0xffffffffu)return;
        const auto body=object_body(unit); // Full source generation must still be alive.
        if((word(bank,body+0xaau)&255u)>1u)
            throw FormatError("Unit maximum vitality input requires a live source unit body");
        constexpr std::uint32_t request=0x60060020u;
        if(health)put(bank,request,std::bit_cast<std::uint32_t>(*health));
        if(shield)put(bank,request+4u,std::bit_cast<std::uint32_t>(*shield));
        SourcePhysicsContactRecordObserver observed;
        if(physics_store_observer)observed=[this](const auto& store){
            last_instruction=store.instruction;physics_store_observer(store);
        };
        NativeTu15PhysicsFrameFp numerical{fp.x87_control_word,0,fp.mxcsr};
        native_tu15_set_live_unit_maximum_vitality(bank,unit,
            {health?request:0u,shield?request+4u:0u},numerical,observed,&native_unit_maximum_vitality_inputs);
    }
    std::uint32_t create_weapon(std::uint32_t definition,Vec3 position) {
        if(!session_configured || !std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z))
            throw FormatError("Runtime weapon input requires its configured source world and finite point");
        const auto tag=cache_owner.query_tag({.handle=TagHandle{definition},.group=tag_groups::weapon,.require_address=true});
        if(!tag)throw FormatError("Runtime weapon input requires a resident weapon definition");
        constexpr std::uint32_t request=0x60010000u;
        new_placement_request(request,definition);
        put(bank,request+0xcu,0u); // Original1A8CAB runtime item caller input.
        const auto weapon=call_actual(0xb9b70u,std::array{request});
        if(weapon!=0xffffffffu)set_object_position(weapon,position);
        return weapon;
    }
    void place_object_position(std::uint32_t object,const std::array<std::uint32_t,3> &position,
                               NativeTu15PhysicsFrameFp *numerical=nullptr,const void *presented_journal=nullptr) {
        constexpr std::uint32_t point=0x60060000u;
        for(unsigned n=0;n<position.size();++n)put(bank,point+n*4u,position[n]);
        const std::array args{object,0u,0u};auto a=frame(args);a.gp[0]=point;
        if(numerical) {
            a.floating_point=SourcePhysicsFactoryFloatingPoint{numerical->control_word,numerical->mxcsr};
            a.x87_status=numerical->status;
        }
        run_actual(0xb95d0u,a,{},false,presented_journal);
        if(numerical) {
            numerical->mxcsr=a.floating_point->mxcsr;
            numerical->status=a.x87_status;
        }
    }
    void set_object_position(std::uint32_t object,Vec3 position,const void *presented_journal=nullptr) {
        if(!session_configured || !word(bank,0x52be48u) ||
            !std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z))
            throw FormatError("Object position input requires a configured source world and finite point");
        object_body(object);
        place_object_position(object,{std::bit_cast<std::uint32_t>(position.x),
            std::bit_cast<std::uint32_t>(position.y),std::bit_cast<std::uint32_t>(position.z)},nullptr,presented_journal);
    }
    std::uint32_t create_netgame_object(unsigned row) {
        const auto scenario=word(bank,0x4ecc20u),engine=word(bank,0x4f63b8u);
        if(!session_configured || !word(bank,0x52be48u) || !engine ||
            row>=word(bank,scenario+0x120u) || row>=100u)
            throw FormatError("TU1.5 netgame birth requires its admitted authored row and source world");
        // Literal15D92D..15D957 admits the original four row selectors.
        // The registered engine supplies its type through the real vtable.
        const auto owner=word(bank,0x56dfa0u+word(bank,engine+0xc14u)*4u);
        auto selector=frame({});selector.gp[0]=0xffffffffu;
        if(owner) {
            selector.gp[1]=owner;
            run_actual(word(bank,word(bank,owner)),selector);
        }
        const auto engine_type=selector.gp[0];
        const std::array count{4u};selector=frame(count);
        selector.gp[2]=engine_type;
        selector.gp[7]=word(bank,scenario+0x124u)+row*0x90u+4u;
        run_actual(0x15cab0u,selector);
        if(selector.gp[0]==0xffffffffu)return 0xffffffffu;
        const std::array args{engine+0x7dcu,row};call_actual(0x15d4f0u,args);
        const auto object=word(bank,engine+0x7dcu+row*8u);
        if(object!=0xffffffffu) {
            const auto body=object_body(object);
            if(bank.view(body+0xafu,1)[0]!=std::byte(row))
                throw FormatError("TU1.5 netgame constructor did not retain its actual row identity");
        }
        return object;
    }
    std::uint32_t netgame_object(unsigned row) const {
        const auto scenario=word(bank,0x4ecc20u),engine=word(bank,0x4f63b8u);
        if(!session_configured || !engine || row>=word(bank,scenario+0x120u) || row>=100u)
            throw FormatError("TU1.5 netgame lookup requires an actual retained authored row");
        const auto object=word(bank,engine+0x7dcu+row*8u);
        if(object!=0xffffffffu)object_body(object);
        return object;
    }
    std::uint32_t child_object(std::uint32_t parent,std::uint32_t definition) const {
        const auto body=object_body(parent);std::uint32_t result=0xffffffffu;
        unsigned count=0;
        for(auto child=word(bank,body+0x10u);child!=0xffffffffu;) {
            if(++count>0x800u)throw FormatError("TU1.5 source child chain is cyclic");
            const auto child_body=object_body(child);
            if(word(bank,child_body+0x14u)!=parent)
                throw FormatError("TU1.5 source child has another salted parent");
            if(word(bank,child_body)==definition) {
                if(result!=0xffffffffu)throw FormatError("TU1.5 child definition requires additional authored attachment identity");
                result=child;
            }
            child=word(bank,child_body+0xcu);
        }
        return result;
    }
    std::map<std::uint32_t,SourceObjectAttachmentTu15> current_model_attachments() const {
        std::map<std::uint32_t,SourceObjectAttachmentTu15> result;
        const auto pool=word(bank,0x4ecbd0u);
        for(const auto &[child,event]:model_attachments) {
            if(event.caller_return!=0xc08a6u || !record(pool,child) || !record(pool,event.parent))continue;
            const auto body=object_body(child);
            if(word(bank,body+0x14u)==event.parent && (word(bank,body+4u)&0x04000000u))result.emplace(child,event);
        }
        return result;
    }
    std::uint32_t model_child_object(std::uint32_t parent,std::uint32_t definition,
        std::uint32_t parent_marker,std::uint32_t child_marker) const {
        const auto body=object_body(parent);std::uint32_t result=0xffffffffu;unsigned count=0;
        for(auto child=word(bank,body+0x10u);child!=0xffffffffu;) {
            if(++count>0x800u)throw FormatError("TU1.5 source child chain is cyclic");
            const auto child_body=object_body(child);
            if(word(bank,child_body+0x14u)!=parent)throw FormatError("TU1.5 source child has another salted parent");
            if(word(bank,child_body)==definition) {
                const auto at=model_attachments.find(child);
                if(at==model_attachments.end())throw FormatError("TU1.5 model child requires its completed original attachment owner");
                const auto &event=at->second;
                if(event.parent==parent && event.parent_marker==parent_marker && event.child_marker==child_marker &&
                    event.caller_return==0xc08a6u && (word(bank,child_body+4u)&0x04000000u)) {
                    if(result!=0xffffffffu)throw FormatError("TU1.5 authored model child marker identity is duplicated");
                    result=child;
                }
            }
            child=word(bank,child_body+0xcu);
        }
        return result;
    }
    std::uint32_t create_scenario_object(const ScenarioObject &placement,SourceScenarioBirth birth) {
        if(!session_configured || !word(bank,0x52be48u) ||
            placement.type<0 || placement.type>12 || placement.placement<0)
            throw FormatError("TU1.5 scene birth requires its live world and authored placement identity");
        const auto short_at=[&](std::uint32_t address) {
            const auto b=bank.view(address,2);
            return std::bit_cast<std::int16_t>(std::uint16_t(std::to_integer<unsigned>(b[0])|
                (std::to_integer<unsigned>(b[1])<<8)));
        };
        // Literal D7AA0..D7B48 consumes this same source type table, scenario
        // blocks, row stride and palette. Preserve the original placement bytes.
        const auto type=word(bank,0x474b90u+std::uint32_t(placement.type)*4u);
        const auto placed_offset=short_at(type+0xau),palette_offset=short_at(type+0xcu),stride=short_at(type+0xeu);
        if(placed_offset<0 || palette_offset<0 || stride<=0)
            throw FormatError("TU1.5 source type has no authored placement/palette");
        const auto scenario=word(bank,0x4ecc20u),placed=scenario+std::uint32_t(placed_offset),
            palette=scenario+std::uint32_t(palette_offset);
        if(std::uint32_t(placement.placement)>=word(bank,placed))
            throw FormatError("TU1.5 placement ordinal escapes its source block");
        const auto input=word(bank,placed+4u)+std::uint32_t(placement.placement)*std::uint32_t(stride);
        const auto choice=short_at(input);
        if(choice<0 || std::uint32_t(choice)>=word(bank,palette) ||
            word(bank,word(bank,palette+4u)+std::uint32_t(choice)*0x28u+4u)!=placement.definition)
            throw FormatError("TU1.5 placement definition differs from its original palette");
        if(birth!=SourceScenarioBirth::automatic && birth!=SourceScenarioBirth::runtime)
            throw FormatError("TU1.5 scenario birth requires its actual caller context");
        // D7AA0/D7B80 automatic calls use1/1. B15B0 runtime creation uses0/0.
        // D75A0 then honors the authored at-rest flag rather than forcing
        // creation flag8 for runtime bipeds/vehicles/crates/creatures.
        const auto automatic=birth==SourceScenarioBirth::automatic?1u:0u;
        const std::array args{std::uint32_t(placement.type),std::uint32_t(placement.placement),palette,automatic,automatic};
        auto a=frame(args);a.gp[0]=input;run_actual(0xc1120u,a);return a.gp[0];
    }
    void destroy_object(std::uint32_t object) {
        object_body(object);
        // Literal15C897..15C8A2 requests complete deactivation/deletion.
        const std::array deactivate{object,1u};call_actual(0xba3e0u,deactivate);
        const std::array erase{object,1u};call_actual(0xba490u,erase);
        if(record(word(bank,0x4ecbd0u),object))
            throw FormatError("TU1.5 complete deletion did not retire its full source identity");
    }
    void begin_model_frame() {
        // Original render scheduling advances the physical geometry cache
        // once before this frame's requests. Without130890 all earlier cuts'
        // blocks remain current and cannot be evicted under cache pressure.
        call_actual(0x130890u);
        rendered_model_nodes.begin_frame();
        auto frame=word(bank,0x4c6854u),cursor=word(bank,0x494338u);
        source_render_frame_begin(frame,cursor);
        put(bank,0x4c6854u,frame);put(bank,0x494338u,cursor);
        // Literal2B630..2B63A clears the512 cluster union once per frame.
        std::ranges::fill(bank.mutable_view(0x4d1ee0u,64),std::byte{});
        const auto scoped=scoped_main_camera_observer.lock();
        if(main_camera_observer || scoped) {
            main_receipts.begin();if(scoped)scoped->frame=main_receipts.frame;
        } else main_receipts.retire();
    }
    void publish_render_visibility(const SourcePortalVisibilitySet& visibility) {
        if(!session_configured || visibility.clusters.size()>128 ||
            visibility.groups.size()>6 || visibility.frustums.size()>512 ||
            visibility.sorted_cluster_indices.size()!=visibility.clusters.size())
            throw FormatError("TU1.5 render visibility requires a current bounded portal result");
        for(const auto &cluster:visibility.clusters)
            if(cluster.source_cluster<0 || cluster.source_cluster>=512)
                throw FormatError("TU1.5 render visibility cluster escapes its512-bit source bank");
        static_assert(sizeof(SourceClusterFrustumRanges)==0x1a);
        for(const auto index:visibility.sorted_cluster_indices)
            if(index>=visibility.clusters.size())
                throw FormatError("TU1.5 render visibility sort escapes its cluster entries");
        for(const auto &cluster:visibility.clusters)for(unsigned group=0;group<6;++group) {
            const auto count=cluster.counts[group],first=cluster.first_indices[group];
            if(count<0 || (count && (first<0 || std::size_t(first)+std::size_t(count)>visibility.frustums.size())))
                throw FormatError("TU1.5 render visibility range escapes its completed frustums");
        }
        const auto collector=word(bank,0x556e18u);
        if(!collector)throw FormatError("TU1.5 actual render visibility collector is absent");
        // Existing133760/1C5F00 render storage owns this collector. Native
        //173130 supplies the group/cluster/sort/frustum banks. Frustum+0C is
        // retained by that owner and survives native input publication too.
        const auto count=std::int16_t(visibility.clusters.size());
        const auto groups=std::int16_t(visibility.groups.size());
        const auto frustums=std::int16_t(visibility.frustums.size());
        bank.write(collector,std::as_bytes(std::span(&groups,1)));
        bank.write(collector+4u,std::as_bytes(std::span(visibility.groups)));
        bank.write(collector+0xa6eu,std::as_bytes(std::span(visibility.clusters)));
        bank.write(collector+0xa6cu,std::as_bytes(std::span(&count,1)));
        bank.write(collector+0x1770u,std::as_bytes(std::span(visibility.sorted_cluster_indices)));
        bank.write(collector+0x1970u,std::as_bytes(std::span(&frustums,1)));
        for(std::size_t n=0;n<visibility.frustums.size();++n) {
            const auto bytes=std::as_bytes(std::span(&visibility.frustums[n],1));
            const auto at=collector+0x1974u+std::uint32_t(n)*0x108u;
            bank.write(at,bytes.first(12));bank.write(at+16u,bytes.subspan(16));
        }
        call_actual(0x3f3e0u);
    }
    // light_view: the 1362A0/1365C0 4B5C0 builds. Their original body reaches
    // 3DAF0 (4BA11) and 13A2E0 (4B96E) through the required boundary only, so
    // neither the campaign lighting correction nor the rendered-WORLD
    // publication (ordinary-view host services) belongs to them.
    // Timings for the ordinary model caller only. Its PRT and lighting
    // services are nested in the total. Keep secondary shadow calls separate.
    struct ModelBuildTimings {
        const bool enabled=std::getenv("HALO2_LIVE_PRT_STATS")!=nullptr;
        const bool trace_nodes=[] {
            const auto *value=std::getenv("HALO2_RENDER_NODE_INPUT_STATS");
            return value && *value && *value!='0';
        }();
        std::uint64_t leased_banks{},leased_nodes{},copied_inputs{};
        std::uint64_t slot_windows{},sort_resets{};
        std::uint64_t bound{},reused{},isolated{};
        model_writes::Counts node_writes,lighting_writes;
        struct Counter {std::uint64_t calls{},ns{};} model,prt,lighting;
        struct Measure {
            using Clock=std::chrono::steady_clock;
            Counter *sample;
            Clock::time_point start;
            Measure(bool enabled,Counter &counter):sample(enabled?&counter:nullptr) {
                if(sample)start=Clock::now();
            }
            ~Measure() {
                if(!sample)return;
                sample->ns+=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
                ++sample->calls;
            }
        };
        ~ModelBuildTimings() {
            if(trace_nodes && (leased_banks || copied_inputs))
                std::cerr<<"Rendered WORLD outputs: leased_banks="<<leased_banks
                    <<" leased_nodes="<<leased_nodes<<" copied_inputs="<<copied_inputs<<'\n';
            if(enabled && (bound || isolated))std::cerr<<"Live model services bound="<<bound
                <<" reused="<<reused<<" isolated="<<isolated<<'\n';
            if(enabled && slot_windows)std::cerr<<"Live model slot_windows="<<slot_windows
                <<" sort_resets="<<sort_resets<<'\n';
            if(model.calls)std::cerr<<"Live model timings models="<<model.calls<<" total_ns="<<model.ns
                <<" prt="<<prt.calls<<" prt_ns="<<prt.ns<<" lighting="<<lighting.calls
                <<" lighting_ns="<<lighting.ns<<'\n';
            if(enabled && (node_writes.windows || lighting_writes.windows || node_writes.refusals || lighting_writes.refusals))
                std::cerr<<"Live model stores node_windows="<<node_writes.windows<<" node_stores="<<node_writes.stores
                    <<" node_refusals="<<node_writes.refusals<<" lighting_windows="<<lighting_writes.windows
                    <<" lighting_stores="<<lighting_writes.stores<<" lighting_refusals="<<lighting_writes.refusals<<'\n';
        }
    } model_timings;
    model_writes::Service model_store_service(bool lighting) {
        static const bool reference=[] {
            const auto* p=std::getenv("HALO2_REFERENCE_MODEL_STORES");return p && *p && *p!='0';
        }();
        if(reference || image!=SourcePhysicsContactImage::TitleUpdate15 || execution_inputs ||
           physics_store_observer || first_person_phase_active || weapon_effect_phase_active ||
           instruction_census_path() || std::this_thread::get_id()!=main_thread)return {};
        return {this,lighting?begin_model_stores<true>:begin_model_stores<false>};
    }
    template<bool Lighting>
    static void begin_model_stores(void* owner,model_writes::Scope& scope,SourceRuntimeNativeWriteRange range,
                                   model_writes::DeferredRows* rows) {
        auto& live=*static_cast<Impl*>(owner);
        auto& counts=Lighting?live.model_timings.lighting_writes:live.model_timings.node_writes;
        if(live.main_receipts.anchors(range.address,range.bytes)){++counts.refusals;return;}
        scope.borrow(live.bank,range,live.mutations.serial,&live.main_receipts,counts,rows);
    }
    // Main and secondary collectors use different node and lighting callbacks.
    // Retain only service bindings to this Impl. Reacquire every bank address
    // and scalar in the same order on each use, including after restoration.
    // A nested build must never overwrite the caller's live inputs.
    struct ModelServices {
        std::optional<SourceModelBuildWorld> world;
        bool active{};
    };
    std::array<ModelServices,2> model_services;
    template<class Build> void with_model_build_world(unsigned view,unsigned players,bool modifier,
        bool light_view,Build&& build) {
        if(!session_configured || view>=4)
            throw FormatError("TU1.5 model builder requires a current session and valid view");
        const auto policy=source_geometry_lod_policy(players);
        put(bank,0x4c6870u,view);put(bank,0x4c683cu,std::uint32_t(policy.ordinary_maximum));
        bank.mutable_view(0x4c6839u,1)[0]=std::byte(modifier);
        if(!model_scratch_mounted) {
            bank.mount(model_scratch,std::vector<std::byte>(0x4000),SourceRuntimeMemory::Access::ReadWrite,
                "native TU1.5 model-builder caller scratch");model_scratch_mounted=true;
        }
        static const bool reference_bindings=[] {
            const auto* p=std::getenv("HALO2_REFERENCE_LIVE_MODEL_COLLECTION");return p && *p;
        }();
        static const bool fresh=std::getenv("HALO2_REFERENCE_MODEL_SERVICES")!=nullptr;
        auto &slot=model_services[light_view];
        const auto stores=model_store_service(false);
        const auto invoke=[&](SourceModelBuildWorld& w) {
            auto& m=w.admission.memory;
            m.banks.tag_table=word(bank,0x4f0414u);
            m.banks.bsp=word(bank,0x4ecc18u);
            m.banks.lightmaps=word(bank,0x4ecc14u);
            m.banks.objects=word(bank,0x4ecbd0u);
            m.view=std::int32_t(view);m.render_frame=word(bank,0x4c6854u);m.render_cache_pool=word(bank,0x515f14u);
            m.cache_acquired=model_cache::FrameCheck{bank,m.render_frame};
            w.admission.first_person_owner=word(bank,0x4ce3f0u);
            w.admission.first_person_models=std::bit_cast<std::int16_t>(Bytes(bank.view(0x4ce3f4u,2)).u16(0));
            w.admission.ordinary_maximum=policy.ordinary_maximum;w.admission.view_modifier=modifier;
            w.admission.rasterizer=word(bank,0x4922a0u);
            w.nodes.resource_cache_present=word(bank,0x4f2d64u)!=0;
            w.view_owner=word(bank,0x4c66f8u);w.view_players=word(bank,0x4f9b54u);
            build(static_cast<const SourceModelBuildWorld&>(w));
        };
        if(reference_bindings || fresh || slot.active || !stores.begin) {
            if(model_timings.enabled)++model_timings.isolated;
            auto isolated=bind_model_services(light_view,!reference_bindings,stores);
            invoke(isolated);
            return;
        }
        struct Borrow {
            bool& active;
            explicit Borrow(bool& value):active(value){active=true;}
            ~Borrow(){active=false;}
        } borrow(slot.active);
        if(!slot.world) {
            slot.world.emplace(bind_model_services(light_view,true,stores));
            model_page_reads::ScalarStores::bind(slot.world->admission.memory,bank);
            if(model_timings.enabled)++model_timings.bound;
        } else if(model_timings.enabled)++model_timings.reused;
        model_page_reads::ScalarStores output(slot.world->admission.memory,bank,light_view);
        invoke(*slot.world);
    }
    SourceModelBuildWorld bind_model_services(bool light_view,bool borrow,model_writes::Service stores) {
        SourceModelBuildWorld w;auto& m=w.admission.memory;
        if(model_page_reads::enabled())m.direct_memory=&bank;
        w.borrow_bindings=borrow;
        m.temporary_regions=model_scratch+0x3300u;
        m.banks.read=[this](auto p,auto n){return bank.view(p,n);};
        m.banks.request=[this](auto flags,auto p){return geometry_resource_request(flags,p);};
        m.write=[this](auto p,auto n){return bank.mutable_view(p,n);};
        m.context_callback=0xc08e0u;
        w.admission.scalar=[this](auto object,auto function){
            const auto output=model_scratch+0x3f00u;const std::array args{object,function,output};
            const auto result=call_actual(0xbcb70u,args);
            return std::pair{(result&255u)!=0,std::bit_cast<float>(word(bank,output))};};
        w.nodes.native_stores=stores;
        if(w.nodes.native_stores.begin && w.borrow_bindings) {
            w.readonly_cache_lookups=true;
            w.admission.reset_sort_orders=[this](std::uint32_t at,std::span<const std::uint32_t> words) {
                if(main_receipts.anchors(at,words.size_bytes()))return false;
                const std::array<const void*,1> inert{&main_receipts};
                if(!source_runtime_try_write_words(bank,at,words,mutations.serial,inert))return false;
                ++model_timings.sort_resets;
                return true;
            };
        }
        w.nodes.presented_world_nodes=[this](auto owner,auto model,auto nodes,unsigned count)->std::shared_ptr<void> {
            if(!source_has_presented_model_pose_tu15(bank))return {};
            auto use=std::make_shared<SourcePresentedModelNodeUseTu15>(bank);
            use->publish(owner,model,nodes,count);return use;
        };
        static const bool reference_resource=[] {
            const auto* p=std::getenv("HALO2_REFERENCE_GEOMETRY_RESOURCE");return p && *p;
        }();
        if(stores.begin && borrow && !reference_resource) {
            m.with_resident_sections=[this](const SourcePhysicsContactMemory& source,
                std::span<const SourceRuntimeNativeWriteRange> ranges,
                std::span<const SourceModelResidentRequest> requests,std::uint32_t clock,
                SourceModelResidentSelection& publish) {
                if(&source!=&bank || !model_store_service(false).begin || ranges.size()!=3 ||
                   ranges[0].bytes!=512u*24u)return false;
                for(const auto& range:ranges)if(main_receipts.anchors(range.address,range.bytes))return false;
                const std::array<const void*,1> inert{&main_receipts};
                if(native_model_sections::Binding::store(bank,ranges,requests,clock,publish,
                    mutations.serial,inert,geometry_request_stats.calls,last_instruction))return true;
                for(const auto& request:requests) {
                    const auto offset=request.age-ranges[0].address;
                    if(offset>=ranges[0].bytes || offset%24u!=0x14u)return false;
                }
                const auto lease=SourceRuntimeNativeWriteLease::for_guarded_stores(bank,ranges,
                    mutations.serial,inert);
                if(!lease)return false;
                // The complete linked 130980 branch is the 1309A8 age store.
                // Even identical requests each advance the real write serial.
                for(const auto& request:requests) {
                    ++geometry_request_stats.calls;
                    last_instruction=0x1309a8u;
                    bank.write(request.age,std::as_bytes(std::span(&clock,1)));
                }
                publish();
                return true;
            };
            w.nodes.render_world_nodes=[this,light_view](auto owner,auto model,unsigned count)->PresentedModelNodeRead {
                static const bool reference=std::getenv("HALO2_REFERENCE_COLLECTOR_COPIES")!=nullptr;
                if(!light_view && !reference)return source_acquire_presented_render_nodes_tu15(bank,owner,model,count);
                return source_presented_render_nodes_tu15(bank,owner,model,count);
            };
            w.nodes.retained_render_extent=detail::SourceRenderNodeOwner{this,
                [](const void* owner,const SourcePhysicsContactMemory& source,
                   SourceRuntimeNativeWriteRange range,detail::SourceRenderNodeExtent* pending) {
                    const auto& self=*static_cast<const Impl*>(owner);
                    if(&source!=&self.bank || !self.arena || range.address<0x80000000u ||
                       !range.bytes || range.bytes>UINT32_MAX)return false;
                    if(pending) {
                        *pending=detail::SourceRuntimeRenderFields::pending_node_extent(self.bank,range);
                        return bool(*pending);
                    }
                    // A restored physical allocation can retain a staging
                    // callback. Its real owner must still verify identity.
                    try {
                        const auto size=std::uint32_t(range.bytes);
                        const auto retained=self.arena->retain_physical_range(range.address,size);
                        return retained.matches(self.bank,range.address,size);
                    } catch(const std::invalid_argument&) {return false;}
                }};
            w.nodes.with_render_nodes=[this](const SourcePhysicsContactMemory& source,
                std::span<const SourceRuntimeNativeWriteRange> ranges,const std::function<void()>& build) {
                if(&source!=&bank || !model_store_service(false).begin || ranges.empty())return false;
                for(const auto& range:ranges)if(main_receipts.anchors(range.address,range.bytes))return false;
                const std::array<const void*,1> inert{&main_receipts};
                const auto lease=SourceRuntimeNativeWriteLease::for_guarded_stores(bank,ranges,
                    mutations.serial,inert);
                if(!lease)return false;
                // Retain both logical mutations (including exception cleanup)
                // without copying a render transform into simulation storage.
                // All stores, including resident130980's age, are ordinary
                // guarded writes under this same synchronous policy lease.
                detail::SourceRuntimeRenderFields::with_node_input(bank,ranges.front(),lease,build);
                return true;
            };
            if(!light_view)w.nodes.observed_render_nodes=[this](auto owner,const PresentedModelNodeRead& input) {
                const bool borrowed=rendered_model_nodes.direct(owner,input);
                if(model_timings.trace_nodes) {
                    if(borrowed) {
                        ++model_timings.leased_banks;
                        model_timings.leased_nodes+=input.nodes().size();
                    } else ++model_timings.copied_inputs;
                }
            };
        }
        w.nodes.deferred_nodes=[this](auto object,auto selected,auto nodes){
            return deferred_node_matrices(object,selected,nodes,[&]{
                const std::array args{object,selected,nodes};return call_actual(0xbf640u,args);});};
        if(!light_view)w.nodes.observed_world_nodes=[this](auto object,auto nodes,auto count){
            if(count<0 || count>256 || (!nodes && count))
                throw FormatError("Completed TU1.5 render pose has an invalid node bank");
            rendered_model_nodes.physical(object,std::size_t(count),[&] {
                return bank.view(nodes,std::size_t(count)*sizeof(Transform));
            });
        };
        w.cached_models=0x4ce3f8u;w.arena_cursor=0x494338u;w.arena=0x49433cu;w.scratch=model_scratch;
        w.prt=[this,light_view](const std::array<std::uint32_t,7>& args){
            ModelBuildTimings::Measure timer(model_timings.enabled && !light_view,model_timings.prt);
            auto abi=frame(args);
            const auto local=native_live_prt::scratch(abi.gp[4]);
            const auto output=native_live_prt::arena;
            if(image==SourcePhysicsContactImage::TitleUpdate15 && !nested_caller_frame &&
               !execution_inputs && !physics_store_observer && !instruction_census_path() &&
               !first_person_phase_active && !weapon_effect_phase_active &&
               !main_receipts.anchors(local.address,local.bytes) &&
               !main_receipts.anchors(output.address,output.bytes) && native_live_prt::enabled()) {
                source_execution_untracked(bank,native_live_prt::entry);
                Execution execution(*this);
                SourcePhysicsEntryObservation diagnostic(bank,native_live_prt::entry,[&]{return abi;});
                last_instruction=native_live_prt::entry;
#ifdef HALO2_NATIVE_FRAME_TICK
                std::optional<native_frame_geometry::Scope<Impl>> geometry;
                if(!body_pose_publication_active && unobserved_render_root(abi))
                    geometry.emplace(*this,effect_frame_owner(),services(),native_frame_geometry::Caller::prt);
#endif
                native_live_prt::build(bank,abi,fp,services(),mutations.serial,&main_receipts);
            } else run_actual(native_live_prt::entry,abi);
            return (abi.gp[0]&255u)!=0;
        };
        w.lighting=[this,light_view](auto object,float distance){
            ModelBuildTimings::Measure timer(model_timings.enabled && !light_view,model_timings.lighting);
            const auto lighting=object_lighting(object,std::bit_cast<std::uint32_t>(distance));
            std::array<std::uint32_t,21> result;
            if(model_lighting_correction && !light_view)model_lighting_correction(object,distance,lighting,bank);
            const auto bytes=bank.view(lighting,sizeof(result));std::memcpy(result.data(),bytes.data(),sizeof(result));return result;};
        return w;
    }
    // 3DAF0 (the model builder's lighting owner, its only caller): the native
    // object-lighting tree by default. HALO2_REFERENCE_OBJECT_LIGHTING=1 runs
    // the original; HALO2_OBJECT_LIGHTING_ORACLE=1 runs native in an undo
    // journal and then the original, comparing every stored byte and the
    // returned bank; HALO2_OBJECT_LIGHTING_TRACE=<file> records each call's
    // touched non-stack bytes (before/after) for a cross-run comparison;
    // HALO2_OBJECT_LIGHTING_STATS=1 prints counts. The uncorrected bank is
    // produced here; the campaign correction stays the ordinary-view caller's.
    std::uint32_t object_lighting(std::uint32_t object,std::uint32_t metric) {
        const auto flag=[](const char* name){const auto* p=std::getenv(name);return p&&*p&&*p!='0';};
        static const bool reference=flag("HALO2_REFERENCE_OBJECT_LIGHTING"),oracle=flag("HALO2_OBJECT_LIGHTING_ORACLE");
        struct Report {
            NativeTu15ObjectLightingStats stats;std::uint64_t reference{},declines{},traced{},oracle_calls{},oracle_address_mismatches{},
                oracle_query_skips{},nanoseconds{};
            SourceNativeStoreOracleTu15 store;
            ~Report() {
                const auto* p=std::getenv("HALO2_OBJECT_LIGHTING_STATS");if(!p||!*p)return;
                const auto& s=stats;
                std::cerr<<"Lighting3DAF0 stats: native="<<s.calls<<" reference="<<reference<<" declines="<<declines
                    <<" traced="<<traced<<" default="<<s.default_banks<<" probe="<<s.probe_banks<<" roots="<<s.roots
                    <<" children="<<s.children<<" uncached_children="<<s.uncached_children<<" acquisitions="<<s.acquisitions
                    <<" allocations="<<s.allocations<<" evictions="<<s.evictions<<" updates="<<s.updates<<" unchanged="<<s.unchanged
                    <<" frozen="<<s.frozen<<" due="<<s.due<<" near="<<s.near_skips<<" queries="<<s.queries<<" hits="<<s.query_hits
                    <<" interpolations="<<s.interpolations<<" rotations="<<s.rotations<<" snaps="<<s.snaps
                    <<" conversions="<<s.conversions<<" fallbacks="<<s.conversion_fallbacks<<" colors="<<s.color_publications
                    <<" resident="<<s.resident<<" reused="<<s.reused
                    <<" function_refusals="<<s.function_refusals<<" service_ns="<<nanoseconds<<'\n';
                if(oracle_calls)std::cerr<<"Lighting3DAF0 oracle: calls="<<oracle_calls<<" native_bytes="<<store.native_bytes
                    <<" original_bytes="<<store.original_bytes<<" mismatches="<<store.mismatches
                    <<" address_mismatches="<<oracle_address_mismatches<<" topology="<<store.topology_changes
                    <<" query_skips="<<oracle_query_skips<<'\n';
                for(const auto& m:store.first)std::cerr<<"Lighting3DAF0 oracle mismatch "<<std::hex<<m.address<<" native="
                    <<unsigned(m.native)<<" original="<<unsigned(m.original)<<std::dec<<'\n';
            }
        };
        static Report report;
        const auto translated=[&] {
            const std::array args{metric};auto a=frame(args);a.gp[0]=object;run_actual(0x3daf0u,a);return a.gp[0];
        };
        NativeTu15ObjectLightingServices native_services;
        native_services.native_stores=model_store_service(true);
        native_services.query=[this](std::uint32_t queried,std::uint32_t first,std::uint32_t sample) {
            const std::array args{first,sample};auto a=frame(args);a.gp[7]=queried;run_actual(0xd3d90u,a);return (a.gp[0]&255u)!=0;
        };
        native_services.function=[this](std::uint32_t reference_word,std::uint32_t parameter,std::uint32_t second) {
            const std::array args{parameter,second};auto a=frame(args);a.gp[7]=reference_word;run_actual(0x13de70u,a);return a.xmm[0][0];
        };
        const auto native_with=[&](const NativeTu15ObjectLightingServices& with) {
            NativeTu15PhysicsFrameFp arithmetic{fp.x87_control_word,0,fp.mxcsr};
            try {return native_tu15_object_lighting_3daf0(bank,object,metric,arithmetic,with,&report.stats);}
            catch(const NativeTu15ObjectLightingDecline&){++report.declines;return translated();}
        };
        const auto native=[&]{return native_with(native_services);};
        struct Trace {
            std::ofstream file;
            Trace(){if(const auto* p=std::getenv("HALO2_OBJECT_LIGHTING_TRACE");p&&*p)file.open(p,std::ios::binary|std::ios::trunc);}
        };
        static Trace trace;
        const auto traced=[&](const auto& run) {
            if(!trace.file.is_open())return run();
            std::map<std::uint32_t,std::byte> before;std::uint32_t result;
            {
                SourceNativeStoreOracleTu15::Stores stores(bank);result=run();
                before.insert(stores.before.begin(),stores.before.end());
            }
            const std::array<std::uint32_t,4> head{object,metric,result,std::uint32_t(before.size())};
            trace.file.write(reinterpret_cast<const char*>(head.data()),sizeof(head));
            for(const auto& [at,value]:before) {
                const std::array<std::byte,6> row{std::byte(at),std::byte(at>>8),std::byte(at>>16),std::byte(at>>24),
                    value,bank.view(at,1)[0]};
                trace.file.write(reinterpret_cast<const char*>(row.data()),row.size());
            }
            ++report.traced;return result;
        };
        // Service wall time per route (stats only; two clock reads per call).
        static const bool timed=flag("HALO2_OBJECT_LIGHTING_STATS");
        struct Timer {
            std::uint64_t& total;const bool on;std::chrono::steady_clock::time_point start;
            Timer(std::uint64_t& t,bool o):total(t),on(o),start(o?std::chrono::steady_clock::now():std::chrono::steady_clock::time_point{}){}
            ~Timer(){if(on)total+=std::uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count());}
        } timer(report.nanoseconds,timed);
        if(reference){++report.reference;return traced(translated);}
        if(oracle) {
            // The D3D90 query commits and re-protects backing, which no undo
            // journal can replay: a call reaching it is skipped (counted) and
            // stays covered by the cross-run byte trace.
            struct QueryReached {};
            auto journaled=native_services;journaled.query=[](auto,auto,auto)->bool{throw QueryReached{};};
            std::uint32_t native_result{},original_result{};
            report.store.keep_topology_changes=true;
            try {report.store.run(bank,[&]{native_result=native_with(journaled);},[&]{original_result=translated();});}
            catch(const QueryReached&){++report.oracle_query_skips;return translated();}
            ++report.oracle_calls;report.oracle_address_mismatches+=native_result!=original_result;
            return original_result;
        }
        return traced(native);
    }
    std::vector<Transform> completed_body_world_nodes(std::uint32_t object) {
        require_executor();
        if(render_read_borrows || execution_depth || nested_caller_frame)
            throw FormatError("Native body publication requires a completed source phase without a render borrow");
        const auto body=object_body(object);
        const auto short_at=[&](auto at){return std::bit_cast<std::int16_t>(std::uint16_t(word(bank,at,2)));};
        const auto bytes=short_at(body+0x114u),offset=short_at(body+0x116u);
        if(bytes<=0 || bytes%sizeof(Transform) || offset<0 || bytes/sizeof(Transform)>256)
            throw FormatError("Native body publication has no complete WORLD bank");
        const auto nodes=body+std::uint32_t(offset);
        std::vector<Transform> result(std::size_t(bytes)/sizeof(Transform));
        const auto copy=[&](auto at){std::memcpy(result.data(),bank.view(at,std::size_t(bytes)).data(),std::size_t(bytes));};
        // The exact BD610 gates precede BF640. Other object types retain
        // their normal simulation publication until a body owner requests it.
        if(word(bank,body+0xaau,1)!=0 || short_at(body+0x112u)==-1 || word(bank,body+0xb3u,1)>0) {
            copy(nodes);return result;
        }
        const auto tag_table=word(bank,0x4f0414u);
        const auto metadata=[&](std::uint32_t tag){
            if(tag==0xffffffffu)throw FormatError("Native body publication lacks authored model metadata");
            const auto at=word(bank,tag_table+(tag&65535u)*16u+8u);
            if(!at)throw FormatError("Native body publication has an unresolved authored model");
            return at;
        };
        const auto definition=metadata(word(bank,body));
        const auto model=metadata(word(bank,metadata(word(bank,definition+0x38u))+4u));
        if(word(bank,model+0x48u)!=result.size())
            throw FormatError("Native body publication WORLD count differs from its authored model");
        const auto count=word(bank,model+0x1cu);
        const auto region_bytes=short_at(body+0x118u),region_offset=short_at(body+0x11au);
        if(count>16 || region_bytes<0 || region_bytes%10 || std::uint32_t(region_bytes/10)!=count || region_offset<0)
            throw FormatError("Native body publication regions differ from the authored render model");
        // Use the source's normal complete ordinary detail (2C490: one view
        // caps at4). Selection is the same authored permutation/LOD lookup
        // used by4C2B0; no resource readiness or allocation result is supplied.
        // BF640 consumes these section indices only for its deferred node mask.
        const auto lod=std::uint32_t(source_geometry_lod_policy(1).ordinary_maximum);
        std::array<std::byte,16> selected;selected.fill(std::byte{255});
        for(std::uint32_t n=0;n<count;++n) {
            const auto permutation=word(bank,body+std::uint32_t(region_offset)+n,1);
            if(permutation==255)continue;
            const auto region=word(bank,model+0x20u)+n*16u;
            if(permutation>=word(bank,region+8u))throw FormatError("Native body publication permutation escapes its authored region");
            const auto section=word(bank,word(bank,region+12u)+permutation*16u+4u+lod*2u,2);
            if(section!=65535u && section>=word(bank,model+0x24u))throw FormatError("Native body publication section escapes its authored model");
            selected[n]=std::byte(std::uint8_t(section));
        }
        // BF640 can request a cold animation through1112E0..126139. Reuse
        // that exact descriptor-validated synchronous native read. Its real
        // completed job belongs to this sample. Retire private fields before
        // returning its temporary job IDs, including on exceptions. A trace,
        // replay or differential must still see the original store sequence.
        TemporaryAnimationReads temporary_reads(*this);
        const auto* reference_journal=std::getenv("HALO2_REFERENCE_BODY_POSE_JOURNAL");
        const bool isolated=image==SourcePhysicsContactImage::TitleUpdate15 &&
            node_rebuild_mode(true)==NodeRebuildMode::native &&
            !std::getenv("HALO2_REFERENCE_RENDER_FIELDS") && !execution_inputs &&
            !physics_store_observer && !source_execution_inputs(bank) &&
            !source_physics_entry_observers().contains(&bank) && !instruction_census_path() &&
            !nested_owner_census_target;
        detail::CompletedBodyPoseFields fields(bank,isolated,reference_journal && *reference_journal,
            [](auto,auto){throw FormatError("Native body publication cannot change memory ownership");},
            &main_receipts);
        constexpr auto selected_at=stack+0x100u;
        bank.write(selected_at,selected);
        const std::array args{object,selected_at,nodes};auto abi=frame(args);
        // This is the complete statically compiled TU1.5 entry. Avoid the
        // public untracked-call adapter: MatchState owns its execution tape.
        struct PublicationScope {
            bool& active;
            explicit PublicationScope(bool& active):active(active){active=true;}
            ~PublicationScope(){active=false;}
        } publication(body_pose_publication_active);
        std::uint32_t used=0;
        try {
            used=deferred_node_matrices(object,selected_at,nodes,[&]{
                Execution execution(*this);source_run_model_render_tu15(bank,0xbf640u,abi,fp,services());return abi.gp[0];});
        } catch(const std::exception& error) {
            std::ostringstream context;
            context<<"Native completed body pose for object 0x"<<std::hex<<object<<": "<<error.what();
            throw FormatError(context.str());
        }
        copy(used);return result;
    }
    void build_render_model(SourceObjectDrawCollector& collector,const SourceObjectBuildRequest& request,
        unsigned view,unsigned players,bool modifier) {
        ModelBuildTimings::Measure timer(model_timings.enabled,model_timings.model);
        (void)object_body(request.owner);
        if(Bytes(collector.bytes).u32(0)!=request.owner)
            throw FormatError("TU1.5 model caller lost its full object owner");
        put(bank,collector.address,request.owner);
        with_model_build_world(view,players,modifier,false,[&](const auto& world) {
            source_object_build_collector(collector,request,world);
        });
    }
    SourceObjectDrawCollector build_world_model(std::uint32_t owner,unsigned view,
        unsigned players,bool modifier,float metric,float lighting_metric) {
        (void)object_body(owner);
        if(view>=4)throw FormatError("TU1.5 model collector view outside four-player bank");
        auto at=model_collectors.find({view,owner});
        if(at==model_collectors.end()) {
            if(next_model_collector>0xfffff000ull)throw FormatError("TU1.5 native model-collector namespace exhausted");
            SourceObjectDrawCollector collector{};collector.address=std::uint32_t(next_model_collector);
            std::memcpy(collector.bytes.data(),&owner,sizeof(owner));
            bank.mount(collector.address,std::vector<std::byte>(0x1000),SourceRuntimeMemory::Access::ReadWrite,
                "native TU1.5 per-view model collector caller storage");
            try{put(bank,collector.address,owner);at=model_collectors.emplace(std::pair{view,owner},collector).first;}
            catch(...){bank.release(collector.address);throw;}
            next_model_collector+=0x1000u;
        }
        auto& collector=at->second;
        build_render_model(collector,{owner,std::bit_cast<std::uint32_t>(metric),
            std::bit_cast<std::uint32_t>(lighting_metric),0u,0u,{},1u},view,players,modifier);
        return collector;
    }
    void append_render_attachments(SourceBspPartCommandState& state,
        const SourceObjectAdmission& queue,std::uint32_t mode) {
        if(mode!=1u && mode!=2u)
            throw FormatError("TU1.5 attachment command adapter requires a secondary light/shadow mode");
        if(queue.objects.size()>256u)throw FormatError("TU1.5 attachment queue exceeds current object bank");
        constexpr std::uint32_t context=0x64100000u,header=context+0x3000u,
            flags=context+0x3100u,owners=context+0x3300u;
        bank.mount(context,std::vector<std::byte>(0x4000),SourceRuntimeMemory::Access::ReadWrite,
            "native TU1.5 secondary attachment queue caller");
        struct Release {SourceRuntimeMemory& b;~Release(){b.release(context);}} release{bank};
        put(bank,context+0x14u,header);put(bank,context+0x2a78u,mode);
        put(bank,header,256u);put(bank,header+4u,std::uint32_t(queue.objects.size()));
        put(bank,header+8u,flags);put(bank,header+12u,owners);
        for(unsigned n=0;n<queue.objects.size();++n) {
            (void)object_body(queue.objects[n].id);
            const auto value=queue.objects[n].flags;
            std::memcpy(bank.mutable_view(flags+n*2u,2).data(),&value,2);
            put(bank,owners+n*4u,queue.objects[n].id);
        }
        // Same original command allocations constructed by3B890. Project
        // typed caller contents while preserving those actual data pointers.
        for(unsigned n=0;n<3;++n) {
            const auto at=0x4ce268u+n*24u;const auto& source=state.banks[n];
            if(source.header[0]!=word(bank,at) || source.storage.size()!=source.header[0])
                throw FormatError("TU1.5 attachment command backing differs from original capacity");
            // Secondary40ED0 resets only banks1/2. Preserve the completed
            // ordinary bank0 input and any actual41C70 callback writes.
            if(n==0)continue;
            const auto data=word(bank,at+20u);
            std::memcpy(bank.mutable_view(at,20).data(),source.header.data(),20);
            std::memcpy(bank.mutable_view(data,source.storage.size()*24u).data(),
                source.storage.data(),source.storage.size()*24u);
        }
        auto a=frame({});a.gp[7]=context;a.gp[3]=mode;
        run_actual(0x41c70u,a);
        for(unsigned n=0;n<3;++n) {
            const auto at=0x4ce268u+n*24u;auto& target=state.banks[n];
            std::memcpy(target.header.data(),bank.view(at,20).data(),20);
            std::memcpy(target.storage.data(),bank.view(word(bank,at+20u),target.storage.size()*24u).data(),
                target.storage.size()*24u);
        }
    }
    void preload_render_model(std::uint32_t model) {
        if(!session_configured)
            throw FormatError("TU1.5 model loading requires delivered session options");
        const auto table=word(bank,0x4f0414u),index=word(bank,0x556d90u);
        if(model==0xffffffffu || (model&65535u)>=word(bank,index+24u))
            throw FormatError("TU1.5 model loading datum escapes the current cache");
        const auto row=table+(model&65535u)*16u;
        if(word(bank,row)!=0x6d6f6465u || word(bank,row+4u)!=model || word(bank,row+12u)<0x7cu)
            throw FormatError("TU1.5 model loading salt/group/payload differs");
        const auto mode=word(bank,row+8u);
        const std::array args{0u};auto request=frame(args);request.gp[0]=model;
        run_actual(0x1717b0u,request);
        const auto count=word(bank,mode+0x24u),sections=word(bank,mode+0x28u);
        for(unsigned i=0;i<count;++i) {
            const auto header=sections+i*0x5cu+0x38u;
            if(std::bit_cast<std::int32_t>(word(bank,header+8u))<=0)continue;
            bool ready=geometry_resource_request(2u,header);
            // Native resource I/O completes synchronously. The original
            // admission/fixup owner must itself publish success; a header or
            // an uploaded preview mesh is not a successful source request.
            if(!ready)ready=geometry_resource_request(0u,header);
            if(!ready)
                throw FormatError("TU1.5 original model-resource publication did not finish: model="+
                    std::to_string(model)+" section="+std::to_string(i)+" resource="+
                    std::to_string(word(bank,header))+" metadata_bytes="+std::to_string(word(bank,header+8u))+
                    " resources_pointer="+std::to_string(word(bank,header+0x14u))+" cache_token="+
                    std::to_string(word(bank,header+0x20u)));
        }
    }
    void request_custom_match_completion() {
        if(public_calls!=1u || execution_depth || continuation_fault ||
            first_person_phase_active || weapon_effect_phase_active || !session_configured)
            throw FormatError("Custom match completion requires a completed healthy World boundary");
        const auto game=word(bank,0x4f3218u),engine=word(bank,0x4f63b8u);
        if(!game || !engine || !word(bank,0x52be48u) || word(bank,game+8u)!=2u ||
            word(bank,game+0xcu,1)==4u || word(bank,engine+0xc14u)!=2u ||
            word(bank,engine+0x24u)!=0xffffffffu)
            throw FormatError("Custom match completion requires its admitted multiplayer mechanics owner");
        SourceGameVariant variant;
        bank.read(game+0x13cu,std::as_writable_bytes(std::span(variant.bytes)));
        if(!source_game_variant_valid(variant) || source_game_variant_type(variant)!=2 || source_game_variant_get(variant,2)!=0)
            throw FormatError("Custom match completion requires the private unlimited Slayer input");
        const auto requested=word(bank,engine+0xc04u),applied=word(bank,engine+0x6cu,2);
        if((requested!=1u && requested!=2u) || (applied!=1u && applied!=2u))
            throw FormatError("Custom match completion requires an active or completed source phase");
        // Actual13B4A0 supplies the game-over intent. Actual1628D0 is the
        // original phase-input owner; phase2 is requested by15DDC0 itself.
        // Whole15EFA0 applies that input and the genuine mode+90 callback.
        // The stock15F450 score/result finalizer is a separate rule owner.
        call_actual(0x13b4a0u);
        auto transition=frame({});transition.gp[2]=2u;
        run_actual(0x1628d0u,transition);
        call_actual(0x15efa0u);
    }
    void configure_session(const SourceGameVariant&variant,std::uint16_t mode,
        std::int16_t rate,std::uint32_t seed,std::uint32_t kind=2,
        std::optional<std::int16_t> difficulty={}) {
        if(session_configured || rate<=0 || !source_game_variant_valid(variant) ||
            (kind!=1 && kind!=2) || (kind==1 && (!difficulty || *difficulty<0 || *difficulty>3)))
            throw FormatError("TU1.5 source session requires one admitted variant and positive clock rate");
        const auto game=word(bank,0x4f3218u);
        // Native session delivery binds the actual source game-options fields;
        // complete1490B0 consumes the delivered clock rate and resets the clock.
        put(bank,game+8u,kind);
        if(difficulty) {
            // Authenticated HS1D4/1D5 read this signed short when kind==1.
            const std::array value{std::byte(std::uint16_t(*difficulty)&255u),
                std::byte(std::uint16_t(*difficulty)>>8)};
            bank.write(game+0x132u,value);
        }
        put(bank,game+0xcu,std::uint32_t(mode)|(std::uint32_t(std::uint16_t(rate))<<16));
        put(bank,game+0x18u,seed);
        if(kind==1u) {
            // Native campaign admission supplies the actual cache scenario
            // path in game-options+1C (game+24). Native1A5B60 resolves its
            // campaign/map key from the retained matg+170 records, including
            // its exact case-sensitive basename comparison and32C0A0 search.
            // Zero-filled IDs are a different campaign and must not survive
            // delivery. NONE remains explicit when metadata has no match.
            const auto &path=cache_owner.scenario();
            if(path.size()>=0x104u)throw FormatError("Admitted campaign scenario path exceeds original game options");
            std::array<std::byte,0x104> scenario_path{};
            std::memcpy(scenario_path.data(),path.data(),path.size());
            bank.write(game+0x24u,scenario_path);
            put(bank,game+0x1cu,0xffffffffu);put(bank,game+0x20u,0xffffffffu);
            const auto record=native_campaign_scenario_record_tu15(bank,game+0x24u);
            if(record) {
                put(bank,game+0x1cu,word(bank,record));
                put(bank,game+0x20u,word(bank,record+4u));
            }
        }
        // Literal13A8F2..13A8FB copies the admitted options seed to the
        // already constructed gameplay stream before map object creation.
        const auto random=word(bank,0x4f3cd8u);
        if(!random)throw FormatError("TU1.5 gameplay random stream was not constructed");
        put(bank,random,word(bank,game+0x18u));
        bank.write(game+0x13cu,std::as_bytes(std::span(variant.bytes)));
        auto stage=frame({});stage.gp[6]=game+8u;
        run_actual(0x191ca0u,stage);
        const std::array capacity{stage.gp[0]};
        // Actual resource-stage callbacks45F944 rows5..7 consume the source
        // selector and carve their backing from the retained physical bank.
        if(sound_dma)call_actual(0x2255d0u,capacity);
        call_actual(0x125d40u,capacity);
        call_actual(0x130500u,capacity);
        call_actual(0x12ecf0u); // Actual191AAF carves and activates texture backing.
        call_actual(0x1490b0u);
        call_actual(0x159ff0u); // Full source engine reset consumes the delivered variant.
        // Complete original row23 owns world69FF0, then the86BD0/86C30
        //player/machine context and retained-result19A430 startup. Deliver
        //the actual session inputs once, without skipping those later owners.
        if(kind==2u)call_actual(0x692d0u);
        else {
            // Campaign keeps its separately staged startup sequence.
            auto simulation_world=frame(std::array{word(bank,0x4dc054u)});
            simulation_world.gp[0]=word(bank,0x4dc050u);
            simulation_world.gp[6]=word(bank,0x4dc04cu);
            simulation_world.gp[1]=(mode>=4 && mode<=5)?word(bank,0x4e5448u):0u;
            run_actual(0x69ff0u,simulation_world);
        }
        // Original13A8B0 admits the gameplay seed before13A780 walks the
        // new-map rows. Noise consumes that stream; constructing it before
        // session delivery and reseeding afterward loses those source draws.
        call_actual(0x11e550u); // Actual44B238 row24: complete219F90 noise/RNG owner.
        call_actual(0x1f38d0u); // Actual44B25C row25: reset the constructed physics scalars.
        call_actual(0x219300u); // Actual44B4C0 row42: derive contrail scalars from that state.
        // Row53 follows those original producers and consumes the admitted
        // campaign/title options before HS and AI new-map initialization.
        call_actual(0x13ea40u);
        call_actual(0x212a20u); // Actual row54 resets HS threads/globals before AI new-map initialization.
        call_actual(0x2035f0u); // Literal44B694 row55 activates and clears recorded animations.
        call_actual(0x1cfc90u); // Actual44B700 AI reset consumes delivered game options.
        session_configured=true;
        detail::release_native_startup_code_pages();
    }
    std::uint32_t ai_object(std::uint32_t reference) {
        if(reference==null_datum)return null_datum;
        if(!session_configured)
            throw FormatError("AI object query requires its configured source world");
        // Original 2AEB30 passes ECX=AI and ESI=a caller's 0x30-byte iterator.
        // The no-argument frame puts scratch above ESP; callees push below it.
        auto a=frame({});
        const auto caller_stack=a.gp[4];
        if(std::uint64_t(caller_stack)+4u+0x30u>0x100000000ull)
            throw FormatError("AI object iterator frame exceeds the source address space");
        const auto iterator=caller_stack+4u;
        bank.view(iterator,0x30u);
        const auto return_address=word(bank,caller_stack);
        a.gp[1]=reference;a.gp[6]=iterator;
        run_actual(0x27caa0u,a);
        // Retain the original register/flag state between the two calls;
        // reinstall only the native caller's return frame consumed by RET.
        a.gp[4]=caller_stack;put(bank,caller_stack,return_address);
        run_actual(0x27cb30u,a);
        if(!a.gp[0])return null_datum;
        if(a.gp[0]>0xffffffffu-0x1bu)
            throw FormatError("AI object unit field exceeds the source address space");
        return word(bank,a.gp[0]+0x18u);
    }
    void place_ai(std::uint32_t reference,std::optional<std::int16_t> count) {
        if(!session_configured)
            throw FormatError("AI placement requires its configured source world");
        SourceAiPlacementOwners owners;
        owners.place_reference=[&](std::uint32_t value) {
            auto a=frame({});a.gp[7]=value;run_actual(0x27d190u,a);
        };
        owners.place_squad=[&](std::int16_t squad,std::int16_t requested) {
            const std::array args{std::uint32_t(std::int32_t(squad)),0xffffffffu,0u,1u};
            auto a=frame(args);a.gp[0]=std::uint32_t(std::int32_t(requested));
            run_actual(0x2097e0u,a);
        };
        owners.remember_reference=[&](std::uint32_t value) {
            const auto pvs=word(bank,0x5020a8u);
            if(!pvs)throw FormatError("AI placement requires its actual PVS state");
            put(bank,pvs+0x364u,value);
        };
        source_place_ai(reference,count,owners);
    }
    void set_kill_volume_enabled(std::int16_t trigger,bool enabled) {
        if(trigger==-1)return;
        const auto scenario=word(bank,0x4ecc20u),state=word(bank,0x52be6cu);
        if(!session_configured || !scenario || !state)
            throw FormatError("Kill-volume control requires its actual configured source world");
        const auto count=word(bank,scenario+0x108u),rows=word(bank,scenario+0x10cu);
        if(trigger<0 || std::uint32_t(trigger)>=count || count>65536u)
            throw FormatError("Kill-volume trigger escapes the admitted source scenario");
        bank.view(rows,std::size_t(count)*0x44u);
        const auto selected=std::bit_cast<std::int16_t>(std::uint16_t(
            word(bank,rows+std::uint32_t(trigger)*0x44u+0x40u,2)));
        if(selected==-1)return;
        // Complete metadata admission precedes borrowing mutable storage, so
        // rejected input cannot mark a live continuation as partially written.
        if(selected<0 || selected>=256)
            throw FormatError("Kill-volume bit escapes the actual source state");
        std::vector<std::int16_t> indices;indices.reserve(count);
        for(std::uint32_t i=0;i<count;++i)indices.push_back(std::bit_cast<std::int16_t>(
            std::uint16_t(word(bank,rows+i*0x44u+0x40u,2))));
        SourceKillVolumeView(bank.mutable_view(state,0x24),indices,{}).set_enabled(trigger,enabled);
    }
    bool trigger_contains(std::size_t trigger,Vec3 point) {
        const auto scenario=word(bank,0x4ecc20u);
        if(!session_configured || !scenario || trigger>=word(bank,scenario+0x108u))
            throw FormatError("Trigger containment requires its admitted source scenario row");
        auto a=frame({});const auto input=a.gp[4]+4u;
        put(bank,input,std::bit_cast<std::uint32_t>(point.x));
        put(bank,input+4u,std::bit_cast<std::uint32_t>(point.y));
        put(bank,input+8u,std::bit_cast<std::uint32_t>(point.z));
        a.gp[0]=std::uint32_t(trigger);a.gp[7]=input;run_actual(0x11eba0u,a);
        return (a.gp[0]&255u)!=0;
    }
    bool object_in_kill_volume(std::uint32_t object) {
        if(!session_configured || !word(bank,0x52be48u) || !word(bank,0x52be6cu))
            throw FormatError("Kill-volume containment requires its actual configured source world");
        if(object!=0xffffffffu)object_body(object);
        auto a=frame({});a.gp[7]=object;run_actual(0x1f47e0u,a);
        return (a.gp[0]&255u)!=0;
    }
};
struct PhysicsLiveWorldTu15::NativePublicationHold::Impl {
    PhysicsLiveWorldTu15 &world;
    PhysicsLiveWorldTu15::Impl &owner;
    const std::thread::id executor=std::this_thread::get_id();
    std::unique_lock<std::recursive_mutex> gate;
    bool write_guard{},topology_guard{};
    std::unique_ptr<SourceRuntimePolicyHold> policies;
    explicit Impl(PhysicsLiveWorldTu15 &world)
        :world(world),owner(*world.impl_),gate(owner.call_gate,std::try_to_lock) {
        owner.require_executor();
        if(!gate.owns_lock() || owner.public_calls || owner.execution_depth || owner.render_read_borrows ||
            owner.continuation_fault || owner.publication_scope || source_execution_inputs(owner.bank) ||
            !owner.session_configured)
            throw FormatError("Native publication requires a completed unborrowed TU1.5 World");
        // Full native/DSP/sound eligibility was checked by the enclosing
        // ObjectRuntime before acquiring either retained gate. Register the
        // whole-bank guards before timing/SDL and before publishing the flag.
        SourceRuntimePolicyChange admission(owner.bank);
        source_runtime_register_write_guard(owner.bank,this,[](auto,auto){
            throw FormatError("Native publication cannot write source memory");
        });write_guard=true;
        try {
            source_runtime_register_topology_guard(owner.bank,this,[](auto,auto){
                throw FormatError("Native publication cannot replace source backing");
            });topology_guard=true;
            policies=std::make_unique<SourceRuntimePolicyHold>(admission);
        }catch(...){
            if(topology_guard)source_runtime_unregister_topology_guard(owner.bank,this);
            source_runtime_unregister_write_guard(owner.bank,this);throw;
        }
        owner.publication_scope=this;
        owner.publication_held.store(true,std::memory_order_release);
    }
    ~Impl() {
        if(std::this_thread::get_id()!=executor)std::terminate();
        SourceRuntimePolicyChange releasing(*policies);
        policies.reset();
        if(topology_guard)source_runtime_unregister_topology_guard(owner.bank,this);
        if(write_guard)source_runtime_unregister_write_guard(owner.bank,this);
        owner.publication_scope=nullptr;
        owner.publication_held.store(false,std::memory_order_release);
        gate.unlock();
    }
};
PhysicsLiveWorldTu15::NativePublicationHold::NativePublicationHold(PhysicsLiveWorldTu15 &world)
    :impl_(std::make_unique<Impl>(world)){}
PhysicsLiveWorldTu15::NativePublicationHold::~NativePublicationHold(){
    if(std::this_thread::get_id()!=executor_)std::terminate();
}
bool PhysicsLiveWorldTu15::NativePublicationHold::matches(const PhysicsLiveWorldTu15 &world)const noexcept {
    if(std::this_thread::get_id()!=executor_)return false;
    const auto *p=impl_.get();
    if(!p)return false;
    return &world==&p->world && world.impl_.get()==&p->owner && p->gate.owns_lock() &&
        p->owner.publication_scope==p && p->owner.publication_held.load(std::memory_order_acquire);
}
std::unique_ptr<PhysicsLiveWorldTu15::NativePublicationHold> PhysicsLiveWorldTu15::hold_native_publication() {
    // This private borrowed helper is called only by the ObjectRuntime that
    // already performed full completed native preflight before its own gate.
    if(std::this_thread::get_id()!=impl_->main_thread)
        throw FormatError("Native publication requires its retained World executor");
    return std::unique_ptr<NativePublicationHold>(new NativePublicationHold(*this));
}
PhysicsLiveWorldTu15::PhysicsLiveWorldTu15(const Cache&cache,const std::filesystem::path&files,std::size_t bsp)
    :PhysicsLiveWorldTu15(cache,{},files,bsp) {}
PhysicsLiveWorldTu15::PhysicsLiveWorldTu15(const Cache&cache,const std::filesystem::path&files,std::size_t bsp,
    std::shared_ptr<PhysicsLiveClockSource> clocks):PhysicsLiveWorldTu15(cache,{},files,bsp,std::move(clocks)) {}
PhysicsLiveWorldTu15::PhysicsLiveWorldTu15(const Cache&cache,const std::filesystem::path&xbe,const std::filesystem::path&files,std::size_t bsp)
    :PhysicsLiveWorldTu15(cache,xbe,files,bsp,std::make_shared<NativeWorldClock>()) {}
PhysicsLiveWorldTu15::PhysicsLiveWorldTu15(const Cache&cache,const std::filesystem::path&xbe,const std::filesystem::path&files,std::size_t bsp,
    std::shared_ptr<PhysicsLiveClockSource> clocks):impl_(std::make_unique<Impl>(cache,xbe,files,bsp,std::move(clocks))) {}
PhysicsLiveWorldTu15::PhysicsLiveWorldTu15(const Cache&cache,const std::filesystem::path&xbe,const std::filesystem::path&files,std::size_t bsp,
    std::shared_ptr<PhysicsLiveClockSource> clocks,std::shared_ptr<SourceExecutionInputs> inputs)
    :impl_(std::make_unique<Impl>(cache,xbe,files,bsp,clocks?std::move(clocks):std::make_shared<NativeWorldClock>(),std::move(inputs))) {}
PhysicsLiveWorldTu15::~PhysicsLiveWorldTu15(){
    if(impl_ && impl_->publication_held.load(std::memory_order_acquire))std::terminate();
    if(impl_){
        if(impl_->normalize_vector_diagnostics) {
            const auto &s=impl_->normalize_vector_stats;
            std::cerr<<"Native30BD0 stats: admitted="<<s.admitted<<" renderer="<<s.renderer_admitted
                <<" last=0x"<<std::hex<<s.last_admitted_site<<std::dec<<" refused=[";
            for(std::size_t n=0;n<s.refused.size();++n)std::cerr<<(n?",":"")<<s.refused[n];
            std::cerr<<"] attempts="<<s.attempts<<'\n';
            std::cerr<<"Native30BD0 policy refusals: [";
            for(std::size_t n=0;n<impl_->normalize_policy_refusals.size();++n)
                std::cerr<<(n?",":"")<<impl_->normalize_policy_refusals[n];
            std::cerr<<"] owner="<<impl_->normalize_owner_refusals<<'\n';
            for(std::size_t i=0;i<s.renderer_sites.size();++i) {
                const auto &site=s.renderer_sites[i];
                if(!site.admitted&&std::ranges::all_of(site.refused,[](auto n){return n==0;}))continue;
                std::cerr<<"Native30BD0 renderer site: pc=0x"<<std::hex<<native_tu15_normalize_renderer_sites[i]
                    <<" admitted="<<std::dec<<site.admitted<<" vector=0x"<<std::hex<<site.last_refused_vector
                    <<" stack=0x"<<site.last_refused_stack<<std::dec<<" reason="<<unsigned(site.last_refusal)<<" refused=[";
                for(std::size_t n=0;n<site.refused.size();++n)std::cerr<<(n?",":"")<<site.refused[n];
                std::cerr<<"] first="<<site.first_admitted_ordinal<<" last="<<site.last_admitted_ordinal<<'\n';
            }
            for(std::size_t i=0;i<impl_->normalize_required_sites.size();++i)
                if(impl_->normalize_required_sites[i])std::cerr<<"Native30BD0 required site: pc=0x"<<std::hex
                    <<(i<native_tu15_normalize_renderer_sites.size()?native_tu15_normalize_renderer_sites[i]:0u)
                    <<std::dec<<" entered="<<impl_->normalize_required_sites[i]<<'\n';
        }
        native_lift_scalar_activity_reset_tu15(impl_->bank);
        native_vehicle_rate_activity_reset_tu15(impl_->bank);
        native_constraint_schema_emitter_activity_reset_tu15(impl_->bank);
        impl_->main_receipts.close();
    }
}
SourceRuntimeMemory&PhysicsLiveWorldTu15::memory(){Impl::PublicCall active(*impl_,false);return impl_->bank;}
const SourceRuntimeResources &PhysicsLiveWorldTu15::runtime_resources()const {
    Impl::PublicCall active(*impl_,false);impl_->require_executor();return impl_->resources;
}
NativeTu15PhysicsFrameExecutionStats PhysicsLiveWorldTu15::native_physics_frame_activity() const {
    Impl::PublicCall active(*impl_,false);impl_->require_executor();auto result=impl_->native_physics_frames;
    result.native_breakable_contact_calls=impl_->breakable_contact_damage_stats.calls;
    result.native_breakable_damage_records=impl_->breakable_contact_damage_stats.calls-impl_->breakable_contact_damage_stats.below_threshold;
    const auto&look_pipeline=impl_->native_look_pipeline;
    result.native_look_update_attempts=look_pipeline.attempts;
    result.native_look_update_calls=look_pipeline.completed;
    result.native_look_update_refusals=look_pipeline.refusals;
    result.native_look_update_context_calls=look_pipeline.controller.context.calls;
    result.native_look_update_context_refusals=look_pipeline.controller.context.refusals;
    result.native_look_update_camera_calls=look_pipeline.camera.calls;
    result.native_look_update_camera_completions=look_pipeline.camera.completed;
    result.native_look_update_camera_onfoot_calls=look_pipeline.camera.on_foot;
    result.native_look_update_camera_marker_calls=look_pipeline.camera.markers;
    result.native_look_update_marker_calls=look_pipeline.marker_calls;
    result.native_look_update_angle_calls=look_pipeline.angles.calls;
    result.native_look_update_angle_completions=look_pipeline.angles.completed;
    result.native_look_update_angle_refusals=look_pipeline.angles.refusals;
    result.native_look_update_query_refusals=look_pipeline.query_refusals;
    result.native_look_update_marker_observer_refusals=look_pipeline.marker_observer_refusals;
    const auto&camera_query=look_pipeline.scene_queries;
    result.native_camera_query_attempts=camera_query.attempts;
    result.native_camera_query_calls=camera_query.completed;
    result.native_camera_query_refusals=camera_query.refusals;
    result.native_camera_query_resource_refusals=camera_query.resource_refusals;
    result.native_camera_query_unknown_owners=camera_query.unknown_owners();
    result.native_camera_query_bsp_calls=camera_query.query.bsp_calls;
    result.native_camera_query_bsp_hits=camera_query.query.bsp_hits;
    result.native_camera_query_cluster_visits=camera_query.query.cluster_visits;
    result.native_camera_query_instanced_attempts=camera_query.instanced.attempts;
    result.native_camera_query_instanced_calls=camera_query.instanced.completed;
    result.native_camera_query_instanced_refusals=camera_query.instanced.refusals;
    result.native_camera_query_mopp_calls=camera_query.instanced.traversal.completed;
    result.native_camera_query_mopp_opcodes=camera_query.instanced.traversal.opcodes;
    result.native_camera_query_mopp_leaves=camera_query.instanced.traversal.leaves;
    result.native_camera_query_primitive_calls=camera_query.instanced.instance.completed;
    result.native_camera_query_primitive_hits=camera_query.instanced.instance.hits;
    result.native_camera_query_dynamic_calls=camera_query.dynamic.completed;
    result.native_camera_query_dynamic_ray_calls=camera_query.dynamic.ray_calls;
    result.native_camera_query_unprovided_reads=camera_query.instanced.scene.setup.unprovided_reads;
    result.native_camera_query_unprovided_writes=camera_query.instanced.scene.setup.unprovided_writes;
    result.native_look_update_fp_refusals=look_pipeline.unsupported_fp_domains;
    const auto&look_reorientation=impl_->native_look_reorientation;
    result.native_look_reorientation_attempts=look_reorientation.attempts;
    result.native_look_reorientation_calls=look_reorientation.completed;
    result.native_look_reorientation_refusals=look_reorientation.refusals;
    result.native_look_reorientation_kernel_calls=look_reorientation.reorientation.calls;
    result.native_look_reorientation_kernel_refusals=look_reorientation.reorientation.refusals;
    result.native_look_reorientation_yaw_wraps=look_reorientation.reorientation.yaw_wraps;
    const auto&bsp_associations=impl_->native_bsp_associations;
    result.native_bsp_association_attempts=impl_->native_bsp_association_dispatches;
    result.native_bsp_association_calls=bsp_associations.completed;
    result.native_bsp_association_refusals=impl_->native_bsp_association_refusals;
    result.native_bsp_association_kernel_entries=bsp_associations.attempts;
    result.native_bsp_association_kernel_refusals=bsp_associations.refusals;
    result.native_bsp_association_iterator_calls=bsp_associations.iterator_calls;
    result.native_bsp_association_reset_objects=bsp_associations.reset_objects;
    result.native_bsp_association_association_records=bsp_associations.association_records;
    result.native_bsp_association_matched_objects=bsp_associations.matched_objects;
    result.native_bsp_association_excluded_objects=bsp_associations.excluded_objects;
    result.native_bsp_association_resource_refusals=impl_->native_bsp_association_resource_refusals;
    const auto&look_initialization=impl_->native_look_initialization;
    result.native_look_initialization_attempts=look_initialization.attempts+impl_->native_remote_look_birth_initialization.attempts+impl_->native_input_collection_look_initialization.attempts;
    result.native_look_initialization_calls=look_initialization.completed+impl_->native_remote_look_birth_initialization.completed+impl_->native_input_collection_look_initialization.completed;
    result.native_look_initialization_refusals=look_initialization.refusals+impl_->native_remote_look_birth_initialization.refusals+impl_->native_input_collection_look_initialization.refusals;
    result.native_look_initialization_cleared_records=look_initialization.initialization.cleared_records+impl_->native_remote_look_birth_initialization.initialization.cleared_records+impl_->native_input_collection_look_initialization.initialization.cleared_records;
    result.native_look_initialization_unit_directions=look_initialization.initialization.unit_directions+impl_->native_remote_look_birth_initialization.initialization.unit_directions+impl_->native_input_collection_look_initialization.initialization.unit_directions;
    result.native_look_initialization_unchanged=look_initialization.initialization.unchanged+impl_->native_remote_look_birth_initialization.initialization.unchanged+impl_->native_input_collection_look_initialization.initialization.unchanged;
    result.native_look_initialization_remote_birth_attempts=impl_->native_remote_look_birth_initialization.attempts;
    result.native_look_initialization_remote_birth_calls=impl_->native_remote_look_birth_initialization.completed;
    result.native_look_initialization_remote_birth_refusals=impl_->native_remote_look_birth_initialization.refusals;
    result.native_look_initialization_input_collection_attempts=impl_->native_input_collection_look_initialization.attempts;
    result.native_look_initialization_input_collection_calls=impl_->native_input_collection_look_initialization.completed;
    result.native_look_initialization_input_collection_refusals=impl_->native_input_collection_look_initialization.refusals;
    result.world_integrations=impl_->native_physics_integrations.world_integrations;
    result.island_integrations=impl_->native_physics_integrations.island.islands;
    result.native_force_calls=impl_->native_physics_integrations.island.native_force_calls;
    result.native_pose_calls=impl_->native_physics_integrations.native_pose_calls;
    result.native_deactivation_calls=impl_->native_physics_integrations.native_deactivation_calls;
    result.native_kinematic_pose_calls=impl_->native_physics_integrations.native_kinematic_pose_calls;
    result.native_fixed_pose_calls=impl_->native_physics_integrations.native_fixed_pose_calls;
    result.native_prescribed_force_calls=impl_->native_physics_integrations.native_prescribed_force_calls;
    result.native_body_policy_calls=impl_->native_physics_integrations.native_body_policy_calls;
    const auto&flip=impl_->native_vehicle_flips.flip;
    result.native_vehicle_flip_handoff_attempts=impl_->native_vehicle_flip_handoffs.attempts;
    result.native_vehicle_flip_handoff_calls=impl_->native_vehicle_flip_handoffs.completed;
    result.native_vehicle_flip_handoff_refusals=impl_->native_vehicle_flip_handoffs.refusals;
    result.native_vehicle_flip_calls=flip.calls;
    result.native_vehicle_flip_flag_skips=flip.flag_skips;
    result.native_vehicle_flip_direction_skips=flip.direction_skips;
    result.native_vehicle_flip_timeouts=flip.timeouts;
    result.native_vehicle_flip_orientation_skips=flip.orientation_skips;
    result.native_vehicle_flip_get_calls=flip.get_calls;
    result.native_vehicle_flip_set_calls=flip.set_calls;
    result.native_vehicle_flip_completed=flip.completed;
    result.native_vehicle_flip_unbound_services=flip.unbound_getters+flip.unbound_setters;
    result.native_vehicle_flip_unqualified_owners=impl_->native_vehicle_flip_unqualified_owners;
    result.native_vehicle_flip_residual_calls=impl_->native_vehicle_flips.activation.residual_calls;
    const auto&features=impl_->native_contact_features_handoffs;
    result.native_contact_features_attempts=features.attempts;
    result.native_contact_features_calls=features.completed;
    result.native_contact_features_refusals=features.refusals;
    result.native_contact_features_source_calls={features.first_shape_calls,features.second_shape_calls};
    result.native_contact_features_owner_calls={features.swept_calls,features.soa_calls,features.box_calls,features.capsule_calls,features.polygon_calls,features.sphere_calls};
    const auto&simplex=impl_->native_simplex_helpers_handoffs;
    result.native_simplex_helpers_attempts=simplex.attempts;
    result.native_simplex_helpers_calls=simplex.completed;
    result.native_simplex_helpers_refusals=simplex.refusals;
    result.native_simplex_triangle_calls=simplex.triangle_calls;
    result.native_closest_segment_calls=simplex.segment_calls;
    result.native_simplex_helper_source_calls={simplex.triangle_30dad9_calls,simplex.triangle_30e3b6_calls,
        simplex.triangle_30eb85_calls,simplex.triangle_30ece2_calls,simplex.segment_30eacc_calls};
    const auto&gameplay_sleep=impl_->native_physics_integrations.gameplay_deactivation;
    result.native_gameplay_deactivation_calls=gameplay_sleep.calls;
    result.native_gameplay_deactivation_blocked=gameplay_sleep.blocked;
    result.native_gameplay_deactivation_vehicle_tests=gameplay_sleep.vehicle_tests;
    result.native_gameplay_deactivation_biped_tests=gameplay_sleep.biped_tests;
    result.native_gameplay_deactivation_body_policies=gameplay_sleep.body_policies;
    result.native_island_transition_calls=impl_->native_physics_integrations.native_island_transition_calls;
    result.native_array_growth_calls=impl_->native_physics_integrations.native_array_growth_calls;
    result.native_array_reserve_calls=impl_->native_physics_integrations.native_array_reserve_calls;
    result.native_array_pool_allocations=impl_->native_physics_integrations.native_array_pool_allocations;
    result.native_array_pool_releases=impl_->native_physics_integrations.native_array_pool_releases;
    result.native_world_collision_calls=impl_->native_physics_integrations.native_world_collision_calls;
    result.native_world_collision_listener_calls=impl_->native_physics_integrations.native_world_collision_listener_calls;
    result.native_island_collision_listener_calls=impl_->native_physics_integrations.native_island_collision_listener_calls;
    result.native_world_step_listener_calls=impl_->native_physics_integrations.native_world_step_listener_calls;
    result.native_island_step_listener_calls=impl_->native_physics_integrations.native_island_step_listener_calls;
    const auto&world_integration=impl_->native_physics_integrations;
    result.native_broad_phase_edge_attempts=world_integration.broad_phase_edges.attempts;
    result.native_broad_phase_edge_calls=world_integration.broad_phase_edges.completed;
    result.native_broad_phase_edge_refusals=world_integration.broad_phase_edges.refusals;
    result.native_broad_phase_edge_objects=world_integration.broad_phase_edges.edges.objects;
    result.native_broad_phase_edge_shifted_edges=world_integration.broad_phase_edges.edges.shifted_edges;
    result.native_broad_phase_edge_created_pairs=world_integration.broad_phase_edges.edges.created_pairs;
    result.native_broad_phase_edge_removed_pairs=world_integration.broad_phase_edges.edges.removed_pairs;
    result.native_broad_phase_edge_special_additions=world_integration.broad_phase_edges.edges.special_additions;
    result.native_broad_phase_edge_special_removals=world_integration.broad_phase_edges.edges.special_removals;
    result.native_broad_phase_edge_array_growths=world_integration.broad_phase_edges.edges.array_growths;

    const auto&world_activation=world_integration.world_activation;
    const auto&world_regroup=world_integration.island_regroup;
    result.native_world_regroup_constant_info_queries=world_regroup.constant_info_queries;
    result.native_world_regroup_extended_info_queries=world_regroup.extended_info_queries;
    result.native_world_regroup_attempts=world_regroup.attempts;
    result.native_world_regroup_calls=world_regroup.completed;
    result.native_world_regroup_refusals=world_regroup.refusals;
    result.native_world_regroup_active_visits=world_regroup.regroup.active_visits;
    result.native_world_regroup_flag_skips=world_regroup.regroup.flag_skips;
    result.native_world_regroup_fully_connected=world_regroup.regroup.fully_connected;
    result.native_world_regroup_empty_islands=world_regroup.regroup.empty_islands;
    result.native_world_regroup_created_islands=world_regroup.regroup.created_islands;
    result.native_world_regroup_moved_bodies=world_regroup.regroup.moved_bodies;
    result.native_world_regroup_compacted_bodies=world_regroup.regroup.compacted_bodies;
    result.native_world_regroup_moved_actions=world_regroup.regroup.moved_actions;
    result.native_world_regroup_moved_constraints=world_regroup.regroup.moved_constraints;
    result.native_world_regroup_moved_contacts=world_regroup.regroup.moved_contacts;
    result.native_world_regroup_retained_contacts=world_regroup.regroup.retained_contacts;
    result.native_world_regroup_graph_builds=world_regroup.regroup.partition.builds;
    result.native_world_regroup_edge_collections=world_regroup.regroup.edges.calls;
    result.native_world_regroup_array_growths=world_regroup.regroup.array_growths;
    result.native_world_regroup_group_allocations=world_regroup.regroup.partition.group_allocations;
    result.native_world_regroup_group_releases=world_regroup.regroup.partition.group_releases;
    result.native_world_regroup_temporary_constructors=world_regroup.regroup.lifetime.temporary_constructors;
    result.native_world_regroup_temporary_destructors=world_regroup.regroup.lifetime.temporary_destructors;
    result.native_world_regroup_pool_allocations=world_regroup.allocator.pool_allocations;
    result.native_world_regroup_pool_releases=world_regroup.allocator.pool_releases;
    result.native_world_regroup_unbound_services=world_regroup.regroup.unbound_services +
      world_regroup.regroup.lifetime.unbound_services +
      world_regroup.regroup.partition.unbound_services +
      world_regroup.regroup.edges.unbound_services +
      world_regroup.allocator.unbound_services +
      world_regroup.allocator.raw.unbound_services;
    result.native_world_merge_calls=world_integration.island_merge.calls;
    result.native_world_merge_contact_calls=world_integration.island_contact_merge.calls;
    result.native_world_merge_body_moves=world_integration.island_merge.moved_bodies;
    result.native_world_merge_constraint_moves=world_integration.island_merge.moved_constraints;
    result.native_world_merge_disposals=world_integration.island_lifetime.island_disposals;
    result.native_world_merge_refusals=world_integration.native_world_merge_refusals;
    result.native_world_merge_unbound_services=world_integration.island_merge.unbound_services+
      world_integration.island_contact_merge.unbound_services+world_integration.island_contact_merge.lifetime.unbound_services+
      world_integration.island_lifetime.unbound_services;
    result.native_body_deactivation_attempts=world_integration.body_deactivation.attempts;
    result.native_body_deactivation_calls=world_integration.body_deactivation.completed;
    result.native_body_deactivation_refusals=world_integration.body_deactivation.refusals;
    result.native_body_deactivation_deferred_bodies=world_integration.body_deactivation.listener.deferred_bodies;
    result.native_body_deactivation_array_growths=world_integration.body_deactivation.listener.array_growths;
    result.native_body_deactivation_property_queries=world_integration.body_deactivation.listener.property_queries;
    result.native_body_deactivation_motion_publications=world_integration.body_deactivation.listener.component_motion_publications;
    result.native_body_deactivation_unbound_services=world_integration.body_deactivation.listener.unbound_services;
    result.native_body_deactivation_motion_snapshot_calls=world_integration.body_deactivation.snapshots.calls;
    result.native_body_deactivation_motion_position_queries=world_integration.body_deactivation.snapshots.position_queries;
    result.native_body_deactivation_motion_disabled_bodies=world_integration.body_deactivation.snapshots.disabled_bodies;
    result.native_body_deactivation_motion_snapshot_stores=world_integration.body_deactivation.snapshots.stores;
    result.native_pair_discrete_attempts=world_integration.pair_discrete_query.attempts;
    result.native_pair_discrete_calls=world_integration.pair_discrete_query.completed;
    result.native_pair_discrete_refusals=world_integration.pair_discrete_query.refusals;
    result.native_pair_discrete_unbound_filters=world_integration.pair_discrete_query.unbound_filters;
    result.native_pair_discrete_unbound_motion_types=world_integration.pair_discrete_query.unbound_motion_types;
    result.native_pair_discrete_payload_filters=world_integration.pair_discrete_query.payload.calls;
    result.native_pair_discrete_motion_queries=world_integration.pair_discrete_query.payload.motion_queries;
    result.native_pair_island_wake_attempts=world_integration.pair_island_wake.attempts;
    result.native_pair_island_wake_calls=world_integration.pair_island_wake.completed;
    result.native_pair_island_wake_refusals=world_integration.pair_island_wake.refusals;
    result.native_world_activation_agent_factories=world_activation.native_agent_factories;
    result.native_world_activation_bound_factory_attempts=world_activation.native_bound_agent_factory_attempts;
    result.native_world_activation_bound_factory_calls=world_activation.native_bound_agent_factory_calls;
    result.native_world_activation_bound_factory_refusals=world_activation.native_bound_agent_factory_refusals;
    result.native_reversed_list_agent_destructor_attempts=world_integration.reversed_list_agent_destructor.attempts;
    result.native_reversed_list_agent_destructor_calls=world_integration.reversed_list_agent_destructor.completed;
    result.native_reversed_list_agent_destructor_refusals=world_integration.reversed_list_agent_destructor.refusals;
    result.native_reversed_list_agent_destructor_unqualified_owners=world_integration.reversed_list_agent_destructor.native_only.refused;
    result.native_reversed_list_agent_destructor_refused_owners=world_integration.reversed_list_agent_destructor.native_only.owners;
    result.native_pair_deletion_attempts=world_integration.pair_deletion.attempts;
    result.native_pair_deletion_calls=world_integration.pair_deletion.completed;
    result.native_pair_deletion_refusals=world_integration.pair_deletion.refusals;
    result.native_pair_deletion_agent_cleanups=world_integration.pair_deletion.agent_cleanups;
    result.native_pair_deletion_manager_releases=world_integration.pair_deletion.manager_releases;
    result.native_pair_deletion_unqualified_owners=world_integration.pair_deletion.unqualified_owners;
    result.native_pair_deletion_nested_refusals=world_integration.pair_deletion_scope.refused;
    result.native_pair_deletion_refused_owners=world_integration.pair_deletion_scope.owners;
    result.native_world_activation_calls=world_integration.native_world_activation_calls;
    result.native_world_activation_refusals=world_integration.native_world_activation_refusals;
    result.native_world_activation_body_updates=world_activation.services.body_updates;
    result.native_world_activation_constraint_rows=world_activation.body_constraints.rows;
    result.native_world_activation_residual_calls=world_activation.residual_calls;
    const auto&velocity=impl_->native_object_velocity_transport;
    result.native_object_velocity_handoff_attempts=impl_->native_object_velocity_handoffs.attempts;
    result.native_object_velocity_handoff_calls=impl_->native_object_velocity_handoffs.completed;
    result.native_object_velocity_handoff_refusals=impl_->native_object_velocity_handoffs.refusals;
    result.native_object_velocity_calls=velocity.completed;
    result.native_object_velocity_refusals=velocity.refusals;
    result.native_object_velocity_unqualified_owners=velocity.unqualified_owner_calls;
    result.native_object_velocity_body_wakes=velocity.binding.activation.body_calls;
    result.native_object_velocity_island_wakes=velocity.binding.activation.island_calls;
    result.native_object_velocity_agent_factories=velocity.binding.native_agent_factories;
    result.native_object_velocity_pool_allocations=velocity.binding.native_pool_allocations;
    result.native_object_velocity_unconverted_factories=velocity.binding.unconverted_agent_factories;
    result.native_object_velocity_unconverted_getters=velocity.binding.unconverted_shape_type_getters+velocity.binding.unconverted_motion_type_getters+velocity.binding.unconverted_policy_type_getters;
    result.native_object_velocity_residual_calls=velocity.binding.residual_calls;
    result.native_object_velocity_residual_owners=velocity.binding.residual_owners;
    result.native_object_velocity_constraint_updates=velocity.binding.body_constraints.calls;
    result.native_object_velocity_constraint_flag_skips=velocity.binding.body_constraints.flag_skips;
    result.native_object_velocity_constraint_empty_banks=velocity.binding.body_constraints.empty_banks;
    result.native_object_velocity_constraint_rows=velocity.binding.body_constraints.rows;
    result.native_object_velocity_constraint_unbound_services=velocity.binding.body_constraints.unbound_services;
    result.native_object_velocity_constraint_lookup_calls=velocity.binding.constraint_lookup.calls;
    result.native_object_velocity_constraint_capacity_calls=velocity.binding.constraint_capacity.calls;
    result.native_object_velocity_constraint_unbound_removals=velocity.binding.constraint_capacity.unbound_removals;
    const auto&removal=velocity.binding.constraint_removal;
    const auto&flip_removal=impl_->native_vehicle_flips.activation.constraint_removal;
    const auto&creation=velocity.binding.constraint_creation;
    const auto&flip_creation=impl_->native_vehicle_flips.activation.constraint_creation;
    const auto&handles=velocity.binding.constraint_runtime_handles;
    const auto&flip_handles=impl_->native_vehicle_flips.activation.constraint_runtime_handles;
    const auto&destruction=velocity.binding.constraint_handle_destruction;
    const auto&flip_destruction=impl_->native_vehicle_flips.activation.constraint_handle_destruction;
    result.native_constraint_creation_calls=creation.calls+flip_creation.calls+
      world_activation.constraint_creation.calls;
    result.native_constraint_created=creation.created+flip_creation.created+
      world_activation.constraint_creation.created;
    result.native_constraint_creation_allocations=creation.allocations+flip_creation.allocations+
      world_activation.constraint_creation.allocations;
    result.native_constraint_normalize_calls=creation.normalize.calls+flip_creation.normalize.calls+
      world_activation.constraint_creation.normalize.calls;
    result.native_constraint_local_point_calls=creation.points.calls+flip_creation.points.calls+
      world_activation.constraint_creation.points.calls;
    result.native_constraint_creation_storage_refusals=velocity.binding.unavailable_constraint_creation_storage+
      impl_->native_vehicle_flips.activation.unavailable_constraint_creation_storage+
      world_activation.unavailable_constraint_creation_storage;
    result.native_constraint_creation_numerical_refusals=creation.unsupported_numerical_profiles+
      flip_creation.unsupported_numerical_profiles+
      world_activation.constraint_creation.unsupported_numerical_profiles;
    result.native_constraint_handle_calls=handles.calls+flip_handles.calls+
      world_activation.constraint_runtime_handles.calls;
    result.native_constraint_valid_handles=handles.valid_handles+flip_handles.valid_handles+
      world_activation.constraint_runtime_handles.valid_handles;
    result.native_constraint_retained_handle_marks=handles.retained_marks+flip_handles.retained_marks+
      world_activation.constraint_runtime_handles.retained_marks;
    result.native_constraint_handle_unbound_services=handles.unbound_tag_value_calls+handles.unbound_destroy_calls+
      flip_handles.unbound_tag_value_calls+flip_handles.unbound_destroy_calls+
      destruction.tagged_values.unbound_tag_value_calls+destruction.tagged_values.unbound_destroy_calls+
      flip_destruction.tagged_values.unbound_tag_value_calls+flip_destruction.tagged_values.unbound_destroy_calls+
      world_activation.constraint_runtime_handles.unbound_tag_value_calls+world_activation.constraint_runtime_handles.unbound_destroy_calls+world_activation.constraint_handle_destruction.tagged_values.unbound_tag_value_calls+world_activation.constraint_handle_destruction.tagged_values.unbound_destroy_calls;
    result.native_constraint_handle_destruction_calls=destruction.calls+flip_destruction.calls+
      world_activation.constraint_handle_destruction.calls;
    result.native_constraint_handle_row_deletions=destruction.row_deletions+flip_destruction.row_deletions+
      world_activation.constraint_handle_destruction.row_deletions;
    result.native_constraint_event_deletions=destruction.event_deletions+flip_destruction.event_deletions+
      world_activation.constraint_handle_destruction.event_deletions;
    result.native_constraint_object_detaches=destruction.detaches+flip_destruction.detaches+
      world_activation.constraint_handle_destruction.detaches;
    result.native_constraint_child_unbound_services=destruction.unbound_child_unlinks+destruction.unbound_child_deletions+
      flip_destruction.unbound_child_unlinks+flip_destruction.unbound_child_deletions+
      world_activation.constraint_handle_destruction.unbound_child_unlinks+world_activation.constraint_handle_destruction.unbound_child_deletions;
    result.native_constraint_tag_value_calls=velocity.binding.constraint_tag_values.calls+
      impl_->native_vehicle_flips.activation.constraint_tag_values.calls+
      world_activation.constraint_tag_values.calls;
    result.native_constraint_tag_value_publications=velocity.binding.constraint_tag_values.publications+
      impl_->native_vehicle_flips.activation.constraint_tag_values.publications+
      world_activation.constraint_tag_values.publications;
    result.native_gameplay_policy_destructions=velocity.binding.body_policy.gameplay_destructions+
      impl_->native_vehicle_flips.activation.body_policy.gameplay_destructions+
      impl_->native_physics_integrations.inactive_island_policy.gameplay_destructions+
      world_activation.body_policy.gameplay_destructions;
    const auto&effect_selection=velocity.binding.constraint_effect_selector;
    const auto&flip_effect_selection=impl_->native_vehicle_flips.activation.constraint_effect_selector;
    result.native_constraint_effect_selection_calls=effect_selection.calls+flip_effect_selection.calls+
      world_activation.constraint_effect_selector.calls;
    result.native_constraint_effect_selected_rows=effect_selection.selected_rows+flip_effect_selection.selected_rows+
      world_activation.constraint_effect_selector.selected_rows;
    result.native_constraint_effect_camera_tests=effect_selection.camera_tests+flip_effect_selection.camera_tests+
      world_activation.constraint_effect_selector.camera_tests;
    result.native_constraint_effect_distance_refusals=effect_selection.distance_refusals+flip_effect_selection.distance_refusals+
      world_activation.constraint_effect_selector.distance_refusals;
    result.native_constraint_effect_unknown_constants=effect_selection.unknown_constant_targets+flip_effect_selection.unknown_constant_targets+
      world_activation.constraint_effect_selector.unknown_constant_targets;
    const auto&runtime=velocity.binding.constraint_runtime_update;
    const auto&flip_runtime=impl_->native_vehicle_flips.activation.constraint_runtime_update;
    result.native_constraint_runtime_calls=runtime.calls+flip_runtime.calls+
      world_activation.constraint_runtime_update.calls;
    result.native_constraint_runtime_counter_updates=runtime.counter_updates+flip_runtime.counter_updates+
      world_activation.constraint_runtime_update.counter_updates;
    result.native_constraint_runtime_state_updates=runtime.state_updates+flip_runtime.state_updates+
      world_activation.constraint_runtime_update.state_updates;
    result.native_constraint_runtime_geometry_updates=runtime.geometry_updates+flip_runtime.geometry_updates+
      world_activation.constraint_runtime_update.geometry_updates;
    result.native_constraint_runtime_effect_selections=runtime.effect_selections+flip_runtime.effect_selections+
      world_activation.constraint_runtime_update.effect_selections;
    result.native_constraint_runtime_effect_publications=runtime.effect_publications+flip_runtime.effect_publications+
      world_activation.constraint_runtime_update.effect_publications;
    result.native_constraint_runtime_handle_creations=runtime.handle_creations+flip_runtime.handle_creations+
      world_activation.constraint_runtime_update.handle_creations;
    result.native_constraint_runtime_storage_refusals=velocity.binding.unavailable_constraint_runtime_storage+
      impl_->native_vehicle_flips.activation.unavailable_constraint_runtime_storage+
      world_activation.unavailable_constraint_runtime_storage;
    result.native_constraint_runtime_profile_refusals=velocity.binding.unqualified_constraint_runtime_profiles+
      impl_->native_vehicle_flips.activation.unqualified_constraint_runtime_profiles+
      runtime.unsupported_profiles+flip_runtime.unsupported_profiles+
      world_activation.unqualified_constraint_runtime_profiles+world_activation.constraint_runtime_update.unsupported_profiles;
    result.native_constraint_runtime_unbound_services=runtime.unbound_effect_selections+runtime.unbound_effect_publications+
      runtime.unbound_handle_creations+runtime.handles.unbound_tag_value_calls+runtime.handles.unbound_destroy_calls+
      flip_runtime.unbound_effect_selections+flip_runtime.unbound_effect_publications+
      flip_runtime.unbound_handle_creations+flip_runtime.handles.unbound_tag_value_calls+flip_runtime.handles.unbound_destroy_calls+
      world_activation.constraint_runtime_update.unbound_effect_selections+world_activation.constraint_runtime_update.unbound_effect_publications+world_activation.constraint_runtime_update.unbound_handle_creations+world_activation.constraint_runtime_update.handles.unbound_tag_value_calls+world_activation.constraint_runtime_update.handles.unbound_destroy_calls;
    result.native_constraint_removal_calls=removal.calls+flip_removal.calls+
      world_activation.constraint_removal.calls;
    result.native_constraint_instance_deletions=removal.instance_deletions+flip_removal.instance_deletions+
      world_activation.constraint_removal.instance_deletions;
    result.native_constraint_list_removals=removal.list_removals+flip_removal.list_removals+
      world_activation.constraint_removal.list_removals;
    result.native_constraint_local_releases=removal.local_references+flip_removal.local_references+
      world_activation.constraint_removal.local_references;
    result.native_constraint_global_releases=removal.global_references+flip_removal.global_references+
      world_activation.constraint_removal.global_references;
    result.native_constraint_unbound_handle_releases=removal.unbound_handle_releases+flip_removal.unbound_handle_releases+
      world_activation.constraint_removal.unbound_handle_releases;
    result.native_constraint_unbound_runtime_removals=removal.unbound_runtime_removals+
      removal.reference.unbound_runtime_removals+flip_removal.unbound_runtime_removals+
      flip_removal.reference.unbound_runtime_removals+creation.reference.unbound_runtime_removals+
      flip_creation.reference.unbound_runtime_removals+
      world_activation.constraint_removal.unbound_runtime_removals+world_activation.constraint_removal.reference.unbound_runtime_removals+world_activation.constraint_creation.reference.unbound_runtime_removals;

    result.native_object_velocity_payload_predicates=velocity.binding.payload_filter.calls;
    result.native_object_velocity_manager_factories=velocity.binding.native_manager_factories;
    result.native_object_velocity_manager_constructors=velocity.binding.managers.constructors;
    result.native_object_velocity_manager_registrations=velocity.binding.managers.registrations;
    result.native_object_velocity_unconverted_managers=velocity.binding.unconverted_manager_factories;
    result.native_object_velocity_policy_calls=velocity.binding.body_policy.calls;
    result.native_object_velocity_policy_constructors=velocity.binding.body_policy.constructors;
    result.native_object_velocity_policy_bounds=velocity.binding.body_policy.shape_bounds_calls;
    result.native_object_velocity_unconverted_policy_types=velocity.binding.body_policy.unconverted_type_queries;
    result.native_object_velocity_unconverted_policy_destructions=velocity.binding.body_policy.unconverted_destructions;
    result.native_object_velocity_policy_bounds_owners=velocity.binding.native_policy_bounds_owners;
    result.native_object_velocity_unconverted_bounds_owners=velocity.binding.unconverted_policy_bounds_owners;

    const auto&contact_entities=impl_->native_physics_integrations.contact_entities;
    result.native_contact_body_attempts=world_integration.contact_body.attempts;
    result.native_contact_body_calls=world_integration.contact_body.completed;
    result.native_contact_body_refusals=world_integration.contact_body.refusals;
    result.native_contact_body_point_queries=world_integration.contact_body.update.point_queries;
    result.native_contact_body_property_queries=world_integration.contact_body.update.property_queries;
    result.native_contact_body_motion_type_queries=world_integration.contact_body.update.motion_type_queries;
    result.native_contact_body_point_velocity_queries=world_integration.contact_body.update.point_velocity_queries;
    result.native_contact_body_impulse_requests=world_integration.contact_body.update.impulse_requests;
    result.native_contact_body_wake_attempts=world_integration.contact_body_wake_attempts;
    result.native_contact_body_wake_calls=world_integration.contact_body_wake_calls;
    result.native_contact_body_wake_refusals=world_integration.contact_body_wake_refusals;
    result.native_contact_body_unqualified_owners=world_integration.contact_body.update.unqualified_services+world_integration.contact_body.native_only.refused+world_integration.contact_body_wake_unqualified_owners;
    result.native_contact_body_unsupported_fp_profiles=world_integration.contact_body.update.unsupported_fp_profiles;
    result.native_contact_body_refused_owners=world_integration.contact_body.update.unqualified_owners;
    for(const auto&[owner,count]:world_integration.contact_body.native_only.owners)
      result.native_contact_body_refused_owners[owner]+=count;
    for(const auto&[owner,count]:world_integration.contact_body_wake_refused_owners)
      result.native_contact_body_refused_owners[owner]+=count;
    result.native_main_heap_release_attempts=world_integration.main_heap_release.attempts;
    result.native_main_heap_release_calls=world_integration.main_heap_release.completed;
    result.native_main_heap_release_refusals=world_integration.main_heap_release.refusals;
    result.native_main_heap_release_wrapper_calls=world_integration.main_heap_release.kernel.wrapper_calls;
    result.native_main_heap_release_ledger_calls=world_integration.main_heap_release.kernel.ledger_calls;
    result.native_main_heap_release_visited=world_integration.main_heap_release.kernel.visited;
    result.native_main_heap_release_matches=world_integration.main_heap_release.kernel.matched;
    result.native_main_heap_release_moved_rows=world_integration.main_heap_release.kernel.moved_rows;
    result.native_main_heap_release_kernel_completed=world_integration.main_heap_release.kernel.completed;
    result.native_main_heap_release_unbound_services=world_integration.main_heap_release.kernel.unbound_services;
    result.native_main_heap_release_refused_owners=world_integration.main_heap_release.kernel.unbound_owners;
    result.native_contact_entity_calls=contact_entities.calls;
    result.native_contact_entity_missing_body_pairs=contact_entities.missing_body_pairs;
    result.native_contact_entity_property_queries=contact_entities.property_queries;
    result.native_contact_entity_disabled_components=contact_entities.disabled_components;
    result.native_contact_entity_dispatch_calls=contact_entities.dispatch_calls;
    const auto&inactive_cleanup=impl_->native_physics_integrations.inactive_island_cleanup;
    result.native_inactive_island_cleanup_calls=inactive_cleanup.calls;
    result.native_inactive_island_agent_invalidations=inactive_cleanup.invalidated_agents;
    result.native_inactive_island_manager_invalidations=inactive_cleanup.invalidated_managers;
    result.native_inactive_island_cleared_pairs=inactive_cleanup.cleared_pairs;
    result.native_inactive_island_policy_queries=inactive_cleanup.policy_queries;
    result.native_inactive_island_policy_selections=inactive_cleanup.policy_selections;
    result.native_inactive_island_native_policy_calls=impl_->native_physics_integrations.inactive_island_policy.calls;
    result.native_inactive_island_policy_residuals=impl_->native_physics_integrations.inactive_island_policy_kind_residuals+
      impl_->native_physics_integrations.inactive_island_policy.unconverted_type_queries+
      impl_->native_physics_integrations.inactive_island_policy.unconverted_destructions+
      impl_->native_physics_integrations.inactive_island_policy.base_lock_releases;
    result.native_inactive_island_cleanup_refusals=impl_->native_physics_integrations.native_inactive_island_cleanup_refusals;
    const auto&contact_processor=impl_->native_physics_integrations.contact_processor;
    result.native_contact_processor_calls=contact_processor.calls;
    result.native_contact_processor_contacts=contact_processor.contacts;
    result.native_contact_processor_candidate_rows=contact_processor.candidate_rows;
    result.native_contact_processor_matched_rows=contact_processor.matched_rows;
    result.native_contact_processor_updates=contact_processor.updates;
    const auto&completion=impl_->native_physics_integrations.contact_completion;
    result.native_contact_completion_calls=completion.calls;
    result.native_contact_completion_contacts=completion.copied_contacts;
    result.native_contact_completion_world_notifications=completion.world_notifications;
    result.native_contact_completion_body_notifications=completion.body_notifications;
    result.native_contact_completion_custom_callbacks=completion.custom_callbacks;
    result.native_contact_completion_null_entries_removed=completion.null_entries_removed;
    const auto&references=impl_->native_physics_integrations.body_references;
    result.native_body_reference_calls=references.calls;
    result.native_body_reference_cohorts=references.cohorts;
    result.native_body_reference_moved_entries=references.moved_entries;
    result.native_body_reference_reserves=references.reserves;
    const auto&deferred=impl_->native_physics_integrations.deferred;
    result.native_deferred_operation_calls=deferred.operation_calls;
    result.native_deferred_action_calls=deferred.action_calls;
    result.native_deferred_delete_calls=deferred.delete_calls;
    result.native_deferred_update_calls=deferred.update_calls;
    result.native_deferred_merges=deferred.merges;
    result.native_deferred_body_removals=deferred.body_removals;
    result.native_deferred_update_removals=deferred.update_removals;
    result.native_deferred_reference_releases=deferred.reference_releases;
    result.native_deferred_destructions=deferred.destructions;
    result.native_constraint_calls=impl_->native_physics_integrations.native_constraint_calls;
    result.native_dynamic_accumulator_calls=impl_->native_physics_integrations.native_dynamic_accumulator_calls;
    result.native_constraint_setup_calls=impl_->native_physics_integrations.native_constraint_setup_calls;
    result.native_island_collision_calls=impl_->native_physics_integrations.native_island_collision_calls;
    const auto&agents=impl_->native_physics_integrations.island_agents;
    result.native_island_agent_flag_clear_calls=agents.flag_clear_calls;
    result.native_island_agent_flag_set_calls=agents.flag_set_calls;
    result.native_island_agent_process_calls=agents.process_calls;
    result.native_island_agent_finish_calls=agents.finish_calls;
    result.native_island_contact_minimum_calls=agents.native_minimum_calls;
    result.native_island_contact_time_calls=agents.advance_time_calls;
    result.native_island_contact_buffers_constructed=agents.constructed_buffers;
    result.native_island_contact_buffers_destroyed=agents.destroyed_buffers;
    const auto&advance=impl_->native_physics_integrations.contact_advance;
    const auto&cached=impl_->native_physics_integrations.cached_motion;
    result.native_cached_motion_calls=cached.calls;
    result.native_cached_motion_rewinds=cached.rewinds;
    result.native_cached_motion_advances=cached.advances;
    result.native_contact_fixed_motion_calls=impl_->native_physics_integrations.native_contact_fixed_motion_calls;
    result.contact_motion_residual_calls=impl_->native_physics_integrations.contact_motion_residual_calls;
    result.native_contact_advance_calls=advance.calls;
    result.native_contact_advance_motion_calls=advance.motion_calls;
    result.native_contact_advance_process_calls=advance.process_calls;
    result.native_contact_advance_single_iterations=advance.single_motion_iterations;
    result.native_contact_advance_paired_iterations=advance.paired_motion_iterations;
    result.native_contact_advance_negative_single_restores=advance.negative_single_restores;
    result.native_contact_advance_negative_paired_restores=advance.negative_paired_restores;
    result.native_motion_commit_calls=impl_->native_physics_integrations.native_motion_commit_calls;
    result.native_motion_commit_kinds=impl_->native_physics_integrations.native_motion_commit_kinds;
    result.native_broad_phase_calls=impl_->native_physics_integrations.native_broad_phase_calls;
    result.native_pair_consumer_attempts=impl_->native_physics_integrations.native_pair_consumer_attempts;
    result.native_pair_consumer_calls=impl_->native_physics_integrations.native_pair_consumer_calls;
    result.native_pair_consumer_refusals=impl_->native_physics_integrations.native_pair_consumer_refusals;
    result.native_pair_consumer_nonempty_calls=impl_->native_physics_integrations.native_pair_consumer_nonempty_calls;
    result.native_pair_consumer_filter_calls=impl_->native_physics_integrations.native_pair_consumer_filter_calls;
    result.native_pair_consumer_create_calls=impl_->native_physics_integrations.native_pair_consumer_create_calls;
    result.native_phantom_pair_create_notifications=impl_->native_physics_integrations.native_phantom_pair_create_notifications;
    result.native_phantom_added_listener_attempts=impl_->native_physics_integrations.native_phantom_added_listener_attempts;
    result.native_phantom_added_listener_calls=impl_->native_physics_integrations.native_phantom_added_listener_calls;
    result.native_phantom_added_listener_refusals=impl_->native_physics_integrations.native_phantom_added_listener_refusals;
    result.native_phantom_added_components_marked=impl_->native_physics_integrations.native_phantom_added_components_marked;
    result.native_phantom_added_protection_queries=impl_->native_physics_integrations.native_phantom_added_protection_queries;
    result.native_phantom_added_objects_protected=impl_->native_physics_integrations.native_phantom_added_objects_protected;
    result.native_phantom_added_delete_requests=impl_->native_physics_integrations.native_phantom_added_delete_requests;
    result.native_phantom_added_unqualified_deletions=impl_->native_physics_integrations.native_phantom_added_unqualified_deletions;
    result.native_phantom_object_deletion_attempts=impl_->native_physics_integrations.native_phantom_object_deletion_attempts;
    result.native_phantom_object_deletion_calls=impl_->native_physics_integrations.native_phantom_object_deletion_calls;
    result.native_phantom_object_deletion_refusals=impl_->native_physics_integrations.native_phantom_object_deletion_refusals;
    result.native_phantom_object_deletion_unbound_services=impl_->native_physics_integrations.native_phantom_object_deletion_unbound_services;
    result.native_phantom_object_detachment_calls=impl_->native_physics_integrations.native_phantom_object_detachment_calls;
    result.native_phantom_object_detachment_objects=impl_->native_physics_integrations.native_phantom_object_detachment_objects;
    result.native_phantom_object_detachment_refusals=impl_->native_physics_integrations.native_phantom_object_detachment_refusals;
    result.native_phantom_object_spatial_queries=impl_->native_physics_integrations.native_phantom_object_spatial_queries;
    result.native_phantom_object_tracking_clears=impl_->native_physics_integrations.native_phantom_object_tracking_clears;
    result.native_phantom_object_player_clears=impl_->native_physics_integrations.native_phantom_object_player_clears;
    result.native_phantom_object_schedule_updates=impl_->native_physics_integrations.native_phantom_object_schedule_updates;
    result.native_phantom_object_reference_clears=impl_->native_physics_integrations.native_phantom_object_reference_clears;
    result.native_phantom_object_spatial_flag_queries=impl_->native_physics_integrations.native_phantom_object_spatial_flag_queries;
    result.native_phantom_object_spatial_packets=impl_->native_physics_integrations.native_phantom_object_spatial_packets;
    result.native_phantom_object_spatial_chain_updates=impl_->native_physics_integrations.native_phantom_object_spatial_chain_updates;
    result.native_phantom_object_spatial_chain_rows=impl_->native_physics_integrations.native_phantom_object_spatial_chain_rows;
    result.native_phantom_object_spatial_record_searches=impl_->native_physics_integrations.native_phantom_object_spatial_record_searches;
    result.native_phantom_object_spatial_searched_rows=impl_->native_physics_integrations.native_phantom_object_spatial_searched_rows;
    result.native_phantom_object_spatial_matched_rows=impl_->native_physics_integrations.native_phantom_object_spatial_matched_rows;
    result.native_phantom_object_spatial_missing_rows=impl_->native_physics_integrations.native_phantom_object_spatial_missing_rows;
    result.native_phantom_object_spatial_word_copies=impl_->native_physics_integrations.native_phantom_object_spatial_word_copies;
    result.native_phantom_object_spatial_byte_copies=impl_->native_physics_integrations.native_phantom_object_spatial_byte_copies;
    result.native_phantom_object_spatial_zero_copies=impl_->native_physics_integrations.native_phantom_object_spatial_zero_copies;
    result.native_phantom_pair_create_unqualified_owners=impl_->native_physics_integrations.native_phantom_pair_create_unqualified_owners;
    result.native_phantom_pair_create_simple_adds=impl_->native_physics_integrations.native_phantom_pair_create_simple_adds;
    result.native_phantom_pair_create_complex_adds=impl_->native_physics_integrations.native_phantom_pair_create_complex_adds;
    result.native_pair_consumer_delete_calls=impl_->native_physics_integrations.native_pair_consumer_delete_calls;
    result.native_pair_consumer_unqualified_services=impl_->native_physics_integrations.native_pair_consumer_unqualified_services;
    result.native_pair_consumer_owned_allocations=impl_->native_physics_integrations.native_pair_consumer_owned_allocations;
    result.native_pair_consumer_owned_releases=impl_->native_physics_integrations.native_pair_consumer_owned_releases;
    result.native_pair_consumer_arena_allocations=impl_->native_physics_integrations.native_pair_consumer_arena_allocations;
    result.native_pair_consumer_arena_releases=impl_->native_physics_integrations.native_pair_consumer_arena_releases;
    result.native_pair_consumer_pool_allocations=impl_->native_physics_integrations.native_pair_consumer_pool_allocations;
    result.native_pair_consumer_pool_releases=impl_->native_physics_integrations.native_pair_consumer_pool_releases;
    result.native_pair_consumer_phantom_delete_calls=impl_->native_physics_integrations.native_pair_consumer_phantom_delete_calls;
    result.native_pair_consumer_phantom_notifications=impl_->native_physics_integrations.native_pair_consumer_phantom_notifications;
    result.native_pair_consumer_phantom_noops=impl_->native_physics_integrations.native_pair_consumer_phantom_noops;
    result.native_pair_consumer_phantom_unqualified_owners=impl_->native_physics_integrations.native_pair_consumer_phantom_unqualified_owners;
    result.native_pair_consumer_phantom_overlap_remove_calls=impl_->native_physics_integrations.native_pair_consumer_phantom_overlap_remove_calls;
    result.native_pair_consumer_simple_phantom_overlap_remove_calls=impl_->native_physics_integrations.native_pair_consumer_simple_phantom_overlap_remove_calls;
    result.native_stack_arena_allocations=impl_->native_physics_integrations.native_stack_arena_allocations;
    result.native_stack_arena_releases=impl_->native_physics_integrations.native_stack_arena_releases;
    result.native_stack_arena_refusals=impl_->native_physics_integrations.native_stack_arena_refusals;
    result.native_constraint_arena_allocations=impl_->native_physics_integrations.native_constraint_arena_allocations;
    result.native_constraint_arena_releases=impl_->native_physics_integrations.native_constraint_arena_releases;
    result.native_constraint_arena_refusals=impl_->native_physics_integrations.native_constraint_arena_refusals;
    result.native_contact_agent_cleanup_calls=impl_->native_physics_integrations.native_contact_agent_cleanup_calls;
    result.native_contact_agent_record_cleanups=impl_->native_physics_integrations.native_contact_agent_record_cleanups;
    result.native_contact_agent_pointer_cleanups=impl_->native_physics_integrations.native_contact_agent_pointer_cleanups;
    result.native_contact_reference_disposals=impl_->native_physics_integrations.native_contact_reference_disposals;
    result.native_contact_agent_child_residuals=impl_->native_physics_integrations.native_contact_agent_child_residuals;
    result.native_contact_agent_destructor_residuals=impl_->native_physics_integrations.native_contact_agent_destructor_residuals;
    result.native_contact_agent_cleanup_refusals=impl_->native_physics_integrations.native_contact_agent_cleanup_refusals;
    result.native_joint_builder_attempts=impl_->native_physics_integrations.native_joint_builder_attempts;
    result.native_joint_builder_calls=impl_->native_physics_integrations.native_joint_builder_calls;
    result.native_joint_builder_refusals=impl_->native_physics_integrations.native_joint_builder_refusals;
    result.native_joint_builder_unsupported_fp=impl_->native_physics_integrations.native_joint_builder_unsupported_fp;
    result.native_joint_builder_kernel_entries=impl_->native_physics_integrations.native_joint_builder_kernel_entries;
    result.native_joint_builder_kernel_completed=impl_->native_physics_integrations.native_joint_builder_kernel_completed;
    result.native_joint_builder_headers=impl_->native_physics_integrations.native_joint_builder_headers;
    result.native_joint_builder_angular_rows=impl_->native_physics_integrations.native_joint_builder_angular_rows;
    result.native_joint_builder_motors=impl_->native_physics_integrations.native_joint_builder_motors;
    result.native_joint_builder_linear_requests=impl_->native_physics_integrations.native_joint_builder_linear_requests;
    result.native_joint_builder_linear_calls=impl_->native_physics_integrations.native_joint_builder_linear_calls;
    result.native_joint_builder_linear_completed=impl_->native_physics_integrations.native_joint_builder_linear_completed;
    result.native_joint_builder_linear_rows=impl_->native_physics_integrations.native_joint_builder_linear_rows;
    result.native_joint_builder_linear_refusals=impl_->native_physics_integrations.native_joint_builder_linear_refusals;
    result.native_joint_builder_limits=impl_->native_physics_integrations.native_joint_builder_limits;
    result.native_joint_builder_positive_unwraps=impl_->native_physics_integrations.native_joint_builder_positive_unwraps;
    result.native_joint_builder_negative_unwraps=impl_->native_physics_integrations.native_joint_builder_negative_unwraps;
    result.native_joint_builder_unbound_linear=impl_->native_physics_integrations.native_joint_builder_unbound_linear;
    result.native_joint_builder_linear_unaligned=impl_->native_physics_integrations.native_joint_builder_linear_unaligned;
    result.native_joint_builder_linear_unsupported_fp=impl_->native_physics_integrations.native_joint_builder_linear_unsupported_fp;
    result.native_contact_agent_cached_cleanups=impl_->native_physics_integrations.native_contact_agent_cached_cleanups;
    result.native_contact_agent_wrapped_cleanups=impl_->native_physics_integrations.native_contact_agent_wrapped_cleanups;
    result.native_contact_agent_native_destructors=impl_->native_physics_integrations.native_contact_agent_native_destructors;
    result.native_contact_agent_point_residuals=impl_->native_physics_integrations.native_contact_agent_point_residuals;
    result.native_transformed_agent_factory_attempts=impl_->native_physics_integrations.native_transformed_agent_factory_attempts;
    result.native_transformed_agent_factory_calls=impl_->native_physics_integrations.native_transformed_agent_factory_calls;
    result.native_transformed_agent_factory_refusals=impl_->native_physics_integrations.native_transformed_agent_factory_refusals;
    result.native_wrapped_factory_attempts=impl_->native_physics_integrations.native_wrapped_factory_attempts;
    result.native_wrapped_factory_calls=impl_->native_physics_integrations.native_wrapped_factory_calls;
    result.native_wrapped_factory_refusals=impl_->native_physics_integrations.native_wrapped_factory_refusals;
    result.native_wrapped_factory_wrapped_entries=impl_->native_physics_integrations.native_wrapped_factory_wrapped_entries;
    result.native_wrapped_factory_transformed_entries=impl_->native_physics_integrations.native_wrapped_factory_transformed_entries;
    result.native_wrapped_factory_convex_entries=impl_->native_physics_integrations.native_wrapped_factory_convex_entries;
    result.native_wrapped_factory_class_queries=impl_->native_physics_integrations.native_wrapped_factory_class_queries;
    result.native_wrapped_factory_unqualified_owners=impl_->native_physics_integrations.native_wrapped_factory_unqualified_owners;
    result.native_contact_point_attempts=impl_->native_physics_integrations.native_contact_point_attempts;
    result.native_contact_point_calls=impl_->native_physics_integrations.native_contact_point_calls;
    result.native_contact_point_refusals=impl_->native_physics_integrations.native_contact_point_refusals;
    result.native_contact_point_profile_refusals=impl_->native_physics_integrations.native_contact_point_profile_refusals;
    result.native_contact_point_unqualified_services=impl_->native_physics_integrations.native_contact_point_unqualified_services;
    result.native_contact_point_noop_listeners=impl_->native_physics_integrations.native_contact_point_noop_listeners;
    result.native_contact_point_gameplay_listeners=impl_->native_physics_integrations.native_contact_point_gameplay_listeners;
    result.native_contact_point_gameplay_rows=impl_->native_physics_integrations.native_contact_point_gameplay_rows;
    result.native_contact_point_metadata_calls=impl_->native_physics_integrations.native_contact_point_metadata_calls;
    result.native_contact_point_world_updates=impl_->native_physics_integrations.native_contact_point_world_updates;
    result.native_contact_point_world_queued_updates=impl_->native_physics_integrations.native_contact_point_world_queued_updates;
    result.native_contact_point_island_detaches=impl_->native_physics_integrations.native_contact_point_island_detaches;
    result.native_contact_point_info_queries=impl_->native_physics_integrations.native_contact_point_info_queries;
    result.native_contact_point_reference_releases=impl_->native_physics_integrations.native_contact_point_reference_releases;
    result.native_contact_point_effect_requests=impl_->native_physics_integrations.native_contact_point_effect_requests;
    result.native_contact_point_constraint_reference_calls=impl_->native_physics_integrations.native_contact_point_constraint_reference_calls;
    result.native_contact_point_constraint_reference_decrements=impl_->native_physics_integrations.native_contact_point_constraint_reference_decrements;
    result.native_contact_point_constraint_reference_runtime_removals=impl_->native_physics_integrations.native_contact_point_constraint_reference_runtime_removals;
    result.native_contact_point_constraint_reference_runtime_refusals=impl_->native_physics_integrations.native_contact_point_constraint_reference_runtime_refusals;
    result.native_contact_point_part_requests=impl_->native_physics_integrations.native_contact_point_part_requests;
    result.native_contact_point_part_calls=impl_->native_physics_integrations.native_contact_point_part_calls;
    result.native_contact_point_part_completions=impl_->native_physics_integrations.native_contact_point_part_completions;
    result.native_contact_point_part_refusals=impl_->native_physics_integrations.native_contact_point_part_refusals;
    result.native_contact_point_part_inactive=impl_->native_physics_integrations.native_contact_point_part_inactive;
    result.native_contact_point_part_material_queries=impl_->native_physics_integrations.native_contact_point_part_material_queries;
    result.native_contact_point_part_response_vectors=impl_->native_physics_integrations.native_contact_point_part_response_vectors;
    result.native_contact_point_part_zero_properties=impl_->native_physics_integrations.native_contact_point_part_zero_properties;
    result.native_contact_point_part_vector_properties=impl_->native_physics_integrations.native_contact_point_part_vector_properties;
    result.native_contact_point_part_conveyor_bindings=impl_->native_physics_integrations.native_contact_point_part_conveyor_bindings;
    result.native_contact_point_part_function_calls=impl_->native_physics_integrations.native_contact_point_part_function_calls;
    result.native_contact_point_part_function_refusals=impl_->native_physics_integrations.native_contact_point_part_function_refusals;
    result.native_contact_point_part_function_fp_refusals=impl_->native_physics_integrations.native_contact_point_part_function_fp_refusals;
    result.native_list_agent_factory_attempts=impl_->native_physics_integrations.native_list_agent_factory_attempts;
    result.native_list_agent_factory_calls=impl_->native_physics_integrations.native_list_agent_factory_calls;
    result.native_list_agent_factory_refusals=impl_->native_physics_integrations.native_list_agent_factory_refusals;
    result.native_list_agent_count_queries=impl_->native_physics_integrations.native_list_agent_count_queries;
    result.native_list_agent_filter_queries=impl_->native_physics_integrations.native_list_agent_filter_queries;
    result.native_list_agent_child_factories=impl_->native_physics_integrations.native_list_agent_child_factories;
    result.native_list_agent_child_returns=impl_->native_physics_integrations.native_list_agent_child_returns;
    result.native_reversed_contact_process_attempts=impl_->native_physics_integrations.contact_process.reversed_attempts;
    result.native_reversed_contact_process_completions=impl_->native_physics_integrations.contact_process.reversed_completed;
    result.native_reversed_contact_process_refusals=impl_->native_physics_integrations.contact_process.reversed_refusals;
    result.native_reversed_wrapped_contact_process_calls=impl_->native_physics_integrations.contact_process.reversed_wrapped.calls;
    result.native_reversed_compound_contact_process_calls=impl_->native_physics_integrations.contact_process.reversed_compound.calls;
    result.native_reversed_contact_process_child_returns=impl_->native_physics_integrations.contact_process.reversed_wrapped.child_returns+impl_->native_physics_integrations.contact_process.reversed_compound.child_returns;
    result.native_reversed_contact_normal_vectors=impl_->native_physics_integrations.contact_process.reversed_wrapped.normals_reversed+impl_->native_physics_integrations.contact_process.reversed_compound.normals_reversed;
    result.native_contact_process_calls=impl_->native_physics_integrations.contact_process.attempts;
    result.native_contact_process_completions=impl_->native_physics_integrations.contact_process.completed;
    result.native_contact_process_refusals=impl_->native_physics_integrations.contact_process.refusals;
    result.native_wrapped_contact_process_calls=impl_->native_physics_integrations.contact_process.wrapped.calls;
    result.native_compound_contact_process_calls=impl_->native_physics_integrations.contact_process.compound.calls;
    result.native_contact_process_geometry_calls=impl_->native_physics_integrations.contact_process.wrapped.geometry_calls;
    result.native_contact_process_child_calls=impl_->native_physics_integrations.contact_process.wrapped.child_calls+impl_->native_physics_integrations.contact_process.compound.child_calls+impl_->native_physics_integrations.contact_process.reversed_wrapped.child_calls+impl_->native_physics_integrations.contact_process.reversed_compound.child_calls;
    result.native_contact_process_child_residuals=impl_->native_physics_integrations.contact_process.remaining_child_calls;
    result.native_contact_manager_cleanups=impl_->native_physics_integrations.native_contact_manager_cleanups;
    result.native_contact_manager_deferred_growths=impl_->native_physics_integrations.native_contact_manager_deferred_growths;
    const auto&pair_manager_factory=impl_->native_physics_integrations.pair_manager_factory;
    result.native_pair_manager_factory_attempts=pair_manager_factory.attempts;
    result.native_pair_manager_factory_calls=pair_manager_factory.completed;
    result.native_pair_manager_factory_refusals=pair_manager_factory.refusals;
    result.native_pair_manager_factory_unqualified_factories=pair_manager_factory.unqualified_factories;
    result.native_pair_manager_factory_body_destructor_refusals=pair_manager_factory.body_destructor_refusals;
    result.native_pair_manager_factory_base_lock_releases=pair_manager_factory.base_lock_releases;
    result.native_pair_manager_factory_base_lock_refusals=pair_manager_factory.base_lock_refusals;
    result.native_pair_manager_factory_source_factories=pair_manager_factory.managers.factories;
    result.native_pair_manager_factory_constructors=pair_manager_factory.managers.constructors;
    result.native_pair_manager_factory_collectors=pair_manager_factory.managers.collectors;
    result.native_pair_manager_factory_registrations=pair_manager_factory.managers.registrations;
    result.native_pair_manager_factory_unregistrations=pair_manager_factory.managers.unregistrations;
    result.native_pair_manager_factory_deferred_references=pair_manager_factory.managers.deferred_references;
    result.native_pair_manager_factory_array_growths=pair_manager_factory.managers.array_growths;
    result.native_pair_manager_factory_body_destructions=pair_manager_factory.managers.body_destructions;
    result.native_pair_manager_factory_protected_references=pair_manager_factory.managers.protected_references;
    result.native_pair_manager_factory_storage_releases=pair_manager_factory.managers.storage_releases;
    result.native_pair_manager_factory_collector_destructions=pair_manager_factory.managers.collector_destructions;
    result.native_pair_manager_factory_collector_base_lock_releases=pair_manager_factory.managers.base_lock_releases;
    result.native_pair_merge_queue_attempts=impl_->native_physics_integrations.pair_creation_queues.merge_attempts;
    result.native_pair_merge_queue_calls=impl_->native_physics_integrations.pair_creation_queues.merge_calls;
    result.native_pair_merge_queue_refusals=impl_->native_physics_integrations.pair_creation_queues.merge_refusals;
    result.native_pair_defer_queue_attempts=impl_->native_physics_integrations.pair_creation_queues.defer_attempts;
    result.native_pair_defer_queue_calls=impl_->native_physics_integrations.pair_creation_queues.defer_calls;
    result.native_pair_defer_queue_refusals=impl_->native_physics_integrations.pair_creation_queues.defer_refusals;
    result.native_contact_manager_base_lock_releases=impl_->native_physics_integrations.native_contact_manager_base_lock_releases;
    result.native_contact_collector_cleanups=impl_->native_physics_integrations.native_contact_collector_cleanups;
    result.native_contact_listener_unregistrations=impl_->native_physics_integrations.native_contact_listener_unregistrations;
    result.native_contact_listener_deferred_references=impl_->native_physics_integrations.native_contact_listener_deferred_references;
    result.native_contact_manager_service_residuals=impl_->native_physics_integrations.native_contact_manager_service_residuals;
    result.native_contact_manager_cleanup_refusals=impl_->native_physics_integrations.native_contact_manager_cleanup_refusals;
    result.native_pair_creation_attempts=impl_->native_physics_integrations.native_pair_creation_attempts;
    result.native_pair_creation_calls=impl_->native_physics_integrations.native_pair_creation_calls;
    result.native_pair_creation_refusals=impl_->native_physics_integrations.native_pair_creation_refusals;
    result.native_convex_agent_attempts=impl_->native_physics_integrations.native_convex_agent_attempts;
    result.native_convex_agent_calls=impl_->native_physics_integrations.native_convex_agent_calls;
    result.native_gsk_agent_attempts=impl_->native_physics_integrations.native_gsk_agent_attempts;
    result.native_gsk_agent_calls=impl_->native_physics_integrations.native_gsk_agent_calls;
    result.native_gsk_agent_refusals=impl_->native_physics_integrations.native_gsk_agent_refusals;
    result.native_convex_agent_refusals=impl_->native_physics_integrations.native_convex_agent_refusals;
    result.native_convex_agent_pool_allocations=impl_->native_physics_integrations.native_convex_agent_pool_allocations;
    result.native_convex_agent_pool_releases=impl_->native_physics_integrations.native_convex_agent_pool_releases;
    result.native_convex_agent_class_queries=impl_->native_physics_integrations.native_convex_agent_class_queries;
    result.native_convex_agent_centers=impl_->native_physics_integrations.native_convex_agent_centers;
    result.native_convex_agent_supports=impl_->native_physics_integrations.native_convex_agent_supports;
    result.native_convex_agent_encodings=impl_->native_physics_integrations.native_convex_agent_encodings;
    result.native_pair_consumer_phantom_overlap_listener_noops=impl_->native_physics_integrations.native_pair_consumer_phantom_overlap_listener_noops;
    const auto&bounds=impl_->native_physics_integrations.shape_bounds;
    result.native_shape_bounds_box_calls=bounds.box_calls;
    result.native_shape_bounds_convex_calls=bounds.convex_calls;
    result.native_shape_bounds_transformed_calls=bounds.transformed_calls;
    result.native_shape_bounds_forward_calls=bounds.forward_calls;
    result.native_shape_bounds_motion_calls=bounds.motion_calls;
    result.native_shape_bounds_centered_box_calls=impl_->native_physics_integrations.centered_shape_bounds.centered_box_calls;
    result.native_shape_bounds_centered_radius_calls=impl_->native_physics_integrations.centered_shape_bounds.radius_calls;
    result.shape_bounds_residual_calls=impl_->native_physics_integrations.shape_bounds_residual_calls;
    result.shape_bounds_residual_owners=impl_->native_physics_integrations.shape_bounds_residual_owners;
    for(const auto&[owner,calls]:impl_->native_physics_integrations.residual_owner_calls)
      result.residual_owner_calls[owner]+=calls;
    const auto&compound=impl_->native_physics_integrations.compound_shape_bounds;
    result.native_shape_bounds_endpoint_calls=compound.endpoint_calls;
    result.native_shape_bounds_compound_calls=compound.compound_calls;
    result.native_shape_bounds_compound_child_calls=compound.child_calls;
    result.native_shape_bounds_sphere_calls=impl_->native_physics_integrations.sphere_bounds.calls;
    result.native_solver_calls=impl_->native_physics_integrations.native_solver_calls;
    result.native_solver_initializations=impl_->native_physics_integrations.native_solver_initializations;
    result.native_solver_iterations=impl_->native_physics_integrations.native_solver_iterations;
    result.native_solver_primary_rows=impl_->native_physics_integrations.native_solver_primary_rows;
    result.native_solver_secondary_rows=impl_->native_physics_integrations.native_solver_secondary_rows;
    result.native_solver_exported_rows=impl_->native_physics_integrations.native_solver_exported_rows;
    result.native_solver_custom_refusals=impl_->native_physics_integrations.native_solver_custom_refusals;
    result.native_solver_clock_calls=impl_->native_physics_integrations.native_solver_clock_calls;
    result.native_solver_custom_calls=impl_->native_physics_integrations.native_solver_custom_calls;
    result.native_solver_custom_kinds=impl_->native_physics_integrations.native_solver_custom_kinds;
    result.native_constraint_producer_axis_calls=impl_->native_physics_integrations.native_constraint_producer_axis_calls;
    result.native_constraint_producer_scaled_calls=impl_->native_physics_integrations.native_constraint_producer_scaled_calls;
    result.native_constraint_direct_base_calls=impl_->native_physics_integrations.native_constraint_direct_base_calls;
    result.native_constraint_direct_base_rows=impl_->native_physics_integrations.native_constraint_direct_base_rows;
    result.native_constraint_producer_base_calls=impl_->native_physics_integrations.native_constraint_producer_base_calls;
    result.native_constraint_producer_base_rows=impl_->native_physics_integrations.native_constraint_producer_base_rows;
    result.native_constraint_producer_property_lookups=impl_->native_physics_integrations.native_constraint_producer_property_lookups;
    result.native_constraint_producer_emissions=impl_->native_physics_integrations.native_constraint_producer_emissions;
    result.native_constraint_producer_completed_emissions=impl_->native_physics_integrations.native_constraint_producer_completed_emissions;
    result.native_lift_scalar_calls=impl_->native_lift_activity.caller_calls;
    result.native_lift_power_calls=impl_->native_lift_activity.power_calls;
    result.native_lift_errno_writes=impl_->native_lift_activity.errno_writes;
    result.native_lift_observation_refusals=impl_->native_lift_activity.observation_refusals;
    result.native_lift_velocity_attempts=impl_->native_lift_activity.velocity_attempts;
    result.native_lift_velocity_completed=impl_->native_lift_activity.velocity_completed;
    result.native_lift_velocity_observed_stores=impl_->native_lift_activity.velocity_observed_stores;
    result.native_lift_velocity_refusals=impl_->native_lift_activity.velocity_refusals;
    result.native_vehicle_rate_acceleration_calls=impl_->native_vehicle_rate_activity.acceleration_calls;
    result.native_vehicle_rate_approach_calls=impl_->native_vehicle_rate_activity.approach_calls;
    result.native_vehicle_rate_cursor_calls=impl_->native_vehicle_rate_activity.live_cursor_calls;
    result.native_vehicle_rate_refusals=impl_->native_vehicle_rate_activity.observation_refusals;
    const auto schema=native_constraint_schema_emitter_activity_tu15(impl_->bank);
    result.native_schema_emitter_calls=schema.calls;
    result.native_schema_emitter_completed_calls=schema.completed_calls;
    result.native_schema_emitter_cursor_calls=schema.live_cursor_calls;
    result.native_schema_emitter_refusals=schema.refusals;
    result.native_schema_emitter_caller_kinds=schema.caller_kinds;
    result.native_schema_emitter_refusal_kinds={schema.observation_refusals,schema.caller_refusals,
        schema.stack_refusals,schema.executor_refusals,schema.image_refusals};
    result.world_residual_calls=impl_->native_world_residual_calls;return result;
}
NativeRuntimeAddress PhysicsLiveWorldTu15::resident_cache_address(const Cache& expected_owner,
    std::uint32_t cache_address,std::size_t bytes) const {
    Impl::PublicCall active(*impl_,false);impl_->require_executor();
    if(&expected_owner!=&impl_->cache_owner || !bytes)
        throw FormatError("Resident cache address requires this world's complete Cache owner");
    const auto logical=impl_->canonical_cache?
        impl_->canonical_cache->runtime_address(cache_address,bytes):cache_address;
    if(impl_->canonical_cache) {
        const auto range=impl_->native_cache_range();
        const auto base=impl_->bank.source_address(range.allocation,range.bytes);
        if(logical<base || std::uint64_t(logical)-base>range.bytes ||
           bytes>range.bytes-(std::uint64_t(logical)-base))
            throw FormatError("Resident cache address escapes its canonical native allocation");
    }else (void)impl_->cache_owner.read_tag_bytes(cache_address,bytes);
    return impl_->bank.native_address(logical,bytes);
}
MccScriptSoundWorldAccess PhysicsLiveWorldTu15::script_sound_access(const Cache& expected_owner) {
    require_execution_boundary();
    Impl::PublicCall active(*impl_,false);impl_->require_executor();
    if(!impl_->canonical_cache||!impl_->sound_runtime_plan||!impl_->sound_timing_plan||!impl_->sound_timing_memory)
        throw FormatError("Script sound World access requires complete converted sound ownership");
    auto provider=detail::make_mcc_sound_variation_provider(impl_->cache_owner,expected_owner,
        *impl_->canonical_cache,*impl_->sound_runtime_plan,impl_->resources,impl_->sound_timing_memory);
    return detail::make_mcc_script_sound_world_access(*this,impl_->cache_owner,expected_owner,
        std::move(provider),*impl_->sound_runtime_plan,*impl_->sound_timing_plan,impl_->sound_timing_memory,
        SoundDriverFloatingPointContext{fp.x87_control_word,fp.mxcsr});
}
std::uint32_t PhysicsLiveWorldTu15::play_line_on_object_tu15(std::uint32_t object,std::uint32_t line) {
    require_execution_boundary();
    Impl::PublicCall active(*impl_,false);
    const Impl::ObjectUtteranceCall admitted{object,line,impl_->admit_object_utterance(object,line)};
    struct Binding {
        Impl &owner;
        Binding(Impl &owner,const Impl::ObjectUtteranceCall &call):owner(owner) {
            if(owner.object_utterance_call)throw FormatError("TU1.5 object utterance cannot reenter");
            owner.object_utterance_call=&call;
        }
        ~Binding(){owner.object_utterance_call=nullptr;}
    } binding{*impl_,admitted};
    auto a=impl_->caller_abi();
    a.gp[0]=object;
    a.gp[2]=line;
    run_actual(0x2b0229u,a);
    return a.gp[0];
}
void PhysicsLiveWorldTu15::set_campaign_ai_orders_tu15(std::uint32_t reference,std::int16_t order) {
    require_execution_boundary();
    Impl::PublicCall active(*impl_);
    const auto game=word(impl_->bank,0x4f3218u);
    if(!impl_->session_configured || word(impl_->bank,game+8u)!=1u)
        throw FormatError("Native AI orders require an active campaign session");
    auto abi=impl_->frame({},native_campaign_ai_group_orders_abi_tu15::continuation);
    const auto returned=abi.gp[4]+4u;
    abi.gp[0]=reference;
    abi.gp[1]=std::uint16_t(order);
    impl_->run_actual(native_campaign_ai_group_orders_abi_tu15::entry,abi);
    if(abi.gp[4]!=returned)throw FormatError("Native AI orders did not return to the campaign script");
}
void PhysicsLiveWorldTu15::clone_campaign_players_weapon_tu15(std::uint32_t parent,
    std::uint32_t parent_marker,std::uint32_t child_marker) {
    require_execution_boundary();
    Impl::PublicCall active(*impl_);
    auto &owner=*impl_;
    const auto game=word(owner.bank,0x4f3218u);
    if(image!=SourcePhysicsContactImage::TitleUpdate15 || !owner.session_configured ||
       !game || word(owner.bank,game+8u)!=1u)
        throw FormatError("Native cinematic clone requires an active campaign session");
    const auto source=owner.cache_owner.is_mcc()?NativeCampaignCinematicCloneSource::prepared_mcc_tu15:
        NativeCampaignCinematicCloneSource::title_update_15;
    auto abi=owner.frame(std::array{parent,parent_marker,child_marker});
    const auto returned=abi.gp[4]+16u;
    source_execution_untracked(owner.bank,0x13ed30u);
    Impl::Execution execution(owner);
    SourcePhysicsContactRecordObserver observe;
    if(owner.physics_store_observer)observe=[&owner](const auto &store) {
        owner.last_instruction=store.instruction;
        owner.physics_store_observer(store);
    };
    auto services=owner.services();
    services.required_owner=[&owner](auto &memory,const auto &call,auto &child,const auto &records) {
        if(&memory!=&owner.bank || call.tail)
            throw FormatError("Native cinematic clone lost its retained World frame");
        if(call.instruction==0xbaf4cu && call.target==0xba7e0u) {
            const auto sp=child.gp[4];
            // BAF10 reserves 0x138, saves four words and pushes this
            // call's one argument and return word below the clone frame.
            if(word(memory,sp)!=0xbaf51u || word(memory,sp+4u)!=child.gp[5] ||
               word(memory,sp+0x150u)!=0x13f059u)
                throw FormatError("Native cinematic clone disconnect lost its original caller");
            owner.last_instruction=call.target;
            source_run_physics_live_support_tu15(memory,call.target,child,child.floating_point.value_or(fp),
                owner.services(),records);
            return;
        }
        if(call.instruction==0xbb51du && call.target==0xba870u) {
            const auto sp=child.gp[4];
            // BB3E0 retains its BB1E0 return above 0x64 bytes of
            // locals, four saved registers, and the BA870 return word.
            if(word(memory,sp)!=0xbb522u || word(memory,sp+0x78u)!=0xbb1e5u ||
               word(memory,sp+0x80u)!=child.gp[0])
                throw FormatError("Native cinematic clone physics disconnect lost its original caller");
            const auto controls=child.floating_point.value_or(fp);
            physics_step_detail::FpScope arithmetic_scope(controls);
            auto callbacks=owner.services();
            physics_world_runtime_detail::WorldState state(memory,records,callbacks,
                SourcePhysicsContactImage::TitleUpdate15);
            state.load(child);
            try {
                native_object_disconnect_detail::disconnect_physics<false>(state,[&](auto &live) {
                    const auto stack=live.gp[4];
                    NativeTu15PhysicsFrameFp arithmetic{controls.x87_control_word,
                        live.fp.word(),_mm_getcsr()};
                    const native_object_factory_tu15::HavokPairContactCleanup cleanup=[&records](
                        auto &memory,auto receiver,auto entry,auto scratch_end,auto &context) {
                        native_tu15_cleanup_object_factory_contact(memory,receiver,entry,scratch_end,context,
                            native_object_factory_tu15::havok_allocator(memory),records);
                    };
                    const native_object_factory_tu15::HavokModelConstraintRemoval remove_constraint=[&records](
                        auto &memory,auto constraint,auto scratch,auto &context) {
                        const auto services=native_tu15_bind_model_constraint_removal(memory,0u,scratch,0x200u,records);
                        native_tu15_remove_model_constraint(memory,constraint,context,0u,services,records);
                    };
                    const native_object_factory_tu15::HavokComponentRemovalScope scope(&cleanup,&remove_constraint);
                    native_object_factory_tu15::havok_component_remove(memory,live.gp[1],arithmetic,stack);
                    live.fp.status=arithmetic.status;
                    _mm_setcsr(arithmetic.mxcsr);
                    live.gp[4]=stack+4u;
                });
            } catch (...) {
                child=state.save();
                throw;
            }
            child=state.save();
            return;
        }
        if(call.instruction==0x13f037u && call.target==0xb9b70u) {
            const auto controls=child.floating_point.value_or(fp);
            const native_object_factory_tu15::ObjectFunctionNamespace function_names(
                source_object_function_compiled_symbol_tu15(memory,0xbcbd9u,0x30005a6u)!=0x30005a6u);
            const native_object_factory_tu15::weapon_animation::QueryNamespace animation_names(owner.cache_owner.is_mcc());
            const auto factory=native_object_factory_tu15::native_object_factory_services(
                controls.x87_control_word,controls.mxcsr);
            native_object_factory_tu15::object_new_at_cinematic_clone_call(memory,child,factory);
            return;
        }
        if(call.target==0xbf050u &&
           (call.instruction==0xb959cu || call.instruction==0xbb808u || call.instruction==0xb9757u)) {
            owner.last_instruction=call.target;
            owner.node_rebuild_native(memory,call,child,records);
            return;
        }
        if(Impl::cinematic_clone_member_call(memory,call,child)) {
            owner.required(memory,call,child,records);
            return;
        }
        std::ostringstream message;
        message<<"Native cinematic clone requires the engine owner at "<<std::hex
            <<call.instruction<<" -> "<<call.target;
        throw FormatError(message.str());
    };
    native_campaign_clone_weapon_unnamed_tu15(owner.bank,abi,fp,source,services,observe);
    if(abi.gp[4]!=returned)throw FormatError("Native cinematic clone did not return to the campaign script");
}
bool PhysicsLiveWorldTu15::set_campaign_device_position_track_tu15(std::uint32_t device,
    std::uint32_t track,std::uint32_t seconds_bits) {
    require_execution_boundary();
    auto &owner=*impl_;
    Impl::PublicCall active(owner);
    const auto game=word(owner.bank,0x4f3218u);
    if(!owner.session_configured || !game || word(owner.bank,game+8u)!=1u)
        throw FormatError("Native device position track requires an active campaign session");
    source_execution_untracked(owner.bank,0x10cf80u);
    Impl::Execution execution(owner);
    owner.last_instruction=0x10cf80u;
    const auto abi=owner.caller_abi();
    const auto controls=abi.floating_point.value_or(fp);
    NativeTu15PhysicsFrameFp arithmetic{controls.x87_control_word,abi.x87_status,controls.mxcsr};
    const auto reader=owner.node_resource_reader();
    const native_object_factory_tu15::AnimationResourceReaderScope reading(reader);
    const auto requester=owner.node_resource_requester(abi,arithmetic);
    const native_object_factory_tu15::AnimationResourceRequesterScope requesting(owner.bank,requester,
        (abi.eflags&0x400u)!=0);
    const native_object_factory_tu15::ObjectFunctionNamespace function_names(
        source_object_function_compiled_symbol_tu15(owner.bank,0xbcbd9u,0x30005a6u)!=0x30005a6u);
    const native_object_factory_tu15::weapon_animation::QueryNamespace animation_names(owner.cache_owner.is_mcc());
    return native_object_factory_tu15::device_animation::device_set_position_track(owner.bank,device,track,
        seconds_bits,{arithmetic.control_word,arithmetic.mxcsr});
}
MccSoundVariationProvider PhysicsLiveWorldTu15::sound_variation_provider(const Cache& expected_owner) const {
    Impl::PublicCall active(*impl_,false);impl_->require_executor();
    if(impl_->execution_depth||impl_->render_read_borrows||impl_->continuation_fault)
        throw FormatError("Native sound variation provider requires a completed available World boundary");
    if(!impl_->canonical_cache||!impl_->sound_runtime_plan||!impl_->sound_timing_memory)
        throw FormatError("Native sound variation provider requires complete converted sound ownership");
    return detail::make_mcc_sound_variation_provider(impl_->cache_owner,expected_owner,
        *impl_->canonical_cache,*impl_->sound_runtime_plan,impl_->resources,impl_->sound_timing_memory);
}
void PhysicsLiveWorldTu15::require_publication_provider(const MccSoundVariationProvider &provider,
    const Cache &cache)const {
    // Called only by the exact factory-minted owning scope. The actual native
    // gates are already held; all timing admission still precedes timing/SDL.
    if(std::this_thread::get_id()!=impl_->main_thread)
        throw FormatError("Native metadata publication requires its World executor");
    if(!impl_->publication_held.load(std::memory_order_acquire) || !impl_->publication_scope ||
        &cache!=&impl_->cache_owner || !impl_->sound_timing_memory)
        throw FormatError("Native metadata publication lost its retained World owner");
    detail::require_mcc_sound_variation_owner(provider,cache,impl_->sound_timing_memory);
    detail::require_mcc_sound_variation_world_resources(provider,cache,impl_->resources);
}
void PhysicsLiveWorldTu15::set_model_lighting_correction(std::function<void(std::uint32_t,float,
    std::uint32_t,SourceRuntimeMemory&)> correction){
    Impl::PublicCall active(*impl_,false);impl_->model_lighting_correction=std::move(correction);
}
void PhysicsLiveWorldTu15::write_source_call_input(std::uint32_t address,std::span<const std::byte> bytes){
    SourceExecutionCallScope journal(&impl_->bank,SourceExecutionCallKind::WriteSourceCallInput,[&]{return source_execution_arguments(address,bytes);});
    Impl::PublicCall active(*impl_);impl_->bank.write(address,bytes);
}
void PhysicsLiveWorldTu15::write_source_call_inputs(std::span<const CallInput> writes) {
    if(writes.empty())return;
    // No input tape can be recorded as a single compound store. Preserve
    // even the argument sampling and per-call boundaries on that path.
    if(!source_execution_inputs(impl_->bank)) {
        Impl::PublicCall active(*impl_);
        while(true) {
            const auto& [address,bytes]=writes.front();
            impl_->bank.write(address,bytes);
            writes=writes.subspan(1);
            if(writes.empty())return;
            // A later guard can reject before writing. Completed inputs
            // belong to their own calls for continuation-fault accounting.
            active.writes=impl_->mutations.serial.load();
            if(source_execution_inputs(impl_->bank))break;
        }
    }
    for(const auto& [address,bytes]:writes)write_source_call_input(address,bytes);
}
void PhysicsLiveWorldTu15::write_script_sound_inputs(
    std::span<const std::pair<std::uint32_t,std::span<const std::byte>>> writes){
    // The closed sound adapter already needs a completed, unbound producer
    // boundary. An outer PublicCall extends the existing serial-based fault
    // policy across all writes, including a later guard rejecting before its
    // own write begins. Individual writes retain their ordinary journals.
    require_execution_boundary();
    Impl::PublicCall active(*impl_);
    for(const auto& [address,bytes]:writes)write_source_call_input(address,bytes);
}
void PhysicsLiveWorldTu15::run(std::uint32_t p,SourcePhysicsWorldRuntimeAbi&a,
    const SourcePhysicsContactRecordObserver&o){
    SourceExecutionCallScope journal(&impl_->bank,SourceExecutionCallKind::RunSourceCall,[&]{return source_execution_arguments(p,a);});
    Impl::PublicCall active(*impl_);impl_->run(p,a,o);journal.complete([&]{return source_execution_result(a);});
}
SourcePhysicsWorldRuntimeAbi PhysicsLiveWorldTu15::prepare_source_call(std::span<const std::uint32_t> args){
    SourceExecutionCallScope journal(&impl_->bank,SourceExecutionCallKind::PrepareSourceCall,[&]{return source_execution_arguments(args);});
    Impl::PublicCall active(*impl_);auto a=impl_->frame(args);journal.complete([&]{return source_execution_result(a);});return a;
}

void PhysicsLiveWorldTu15::predict_mcc_bitmap_frame(TagHandle bitmap, unsigned frame) {
    Impl::PublicCall active(*impl_);
    auto& bank=impl_->bank;
    if(!impl_->canonical_cache || !word(bank,0x52be48u) || !word(bank,0x4f2d24u) ||
        !word(bank,0x4f2d34u) || !word(bank,0x4f2d30u))
        throw FormatError("Bitmap prediction requires the initialized MCC World texture cache");
    const auto row=impl_->bitmap_prediction_rows.bind(bank,impl_->cache_owner,bitmap,frame);
    auto call=impl_->frame(std::array{row,0u,0u,0u,0u,0u,0u});
    const auto sp=call.gp[4];
    put(bank,sp+16u,sp+24u);
    put(bank,sp+20u,sp+28u);
    call.gp[0]=0; // 12F4A0 partition 0.
    call.gp[1]=1; // Allocation permitted, no wait in the stack flags above.
    call.gp[3]=2; // Original mode-2 priority.
    impl_->run_actual(0x12f4a0u,call);
}

void PhysicsLiveWorldTu15::stop_campaign_screen() {
    SourceExecutionCallScope journal(&impl_->bank,SourceExecutionCallKind::StopCampaignScreen,
        []{return std::vector<std::byte>{};});
    Impl::PublicCall active(*impl_);impl_->require_executor();
    native_campaign_screen_stop_tu15(impl_->bank);
}
void PhysicsLiveWorldTu15::acknowledge_campaign_screen_capture() {
    SourceExecutionCallScope journal(&impl_->bank,SourceExecutionCallKind::AcknowledgeCampaignScreenCapture,
        []{return std::vector<std::byte>{};});
    Impl::PublicCall active(*impl_);impl_->require_executor();
    native_campaign_screen_capture_complete_tu15(impl_->bank);
}
PlayerScreenFlash PhysicsLiveWorldTu15::player_screen_flash(unsigned user) const {
    Impl::PublicCall active(*impl_,false);impl_->require_executor();
    const auto caller=impl_->caller_abi();
    NativeTu15PhysicsFrameFp arithmetic{caller.floating_point->x87_control_word,
        caller.x87_status,caller.floating_point->mxcsr};
    return source_player_screen_flash_tu15(impl_->bank,user,arithmetic);
}

void PhysicsLiveWorldTu15::with_texture_camera_scene_prefix_tu15(
    std::span<const std::byte,0x118> view,bool texture_camera,unsigned local_players,
    const std::function<void(const SourceTextureCameraScenePrefixTu15 &)> &consume) {
    if(!consume || local_players!=1 || Bytes(view).u32(0)!=0 || Bytes(view).u32(4)!=0)
        throw FormatError("Native texture scene prefix requires its actual one-view campaign caller");
    const auto user=std::bit_cast<std::int32_t>(Bytes(view).u32(8));
    if(user< -1 || user>=4 || (texture_camera && user!=-1))
        throw FormatError("Native texture scene prefix lost its actual local-user owner");
    Impl::PublicCall active(*impl_);
    // Literal2B609 actual caller input. The existing cold field remains owned
    // by native submitted-view storage; no second count owner is mounted.
    put(impl_->bank,0x4c686cu,local_players);
    const auto input=impl_->frame({}).gp[4]+0x1000u;
    impl_->bank.write(input,view);
    auto abi=impl_->frame(std::array{input,std::uint32_t(texture_camera)});
    SourceTextureCameraScenePrefixTu15 prefix;
    {
        // This is a separate typed CPU-prefix operation. It does NOT call
        // run_actual(2B770) or journal a suspended scene as a completed entry.
        Impl::Execution execution(*impl_);
        prefix=source_capture_texture_camera_scene_prefix_tu15(impl_->bank,abi,
            *abi.floating_point,impl_->services());
        if(prefix.backend_requested)source_publish_texture_camera_scene_prefix_tu15(impl_->bank,prefix);
    }
    if(!prefix.backend_requested) {
        active.writes=impl_->mutations.serial.load();consume(prefix);return;
    }
    const auto finish=[&] {
        auto cleanup=impl_->frame({});
        Impl::Execution execution(*impl_);
        source_finish_texture_camera_scene_prefix_tu15(impl_->bank,prefix,cleanup,
            *cleanup.floating_point,impl_->services());
        active.writes=impl_->mutations.serial.load();
    };
    try {consume(prefix);} catch(...) {
        // Whole source13C00 completes native CPU stack/context cleanup before
        // a downstream consumer error leaves this typed scope. An actual
        // cleanup fault still propagates and poisons the interrupted World.
        finish();throw;
    }
    finish();
}

void PhysicsLiveWorldTu15::run_actual(std::uint32_t p,SourcePhysicsWorldRuntimeAbi&a,
    const SourcePhysicsContactRecordObserver&o){
    SourceExecutionCallScope journal(&impl_->bank,SourceExecutionCallKind::RunActualSourceCall,[&]{return source_execution_arguments(p,a);});
    Impl::PublicCall active(*impl_);
    const auto scoped_observer=impl_->scoped_main_camera_observer.lock();
    const auto& observer=scoped_observer?scoped_observer->observer:impl_->main_camera_observer;
    const bool main=bool(observer) && p==0x40e80u && a.gp[0]==0 && word(impl_->bank,0x4cd3a0u)==0x556e18u &&
        !word(impl_->bank,0x556e18u+0x2a78u) && !word(impl_->bank,0x556e18u+0x2a7cu);
    impl_->run_actual(p,a,o);
    journal.complete([&]{return source_execution_result(a);});
    // The actual native call returned completely. A later read-only consumer
    // exception is outside its mutation transaction and must not poison it.
    active.writes=impl_->mutations.serial.load();
    if(main && observer)publish_completed_main_camera_tu15();
}

bool PhysicsLiveWorldTu15::try_run_native_render_attachment_tu15(std::uint32_t mode,
    std::uint32_t object,NativeTu15PhysicsFrameFp& fp) {
#ifdef HALO2_NATIVE_FRAME_TICK
    // Leave taped calls on the public PrepareSourceCall/RunActualSourceCall
    // boundaries. The private pair has no intermediate user callback, span
    // borrower or topology owner. It keeps the same two fault boundaries.
    if(native_frame_attachment::reference() || source_execution_inputs(impl_->bank))return false;
    Impl::PublicCall active(*impl_);
    auto abi=impl_->caller_abi();
    if(!impl_->unobserved_render_root(abi,0))return false;
    abi.x87_status=fp.status;
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{fp.control_word,fp.mxcsr};
    native_frame_attachment::Scope schedule(impl_->effect_frame_owner(),impl_->services(),
        impl_.get(),Impl::valid_frame_transfer,native_frame_attachment::submit_lens,
        native_frame_attachment::submit_marker);
    if(Impl::light_caller_mode()==Impl::LightCallerMode::native)
        schedule.bind_scale(impl_->light_caller_stats);
    if(!schedule.prepare(abi,{mode,object}))return false;
    active.writes=impl_->mutations.serial.load();
    impl_->run_actual(0x41970u,abi);
    fp={abi.floating_point->x87_control_word,abi.x87_status,abi.floating_point->mxcsr};
    return true;
#else
    (void)mode;(void)object;(void)fp;
    return false;
#endif
}

NativeTu15PhysicsFrameFp PhysicsLiveWorldTu15::run_native_command_frame_tu15(std::uint32_t selector,
    bool share_secondary_stores) {
    Impl::PublicCall active(*impl_);
    const auto scoped_observer=impl_->scoped_main_camera_observer.lock();
    const auto& observer=scoped_observer?scoped_observer->observer:impl_->main_camera_observer;
    const bool main=bool(observer) && selector==0 && word(impl_->bank,0x4cd3a0u)==0x556e18u &&
        !word(impl_->bank,0x556e18u+0x2a78u) && !word(impl_->bank,0x556e18u+0x2a7cu);
    // The main camera and projected light or shadow passes can share this
    // mutation call. Packet/command stores still use bank.write. The camera
    // receipt only observes touched anchors and admits contiguous ranges.
    // Store exceptions escape the walk before active.writes is reset, so the
    // outer serial check still faults a partial frame. The completed-camera
    // callback stays outside that mutation interval. Tapes need individual calls.
    static const bool reference_main_writes=[] {
        const auto* p=std::getenv("HALO2_REFERENCE_MAIN_COMMAND_WRITES");return p&&*p&&*p!='0';
    }();
    const bool secondary=share_secondary_stores && selector==0 && word(impl_->bank,0x4cd3a0u)==0x5598f8u;
    const bool share_stores=secondary || (main && !share_secondary_stores && !reference_main_writes);
    auto* const store_memory=share_stores && !source_execution_inputs(impl_->bank)?&impl_->bank:nullptr;
    static const bool reference_attachments=[] {
        for(const auto* key:{"HALO2_REFERENCE_EMPTY_RENDER_ATTACHMENTS","HALO2_REFERENCE_ATTACHMENT_UPDATE",
                "HALO2_VERIFY_ATTACHMENT_UPDATE","HALO2_REFERENCE_ATTACHMENT_SCHEDULE","HALO2_VERIFY_ATTACHMENT_SCHEDULE",
                "HALO2_REFERENCE_INSTRUCTION_CALLBACKS","HALO2_REFERENCE_LITERAL_INSTRUCTIONS"})
            if(const auto* p=std::getenv(key);p && *p)return true;
        return false;
    }();
    // Only an unobserved stack may publish its serial at the pair boundary.
    // An overlapping camera anchor keeps the per-store receipt callbacks.
    using Pair=detail::EmptyRenderAttachments;
    const Pair empty{impl_->bank,&impl_->main_receipts,stack,impl_->last_instruction,
        impl_->main_receipts.anchors(stack-Pair::below_sp,Pair::stack_bytes)?nullptr:&impl_->mutations.serial};
    const bool allow_empty=store_memory && !reference_attachments &&
        !impl_->nested_caller_frame &&
        !impl_->physics_store_observer && !impl_->execution_inputs && !Impl::instruction_census_path() &&
        !impl_->first_person_phase_active && !impl_->weapon_effect_phase_active &&
        impl_->vehicle_input_resets.empty();
    const auto fp=source_native_command_frame_tu15(*this,selector,store_memory,&impl_->main_receipts,
        allow_empty?&empty:nullptr);
    active.writes=impl_->mutations.serial.load();
    if(main && observer)publish_completed_main_camera_tu15();
    return fp;
}

void PhysicsLiveWorldTu15::run_command_selection_tu15(SourcePhysicsWorldRuntimeAbi& a) {
    if(!source_execution_inputs(impl_->bank)) {
        Impl::PublicCall active(*impl_);
        if(source_native_command_selection_3baa0(*this,a,&impl_->main_receipts))return;
    }
    run_actual(0x3baa0u,a);
}

void PhysicsLiveWorldTu15::publish_completed_main_camera_tu15() {
    const auto scoped_observer=impl_->scoped_main_camera_observer.lock();
    const auto& observer=scoped_observer?scoped_observer->observer:impl_->main_camera_observer;
    if(!observer)return;
    const auto frame=impl_->main_receipts.frame;
    if(!frame||!frame->active||!impl_->session_configured)
        throw FormatError("Completed main camera observation lacks an actual prepared World frame");
    const auto& memory=impl_->bank;SourceMainCameraOperandsTu15 data;
    data.frame=frame->frame;data.tick=frame->tick;data.bsp=frame->bsp;data.clock=frame->clock;
    data.view=word(memory,0x4c66f8u);if(data.view>=4)throw FormatError("Completed main source view lacks its real local user");
    const auto read=[&](auto address,auto& value){memory.read(address,std::as_writable_bytes(std::span(&value,1)));};
    read(0x4c65c0u,data.raw_camera_words);read(0x4c6634u,data.projection_words);read(0x491e68u,data.viewport);
    read(0x4117e0u,data.source_aa);read(0x4922f4u,data.near_far_words);
    read(0x4c686cu,data.local_players);read(0x491e22u,data.submitting_mode);read(0x491e27u,data.submitting_scaled);
    read(0x515ec0u,data.timed_effect_source);read(0x4f2950u,data.game_arena_source);read(0x4f2954u,data.game_arena_used);
    if(!data.timed_effect_source || data.timed_effect_source==0xffffffffu || !data.game_arena_source ||
       data.timed_effect_source<data.game_arena_source || std::uint64_t(data.timed_effect_source)+0x3fcu>
       std::uint64_t(data.game_arena_source)+data.game_arena_used)
        throw FormatError("Completed main timed-effect owner is outside actual allocated game arena");
    data.timed_effect_backing=memory.native_address(data.timed_effect_source,0x3fcu);
    if(data.timed_effect_backing.is_null() || memory.source_address(data.timed_effect_backing,0x3fcu)!=data.timed_effect_source)
        throw FormatError("Completed main timed-effect owner lacks complete actual native backing");
    constexpr std::array effect_offsets{0xacu,0x3cu,0x40u,0x190u,0x194u};
    for(unsigned n=0;n<effect_offsets.size();++n)read(data.timed_effect_source+effect_offsets[n],data.timed_effect_overrides[n]);
    if(data.local_players<0 || data.local_players>1 || std::ranges::any_of(data.timed_effect_overrides,[](auto word){return word!=0;}))
        throw FormatError("Completed main split or timed-boundary overrides lack an owned ordinary depth route");
    const Bytes global(memory.view(0x4c65c0u,0x74)),submitting(memory.view(0x491e38u,0x74));
    if(data.submitting_mode||data.submitting_scaled||data.viewport[0] || data.viewport[1] ||
       data.viewport[2]<=0 || data.viewport[3]<=0 ||
       !std::ranges::equal(global.slice(0,12),submitting.slice(0,12))||!std::ranges::equal(global.slice(0x30,8),submitting.slice(0x30,8))||
       !std::ranges::equal(global.slice(0x40,8),submitting.slice(0x40,8))||data.source_aa[0]||data.source_aa[1] ||
       !std::ranges::equal(memory.view(0x4922f4u,8),submitting.slice(0x40,8)))
        throw FormatError("Completed main receipt lacks its actual ordinary camera/viewport/AA aliases");
    for(auto word:data.projection_words)if(!std::isfinite(std::bit_cast<float>(word)))
        throw FormatError("Completed main source projection contains a nonfinite word");
    SourceViewProjectionBank bank;std::memcpy(&bank,data.projection_words.data(),sizeof(bank));
    const Vec3 eye{global.f32(0),global.f32(4),global.f32(8)};
    const float near=std::bit_cast<float>(data.near_far_words[0]),far=std::bit_cast<float>(data.near_far_words[1]);
    if(!std::isfinite(near)||!std::isfinite(far)||near<=0||far<=near||std::memcmp(&bank.camera_to_world.position,&eye,sizeof(eye)))
        throw FormatError("Completed main receipt projection/eye/planes differ");
    //226F0's640x480 test only selects the timed split. With the actual
    //override bank zero the ordinary13430 W-depth calculation and its
    //camera upload use this completed source viewport at every size.
    const auto camera=source_view_shader_bank(bank,far,eye,
        RenderViewport{0,0,float(data.viewport[3]),float(data.viewport[2]),1,false,false,0},false);
    for(const auto& v:camera)for(float f:v)if(!std::isfinite(f))throw FormatError("Completed main camera contains nonfinite source operands");
    std::memcpy(data.camera_words.data(),camera.data(),sizeof(data.camera_words));
    const float reciprocal=1.f/far,maximum=16777215.f;const std::array<float,4> clip{0,maximum,std::clamp((reciprocal*near)*maximum,0.f,maximum),std::clamp((reciprocal*far)*maximum,0.f,maximum)};
    std::memcpy(data.clip_words.data(),clip.data(),sizeof(clip));
    const SourceMainCameraRasterReceiptTu15 receipt(frame,data);
    struct ReadOnly {
        Impl& owner;ReadOnly(Impl& o):owner(o){
            source_runtime_register_write_guard(owner.bank,this,[](auto,auto){throw FormatError("Completed main callback cannot write source memory");});
            try{source_runtime_register_topology_guard(owner.bank,this,[](auto,auto){throw FormatError("Completed main callback cannot replace source backing");});}
            catch(...){source_runtime_unregister_write_guard(owner.bank,this);throw;}
            ++owner.render_read_borrows;
        }
        ~ReadOnly(){source_runtime_unregister_topology_guard(owner.bank,this);source_runtime_unregister_write_guard(owner.bank,this);--owner.render_read_borrows;}
    } read_only(*impl_);
    SourceExecutionObserverScope observation(memory);
    observer(receipt,memory);
}

void PhysicsLiveWorldTu15::completed_main_camera_observer(SourceCompletedMainCameraObserverTu15 observer){
    Impl::PublicCall active(*impl_,false);impl_->require_executor();if(impl_->execution_depth||impl_->render_read_borrows)throw FormatError("Main observer requires a completed source boundary");
    if(!impl_->scoped_main_camera_observer.expired())throw FormatError("Main camera observer slot has an active exclusive scoped owner");
    if(!observer)impl_->main_receipts.retire();impl_->main_camera_observer=std::move(observer);
}
SourceCompletedMainCameraObserverScopeTu15 PhysicsLiveWorldTu15::scoped_completed_main_camera_observer(SourceCompletedMainCameraObserverTu15 observer){
    Impl::PublicCall active(*impl_,false);impl_->require_executor();
    if(impl_->execution_depth || impl_->render_read_borrows || !observer)
        throw FormatError("Scoped main observer requires a completed source boundary and callback");
    if(impl_->main_camera_observer || !impl_->scoped_main_camera_observer.expired())
        throw FormatError("Main camera observer slot already has an exclusive owner");
    auto state=std::make_shared<detail::MainCameraObserverBinding>(std::move(observer));
    impl_->main_receipts.retire();impl_->scoped_main_camera_observer=state;
    return SourceCompletedMainCameraObserverScopeTu15(std::move(state));
}
void PhysicsLiveWorldTu15::inspect_render_memory(const SourceRenderMemoryInspectorTu15& inspect)const {
    std::unique_lock gate(impl_->call_gate,std::try_to_lock);impl_->require_executor();
    if(!gate.owns_lock()||!inspect||impl_->public_calls||impl_->execution_depth||impl_->render_read_borrows||impl_->continuation_fault)
        throw FormatError("Read-only render memory requires a completed actual World boundary");
    Impl::PublicCall active(*impl_,false);
    const auto state=std::make_shared<detail::MainReadBorrow>(impl_->main_receipts.life,impl_->main_receipts.frame,impl_.get(),&impl_->bank,impl_->main_thread);
    const SourceRenderMemoryBorrowTu15 token(state);
    struct Scope {
        Impl& owner;std::shared_ptr<detail::MainReadBorrow> state;
        Scope(Impl& o,std::shared_ptr<detail::MainReadBorrow> s):owner(o),state(std::move(s)){
            source_runtime_register_write_guard(owner.bank,this,[](auto,auto){throw FormatError("Render borrow cannot write source memory");});
            try{source_runtime_register_topology_guard(owner.bank,this,[](auto,auto){throw FormatError("Render borrow cannot replace source backing");});}
            catch(...){source_runtime_unregister_write_guard(owner.bank,this);throw;}
            ++owner.render_read_borrows;
        }
        ~Scope(){state->active=false;source_runtime_unregister_topology_guard(owner.bank,this);source_runtime_unregister_write_guard(owner.bank,this);--owner.render_read_borrows;}
    } scope(*impl_,state);
    SourceExecutionObserverScope observation(impl_->bank);
    inspect(token,impl_->bank);
}

std::uint32_t PhysicsLiveWorldTu15::call(std::uint32_t p,std::span<const std::uint32_t>a){
    SourceExecutionCallScope journal(&impl_->bank,SourceExecutionCallKind::CallSource,[&]{return source_execution_arguments(p,a);});
    Impl::PublicCall active(*impl_);const auto value=impl_->call(p,a);journal.complete([&]{return source_execution_result(value);});return value;
}
std::uint32_t PhysicsLiveWorldTu15::call_actual(std::uint32_t p,std::span<const std::uint32_t>a){
    // Store census of a native-called whole-engine entry (HALO2_TICK_OWNER_CENSUS=<hex>).
    if(p && impl_->tick_owner_census_entry==p) {
        std::uint32_t result=0;impl_->tick_owner_census([&]{result=impl_->call_actual(p,a);});return result;
    }
    SourceExecutionCallScope journal(&impl_->bank,SourceExecutionCallKind::CallActualSource,[&]{return source_execution_arguments(p,a);});
    Impl::PublicCall active(*impl_);const auto value=impl_->call_actual(p,a);journal.complete([&]{return source_execution_result(value);});return value;
}
void PhysicsLiveWorldTu15::append_render_attachments(SourceBspPartCommandState& state,
    const SourceObjectAdmission& queue,std::uint32_t mode) {
    SourceExecutionCallScope journal(&impl_->bank,SourceExecutionCallKind::RenderAttachments,[&]{return source_execution_arguments(state,queue,mode);});
    Impl::PublicCall active(*impl_);impl_->append_render_attachments(state,queue,mode);
    journal.complete([&]{return source_execution_attachment_result(state);});
}
void PhysicsLiveWorldTu15::preload_render_model(std::uint32_t model){Impl::PublicCall active(*impl_);impl_->preload_render_model(model);}
void PhysicsLiveWorldTu15::begin_model_frame(){
    SourceExecutionCallScope journal(&impl_->bank,SourceExecutionCallKind::BeginModelFrame,[]{return std::vector<std::byte>{};});
    Impl::PublicCall active(*impl_);impl_->begin_model_frame();
}
void PhysicsLiveWorldTu15::publish_render_visibility(const SourcePortalVisibilitySet& visibility){
    SourceExecutionCallScope journal(&impl_->bank,SourceExecutionCallKind::RenderVisibility,[&]{return source_execution_arguments(visibility);});
    Impl::PublicCall active(*impl_);impl_->publish_render_visibility(visibility);
}
void PhysicsLiveWorldTu15::begin_model_view(){
    SourceExecutionCallScope journal(&impl_->bank,SourceExecutionCallKind::BeginModelView,[]{return std::vector<std::byte>{};});
    Impl::PublicCall active(*impl_);impl_->call_actual(0x22830u);
}
std::optional<std::vector<Transform>> PhysicsLiveWorldTu15::rendered_world_nodes(std::uint32_t object)const {
    Impl::PublicCall active(*impl_,false);
    const auto nodes=impl_->rendered_model_nodes.current(object);
    if(!nodes)return std::nullopt;
    return std::vector<Transform>(nodes->begin(),nodes->end());
}
bool PhysicsLiveWorldTu15::has_rendered_world_nodes(std::uint32_t object)const {
    Impl::PublicCall active(*impl_,false);
    return impl_->rendered_model_nodes.current(object).has_value();
}
std::vector<Transform> PhysicsLiveWorldTu15::completed_body_world_nodes(std::uint32_t object) {
    Impl::PublicCall active(*impl_,false);
    return impl_->completed_body_world_nodes(object);
}
bool PhysicsLiveWorldTu15::request_render_geometry(std::uint32_t flags,std::uint32_t header) {
    SourceExecutionCallScope journal(&impl_->bank,SourceExecutionCallKind::RenderGeometry,[&]{return source_execution_arguments(flags,header);});
    Impl::PublicCall active(*impl_);
    const bool result=impl_->geometry_resource_request(flags,header);
    journal.complete([&]{return source_execution_result(std::uint32_t(result));});return result;
}
bool PhysicsLiveWorldTu15::request_render_geometry_tu15(std::uint32_t flags,std::uint32_t header,NativeTu15PhysicsFrameFp& arithmetic) {
    Impl::PublicCall active(*impl_);
    return impl_->geometry_resource_request(flags,header,arithmetic);
}
std::uint32_t PhysicsLiveWorldTu15::classify_render_lighting_tu15(std::uint32_t object,std::uint32_t model,
    std::uint32_t instance,NativeTu15PhysicsFrameFp& arithmetic) {
    Impl::PublicCall active(*impl_);
    static const bool reference=[]{const auto* p=std::getenv("HALO2_REFERENCE_RENDER_LIGHTING");return p&&*p;}();
    if(reference) {
        ++impl_->geometry_request_stats.lighting_reference;
        auto abi=impl_->frame({});abi.gp[0]=object;abi.gp[1]=instance;abi.gp[2]=model;
        abi.x87_status=arithmetic.status;abi.floating_point=SourcePhysicsFactoryFloatingPoint{arithmetic.control_word,arithmetic.mxcsr};
        impl_->run_actual(0x2cfe0u,abi);
        arithmetic={abi.floating_point->x87_control_word,abi.x87_status,abi.floating_point->mxcsr};return abi.gp[0];
    }
    ++impl_->geometry_request_stats.lighting;
    NativeTu15RenderLightingServices services;
    services.request=[&](auto header,auto& fp){return impl_->geometry_resource_request(3u,header,fp);};
    return native_tu15_render_lighting_2cfe0(impl_->bank,object,model,instance,arithmetic,services);
}
std::uint32_t PhysicsLiveWorldTu15::collect_render_bsp_units_tu15(NativeTu15PhysicsFrameFp& arithmetic) {
    Impl::PublicCall active(*impl_);const auto context=word(impl_->bank,0x4cd3a0u);
    static const bool reference=[]{const auto* p=std::getenv("HALO2_REFERENCE_BANK_DRAW_UNITS");return p&&*p;}();
    if(reference) {
        ++impl_->geometry_request_stats.bank_bsp_reference;
        const auto invoke=[&](auto entry,auto& abi) {
            abi.x87_status=arithmetic.status;abi.floating_point=SourcePhysicsFactoryFloatingPoint{arithmetic.control_word,arithmetic.mxcsr};
            impl_->run_actual(entry,abi);arithmetic={abi.floating_point->x87_control_word,abi.x87_status,abi.floating_point->mxcsr};
        };
        auto call=impl_->frame({});invoke(0x2cb10u,call);
        const auto before=word(impl_->bank,0x4cd398u);
        call=impl_->frame({});call.gp[3]=context;invoke(0x135ea0u,call);
        call=impl_->frame(std::array{context});invoke(0x136030u,call);
        const auto after=word(impl_->bank,0x4cd398u);
        if(after>before)impl_->geometry_request_stats.bank_bsp_reference_units+=after-before;
        return context;
    }
    ++impl_->geometry_request_stats.bank_bsp;
    NativeTu15DrawUnitServices services;
    services.lighting.request=[&](auto header,auto& fp){return impl_->geometry_resource_request(3u,header,fp);};
    native_tu15_draw_units_begin_2cb10(impl_->bank);
    const auto before=word(impl_->bank,0x4cd398u);
    native_tu15_draw_clusters_135ea0(impl_->bank,context,arithmetic,services);
    native_tu15_draw_instances_136030(impl_->bank,context,arithmetic,services);
    const auto after=word(impl_->bank,0x4cd398u);
    if(after>before)impl_->geometry_request_stats.bank_bsp_units+=after-before;
    return context;
}

std::uint32_t PhysicsLiveWorldTu15::render_object_root(std::uint32_t object) const {
    Impl::PublicCall active(*impl_,false);impl_->require_executor();
    return native_tu15_render_root_owner(impl_->bank,object);
}
void PhysicsLiveWorldTu15::append_light_parent_biped_tu15(std::uint32_t definition_data,std::uint32_t shadow_address,
    std::uint32_t owner,std::uint32_t context) {
    Impl::PublicCall active(*impl_);NativeTu15LightParentServices services;
    static const bool reference=[]{const auto* p=std::getenv("HALO2_REFERENCE_LIGHT_PARENT_BIPED");return p&&*p;}();
    if(reference)services.append=[&](auto queue,auto object,auto flags,auto value,auto association,auto entry_eax) {
        auto abi=impl_->frame(std::array{object,flags,value,association});abi.gp[0]=entry_eax;abi.gp[1]=queue;
        impl_->run_actual(0x166b60u,abi);return NativeTu15ObjectQueueResult{bool(abi.gp[0]&255u),abi.gp[0],abi.gp[1],abi.gp[2]};
    };
    const auto result=native_tu15_light_parent_biped_31ec2(impl_->bank,definition_data,shadow_address,owner,context,services);
    auto& stats=impl_->geometry_request_stats;++stats.light_parent_tested;
    stats.light_parent_taken+=result.taken;stats.light_parent_none+=result.owner_none;stats.light_parent_steps+=result.steps;
    if(result.taken&&!result.owner_none){if(result.queue.appended)++stats.light_parent_appended;else ++stats.light_parent_refused;}
}
std::uint32_t PhysicsLiveWorldTu15::render_light_parent_biped(std::uint32_t owner) const {
    Impl::PublicCall active(*impl_,false);impl_->require_executor();
    return native_tu15_light_parent_biped_walk(impl_->bank,owner).object;
}
void PhysicsLiveWorldTu15::set_effect_light_full_f8_tu15(std::uint32_t light) {
    Impl::PublicCall active(*impl_);impl_->require_executor();auto& m=impl_->bank;
    const SourceRawDatumPoolServices storage{.read=[&](auto at,auto n){return m.view(at,n);}};
    const auto pool=word(m,0x4ecbdcu),record=source_raw_datum_lookup(pool,light,storage);
    if(!record||word(m,pool+0x24u)!=0x110u||Bytes(m.view(record,2)).u16(0)!=std::uint16_t(light>>16))
        throw FormatError("Sphere31650 lost its live light generation");
    const auto at=record+0xf8u,value=word(m,0x46a0d0u);impl_->last_instruction=0x31867u;
    const auto observe=source_physics_store_observers_tu15({},impl_->physics_store_observer);
    if(observe) {
        SourcePhysicsContactRecordStore event{0x31867u,at,std::vector<std::byte>(4),std::vector<std::byte>(4)};
        m.read(at,event.before);for(unsigned n=0;n<4;++n)event.written[n]=std::byte(value>>(8*n));
        m.write(at,event.written);observe(event);
    }else put(m,at,value);
    ++impl_->geometry_request_stats.light_flags_f8;
}
void PhysicsLiveWorldTu15::reference_effect_light_flags_tu15(const SourceEffectLightFlagReference31650& input) {
    const auto* selected=std::getenv("HALO2_REFERENCE_LIGHT_FLAGS_31650");
    if(!selected||!*selected||*selected=='0')throw FormatError("Original31650 comparison requires its explicit reference control");
    Impl::PublicCall active(*impl_);impl_->require_executor();auto& m=impl_->bank;
    const SourceRawDatumPoolServices storage{.read=[&](auto at,auto n){return m.view(at,n);}};
    const auto pool=word(m,0x4ecbdcu),record=source_raw_datum_lookup(pool,input.light,storage);
    if(!record||word(m,pool+0x24u)!=0x110u||Bytes(m.view(record,2)).u16(0)!=std::uint16_t(input.light>>16))
        throw FormatError("Original sphere31650 lost its live light generation");
    const auto definition=word(m,record+4u),tag=word(m,0x4f0414u)+16u*(definition&65535u);
    if(word(m,tag+4u)!=definition)throw FormatError("Original sphere31650 lost its definition generation");
    struct Saved {std::uint32_t at;std::vector<std::byte> bytes;};
    std::vector<Saved> saved;std::vector<std::pair<std::uint32_t,std::vector<std::byte>>> writes;
    const auto plan=[&](std::uint32_t at,std::span<const std::byte> bytes) {
        if(bytes.empty())return;m.validate_mutable_view(at,bytes.size());
        const auto before=m.view(at,bytes.size());saved.push_back({at,{before.begin(),before.end()}});
        writes.emplace_back(at,std::vector<std::byte>(bytes.begin(),bytes.end()));
    };
    const auto value=[&](auto at,const auto& v){plan(at,std::as_bytes(std::span(&v,1)));};
    const std::array<std::span<const SourceBspAdmissionRecord>,3> rows{
        input.bsp_before.clusters,input.objects_before.objects,input.bsp_before.instances};
    for(unsigned n=0;n<3;++n) {
        const auto header=word(m,0x5598f8u+std::array{12u,20u,24u}[n]),capacity=word(m,header);
        if(!capacity||capacity>32767u||rows[n].size()>=capacity)
            throw FormatError("Original sphere31650 projection exceeds its existing queue");
        std::vector<std::uint16_t> flags,associations;std::vector<std::uint32_t> ids,other;
        for(const auto& row:rows[n]){flags.push_back(row.flags);ids.push_back(row.id);other.push_back(row.other);associations.push_back(row.association);}
        plan(word(m,header+8u),std::as_bytes(std::span(flags)));plan(word(m,header+12u),std::as_bytes(std::span(ids)));
        plan(word(m,header+16u),std::as_bytes(std::span(other)));plan(word(m,header+20u),std::as_bytes(std::span(associations)));
        value(header+4u,std::uint16_t(rows[n].size()));
    }
    const auto before_f8=word(m,record+0xf8u),expected_f8=input.full_f8?word(m,0x46a0d0u):before_f8;
    bool completed{};
    struct Restore {
        SourceRuntimeMemory& memory;const std::vector<Saved>& saved;std::uint32_t f8,before;bool& completed;
        ~Restore(){for(auto p=saved.rbegin();p!=saved.rend();++p)memory.write(p->at,p->bytes);if(!completed)put(memory,f8,before);}
    } restore{m,saved,record+0xf8u,before_f8,completed};
    for(const auto& [at,bytes]:writes)m.write(at,bytes);
    auto call=impl_->frame(std::array{input.owner,input.root,1u,0u});const auto shadow=call.gp[4]+0x80u;
    const std::byte clear{};m.write(shadow,std::span(&clear,1));put(m,call.gp[4]+16u,shadow);
    call.gp[0]=input.light;call.gp[1]=definition;call.gp[6]=0x5598f8u;
    impl_->run_actual(0x31650u,call);
    const std::array<std::span<const SourceBspAdmissionRecord>,3> expected{
        input.bsp_after.clusters,input.objects_after.objects,input.bsp_after.instances};
    for(unsigned n=0;n<3;++n) {
        const auto header=word(m,0x5598f8u+std::array{12u,20u,24u}[n]);
        if(Bytes(m.view(header+4u,2)).u16(0)!=expected[n].size())throw FormatError("Sphere31650 original queue count differs");
        for(unsigned i=0;i<expected[n].size();++i) {
            const auto& row=expected[n][i];
            if(Bytes(m.view(word(m,header+8u)+2*i,2)).u16(0)!=row.flags||word(m,word(m,header+12u)+4*i)!=row.id||
                word(m,word(m,header+16u)+4*i)!=row.other||Bytes(m.view(word(m,header+20u)+2*i,2)).u16(0)!=row.association)
                throw FormatError("Sphere31650 native flags differ from unchanged original code");
            if(n==1)input.objects_after.objects[i].flags=Bytes(m.view(word(m,header+8u)+2*i,2)).u16(0);
        }
    }
    if(word(m,record+0xf8u)!=expected_f8||m.view(shadow,1)[0]!=std::byte{})
        throw FormatError("Sphere31650 native F8/shadow byte differs from unchanged original code");
    completed=true; // Keep the genuine F8 output; the temporary queues retire.
}
std::uint32_t PhysicsLiveWorldTu15::render_attachment_marker(std::uint32_t object,std::int16_t attachment) const {
    Impl::PublicCall active(*impl_,false);impl_->require_executor();
    return native_tu15_render_attachment_marker(impl_->bank,object,attachment);
}
bool PhysicsLiveWorldTu15::render_object_has_view_priority(std::uint32_t object) const {
    Impl::PublicCall active(*impl_,false);impl_->require_executor();
    NativeTu15PhysicsFrameFp environment{fp.x87_control_word,0,fp.mxcsr};
    return native_tu15_render_owner_has_view_priority(impl_->bank,object,environment);
}
std::array<std::uint32_t,3> PhysicsLiveWorldTu15::render_light_up_vector(std::uint32_t up,std::uint32_t forward) const {
    Impl::PublicCall active(*impl_,false);impl_->require_executor();
    const auto vector=[&](std::uint32_t at){return std::array{word(impl_->bank,at),word(impl_->bank,at+4u),word(impl_->bank,at+8u)};};
    NativeTu15PhysicsFrameFp environment{fp.x87_control_word,0,fp.mxcsr};
    return native_tu15_light_orthonormal_up(impl_->bank,vector(up),vector(forward),environment).up;
}
SourceObjectAdmission PhysicsLiveWorldTu15::admit_render_objects(const SourcePortalVisibilitySet& visibility,
    const SourceObjectAdmissionInput& input,std::span<const std::array<std::uint32_t,4>> prior)const {Impl::PublicCall active(*impl_,false);
    const auto& b=impl_->bank;
    if(!impl_->session_configured)throw FormatError("TU1.5 object admission requires the current session");
    static const bool reference=[] {
        const auto saved=errno;const auto *p=std::getenv("HALO2_REFERENCE_OBJECT_ADMISSION_COPY");
        const bool enabled=p && *p;errno=saved;return enabled;
    }();
    // This reader only takes const bank views. No service, source mutation
    // or topology change intervenes on the retained World executor.
    const bool borrow=!reference && std::this_thread::get_id()==impl_->main_thread &&
        !impl_->execution_depth && !impl_->nested_caller_frame;
    return source_object_admission_memory(visibility,{word(b,0x4ecbd0u),word(b,0x4eabb0u),
        word(b,0x4eabb4u),word(b,0x4eaba4u),word(b,0x4eaba8u),
        [&](auto address,auto size){return b.view(address,size);},borrow},input,prior);
}
SourceObjectClusterMemberships PhysicsLiveWorldTu15::render_cluster_memberships()const {
    Impl::PublicCall active(*impl_,false);const auto& b=impl_->bank;
    if(!impl_->session_configured)throw FormatError("Source cluster census requires the current session");
    const auto count=impl_->cache_owner.load_source_bsp_admission(impl_->bsp.index).clusters.size();
    return source_object_cluster_memberships({word(b,0x4ecbd0u),word(b,0x4eabb0u),
        word(b,0x4eabb4u),word(b,0x4eaba4u),word(b,0x4eaba8u),
        [&](auto address,auto size){return b.view(address,size);}},count);
}
SourceObjectDrawCollector PhysicsLiveWorldTu15::build_world_model(std::uint32_t object,unsigned view,
    unsigned players,bool modifier,float metric,float lighting_metric){
    SourceExecutionCallScope journal(&impl_->bank,SourceExecutionCallKind::BuildWorldModel,[&]{return source_execution_arguments(object,view,players,modifier,metric,lighting_metric);});
    Impl::PublicCall active(*impl_);
    return impl_->build_world_model(object,view,players,modifier,metric,lighting_metric);
}
void PhysicsLiveWorldTu15::build_render_model(SourceObjectDrawCollector& collector,const SourceObjectBuildRequest& request,
    unsigned view,unsigned players,bool modifier) {Impl::PublicCall active(*impl_);
    impl_->build_render_model(collector,request,view,players,modifier);
}
SourceWeaponEffectPresentation PhysicsLiveWorldTu15::request_weapon_effect(const WeaponEffectInput&i){Impl::PublicCall active(*impl_);return impl_->request_weapon_effect(i);}
void PhysicsLiveWorldTu15::populate_weapon_targeting(std::uint32_t p,std::uint32_t o,std::span<std::byte,0x5c> c){Impl::PublicCall active(*impl_);impl_->populate_weapon_targeting(p,o,c);}
void PhysicsLiveWorldTu15::populate_weapon_selection(std::uint32_t u,std::span<std::byte,0x5c> c,bool s){Impl::PublicCall active(*impl_);impl_->populate_weapon_selection(u,c,s);}
std::uint32_t PhysicsLiveWorldTu15::weapon_hud_target_flags(std::uint32_t unit){Impl::PublicCall active(*impl_);return impl_->weapon_hud_target_flags(unit);}
WeaponHudTarget PhysicsLiveWorldTu15::weapon_hud_target(std::uint32_t weapon){Impl::PublicCall active(*impl_);return impl_->weapon_hud_target(weapon);}
SourceWeaponHudState PhysicsLiveWorldTu15::weapon_hud_state(std::uint32_t weapon){Impl::PublicCall active(*impl_);return impl_->weapon_hud_state(weapon);}
VehicleWeaponHudStatus PhysicsLiveWorldTu15::vehicle_weapon_hud(std::uint32_t unit){Impl::PublicCall active(*impl_);return impl_->vehicle_weapon_hud(unit);}
std::optional<ParticleCollisionHit> PhysicsLiveWorldTu15::particle_collision(std::uint32_t f,Vec3 p,Vec3 d){
    SourceExecutionCallScope journal(&impl_->bank,SourceExecutionCallKind::ParticleCollision,[&]{return source_execution_arguments(f,p,d);});
    Impl::PublicCall active(*impl_);auto result=impl_->particle_collision(f,p,d);
    journal.complete([&]{return source_execution_collision_result(result);});return result;
}
bool PhysicsLiveWorldTu15::objective_waypoint_occluded(Vec3 p,Vec3 e,std::uint32_t flags,std::uint32_t viewer,std::uint32_t target) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if(!source_execution_inputs(impl_->bank)) {
        Impl::PublicCall active(*impl_);
        NativeTu15PhysicsFrameFp arithmetic{fp.x87_control_word,0,fp.mxcsr};
        const auto observe=source_physics_store_observers_tu15({},impl_->physics_store_observer);
        impl_->last_instruction=0x16cea0u;
        return source_objective_waypoint_query_world_tu15(impl_->bank,p,e,flags,viewer,target,arithmetic,observe);
    }
#endif
    // An attached source execution transcript retains its existing calls.
    constexpr std::uint32_t start=0x60041400u,end=0x60041420u,result=0x60041500u;
    write_source_call_input(start,std::as_bytes(std::span(&p,1)));
    write_source_call_input(end,std::as_bytes(std::span(&e,1)));
    auto abi=prepare_source_call(std::array{flags,viewer,result});
    abi.gp[0]=start;abi.gp[1]=end;abi.gp[2]=target;
    run_actual(0x16cea0u,abi);return (abi.gp[0]&255u)!=0;
}
std::uint32_t PhysicsLiveWorldTu15::source_world()const{Impl::PublicCall active(*impl_,false);return word(impl_->bank,0x52be48);}
NativeRuntimeAddress PhysicsLiveWorldTu15::world()const {Impl::PublicCall active(*impl_,false);
    const auto source=source_world();
    return source?impl_->bank.native_address(source,4):NativeRuntimeAddress{};
}
void PhysicsLiveWorldTu15::initialize_map(){Impl::PublicCall active(*impl_);impl_->initialize_map();}
SourceOriginalCameraSeed PhysicsLiveWorldTu15::original_camera_seed()const {
    impl_->require_executor();Impl::PublicCall active(*impl_,false);
    if(!impl_->original_camera_seed.available())
        throw FormatError("Locally initialized original camera seed is unavailable");
    return impl_->original_camera_seed;
}
std::array<std::byte,0x5c> PhysicsLiveWorldTu15::collect_native_input(std::uint32_t player,
    unsigned view,float frame_seconds,float game_seconds,SourceCameraControllerState&controller,
    SourceObserverState&observer) {
    Impl::PublicCall active(*impl_);
    if(!impl_->native_input_devices || !impl_->native_input_initialized ||
        source_execution_inputs(impl_->bank) || view>=4 ||
        !std::isfinite(frame_seconds) || frame_seconds<0 ||
        !std::isfinite(game_seconds) || game_seconds<0)
        throw FormatError("Complete native collection requires its local device/sample owner and finite elapsed times");
    auto&bank=impl_->bank;
    const auto owner=impl_->record_player_for_look(player);
    if(!owner || word(bank,owner+0x28u,2)!=view)
        throw FormatError("Native collection requires the actual full player and logical view");
    const auto device=word(bank,owner+0x24u),locals=word(bank,0x4f54f0u);
    if(device>=4 || word(bank,locals+0xcu+view*4u)!=player ||
        word(bank,locals+0x1cu+device*4u)!=player)
        throw FormatError("Native collection lost its physical-device/player inverse association");
    const auto unit=word(bank,owner+0x2cu);
    const auto input=word(bank,0x4f9b54u)+0x14u+view*0x94u;
    const auto retained=0x60070000u+(player&0xffffu)*0xa0u;
    const auto source_controller=0x4f5514u+view*0x140u;
    const auto source_observer=0x4f64a4u+view*0x358u;
    struct Context {
        SourceRuntimeMemory&bank;
        std::vector<std::pair<std::uint32_t,std::vector<std::byte>>> saved;
        void save(std::uint32_t at,std::size_t count) {
            std::vector<std::byte> bytes(count);bank.read(at,bytes);
            saved.emplace_back(at,std::move(bytes));
        }
        ~Context(){for(auto i=saved.rbegin();i!=saved.rend();++i)bank.write(i->first,i->second);}
    } context{bank,{}};
    context.save(input,0x94);context.save(source_controller,sizeof(controller));
    context.save(source_observer,sizeof(observer));
    if(word(bank,retained)==unit &&
        (word(bank,retained+0x94u)==player || word(bank,retained+0x94u)==0xffffffffu))
        bank.write(input,bank.view(retained,0x94));
    else if(word(bank,input)!=unit) {
        auto a=impl_->frame({});
        source_execution_untracked(bank,0x18a0c0u);Impl::Execution execution(*impl_);
        SourcePhysicsContactRecordObserver observed;
        if(impl_->physics_store_observer)observed=[this,collector=impl_->physics_store_observer](const auto&store){
            impl_->last_instruction=store.instruction;collector(store);
        };
        native_tu15_initialize_bound_look_controller(bank,view,unit,
            {a.floating_point->x87_control_word,a.x87_status,a.floating_point->mxcsr,a.x87_depth},
            !impl_->physics_store_observer||impl_->physics_store_observer_read_only,observed,&impl_->native_input_collection_look_initialization);
    }
    bank.write(source_controller,std::as_bytes(std::span(controller)));
    bank.write(source_observer,std::as_bytes(std::span(observer)));
    constexpr auto output=0x6005c200u;
    std::array<std::byte,0x5c> command;initialize_source_neutral_command(command);
    bank.write(output,command);
    impl_->call_actual(0x1898a0u,std::array{player,std::bit_cast<std::uint32_t>(frame_seconds),
        std::bit_cast<std::uint32_t>(game_seconds),output});
    bank.read(output,command);
    if(!source_player_command_valid(command))
        throw FormatError("Original1898A0 produced an invalid native command");
    bank.write(retained,bank.view(input,0x94));put(bank,retained+0x94u,player);
    bank.read(source_controller,std::as_writable_bytes(std::span(controller)));
    bank.read(source_observer,std::as_writable_bytes(std::span(observer)));
    return command;
}
void PhysicsLiveWorldTu15::initialize_native_input(NativeTu15InputSelection selection) {
    Impl::PublicCall active(*impl_);
    if(source_execution_inputs(impl_->bank))
        throw FormatError("Native physical input construction requires its independent local input world");
    if(impl_->native_input_devices)
        throw FormatError("Native physical input already has its retained owner");
    for(unsigned device=0;device<4;++device)
        if(word(impl_->bank,0x4f2a9cu+device*4u))
            throw FormatError("Native input construction cannot adopt existing or received device handles");
    mount_native_tu15_input_collection_data(impl_->bank);
    if(!impl_->native_input_initialized) {
        for(unsigned device=0;device<4;++device)
            if(word(impl_->bank,0x55d770u+device*0xc74u)&0x10u)
                throw FormatError("Native input construction cannot adopt an incoming selected profile");
        impl_->call_actual(0x192380u);
    }
    impl_->native_input_devices=std::make_unique<NativeTu15InputDevices>(impl_->bank,std::move(selection));
    try {
        impl_->call_actual(0x1273c0u);
        impl_->call_actual(0x21e5d0u);
        impl_->native_input_initialized=true;
    }catch(...) {
        try{impl_->call_actual(0x127430u);}catch(...){}
        impl_->native_input_devices.reset();throw;
    }
}
void PhysicsLiveWorldTu15::publish_native_input_profile(unsigned device,const SourceFullPlayerProfile&profile,
    const SourceMachineIdentity&machine) {
    Impl::PublicCall active(*impl_);
    if(!impl_->native_input_devices || device>=4 || source_execution_inputs(impl_->bank))
        throw FormatError("Native selected profile requires its actual local device/input owner");
    constexpr auto argument=0x6005c000u;
    impl_->bank.write(0x4dc42cu,std::as_bytes(std::span(machine)));
    impl_->bank.write(argument,std::as_bytes(std::span(profile)));
    impl_->call_actual(0x192931u,std::array{device,argument,0xffffffffu});
}
void PhysicsLiveWorldTu15::sample_native_input() {
    Impl::PublicCall active(*impl_);
    if(!impl_->native_input_devices)
        throw FormatError("Native physical sampling requires its original device owner");
    impl_->native_input_devices->clear_calls();
    impl_->call_actual(0x127460u);
    impl_->call_actual(0x21e650u);
}
void PhysicsLiveWorldTu15::close_native_input() {
    Impl::PublicCall active(*impl_);
    if(!impl_->native_input_devices)return;
    impl_->native_input_devices->clear_calls();
    impl_->call_actual(0x127430u);
    impl_->native_input_devices.reset();
}
void PhysicsLiveWorldTu15::admit_renderer_palette(RendererPaletteFactory factory) {
    Impl::PublicCall active(*impl_);
    if(impl_->session_configured || impl_->renderer_palette)
        throw FormatError("Native source palette admission requires an unconfigured world without a prior graphics owner");
    mount_native_tu15_renderer_palette_data(impl_->bank);
    impl_->renderer_palette=std::make_unique<NativeTu15RendererPalette>(impl_->bank,std::move(factory));
}
std::size_t PhysicsLiveWorldTu15::source_bsp_index()const{Impl::PublicCall active(*impl_,false);return impl_->bsp.index;}
void PhysicsLiveWorldTu15::switch_campaign_bsp(std::size_t b){Impl::PublicCall active(*impl_);impl_->switch_campaign_bsp(b);}
void PhysicsLiveWorldTu15::request_campaign_bsp(std::int16_t target) {
    Impl::PublicCall active(*impl_);
    native_campaign_request_bsp_tu15(impl_->bank,target,impl_->physics_store_observer);
}
std::optional<std::int16_t> PhysicsLiveWorldTu15::pending_campaign_bsp() const {
    Impl::PublicCall active(*impl_);
    return native_campaign_pending_bsp_tu15(impl_->bank);
}
void PhysicsLiveWorldTu15::complete_campaign_bsp_request() {
    Impl::PublicCall active(*impl_);
    native_campaign_complete_bsp_tu15(impl_->bank,impl_->physics_store_observer);
}
void PhysicsLiveWorldTu15::publish_failed_campaign_bsp_notice() {
    Impl::PublicCall active(*impl_);
    SourcePhysicsContactRecordObserver observe;
    if(impl_->physics_store_observer)observe=[this](const auto &event) {
        impl_->last_instruction=event.instruction;
        impl_->physics_store_observer(event);
    };
    native_campaign_publish_bsp_completion_notice_tu15(impl_->bank,observe);
}
std::uint32_t PhysicsLiveWorldTu15::source_object_pool()const{Impl::PublicCall active(*impl_,false);return word(impl_->bank,0x4ecbd0u);}
std::uint32_t PhysicsLiveWorldTu15::source_player_pool()const{Impl::PublicCall active(*impl_,false);return word(impl_->bank,0x4f54f4u);}
NativeRuntimeAddress PhysicsLiveWorldTu15::object_pool()const{Impl::PublicCall active(*impl_,false);return impl_->bank.native_address(source_object_pool(),0x4c);}
NativeRuntimeAddress PhysicsLiveWorldTu15::player_pool()const{Impl::PublicCall active(*impl_,false);return impl_->bank.native_address(source_player_pool(),0x4c);}
void PhysicsLiveWorldTu15::construct_player(std::uint32_t p,unsigned u,
    const SourcePlayerConfiguration&c,const SourceMachineIdentity&m){Impl::PublicCall active(*impl_);impl_->construct_player(p,u,c,m);}
bool PhysicsLiveWorldTu15::uses_scenario_player_spawns(std::span<const Spawn> starts)const{
    Impl::PublicCall active(*impl_);return impl_->uses_scenario_player_spawns(starts);}
std::uint32_t PhysicsLiveWorldTu15::birth_player(std::uint32_t player){
    Impl::PublicCall active(*impl_);return impl_->birth_player(player);}
SourcePlayerConfiguration PhysicsLiveWorldTu15::update_player_configuration(std::uint32_t p,const SourcePlayerConfiguration &c) {
    Impl::PublicCall active(*impl_);return impl_->update_player_configuration(p,c);
}
SourceMultiplayerEngineStateTu15 PhysicsLiveWorldTu15::multiplayer_engine_state()const {
    Impl::PublicCall active(*impl_,false);
    auto& memory=impl_->bank;const auto engine=word(memory,0x4f63b8u),options=word(memory,0x4f3218u);
    if(!impl_->session_configured || !engine || !options || word(memory,options+8u)!=2u)
        throw FormatError("TU1.5 engine observation requires its configured multiplayer world");
    SourceMultiplayerEngineStateTu15 result;
    auto& round=result.round;
    const auto short_at=[&](auto address){return std::bit_cast<std::int16_t>(std::uint16_t(word(memory,address,2)));};
    round.flags=word(memory,engine);round.phase=short_at(engine+0x6cu);round.index=short_at(engine+0x6eu);
    round.start_tick=word(memory,engine+0x70u);
    for(unsigned i=0;i<round.ranking.size();++i)round.ranking[i]=word(memory,engine+0x74u+i*4u);
    round.clock_seconds=short_at(engine+0xe0u);
    round.countdown=std::bit_cast<std::int32_t>(word(memory,engine+0xc00u));
    round.status=std::bit_cast<std::int32_t>(word(memory,engine+0xc04u));
    memory.read(engine+0x304u,std::as_writable_bytes(std::span(&result.statistics,1)));
    result.recording.enabled=word(memory,0x51dfa0u,1)!=0;
    result.recording.frozen=word(memory,0x51dfa1u,1)!=0;
    result.game_over={word(memory,options+0x1128u,1)!=0,word(memory,options+0x1129u,1)!=0,
        std::bit_cast<std::int32_t>(word(memory,options+0x112cu))};
    result.retained_teams=std::uint16_t(word(memory,engine+0xeu,2));
    result.available_teams=std::uint16_t(word(memory,engine+4u,2));
    result.finalized=word(memory,engine+0xc08u,1)!=0;return result;
}
SourceMultiplayerEngineEntityTu15 PhysicsLiveWorldTu15::multiplayer_engine_entity()const {
    Impl::PublicCall active(*impl_,false);
    if(!impl_->session_configured)
        throw FormatError("TU1.5 engine entity requires its configured multiplayer world");
    return source_multiplayer_engine_entity_tu15(impl_->bank,fp);
}
void PhysicsLiveWorldTu15::observe_multiplayer_round_end(std::function<void(const SourceMultiplayerRoundEndTu15 &)> observer) {
    Impl::PublicCall active(*impl_);impl_->multiplayer_round_end_observer=std::move(observer);
}
void PhysicsLiveWorldTu15::observe_multiplayer_events(std::function<void(const SourceMultiplayerEventTu15 &)> observer) {
    Impl::PublicCall active(*impl_);impl_->multiplayer_event_observer=std::move(observer);
}
void PhysicsLiveWorldTu15::set_local_player(std::uint32_t p,std::int16_t v){Impl::PublicCall active(*impl_);impl_->set_local_player(p,v);}
void PhysicsLiveWorldTu15::set_player_input_user(std::uint32_t p,std::int16_t u){Impl::PublicCall active(*impl_);impl_->set_player_input_user(p,u);}
void PhysicsLiveWorldTu15::publish_native_observer_position(unsigned view,Vec3 position) {
    SourceExecutionCallScope journal(&impl_->bank,SourceExecutionCallKind::ObserverPosition,[&]{return source_execution_arguments(view,position);});
    Impl::PublicCall active(*impl_);
    if(view>=4 || !std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z))
        throw FormatError("Native source observer requires a finite position and original local view");
    const auto locals=word(impl_->bank,0x4f54f0u);
    if(!locals || word(impl_->bank,locals+0xcu+view*4u)==0xffffffffu)
        throw FormatError("Native source observer has no actual local player");
    auto a=impl_->frame({});a.gp[1]=view;impl_->run_actual(0x172200u,a);
    if(!a.gp[0])throw FormatError("Native source observer has no selected BSP");
    for(unsigned n=0;n<3;++n)put(impl_->bank,a.gp[0]+n*4u,
        std::bit_cast<std::uint32_t>(n==0?position.x:n==1?position.y:position.z));
}
std::vector<SourceFirstPersonModelTu15> PhysicsLiveWorldTu15::prepare_first_person_models(unsigned view,
    Vec3 p,Vec3 f,Vec3 u,const SourceFirstPersonPhaseObserverTu15 &observer) {
    SourceExecutionCallScope journal(&impl_->bank,SourceExecutionCallKind::FirstPersonModels,[&]{return source_execution_arguments(view,p,f,u);});
    Impl::PublicCall active(*impl_);
    return impl_->prepare_first_person_models(view,p,f,u,observer);
}
FirstPersonViewBinding PhysicsLiveWorldTu15::first_person_view(unsigned v)const{Impl::PublicCall active(*impl_);return impl_->first_person_view(v);}
void PhysicsLiveWorldTu15::publish_roster_team(unsigned user,std::int8_t team){Impl::PublicCall active(*impl_);impl_->publish_roster_team(user,team);}
void PhysicsLiveWorldTu15::bind_player(std::uint32_t p,std::uint32_t o){Impl::PublicCall active(*impl_);impl_->bind_player(p,o);}
bool PhysicsLiveWorldTu15::depart_player(std::uint32_t p){Impl::PublicCall active(*impl_);return impl_->depart_player(p);}
SourcePlayerEquipmentTu15 PhysicsLiveWorldTu15::initialize_player_equipment(std::uint32_t p,std::uint32_t o){Impl::PublicCall active(*impl_);return impl_->initialize_player_equipment(p,o);}
SourcePlayerEquipmentTu15 PhysicsLiveWorldTu15::player_equipment(std::uint32_t o)const{Impl::PublicCall active(*impl_,false);return impl_->player_equipment(o);}
void PhysicsLiveWorldTu15::deliver_command(std::uint32_t p,std::uint32_t o,
    std::span<const std::byte,0x5c>c){Impl::PublicCall active(*impl_);impl_->deliver_command(p,o,c);}
void PhysicsLiveWorldTu15::prepare_player_look(std::uint32_t p,std::uint32_t o,
    std::span<std::byte,0x5c>c){Impl::PublicCall active(*impl_);impl_->prepare_player_look(p,o,c);}
std::optional<SourcePlayerActionTarget> PhysicsLiveWorldTu15::player_action_target(std::uint32_t p,std::uint32_t o) const {
    Impl::PublicCall active(*impl_);return impl_->player_action_target(p,o);
}
std::optional<Vec2> PhysicsLiveWorldTu15::player_look(std::uint32_t p,std::uint32_t o) const {
    Impl::PublicCall active(*impl_,false);return impl_->player_look(p,o);
}
void PhysicsLiveWorldTu15::bind_sound_user_settings(const std::filesystem::path &path) {Impl::PublicCall active(*impl_);
    impl_->sound_sdk_resources->bind_user_settings(SourceTu15UserSettings::load(path));
}
void PhysicsLiveWorldTu15::bind_native_sound_output(std::shared_ptr<SdlSoundPlatform> output,const std::filesystem::path &configuration) {
    Impl::PublicCall active(*impl_);impl_->require_sound_quiescent();
    if(word(impl_->bank,0x52d674u))throw FormatError("Native sound binding requires an unconstructed source driver");
    auto preference=std::make_unique<NativeTu15AudioPreference>(impl_->bank,output,native_tu15_load_audio_preference(configuration));
    auto dma=std::make_shared<SourceRuntimeSoundDmaResources>(impl_->bank,output,
        [owner=impl_.get()](std::uint32_t address,std::uint32_t bytes){
            if(!owner->arena)throw FormatError("DirectSound packet pages require the live game arena");
            return owner->arena->retain_physical_range(address,bytes);
        });
    auto reset=std::make_unique<SourceRuntimeSoundResetResources>(impl_->bank,output,tls);
    mount_native_tu15_sound_dma_imports(impl_->bank);
    preference->publish();
    impl_->sound_preference=std::move(preference);impl_->sound_output=std::move(output);
    impl_->sound_dma=std::move(dma);impl_->sound_reset=std::move(reset);
}
void PhysicsLiveWorldTu15::bind_sound_boot_smc_input(const std::filesystem::path &path) {Impl::PublicCall active(*impl_);
    impl_->require_sound_quiescent();
    source_mount_tu15_boot_smc_video_mode_input(impl_->bank,SourceBootSmcVideoModeInput::load(path));
}
void PhysicsLiveWorldTu15::observe_effect_light_births(SourceEffectLightBirthObserverTu15 observer) {Impl::PublicCall active(*impl_);
    impl_->effect_light_birth_observer=std::move(observer);
}
void PhysicsLiveWorldTu15::observe_sound_submissions(SourceSoundSubmitObserverTu15 observer) {Impl::PublicCall active(*impl_);
    impl_->sound_submit_observer=std::move(observer);
}
void PhysicsLiveWorldTu15::observe_sound_requests(SourceSoundRequestObserverTu15 observer) {Impl::PublicCall active(*impl_);
    impl_->sound_request_observer=std::move(observer);
}
void PhysicsLiveWorldTu15::observe_sound_requests_with_context(SourceSoundRequestContextObserverTu15 observer) {
    Impl::PublicCall active(*impl_);impl_->sound_request_context_observer=std::move(observer);
}
void PhysicsLiveWorldTu15::bind_match_sound_journal(MatchSoundJournal journal) {
    Impl::PublicCall active(*impl_);impl_->match_sound_journal=std::move(journal);
}
void PhysicsLiveWorldTu15::observe_multiplayer_sound_requests(SourceSoundRequestObserverTu15 observer) {
    Impl::PublicCall active(*impl_);impl_->multiplayer_sound_observer=std::move(observer);
}
void PhysicsLiveWorldTu15::observe_weapon_zoom_resets(SourceWeaponZoomResetObserverTu15 observer) {
    Impl::PublicCall active(*impl_);impl_->weapon_zoom_reset_observer=std::move(observer);
}
void PhysicsLiveWorldTu15::observe_weapon_zoom_sounds(SourceWeaponZoomSoundObserverTu15 observer) {
    Impl::PublicCall active(*impl_);impl_->weapon_zoom_sound_observer=std::move(observer);
}
void PhysicsLiveWorldTu15::observe_loop_sound_requests(SourceLoopSoundRequestObserverTu15 observer) {Impl::PublicCall active(*impl_);
    impl_->loop_sound_request_observer=std::move(observer);
}
void PhysicsLiveWorldTu15::answer_finished_loop_sounds(SourceLoopSoundFinishedTu15 answer) {Impl::PublicCall active(*impl_);
    impl_->loop_sound_finished=std::move(answer);
}
std::vector<SourceObjectLoopEmitterTu15> PhysicsLiveWorldTu15::object_loop_emitters() {
    SourceExecutionCallScope journal(&impl_->bank,SourceExecutionCallKind::ObjectLoopEmitters,
        []{return std::vector<std::byte>{};});
    Impl::PublicCall active(*impl_);
    auto& memory=impl_->bank;const auto pool=word(memory,0x4f9b5cu);
    if(!pool)throw FormatError("Native object-loop publication lost its constructed source pool");
    const auto capacity=word(memory,pool+0x20u),stride=word(memory,pool+0x24u),high=word(memory,pool+0x38u);
    if(capacity!=source_object_loop_emitter_capacity_tu15 || stride!=24 || high>capacity)
        throw FormatError("Native object-loop publication differs from original18B5E9 storage");
    const auto rows=word(memory,pool+0x44u),bits=word(memory,pool+0x48u);
    std::vector<SourceObjectLoopEmitterTu15> bank;
    for(unsigned index=0;index<high;++index) {
        if(!(word(memory,bits+(index/32u)*4u)&(1u<<(index%32u))))continue;
        const auto record=rows+index*stride;
        const auto flags=word(memory,record+4u,2);
        // Detached loops, player/weapon/vehicle listeners and nonordinary
        // definitions retain their real source owners. This publication is
        // the bounded plain attached-static route, including the grav lift.
        if(word(memory,record+3u,1)!=1 || (flags&1u))continue;
        const auto object=word(memory,record+0x10u),loop=(word(memory,record,2)<<16)|index;
        if(impl_->record(pool,loop)!=record)throw FormatError("Native loop publication lost its salted generation");
        const auto header=impl_->record(word(memory,0x4ecbd0u),object);
        if(!header || !word(memory,header+8u))continue;
        const auto body=word(memory,header+8u);
        if(word(memory,body+0x14u)!=0xffffffffu)continue;
        const auto owner=impl_->cache_owner.query_tag({.handle=TagHandle{word(memory,body)},.require_address=true});
        if(!owner || (owner->group!="scen" && owner->group!="bloc" && owner->group!="ssce"))continue;
        const auto definition=word(memory,record+0xcu);
        const auto tag=impl_->cache_owner.query_tag({.handle=TagHandle{definition},.group=TagGroup::from_string("lsnd"),.require_address=true});
        if(!tag)throw FormatError("Native static-loop publication lost its authored lsnd definition");
        const auto root=impl_->runtime_tag_address(*tag);
        if(word(memory,root)&255u)continue;
        if(!impl_->static_loop_root(object,header,body))continue;
        // The native caller owns this zeroed output storage. Complete source
        // routines own every function, marker, velocity and location value.
        // These calls and their actual writes remain inside this journal.
        auto abi=impl_->frame({});const auto output=abi.gp[4]+0x100u;
        std::array<std::byte,68> initial{};memory.write(output,initial);
        put(memory,output+4u,word(memory,record+8u));
        native_object_scalar_transfer::Emitter scale{{object,word(memory,record+0x14u),output+4u}};
        abi=impl_->frame(std::array{scale.input.object,scale.input.name,scale.input.output});
        impl_->run_actual(0xbcb70u,abi,{},false,nullptr,&scale);
        const bool function_active=scale.answer.admitted?scale.answer.active:(abi.gp[0]&255u)!=0;
        abi=impl_->frame({});abi.gp[0]=loop;abi.gp[1]=output;
        impl_->run_actual(0x18f9b0u,abi);
        SourceObjectLoopEmitterTu15 emitter;
        emitter.loop=loop;emitter.object=object;emitter.definition=definition;
        // Source playback progress (bit1 and byte5bit0) belongs solely to
        // the authority's local presentation; never export it as client state.
        emitter.source_flags=std::uint16_t(flags&~0x102u);emitter.function_active=function_active;
        memory.read(output,emitter.location);
        const Bytes location(emitter.location);
        emitter.cluster=std::bit_cast<std::int16_t>(location.u16(0x2cu));
        emitter.maximum_distance=(std::to_integer<unsigned>(emitter.location[0])&8u)?location.f32(0x38u):std::bit_cast<float>(word(memory,root+0x10u));
        if(flags&4u) {
            abi=impl_->frame({});impl_->run_actual(0x1904d0u,abi);
            emitter.stop_duration=std::bit_cast<float>(abi.xmm[0][0]);
        } else emitter.stop_duration=(flags&8u)?.01f:0.f;
        bank.push_back(std::move(emitter));
    }
    validate_source_object_loop_emitters_tu15(bank);
    journal.complete([&]{return source_execution_loop_emitters_result(bank);});return bank;
}
void PhysicsLiveWorldTu15::step_native_object_audio(const SourceObjectAudioViewsTu15& views,float elapsed) {
    Impl::PublicCall active(*impl_);
    if(!std::isfinite(elapsed) || elapsed<0)
        throw FormatError("Native object audio requires a finite elapsed camera interval");
    const auto locals=word(impl_->bank,0x4f54f0u);
    const auto bsp=word(impl_->bank,0x4ecc18u),clusters=word(impl_->bank,bsp+0x9cu);
    for(unsigned slot=0;slot<views.size();++slot)if(const auto &view=views[slot]) {
        const auto p=view->position;
        if(!locals || word(impl_->bank,locals+0xcu+slot*4u)==0xffffffffu ||
            !std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z) ||
            view->cluster< -1 || (view->cluster>=0 && unsigned(view->cluster)>=clusters))
            throw FormatError("Native object audio lost its actual local view or BSP location");
    }
    auto abi=impl_->frame(std::array{std::bit_cast<std::uint32_t>(elapsed)});
    // The oracle also checks a partially converted group (unconverted
    // routines run their lifted originals on both sides).
    const auto mode=native_tu15_sound_manager_mode();
    const bool native=mode==NativeTu15SoundManagerMode::oracle ||
        (native_tu15_sound_manager_owns_entry(0x18ee50u) && mode!=NativeTu15SoundManagerMode::reference);
    if(native_tu15_sound_census_enabled())native_tu15_sound_census(0x18ee50u,native);
    if(mode==NativeTu15SoundManagerMode::oracle) {
        impl_->snapshot_oracle(abi,
            [&](SourcePhysicsWorldRuntimeAbi &reference) {
                source_run_object_loop_audio_tu15(impl_->bank,0x18ee50u,reference,fp,impl_->services(),{},&views);
            },
            [&](SourcePhysicsWorldRuntimeAbi &native_abi) {
                native_tu15_object_audio_frame(impl_->bank,native_abi,fp,impl_->services(),&views);
            },"object audio frame 18ee50");
    } else if(native) {
        const auto &services=impl_->services();
#ifdef HALO2_NATIVE_FRAME_TICK
        std::optional<native_object_sound_transfer::FrameScope<Impl>> request;
        std::optional<native_frame_audio_root::Scope<Impl>> audio_root;
        if(mode==NativeTu15SoundManagerMode::native && impl_->loop_sound_request_observer &&
           !native_tu15_sound_reference_active() && !native_tu15_sound_census_enabled() &&
           impl_->unobserved_render_root(abi,0) && Impl::WorldRequiredOwner::matches(services.required_owner,impl_.get())) {
            request.emplace(impl_->effect_frame_owner(),services,*impl_,fp,abi.gp[4],native_object_scalar_transfer::run_audio_authored);
            audio_root.emplace(impl_->effect_frame_owner(),services,*impl_,abi.gp[4]);
        }
#endif
        native_tu15_object_audio_frame(impl_->bank,abi,fp,services,&views);
    } else source_run_object_loop_audio_tu15(impl_->bank,0x18ee50u,abi,fp,
        impl_->services(),{},&views);
}
void PhysicsLiveWorldTu15::publish_native_weather(const SourceWeatherState& weather) {
    Impl::PublicCall active(*impl_);
    if(!std::isfinite(weather.current) || !std::isfinite(weather.target) || !std::isfinite(weather.rate))
        throw FormatError("Native weather publication requires finite intensity state");
    put(impl_->bank,0x47365cu,std::bit_cast<std::uint32_t>(weather.current));
    put(impl_->bank,0x473660u,std::bit_cast<std::uint32_t>(weather.target));
    put(impl_->bank,0x515f00u,std::bit_cast<std::uint32_t>(weather.stopped));
    put(impl_->bank,0x515f04u,std::bit_cast<std::uint32_t>(weather.transition));
    put(impl_->bank,0x515f08u,std::bit_cast<std::uint32_t>(weather.rate));
}
void PhysicsLiveWorldTu15::publish_native_sound_elapsed(float seconds) {
    Impl::PublicCall active(*impl_);
    if(!std::isfinite(seconds) || seconds<0)throw FormatError("Native sound frame time must be finite and non-negative");
    const auto system=word(impl_->bank,0x4f2c50u);
    if(!system)throw FormatError("Native sound frame time requires the actual sound system");
    put(impl_->bank,system+0x1e0u,std::bit_cast<std::uint32_t>(seconds));
}
std::array<SourceSoundListenerEnvironmentTu15,2> PhysicsLiveWorldTu15::native_sound_environments() {
    Impl::PublicCall active(*impl_);
    const auto system=word(impl_->bank,0x4f2c50u);
    if(!system)throw FormatError("Native sound environments require the actual sound system");
    const auto real=[&](std::uint32_t address){return std::bit_cast<float>(word(impl_->bank,address));};
    std::array<SourceSoundListenerEnvironmentTu15,2> result{};
    for(unsigned n=0;n<2;++n) {
        const auto slot=system+0x1a8u+n*0x1cu;auto& environment=result[n];
        environment.fade=real(slot+4u);
        for(unsigned k=0;k<4;++k)environment.occlusion[k]=real(slot+0xcu+k*4u);
        // 127400 hears an environment through its snde record, or the
        // reverb of none (g_44A2A0) for an empty slot.
        if(const auto tag=word(impl_->bank,slot+8u);tag!=0xffffffffu) {
            const auto data=word(impl_->bank,word(impl_->bank,0x4f0414u)+(tag&0xffffu)*16u+8u);
            if(!data)throw FormatError("Native sound environment lost its snde record");
            auto& r=environment.reverb;
            const std::array<float*,12> fields{&r.room,&r.room_hf,&r.room_rolloff,&r.decay_time,&r.decay_hf_ratio,
                &r.reflections,&r.reflections_delay,&r.reverb,&r.reverb_delay,&r.diffusion,&r.density,&r.hf_reference};
            for(unsigned k=0;k<fields.size();++k)*fields[k]=real(data+8u+k*4u);
        }
        const auto finite=[](float v){return std::isfinite(v);};
        if(!finite(environment.fade) || !std::ranges::all_of(environment.occlusion,finite) ||
            !finite(environment.reverb.room) || !finite(environment.reverb.decay_time) || !finite(environment.reverb.hf_reference))
            throw FormatError("Native sound environment is not finite");
    }
    return result;
}
SourceSoundGlobalEnvironmentTu15 PhysicsLiveWorldTu15::native_sound_global_environment() {
    Impl::PublicCall active(*impl_);
    const auto globals=word(impl_->bank,0x4f9b58u);
    if(!globals)throw FormatError("Native global sound environment requires the actual loop-sound globals");
    SourceSoundGlobalEnvironmentTu15 result;
    for(unsigned n=0;n<4;++n)result.gains[n]=std::bit_cast<float>(word(impl_->bank,globals+0x228u+n*4u));
    result.filter_frequency=std::bit_cast<std::int32_t>(word(impl_->bank,globals+0x238u));
    result.filter_gain=std::bit_cast<float>(word(impl_->bank,globals+0x23cu));
    if(!std::ranges::all_of(result.gains,[](float v){return std::isfinite(v);}) || !std::isfinite(result.filter_gain))
        throw FormatError("Native global sound environment is not finite");
    return result;
}
void PhysicsLiveWorldTu15::publish_native_ambience_details(bool enabled) {
    Impl::PublicCall active(*impl_);
    const auto globals=word(impl_->bank,0x4f9b58u);
    if(!globals)throw FormatError("Native ambience details require the actual loop-sound globals");
    const auto value=std::byte{enabled};
    impl_->bank.write(globals+0x240u,std::span(&value,1));
}
void PhysicsLiveWorldTu15::observe_first_person_phase(SourceFirstPersonPhaseObserverTu15 observer) {Impl::PublicCall active(*impl_);
    impl_->first_person_phase_observer=std::move(observer);
}
void PhysicsLiveWorldTu15::set_unit_controller_active(std::uint32_t unit,bool requested){Impl::PublicCall active(*impl_);
    const auto body=impl_->object_body(unit);
    if((word(impl_->bank,body+0xaau)&255u)>1u)throw FormatError("TU1.5 controller admission requires a live unit body");
    const std::array args{unit,requested?1u:0u};impl_->call_actual(0xce440u,args);
}
void PhysicsLiveWorldTu15::deliver_unit_input(std::uint32_t unit,Vec3 throttle,Vec3 facing){Impl::PublicCall active(*impl_);
    const auto body=impl_->object_body(unit);
    if((word(impl_->bank,body+0xaau)&255u)>1u)throw FormatError("TU1.5 unit input requires a live unit body");
    // Caller-owned synchronous input storage in the existing native ABI bank.
    constexpr std::uint32_t packet=0x6005b100u;
    auto a=impl_->frame({});a.gp[2]=packet;impl_->run_actual(0xc93d0u,a);
    impl_->bank.write(packet+0x14u,std::as_bytes(std::span(&throttle,1)));
    for(auto offset:{0x28u,0x34u,0x40u})impl_->bank.write(packet+offset,std::as_bytes(std::span(&facing,1)));
    a=impl_->frame({});a.gp[0]=unit;a.gp[1]=packet;impl_->run_actual(0xc92c0u,a);
}
void PhysicsLiveWorldTu15::step_objects(SourceEngineFrameOwnerTu15 owner){Impl::PublicCall active(*impl_);impl_->step_objects(owner);}
std::shared_ptr<SourceTextureScheduleTu15> PhysicsLiveWorldTu15::open_display_texture_schedule() {
    Impl::PublicCall active(*impl_,false);
    if(!impl_->display_texture_schedule.expired() || source_execution_inputs(impl_->bank))
        throw FormatError("Display texture schedule requires an untaped local World");
    auto result=std::make_shared<SourceTextureScheduleTu15>();
    impl_->display_texture_schedule=result;
    return result;
}
std::vector<SourceTeleporterActivationTu15> PhysicsLiveWorldTu15::step_teleporters(
    std::vector<SourceHudMessageEvent> *notices){
    Impl::PublicCall active(*impl_);
    if(notices)notices->clear();
    auto events=impl_->capture_teleporters([&] {
        const auto engine=word(impl_->bank,0x4f63b8u),game=word(impl_->bank,0x4f3218u);
        if(word(impl_->bank,0x56dfa0u+word(impl_->bank,engine+0xc14u)*4u) &&
           std::to_integer<unsigned>(impl_->bank.view(game+0xcu,1)[0])!=4)
            impl_->call_actual(0x1a6830u);
        return 0u;
    },notices!=nullptr);
    if(notices)*notices=std::move(events.notices);
    return std::move(events.activations);
}
void PhysicsLiveWorldTu15::observe_multiplayer_teleporters(
    std::function<void(const SourceTeleporterEventsTu15 &)> observer) {
    Impl::PublicCall active(*impl_);impl_->multiplayer_teleporter_observer=std::move(observer);
}
void PhysicsLiveWorldTu15::reorient_player_look(std::uint32_t player,std::uint32_t unit){
    Impl::PublicCall active(*impl_);impl_->reorient_player_look(player,unit);
}
void PhysicsLiveWorldTu15::reorient_player_look(std::uint32_t player,std::uint32_t unit,float yaw){
    Impl::PublicCall active(*impl_);
    if(!std::isfinite(yaw))throw FormatError("Player facing must be finite");
    const std::array<float,3> forward{std::cos(yaw),std::sin(yaw),0.f};
    impl_->reorient_retained_input(player,unit,std::as_bytes(std::span(forward)),true);
}
std::array<float,2> PhysicsLiveWorldTu15::hud_message_timing()const {
    Impl::PublicCall active(*impl_);
    const auto hud=word(impl_->bank,0x51df94u);
    if(!hud)throw FormatError("Native HUD messages require the original selected HUD globals");
    const std::array result{std::bit_cast<float>(word(impl_->bank,hud+0x58u)),
        std::bit_cast<float>(word(impl_->bank,hud+0x5cu))};
    for(auto value:result)if(!std::isfinite(value))throw FormatError("Nonfinite authored HUD message timing");
    return result;
}
void PhysicsLiveWorldTu15::observe_gameplay_fade(std::function<void(const SourceGameplayFadeFrameTu15&)> phase,
    std::function<void(const SourceGameplayFadeActivationTu15&)> activation) {
    Impl::PublicCall active(*impl_);impl_->gameplay_fade_observer=std::move(phase);
    impl_->gameplay_fade_activation_observer=std::move(activation);
}
void PhysicsLiveWorldTu15::observe_player_status(std::function<void(const SourcePlayerStatusPhaseTu15&)> observer) {
    Impl::PublicCall active(*impl_);impl_->player_status_observer=std::move(observer);
}
void PhysicsLiveWorldTu15::observe_player_scoreboard(std::function<void(const SourcePlayerScoreboardEventTu15&)> observer) {
    Impl::PublicCall active(*impl_);impl_->player_scoreboard_observer=std::move(observer);
}
void PhysicsLiveWorldTu15::advance_effect_particles(float seconds,const SourceFirstPersonPhaseObserverTu15& observer){
    SourceExecutionCallScope journal(&impl_->bank,SourceExecutionCallKind::EffectParticles,[&]{return source_execution_arguments(seconds);});
    Impl::PublicCall active(*impl_);impl_->advance_effect_particles(seconds,observer);
}
std::vector<SourceProjectileDetonationTu15> PhysicsLiveWorldTu15::take_projectile_detonations() {Impl::PublicCall active(*impl_);
    auto result=std::move(impl_->projectile_detonations);impl_->projectile_detonations.clear();return result;
}
void PhysicsLiveWorldTu15::observe_physics_stores(SourcePhysicsStoreObserverTu15 observer){Impl::PublicCall active(*impl_);
  impl_->physics_store_observer_read_only=false;
  if(!observer) {impl_->physics_store_observer={};return;}
  impl_->physics_store_observer=[owner=impl_.get(),observer=std::move(observer)](const auto &store){observer(owner->last_instruction,store);};
}
void PhysicsLiveWorldTu15::observe_physics_stores_read_only(SourcePhysicsStoreObserverTu15 observer){Impl::PublicCall active(*impl_);
  impl_->physics_store_observer_read_only=true;
  if(!observer){impl_->physics_store_observer={};return;}
  impl_->physics_store_observer=SourceReadOnlyPhysicsStoreObserverTu15{
      [owner=impl_.get(),observer=std::move(observer)](const auto &store){observer(owner->last_instruction,store);}};
}
void PhysicsLiveWorldTu15::observe_body_velocity_inputs(SourceBodyVelocityInputObserverTu15 observer){Impl::PublicCall active(*impl_);impl_->body_velocity_input_observer=std::move(observer);}
void PhysicsLiveWorldTu15::observe_phantom_phase(SourcePhantomPhaseObserverTu15 observer){Impl::PublicCall active(*impl_);impl_->phantom_phase_observer=std::move(observer);}
void PhysicsLiveWorldTu15::observe_body_impulses(std::function<void(const SourceBodyImpulseTu15 &)> observer) {Impl::PublicCall active(*impl_);
    impl_->body_impulse_observer=std::move(observer);
}
void PhysicsLiveWorldTu15::publish_body_impulses(std::function<void(const SourceBodyImpulseTu15 &)> publisher) {Impl::PublicCall active(*impl_);
    impl_->body_impulse_publisher=std::move(publisher);
}
void PhysicsLiveWorldTu15::observe_effect_damage(SourceEffectDamageObserverTu15 observer) {Impl::PublicCall active(*impl_);
    impl_->effect_damage_observer=std::move(observer);
}
void PhysicsLiveWorldTu15::set_hitscan_rewind_owner(SourceHitscanRewindOwnerTu15 *owner) {
    // Changes no bank byte, so it does not revoke an execution transcript.
    Impl::PublicCall active(*impl_,false);impl_->require_executor();
    if(impl_->hitscan_projectile!=0xffffffffu)throw FormatError("TU1.5 hitscan owner changed inside an instantaneous projectile move");
    impl_->hitscan_owner=owner;
}
void PhysicsLiveWorldTu15::set_forge_collision(std::shared_ptr<const CollisionWorld> solids) {
    Impl::PublicCall active(*impl_);
    impl_->require_executor();
    if(!solids)throw FormatError("Forge requires a collision world");
    impl_->forge_surfaces.install(impl_->bank,*solids);
    impl_->forge_solids=solids->size()?std::move(solids):nullptr;
}
void PhysicsLiveWorldTu15::observe_weapon_effects(std::function<void(const SourceWeaponEffectEventTu15 &)> observer) {Impl::PublicCall active(*impl_);
    impl_->weapon_effect_observer=std::move(observer);
}
void PhysicsLiveWorldTu15::observe_weapon_effect_phase(SourceFirstPersonPhaseObserverTu15 observer,bool instruction_trace) {Impl::PublicCall active(*impl_);
    impl_->weapon_effect_phase_observer=std::move(observer);
    impl_->weapon_effect_instruction_trace=instruction_trace;
}
std::vector<MeleeImpact> PhysicsLiveWorldTu15::take_melee_impacts() {Impl::PublicCall active(*impl_);
    auto result=std::move(impl_->melee_impacts);impl_->melee_impacts.clear();return result;
}
std::vector<UnitDamageEffectEvent> PhysicsLiveWorldTu15::take_unit_damage_effects() {Impl::PublicCall active(*impl_);
    auto result=std::move(impl_->unit_damage_effects);impl_->unit_damage_effects.clear();return result;
}
DeathCameraPacket PhysicsLiveWorldTu15::player_camera_packet(std::uint32_t player,float seconds,
    SourceCameraControllerState &controller,SourceObserverState &observer,std::uint32_t &random,
    bool cycle,std::uint8_t *mode) {
    SourceExecutionCallScope journal(&impl_->bank,SourceExecutionCallKind::PlayerCamera,[&]{
        return source_execution_arguments(SourcePlayerCameraCall{player,seconds,controller,observer,random,cycle,mode!=nullptr});});
    Impl::PublicCall active(*impl_);
    auto packet=impl_->player_camera_packet(player,seconds,controller,observer,random,cycle,mode);
    journal.complete([&]{return source_execution_camera_result(packet,controller,observer,random,
        mode?std::optional<std::uint8_t>{*mode}:std::nullopt);});return packet;
}
DeathCameraPacket PhysicsLiveWorldTu15::unit_camera_packet(std::uint32_t unit,float seconds,
    SourceCameraControllerState &controller,SourceObserverState &observer,std::uint8_t *camera_mode) {Impl::PublicCall active(*impl_);
    return impl_->unit_camera_packet(unit,seconds,controller,observer,camera_mode);
}
std::uint32_t PhysicsLiveWorldTu15::source_object_body(std::uint32_t d)const{Impl::PublicCall active(*impl_,false);return impl_->object_body(d);}
std::uint32_t PhysicsLiveWorldTu15::render_object_body(std::uint32_t d) const {
    Impl::PublicCall active(*impl_,false);
    const auto& bank=impl_->bank;
    if(const auto body=detail::LiveObjectRowsTu15::body(bank,d))return body;
    (void)bank.native_address(impl_->object_body(d),4);
    const auto read=[&](std::uint32_t at){return Bytes(bank.view(at,4)).u32(0);};
    return read(read(read(0x4ecbd0u)+0x44u)+(d&65535u)*12u+8u);
}
void PhysicsLiveWorldTu15::validate_render_objects(const SourceObjectAdmission& queue) const {
    if(queue.objects.empty())return;
    Impl::PublicCall active(*impl_,false);
    const auto& bank=impl_->bank;
    const auto checked=detail::LiveObjectRowsTu15::checked_prefix(bank,queue.objects);
    for(auto i=checked;i<queue.objects.size();++i)
        (void)bank.native_address(impl_->object_body(queue.objects[i].id),4);
}
NativeRuntimeAddress PhysicsLiveWorldTu15::object_body(std::uint32_t d)const{Impl::PublicCall active(*impl_,false);return impl_->bank.native_address(impl_->object_body(d),4);}
std::uint32_t PhysicsLiveWorldTu15::create_biped(std::uint32_t d,const Vec3&p,const Vec3&f,std::uint32_t player){Impl::PublicCall active(*impl_);return impl_->create_biped(d,p,f,player);}
std::uint32_t PhysicsLiveWorldTu15::equip_weapon(std::uint32_t u,std::uint32_t d){Impl::PublicCall active(*impl_);return impl_->equip_weapon(u,d);}
SourcePlayerEquipmentTu15 PhysicsLiveWorldTu15::apply_equipment_profile(std::uint32_t unit,const SourceUnitEquipmentProfileInputTu15& input){Impl::PublicCall active(*impl_);return impl_->apply_equipment_profile(unit,input);}
void PhysicsLiveWorldTu15::set_unit_maximum_vitality(std::uint32_t u,std::optional<float> h,std::optional<float> s){Impl::PublicCall active(*impl_);impl_->set_unit_maximum_vitality(u,h,s);}
std::uint32_t PhysicsLiveWorldTu15::create_weapon(std::uint32_t d,Vec3 p){Impl::PublicCall active(*impl_);return impl_->create_weapon(d,p);}
std::uint32_t PhysicsLiveWorldTu15::create_scenario_object(const ScenarioObject&p,SourceScenarioBirth birth){Impl::PublicCall active(*impl_);return impl_->create_scenario_object(p,birth);}
std::uint32_t PhysicsLiveWorldTu15::create_netgame_object(unsigned r){Impl::PublicCall active(*impl_);return impl_->create_netgame_object(r);}
std::uint32_t PhysicsLiveWorldTu15::netgame_object(unsigned r)const{Impl::PublicCall active(*impl_,false);return impl_->netgame_object(r);}
std::uint32_t PhysicsLiveWorldTu15::child_object(std::uint32_t p,std::uint32_t d)const{Impl::PublicCall active(*impl_,false);return impl_->child_object(p,d);}
std::uint32_t PhysicsLiveWorldTu15::model_child_object(std::uint32_t p,std::uint32_t d,std::uint32_t pm,std::uint32_t cm)const{Impl::PublicCall active(*impl_,false);return impl_->model_child_object(p,d,pm,cm);}
void PhysicsLiveWorldTu15::destroy_object(std::uint32_t object){Impl::PublicCall active(*impl_);impl_->destroy_object(object);}
void PhysicsLiveWorldTu15::configure_session(const SourceGameVariant&v,std::uint16_t m,std::int16_t r,std::uint32_t s){Impl::PublicCall active(*impl_);impl_->configure_session(v,m,r,s);}
void PhysicsLiveWorldTu15::request_custom_match_completion(){Impl::PublicCall active(*impl_);impl_->request_custom_match_completion();}
void PhysicsLiveWorldTu15::configure_campaign_session(std::int16_t d,std::uint16_t m,std::int16_t r,std::uint32_t s){Impl::PublicCall active(*impl_);impl_->configure_session(source_game_variant_default(0),m,r,s,1u,d);}
std::optional<std::string> PhysicsLiveWorldTu15::next_campaign_scenario()const {
    Impl::PublicCall active(*impl_,false);
    const auto game=word(impl_->bank,0x4f3218u);
    if(!game || word(impl_->bank,game+8u)!=1u)return {};
    const auto campaign=std::bit_cast<std::int32_t>(word(impl_->bank,game+0x1cu));
    const auto current=std::bit_cast<std::int32_t>(word(impl_->bank,game+0x20u));
    if(campaign==-1 || current==-1)return {};
    const auto next=native_campaign_next_level_key_tu15(impl_->bank,campaign,current);
    if(next==-1)return {};
    const auto record=native_campaign_level_path_record_tu15(impl_->bank,campaign,next);
    if(!record)return {};
    std::string path;
    for(unsigned n=0;n<256u;++n){
        std::array<std::byte,1>value{};impl_->bank.read(record+8u+n,value);
        const auto character=std::to_integer<unsigned char>(value[0]);
        if(!character)return path;
        path.push_back(char(character));
    }
    throw FormatError("Native next campaign scenario has no bounded path terminator");
}
void PhysicsLiveWorldTu15::place_ai(std::uint32_t r,std::optional<std::int16_t> n){Impl::PublicCall active(*impl_);impl_->place_ai(r,n);}
std::uint32_t PhysicsLiveWorldTu15::ai_object(std::uint32_t r){Impl::PublicCall active(*impl_);return impl_->ai_object(r);}
bool PhysicsLiveWorldTu15::game_safe_to_save(){
    Impl::PublicCall active(*impl_);
    // The script wrapper zeros a word before the call and publishes the
    // returned AL as its Boolean value through the script host.
    auto abi=impl_->frame(std::array{0u},0x2b391du);
    impl_->run_actual(0x22cb90u,abi);
    return (abi.gp[0]&255u)!=0u;
}
bool PhysicsLiveWorldTu15::request_campaign_save(NativeCampaignSaveRequestTu15 request){
    Impl::PublicCall active(*impl_);
    return native_campaign_save_request_tu15(impl_->bank,request,impl_->physics_store_observer);
}
void PhysicsLiveWorldTu15::set_object_position(std::uint32_t o,Vec3 p){Impl::PublicCall active(*impl_);impl_->set_object_position(o,p);}
void PhysicsLiveWorldTu15::set_presented_object_position(std::uint32_t o,Vec3 p,const void *journal) {
    Impl::PublicCall active(*impl_);impl_->set_object_position(o,p,journal);
}
void PhysicsLiveWorldTu15::set_kill_volume_enabled(std::int16_t t,bool e){Impl::PublicCall active(*impl_);impl_->set_kill_volume_enabled(t,e);}
bool PhysicsLiveWorldTu15::object_in_kill_volume(std::uint32_t o){Impl::PublicCall active(*impl_);return impl_->object_in_kill_volume(o);}
bool PhysicsLiveWorldTu15::trigger_contains(std::size_t t,Vec3 p){Impl::PublicCall active(*impl_);return impl_->trigger_contains(t,p);}
SourcePhysicsWorldRuntimeAbi PhysicsLiveWorldTu15::step_physics(const SourcePhysicsContactRecordObserver&o) {Impl::PublicCall active(*impl_);
    if(!impl_->session_configured || world().is_null())
        throw FormatError("TU1.5 physics frame requires its constructed world and admitted session");
    auto a=impl_->frame({});
    impl_->run(0x1c7660u,a,o);
    return a;
}
PhysicsLiveWorldTu15::AuthorityCheckpoint PhysicsLiveWorldTu15::authority_checkpoint() const {
    std::unique_lock gate(impl_->call_gate,std::try_to_lock);impl_->require_executor();
    if(!gate.owns_lock() || impl_->public_calls || impl_->execution_depth || impl_->continuation_fault || source_execution_inputs(impl_->bank) || !impl_->session_configured ||
        !word(impl_->bank,0x52be48u))throw FormatError("TU1.5 authority export requires a completed configured world");
    if(impl_->native_input_initialized)
        throw FormatError("A local physical-input world cannot export hosting authority");
    impl_->dsp_section->require_quiescent();
    impl_->require_sound_quiescent();
    AuthorityCheckpoint saved;
    saved.resources=impl_->resources.identity();saved.bsp=impl_->bsp.index;
    saved.arena=impl_->arena->ownership_checkpoint();saved.locks=impl_->locks.ownership_checkpoint(impl_->bank);
    saved.virtual_memory=impl_->virtual_memory.ownership_checkpoint();saved.pool_storage=impl_->pool_storage.ownership_checkpoint();
    saved.events=impl_->events.checkpoint();
    saved.replication_semaphores=impl_->replication_platform.checkpoint(impl_->bank);
    if(impl_->cpu_bitmap_projection && impl_->render_read_borrows)
        throw FormatError("MCC CPU bitmap export requires an unborrowed completed world");
    saved.bank=impl_->cpu_bitmap_projection?impl_->cpu_bitmap_projection->checkpoint_without_resources():impl_->bank.checkpoint();
    {
        std::lock_guard lock(impl_->mutex);
        const auto main=impl_->thread_ids.find(impl_->main_thread);
        if(main==impl_->thread_ids.end())throw FormatError("TU1.5 authority lacks its retained executor token");
        saved.main_thread_token=main->second;saved.next_thread_token=impl_->next_thread_token;
        saved.lock_events=impl_->lock_events;
    }
    saved.last_instruction=impl_->last_instruction;saved.delivered_players=impl_->delivered_players;
    saved.model_attachments=impl_->current_model_attachments();
    saved.allocations=impl_->allocations;saved.resource_reads=impl_->resource_reads;
    saved.next_resource_read=impl_->next_resource_read;saved.model_collectors=impl_->model_collectors;
    saved.next_model_collector=impl_->next_model_collector;saved.model_scratch_mounted=impl_->model_scratch_mounted;
    saved.session_configured=impl_->session_configured;saved.exit_callbacks=impl_->native_exits.callbacks;
    saved.projectile_detonations=impl_->projectile_detonations;saved.unit_damage_effects=impl_->unit_damage_effects;
    saved.melee_impacts=impl_->melee_impacts;
    saved.logical_milliseconds=impl_->clocks->milliseconds()+impl_->tick_adjustment;
    saved.logical_cycles=impl_->clocks->cycles()+impl_->cycle_adjustment;
    saved.logical_utc_filetime=impl_->clocks->utc_filetime()+impl_->utc_adjustment;
    return saved;
}
void PhysicsLiveWorldTu15::require_execution_boundary() const {
    std::unique_lock gate(impl_->call_gate,std::try_to_lock);impl_->require_executor();
    if(!gate.owns_lock() || impl_->public_calls || impl_->execution_depth || impl_->continuation_fault ||
        source_execution_inputs(impl_->bank) || !impl_->session_configured || !word(impl_->bank,0x52be48u))
        throw FormatError("TU1.5 execution clocks require a completed unbound world");
    impl_->dsp_section->require_quiescent();impl_->require_sound_quiescent();
}
SourceExecutionClocks PhysicsLiveWorldTu15::execution_clocks() const {
    std::unique_lock gate(impl_->call_gate,std::try_to_lock);
    if(!gate.owns_lock())throw FormatError("TU1.5 execution clock owner is busy");
    require_execution_boundary();
    return {std::uint32_t(impl_->clocks->milliseconds()+impl_->tick_adjustment),
        impl_->clocks->cycles()+impl_->cycle_adjustment,impl_->clocks->utc_filetime()+impl_->utc_adjustment};
}
void PhysicsLiveWorldTu15::anchor_execution_clocks(const SourceExecutionClocks &clocks) {
    std::unique_lock gate(impl_->call_gate,std::try_to_lock);
    if(!gate.owns_lock())throw FormatError("TU1.5 clock anchor owner is busy");
    require_execution_boundary();
    const auto milliseconds=clocks.milliseconds-impl_->clocks->milliseconds();
    const auto cycles=clocks.cycles-impl_->clocks->cycles();
    const auto utc=clocks.utc_filetime-impl_->clocks->utc_filetime();
    impl_->tick_adjustment=milliseconds;impl_->cycle_adjustment=cycles;impl_->utc_adjustment=utc;
}
struct PhysicsLiveWorldTu15::PreparedAuthority::Impl {
    PhysicsLiveWorldTu15::Impl &owner;
    std::unique_lock<std::recursive_mutex> gate;
    struct Barrier {
        PhysicsLiveWorldTu15::Impl &owner;
        explicit Barrier(PhysicsLiveWorldTu15::Impl &owner):owner(owner){owner.staging=true;}
        ~Barrier(){owner.staging=false;}
    };
    std::optional<Barrier> barrier;
    SourceRuntimeMemory replacement;
    private_cpu_bitmap::PredictionRows bitmap_prediction_rows;
    std::shared_ptr<MccSoundTimingMemoryOwner> prepared_sound_timing;
    std::optional<SourceRuntimeCacheBspImage> campaign_bsp;
    AuthorityCheckpoint fields;
    std::map<std::thread::id,std::uint32_t> thread_ids;
    std::optional<SourceRuntimeHostVirtualMemory::PreparedOwnership> virtual_memory;
    std::optional<SourcePhysicsPoolHostStorage::PreparedOwnership> pool_storage;
    std::optional<SourcePhysicsGameArenaNative::PreparedOwnership> arena;
    std::optional<PhysicsPlatformLocks::PreparedOwnership> locks;
    std::optional<NativeSynchronization::PreparedRestore> events;
    std::optional<NativeTu15ReplicationPlatform::PreparedRestore> replication_semaphores;
    explicit Impl(PhysicsLiveWorldTu15::Impl &owner,const AuthorityCheckpoint &saved)
        :owner(owner),gate(owner.call_gate,std::try_to_lock) {
        owner.require_executor();
        if(owner.cpu_bitmap_projection && owner.cpu_bitmap_projection->has_resources() &&
            owner.render_read_borrows)
            throw FormatError("MCC CPU bitmap restore requires an unborrowed source call");
        if(owner.sound_timing_plan)prepared_sound_timing=std::make_shared<MccSoundTimingMemoryOwner>(owner.bank_storage);
        if(!gate.owns_lock() || owner.public_calls || owner.execution_depth || saved.version!=3 ||
            !saved.session_configured || saved.resources!=owner.resources.identity())
            throw FormatError("TU1.5 authority image/resource/BSP or barrier mismatch");
        if(owner.native_input_initialized)
            throw FormatError("A physical-input world cannot replace its local device/profile history with a hosting snapshot");
        if(saved.bsp!=owner.bsp.index) {
            if(word(owner.bank,word(owner.bank,0x4f3218u)+8u)!=1u)
                throw FormatError("Multiplayer authority cannot change its admitted BSP");
            campaign_bsp=owner.cache_bsp_image(saved.bsp);
        }
        // Require every separately declared writable environment owner before
        // restoring bytes. Old/partial captures must fail here rather than
        // losing required cold storage and faulting in a later producer.
        // Offline-XBE worlds retain their existing whole-section topology.
        bool native_environment_owner{};
        owner.bank.visit_committed([&](auto address,auto bytes) {
            if(address==0x4c6710u && bytes.size()==0x120u)native_environment_owner=true;
        });
        if(native_environment_owner) {
            struct Required {std::uint32_t address;std::size_t bytes;const char *name;};
            for(const auto &required:std::array{
                Required{0x4f2d88u,0x10u,"native TU1.5 cold environment flags and current view position"},
                Required{0x4f2d98u,0x4u,"native TU1.5 cold environment membership control"},
                Required{0x4f3008u,0x8u,"native TU1.5 cold environment interpolation scalars"},
                Required{0x556554u,0x4u,"native TU1.5 cold CRT directional math scalar destination"},
                Required{0x556e10u,0x4u,"native TU1.5 cold CRT fog spread scalar destination"},
                Required{0x4c6710u,0x120u,"native TU1.5 cold complete main environment publication destination"},
            }) {
                const auto incoming=std::ranges::find(saved.bank.regions,required.address,
                    &SourceRuntimeMemory::CheckpointRegion::address);
                if(incoming==saved.bank.regions.end() || incoming->bytes.size()!=required.bytes ||
                    incoming->access!=SourceRuntimeMemory::Access::ReadWrite ||
                    incoming->owner!=required.name || incoming->page_bytes || !incoming->committed.empty())
                    throw FormatError("TU1.5 authority lacks its required complete environment owner");
            }
        }
        owner.dsp_section->require_quiescent();
        owner.require_sound_quiescent();
        barrier.emplace(owner);
        if(owner.canonical_cache) {
            // The cache is an exact separate logical allocation backed by
            // the physical arena's real pages. Validate its topology here;
            // arena preparation below also admits its page protections.
            const auto base=owner.canonical_cache->index().region.address;
            const auto native=std::ranges::find(saved.bank.regions,base,
                &SourceRuntimeMemory::CheckpointRegion::address);
            if(native==saved.bank.regions.end() ||
                native->bytes.size()!=owner.canonical_cache->reservation_bytes() ||
                native->owner!="actual host physical allocation pages" ||
                native->access!=SourceRuntimeMemory::Access::ReadWrite ||
                native->page_bytes || !native->committed.empty())
                throw FormatError("MCC authority changed its admitted native cache allocation");
        }
        native_tu15_validate_type_runtime_restore(owner.bank,saved.bank);
        auto admitted_bank=admit_replication_semaphore_source(saved.bank,saved.replication_semaphores.has_value());
        if(native_environment_owner)native_tu15_admit_animation_decoders(owner.bank,admitted_bank);
        replacement.restore(admitted_bank);
        if(native_environment_owner)native_tu15_bind_campaign_save_diagnostic(replacement);
        owner.bind_campaign_bsp_queue_storage(replacement);
        bind_replication_semaphore_tls(replacement);
        if(owner.canonical_cache) {
            bitmap_prediction_rows=private_cpu_bitmap::PredictionRows::restore(replacement,owner.cache_owner);
            const auto& canonical=*owner.canonical_cache;
            const auto& index=canonical.index();
            const auto& selected=campaign_bsp?*campaign_bsp:owner.bsp;
            const auto prefix=std::size_t(index.table-index.region.address);
            if(!std::ranges::equal(replacement.view(index.region.address,prefix),
                std::span(index.region.bytes).first(prefix)))
                throw FormatError("MCC authority changed its vanilla index or group directory");
            const Bytes admitted(index.region.bytes);
            const auto selected_tag=[&](std::uint32_t datum) {
                return admitted.u32(prefix+std::size_t(datum&65535u)*16u+8u);
            };
            for(const auto& [address,expected]:std::array{
                std::pair{0x55658cu,index.region.address},std::pair{0x556d90u,index.region.address},
                std::pair{0x4f0414u,index.table},std::pair{0x474c20u,index.scenario},
                std::pair{0x4ecc20u,selected_tag(index.scenario)},
                std::pair{0x4ecc1cu,selected_tag(index.globals)}})
                if(word(replacement,address)!=expected)
                    throw FormatError("MCC authority changed its vanilla tag publication bindings");
            for(std::size_t n=0;n<index.count;++n) {
                const auto at=prefix+n*16u;
                const auto row=index.table+std::uint32_t(n)*16u;
                if(word(replacement,row)!=admitted.u32(at) ||
                    word(replacement,row+4u)!=admitted.u32(at+4u) ||
                    word(replacement,row+12u)!=admitted.u32(at+12u))
                    throw FormatError("MCC authority changed an admitted tag identity or extent");
                const auto address=word(replacement,row+8u),group=admitted.u32(at);
                if(group==tag_groups::scenario_structure_bsp.value ||
                    group==tag_groups::scenario_structure_lightmap.value) {
                    const auto* tag=owner.cache_owner.find_tag({admitted.u32(at+4u)});
                    if(!tag || (address && address!=canonical.runtime_address(tag->address,tag->size)))
                        throw FormatError("MCC authority changed a BSP tag publication address");
                } else if(address!=admitted.u32(at+8u))
                    throw FormatError("MCC authority changed an admitted tag payload address");
            }
            //1255C0 legitimately publishes the selected BSP/lightmap row's
            // address while leaving its zero directory extent unchanged.
            // Validate those publications separately from mutable payloads.
            const Bytes header(selected.region.bytes);
            const auto bsp_row=index.table+(selected.bsp&65535u)*16u;
            if(word(replacement,0x556d94u)!=selected.region.address ||
                word(replacement,0x474c24u,2)!=saved.bsp ||
                word(replacement,bsp_row+8u)!=header.u32(4) ||
                word(replacement,0x4ecc18u)!=header.u32(4) ||
                word(replacement,0x4ecc14u)!=(selected.lightmap==0xffffffffu?0u:header.u32(8)) ||
                (selected.lightmap!=0xffffffffu &&
                    word(replacement,index.table+(selected.lightmap&65535u)*16u+8u)!=header.u32(8)) ||
                !std::ranges::equal(replacement.view(selected.region.address,16),
                    std::span(selected.region.bytes).first(16)) ||
                !std::ranges::equal(replacement.view(selected.mapping,0x44),selected.mapping_bytes))
                throw FormatError("MCC authority changed its admitted selected BSP bindings");
        }
        if(campaign_bsp && (word(replacement,word(replacement,0x4f3218u)+8u)!=1u ||
            word(replacement,0x474c24u,2)!=saved.bsp ||
            !std::ranges::equal(replacement.view(campaign_bsp->mapping,0x44),campaign_bsp->mapping_bytes)))
            throw FormatError("Campaign checkpoint BSP binding differs from its admitted cache");
        // Immutable declared operands (or the explicit offline reference
        // image) must remain exactly those of the locally admitted owner.
        if(owner.cpu_bitmap_projection?
            !owner.cpu_bitmap_projection->matches_read_only_checkpoint_for_restore(admitted_bank):
            !owner.bank.matches_read_only_checkpoint(admitted_bank))
            throw FormatError("TU1.5 authority changed immutable image bytes or topology");
        if(!saved.main_thread_token || saved.main_thread_token>=saved.next_thread_token || saved.next_thread_token>0x100000000ull ||
            word(replacement,native_thread_context+0x12cu)!=saved.main_thread_token ||
            word(replacement,tls+0x28u)!=native_thread_context || word(replacement,0x41b774u)!=native_tick_count ||
            !word(replacement,0x52be48u) || (saved.delivered_players&0xffff0000u) ||
            word(replacement,0x60028008u)!=saved.delivered_players)
            throw FormatError("TU1.5 authority executor/world/input binding differs");
        replacement.view(word(replacement,0x52be48u),4);
        if(saved.events.objects.size()!=saved.lock_events.size())throw FormatError("TU1.5 authority has orphaned lock events");
        std::set<std::uint32_t> handles;
        for(const auto &[critical,handle]:saved.lock_events) {
            const auto object=std::ranges::find(saved.events.objects,handle,&NativeSynchronization::ObjectCheckpoint::handle);
            if(!std::binary_search(saved.locks.critical_sections.begin(),saved.locks.critical_sections.end(),critical) ||
                !handles.insert(handle).second || object==saved.events.objects.end() ||
                object->kind!=NativeSynchronization::ObjectKind::Semaphore || object->count || object->limit!=1)
                throw FormatError("TU1.5 authority lock event lacks its released critical section");
        }
        if(std::uint64_t{0xf8000001u}+saved.resource_reads.size()!=saved.next_resource_read || saved.next_resource_read>0x100000000ull)
            throw FormatError("TU1.5 authority resource-read cursor differs");
        auto expected=std::uint64_t{0xf8000001u};
        for(const auto &[job,read]:saved.resource_reads)
            if(job!=expected++ || !read.bytes || std::uint64_t(read.destination)+read.bytes>0x100000000ull)
                throw FormatError("TU1.5 authority completed resource request differs");
        for(auto callback:saved.exit_callbacks)if(callback!=0x383970u && callback!=0x383c90u &&
            callback!=0x383bf0u && callback!=0x383c00u && callback!=0x383c10u && callback!=0x383b30u)
            throw FormatError("TU1.5 authority exit callback is not an admitted source owner");
        // Original _cinit slot 46D768 calls 383130/30BAE0 once. Its static
        // contact agent and registered destructor must survive world handoff.
        if(std::ranges::count(saved.exit_callbacks,0x383b30u)!=1 ||
            word(replacement,0x48cdc4u)!=0x41d638u)
            throw FormatError("TU1.5 authority static contact-agent initializer binding differs");
        std::set<std::uint32_t> collectors;
        for(const auto &[key,collector]:saved.model_collectors) {
            if(key.first>=4 || collector.address<0x62000000u || collector.address%0x1000u ||
                std::uint64_t(collector.address)+0x1000u>saved.next_model_collector ||
                !collectors.insert(collector.address).second || Bytes(collector.bytes).u32(0)!=key.second ||
                word(replacement,collector.address)!=key.second)
                throw FormatError("TU1.5 authority model collector identity/cursor differs");
            const auto region=std::ranges::find(saved.bank.regions,collector.address,&SourceRuntimeMemory::CheckpointRegion::address);
            if(region==saved.bank.regions.end() || region->owner!="native TU1.5 per-view model collector caller storage" ||
                region->bytes.size()!=0x1000u || region->access!=SourceRuntimeMemory::Access::ReadWrite || region->page_bytes)
                throw FormatError("TU1.5 authority model collector backing differs");
        }
        if(std::count_if(saved.bank.regions.begin(),saved.bank.regions.end(),[](const auto &region){
                return region.owner=="native TU1.5 per-view model collector caller storage";})!=std::ptrdiff_t(collectors.size()) ||
            saved.next_model_collector<0x62000000u || saved.next_model_collector>0x100000000ull || saved.next_model_collector%0x1000u)
            throw FormatError("TU1.5 authority has orphaned model collector storage");
        const auto scratch=std::ranges::find(saved.bank.regions,PhysicsLiveWorldTu15::Impl::model_scratch,
            &SourceRuntimeMemory::CheckpointRegion::address);
        if(saved.model_scratch_mounted!=(scratch!=saved.bank.regions.end()) ||
            (saved.model_scratch_mounted && (scratch->owner!="native TU1.5 model-builder caller scratch" ||
                scratch->bytes.size()!=0x4000u || scratch->access!=SourceRuntimeMemory::Access::ReadWrite || scratch->page_bytes)))
            throw FormatError("TU1.5 authority model scratch binding differs");
        virtual_memory.emplace(owner.virtual_memory.prepare_ownership(saved.virtual_memory,saved.bank,replacement));
        pool_storage.emplace(owner.pool_storage.prepare_ownership(saved.pool_storage,saved.bank));
        arena.emplace(owner.arena->prepare_ownership(saved.arena,saved.bank,replacement));
        locks.emplace(owner.locks.prepare_ownership(owner.bank,saved.locks,saved.bank));
        events.emplace(owner.events.prepare_restore(saved.events));
        replication_semaphores.emplace(owner.replication_platform.prepare_restore(replacement,saved.replication_semaphores));
        thread_ids.emplace(owner.main_thread,saved.main_thread_token);
        fields.last_instruction=saved.last_instruction;fields.delivered_players=saved.delivered_players;
        fields.main_thread_token=saved.main_thread_token;fields.next_thread_token=saved.next_thread_token;
        fields.logical_milliseconds=saved.logical_milliseconds;fields.logical_cycles=saved.logical_cycles;
        fields.logical_utc_filetime=saved.logical_utc_filetime;
        fields.lock_events=saved.lock_events;fields.allocations=saved.allocations;fields.resource_reads=saved.resource_reads;
        fields.next_resource_read=saved.next_resource_read;fields.next_model_collector=saved.next_model_collector;
        const auto object_pool=word(replacement,0x4ecbd0u);
        const SourceRawDatumPoolServices attachment_storage{.read=[&](auto at,auto bytes){return replacement.view(at,bytes);}};
        if(saved.model_attachments.size()>word(replacement,object_pool+0x20u))
            throw FormatError("TU1.5 model attachment owners exceed the original object pool");
        for(const auto &[child,event]:saved.model_attachments) {
            const auto header=source_raw_datum_lookup(object_pool,child,attachment_storage);
            if(child!=event.child || event.caller_return!=0xc08a6u || !header ||
                !source_raw_datum_lookup(object_pool,event.parent,attachment_storage))
                throw FormatError("TU1.5 model attachment owner lost its original full generation/caller");
            const auto body=word(replacement,header+8u);
            if(!body || word(replacement,body+0x14u)!=event.parent || !(word(replacement,body+4u)&0x04000000u))
                throw FormatError("TU1.5 model attachment owner differs from its actual source child link");
        }
        fields.model_attachments=saved.model_attachments;
        fields.model_collectors=saved.model_collectors;fields.model_scratch_mounted=saved.model_scratch_mounted;
        fields.session_configured=saved.session_configured;fields.exit_callbacks=saved.exit_callbacks;
        fields.projectile_detonations=saved.projectile_detonations;fields.unit_damage_effects=saved.unit_damage_effects;
        fields.melee_impacts=saved.melee_impacts;
    }
};
PhysicsLiveWorldTu15::PreparedAuthority::PreparedAuthority()=default;
PhysicsLiveWorldTu15::PreparedAuthority::~PreparedAuthority()=default;
PhysicsLiveWorldTu15::PreparedAuthority::PreparedAuthority(PreparedAuthority &&) noexcept=default;
PhysicsLiveWorldTu15::PreparedAuthority &PhysicsLiveWorldTu15::PreparedAuthority::operator=(PreparedAuthority &&) noexcept=default;
bool PhysicsLiveWorldTu15::PreparedAuthority::for_owner(const PhysicsLiveWorldTu15 &owner) const noexcept {
    return impl_ && &impl_->owner==owner.impl_.get();
}
const SourceRuntimeMemory &PhysicsLiveWorldTu15::PreparedAuthority::replacement_memory() const {
    if(!impl_)throw FormatError("TU1.5 authority preparation has no replacement bank");
    return impl_->replacement;
}
SourcePhysicsWorldRuntimeAbi PhysicsLiveWorldTu15::PreparedAuthority::replacement_caller() const {
    if(!impl_ || !impl_->gate.owns_lock() || !impl_->barrier ||
        std::this_thread::get_id()!=impl_->owner.main_thread || !impl_->owner.staging ||
        impl_->owner.public_calls || impl_->owner.execution_depth || impl_->owner.nested_caller_frame)
        throw FormatError("TU1.5 staged caller requires its held quiescent native executor");
    // The same executor-owned ABI as frame(), with no return/argument stores,
    // execution, or source address taken from the incoming archive.
    return impl_->owner.caller_abi();
}
void PhysicsLiveWorldTu15::PreparedAuthority::retain_live_campaign_lens() {
    if(!impl_ || !impl_->gate.owns_lock() || !impl_->barrier ||
        std::this_thread::get_id()!=impl_->owner.main_thread || !impl_->owner.staging ||
        impl_->owner.public_calls || impl_->owner.execution_depth || impl_->owner.continuation_fault)
        throw FormatError("Live campaign lens adoption requires its held authority preparation barrier");
    const auto campaign=[](const SourceRuntimeMemory &memory) {
        const auto game=word(memory,0x4f3218u);return game && word(memory,game+8u)==1u;
    };
    if(!campaign(impl_->owner.bank) || !campaign(impl_->replacement))
        throw FormatError("Live lens renderer adoption cannot alter a multiplayer authority import");
    source_stage_live_campaign_lens_tu15(impl_->owner.bank,impl_->replacement);
}
PhysicsLiveWorldTu15::PreparedAuthority PhysicsLiveWorldTu15::prepare_authority(const AuthorityCheckpoint &saved) {
    PreparedAuthority prepared;prepared.impl_=std::make_unique<PreparedAuthority::Impl>(*impl_,saved);return prepared;
}
void PhysicsLiveWorldTu15::PreparedAuthority::retain_live_multiplayer_render_history() {
    if(!impl_ || !impl_->gate.owns_lock() || !impl_->barrier ||
       std::this_thread::get_id()!=impl_->owner.main_thread || !impl_->owner.staging ||
       impl_->owner.public_calls || impl_->owner.execution_depth || impl_->owner.continuation_fault)
        throw FormatError("Native multiplayer render retention requires its quiescent preparation barrier");
    source_stage_multiplayer_render_history_tu15(impl_->owner.bank,impl_->replacement);
}
void PhysicsLiveWorldTu15::PreparedAuthority::retain_live_multiplayer_render_history_from(
    const PhysicsLiveWorldTu15 &source) {
    if(!impl_ || !impl_->gate.owns_lock() || !impl_->barrier ||
       &impl_->owner==source.impl_.get() || std::this_thread::get_id()!=impl_->owner.main_thread ||
       !impl_->owner.staging || impl_->owner.public_calls || impl_->owner.execution_depth ||
       impl_->owner.continuation_fault)
        throw FormatError("Native presentation history needs its held distinct preparation owner");
    std::unique_lock gate(source.impl_->call_gate,std::try_to_lock);
    source.require_presentation_boundary();
    if(!gate.owns_lock() || source.impl_->resources.identity()!=impl_->owner.resources.identity() ||
       source.impl_->bsp.index!=impl_->owner.bsp.index)
        throw FormatError("Native presentation history changed its admitted resource or BSP owner");
    source_stage_multiplayer_render_history_tu15(source.impl_->bank,impl_->replacement);
}
void PhysicsLiveWorldTu15::PreparedAuthority::retain_native_particle_history_from(
    const PhysicsLiveWorldTu15 &source) {
    if(!impl_ || !impl_->gate.owns_lock() || !impl_->barrier ||
       &impl_->owner==source.impl_.get() || std::this_thread::get_id()!=impl_->owner.main_thread ||
       !impl_->owner.staging || impl_->owner.public_calls || impl_->owner.execution_depth ||
       impl_->owner.continuation_fault)
        throw FormatError("Native particle history needs its held distinct preparation owner");
    std::unique_lock gate(source.impl_->call_gate,std::try_to_lock);
    source.require_presentation_boundary();
    if(!gate.owns_lock() || source.impl_->resources.identity()!=impl_->owner.resources.identity() ||
       source.impl_->bsp.index!=impl_->owner.bsp.index)
        throw FormatError("Native particle history changed its admitted resource or BSP owner");
    source_stage_native_particle_history_tu15(source.impl_->bank,impl_->replacement);
}
void PhysicsLiveWorldTu15::require_presentation_boundary() const {
    std::unique_lock gate(impl_->call_gate,std::try_to_lock);impl_->require_executor();
    if(!gate.owns_lock() || impl_->public_calls || impl_->execution_depth || impl_->render_read_borrows ||
       impl_->nested_caller_frame || impl_->staging || impl_->continuation_fault ||
       impl_->publication_held.load(std::memory_order_acquire))
        throw FormatError("Native presented inputs require a completed foreground render boundary");
}
std::uint64_t PhysicsLiveWorldTu15::authority_backing_revision() const {
    std::lock_guard gate(impl_->call_gate);impl_->require_executor();
    return impl_->authority_backing_revision;
}
std::weak_ptr<const void> PhysicsLiveWorldTu15::authority_backing_owner() const {
    std::lock_guard gate(impl_->call_gate);impl_->require_executor();
    return impl_->authority_backing_owner;
}
bool PhysicsLiveWorldTu15::commit_authority(PreparedAuthority &&prepared) noexcept {
    if(!prepared.for_owner(*this) || std::this_thread::get_id()!=impl_->main_thread)return false;
    if(impl_->publication_held.load(std::memory_order_acquire) ||
       impl_->authority_backing_revision==std::numeric_limits<std::uint64_t>::max())return false;
    if(impl_->dsp_section->active_references() || !impl_->sound_sdk_resources->quiescent() ||
       impl_->sound_preference || impl_->sound_dma || impl_->sound_reset)return false;
    auto &state=*prepared.impl_;auto &fields=state.fields;
    if(!state.virtual_memory->matches_memory(state.replacement) ||
       !state.arena->matches_memory(state.replacement) ||
       !state.replication_semaphores->for_owner(impl_->replication_platform))return false;
    // Native clock domains are local inputs. Preserve their observed logical
    // values at the handoff; source game clocks/RNG remain in imported bytes.
    const auto tick_adjustment=fields.logical_milliseconds-impl_->clocks->milliseconds();
    const auto cycle_adjustment=fields.logical_cycles-impl_->clocks->cycles();
    const auto utc_adjustment=fields.logical_utc_filetime-impl_->clocks->utc_filetime();
    // Denied topology admission must leave both current owners and receipts intact.
    // Checked swap has no throwing operations after both permission gates pass.
    try{impl_->bank.swap_backing(state.replacement);}catch(...){return false;}
    ++impl_->authority_backing_revision;
    // A successful real bank swap stales only the outgoing derived owner.
    // Keep it through every failed/cancelled prepare and denied swap.
    impl_->cpu_bitmap_projection.reset();
    impl_->bitmap_prediction_rows.swap(state.bitmap_prediction_rows);
    if(impl_->sound_timing_plan)impl_->sound_timing_memory.swap(state.prepared_sound_timing);
    impl_->main_receipts.retire();
    if(state.campaign_bsp)std::swap(impl_->bsp,*state.campaign_bsp);
    impl_->virtual_memory.commit_ownership(std::move(*state.virtual_memory));
    impl_->pool_storage.commit_ownership(std::move(*state.pool_storage));
    impl_->arena->commit_ownership(std::move(*state.arena));
    impl_->locks.commit_ownership(std::move(*state.locks));impl_->events.commit_restore(std::move(*state.events));
    impl_->replication_platform.commit_restore(std::move(*state.replication_semaphores));
    impl_->thread_ids.swap(state.thread_ids);impl_->next_thread_token=fields.next_thread_token;
    impl_->lock_events.swap(fields.lock_events);impl_->allocations.swap(fields.allocations);
    impl_->resource_reads.swap(fields.resource_reads);impl_->next_resource_read=fields.next_resource_read;
    impl_->model_attachments.swap(fields.model_attachments);
    impl_->model_collectors.swap(fields.model_collectors);impl_->next_model_collector=fields.next_model_collector;
    impl_->rendered_model_nodes.clear();
    impl_->model_scratch_mounted=fields.model_scratch_mounted;impl_->session_configured=fields.session_configured;
    impl_->native_exits.callbacks.swap(fields.exit_callbacks);
    impl_->projectile_detonations.swap(fields.projectile_detonations);impl_->unit_damage_effects.swap(fields.unit_damage_effects);
    impl_->melee_impacts.swap(fields.melee_impacts);impl_->last_instruction=fields.last_instruction;
    impl_->delivered_players=fields.delivered_players;impl_->tick_adjustment=tick_adjustment;impl_->cycle_adjustment=cycle_adjustment;impl_->utc_adjustment=utc_adjustment;
    impl_->continuation_fault=false;
    prepared.impl_.reset();return true;
}
} // namespace halo2
