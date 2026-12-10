#pragma once
// Native game logic for TU1.5 shadow cluster light submission (135EA0).
// Iterates visible clusters in the shadow cluster list, queries each cluster's
// visibility flags (135E00), computes its bounding sphere center and radius
// from the structure BSP cluster bounds, projects screen-space radius against
// the active view plane, and submits the cluster for rendering via 2CBD0.
#include <cstdint>

namespace halo2::native_shadow_cluster_light_submit {

namespace globals {
inline constexpr std::uint32_t float_half = 0x46a0ccu;
inline constexpr std::uint32_t pixel_scale = 0x46a11cu;
inline constexpr std::uint32_t min_distance = 0x46a178u;
inline constexpr std::uint32_t default_param_474ce8 = 0x474ce8u;
inline constexpr std::uint32_t view_plane_x = 0x4c6640u;
inline constexpr std::uint32_t view_plane_y = 0x4c664cu;
inline constexpr std::uint32_t view_plane_z = 0x4c6658u;
inline constexpr std::uint32_t view_plane_w = 0x4c6664u;
inline constexpr std::uint32_t fov_scale = 0x4c66f0u;
inline constexpr std::uint32_t structure_bsp = 0x4ecc18u;
} // namespace globals

inline constexpr std::uint32_t cluster_stride = 0xb0u;
inline constexpr std::uint32_t submit_flag_bit = 0x40u;

enum class Access : unsigned {
    list_ptr_init,
    list_count_init,
    indices_ptr,
    index_entry,
    cluster_ids_ptr,
    cluster_id,
    structure_bsp_ptr,
    float_half_load,
    bsp_clusters_base,
    bounds_min_x,
    bounds_max_x_add,
    bounds_min_y,
    bounds_min_z,
    bounds_max_z_add,
    bounds_max_y_add,
    bounds_max_y_sub,
    bounds_max_z_sub,
    bounds_max_x_sub,
    half_x_store,
    half_x_push,
    half_x_mul,
    half_y_store,
    half_y_push,
    half_y_mul,
    half_z_store,
    plane_z_load,
    cluster_byte_tag,
    half_z_push,
    half_z_mul,
    plane_x_load,
    plane_y_load,
    plane_w_load,
    radius_spill_store,
    min_distance_load,
    default_param_load,
    fov_scale_load,
    radius_reload,
    pixel_scale_load,
    screen_radius_store,
    list_ptr_next,
    list_count_next,
    count,
};

template<class Memory, class Frame>
void run(Memory &memory, Frame &frame) {
    using enum Access;

    frame.open_frame();

    std::uint32_t list = memory.load32(list_ptr_init, frame.context() + 0x0cu);
    frame.init_index();
    const std::uint32_t count0 = memory.load16(list_count_init, list + 0x04u);
    if (!frame.has_entries(count0)) {
        frame.finish_empty();
        return;
    }

    frame.save_ebp();

    for (;;) {
        const std::uint32_t indices = memory.load32(indices_ptr, list + 0x08u);
        const std::uint32_t i = frame.sign_extend_index_to_ebp();
        (void)memory.load16(index_entry, indices + i * 2u);
        frame.call_135e00();

        const std::uint32_t cluster_ids = memory.load32(cluster_ids_ptr, list + 0x0cu);
        const std::uint32_t cid = memory.load32(cluster_id, cluster_ids + i * 4u);
        const std::uint32_t bsp = memory.load32(structure_bsp_ptr, globals::structure_bsp);
        (void)frame.load_xmm(0, float_half_load, globals::float_half);

        const std::uint32_t cluster_off = frame.mul_cluster_stride(cid);
        const std::uint32_t clusters_base = memory.load32(bsp_clusters_base, bsp + 0xa0u);
        const std::uint32_t cluster = frame.add_ecx(cluster_off, clusters_base);
        const std::uint32_t cid16 = frame.sign_extend_cid_to_edx(cid);

        // Compute AABB center and half-extents of cluster->bounds (+0x54..+0x68).
        (void)frame.load_xmm(1, bounds_min_x, cluster + 0x54u);
        frame.add_xmm(1, memory.load32(bounds_max_x_add, cluster + 0x58u));
        (void)frame.load_xmm(2, bounds_min_y, cluster + 0x5cu);
        (void)frame.load_xmm(3, bounds_min_z, cluster + 0x64u);
        frame.add_xmm(3, memory.load32(bounds_max_z_add, cluster + 0x68u));
        frame.add_xmm(2, memory.load32(bounds_max_y_add, cluster + 0x60u));
        (void)frame.load_xmm(4, bounds_max_y_sub, cluster + 0x60u);
        (void)frame.load_xmm(5, bounds_max_z_sub, cluster + 0x68u);
        frame.scale_centers_by_half();

        (void)frame.load_xmm(0, bounds_max_x_sub, cluster + 0x58u);
        const std::uint32_t hx = frame.sub_xmm(0, 1);
        memory.store32(half_x_store, frame.local(0x10u), hx);
        frame.x87_push_clear_c1(memory.load32(half_x_push, frame.local(0x10u)));
        frame.x87_mul(memory.load32(half_x_mul, frame.local(0x10u)));

        const std::uint32_t hy = frame.sub_xmm(4, 2);
        memory.store32(half_y_store, frame.local(0x14u), hy);
        frame.x87_push_clear_c1(memory.load32(half_y_push, frame.local(0x14u)));
        frame.x87_mul(memory.load32(half_y_mul, frame.local(0x14u)));

        const std::uint32_t hz = frame.sub_xmm(5, 3);
        memory.store32(half_z_store, frame.local(0x18u), hz);

        // Signed distance to view plane interleaved with x87 bounding radius sqrt(hx^2 + hy^2 + hz^2).
        (void)frame.load_xmm(0, plane_z_load, globals::view_plane_z);
        frame.x87_addp();
        (void)memory.load8(cluster_byte_tag, cid16 + frame.context() + 0x1cu);
        frame.x87_push_clear_c1(memory.load32(half_z_push, frame.local(0x18u)));
        frame.mul_xmm_reg(0, 3);
        frame.x87_mul(memory.load32(half_z_mul, frame.local(0x18u)));
        (void)frame.load_xmm(3, plane_x_load, globals::view_plane_x);
        frame.mul_xmm_reg(3, 1);
        (void)frame.load_xmm(1, plane_y_load, globals::view_plane_y);
        frame.x87_addp();
        frame.add_xmm_reg(0, 3);
        frame.mul_xmm_reg(1, 2);
        frame.add_xmm_reg(0, 1);
        frame.x87_sqrt();
        frame.add_xmm(0, memory.load32(plane_w_load, globals::view_plane_w));

        frame.compare_dist_zero();
        frame.x87_single_spill(radius_spill_store, frame.local(0x0cu));
        frame.abs_dist_if_neg();

        (void)frame.load_xmm(1, min_distance_load, globals::min_distance);
        frame.clamp_dist_min();

        // Stage 21 arguments for 2CBD0 and compute screen-space radius.
        const std::uint32_t param = memory.load32(default_param_load, globals::default_param_474ce8);
        frame.push_prefix_args(param);
        (void)frame.load_xmm(1, fov_scale_load, globals::fov_scale);
        frame.push_mid_args(param);
        frame.div_xmm1_by_xmm0();
        frame.mul_xmm1(memory.load32(radius_reload, frame.local(0x3cu)));
        const std::uint32_t screen_rad = frame.mul_xmm1(memory.load32(pixel_scale_load, globals::pixel_scale));
        memory.store32(screen_radius_store, frame.local(0x00u), screen_rad);
        frame.push_tail_and_call_2cbd0();

        list = memory.load32(list_ptr_next, frame.context() + 0x0cu);
        const std::uint32_t count = memory.load16(list_count_next, list + 0x04u);
        if (!frame.advance_and_continue(count))
            break;
    }

    frame.finish_loop();
}

} // namespace halo2::native_shadow_cluster_light_submit
