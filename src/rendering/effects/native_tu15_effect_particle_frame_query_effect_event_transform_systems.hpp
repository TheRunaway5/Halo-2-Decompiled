#pragma once
// Pure native domain logic for querying an effect event position, direction, and scale (17E160).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_query_effect_event_transform {

inline constexpr std::uint32_t kFrameSize = 0x68u;
inline constexpr std::uint32_t kEffectsTablePtrAddr = 0x4f720cu;
inline constexpr std::uint32_t kTagInstancesPtrAddr = 0x4f0414u;
inline constexpr std::uint32_t kEffectDatumStride = 0x190u;
inline constexpr std::uint32_t kInvalidNodeIndex = 0xffffu;
inline constexpr std::uint32_t kLookupLocationTarget = 0x17dce0u;
inline constexpr std::uint32_t kQueryNodeTransformTarget = 0x17dd50u;
inline constexpr std::uint32_t kComposeBasisTarget = 0x145560u;

struct EffectTable {
    std::uint8_t pad_00[0x44u];
    std::uint32_t data_ptr;
};
static_assert(offsetof(EffectTable, data_ptr) == 0x44u);

struct EffectDatum {
    std::uint32_t pad_00;
    std::uint32_t tag_handle;
    std::uint8_t pad_08[0x64u];
    std::uint32_t scale;
    std::uint8_t pad_70[0xcu];
    std::uint32_t location_handles[1];
};
static_assert(offsetof(EffectDatum, tag_handle) == 0x4u);
static_assert(offsetof(EffectDatum, scale) == 0x6cu);
static_assert(offsetof(EffectDatum, location_handles) == 0x7cu);

struct TagInstance {
    std::uint32_t pad_00[2];
    std::uint32_t def_ptr;
    std::uint32_t pad_0c;
};
static_assert(offsetof(TagInstance, def_ptr) == 0x8u);
static_assert(sizeof(TagInstance) == 0x10u);

struct EffectTagDef {
    std::uint8_t pad_00[0x24u];
    std::int16_t location_slot_index;
};
static_assert(offsetof(EffectTagDef, location_slot_index) == 0x24u);

struct EventLocation {
    std::uint16_t pad_00;
    std::uint16_t node_index;
    std::uint32_t pad_04;
    std::uint32_t basis_start;
};
static_assert(offsetof(EventLocation, node_index) == 0x2u);
static_assert(offsetof(EventLocation, basis_start) == 0x8u);

struct BasisTransform {
    std::uint32_t scale;
    std::uint32_t dir_x;
    std::uint32_t dir_y;
    std::uint32_t dir_z;
    std::uint8_t pad_10[0x18u];
    std::uint32_t pos_x;
    std::uint32_t pos_y;
    std::uint32_t pos_z;
};
static_assert(offsetof(BasisTransform, dir_x) == 0x4u);
static_assert(offsetof(BasisTransform, pos_x) == 0x28u);

namespace effect_particle_frame_query_effect_event_transform {

enum class Access : unsigned {
    effects_table_r,
    out_dir_arg_r,
    effects_data_r,
    effect_tag_handle_r,
    tag_instances_r,
    tag_def_ptr_r,
    location_slot_idx_r,
    location_handle_r,
    location_handle_slot_w,
    node_index_r,
    pos_x_r,
    out_pos_x_w,
    pos_y_r,
    out_pos_y_w,
    pos_z_r,
    out_pos_z_w,
    dir_x_r,
    out_dir_x_w,
    dir_y_r,
    out_dir_y_w,
    dir_z_r,
    out_scale_arg_r,
    out_dir_z_w,
    effect_scale_r,
    out_scale_w,
};

enum class Outcome : unsigned {
    null_effect,
    no_location,
    static_location,
    node_location,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t tbl = memory.load32(Access::effects_table_r, kEffectsTablePtrAddr);
    const std::uint32_t eff_off = adapter.enter_and_scale_effect();
    memory.load32(Access::out_dir_arg_r, adapter.out_dir_arg_addr());
    adapter.push_esi();
    const std::uint32_t data = memory.load32(Access::effects_data_r, tbl + offsetof(EffectTable, data_ptr));
    const std::uint32_t eff = adapter.compute_effect_ptr(eff_off, data);
    if (eff == 0u) {
        adapter.finish_null_effect();
        return Outcome::null_effect;
    }

    const std::uint32_t tag_h = memory.load32(Access::effect_tag_handle_r, eff + offsetof(EffectDatum, tag_handle));
    const std::uint32_t tags = memory.load32(Access::tag_instances_r, kTagInstancesPtrAddr);
    const std::uint32_t tag_off = adapter.scale_tag_handle(tag_h);
    const std::uint32_t def = memory.load32(Access::tag_def_ptr_r, tags + tag_off + offsetof(TagInstance, def_ptr));
    const std::uint16_t slot_idx = memory.load16(Access::location_slot_idx_r, def + offsetof(EffectTagDef, location_slot_index));
    const std::uint32_t loc_h = memory.load32(Access::location_handle_r, eff + offsetof(EffectDatum, location_handles) + adapter.sx16_slot(slot_idx) * 4u);
    const std::uint32_t slot_addr = adapter.push_lookup_args();
    memory.store32(Access::location_handle_slot_w, slot_addr, loc_h);
    const std::uint32_t loc = adapter.call_lookup_location();
    if (loc == 0u) {
        adapter.finish_no_location();
        return Outcome::no_location;
    }

    adapter.clear_eax();
    const std::uint16_t node_idx = memory.load16(Access::node_index_r, loc + offsetof(EventLocation, node_index));
    std::uint32_t basis = 0u;
    const bool is_static = adapter.is_invalid_node(node_idx);
    if (is_static) {
        basis = adapter.select_static_basis(loc);
    } else {
        basis = adapter.call_node_and_compose(loc);
    }

    const std::uint32_t pos_src = adapter.select_basis_pos(basis);
    const std::uint32_t out_pos = adapter.out_pos_ptr();
    const std::uint32_t px = memory.load32(Access::pos_x_r, pos_src + 0x0u);
    memory.store32(Access::out_pos_x_w, out_pos + 0x0u, px);
    const std::uint32_t py = memory.load32(Access::pos_y_r, pos_src + 0x4u);
    memory.store32(Access::out_pos_y_w, out_pos + 0x4u, py);
    const std::uint32_t pz = memory.load32(Access::pos_z_r, pos_src + 0x8u);
    memory.store32(Access::out_pos_z_w, out_pos + 0x8u, pz);

    const std::uint32_t dir_src = adapter.advance_basis_dir(basis);
    const std::uint32_t out_dir = adapter.out_dir_ptr();
    const std::uint32_t dx = memory.load32(Access::dir_x_r, dir_src + 0x0u);
    memory.store32(Access::out_dir_x_w, out_dir + 0x0u, dx);
    const std::uint32_t dy = memory.load32(Access::dir_y_r, dir_src + 0x4u);
    memory.store32(Access::out_dir_y_w, out_dir + 0x4u, dy);
    const std::uint32_t dz = memory.load32(Access::dir_z_r, dir_src + 0x8u);
    const std::uint32_t out_scale_ptr = memory.load32(Access::out_scale_arg_r, adapter.out_scale_arg_addr());
    memory.store32(Access::out_dir_z_w, out_dir + 0x8u, dz);

    const std::uint32_t scale = memory.load32(Access::effect_scale_r, adapter.effect_ptr() + offsetof(EffectDatum, scale));
    adapter.pop_edi_esi();
    memory.store32(Access::out_scale_w, out_scale_ptr, scale);
    adapter.finish_found();
    return is_static ? Outcome::static_location : Outcome::node_location;
}

} // namespace effect_particle_frame_query_effect_event_transform
} // namespace halo2::native_effect_particle_frame_query_effect_event_transform
