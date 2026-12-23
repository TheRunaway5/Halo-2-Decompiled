#pragma once
// Pure native domain logic for world-point to viewport screen projection (48AF0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_lens_query_project_world_point_to_viewport {

inline constexpr std::uint32_t kEpsilonMinAddr = 0x46a0e8u;
inline constexpr std::uint32_t kOneFloatAddr = 0x46a0d0u;
inline constexpr std::uint32_t kTwoFloatAddr = 0x46a11cu;
inline constexpr std::uint32_t kHalfFloatAddr = 0x46a0ccu;
inline constexpr std::uint32_t kDepthScaleAddr = 0x46a250u;

inline constexpr std::uint32_t kViewportTopAddr = 0x491e68u;
inline constexpr std::uint32_t kViewportLeftAddr = 0x491e6au;
inline constexpr std::uint32_t kViewportBottomAddr = 0x491e6cu;
inline constexpr std::uint32_t kViewportRightAddr = 0x491e6eu;
inline constexpr std::uint32_t kViewportFarClipAddr = 0x491e7cu;
inline constexpr std::uint32_t kCameraScaleAddr = 0x491eacu;
inline constexpr std::uint32_t kViewMatrixAddr = 0x491eb0u;
inline constexpr std::uint32_t kProjMatrixAddr = 0x491f24u;

struct ProjectedPoint {
    std::uint32_t x_bits;
    std::uint32_t y_bits;
    std::uint32_t z_bits;
    std::uint32_t w_bits;
};
static_assert(offsetof(ProjectedPoint, x_bits) == 0x0u);
static_assert(offsetof(ProjectedPoint, y_bits) == 0x4u);
static_assert(offsetof(ProjectedPoint, z_bits) == 0x8u);
static_assert(offsetof(ProjectedPoint, w_bits) == 0xcu);

struct ProjectedRadius {
    std::uint32_t rx_bits;
    std::uint32_t ry_bits;
};
static_assert(offsetof(ProjectedRadius, ry_bits) == 0x4u);

namespace lens_query_project_world_point_to_viewport {

enum class Access : unsigned {
    eps_radius_r,
    arg_out_rad_r,
    vp_right_r,
    vp_bottom_r,
    vp_top_sub_r,
    cam_scale_r,
    pt_x_r,
    pt_y_r,
    pt_z_r,
    vp_left_r,
    one_scale_r,
    v_20_r,
    v_10_r,
    v_11_r,
    v_00_r,
    p_21_r,
    v_21_r,
    v_30_r,
    v_01_r,
    v_22_r,
    v_31_r,
    v_12_r,
    v_02_r,
    p_11_r,
    p_22_r,
    v_32_r,
    p_23_r,
    p_01_r,
    p_12_r,
    p_31_r,
    p_02_r,
    p_24_r,
    p_32_r,
    eps_clip_r,
    p_03_r,
    p_00_rad_r,
    p_33_r,
    local_rad_x_w,
    p_11_rad_r,
    local_rad_y_w,
    one_ndc_r,
    local_vp_w_w,
    p_20_r,
    p_10_r,
    p_00_r,
    two_const_r,
    one_const2_r,
    p_30_r,
    local_vp_w_mul_r,
    half_x_r,
    out_x_w,
    vp_top_r,
    local_y_tmp_w,
    half_y_r,
    local_y_tmp_r,
    out_y_w,
    depth_scale_r,
    out_z_w,
    vp_far_clip_r,
    local_vp_w_rad_r,
    local_rad_x_r,
    local_rad_y_r,
    out_w_w,
    out_rad_x_w,
    out_rad_y_w,
};

enum class Outcome : unsigned {
    rejected_radius,
    rejected_behind_clip,
    projected_visible,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.enter();
    const std::uint32_t eps1 = memory.load32(Access::eps_radius_r, kEpsilonMinAddr);
    const bool rad_ok = adapter.check_radius_and_push_ebp(eps1);
    const std::uint32_t out_rad = memory.load32(Access::arg_out_rad_r, adapter.esp_off(0x18u));
    if (!rad_ok) {
        adapter.epilog_early_no_edi();
        return Outcome::rejected_radius;
    }

    const std::uint16_t vp_r = memory.load16(Access::vp_right_r, kViewportRightAddr);
    const std::uint32_t vp_bot = memory.load32(Access::vp_bottom_r, kViewportBottomAddr);
    const std::uint32_t vp_top_sub = memory.load32(Access::vp_top_sub_r, kViewportTopAddr);
    const std::uint32_t cam_scale = memory.load32(Access::cam_scale_r, kCameraScaleAddr);
    const std::uint32_t pt = adapter.point_ptr();
    const std::uint32_t px = memory.load32(Access::pt_x_r, pt + 0u);
    const std::uint32_t py = memory.load32(Access::pt_y_r, pt + 4u);
    const std::uint32_t pz = memory.load32(Access::pt_z_r, pt + 8u);
    adapter.prep_viewport_and_point(vp_r, vp_bot, vp_top_sub, cam_scale, px, py, pz);
    const std::uint16_t vp_l = memory.load16(Access::vp_left_r, kViewportLeftAddr);
    const std::uint32_t one_s = memory.load32(Access::one_scale_r, kOneFloatAddr);
    adapter.compute_width_and_maybe_scale_point(vp_r, vp_l, one_s);

    const std::uint32_t v20 = memory.load32(Access::v_20_r, kViewMatrixAddr + 0x18u);
    const std::uint32_t v10 = memory.load32(Access::v_10_r, kViewMatrixAddr + 0x0cu);
    const std::uint32_t v11 = memory.load32(Access::v_11_r, kViewMatrixAddr + 0x10u);
    const std::uint32_t v00 = memory.load32(Access::v_00_r, kViewMatrixAddr + 0x00u);
    const std::uint32_t p21 = memory.load32(Access::p_21_r, kProjMatrixAddr + 0x1cu);
    const std::uint32_t v21 = memory.load32(Access::v_21_r, kViewMatrixAddr + 0x1cu);
    const std::uint32_t v30 = memory.load32(Access::v_30_r, kViewMatrixAddr + 0x24u);
    const std::uint32_t v01 = memory.load32(Access::v_01_r, kViewMatrixAddr + 0x04u);
    const std::uint32_t v22 = memory.load32(Access::v_22_r, kViewMatrixAddr + 0x20u);
    const std::uint32_t v31 = memory.load32(Access::v_31_r, kViewMatrixAddr + 0x28u);
    const std::uint32_t v12 = memory.load32(Access::v_12_r, kViewMatrixAddr + 0x14u);
    const std::uint32_t v02 = memory.load32(Access::v_02_r, kViewMatrixAddr + 0x08u);
    const std::uint32_t p11 = memory.load32(Access::p_11_r, kProjMatrixAddr + 0x14u);
    const std::uint32_t p22 = memory.load32(Access::p_22_r, kProjMatrixAddr + 0x24u);
    const std::uint32_t v32 = memory.load32(Access::v_32_r, kViewMatrixAddr + 0x2cu);
    const std::uint32_t p23 = memory.load32(Access::p_23_r, kProjMatrixAddr + 0x28u);
    const std::uint32_t p01 = memory.load32(Access::p_01_r, kProjMatrixAddr + 0x04u);
    const std::uint32_t p12 = memory.load32(Access::p_12_r, kProjMatrixAddr + 0x18u);
    const std::uint32_t p31 = memory.load32(Access::p_31_r, kProjMatrixAddr + 0x34u);
    const std::uint32_t p02 = memory.load32(Access::p_02_r, kProjMatrixAddr + 0x08u);
    const std::uint32_t p24 = memory.load32(Access::p_24_r, kProjMatrixAddr + 0x2cu);
    const std::uint32_t p32 = memory.load32(Access::p_32_r, kProjMatrixAddr + 0x38u);
    const std::uint32_t eps_c = memory.load32(Access::eps_clip_r, kEpsilonMinAddr);
    const std::uint32_t p03 = memory.load32(Access::p_03_r, kProjMatrixAddr + 0x0cu);
    const std::uint32_t p00_r = memory.load32(Access::p_00_rad_r, kProjMatrixAddr + 0x00u);
    const std::uint32_t p33 = memory.load32(Access::p_33_r, kProjMatrixAddr + 0x3cu);

    const bool clip_ok = adapter.transform_view_and_clip_yzw(
        v20, v10, v11, v00, p21, v21, v30, v01, v22, v31, v12, v02,
        p11, p22, v32, p23, p01, p12, p31, p02, p24, p32, eps_c, p03, p00_r, p33);
    memory.store32(Access::local_rad_x_w, adapter.esp_off(0x10u), adapter.xmm6_bits());
    const std::uint32_t p11_r = memory.load32(Access::p_11_rad_r, kProjMatrixAddr + 0x14u);
    memory.store32(Access::local_rad_y_w, adapter.esp_off(0x14u), adapter.scale_rad_y(p11_r));

    if (!clip_ok) {
        adapter.epilog_early_with_edi();
        return Outcome::rejected_behind_clip;
    }

    const std::uint32_t out_pt = adapter.out_point_ptr();
    const std::uint32_t one_n = memory.load32(Access::one_ndc_r, kOneFloatAddr);
    memory.store32(Access::local_vp_w_w, adapter.esp_off(0x1cu), adapter.convert_vp_width(one_n));

    const std::uint32_t p20 = memory.load32(Access::p_20_r, kProjMatrixAddr + 0x20u);
    const std::uint32_t p10 = memory.load32(Access::p_10_r, kProjMatrixAddr + 0x10u);
    const std::uint32_t p00 = memory.load32(Access::p_00_r, kProjMatrixAddr + 0x00u);
    const std::uint32_t two_c = memory.load32(Access::two_const_r, kTwoFloatAddr);
    const std::uint32_t one_2 = memory.load32(Access::one_const2_r, kOneFloatAddr);
    const std::uint32_t p30 = memory.load32(Access::p_30_r, kProjMatrixAddr + 0x30u);
    const std::uint32_t vpw_m = memory.load32(Access::local_vp_w_mul_r, adapter.esp_off(0x1cu));
    const std::uint32_t half_x = memory.load32(Access::half_x_r, kHalfFloatAddr);
    memory.store32(Access::out_x_w, out_pt + offsetof(ProjectedPoint, x_bits),
                   adapter.compute_screen_x(p20, p10, p00, two_c, one_2, p30, vpw_m, half_x));

    const std::uint16_t vp_top = memory.load16(Access::vp_top_r, kViewportTopAddr);
    memory.store32(Access::local_y_tmp_w, adapter.esp_off(0xcu), adapter.compute_screen_y_prehalf(vp_top));
    const std::uint32_t half_y = memory.load32(Access::half_y_r, kHalfFloatAddr);
    const std::uint32_t y_tmp = memory.load32(Access::local_y_tmp_r, adapter.esp_off(0xcu));
    memory.store32(Access::out_y_w, out_pt + offsetof(ProjectedPoint, y_bits), adapter.compute_screen_y_and_depth_cmp(half_y, y_tmp));

    const std::uint32_t dscale = memory.load32(Access::depth_scale_r, kDepthScaleAddr);
    memory.store32(Access::out_z_w, out_pt + offsetof(ProjectedPoint, z_bits), adapter.finish_depth(dscale));

    const std::uint32_t far_c = memory.load32(Access::vp_far_clip_r, kViewportFarClipAddr);
    const std::uint32_t vpw_r = memory.load32(Access::local_vp_w_rad_r, adapter.esp_off(0x1cu));
    const std::uint32_t rx_in = memory.load32(Access::local_rad_x_r, adapter.esp_off(0x10u));
    const std::uint32_t ry_in = memory.load32(Access::local_rad_y_r, adapter.esp_off(0x14u));
    memory.store32(Access::out_w_w, out_pt + offsetof(ProjectedPoint, w_bits), adapter.compute_w_and_radii(far_c, vpw_r, rx_in, ry_in));
    adapter.finish_radii();
    memory.store32(Access::out_rad_x_w, out_rad + offsetof(ProjectedRadius, rx_bits), adapter.xmm0_bits());
    memory.store32(Access::out_rad_y_w, out_rad + offsetof(ProjectedRadius, ry_bits), adapter.xmm1_bits());
    adapter.epilog_visible();
    return Outcome::projected_visible;
}

} // namespace lens_query_project_world_point_to_viewport
} // namespace halo2::native_lens_query_project_world_point_to_viewport
