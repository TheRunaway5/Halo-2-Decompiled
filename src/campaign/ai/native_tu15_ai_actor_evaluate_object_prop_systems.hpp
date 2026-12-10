#pragma once
// Native game logic for AI actor object prop evaluator, 26EFA0.
// Evaluates whether actor ([ESP+4]) should adopt prop_ref ([ESP+8]) as either
// a kind-4 (unparented prop with active prop flag via 26EEF0) or kind-3
// (moving projectile/object exceeding velocity threshold 0x46A0D0 and within
// radius + 0x46A110), resetting the 0x58-byte prop state block at [actor+0x358],
// checking faction hostility via 0x1E7810 when parented, and invoking 265620.
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_actor_evaluate_object_prop {

inline constexpr std::uint32_t actors_table_ptr_global = 0x5020c8u;
inline constexpr std::uint32_t prop_refs_table_ptr_global = 0x50eef0u;
inline constexpr std::uint32_t objects_table_ptr_global = 0x4ecbd0u;
inline constexpr std::uint32_t tag_instances_ptr_global = 0x4f0414u;

inline constexpr std::uint32_t kind4_max_dist_global = 0x46a6d8u;
inline constexpr std::uint32_t kind4_default_param_global = 0x4500d0u;
inline constexpr std::uint32_t min_speed_sq_global = 0x46a0d0u;
inline constexpr std::uint32_t extra_radius_global = 0x46a110u;

inline constexpr std::uint32_t team_hostile_target = 0x1e7810u;
inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t actor_entry_stride = 0x888u;
inline constexpr std::uint32_t prop_ref_stride = 0x3cu;
inline constexpr std::uint32_t prop_block_dwords = 0x16u;

struct DatumTableHeader {
    std::uint8_t pad_00[0x44];
    std::uint32_t data_base;
};
static_assert(offsetof(DatumTableHeader, data_base) == 0x44u);

struct ObjectHeaderEntry {
    std::uint32_t pad_00[2];
    std::uint32_t object_ptr;
};
static_assert(offsetof(ObjectHeaderEntry, object_ptr) == 0x08u);

struct TagInstanceEntry {
    std::uint32_t pad_00[2];
    std::uint32_t definition_ptr;
    std::uint32_t pad_0c;
};
static_assert(offsetof(TagInstanceEntry, definition_ptr) == 0x08u);
static_assert(sizeof(TagInstanceEntry) == 0x10u);

struct PropRefRecord {
    std::uint8_t pad_00[0x20];
    std::uint32_t target_object_handle;
    std::uint32_t pad_24;
    std::uint32_t distance_bits;
};
static_assert(offsetof(PropRefRecord, target_object_handle) == 0x20u);
static_assert(offsetof(PropRefRecord, distance_bits) == 0x28u);

struct TargetObjectRecord {
    std::uint32_t tag_datum;
    std::uint8_t pad_004[0x84];
    std::uint32_t vel_x_bits;
    std::uint32_t vel_y_bits;
    std::uint32_t vel_z_bits;
    std::uint8_t pad_094[0xa4];
    std::uint16_t team_index;
    std::uint8_t pad_13a[0x10e];
    std::uint32_t parent_object_handle;
};
static_assert(offsetof(TargetObjectRecord, tag_datum) == 0x00u);
static_assert(offsetof(TargetObjectRecord, vel_x_bits) == 0x88u);
static_assert(offsetof(TargetObjectRecord, vel_y_bits) == 0x8cu);
static_assert(offsetof(TargetObjectRecord, vel_z_bits) == 0x90u);
static_assert(offsetof(TargetObjectRecord, team_index) == 0x138u);
static_assert(offsetof(TargetObjectRecord, parent_object_handle) == 0x248u);

struct ObjectTagDef {
    std::uint32_t pad_00;
    std::uint32_t bounding_radius_bits;
    std::uint8_t pad_08[0x1e4];
    std::uint32_t object_flags;
    std::uint8_t pad_1f0[0x54];
    std::uint16_t danger_level;
};
static_assert(offsetof(ObjectTagDef, bounding_radius_bits) == 0x04u);
static_assert(offsetof(ObjectTagDef, object_flags) == 0x1ecu);
static_assert(offsetof(ObjectTagDef, danger_level) == 0x244u);

struct ActorPropEvalFields {
    std::uint8_t pad_000[0x24];
    std::uint16_t team_index;
    std::uint8_t pad_026[0x246];
    std::uint32_t held_object_handle;
    std::uint8_t pad_270[0xe8];
    std::uint16_t prop_kind;
    std::uint16_t prop_substate;
    std::uint32_t pad_35c;
    std::uint32_t prop_object_handle;
    std::uint32_t prop_parent_handle;
    std::uint32_t active_prop_ref;
    std::uint32_t prop_radius_bits;
    std::uint8_t pad_370[0x24];
    std::uint32_t current_distance_bits;
};
static_assert(offsetof(ActorPropEvalFields, team_index) == 0x24u);
static_assert(offsetof(ActorPropEvalFields, held_object_handle) == 0x26cu);
static_assert(offsetof(ActorPropEvalFields, prop_kind) == 0x358u);
static_assert(offsetof(ActorPropEvalFields, prop_substate) == 0x35au);
static_assert(offsetof(ActorPropEvalFields, prop_object_handle) == 0x360u);
static_assert(offsetof(ActorPropEvalFields, prop_parent_handle) == 0x364u);
static_assert(offsetof(ActorPropEvalFields, active_prop_ref) == 0x368u);
static_assert(offsetof(ActorPropEvalFields, prop_radius_bits) == 0x36cu);
static_assert(offsetof(ActorPropEvalFields, current_distance_bits) == 0x394u);

namespace ai_actor_evaluate_object_prop {

enum class Access : unsigned {
    actors_table_read,
    actors_data_read,
    arg_actor_handle_read,
    arg_prop_ref_handle_read,
    prop_refs_table_read,
    prop_refs_data_read,
    prop_ref_target_read,
    tag_instances_read,
    objects_table_read,
    objects_data_read,
    target_object_ptr_read,
    target_tag_datum_read,
    target_tag_def_read,
    target_parent_check_read,
    local_tag_def_write,
    local_result_init_clear,
    kind4_max_dist_read,
    prop_ref_dist_kind4_read,
    actor_kind_kind4_read,
    actor_prop_obj_kind4_read,
    actor_cur_dist_kind4_read,
    prop_ref_dist_kind4_cur_read,
    local_result_kind4_write,
    kind4_default_param_read,
    arg_prop_ref_kind4_read,
    actor_kind4_write,
    prop_ref_target_kind4_read,
    actor_obj_kind4_write,
    arg_actor_kind4_read,
    actor_radius_kind4_write,
    actor_substate_kind4_clear,
    actor_ref_kind4_write,
    actor_parent_kind4_reset,
    local_result_kind4_ret_read,
    local_tag_def_reload_read,
    actor_held_obj_read,
    objects_table_held_read,
    objects_data_held_read,
    held_obj_ptr_read,
    held_tag_datum_read,
    held_tag_def_read,
    held_danger_read,
    target_danger_read,
    target_flags_read,
    target_vel_x_read,
    target_vel_y_read,
    target_vel_z_read,
    min_speed_sq_read,
    target_radius_read,
    extra_radius_read,
    prop_ref_dist_kind3_read,
    actor_kind_kind3_read,
    actor_prop_obj_kind3_read,
    prop_ref_target_kind3_cmp_read,
    actor_cur_dist_kind3_read,
    prop_ref_dist_kind3_cur_read,
    local_tag_def_kind3_read,
    arg_prop_ref_kind3_read,
    actor_kind3_write,
    prop_ref_target_kind3_read,
    actor_obj_kind3_write,
    target_parent_kind3_read,
    actor_parent_kind3_write,
    target_radius_kind3_read,
    actor_radius_kind3_write,
    actor_substate_kind3_clear,
    actor_ref_kind3_write,
    objects_table_parent_read,
    objects_data_parent_read,
    parent_obj_ptr_read,
    parent_team_read,
    actor_team_read,
    actor_substate_hostile_write,
    arg_actor_kind3_read,
    local_result_kind3_set,
    local_result_final_read,
};

enum class Outcome : unsigned {
    adopted_kind4,
    rejected_kind3,
    adopted_kind3_unparented,
    adopted_kind3_parented_friendly,
    adopted_kind3_parented_hostile,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    frame.sub_esp_local();
    const std::uint32_t actors_table = memory.load32(Access::actors_table_read, actors_table_ptr_global);
    const std::uint32_t actors_data = memory.load32(Access::actors_data_read,
        actors_table + offsetof(DatumTableHeader, data_base));
    frame.save_ebx_ebp();
    const std::uint32_t actor_handle = memory.load32(Access::arg_actor_handle_read, frame.current_esp() + 0x14u);
    frame.save_esi();
    const std::uint32_t prop_ref_handle = memory.load32(Access::arg_prop_ref_handle_read, frame.current_esp() + 0x1cu);
    const auto actor_and_ref_off = frame.compute_actor_and_ref_offset(
        actor_handle, prop_ref_handle, actors_data, datum_index_mask, actor_entry_stride, prop_ref_stride);

    const std::uint32_t refs_table = memory.load32(Access::prop_refs_table_read, prop_refs_table_ptr_global);
    frame.save_edi();
    const std::uint32_t refs_data = memory.load32(Access::prop_refs_data_read,
        refs_table + offsetof(DatumTableHeader, data_base));
    const std::uint32_t target_obj_handle = memory.load32(Access::prop_ref_target_read,
        refs_data + actor_and_ref_off.prop_ref_offset + offsetof(PropRefRecord, target_object_handle));
    const std::uint32_t prop_ref = frame.add_prop_ref_base(actor_and_ref_off.prop_ref_offset, refs_data);
    const std::uint32_t tag_instances = memory.load32(Access::tag_instances_read, tag_instances_ptr_global);

    const std::uint32_t obj_slot_off = frame.compute_object_slot_offset(target_obj_handle, datum_index_mask);
    const std::uint32_t obj_table = memory.load32(Access::objects_table_read, objects_table_ptr_global);
    const std::uint32_t obj_data = memory.load32(Access::objects_data_read,
        obj_table + offsetof(DatumTableHeader, data_base));
    const std::uint32_t target_obj = memory.load32(Access::target_object_ptr_read,
        obj_data + obj_slot_off + offsetof(ObjectHeaderEntry, object_ptr));
    const std::uint32_t target_tag_datum = memory.load32(Access::target_tag_datum_read,
        target_obj + offsetof(TargetObjectRecord, tag_datum));
    const std::uint32_t target_tag_off = frame.scale_tag_index(target_tag_datum, datum_index_mask);
    std::uint32_t target_tag_def = memory.load32(Access::target_tag_def_read,
        tag_instances + target_tag_off + offsetof(TagInstanceEntry, definition_ptr));

    const std::uint32_t parent_h = memory.load32(Access::target_parent_check_read,
        target_obj + offsetof(TargetObjectRecord, parent_object_handle));
    const bool no_parent = frame.compare_invalid(parent_h, invalid_handle);
    const std::uint32_t esp_base = frame.current_esp();
    memory.store32(Access::local_tag_def_write, esp_base + 0x14u, target_tag_def);
    memory.store8(Access::local_result_init_clear, esp_base + 0x13u, 0u);

    const std::uint32_t actor = actor_and_ref_off.actor_ptr;
    if (no_parent) {
        (void)memory.load32(Access::kind4_max_dist_read, kind4_max_dist_global);
        const std::uint32_t dist_bits = memory.load32(Access::prop_ref_dist_kind4_read,
            prop_ref + offsetof(PropRefRecord, distance_bits));
        if (frame.compare_xmm0_gt(dist_bits)) {
            const std::uint32_t cur_kind = memory.load16(Access::actor_kind_kind4_read,
                actor + offsetof(ActorPropEvalFields, prop_kind));
            bool eligible = frame.compare_word_lt(cur_kind, 4u);
            if (!eligible && frame.last_flags_equal()) {
                const std::uint32_t cur_obj = memory.load32(Access::actor_prop_obj_kind4_read,
                    actor + offsetof(ActorPropEvalFields, prop_object_handle));
                if (!frame.compare_equal(cur_obj, target_obj_handle)) {
                    (void)memory.load32(Access::actor_cur_dist_kind4_read,
                        actor + offsetof(ActorPropEvalFields, current_distance_bits));
                    const std::uint32_t dist_bits2 = memory.load32(Access::prop_ref_dist_kind4_cur_read,
                        prop_ref + offsetof(PropRefRecord, distance_bits));
                    eligible = frame.compare_xmm0_gt(dist_bits2);
                }
            }
            if (eligible) {
                frame.call_find_active_prop_flag();
                const bool has_flag = frame.test_al_nonzero();
                memory.store8(Access::local_result_kind4_write, frame.current_esp() + 0x13u, frame.al_byte());
                if (has_flag) {
                    (void)memory.load32(Access::kind4_default_param_read, kind4_default_param_global);
                    frame.zero_actor_prop_block(actor + offsetof(ActorPropEvalFields, prop_kind), prop_block_dwords);
                    const std::uint32_t ref_h2 = memory.load32(Access::arg_prop_ref_kind4_read,
                        frame.current_esp() + 0x20u);
                    memory.store16(Access::actor_kind4_write,
                        actor + offsetof(ActorPropEvalFields, prop_kind), 4u);
                    const std::uint32_t tgt_obj_h = memory.load32(Access::prop_ref_target_kind4_read,
                        prop_ref + offsetof(PropRefRecord, target_object_handle));
                    memory.store32(Access::actor_obj_kind4_write,
                        actor + offsetof(ActorPropEvalFields, prop_object_handle), tgt_obj_h);
                    (void)memory.load32(Access::arg_actor_kind4_read, frame.current_esp() + 0x1cu);
                    memory.store32(Access::actor_radius_kind4_write,
                        actor + offsetof(ActorPropEvalFields, prop_radius_bits), frame.xmm0_scalar_bits());
                    memory.store16(Access::actor_substate_kind4_clear,
                        actor + offsetof(ActorPropEvalFields, prop_substate), 0u);
                    memory.store32(Access::actor_ref_kind4_write,
                        actor + offsetof(ActorPropEvalFields, active_prop_ref), ref_h2);
                    memory.store32(Access::actor_parent_kind4_reset,
                        actor + offsetof(ActorPropEvalFields, prop_parent_handle), invalid_handle);
                    frame.call_consider_activate_kind4();
                    (void)memory.load8(Access::local_result_kind4_ret_read, frame.current_esp() + 0x13u);
                    frame.finish_kind4();
                    return Outcome::adopted_kind4;
                }
                target_tag_def = memory.load32(Access::local_tag_def_reload_read, frame.current_esp() + 0x14u);
            }
        }
    }

    // Kind-3 (moving dangerous object) evaluation path.
    const std::uint32_t held_h = memory.load32(Access::actor_held_obj_read,
        actor + offsetof(ActorPropEvalFields, held_object_handle));
    if (!frame.compare_invalid(held_h, invalid_handle)) {
        const std::uint32_t held_slot_off = frame.compute_held_slot_offset(held_h, datum_index_mask);
        const std::uint32_t obj_table2 = memory.load32(Access::objects_table_held_read, objects_table_ptr_global);
        const std::uint32_t obj_data2 = memory.load32(Access::objects_data_held_read,
            obj_table2 + offsetof(DatumTableHeader, data_base));
        const std::uint32_t held_obj = memory.load32(Access::held_obj_ptr_read,
            obj_data2 + held_slot_off + offsetof(ObjectHeaderEntry, object_ptr));
        const std::uint32_t held_tag_datum = memory.load32(Access::held_tag_datum_read,
            held_obj + offsetof(TargetObjectRecord, tag_datum));
        const std::uint32_t held_tag_off = frame.scale_held_tag_index(held_tag_datum, datum_index_mask);
        const std::uint32_t held_tag_def = memory.load32(Access::held_tag_def_read,
            tag_instances + held_tag_off + offsetof(TagInstanceEntry, definition_ptr));
        const std::uint32_t held_danger = memory.load16(Access::held_danger_read,
            held_tag_def + offsetof(ObjectTagDef, danger_level));
        const std::uint32_t target_danger = memory.load16(Access::target_danger_read,
            target_tag_def + offsetof(ObjectTagDef, danger_level));
        if (!frame.compare_held_danger_lt(held_danger, target_danger)) {
            (void)memory.load8(Access::local_result_final_read, frame.current_esp() + 0x13u);
            frame.finish_common();
            return Outcome::rejected_kind3;
        }
    }

    const std::uint32_t tag_flags = memory.load32(Access::target_flags_read,
        target_tag_def + offsetof(ObjectTagDef, object_flags));
    if (!frame.test_bit7(tag_flags)) {
        (void)memory.load8(Access::local_result_final_read, frame.current_esp() + 0x13u);
        frame.finish_common();
        return Outcome::rejected_kind3;
    }

    (void)memory.load32(Access::target_vel_x_read, target_obj + offsetof(TargetObjectRecord, vel_x_bits));
    (void)memory.load32(Access::target_vel_y_read, target_obj + offsetof(TargetObjectRecord, vel_y_bits));
    (void)memory.load32(Access::target_vel_z_read, target_obj + offsetof(TargetObjectRecord, vel_z_bits));
    const std::uint32_t min_speed_sq = memory.load32(Access::min_speed_sq_read, min_speed_sq_global);
    if (!frame.compute_speed_sq_and_compare_gt(min_speed_sq)) {
        (void)memory.load8(Access::local_result_final_read, frame.current_esp() + 0x13u);
        frame.finish_common();
        return Outcome::rejected_kind3;
    }

    (void)memory.load32(Access::target_radius_read, target_tag_def + offsetof(ObjectTagDef, bounding_radius_bits));
    const std::uint32_t extra_rad = memory.load32(Access::extra_radius_read, extra_radius_global);
    frame.add_extra_radius(extra_rad);
    const std::uint32_t ref_dist = memory.load32(Access::prop_ref_dist_kind3_read,
        prop_ref + offsetof(PropRefRecord, distance_bits));
    if (!frame.compare_xmm0_gt(ref_dist)) {
        (void)memory.load8(Access::local_result_final_read, frame.current_esp() + 0x13u);
        frame.finish_common();
        return Outcome::rejected_kind3;
    }

    const std::uint32_t cur_kind3 = memory.load16(Access::actor_kind_kind3_read,
        actor + offsetof(ActorPropEvalFields, prop_kind));
    const std::uint32_t prop_block_addr = actor + offsetof(ActorPropEvalFields, prop_kind);
    bool adopt_kind3 = frame.compare_kind3_and_set_edx(cur_kind3, prop_block_addr);
    if (!adopt_kind3 && frame.last_flags_equal()) {
        const std::uint32_t cur_obj3 = memory.load32(Access::actor_prop_obj_kind3_read,
            actor + offsetof(ActorPropEvalFields, prop_object_handle));
        const std::uint32_t ref_tgt3 = memory.load32(Access::prop_ref_target_kind3_cmp_read,
            prop_ref + offsetof(PropRefRecord, target_object_handle));
        if (!frame.compare_equal(cur_obj3, ref_tgt3)) {
            (void)memory.load32(Access::actor_cur_dist_kind3_read,
                actor + offsetof(ActorPropEvalFields, current_distance_bits));
            const std::uint32_t ref_dist3 = memory.load32(Access::prop_ref_dist_kind3_cur_read,
                prop_ref + offsetof(PropRefRecord, distance_bits));
            adopt_kind3 = frame.compare_xmm0_gt(ref_dist3);
        }
    }
    if (!adopt_kind3) {
        (void)memory.load8(Access::local_result_final_read, frame.current_esp() + 0x13u);
        frame.finish_common();
        return Outcome::rejected_kind3;
    }

    frame.zero_actor_prop_block_kind3(prop_block_dwords);
    const std::uint32_t tag_def3 = memory.load32(Access::local_tag_def_kind3_read, frame.current_esp() + 0x14u);
    const std::uint32_t ref_h3 = memory.load32(Access::arg_prop_ref_kind3_read, frame.current_esp() + 0x20u);
    memory.store16(Access::actor_kind3_write, prop_block_addr, 3u);
    const std::uint32_t tgt_obj_h3 = memory.load32(Access::prop_ref_target_kind3_read,
        prop_ref + offsetof(PropRefRecord, target_object_handle));
    memory.store32(Access::actor_obj_kind3_write,
        actor + offsetof(ActorPropEvalFields, prop_object_handle), tgt_obj_h3);
    const std::uint32_t parent_h3 = memory.load32(Access::target_parent_kind3_read,
        target_obj + offsetof(TargetObjectRecord, parent_object_handle));
    memory.store32(Access::actor_parent_kind3_write,
        actor + offsetof(ActorPropEvalFields, prop_parent_handle), parent_h3);
    const std::uint32_t radius3 = memory.load32(Access::target_radius_kind3_read,
        tag_def3 + offsetof(ObjectTagDef, bounding_radius_bits));
    const bool parent_invalid = frame.copy_parent_and_compare_invalid(parent_h3, invalid_handle);
    memory.store32(Access::actor_radius_kind3_write,
        actor + offsetof(ActorPropEvalFields, prop_radius_bits), radius3);
    memory.store16(Access::actor_substate_kind3_clear,
        actor + offsetof(ActorPropEvalFields, prop_substate), 0u);
    memory.store32(Access::actor_ref_kind3_write,
        actor + offsetof(ActorPropEvalFields, active_prop_ref), ref_h3);

    Outcome outcome = Outcome::adopted_kind3_unparented;
    if (!parent_invalid) {
        const std::uint32_t parent_slot_off = frame.compute_parent_slot_offset(datum_index_mask);
        const std::uint32_t obj_table3 = memory.load32(Access::objects_table_parent_read, objects_table_ptr_global);
        const std::uint32_t obj_data3 = memory.load32(Access::objects_data_parent_read,
            obj_table3 + offsetof(DatumTableHeader, data_base));
        const std::uint32_t parent_obj = memory.load32(Access::parent_obj_ptr_read,
            obj_data3 + parent_slot_off + offsetof(ObjectHeaderEntry, object_ptr));
        (void)memory.load16(Access::parent_team_read, parent_obj + offsetof(TargetObjectRecord, team_index));
        (void)memory.load16(Access::actor_team_read, actor + offsetof(ActorPropEvalFields, team_index));
        frame.call_team_hostile(team_hostile_target);
        if (frame.test_al_zero()) {
            memory.store16(Access::actor_substate_hostile_write,
                actor + offsetof(ActorPropEvalFields, prop_substate), 1u);
            outcome = Outcome::adopted_kind3_parented_hostile;
        } else {
            outcome = Outcome::adopted_kind3_parented_friendly;
        }
    }

    (void)memory.load32(Access::arg_actor_kind3_read, frame.current_esp() + 0x1cu);
    frame.call_consider_activate_kind3();
    memory.store8(Access::local_result_kind3_set, frame.current_esp() + 0x13u, 1u);
    (void)memory.load8(Access::local_result_final_read, frame.current_esp() + 0x13u);
    frame.finish_common();
    return outcome;
}

} // namespace ai_actor_evaluate_object_prop
} // namespace halo2::native_ai_actor_evaluate_object_prop
