#pragma once
// Native TU1.5 shadow instanced geometry submission (136030).
// Pure systems logic: walks the active instanced-geometry list for a shadow
// context, queries per-object draw flags (135E00), computes view-plane distance
// and projected screen-size fade (32CC0C), submits visible instances (2CBD0),
// and marks fully faded entries in the visibility flags table.
#include <cstddef>
#include <cstdint>

namespace halo2::native_shadow_instanced_geometry_submit {

inline constexpr std::uint32_t structure_bsp_global = 0x4ecc18u;
inline constexpr std::uint32_t view_plane_nx = 0x4c6640u;
inline constexpr std::uint32_t view_plane_ny = 0x4c664cu;
inline constexpr std::uint32_t view_plane_nz = 0x4c6658u;
inline constexpr std::uint32_t view_plane_d = 0x4c6664u;
inline constexpr std::uint32_t fov_scale_global = 0x4c66f0u;
inline constexpr std::uint32_t min_distance_const = 0x46a178u;
inline constexpr std::uint32_t small_radius_thresh_const = 0x46a218u;
inline constexpr std::uint32_t screen_scale_const = 0x46a11cu;
inline constexpr std::uint32_t small_radius_scale_const = 0x46a364u;
inline constexpr std::uint32_t fade_min_pixels_const = 0x46a638u;
inline constexpr std::uint32_t fade_inv_range_const = 0x449ea4u;
inline constexpr std::uint32_t one_const = 0x46a0d0u;
inline constexpr std::uint32_t byte_scale_const = 0x46a148u;

inline constexpr std::uint32_t frame_size = 0x1cu;
inline constexpr std::uint32_t instanced_geo_stride = 0x58u;
inline constexpr std::uint8_t list_flag_high_bit = 0x08u;
inline constexpr std::uint32_t draw_flag_fallback = 0x40u;
inline constexpr std::uint32_t draw_flag_flagged = 0x01u;
inline constexpr std::uint32_t submit_flag_bits = 0x1008u;
inline constexpr std::uint8_t faded_skip_bit = 0x01u;

struct ShadowContext {
    std::byte pad0[0x18];
    std::uint32_t instanced_list;
};
static_assert(offsetof(ShadowContext, instanced_list) == 0x18u);

struct InstancedList {
    std::byte pad0[0x04];
    std::int16_t count;
    std::byte pad6[0x02];
    std::uint32_t flags_table;
    std::uint32_t geo_indices;
    std::byte pad10[0x04];
    std::uint32_t extra_table;
};
static_assert(offsetof(InstancedList, count) == 0x04u);
static_assert(offsetof(InstancedList, flags_table) == 0x08u);
static_assert(offsetof(InstancedList, geo_indices) == 0x0cu);
static_assert(offsetof(InstancedList, extra_table) == 0x14u);

struct StructureBsp {
    std::byte pad0[0x144];
    std::uint32_t instanced_geometries;
};
static_assert(offsetof(StructureBsp, instanced_geometries) == 0x144u);

struct InstancedGeometry {
    std::byte pad0[0x3c];
    std::uint32_t center_x;
    std::uint32_t center_y;
    std::uint32_t center_z;
    std::uint32_t bounding_radius;
    std::byte pad4c[0x0c];
};
static_assert(offsetof(InstancedGeometry, center_x) == 0x3cu);
static_assert(offsetof(InstancedGeometry, center_y) == 0x40u);
static_assert(offsetof(InstancedGeometry, center_z) == 0x44u);
static_assert(offsetof(InstancedGeometry, bounding_radius) == 0x48u);
static_assert(sizeof(InstancedGeometry) == instanced_geo_stride);

enum class Access : unsigned {
    bsp_ptr_init,
    ctx_arg_init,
    bsp_local_store,
    list_ptr_init,
    list_count_init,
    index_init_store,
    ctx_arg_loop,
    list_ptr_loop,
    index_loop_load,
    geo_indices_ptr,
    geo_index_entry,
    flags_table_ptr_pre,
    geo_index_local_store,
    bsp_local_load,
    inst_geos_ptr,
    flags_word_pre,
    center_y_load,
    plane_ny_load,
    center_z_load,
    plane_nz_load,
    center_x_load,
    plane_nx_load,
    plane_d_load,
    min_dist_load,
    ctx_arg_size,
    list_ptr_size,
    radius_size_load,
    extra_table_ptr,
    extra_entry_load,
    fov_scale_load,
    small_thresh_load,
    radius_thresh_load,
    screen_scale_load,
    screen_size_store,
    extra_local_store,
    small_scale_load,
    screen_size_scaled_store,
    fade_min_load,
    fade_inv_range_load,
    fade_zero_store,
    fade_one_const_load,
    fade_one_store,
    fade_clamped_store,
    fade_fld_load,
    byte_scale_fmul_load,
    ctx_arg_flag,
    list_ptr_flag,
    flags_table_ptr_flag,
    flags_high_byte_test,
    fade_byte_store,
    submit_radius_load,
    submit_screen_size_load,
    submit_fade_dword_load,
    submit_extra_dword_load,
    submit_geo_idx_load,
    ctx_arg_skip,
    list_ptr_skip,
    flags_table_ptr_skip,
    flags_low_read,
    flags_low_write,
    ctx_arg_next,
    list_ptr_next,
    index_next_load,
    list_count_next,
    index_next_store,
    count,
};

template<class Memory, class Frame>
void submit_instanced_geometry(Memory &memory, Frame &frame) {
    using enum Access;
    frame.open_frame();
    const std::uint32_t bsp = memory.load32(bsp_ptr_init, structure_bsp_global);
    std::uint32_t ctx = memory.load32(ctx_arg_init, frame.local(0x20u));
    memory.store32(bsp_local_store, frame.local(0x0cu), bsp);
    const std::uint32_t init_list = memory.load32(list_ptr_init, ctx + offsetof(ShadowContext, instanced_list));
    const std::uint32_t init_count = memory.load16(list_count_init, init_list + offsetof(InstancedList, count));
    frame.compare_initial_count(init_count);
    memory.store32(index_init_store, frame.local(0x04u), 0u);
    if (!frame.has_entries()) {
        frame.finish_early();
        return;
    }

    frame.save_callee_regs();
    bool first_iteration = true;
    for (;;) {
        if (!first_iteration) {
            ctx = memory.load32(ctx_arg_loop, frame.local(0x30u));
        }
        first_iteration = false;

        const std::uint32_t list = memory.load32(list_ptr_loop, ctx + offsetof(ShadowContext, instanced_list));
        const std::uint32_t idx_sext = frame.sextend_loop_index(memory.load16(index_loop_load, frame.local(0x14u)));
        const std::uint32_t geo_indices = memory.load32(geo_indices_ptr, list + offsetof(InstancedList, geo_indices));
        const std::uint32_t geo_idx = frame.load_geo_index(
            memory.load16(geo_index_entry, geo_indices + idx_sext * 4u));
        const std::uint32_t flags_tbl = memory.load32(flags_table_ptr_pre, list + offsetof(InstancedList, flags_table));
        const std::uint32_t scaled_geo = frame.scale_geo_offset(geo_idx);
        memory.store32(geo_index_local_store, frame.local(0x28u), geo_idx);
        const std::uint32_t bsp_cur = memory.load32(bsp_local_load, frame.local(0x1cu));
        const std::uint32_t inst_geos = memory.load32(inst_geos_ptr, bsp_cur + offsetof(StructureBsp, instanced_geometries));
        (void)memory.load16(flags_word_pre, flags_tbl + idx_sext * 2u);
        const std::uint32_t inst_geo = frame.push_ctx_and_add_geo_base(ctx, scaled_geo, inst_geos);
        frame.call_draw_flags();

        (void)memory.load32(center_y_load, inst_geo + offsetof(InstancedGeometry, center_y));
        frame.mul_xmm1(memory.load32(plane_ny_load, view_plane_ny));
        (void)memory.load32(center_z_load, inst_geo + offsetof(InstancedGeometry, center_z));
        frame.mul_xmm0(memory.load32(plane_nz_load, view_plane_nz));
        const std::uint32_t center_ptr = frame.zero_xmm2_and_add_yz(inst_geo + offsetof(InstancedGeometry, center_x));
        (void)memory.load32(center_x_load, center_ptr);
        frame.mul_xmm0(memory.load32(plane_nx_load, view_plane_nx));
        frame.add_plane_x_and_d(memory.load32(plane_d_load, view_plane_d));
        frame.abs_dist_and_save_flags();

        (void)memory.load32(min_dist_load, min_distance_const);
        frame.clamp_min_dist();

        const std::uint32_t ctx_size = memory.load32(ctx_arg_size, frame.local(0x30u));
        const std::uint32_t list_size = memory.load32(list_ptr_size, ctx_size + offsetof(ShadowContext, instanced_list));
        (void)memory.load32(radius_size_load, inst_geo + offsetof(InstancedGeometry, bounding_radius));
        const std::uint32_t extra_tbl = memory.load32(extra_table_ptr, list_size + offsetof(InstancedList, extra_table));
        const std::uint32_t extra_val = memory.load16(extra_entry_load, extra_tbl + idx_sext * 2u);
        frame.div_radius_by_dist();
        frame.mul_xmm0(memory.load32(fov_scale_load, fov_scale_global));
        (void)memory.load32(small_thresh_load, small_radius_thresh_const);
        frame.compare_small_radius(memory.load32(radius_thresh_load, inst_geo + offsetof(InstancedGeometry, bounding_radius)));
        const std::uint32_t screen_size = frame.mul_xmm0(memory.load32(screen_scale_load, screen_scale_const));
        memory.store32(screen_size_store, frame.local(0x18u), screen_size);
        memory.store16(extra_local_store, frame.local(0x24u), extra_val);
        if (frame.is_small_radius()) {
            const std::uint32_t scaled_size = frame.mul_xmm0(memory.load32(small_scale_load, small_radius_scale_const));
            memory.store32(screen_size_scaled_store, frame.local(0x18u), scaled_size);
        }

        frame.sub_xmm0(memory.load32(fade_min_load, fade_min_pixels_const));
        frame.mul_xmm0(memory.load32(fade_inv_range_load, fade_inv_range_const));
        if (frame.fade_below_zero()) {
            memory.store32(fade_zero_store, frame.local(0x10u), frame.xmm_bits(2u));
        } else {
            (void)memory.load32(fade_one_const_load, one_const);
            frame.compare_fade_one();
            memory.store32(fade_one_store, frame.local(0x10u), frame.xmm_bits(1u));
            if (frame.fade_le_one()) {
                memory.store32(fade_clamped_store, frame.local(0x10u), frame.xmm_bits(0u));
            }
        }

        frame.x87_push_f32(memory.load32(fade_fld_load, frame.local(0x10u)));
        frame.x87_mul_f32(memory.load32(byte_scale_fmul_load, byte_scale_const));
        frame.call_ftol2();

        const std::uint32_t ctx_flag = memory.load32(ctx_arg_flag, frame.local(0x30u));
        const std::uint32_t list_flag = memory.load32(list_ptr_flag, ctx_flag + offsetof(ShadowContext, instanced_list));
        const std::uint32_t flags_tbl_cur = memory.load32(
            flags_table_ptr_flag, list_flag + offsetof(InstancedList, flags_table));
        const std::uint32_t high_flag = memory.load8(flags_high_byte_test, flags_tbl_cur + idx_sext * 2u + 1u);
        frame.test_high_flag(high_flag);
        memory.store8(fade_byte_store, frame.local(0x20u), frame.fade_byte_al());
        frame.apply_high_flag_to_draw_flags();

        if (frame.fade_byte_nonzero()) {
            const std::uint32_t rad_bits = memory.load32(
                submit_radius_load, inst_geo + offsetof(InstancedGeometry, bounding_radius));
            frame.push_submit_prefix(rad_bits, center_ptr);
            const std::uint32_t sz_bits = memory.load32(submit_screen_size_load, frame.local(0x24u));
            frame.push_submit_zeros_1();
            const std::uint32_t fade_dw = memory.load32(submit_fade_dword_load, frame.local(0x34u));
            frame.push_submit_zero_2();
            const std::uint32_t extra_dw = memory.load32(submit_extra_dword_load, frame.local(0x3cu));
            frame.push_submit_mid(sz_bits);
            (void)memory.load32(submit_geo_idx_load, frame.local(0x58u));
            frame.push_submit_tail_and_call(inst_geo, fade_dw, extra_dw);
        } else {
            const std::uint32_t ctx_skip = memory.load32(ctx_arg_skip, frame.local(0x30u));
            const std::uint32_t list_skip = memory.load32(
                list_ptr_skip, ctx_skip + offsetof(ShadowContext, instanced_list));
            const std::uint32_t flags_tbl_skip = memory.load32(
                flags_table_ptr_skip, list_skip + offsetof(InstancedList, flags_table));
            const std::uint32_t entry_addr = flags_tbl_skip + idx_sext * 2u;
            const std::uint32_t cur_low = memory.load8(flags_low_read, entry_addr);
            memory.store8(flags_low_write, entry_addr, frame.set_faded_skip_bit(cur_low));
            frame.set_ebx_skip_addr(entry_addr);
        }

        const std::uint32_t ctx_next = memory.load32(ctx_arg_next, frame.local(0x30u));
        const std::uint32_t list_next = memory.load32(list_ptr_next, ctx_next + offsetof(ShadowContext, instanced_list));
        const std::uint32_t cur_i = memory.load32(index_next_load, frame.local(0x14u));
        const std::uint32_t count_next = memory.load16(list_count_next, list_next + offsetof(InstancedList, count));
        const std::uint32_t next_i = frame.increment_and_compare(cur_i, count_next);
        memory.store32(index_next_store, frame.local(0x14u), next_i);
        if (!frame.loop_continues()) break;
    }

    frame.finish_loop();
}

} // namespace halo2::native_shadow_instanced_geometry_submit
