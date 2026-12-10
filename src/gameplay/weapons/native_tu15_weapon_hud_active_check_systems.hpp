#pragma once
// Native TU1.5 object HUD/damage-section active check, entered at 10B3D0
// (source_weapon_hud and source_sandbox_special units): looks up the object
// handle at [EDI+0] via BCDF0 (object_try_and_get_and_verify_type), tests
// whether both vitality floats (+0xF0 and +0xE8) are strictly positive, tests
// object-type bit 0 and object definition flags (+0x240 bits 1/2), and checks
// the optional model tag (+0x38) entry at [EDI+4] (stride 0x1C, flags +0x14
// bits 1 and 4) to return a boolean in AL.
//
//   weapon_hud_active_check::evaluate   10B3D0(EDI = query_pair) -> AL
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_weapon_hud_active_check {
using native_object_update::at;

inline constexpr std::uint32_t stack_frame_bytes = 0x8u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t object_lookup_target = 0xbcdf0u;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t tag_instance_stride = 0x10u;
inline constexpr std::uint32_t tag_instance_def_offset = 0x8u;
inline constexpr std::uint32_t model_entry_stride = 0x1cu;

inline constexpr std::uint32_t obj_flag_require_vitality = 0x2u;
inline constexpr std::uint32_t obj_flag_always_active = 0x4u;
inline constexpr std::uint32_t entry_flag_require_vitality = 0x2u;
inline constexpr std::uint32_t entry_flag_always_active = 0x10u;

struct QueryPairLayout {
    std::uint32_t object_handle;
    std::uint32_t section_index;
};
static_assert(offsetof(QueryPairLayout, object_handle) == 0x0u);
static_assert(offsetof(QueryPairLayout, section_index) == 0x4u);

struct ObjectInstanceLayout {
    std::uint32_t definition_datum;
    std::uint8_t pad0[0xa6u];
    std::uint8_t object_type;
    std::uint8_t pad1[0x3du];
    std::uint32_t primary_vitality;
    std::uint32_t pad2;
    std::uint32_t secondary_vitality;
};
static_assert(offsetof(ObjectInstanceLayout, definition_datum) == 0x0u);
static_assert(offsetof(ObjectInstanceLayout, object_type) == 0xaau);
static_assert(offsetof(ObjectInstanceLayout, primary_vitality) == 0xe8u);
static_assert(offsetof(ObjectInstanceLayout, secondary_vitality) == 0xf0u);

struct ObjectDefinitionLayout {
    std::uint8_t pad0[0x38u];
    std::uint32_t model_datum;
    std::uint8_t pad1[0x204u];
    std::uint32_t hud_flags;
};
static_assert(offsetof(ObjectDefinitionLayout, model_datum) == 0x38u);
static_assert(offsetof(ObjectDefinitionLayout, hud_flags) == 0x240u);

struct ModelDefinitionLayout {
    std::uint8_t pad0[0x68u];
    std::uint32_t entry_count;
    std::uint32_t entry_data;
};
static_assert(offsetof(ModelDefinitionLayout, entry_count) == 0x68u);
static_assert(offsetof(ModelDefinitionLayout, entry_data) == 0x6cu);

struct ModelEntryLayout {
    std::uint8_t pad0[0x14u];
    std::uint32_t flags;
};
static_assert(offsetof(ModelEntryLayout, flags) == 0x14u);

namespace weapon_hud_active_check {
enum class Access {
    query_handle,
    local_result_init,
    secondary_vitality,
    primary_vitality,
    object_def_datum,
    tag_instances_ptr,
    object_def_ptr,
    shift_seed_store,
    object_type,
    shift_seed_load,
    object_hud_flags,
    local_result_set,
    model_datum,
    query_section_index,
    model_def_ptr,
    model_entry_count,
    model_entry_data,
    model_entry_flags,
    local_result_load,
};

enum class Branch : unsigned {
    invalid_handle,
    null_object,
    vitality_secondary_le0,
    vitality_primary_le0,
    vitality_both_pos,
    type_bit_skipped,
    obj_flag_vitality_hit,
    obj_flag_always_hit,
    obj_flag_miss,
    model_none,
    section_none,
    section_oob,
    entry_vitality_hit,
    entry_always_hit,
    entry_miss,
    branch_count,
};

template<class Memory, class Frame>
void evaluate(Memory &memory, Frame &frame, std::uint32_t query_ptr) {
    using enum Access;
    frame.enter_frame();
    const std::uint32_t handle = memory.load32(query_handle, at(query_ptr, offsetof(QueryPairLayout, object_handle)));
    frame.init_bl_and_test_handle(handle);
    memory.store8(local_result_init, frame.local_result_addr_before_esi(), 0u);
    if (handle == invalid_datum) {
        frame.mark(Branch::invalid_handle);
        frame.finish_early();
        return;
    }

    const std::uint32_t object_ptr = frame.lookup_object();
    if (object_ptr == 0u) {
        frame.mark(Branch::null_object);
        frame.finish_early();
        return;
    }

    (void)memory.load32(secondary_vitality, at(object_ptr, offsetof(ObjectInstanceLayout, secondary_vitality)));
    if (!frame.vitality_gt_zero()) {
        frame.mark(Branch::vitality_secondary_le0);
        frame.set_vitality_false();
    } else {
        (void)memory.load32(primary_vitality, at(object_ptr, offsetof(ObjectInstanceLayout, primary_vitality)));
        if (!frame.vitality_gt_zero()) {
            frame.mark(Branch::vitality_primary_le0);
            frame.set_vitality_false();
        } else {
            frame.mark(Branch::vitality_both_pos);
            frame.set_vitality_true();
        }
    }

    const std::uint32_t def_datum = memory.load32(object_def_datum, at(object_ptr, offsetof(ObjectInstanceLayout, definition_datum)));
    const std::uint32_t def_offset = (def_datum & 0xffffu) << 4u;
    frame.prepare_tag_lookup();
    const std::uint32_t instances = memory.load32(tag_instances_ptr, tag_instances_global);
    const std::uint32_t obj_def = memory.load32(object_def_ptr, instances + def_offset + tag_instance_def_offset);

    frame.set_shift_seed();
    memory.store32(shift_seed_store, frame.shift_seed_addr(), 1u);
    const std::uint32_t obj_type = memory.load8(object_type, at(object_ptr, offsetof(ObjectInstanceLayout, object_type)));
    const std::uint32_t seed = memory.load32(shift_seed_load, frame.shift_seed_addr());
    if (frame.test_type_bit0(seed, obj_type)) {
        const std::uint32_t flags = memory.load32(object_hud_flags, at(obj_def, offsetof(ObjectDefinitionLayout, hud_flags)));
        if (frame.test_flags_byte(flags, obj_flag_require_vitality) && frame.test_vitality_flag()) {
            frame.mark(Branch::obj_flag_vitality_hit);
            memory.store8(local_result_set, frame.local_result_addr_after_esi(), 1u);
        } else if (frame.test_flags_byte(flags, obj_flag_always_active)) {
            frame.mark(Branch::obj_flag_always_hit);
            memory.store8(local_result_set, frame.local_result_addr_after_esi(), 1u);
        } else {
            frame.mark(Branch::obj_flag_miss);
        }
    } else {
        frame.mark(Branch::type_bit_skipped);
    }

    const std::uint32_t model_tag = memory.load32(model_datum, at(obj_def, offsetof(ObjectDefinitionLayout, model_datum)));
    if (model_tag == invalid_datum) {
        frame.mark(Branch::model_none);
        (void)memory.load8(local_result_load, frame.local_result_addr_after_esi());
        frame.finish_from_local();
        return;
    }

    const std::uint32_t section_idx = memory.load32(query_section_index, at(query_ptr, offsetof(QueryPairLayout, section_index)));
    if (section_idx == invalid_datum) {
        frame.mark(Branch::section_none);
        (void)memory.load8(local_result_load, frame.local_result_addr_after_esi());
        frame.finish_from_local();
        return;
    }

    const std::uint32_t model_offset = (model_tag & 0xffffu) << 4u;
    const std::uint32_t model_def = memory.load32(model_def_ptr, instances + model_offset + tag_instance_def_offset);
    (void)memory.load32(model_entry_count, at(model_def, offsetof(ModelDefinitionLayout, entry_count)));
    if (!frame.section_in_bounds()) {
        frame.mark(Branch::section_oob);
        (void)memory.load8(local_result_load, frame.local_result_addr_after_esi());
        frame.finish_from_local();
        return;
    }

    const std::uint32_t entry_data = memory.load32(model_entry_data, at(model_def, offsetof(ModelDefinitionLayout, entry_data)));
    const std::uint32_t entry_addr = frame.compute_entry_addr(section_idx, entry_data);
    const std::uint32_t entry_flags = memory.load32(model_entry_flags, at(entry_addr, offsetof(ModelEntryLayout, flags)));
    if (frame.test_flags_byte(entry_flags, entry_flag_require_vitality) && frame.test_vitality_flag()) {
        frame.mark(Branch::entry_vitality_hit);
        frame.finish_true();
        return;
    }
    if (frame.test_flags_byte(entry_flags, entry_flag_always_active)) {
        frame.mark(Branch::entry_always_hit);
        frame.finish_true();
        return;
    }
    frame.mark(Branch::entry_miss);
    (void)memory.load8(local_result_load, frame.local_result_addr_after_esi());
    frame.finish_from_local();
}
} // namespace weapon_hud_active_check
} // namespace halo2::native_weapon_hud_active_check
