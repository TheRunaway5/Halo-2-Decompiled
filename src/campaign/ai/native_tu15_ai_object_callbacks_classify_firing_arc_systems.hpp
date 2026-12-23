#pragma once
// Pure native domain logic for AI firing arc classification (271790).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_object_callbacks_classify_firing_arc {

inline constexpr std::uint32_t kZeroVec3PtrAddr = 0x474d04u;
inline constexpr std::uint32_t kEpsilonAddr = 0x46a0ecu;
inline constexpr std::uint32_t kOneFloatAddr = 0x46a0d0u;
inline constexpr std::uint32_t kCosConeAddr = 0x46a510u;
inline constexpr std::uint32_t kZHighMinAddr = 0x46a0d4u;
inline constexpr std::uint32_t kZHighMaxAddr = 0x46a194u;
inline constexpr std::uint32_t kZLowMinAddr = 0x46a50cu;
inline constexpr std::uint32_t kZLowMaxAddr = 0x46a1f8u;
inline constexpr std::uint32_t kR2InnerAddr = 0x46a4f8u;
inline constexpr std::uint32_t kR2OuterAddr = 0x46a508u;

struct Vec3F32 {
    std::uint32_t x;
    std::uint32_t y;
    std::uint32_t z;
};
static_assert(offsetof(Vec3F32, x) == 0x0u);
static_assert(offsetof(Vec3F32, y) == 0x4u);
static_assert(offsetof(Vec3F32, z) == 0x8u);

namespace ai_object_callbacks_classify_firing_arc {

enum class Access : unsigned {
    arg_out_vec_r,
    out_dist_zero_w,
    zero_vec_ptr_r,
    zero_x_r, out_vec_init_x_w,
    zero_y_r, out_vec_init_y_w,
    zero_z_r, out_vec_init_z_w,
    reload_out_vec_r,
    dir_x_r, local_dir_x_w,
    dir_y_r, local_dir_y_w,
    fp_dy1_r, fp_dy2_r,
    fp_dx1_r, fp_dx2_r,
    dir_len_spill_w,
    eps_r,
    dir_len_r,
    one_const_r,
    norm_dy_r,
    norm_dx_r,
    tgt_x_r, orig_x_r,
    tgt_z_r, orig_z_r,
    local_dx_w,
    tgt_y_r, orig_y_r,
    local_dy_w,
    fp_tdy1_r, fp_tdy2_r,
    fp_tdx1_r, fp_tdx2_r,
    dist2d_spill_w,
    dist2d_r,
    out_dist_w,
    dot_dy_r,
    cos_cone_r,
    dot_dx_r,
    dir_y_perp_r,
    dir_x_perp_r,
    dir_z_perp_r,
    out_vec_x_w,
    out_vec_y_w,
    out_vec_z_w,
    z_high_min_r,
    z_high_max_r,
    z_low_min_r,
    z_low_max_r,
    r2_inner_r,
    r2_outer_r,
};

enum class Outcome : unsigned {
    rejected_zero,
    inner_arc,
    outer_ring_downgraded,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t out_vec0 = memory.load32(Access::arg_out_vec_r, adapter.esp_off(0x4u));
    const std::uint32_t out_dist = adapter.enter_frame(out_vec0);
    if (adapter.test_ecx_nonzero()) {
        memory.store32(Access::out_dist_zero_w, out_dist, adapter.xmm4_bits());
    }
    const bool has_out_vec = adapter.test_eax_and_push_ebx();
    std::uint32_t out_vec = out_vec0;
    if (has_out_vec) {
        const std::uint32_t zv = memory.load32(Access::zero_vec_ptr_r, kZeroVec3PtrAddr);
        adapter.push_ebp();
        const std::uint32_t zx = memory.load32(Access::zero_x_r, zv + 0u);
        memory.store32(Access::out_vec_init_x_w, out_vec + 0u, zx);
        const std::uint32_t zy = memory.load32(Access::zero_y_r, zv + 4u);
        memory.store32(Access::out_vec_init_y_w, out_vec + 4u, zy);
        const std::uint32_t zz = memory.load32(Access::zero_z_r, zv + 8u);
        memory.store32(Access::out_vec_init_z_w, out_vec + 8u, zz);
        out_vec = memory.load32(Access::reload_out_vec_r, adapter.esp_off(0x18u));
        adapter.pop_ebp();
    }

    const std::uint32_t dir = adapter.dir_ptr();
    const std::uint32_t dx_in = memory.load32(Access::dir_x_r, dir + 0u);
    memory.store32(Access::local_dir_x_w, adapter.esp_off(0x4u), dx_in);
    const std::uint32_t dy_in = memory.load32(Access::dir_y_r, dir + 4u);
    memory.store32(Access::local_dir_y_w, adapter.esp_off(0x8u), dy_in);

    const std::uint32_t fdy1 = memory.load32(Access::fp_dy1_r, adapter.esp_off(0x8u));
    const std::uint32_t fdy2 = memory.load32(Access::fp_dy2_r, adapter.esp_off(0x8u));
    adapter.fp_square_dy_and_pop_ebx(fdy1, fdy2);
    const std::uint32_t fdx1 = memory.load32(Access::fp_dx1_r, adapter.esp_off(0x0u));
    const std::uint32_t fdx2 = memory.load32(Access::fp_dx2_r, adapter.esp_off(0x0u));
    const std::uint32_t dir_len_bits = adapter.fp_hypot_2d_keep(fdx1, fdx2);
    memory.store32(Access::dir_len_spill_w, adapter.esp_off(0x10u), dir_len_bits);

    const std::uint32_t eps = memory.load32(Access::eps_r, kEpsilonAddr);
    if (adapter.fp_abs_lt_eps_pop(eps)) {
        adapter.finish_zero();
        return Outcome::rejected_zero;
    }

    const std::uint32_t len_v = memory.load32(Access::dir_len_r, adapter.esp_off(0x10u));
    adapter.cmp_len_gt_zero(len_v);
    const std::uint32_t one = memory.load32(Access::one_const_r, kOneFloatAddr);
    const std::uint32_t ny = memory.load32(Access::norm_dy_r, adapter.esp_off(0x4u));
    adapter.prep_inv_len_and_y(one, ny);
    const std::uint32_t nx = memory.load32(Access::norm_dx_r, adapter.esp_off(0x0u));
    if (adapter.scale_dir_and_len_le_zero(nx)) {
        adapter.finish_zero();
        return Outcome::rejected_zero;
    }

    const bool write_dist = adapter.test_ecx_nonzero();
    const std::uint32_t tgt = adapter.tgt_ptr();
    const std::uint32_t orig = adapter.orig_ptr();
    const std::uint32_t tx = memory.load32(Access::tgt_x_r, tgt + 0u);
    const std::uint32_t ox = memory.load32(Access::orig_x_r, orig + 0u);
    adapter.fp_sub_x(tx, ox);
    const std::uint32_t tz = memory.load32(Access::tgt_z_r, tgt + 8u);
    const std::uint32_t oz = memory.load32(Access::orig_z_r, orig + 8u);
    const std::uint32_t ldx = adapter.sub_z_and_spill_x(tz, oz);
    memory.store32(Access::local_dx_w, adapter.esp_off(0x0u), ldx);

    const std::uint32_t ty = memory.load32(Access::tgt_y_r, tgt + 4u);
    const std::uint32_t oy = memory.load32(Access::orig_y_r, orig + 4u);
    const std::uint32_t ldy = adapter.fp_sub_y_spill(ty, oy);
    memory.store32(Access::local_dy_w, adapter.esp_off(0x4u), ldy);

    const std::uint32_t tdy1 = memory.load32(Access::fp_tdy1_r, adapter.esp_off(0x4u));
    const std::uint32_t tdy2 = memory.load32(Access::fp_tdy2_r, adapter.esp_off(0x4u));
    const std::uint32_t tdx1 = memory.load32(Access::fp_tdx1_r, adapter.esp_off(0x0u));
    const std::uint32_t tdx2 = memory.load32(Access::fp_tdx2_r, adapter.esp_off(0x0u));
    const std::uint32_t dist_bits = adapter.fp_hypot_2d_pop(tdy1, tdy2, tdx1, tdx2);
    memory.store32(Access::dist2d_spill_w, adapter.esp_off(0x10u), dist_bits);

    const std::uint32_t dist_r = memory.load32(Access::dist2d_r, adapter.esp_off(0x10u));
    adapter.load_xmm0(dist_r);
    if (write_dist) {
        memory.store32(Access::out_dist_w, out_dist, adapter.xmm0_bits());
    }

    const std::uint32_t ddy = memory.load32(Access::dot_dy_r, adapter.esp_off(0x4u));
    const std::uint32_t cos_c = memory.load32(Access::cos_cone_r, kCosConeAddr);
    adapter.dot_step1(ddy, cos_c);
    const std::uint32_t ddx = memory.load32(Access::dot_dx_r, adapter.esp_off(0x0u));
    if (adapter.dot_le_cone(ddx)) {
        adapter.finish_zero();
        return Outcome::rejected_zero;
    }

    const bool write_vec = adapter.test_eax_nonzero();
    const std::uint32_t py = memory.load32(Access::dir_y_perp_r, dir + 4u);
    const std::uint32_t px = memory.load32(Access::dir_x_perp_r, dir + 0u);
    const std::uint32_t pz = memory.load32(Access::dir_z_perp_r, dir + 8u);
    adapter.compute_perp_vec(py, px, pz);
    if (write_vec) {
        const std::uint32_t neg_x = adapter.neg_xmm1();
        memory.store32(Access::out_vec_x_w, out_vec + 0u, neg_x);
        const std::uint32_t neg_y = adapter.neg_xmm2_and_xmm3();
        memory.store32(Access::out_vec_y_w, out_vec + 4u, neg_y);
        memory.store32(Access::out_vec_z_w, out_vec + 8u, adapter.xmm4_bits());
    }

    const std::uint32_t zh_min = memory.load32(Access::z_high_min_r, kZHighMinAddr);
    bool in_high = false;
    if (adapter.cmp_xmm3_gt(zh_min)) {
        const std::uint32_t zh_max = memory.load32(Access::z_high_max_r, kZHighMaxAddr);
        if (adapter.cmp_gt_xmm3(zh_max)) {
            adapter.set_eax_val(2u);
            in_high = true;
        }
    }
    if (!in_high) {
        const std::uint32_t zl_min = memory.load32(Access::z_low_min_r, kZLowMinAddr);
        if (!adapter.cmp_xmm3_gt(zl_min)) {
            adapter.finish_zero();
            return Outcome::rejected_zero;
        }
        const std::uint32_t zl_max = memory.load32(Access::z_low_max_r, kZLowMaxAddr);
        if (!adapter.cmp_gt_xmm3(zl_max)) {
            adapter.finish_zero();
            return Outcome::rejected_zero;
        }
        adapter.set_eax_val(1u);
    }

    const std::uint32_t r2_in = memory.load32(Access::r2_inner_r, kR2InnerAddr);
    if (adapter.r2_lt_inner(r2_in)) {
        adapter.finish_keep();
        return Outcome::inner_arc;
    }
    const std::uint32_t r2_out = memory.load32(Access::r2_outer_r, kR2OuterAddr);
    if (adapter.r2_ge_outer(r2_out)) {
        adapter.finish_zero();
        return Outcome::rejected_zero;
    }
    adapter.finish_outer_one();
    return Outcome::outer_ring_downgraded;
}

} // namespace ai_object_callbacks_classify_firing_arc
} // namespace halo2::native_ai_object_callbacks_classify_firing_arc
