#pragma once
// Pure native domain logic for resolving an effect event location basis transform (17BA50).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_resolve_event_location_basis {

inline constexpr std::uint32_t kFrameSize = 0x40u;
inline constexpr std::uint32_t kObjectsTablePtrAddr = 0x4ecbd0u;
inline constexpr std::uint32_t kOriginVec3PtrAddr = 0x474ce8u;
inline constexpr std::uint32_t kInvalidNodeIndex = 0xffffu;
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;
inline constexpr std::uint32_t kQueryNodeBasisTarget = 0x17ddc0u;
inline constexpr std::uint32_t kComposeBasisTarget = 0x145560u;
inline constexpr std::uint32_t kNeedsOriginAdjustTarget = 0x3eb10u;
inline constexpr std::uint32_t kTranslateBasisTarget = 0x3ebc0u;

struct EventLocation {
    std::uint16_t pad_00;
    std::uint16_t node_index;
    std::uint32_t pad_04;
    std::uint32_t basis_start;
};
static_assert(offsetof(EventLocation, node_index) == 0x2u);
static_assert(offsetof(EventLocation, basis_start) == 0x8u);

struct EffectDatum {
    std::uint8_t pad_00[0x20u];
    std::int16_t adjust_flag_word;
    std::uint8_t pad_22[0x26u];
    std::uint32_t object_handle;
};
static_assert(offsetof(EffectDatum, adjust_flag_word) == 0x20u);
static_assert(offsetof(EffectDatum, object_handle) == 0x48u);

struct ObjectsTable {
    std::uint8_t pad_00[0x44u];
    std::uint32_t data_ptr;
};
static_assert(offsetof(ObjectsTable, data_ptr) == 0x44u);

struct ObjectEntry {
    std::uint32_t pad_00[2];
    std::uint32_t object_ptr;
};
static_assert(offsetof(ObjectEntry, object_ptr) == 0x8u);
static_assert(sizeof(ObjectEntry) == 0xcu);

struct ObjectDatum {
    std::uint8_t pad_00[0x64u];
    std::uint32_t pos_x;
    std::uint32_t pos_y;
    std::uint32_t pos_z;
};
static_assert(offsetof(ObjectDatum, pos_x) == 0x64u);

namespace effect_particle_frame_resolve_event_location_basis {

enum class Access : unsigned {
    node_index_r,
    effect_object_handle_r,
    flag_arg_r,
    effect_adjust_word_r,
    effect_object_handle_again_r,
    objects_table_r,
    objects_data_r,
    origin_vec_ptr_r,
    origin_x_r,
    object_ptr_r,
    obj_pos_x_r,
    delta_x_w,
    origin_y_r,
    obj_pos_y_r,
    delta_y_w,
    origin_z_r,
    obj_pos_z_r,
    delta_z_w,
};

enum class Outcome : unsigned {
    no_node_index,
    no_object_handle,
    computed_no_adjust,
    computed_detached_object,
    computed_adjusted,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.clear_eax();
    const std::uint32_t loc = adapter.location_ptr();
    const std::uint16_t node_idx = memory.load16(Access::node_index_r, loc + offsetof(EventLocation, node_index));
    adapter.alloc_frame();
    if (adapter.is_invalid_node(node_idx)) {
        adapter.finish_fallback();
        return Outcome::no_node_index;
    }
    const std::uint32_t eff = adapter.effect_ptr();
    const std::uint32_t obj_h = memory.load32(Access::effect_object_handle_r, eff + offsetof(EffectDatum, object_handle));
    if (adapter.is_invalid_handle(obj_h)) {
        adapter.finish_fallback();
        return Outcome::no_object_handle;
    }
    adapter.push_node_index();
    memory.load8(Access::flag_arg_r, adapter.flag_arg_addr());
    adapter.call_query_and_compose();
    const std::uint32_t eff2 = adapter.effect_ptr();
    const auto location = memory.load16(Access::effect_adjust_word_r, eff2 + offsetof(EffectDatum, adjust_flag_word));
    if (!adapter.call_needs_adjust(location)) {
        adapter.finish_computed();
        return Outcome::computed_no_adjust;
    }
    const std::uint32_t obj_h2 = memory.load32(Access::effect_object_handle_again_r, adapter.effect_ptr() + offsetof(EffectDatum, object_handle));
    if (adapter.is_invalid_handle(obj_h2)) {
        adapter.finish_computed();
        return Outcome::computed_detached_object;
    }
    const std::uint32_t tbl = memory.load32(Access::objects_table_r, kObjectsTablePtrAddr);
    const std::uint32_t data = memory.load32(Access::objects_data_r, tbl + offsetof(ObjectsTable, data_ptr));
    const std::uint32_t origin_ptr = memory.load32(Access::origin_vec_ptr_r, kOriginVec3PtrAddr);
    const std::uint32_t ox = memory.load32(Access::origin_x_r, origin_ptr + 0x0u);
    adapter.sse_load_origin(ox);
    const std::uint32_t entry_off = adapter.compute_object_entry_offset(obj_h2);
    const std::uint32_t obj_ptr = memory.load32(Access::object_ptr_r, data + entry_off + offsetof(ObjectEntry, object_ptr));
    const std::uint32_t px = memory.load32(Access::obj_pos_x_r, obj_ptr + offsetof(ObjectDatum, pos_x));
    const std::uint32_t dx_bits = adapter.sse_sub_obj_x_and_advance(px);
    memory.store32(Access::delta_x_w, adapter.current_esp() + 0x0u, dx_bits);
    const std::uint32_t oy = memory.load32(Access::origin_y_r, origin_ptr + 0x4u);
    adapter.sse_load_origin(oy);
    const std::uint32_t obj_pos_ptr = adapter.obj_pos_ptr();
    const std::uint32_t py = memory.load32(Access::obj_pos_y_r, obj_pos_ptr + 0x4u);
    const std::uint32_t dy_bits = adapter.sse_sub_obj_y_and_push_one(py);
    memory.store32(Access::delta_y_w, adapter.current_esp() + 0x8u, dy_bits);
    const std::uint32_t oz = memory.load32(Access::origin_z_r, origin_ptr + 0x8u);
    adapter.sse_load_origin(oz);
    const std::uint32_t pz = memory.load32(Access::obj_pos_z_r, obj_pos_ptr + 0x8u);
    const std::uint32_t dz_bits = adapter.sse_sub_obj_z_and_push_args(pz);
    memory.store32(Access::delta_z_w, adapter.current_esp() + 0x18u, dz_bits);
    adapter.call_translate_basis();
    adapter.finish_computed();
    return Outcome::computed_adjusted;
}

} // namespace effect_particle_frame_resolve_event_location_basis
} // namespace halo2::native_effect_particle_frame_resolve_event_location_basis
