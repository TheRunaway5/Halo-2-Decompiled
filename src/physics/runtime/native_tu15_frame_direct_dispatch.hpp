#pragma once

#include "physics/runtime/native_tu15_frame_affine_inverse.hpp"
#include "physics/runtime/native_tu15_frame_anim_channel_flags.hpp"
#include "physics/runtime/native_tu15_frame_anim_channel_update_fast.hpp"
#include "physics/runtime/native_tu15_frame_anim_graph_lookup.hpp"
#include "physics/runtime/native_tu15_frame_anim_graph_search.hpp"
#include "physics/runtime/native_tu15_frame_anim_state_valid.hpp"
#include "physics/runtime/native_tu15_frame_basis_matrix.hpp"
#include "physics/runtime/native_tu15_frame_body_constraint_find_fast.hpp"
#include "physics/runtime/native_tu15_frame_body_island.hpp"
#include "physics/runtime/native_tu15_frame_box_aabb.hpp"
#include "physics/runtime/native_tu15_frame_box_support.hpp"
#include "physics/runtime/native_tu15_frame_broadphase_update_fast.hpp"
#include "physics/runtime/native_tu15_frame_bsp_point_leaf.hpp"
#include "physics/runtime/native_tu15_frame_cache_bitmap_view.hpp"
#include "physics/runtime/native_tu15_frame_camera_command_validate.hpp"
#include "physics/runtime/native_tu15_frame_charge_gate.hpp"
#include "physics/runtime/native_tu15_frame_child_unit.hpp"
#include "physics/runtime/native_tu15_frame_cluster_pairs.hpp"
#include "physics/runtime/native_tu15_frame_cluster_recent.hpp"
#include "physics/runtime/native_tu15_frame_collector_flush_fast.hpp"
#include "physics/runtime/native_tu15_frame_component_island.hpp"
#include "physics/runtime/native_tu15_frame_component_velocities.hpp"
#include "physics/runtime/native_tu15_frame_compute_perpendicular.hpp"
#include "physics/runtime/native_tu15_frame_contact_point_store.hpp"
#include "physics/runtime/native_tu15_frame_convex_translate_support.hpp"
#include "physics/runtime/native_tu15_frame_countdown_step.hpp"
#include "physics/runtime/native_tu15_frame_damage_data_init.hpp"
#include "physics/runtime/native_tu15_frame_datum_allocate.hpp"
#include "physics/runtime/native_tu15_frame_datum_delete.hpp"
#include "physics/runtime/native_tu15_frame_datum_iterator_next.hpp"
#include "physics/runtime/native_tu15_frame_datum_try_get.hpp"
#include "physics/runtime/native_tu15_frame_datum_visit.hpp"
#include "physics/runtime/native_tu15_frame_dirty_islands_fast.hpp"
#include "physics/runtime/native_tu15_frame_effect_color_blend.hpp"
#include "physics/runtime/native_tu15_frame_effect_event_parts_fast.hpp"
#include "physics/runtime/native_tu15_frame_effect_event_start_fast.hpp"
#include "physics/runtime/native_tu15_frame_effect_event_timers.hpp"
#include "physics/runtime/native_tu15_frame_effect_system_update_fast.hpp"
#include "physics/runtime/native_tu15_frame_havok_collector_init.hpp"
#include "physics/runtime/native_tu15_frame_havok_transform_mul.hpp"
#include "physics/runtime/native_tu15_frame_ik_chain_fast.hpp"
#include "physics/runtime/native_tu15_frame_indexed_datum_gate.hpp"
#include "physics/runtime/native_tu15_frame_inverse_transform_point.hpp"
#include "physics/runtime/native_tu15_frame_lens_resource.hpp"
#include "physics/runtime/native_tu15_frame_light_shape.hpp"
#include "physics/runtime/native_tu15_frame_light_shape_source.hpp"
#include "physics/runtime/native_tu15_frame_memory_pressure_fast.hpp"
#include "physics/runtime/native_tu15_frame_model_light_cache_fast.hpp"
#include "physics/runtime/native_tu15_frame_mopp_aabb_traversal.hpp"
#include "physics/runtime/native_tu15_frame_mp_gametype_slot.hpp"
#include "physics/runtime/native_tu15_frame_mp_player_flags_fast.hpp"
#include "physics/runtime/native_tu15_frame_mp_round_timer_fast.hpp"
#include "physics/runtime/native_tu15_frame_mp_team_enabled.hpp"
#include "physics/runtime/native_tu15_frame_noop_ret0.hpp"
#include "physics/runtime/native_tu15_frame_noop_ret4.hpp"
#include "physics/runtime/native_tu15_frame_normalize_vector2.hpp"
#include "physics/runtime/native_tu15_frame_normalize_vector3.hpp"
#include "physics/runtime/native_tu15_frame_object_activation_fast.hpp"
#include "physics/runtime/native_tu15_frame_object_attachment_root.hpp"
#include "physics/runtime/native_tu15_frame_object_body.hpp"
#include "physics/runtime/native_tu15_frame_object_function_value.hpp"
#include "physics/runtime/native_tu15_frame_object_garbage_state.hpp"
#include "physics/runtime/native_tu15_frame_object_has_parent_node.hpp"
#include "physics/runtime/native_tu15_frame_object_hierarchy_root.hpp"
#include "physics/runtime/native_tu15_frame_object_orientation_fast.hpp"
#include "physics/runtime/native_tu15_frame_object_phantom_tick_fast.hpp"
#include "physics/runtime/native_tu15_frame_object_position.hpp"
#include "physics/runtime/native_tu15_frame_object_root.hpp"
#include "physics/runtime/native_tu15_frame_object_root_flag.hpp"
#include "physics/runtime/native_tu15_frame_object_sync_flag.hpp"
#include "physics/runtime/native_tu15_frame_object_try_get_typed.hpp"
#include "physics/runtime/native_tu15_frame_object_velocity.hpp"
#include "physics/runtime/native_tu15_frame_object_world_matrix.hpp"
#include "physics/runtime/native_tu15_frame_pack_unit_vector.hpp"
#include "physics/runtime/native_tu15_frame_page_stride.hpp"
#include "physics/runtime/native_tu15_frame_perpendicular.hpp"
#include "physics/runtime/native_tu15_frame_phantom_force_fast.hpp"
#include "physics/runtime/native_tu15_frame_phantom_overlap_fast.hpp"
#include "physics/runtime/native_tu15_frame_player_is_active_alive.hpp"
#include "physics/runtime/native_tu15_frame_point_location.hpp"
#include "physics/runtime/native_tu15_frame_polygon_support.hpp"
#include "physics/runtime/native_tu15_frame_quaternion_matrix.hpp"
#include "physics/runtime/native_tu15_frame_quaternion_transform.hpp"
#include "physics/runtime/native_tu15_frame_receiver_request.hpp"
#include "physics/runtime/native_tu15_frame_record_search.hpp"
#include "physics/runtime/native_tu15_frame_relative_transform.hpp"
#include "physics/runtime/native_tu15_frame_resource_resident.hpp"
#include "physics/runtime/native_tu15_frame_return_eight.hpp"
#include "physics/runtime/native_tu15_frame_return_twenty.hpp"
#include "physics/runtime/native_tu15_frame_root_point.hpp"
#include "physics/runtime/native_tu15_frame_root_words.hpp"
#include "physics/runtime/native_tu15_frame_rotate_inverse_vector.hpp"
#include "physics/runtime/native_tu15_frame_rotation_quaternion.hpp"
#include "physics/runtime/native_tu15_frame_safe_divide.hpp"
#include "physics/runtime/native_tu15_frame_scratch_allocator_reset.hpp"
#include "physics/runtime/native_tu15_frame_seat_mode.hpp"
#include "physics/runtime/native_tu15_frame_seconds_to_ticks.hpp"
#include "physics/runtime/native_tu15_frame_session_variant.hpp"
#include "physics/runtime/native_tu15_frame_simplex_face_refine.hpp"
#include "physics/runtime/native_tu15_frame_simplex_initialize.hpp"
#include "physics/runtime/native_tu15_frame_slots.hpp"
#include "physics/runtime/native_tu15_frame_stack_probe.hpp"
#include "physics/runtime/native_tu15_frame_team_hostility_fast.hpp"
#include "physics/runtime/native_tu15_frame_transform_product.hpp"
#include "physics/runtime/native_tu15_frame_u16_ne_ret8.hpp"
#include "physics/runtime/native_tu15_frame_unit_action_bitmask_fast.hpp"
#include "physics/runtime/native_tu15_frame_unit_action_timer_fast.hpp"
#include "physics/runtime/native_tu15_frame_unit_chain.hpp"
#include "physics/runtime/native_tu15_frame_unit_direction_table.hpp"
#include "physics/runtime/native_tu15_frame_unit_falling_check.hpp"
#include "physics/runtime/native_tu15_frame_unit_flagged_weapon_slot.hpp"
#include "physics/runtime/native_tu15_frame_unit_override.hpp"
#include "physics/runtime/native_tu15_frame_unit_seat_aim_fast.hpp"
#include "physics/runtime/native_tu15_frame_unit_seated_check.hpp"
#include "physics/runtime/native_tu15_frame_unit_weapon_action_fast.hpp"
#include "physics/runtime/native_tu15_frame_unit_weapon_ready.hpp"
#include "physics/runtime/native_tu15_frame_unit_weapon_slot.hpp"
#include "physics/runtime/native_tu15_frame_variant_option.hpp"
#include "physics/runtime/native_tu15_frame_vehicle_contact_active.hpp"
#include "physics/runtime/native_tu15_frame_vehicle_ground_effect_fast.hpp"
#include "physics/runtime/native_tu15_frame_vehicle_max_speed.hpp"
#include "physics/runtime/native_tu15_frame_vector3_length.hpp"
#include "physics/runtime/native_tu15_frame_vector3_normalize.hpp"
#include "physics/runtime/native_tu15_frame_vector_normalize.hpp"
#include "physics/runtime/native_tu15_frame_wake_chain.hpp"
#include "physics/runtime/native_tu15_frame_wake_tree.hpp"
#include "physics/runtime/native_tu15_frame_weapon_damage_source.hpp"
#include "physics/runtime/native_tu15_frame_weapon_firing_check.hpp"
#include "physics/runtime/native_tu15_frame_havok_static_addr_check.hpp"
#include "physics/runtime/native_tu15_frame_mp_variant_property.hpp"
#include "physics/runtime/native_tu15_frame_wcsncmp_crt.hpp"
#include "physics/runtime/native_tu15_frame_mp_engine_data.hpp"
#include "physics/runtime/native_tu15_frame_mp_object_sync.hpp"
#include "physics/runtime/native_tu15_frame_game_stat_add.hpp"
#include "physics/runtime/native_tu15_frame_tls_havok_slot.hpp"
#include "physics/runtime/native_tu15_frame_player_iterator_next.hpp"
#include "physics/runtime/native_tu15_frame_lcg_random_unit.hpp"
#include "physics/runtime/native_tu15_frame_lcg_random_range.hpp"
#include "physics/runtime/native_tu15_frame_unpack_rgb888.hpp"
#include "physics/runtime/native_tu15_frame_pack_rgb888.hpp"
#include "physics/runtime/native_tu15_frame_object_scan_next.hpp"
#include "physics/runtime/native_tu15_frame_havok_body_wake_fast.hpp"
#include "physics/runtime/native_tu15_frame_network_event_fast.hpp"
#include "physics/runtime/native_tu15_frame_crc32_update_fast.hpp"
#include "physics/runtime/native_tu15_frame_game_stat_dual_add.hpp"
#include "physics/runtime/native_tu15_frame_body_transform_copy_fast.hpp"
#include "physics/runtime/native_tu15_frame_wcsncpy_crt.hpp"
#include "physics/runtime/native_tu15_frame_wcsncpy_terminate.hpp"
#include "physics/runtime/native_tu15_frame_matrix3x3_to_quaternion.hpp"
#include "physics/runtime/native_tu15_frame_scenario_color_lookup.hpp"
#include "physics/runtime/native_tu15_frame_bsp_cluster_portal_test.hpp"
#include "physics/runtime/native_tu15_frame_unit_seat_bytes_valid.hpp"
#include "physics/runtime/native_tu15_frame_game_globals_flag_byte.hpp"
#include "physics/runtime/native_tu15_frame_player_team_store.hpp"
#include "physics/runtime/native_tu15_frame_unit_action_clear_fast.hpp"
#include "physics/runtime/native_tu15_frame_scenario_team_color_lookup.hpp"
#include "physics/runtime/native_tu15_frame_game_mode_is_client.hpp"
#include "physics/runtime/native_tu15_frame_player_datum_lookup.hpp"
#include "physics/runtime/native_tu15_frame_anim_channel_init.hpp"
#include "physics/runtime/native_tu15_frame_vector3_dominant_axis.hpp"
#include "physics/runtime/native_tu15_frame_sound_class_definition.hpp"
#include "physics/runtime/native_tu15_frame_havok_body_property_pair.hpp"
#include "physics/runtime/native_tu15_frame_game_stat_dual_set.hpp"
#include "physics/runtime/native_tu15_frame_mp_team_index_by_flag.hpp"
#include "physics/runtime/native_tu15_frame_camera_sample_push.hpp"
#include "physics/runtime/native_tu15_frame_havok_inv_transform_vec.hpp"
#include "physics/runtime/native_tu15_frame_wcslen_crt.hpp"
#include "physics/runtime/native_tu15_frame_difficulty_parameter.hpp"
#include "physics/runtime/native_tu15_frame_current_difficulty_parameter.hpp"
#include "physics/runtime/native_tu15_frame_crt_clearfp.hpp"
#include "physics/runtime/native_tu15_frame_crt_controlfp.hpp"
#include "physics/runtime/native_tu15_frame_object_damage_owner_lookup.hpp"
#include "physics/runtime/native_tu15_frame_unit_controlling_player_lookup.hpp"
#include "physics/runtime/native_tu15_frame_object_velocity_set.hpp"
#include "physics/runtime/native_tu15_frame_vehicle_effect_ratio.hpp"
#include "physics/runtime/native_tu15_frame_object_bounding_height_get.hpp"
#include "physics/runtime/native_tu15_frame_damage_material_lookup.hpp"
#include "physics/runtime/native_tu15_frame_havok_flag_byte_set.hpp"
#include "physics/runtime/native_tu15_frame_sound_gain_to_db.hpp"
#include "physics/runtime/native_tu15_frame_havok_transform_point.hpp"
#include "physics/runtime/native_tu15_frame_havok_property_find_2001.hpp"
#include "physics/runtime/native_tu15_frame_havok_world_island_iter_next.hpp"
#include "physics/runtime/native_tu15_frame_havok_property_remove.hpp"
#include "physics/runtime/native_tu15_frame_player_slot_mask_next.hpp"
#include "physics/runtime/native_tu15_frame_session_peer_id_find.hpp"
#include "physics/runtime/native_tu15_frame_anim_state_reset.hpp"
#include "physics/runtime/native_tu15_frame_bsp_render_entry_lookup.hpp"
#include "physics/runtime/native_tu15_frame_unit_seat_weapon_ready.hpp"
#include "physics/runtime/native_tu15_frame_crt_ftol2.hpp"
#include "physics/runtime/native_tu15_frame_object_placement_data_init.hpp"
#include "physics/runtime/native_tu15_frame_object_sync_flag_by_handle.hpp"
#include "physics/runtime/native_tu15_frame_vector3_normalize_with_fallback.hpp"
#include "physics/runtime/native_tu15_frame_body_linear_velocity_get.hpp"
#include "physics/runtime/native_tu15_frame_body_angular_velocity_get.hpp"
#include "physics/runtime/native_tu15_frame_unit_ai_active_flag_get.hpp"
#include "physics/runtime/native_tu15_frame_havok_property_find_2002.hpp"
#include "physics/runtime/native_tu15_frame_strrchr_crt.hpp"
#include "physics/runtime/native_tu15_frame_object_is_vehicle_tag.hpp"
#include "physics/runtime/native_tu15_frame_tls_havok_slot_set.hpp"
#include "physics/runtime/native_tu15_frame_player_spawn_ready_check.hpp"
#include "physics/runtime/native_tu15_frame_anim_slot_triple_reset.hpp"
#include "physics/runtime/native_tu15_frame_anim_channel_has_valid_state.hpp"
#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <type_traits>

namespace halo2::native_frame_direct_dispatch {

template<class Port>
inline bool try_port(Port &p, std::uint32_t site, std::uint32_t resume, std::uint32_t target) {
    if (p.trace) return false;
    switch (target) {
    case 0x24570u:
        return native_frame_vector3_length::transfer_port(p, site, resume);
    case 0x25980u:
        return site != 0x1b373cu && native_frame_lcg_random_unit::transfer_port(p, site, resume);
    case 0x259b0u:
        return native_frame_lcg_random_range::transfer_port(p, site, resume);
    case 0x2b3e0u:
        return site != 0x2a4686u && native_frame_normalize_vector2::transfer_port(p, site, resume);
    case 0x30bd0u:
        return site != 0x2a4634u && native_frame_normalize_vector3::transfer_port(p, site, resume);
    case 0x3ddc0u:
        return native_frame_model_light_cache_fast::transfer_port(p, site, resume);
    case 0x3eb10u:
        return native_frame_indexed_datum_gate::transfer_port(p, site, resume);
    case 0x47860u:
        return native_frame_receiver_request::transfer_port(p, site, resume);
    case 0x4efa0u:
        return native_frame_vector3_normalize::transfer_port(p, site, resume);
    case 0x6a890u:
        return native_frame_player_slot_mask_next::transfer_port(p, site, resume);
    case 0x83050u:
        return native_frame_scenario_color_lookup::transfer_port(p, site, resume);
    case 0xad390u:
        return native_frame_return_eight::transfer_port(p, site, resume);
    case 0xadb50u:
        return native_frame_return_twenty::transfer_port(p, site, resume);
    case 0xb1a10u:
        return native_frame_mp_object_sync::transfer_port(p, site, resume);
    case 0xb1c30u:
        return native_frame_object_sync_flag_by_handle::transfer_port(p, site, resume);
    case 0xb1e80u:
        return native_frame_network_event_fast::transfer_port(p, site, resume);
    case 0xb7e50u:
        return native_frame_object_sync_flag::transfer_port(p, site, resume);
    case 0xb8760u:
        return native_frame_anim_state_valid::transfer_port(p, site, resume);
    case 0xb87b0u:
        return native_frame_anim_channel_has_valid_state::transfer_port(p, site, resume);
    case 0xb9390u:
        return site != 0x110227u && native_frame_wake_chain::transfer(p, site, resume, p.gp[0]);
    case 0xb9770u:
        return site != 0x1101d0u && native_frame_object_velocity_set::transfer_port(p, site, resume);
    case 0xb9960u:
        return native_frame_object_placement_data_init::transfer_port(p, site, resume);
    case 0xbbbc0u:
        return site != 0x110220u && native_frame_object_activation_fast::transfer_port(p, site, resume);
    case 0xbbd10u:
        return native_frame_object_hierarchy_root::transfer_port(p, site, resume);
    case 0xbbd50u:
        return site != 0xbbcbau && site != 0xbbceeu &&
               native_frame_object_root_flag::transfer_port(p, site, resume);
    case 0xbbe00u:
        return site != 0x2a4074u && site != 0x27e795u &&
               native_frame_object_position::transfer_port(p, site, resume, p.gp[0], p.gp[6]);
    case 0xbbf20u:
        return native_frame_root_point::transfer_port(p, site, resume, p.gp[0], p.gp[1]);
    case 0xbc190u:
        return native_frame_object_world_matrix::transfer_port(p, site, resume);
    case 0xbc200u:
        return native_frame_object_velocity::transfer_port(p, site, resume);
    case 0xbc330u:
        return native_frame_root_words::transfer_port(p, site, resume, p.gp[1], p.gp[0]);
    case 0xbcdf0u:
        return site != 0x27e777u && native_frame_object_body::transfer_port(p, site, resume);
    case 0xbce50u:
        return native_frame_object_try_get_typed::transfer_port(p, site, resume);
    case 0xbcee0u:
        return native_frame_object_scan_next::transfer_port(p, site, resume);
    case 0xbcf70u:
        return native_frame_object_attachment_root::transfer_port(p, site, resume);
    case 0xbcfb0u:
        return native_frame_object_root::transfer_port(p, site, resume);
    case 0xbd980u:
        return native_frame_object_garbage_state::transfer_port(p, site, resume);
    case 0xbda50u:
        return site != 0x11022eu && native_frame_wake_tree::transfer_port(p, site, resume, p.gp[0]);
    case 0xc1600u:
        return native_frame_object_has_parent_node::transfer_port(p, site, resume);
    case 0xc3a20u:
        return native_frame_light_shape_source::transfer_port(p, site, resume, p.gp[0], p.gp[7]);
    case 0xc3ab0u:
        return native_frame_light_shape::transfer_port(p, site, resume);
    case 0xc9550u:
        return native_frame_unit_seated_check::transfer_port(p, site, resume);
    case 0xcb440u:
        return native_frame_child_unit::transfer_port(p, site, resume);
    case 0xcc1e0u:
        return native_frame_unit_weapon_action_fast::transfer_port(p, site, resume);
    case 0xcdcf0u:
        return native_frame_unit_seat_aim_fast::transfer_port(p, site, resume);
    case 0xce230u:
        return native_frame_unit_weapon_slot::transfer_port(p, site, resume);
    case 0xcfb40u:
        return native_frame_unit_seat_bytes_valid::transfer_port(p, site, resume);
    case 0xd2330u:
        return native_frame_unit_flagged_weapon_slot::transfer_port(p, site, resume);
    case 0xd2b00u:
        return native_frame_unit_chain::transfer_port(p, site, resume);
    case 0xd3750u:
        return native_frame_vehicle_effect_ratio::transfer_port(p, site, resume);
    case 0xd8bb0u:
        return native_frame_damage_data_init::transfer_port(p, site, resume);
    case 0xd8c20u:
        return native_frame_object_damage_owner_lookup::transfer_port(p, site, resume);
    case 0xde8c0u:
        return native_frame_havok_body_property_pair::transfer_port(p, site, resume);
    case 0xe04b0u:
        return native_frame_unit_ai_active_flag_get::transfer_port(p, site, resume);
    case 0xe1b40u:
        return native_frame_object_bounding_height_get::transfer_port(p, site, resume);
    case 0xe3310u:
        return native_frame_unit_override::transfer(p, site, resume, p.gp[0]);
    case 0xe65a0u:
        return native_frame_unit_falling_check::transfer_port(p, site, resume);
    case 0xe8d80u:
        return native_frame_unit_action_bitmask_fast::transfer_port(p, site, resume);
    case 0xe8f10u:
        return native_frame_unit_action_clear_fast::transfer_port(p, site, resume);
    case 0xea8d0u:
        return native_frame_unit_action_timer_fast::transfer_port(p, site, resume);
    case 0xf6850u:
        return native_frame_vehicle_contact_active::transfer_port(p, site, resume, p.gp[0]);
    case 0xf8850u:
        return native_frame_vehicle_ground_effect_fast::transfer_port(p, site, resume);
    case 0xf9e10u:
        return native_frame_safe_divide::transfer_port(p, site, resume);
    case 0xf9e40u:
        return native_frame_vehicle_max_speed::transfer_port(p, site, resume);
    case 0xfa8c0u:
        return native_frame_object_orientation_fast::transfer_port(p, site, resume);
    case 0x105fd0u:
        return native_frame_charge_gate::transfer_port(p, site, resume);
    case 0x106040u:
        return native_frame_unit_weapon_ready::transfer_port(p, site, resume);
    case 0x106230u:
        return native_frame_weapon_firing_check::transfer_port(p, site, resume);
    case 0x108b60u:
        return native_frame_unit_seat_weapon_ready::transfer_port(p, site, resume);
    case 0x10b330u:
        return native_frame_weapon_damage_source::transfer_port(p, site, resume);
    case 0x118120u:
        return native_frame_cluster_pairs::transfer_port(p, site, resume);
    case 0x118760u:
        return native_frame_datum_visit::transfer_port(p, site, resume);
    case 0x11e060u:
        return native_frame_bsp_render_entry_lookup::transfer_port(p, site, resume);
    case 0x11e410u:
        return native_frame_object_phantom_tick_fast::transfer_port(p, site, resume);
    case 0x11e490u:
        return native_frame_object_function_value::transfer_port(p, site, resume);
    case 0x11e600u:
        return site != 0x171eb2u && native_frame_point_location::transfer_port(p, site, resume);
    case 0x11e850u:
        return native_frame_bsp_cluster_portal_test::transfer_port(p, site, resume);
    case 0x11f9c0u:
        return native_frame_compute_perpendicular::transfer_port(p, site, resume);
    case 0x11fa50u:
        return native_frame_perpendicular::transfer_port(p, site, resume);
    case 0x122b60u:
        return native_frame_vector3_normalize_with_fallback::transfer_port(p, site, resume);
    case 0x123210u:
        return native_frame_vector3_dominant_axis::transfer_port(p, site, resume);
    case 0x130980u:
        return native_frame_resource_resident::transfer_port(p, site, resume, p.gp[1]);
    case 0x1346c0u:
        return native_frame_unpack_rgb888::transfer_port(p, site, resume);
    case 0x1349e0u:
        return native_frame_pack_rgb888::transfer_port(p, site, resume);
    case 0x13a030u:
        return site != 0xd5506u && site != 0x1185f3u &&
               native_frame_lens_resource::transfer_port(p, site, resume);
    case 0x13b360u:
        return native_frame_game_mode_is_client::transfer_port(p, site, resume);
    case 0x13b990u:
        return native_frame_mp_round_timer_fast::transfer_port(p, site, resume);
    case 0x13f620u:
        return native_frame_game_globals_flag_byte::transfer_port(p, site, resume);
    case 0x1425a0u:
        return native_frame_wcsncpy_terminate::transfer_port(p, site, resume);
    case 0x144090u:
        return native_frame_affine_inverse::transfer_port(p, site, resume);
    case 0x144910u:
        return native_frame_quaternion_matrix::transfer_port(p, site, resume);
    case 0x144a60u:
        return native_frame_matrix3x3_to_quaternion::transfer_port(p, site, resume);
    case 0x144bf0u:
        return native_frame_basis_matrix::transfer_port(p, site, resume);
    case 0x144cb0u:
        return native_frame_quaternion_transform::transfer_port(p, site, resume);
    case 0x145200u:
        return native_frame_inverse_transform_point::transfer_port(p, site, resume);
    case 0x145560u:
        return native_frame_transform_product::transfer_port(p, site, resume);
    case 0x148de0u:
        return native_frame_unit_direction_table::transfer_port(p, site, resume);
    case 0x1494f0u:
        return native_frame_seconds_to_ticks::transfer_port(p, site, resume);
    case 0x149680u:
        return native_frame_scratch_allocator_reset::transfer_port(p, site, resume);
    case 0x1496f0u:
        return native_frame_memory_pressure_fast::transfer_port(p, site, resume);
    case 0x14cdb0u:
        return native_frame_bsp_point_leaf::transfer_port(p, site, resume);
    case 0x150990u:
        return native_frame_player_datum_lookup::transfer_port(p, site, resume);
    case 0x1509b0u:
        return native_frame_unit_controlling_player_lookup::transfer_port(p, site, resume);
    case 0x158340u:
        return native_frame_seat_mode::transfer_port(p, site, resume, p.gp[3]);
    case 0x15b3b0u:
        return native_frame_mp_team_index_by_flag::transfer_port(p, site, resume);
    case 0x15b470u:
        return native_frame_player_is_active_alive::transfer_port(p, site, resume);
    case 0x15cab0u:
        return native_frame_mp_gametype_slot::transfer_port(p, site, resume);
    case 0x15dd10u:
        return native_frame_session_variant::transfer_port(p, site, resume);
    case 0x160570u:
        return native_frame_player_spawn_ready_check::transfer_port(p, site, resume);
    case 0x160e50u:
        return native_frame_mp_variant_property::transfer_port(p, site, resume);
    case 0x161530u:
        return native_frame_variant_option::transfer_port(p, site, resume);
    case 0x1617a0u:
        return native_frame_mp_player_flags_fast::transfer_port(p, site, resume);
    case 0x164890u:
        return native_frame_mp_team_enabled::transfer_port(p, site, resume);
    case 0x164ab0u:
        return native_frame_mp_engine_data::transfer_port(p, site, resume);
    case 0x166a80u:
        return native_frame_crc32_update_fast::transfer_port(p, site, resume);
    case 0x16e6a0u:
        return native_frame_datum_allocate::transfer_port(p, site, resume);
    case 0x16e8a0u:
        return native_frame_datum_delete::transfer_port(p, site, resume);
    case 0x16e940u:
        return native_frame_datum_try_get::transfer_port(p, site, resume);
    case 0x16ea60u:
        return native_frame_slots::next(p, resume);
    case 0x175380u:
        return native_frame_camera_command_validate::transfer_port(p, site, resume);
    case 0x178920u:
        return native_frame_effect_color_blend::transfer_port(p, site, resume);
    case 0x17b130u:
        return native_frame_effect_event_start_fast::transfer_port(p, site, resume);
    case 0x17d210u:
        return native_frame_effect_event_parts_fast::transfer_port(p, site, resume);
    case 0x17dc60u:
        return native_frame_effect_event_timers::transfer_port(p, site, resume);
    case 0x18b480u:
        return native_frame_damage_material_lookup::transfer_port(p, site, resume);
    case 0x18bbc0u:
        return native_frame_pack_unit_vector::transfer_port(p, site, resume);
    case 0x19b1d0u:
        return native_frame_game_stat_dual_add::transfer_port(p, site, resume);
    case 0x19b2b0u:
        return native_frame_game_stat_dual_set::transfer_port(p, site, resume);
    case 0x19baa0u:
        return native_frame_game_stat_add::transfer_port(p, site, resume);
    case 0x19dc50u:
        return native_frame_session_peer_id_find::transfer_port(p, site, resume);
    case 0x1a87f0u:
        return native_frame_player_team_store::transfer_port(p, site, resume);
    case 0x1a8e50u:
        return native_frame_datum_iterator_next::transfer_port(p, site, resume);
    case 0x1a8f10u:
        return native_frame_player_iterator_next::transfer_port(p, site, resume);
    case 0x1aa2b0u:
        return native_frame_scenario_team_color_lookup::transfer_port(p, site, resume);
    case 0x1cd6a0u:
        return site != 0x1101deu &&
               native_frame_component_velocities::transfer_port(p, site, resume, p.gp[0]);
    case 0x1ce5d0u:
        return native_frame_anim_state_reset::transfer_port(p, site, resume);
    case 0x1ce720u:
        return native_frame_anim_channel_init::transfer_port(p, site, resume);
    case 0x1ceb70u:
        return native_frame_countdown_step::transfer_port(p, site, resume, p.gp[0]);
    case 0x1d3350u:
        return native_frame_anim_slot_triple_reset::transfer_port(p, site, resume);
    case 0x1d3930u:
        return native_frame_anim_channel_flags::transfer_port(p, site, resume);
    case 0x1d39c0u:
        return native_frame_anim_channel_update_fast::transfer_port(p, site, resume);
    case 0x1d3f90u:
        return native_frame_anim_graph_lookup::transfer_port(p, site, resume);
    case 0x1d7530u:
        return native_frame_havok_property_find_2001::transfer_port(p, site, resume);
    case 0x1d75b0u:
        return native_frame_havok_property_find_2002::transfer_port(p, site, resume);
    case 0x1d80a0u:
        return native_frame_cluster_recent::transfer_port(p, site, resume);
    case 0x1d8b90u:
        return native_frame_body_transform_copy_fast::transfer_port(p, site, resume);
    case 0x1d8c80u:
        return native_frame_body_linear_velocity_get::transfer_port(p, site, resume);
    case 0x1d8d80u:
        return native_frame_body_angular_velocity_get::transfer_port(p, site, resume);
    case 0x1d9ec0u:
        return native_frame_component_island::transfer_port(p, site, resume);
    case 0x1da750u:
        return native_frame_phantom_force_fast::transfer_port(p, site, resume);
    case 0x1dd710u:
        return native_frame_body_constraint_find_fast::transfer_port(p, site, resume);
    case 0x1e1010u:
        return native_frame_vector_normalize::transfer_port(p, site, resume);
    case 0x1e1390u:
        return native_frame_ik_chain_fast::transfer_port(p, site, resume);
    case 0x1e5250u:
        return native_frame_anim_graph_search::transfer_port(p, site, resume);
    case 0x1e5810u:
        return native_frame_record_search::transfer_port(p, site, resume);
    case 0x1e7810u:
        return native_frame_team_hostility_fast::transfer_port(p, site, resume);
    case 0x1f1950u:
        return site != 0x1bfc55u && native_frame_difficulty_parameter::transfer_port(p, site, resume);
    case 0x1f19b0u:
        return native_frame_current_difficulty_parameter::transfer_port(p, site, resume);
    case 0x1f3460u:
        return native_frame_page_stride::transfer_port(p, site, resume);
    case 0x1f6610u:
        return native_frame_polygon_support::transfer_port(p, site, resume);
    case 0x1fa0b0u:
        return native_frame_contact_point_store::transfer_port(p, site, resume);
    case 0x213e40u:
        return native_frame_object_is_vehicle_tag::transfer_port(p, site, resume);
    case 0x220200u:
        return native_frame_sound_gain_to_db::transfer_port(p, site, resume);
    case 0x228220u:
        return native_frame_sound_class_definition::transfer_port(p, site, resume);
    case 0x244d00u:
        return native_frame_camera_sample_push::transfer_port(p, site, resume);
    case 0x251f70u:
        return native_frame_effect_system_update_fast::transfer_port(p, site, resume);
    case 0x25bc70u:
        return native_frame_u16_ne_ret8::transfer_port(p, site, resume);
    case 0x282c10u:
        return native_frame_dirty_islands_fast::transfer_port(p, site, resume);
    case 0x283450u:
        return native_frame_havok_static_addr_check::transfer_port(p, site, resume);
    case 0x2834b0u:
        return native_frame_havok_world_island_iter_next::transfer_port(p, site, resume);
    case 0x2dbc2eu:
        return native_frame_tls_havok_slot::transfer_port(p, site, resume);
    case 0x2dbc56u:
        return native_frame_tls_havok_slot_set::transfer_port(p, site, resume);
    case 0x2e4350u:
        return native_frame_rotation_quaternion::transfer_port(p, site, resume);
    case 0x2e44d0u:
        return native_frame_havok_transform_mul::transfer_port(p, site, resume);
    case 0x2e4550u:
        return native_frame_relative_transform::transfer_port(p, site, resume);
    case 0x2e4690u:
        return native_frame_havok_transform_point::transfer_port(p, site, resume);
    case 0x2e46e0u:
        return native_frame_havok_inv_transform_vec::transfer_port(p, site, resume);
    case 0x2e47b0u:
        return native_frame_rotate_inverse_vector::transfer_port(p, site, resume);
    case 0x2e4d60u:
        return native_frame_noop_ret4::transfer_port(p, site, resume);
    case 0x2e5db0u:
        return native_frame_convex_translate_support::transfer_port(p, site, resume);
    case 0x2e8fc0u:
        return native_frame_havok_collector_init::transfer_port(p, site, resume);
    case 0x2f30f0u:
        return native_frame_havok_flag_byte_set::transfer_port(p, site, resume);
    case 0x306760u:
        return native_frame_box_aabb::transfer_port(p, site, resume);
    case 0x306790u:
        return native_frame_box_support::transfer_port(p, site, resume);
    case 0x309940u:
        return native_frame_mopp_aabb_traversal::transfer_port(p, site, resume);
    case 0x30ca60u:
        return native_frame_collector_flush_fast::transfer_port(p, site, resume);
    case 0x30d1a0u:
        return native_frame_simplex_face_refine::transfer_port(p, site, resume);
    case 0x30e930u:
        return native_frame_simplex_initialize::transfer_port(p, site, resume);
    case 0x315990u:
        return native_frame_phantom_overlap_fast::transfer_port(p, site, resume);
    case 0x315c90u:
        return native_frame_body_island::transfer_port(p, site, resume);
    case 0x315cb0u:
        return native_frame_havok_body_wake_fast::transfer_port(p, site, resume);
    case 0x31c450u:
        return native_frame_havok_property_remove::transfer_port(p, site, resume);
    case 0x31d400u:
        return native_frame_noop_ret0::transfer_port(p, site, resume);
    case 0x31fb60u:
        return native_frame_broadphase_update_fast::transfer_port(p, site, resume);
    case 0x32a660u:
        return native_frame_stack_probe::transfer_port(p, site, resume);
    case 0x32a8edu:
        return native_frame_wcsncpy_crt::transfer_port(p, site, resume);
    case 0x32a970u:
        return native_frame_wcslen_crt::transfer_port(p, site, resume);
    case 0x32b3c5u:
        return native_frame_crt_clearfp::transfer_port(p, site, resume);
    case 0x32b3d6u:
        return native_frame_crt_controlfp::transfer_port(p, site, resume);
    case 0x32bde4u:
        return native_frame_wcsncmp_crt::transfer_port(p, site, resume);
    case 0x32c0a0u:
        return native_frame_strrchr_crt::transfer_port(p, site, resume);
    case 0x32cc0cu:
        return site != 0x2a357du && native_frame_crt_ftol2::transfer_port(p, site, resume);
    case 0x407c00u:
        return site == 0x1d2eau && resume == 0x1d2efu &&
               native_frame_cache_bitmap_view::transfer_port(p, site, resume);
    default:
        return false;
    }
}

struct WorldDirectCounts {
    unsigned long long direct{}, tail_direct{};
    ~WorldDirectCounts() {
        if (direct || tail_direct) std::fprintf(stderr,
            "Native world direct dispatch: direct=%llu tail_direct=%llu\n",
            direct, tail_direct);
    }
};
inline WorldDirectCounts *world_direct_metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local WorldDirectCounts counts;
    return &counts;
}
inline bool world_direct_disabled() {
    static const bool disabled = [] {
        for (const auto *key : {
                "HALO2_REFERENCE_WORLD_DIRECT_DISPATCH",
                "HALO2_REFERENCE_NATIVE_FRAME_TICK",
                "HALO2_LIVE_DISPATCH_STATS",
                "HALO2_CENSUS_NATIVE_BRIDGES",
                "HALO2_ACCOUNT_REQUIRED_CALLS",
                "HALO2_REFERENCE_INSTRUCTION_CALLBACKS",
                "HALO2_REFERENCE_LITERAL_INSTRUCTIONS",
                "HALO2_INSTRUCTION_CENSUS"})
            if (std::getenv(key)) return true;
        return false;
    }();
    return disabled;
}

template<class WorldState>
inline bool try_world_state(WorldState &s, std::uint32_t site, std::uint32_t target, bool tail) {
    if (std::endian::native != std::endian::little || world_direct_disabled()) return false;
    const auto *c = s.live_instruction_cursor();
    if (!c || !c->position) return false;
    if ((c->first_trace && *c->first_trace) || (c->second_trace && *c->second_trace)) return false;
    const std::uint32_t sp = s.gp[4];
    if (sp > 0xffffffffu - 4u || (sp & 3u)) return false;
    const auto *page = s.memory.direct_page(sp, 4u);
    if (!page) return false;
    std::uint32_t resume{};
    std::memcpy(&resume, page->bytes + (sp & 4095u), 4u);
    struct WorldPort {
        WorldState &s;
        std::array<std::uint32_t, 8> gp;
        std::remove_cvref_t<decltype(s.flags)> flags;
        std::uint32_t *cursor;
        void *trace{nullptr};
    };
    WorldPort p{s, s.gp, s.flags, c->position};
    p.gp[4] = sp + 4u;
    if (tail) {
        bool ok = false;
        switch (target) {
        case 0x25bc70u:
            ok = native_frame_u16_ne_ret8::transfer_port(p, site, resume);
            break;
        case 0x31fb60u:
            ok = native_frame_broadphase_update_fast::transfer_port(p, site, resume);
            break;
        default:
            return false;
        }
        if (!ok) return false;
        s.gp = p.gp;
        s.flags = p.flags;
        if (auto *stats = world_direct_metrics()) ++stats->tail_direct;
        return true;
    }
    if (!try_port(p, site, resume, target)) return false;
    s.gp = p.gp;
    s.flags = p.flags;
    if (auto *stats = world_direct_metrics()) ++stats->direct;
    return true;
}

} // namespace halo2::native_frame_direct_dispatch
