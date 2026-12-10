#pragma once
// Native TU1.5 point-vs-physics-shapes deepest containment query (24F200).
// Pure logic: scans up to 3 shape categories (0 = spheres inline, 1 = capsules
// via 24EEE0, 2 = prisms via 24F090), selects the deepest penetration above
// the threshold at 0x44AAC8, and copies the winning shape header, depth, and
// contact plane into the caller's hit record.
#include <cstddef>
#include <cstdint>

namespace halo2::native_point_in_shapes_query {

inline constexpr std::uint32_t min_depth_global = 0x44aac8u;
inline constexpr std::uint32_t zero_float_global = 0x46a0e8u;
inline constexpr std::uint32_t one_float_global = 0x46a0d0u;

inline constexpr std::uint32_t shape_category_count = 3u;
inline constexpr std::uint32_t sphere_array_offset = 0x8u;
inline constexpr std::uint32_t sphere_stride_shift = 5u;
inline constexpr std::uint32_t capsule_array_offset = 0x2008u;
inline constexpr std::uint32_t capsule_stride = 0x2cu;
inline constexpr std::uint32_t prism_array_offset = 0x4c08u;
inline constexpr std::uint32_t prism_stride = 0x6cu;
inline constexpr std::uint16_t invalid_shape_type = 0xffffu;
inline constexpr std::uint32_t frame_bytes = 0x3cu;
inline constexpr std::uint32_t ret_pop_bytes = 12u;

struct ShapesContainer {
    std::int16_t counts[3];
    std::uint16_t pad;
    std::uint8_t spheres[0x2000];
    std::uint8_t capsules[0x2c00];
    std::uint8_t prisms[0x6c];
};
static_assert(offsetof(ShapesContainer, counts) == 0x0u);
static_assert(offsetof(ShapesContainer, spheres) == 0x8u);
static_assert(offsetof(ShapesContainer, capsules) == 0x2008u);
static_assert(offsetof(ShapesContainer, prisms) == 0x4c08u);

struct SphereShape {
    std::uint32_t header_d0;
    std::uint32_t header_d1;
    std::uint32_t header_d2;
    std::uint8_t header_b0;
    std::uint8_t header_b1;
    std::uint16_t header_w;
    std::uint32_t cx_bits;
    std::uint32_t cy_bits;
    std::uint32_t cz_bits;
    std::uint32_t radius_bits;
};
static_assert(sizeof(SphereShape) == 0x20u);
static_assert(offsetof(SphereShape, cx_bits) == 0x10u);
static_assert(offsetof(SphereShape, radius_bits) == 0x1cu);

struct HitOutput {
    std::uint32_t header_d0;
    std::uint32_t header_d1;
    std::uint32_t header_d2;
    std::uint8_t header_b0;
    std::uint8_t header_b1;
    std::uint16_t header_w;
    std::uint32_t depth_bits;
    std::uint8_t reserved[0xc];
    std::uint32_t plane_nx;
    std::uint32_t plane_ny;
    std::uint32_t plane_nz;
    std::uint32_t plane_d;
};
static_assert(offsetof(HitOutput, depth_bits) == 0x10u);
static_assert(offsetof(HitOutput, plane_nx) == 0x20u);

namespace point_in_shapes_query {

enum class Access : unsigned {
    min_depth_read,
    local_best_type_init_write,
    local_best_idx_init_write,
    local_best_depth_init_write,
    arg_shapes_outer_read,
    cat_count_read,
    local_count_ptr_write,
    arg_pt_sphere_read,
    pt_x_read, sph_cx_read,
    pt_z_read, sph_cz_read,
    pt_y_read, sph_cy_read,
    sph_rad_read,
    local_dist_sq_write,
    local_dist_sq_x87_read,
    local_dist_spill_write,
    zero_float_read,
    local_dist_xmm5_read,
    local_dist_x87_read,
    one_float_inv_read,
    one_float_zup_read,
    sph_cz_d_read, local_plane_nz_write,
    sph_cy_d_read, sph_cx_d_read,
    sph_rad_d_read, local_plane_d_write,
    sph_rad_depth_read,
    local_plane_nx_write, local_plane_ny_write, local_depth_write,
    arg_pt_cap_read, arg_shapes_after_cap_read,
    arg_pt_prism_read,
    local_depth_reload_read,
    local_best_depth_cmp_read,
    best_src_nx_read, best_src_ny_read, best_src_nz_read,
    best_dst_nx_write, best_src_d_read,
    best_type_write, best_idx_write, best_depth_write,
    best_dst_ny_write, best_dst_nz_write, best_dst_d_write,
    local_count_ptr_reload_read,
    cat_count_loop_read,
    local_best_idx_reload_read,
    local_best_type_final_read,
    arg_out_hit_read,
    final_nx_read, final_depth_read,
    out_nx_write, final_ny_read, out_ny_write,
    final_nz_read, out_nz_write,
    final_d_read, out_depth_write, out_plane_d_write,
    hdr_d0_read, hdr_d0_write,
    hdr_d1_read, hdr_d1_write,
    hdr_d2_read, hdr_d2_write,
    hdr_b0_read, hdr_b0_write,
    hdr_b1_read, hdr_b1_write,
    hdr_w_read, hdr_w_write,
};

enum class Outcome : unsigned {
    no_hit,
    hit_sphere_nonzero_dist,
    hit_sphere_zero_dist,
    hit_capsule,
    hit_prism,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.alloc_frame(frame_bytes);
    const std::uint32_t min_d = memory.load32(min_depth_read, min_depth_global);
    frame.prolog_and_init(min_d);
    memory.store32(local_best_type_init_write, frame.esp_off(0x20u), 0xffffffffu);
    memory.store32(local_best_idx_init_write, frame.esp_off(0x1cu), 0xffffffffu);
    memory.store32(local_best_depth_init_write, frame.esp_off(0x14u), frame.xmm0_bits());
    frame.zero_ebp();

    bool sphere_zero_dist_won = false;
    do {
        const std::uint32_t shapes = memory.load32(arg_shapes_outer_read, frame.esp_off(0x50u));
        const std::uint32_t cnt_ptr = frame.compute_count_ptr(shapes);
        const std::uint16_t cnt = memory.load16(cat_count_read, cnt_ptr);
        const bool has_elems = frame.cmp_cat_count_gt_zero(cnt);
        memory.store32(local_count_ptr_write, frame.esp_off(0x28u), cnt_ptr);
        if (has_elems) {
            do {
                const std::uint16_t cat = frame.ebp_u16();
                bool hit = false;
                bool skip_depth_reload = false;
                bool this_sphere_zero = false;
                if (frame.is_cat_zero(cat)) {
                    const std::uint32_t sph = frame.compute_sphere_ptr(shapes, sphere_array_offset, sphere_stride_shift);
                    const std::uint32_t pt = memory.load32(arg_pt_sphere_read, frame.esp_off(0x54u));
                    const std::uint32_t px = memory.load32(pt_x_read, pt + 0u);
                    const std::uint32_t cx = memory.load32(sph_cx_read, sph + offsetof(SphereShape, cx_bits));
                    const std::uint32_t pz = memory.load32(pt_z_read, pt + 8u);
                    const std::uint32_t cz = memory.load32(sph_cz_read, sph + offsetof(SphereShape, cz_bits));
                    const std::uint32_t py = memory.load32(pt_y_read, pt + 4u);
                    const std::uint32_t cy = memory.load32(sph_cy_read, sph + offsetof(SphereShape, cy_bits));
                    const std::uint32_t rad = memory.load32(sph_rad_read, sph + offsetof(SphereShape, radius_bits));
                    const bool inside = frame.sphere_dist_check(px, cx, pz, cz, py, cy, rad);
                    memory.store32(local_dist_sq_write, frame.esp_off(0x24u), frame.xmm0_bits());
                    if (inside) {
                        const std::uint32_t dsq = memory.load32(local_dist_sq_x87_read, frame.esp_off(0x24u));
                        const std::uint32_t dist_bits = frame.x87_sqrt_spill(dsq);
                        memory.store32(local_dist_spill_write, frame.esp_off(0x18u), dist_bits);
                        const std::uint32_t zb = memory.load32(zero_float_read, zero_float_global);
                        const std::uint32_t d_xmm5 = memory.load32(local_dist_xmm5_read, frame.esp_off(0x18u));
                        const std::uint32_t d_x87 = memory.load32(local_dist_x87_read, frame.esp_off(0x18u));
                        if (frame.x87_dist_gt_zero(zb, d_xmm5, d_x87)) {
                            const std::uint32_t one_b = memory.load32(one_float_inv_read, one_float_global);
                            frame.sphere_normalize_nonzero(one_b);
                        } else {
                            const std::uint32_t one_b = memory.load32(one_float_zup_read, one_float_global);
                            frame.sphere_fallback_zup(one_b);
                            this_sphere_zero = true;
                        }
                        const std::uint32_t cz2 = memory.load32(sph_cz_d_read, sph + offsetof(SphereShape, cz_bits));
                        frame.sphere_plane_z(cz2);
                        memory.store32(local_plane_nz_write, frame.esp_off(0x34u), frame.xmm2_bits());
                        const std::uint32_t cy2 = memory.load32(sph_cy_d_read, sph + offsetof(SphereShape, cy_bits));
                        const std::uint32_t cx2 = memory.load32(sph_cx_d_read, sph + offsetof(SphereShape, cx_bits));
                        const std::uint32_t rad2 = memory.load32(sph_rad_d_read, sph + offsetof(SphereShape, radius_bits));
                        frame.sphere_plane_xy_rad(cy2, cx2, rad2);
                        memory.store32(local_plane_d_write, frame.esp_off(0x38u), frame.xmm0_bits());
                        const std::uint32_t rad3 = memory.load32(sph_rad_depth_read, sph + offsetof(SphereShape, radius_bits));
                        frame.sphere_depth(rad3);
                        memory.store32(local_plane_nx_write, frame.esp_off(0x2cu), frame.xmm1_bits());
                        memory.store32(local_plane_ny_write, frame.esp_off(0x30u), frame.xmm3_bits());
                        memory.store32(local_depth_write, frame.esp_off(0x10u), frame.xmm0_bits());
                        hit = true;
                        skip_depth_reload = true;
                    }
                } else if (frame.is_cat_one(cat)) {
                    const std::uint32_t cap = frame.compute_capsule_ptr(shapes, capsule_array_offset, capsule_stride);
                    const std::uint32_t pt = memory.load32(arg_pt_cap_read, frame.esp_off(0x54u));
                    const bool ok = frame.call_capsule_test(cap, pt);
                    (void)memory.load32(arg_shapes_after_cap_read, frame.esp_off(0x50u));
                    hit = ok;
                } else if (frame.is_cat_two(cat)) {
                    const std::uint32_t pt = frame.prepare_prism_call_and_push_plane(shapes, prism_array_offset, prism_stride);
                    const std::uint32_t pt_val = memory.load32(arg_pt_prism_read, pt);
                    hit = frame.call_prism_test(pt_val);
                }

                if (hit) {
                    if (!skip_depth_reload) {
                        frame.set_xmm0(memory.load32(local_depth_reload_read, frame.esp_off(0x10u)));
                    }
                    const std::uint32_t cur_best = memory.load32(local_best_depth_cmp_read, frame.esp_off(0x14u));
                    if (frame.is_depth_greater(cur_best)) {
                        const std::uint32_t nx = memory.load32(best_src_nx_read, frame.esp_off(0x2cu));
                        const std::uint32_t ny = memory.load32(best_src_ny_read, frame.esp_off(0x30u));
                        const std::uint32_t nz = memory.load32(best_src_nz_read, frame.esp_off(0x34u));
                        memory.store32(best_dst_nx_write, frame.esp_off(0x3cu), nx);
                        const std::uint32_t pd = memory.load32(best_src_d_read, frame.esp_off(0x38u));
                        memory.store32(best_type_write, frame.esp_off(0x20u), frame.ebp_val());
                        memory.store32(best_idx_write, frame.esp_off(0x1cu), frame.ebx_val());
                        memory.store32(best_depth_write, frame.esp_off(0x14u), frame.xmm0_bits());
                        memory.store32(best_dst_ny_write, frame.esp_off(0x40u), ny);
                        memory.store32(best_dst_nz_write, frame.esp_off(0x44u), nz);
                        memory.store32(best_dst_d_write, frame.esp_off(0x48u), pd);
                        sphere_zero_dist_won = this_sphere_zero;
                    }
                }

                const std::uint32_t cp = memory.load32(local_count_ptr_reload_read, frame.esp_off(0x28u));
                const std::uint16_t lim = memory.load16(cat_count_loop_read, cp);
                if (!frame.advance_inner(lim)) break;
            } while (true);
            (void)memory.load32(local_best_idx_reload_read, frame.esp_off(0x1cu));
        }
    } while (frame.advance_outer(shape_category_count));

    const std::uint32_t best_type = memory.load32(local_best_type_final_read, frame.esp_off(0x20u));
    if (frame.is_no_hit(best_type, invalid_shape_type)) {
        frame.finish_false(frame_bytes, ret_pop_bytes);
        return Outcome::no_hit;
    }

    const std::uint32_t out_hit = memory.load32(arg_out_hit_read, frame.esp_off(0x58u));
    const std::uint32_t fnx = memory.load32(final_nx_read, frame.esp_off(0x3cu));
    const std::uint32_t fdepth = memory.load32(final_depth_read, frame.esp_off(0x14u));
    const std::uint32_t out_plane = frame.set_edi_out_plane(out_hit + offsetof(HitOutput, plane_nx), fdepth);
    memory.store32(out_nx_write, out_plane + 0u, fnx);
    const std::uint32_t fny = memory.load32(final_ny_read, frame.esp_off(0x40u));
    memory.store32(out_ny_write, out_plane + 4u, fny);
    const std::uint32_t fnz = memory.load32(final_nz_read, frame.esp_off(0x44u));
    frame.sext_best_type_sub0(best_type);
    memory.store32(out_nz_write, out_plane + 8u, fnz);
    const std::uint32_t fd = memory.load32(final_d_read, frame.esp_off(0x48u));
    memory.store32(out_depth_write, out_hit + offsetof(HitOutput, depth_bits), frame.xmm0_bits());
    memory.store32(out_plane_d_write, out_plane + 0xcu, fd);

    const std::uint32_t hdr_src = frame.resolve_winner_header_ptr(
        sphere_array_offset, sphere_stride_shift,
        capsule_array_offset, capsule_stride,
        prism_array_offset, prism_stride);
    if (hdr_src != 0u) {
        const std::uint32_t d0 = memory.load32(hdr_d0_read, hdr_src + 0u);
        memory.store32(hdr_d0_write, out_hit + 0u, d0);
        const std::uint32_t d1 = memory.load32(hdr_d1_read, hdr_src + 4u);
        memory.store32(hdr_d1_write, out_hit + 4u, d1);
        const std::uint32_t d2 = memory.load32(hdr_d2_read, hdr_src + 8u);
        memory.store32(hdr_d2_write, out_hit + 8u, d2);
        const std::uint8_t b0 = memory.load8(hdr_b0_read, hdr_src + 0xcu);
        memory.store8(hdr_b0_write, out_hit + 0xcu, b0);
        const std::uint8_t b1 = memory.load8(hdr_b1_read, hdr_src + 0xdu);
        memory.store8(hdr_b1_write, out_hit + 0xdu, b1);
        const std::uint16_t w0 = memory.load16(hdr_w_read, hdr_src + 0xeu);
        memory.store16(hdr_w_write, out_hit + 0xeu, w0);
    }

    frame.finish_true(frame_bytes, ret_pop_bytes);
    const std::int16_t bt = static_cast<std::int16_t>(best_type & 0xffffu);
    if (bt == 0) return sphere_zero_dist_won ? Outcome::hit_sphere_zero_dist : Outcome::hit_sphere_nonzero_dist;
    if (bt == 1) return Outcome::hit_capsule;
    return Outcome::hit_prism;
}

} // namespace point_in_shapes_query
} // namespace halo2::native_point_in_shapes_query
