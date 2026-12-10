#pragma once
// Native TU1.5 GPU light shader constants packer (49790).
// Pure systems logic: builds the 0x80-byte shader light constant block
// (world origin, projection matrix rows U/V/W/Q with optional sinusoidal
// animation jitter and UV scroll, and HDR-scaled [0,1]-clamped diffuse/specular
// RGB colors + HDR scale mode 0/1/2).
#include <cstddef>
#include <cstdint>

namespace halo2::native_light_constants_pack {

inline constexpr std::uint32_t frame_size = 0x60u;

inline constexpr std::uint32_t global_time_origin_ptr = 0x4c65c0u;
inline constexpr std::uint32_t global_time_y_addr = 0x4c65c4u;
inline constexpr std::uint32_t global_forward_ptr = 0x4c65ccu;
inline constexpr std::uint32_t global_up_ptr = 0x4c65d8u;
inline constexpr std::uint32_t zero_vec3_ptr_addr = 0x474d04u;

inline constexpr std::uint32_t const_jitter_scale_u_addr = 0x45c614u;
inline constexpr std::uint32_t const_jitter_scale_v_addr = 0x45c618u;
inline constexpr std::uint32_t const_half_addr = 0x46a0ccu;
inline constexpr std::uint32_t const_one_addr = 0x46a0d0u;
inline constexpr std::uint32_t const_range_num_addr = 0x46a0dcu;
inline constexpr std::uint32_t const_hdr_thresh_2_addr = 0x46a11cu;
inline constexpr std::uint32_t const_quarter_addr = 0x46a130u;
inline constexpr std::uint32_t const_frustum_bias_addr = 0x46a49cu;
inline constexpr std::uint32_t const_trig_freq_a_addr = 0x46a4a0u;
inline constexpr std::uint32_t const_trig_freq_b_addr = 0x46a4a4u;
inline constexpr std::uint32_t const_trig_freq_c_addr = 0x46a4a8u;
inline constexpr std::uint32_t const_trig_freq_d_addr = 0x46a4acu;

inline constexpr std::uint8_t def_flag_jitter_lo = 0x20u;
inline constexpr std::uint32_t def_flag_jitter_hi = 0x40000u;

struct LightGeometry {
    std::uint32_t type; // 0 = sphere/point, 1 = directional, 2+ = frustum/projected
    std::byte pad4[0x18];
    std::uint32_t basis_x;
    std::uint32_t basis_y;
    std::uint32_t basis_z;
    std::uint32_t near_bias;
    std::uint32_t origin_x;
    std::uint32_t origin_y;
    std::uint32_t origin_z;
    std::byte params[0x30];
};
static_assert(offsetof(LightGeometry, type) == 0x00u);
static_assert(offsetof(LightGeometry, basis_x) == 0x1cu);
static_assert(offsetof(LightGeometry, near_bias) == 0x28u);
static_assert(offsetof(LightGeometry, origin_x) == 0x2cu);
static_assert(offsetof(LightGeometry, params) == 0x38u);

struct SphereParams {
    std::byte pad0[0x0c];
    std::uint32_t radius;
};
static_assert(offsetof(SphereParams, radius) == 0x0cu);

struct FrustumParams {
    std::byte pad0[0x04];
    std::uint32_t alt_forward[3];
    std::byte pad10[0x04];
    std::uint32_t fov_w;
    std::uint32_t fov_h;
    std::byte pad1c[0x0c];
    std::uint32_t near_clip;
    std::uint32_t far_clip;
};
static_assert(offsetof(FrustumParams, alt_forward) == 0x04u);
static_assert(offsetof(FrustumParams, fov_w) == 0x14u);
static_assert(offsetof(FrustumParams, fov_h) == 0x18u);
static_assert(offsetof(FrustumParams, near_clip) == 0x28u);
static_assert(offsetof(FrustumParams, far_clip) == 0x2cu);

struct LightTransform {
    std::byte pad0[0x28];
    std::uint32_t forward[3];
    std::uint32_t up[3];
    std::byte pad40[0x2c];
    std::uint32_t uv_offset_u;
    std::uint32_t uv_offset_v;
};
static_assert(offsetof(LightTransform, forward) == 0x28u);
static_assert(offsetof(LightTransform, up) == 0x34u);
static_assert(offsetof(LightTransform, uv_offset_u) == 0x6cu);
static_assert(offsetof(LightTransform, uv_offset_v) == 0x70u);

struct LightDefinition {
    std::uint32_t flags;
    std::byte pad4[0x8a];
    std::int16_t falloff_mode;
};
static_assert(offsetof(LightDefinition, flags) == 0x00u);
static_assert(offsetof(LightDefinition, falloff_mode) == 0x8eu);

struct ShaderLightConstants {
    std::uint32_t origin_a[3];
    std::uint32_t origin_w;
    std::uint32_t origin_b[3];
    std::uint32_t pad1c;
    std::uint32_t proj_u[4];
    std::uint32_t proj_v[4];
    std::uint32_t proj_w[4];
    std::uint32_t proj_q[4];
    std::uint32_t diffuse_rgb[3];
    std::uint32_t pad6c;
    std::uint32_t specular_rgb[3];
    std::uint32_t pad7c;
};
static_assert(offsetof(ShaderLightConstants, origin_a) == 0x00u);
static_assert(offsetof(ShaderLightConstants, origin_w) == 0x0cu);
static_assert(offsetof(ShaderLightConstants, origin_b) == 0x10u);
static_assert(offsetof(ShaderLightConstants, proj_u) == 0x20u);
static_assert(offsetof(ShaderLightConstants, proj_v) == 0x30u);
static_assert(offsetof(ShaderLightConstants, proj_w) == 0x40u);
static_assert(offsetof(ShaderLightConstants, proj_q) == 0x50u);
static_assert(offsetof(ShaderLightConstants, diffuse_rgb) == 0x60u);
static_assert(offsetof(ShaderLightConstants, specular_rgb) == 0x70u);

enum class Access : unsigned {
    init_range_num_load,
    geom_type_u16_load,
    local_sphere_ptr_zero_store,
    local_inv_range_init_store,
    local_sphere_ptr_set_store,
    arg_def_jitter_load,
    def_flags_jitter_load,
    src_origin_x_load,
    src_origin_y_load,
    src_origin_z_load,
    local_origin_x_store,
    local_origin_y_store,
    local_origin_z_store,
    arg_xform_fwd_load,
    src_fwd_x_load,
    local_fwd_x_store,
    src_fwd_y_load,
    src_fwd_z_load,
    local_fwd_y_store,
    local_fwd_z_store,
    arg_xform_alt_fwd_load,
    src_alt_fwd_x_load,
    local_alt_fwd_x_store,
    src_alt_fwd_y_load,
    src_alt_fwd_z_load,
    local_alt_fwd_y_store,
    local_alt_fwd_z_store,
    arg_xform_up_load,
    src_up_x_load,
    local_fwd_z_xmm3_load,
    local_fwd_x_xmm2_load,
    local_up_x_store,
    src_up_y_load,
    src_up_z_load,
    local_up_x_xmm7_load,
    local_up_y_store,
    local_up_y_xmm4_load,
    local_up_z_store,
    local_up_z_xmm6_load,
    // Jitter branch (49897..49a2c)
    jit_time_x_fld_load,
    jit_fwd_y_xmm5_load,
    jit_freq_d_fmul_load,
    jit_cross_t1_store,
    jit_time_y_fadd_load,
    jit_cross_z_store,
    jit_cross_t2_store,
    jit_cross_y_store,
    jit_cross_t3_store,
    jit_cross_x_store,
    jit_sin_u_fstp_store,
    jit_time_x_fld2_load,
    jit_freq_c_fmul_load,
    jit_time_x_fld3_load,
    jit_time_y_fld1_load,
    jit_freq_b_fmul_load,
    jit_time_y_fld2_load,
    jit_freq_a_fmul_load,
    jit_half_fmul_load,
    jit_sin_v_fstp_store,
    jit_sin_v_xmm0_load,
    jit_scale_v_mul_load,
    jit_origin_x_add1_load,
    jit_origin_x_store1,
    jit_origin_y_add1_load,
    jit_origin_y_store1,
    jit_origin_z_add1_load,
    jit_sin_u_xmm0_load,
    jit_scale_u_mul_load,
    jit_origin_z_store1,
    jit_cross_x_mul_load,
    jit_origin_x_add2_load,
    jit_origin_x_store2,
    jit_cross_y_mul_load,
    jit_origin_y_add2_load,
    jit_cross_t1_sub_load,
    jit_cross_t2_sub_load,
    jit_cross_t3_sub_load,
    jit_cross_z_mul_load,
    jit_origin_z_add2_load,
    jit_origin_y_store2,
    jit_origin_y_ebp_load,
    jit_inv_range_xmm5_load,
    jit_left_x_store,
    jit_fwd_z_restore_load,
    jit_left_y_store,
    jit_fwd_x_restore_load,
    jit_left_z_store,
    jit_range_num_restore_load,
    jit_origin_z_store2,
    // Non-jitter branch (49a2e..49a45)
    nojit_left_x_load,
    nojit_left_x_store,
    nojit_left_y_load,
    nojit_left_z_load,
    nojit_left_y_store,
    nojit_left_z_store,
    // Attenuation inverse range (49a45..49a84)
    arg_def_falloff_load,
    def_falloff_mode_load,
    local_sphere_ptr_falloff_load,
    sphere_radius_load,
    frustum_far_other_load,
    frustum_far_mode1_load,
    frustum_near_mode1_load,
    local_inv_range_div_store,
    // Origin output (49a84..49abb)
    geom_type_origin_load,
    orig_local_x_load1,
    orig_const_one_load,
    out_orig_a_x_store,
    orig_local_z_load1,
    out_orig_a_y_store,
    out_orig_a_z_store,
    orig_local_x_load2,
    out_orig_b_x_store,
    orig_local_z_load2,
    out_orig_b_y_store,
    out_orig_w_store,
    out_orig_b_z_store,
    // Projection U/V (49abb..49ca1)
    geom_type_proj_load,
    sph_basis_x_load,
    sph_arg_xform_load,
    out_sph_u_x_store,
    sph_basis_y_load,
    out_sph_u_y_store,
    sph_basis_z_load,
    out_sph_u_z_store,
    sph_up_x_load,
    out_sph_v_x_store,
    sph_up_y_load,
    out_sph_v_y_store,
    sph_up_z_load,
    out_sph_v_z_store,
    out_sph_u_w_store,
    out_sph_v_w_store,
    fru_alt_fwd_y_load,
    fru_alt_fwd_x_load,
    fru_alt_fwd_z_load,
    fru_left_x_load,
    fru_alt_fwd_x_load2,
    fru_left_y_load,
    fru_left_z_mul_load,
    fru_alt_fwd_z_load2,
    fru_arg_xform_load,
    fru_left_z_load2,
    fru_alt_fwd_z_load3,
    fru_left_y_mul_load,
    fru_range_num_w_load,
    fru_fov_w_div_load,
    fru_fwd_x_add1_load,
    fru_range_num_h_load,
    fru_fov_h_div_load,
    fru_fwd_y_add1_load,
    fru_fwd_z_xmm7_load,
    fru_fwd_x_add2_load,
    fru_fwd_y_add2_load,
    fru_tmp_v_x_store,
    fru_inv_range_xmm5_load,
    fru_half_xmm7_load,
    out_fru_u_z_store,
    out_fru_u_x_store,
    fru_fwd_x_restore_load,
    out_fru_u_y_store,
    fru_tmp_v_x_mul_load,
    out_fru_v_x_store,
    out_fru_v_z_store,
    fru_fwd_z_restore_load,
    out_fru_v_y_store,
    out_fru_u_w_store,
    out_fru_v_w_store,
    dir_arg_xform_load,
    nonfru_half_xmm7_load,
    // Projection W/Q (49ca1..49dd1)
    arg_def_wq_load,
    def_falloff_wq_load,
    wq_other_zero_vec_ptr_load,
    out_wq_other_w_x_store,
    wq_other_fwd_y_load,
    out_wq_other_w_y_store,
    out_wq_other_w_z_store,
    out_wq_other_w_w_store,
    wq_other_zvec_x_load,
    out_wq_other_q_x_store,
    wq_other_zvec_y_load,
    out_wq_other_q_y_store,
    wq_other_zvec_z_load,
    out_wq_other_q_z_store,
    out_wq_other_q_w_store,
    wq_m1_geom_type_load,
    wq_m1_fwd_x_load,
    out_wq_m1_w_x_store,
    wq_m1_fwd_y_load,
    out_wq_m1_w_y_store,
    wq_m1_fwd_z_load,
    out_wq_m1_w_z_store,
    wq_m1_near_clip_load,
    wq_m1_near_bias_load,
    out_wq_m1_w_w_store,
    wq_m1_def_flag_load,
    wq_m1_f5_zvec_ptr_load,
    wq_m1_f5_zvec_x_load,
    wq_m1_f5_const_one_load,
    out_wq_m1_f5_q_x_store,
    wq_m1_f5_zvec_y_load,
    out_wq_m1_f5_q_y_store,
    wq_m1_f5_zvec_z_load,
    out_wq_m1_f5_q_z_store,
    wq_m1_nf5_far_load,
    wq_m1_nf5_near_load,
    wq_m1_nf5_scale_u_load,
    wq_m1_nf5_w_x_load,
    out_wq_m1_nf5_q_x_store,
    wq_m1_nf5_w_y_load,
    out_wq_m1_nf5_q_y_store,
    wq_m1_nf5_w_z_load,
    out_wq_m1_nf5_q_z_store,
    wq_m1_nf5_near_bias_load,
    wq_m1_nf5_bias_const_load,
    out_wq_m1_q_w_store,
    // Plane copy + UV offset + Color fetch (49dd1..49f1a)
    arg_out_plane_u_load,
    copy_u0_load,
    copy_u0_store,
    copy_u1_load,
    copy_u1_store,
    copy_u2_load,
    copy_u2_store,
    copy_u3_load,
    copy_u3_store,
    arg_out_plane_v_load,
    copy_v0_load,
    copy_v0_store,
    copy_v1_load,
    copy_v1_store,
    copy_v2_load,
    copy_v2_store,
    copy_v3_load,
    copy_v3_store,
    uv_off_u_load,
    uv_u_wx_load,
    uv_u_ux_load,
    uv_u_ux_store,
    uv_u_wy_load,
    uv_u_uy_load,
    uv_u_uy_store,
    uv_u_wz_load,
    uv_u_uz_load,
    uv_u_uz_store,
    uv_off_v_load,
    uv_v_wx_load,
    arg_diffuse_ptr_load,
    uv_v_vx_load,
    uv_v_vx_store,
    uv_v_wy_load,
    uv_v_vy_load,
    uv_v_vy_store,
    uv_v_wz_load,
    uv_v_vz_load,
    arg_intensity_load,
    uv_v_vz_store,
    diff_r_load,
    local_diff_r_store,
    diff_g_load,
    diff_b_load,
    local_diff_r_xmm4_load,
    local_diff_b_store,
    arg_specular_ptr_load,
    local_diff_b_xmm5_load,
    local_diff_g_store,
    spec_r_load,
    local_diff_g_xmm3_load,
    local_spec_r_store,
    spec_g_load,
    local_spec_r_xmm1_load,
    spec_b_load,
    local_spec_g_store,
    local_spec_b_store,
    local_spec_b_xmm6_load,
    local_spec_r_scaled_store,
    local_spec_g_xmm1_load,
    local_spec_g_scaled_store,
    local_spec_b_scaled_store,
    // HDR max + mode selection (49f3b..4a1cb)
    max_spec_b_load,
    max_spec_r_load,
    max_spec_g_reload,
    max_spec_b_reload,
    max_spec_r_reload,
    hdr_thresh_2_load,
    m2_quarter_load,
    m2_one_load,
    out_m2_diff_r_store,
    out_m2_diff_g_store,
    out_m2_diff_b_store,
    out_m2_spec_r_store,
    m2_spec_g_load,
    out_m2_spec_g_store,
    m2_spec_b_load,
    arg_m2_scale_mode_load,
    out_m2_spec_b_store,
    out_m2_scale_mode_store,
    hdr_thresh_1_load,
    out_m1_diff_r_store,
    out_m1_diff_g_store,
    out_m1_diff_b_store,
    out_m1_spec_r_store,
    m1_spec_g_load,
    out_m1_spec_g_store,
    m1_spec_b_load,
    out_m1_spec_b_store,
    arg_m1_scale_mode_load,
    out_m1_scale_mode_store,
    out_m0_diff_r_store,
    out_m0_diff_g_store,
    out_m0_diff_b_store,
    out_m0_spec_r_store,
    m0_spec_g_load,
    m0_spec_b_load,
    out_m0_spec_g_store,
    arg_m0_scale_mode_load,
    out_m0_spec_b_store,
    out_m0_scale_mode_store,
    count,
};

template<class Memory, class Frame>
void pack_light_constants(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t out_c = frame.open_frame();
    const std::uint32_t range_num = memory.load32(init_range_num_load, const_range_num_addr);
    const std::uint32_t geom = frame.save_regs_and_init(range_num);

    const std::uint32_t gtype16 = memory.load16(geom_type_u16_load, geom + offsetof(LightGeometry, type));
    frame.cmp_geom_type_zero(gtype16);
    memory.store32(local_sphere_ptr_zero_store, frame.local(0x14u), 0u);
    memory.store32(local_inv_range_init_store, frame.local(0x10u), frame.xmm5_bits());
    std::uint32_t frustum_ptr = 0u;
    if (frame.geom_is_sphere()) {
        memory.store32(local_sphere_ptr_set_store, frame.local(0x14u), frame.set_sphere_ptr(geom));
    } else {
        frustum_ptr = frame.set_frustum_ptr(geom);
    }

    const std::uint32_t def = memory.load32(arg_def_jitter_load, frame.local(0x78u));
    const std::uint32_t dflags = memory.load32(def_flags_jitter_load, def + offsetof(LightDefinition, flags));
    const std::uint32_t orig_src = frame.select_origin_source(dflags, geom);

    frame.test_jitter_flag();
    const std::uint32_t ox = memory.load32(src_origin_x_load, orig_src + 0x00u);
    const std::uint32_t oy = memory.load32(src_origin_y_load, orig_src + 0x04u);
    const std::uint32_t oz = memory.load32(src_origin_z_load, orig_src + 0x08u);
    memory.store32(local_origin_x_store, frame.local(0x34u), ox);
    memory.store32(local_origin_y_store, frame.local(0x38u), oy);
    memory.store32(local_origin_z_store, frame.local(0x3cu), oz);

    std::uint32_t fwd_src = 0u;
    if (frame.jitter_active()) {
        fwd_src = frame.set_edx_global_forward();
    } else {
        const std::uint32_t xf = memory.load32(arg_xform_fwd_load, frame.local(0x74u));
        fwd_src = frame.add_xform_forward_off(xf);
    }

    frame.test_jitter_flag();
    const std::uint32_t fx = memory.load32(src_fwd_x_load, fwd_src + 0x00u);
    memory.store32(local_fwd_x_store, frame.local(0x40u), fx);
    const std::uint32_t fy = memory.load32(src_fwd_y_load, fwd_src + 0x04u);
    const std::uint32_t fz = memory.load32(src_fwd_z_load, fwd_src + 0x08u);
    memory.store32(local_fwd_y_store, frame.local(0x44u), fy);
    memory.store32(local_fwd_z_store, frame.local(0x48u), fz);

    std::uint32_t alt_fwd_src = 0u;
    if (frame.jitter_active()) {
        alt_fwd_src = frame.set_edx_global_forward();
    } else if (frame.has_frustum_ptr(frustum_ptr)) {
        alt_fwd_src = frame.set_edx_frustum_alt_fwd(frustum_ptr);
    } else {
        const std::uint32_t xf = memory.load32(arg_xform_alt_fwd_load, frame.local(0x74u));
        alt_fwd_src = frame.add_xform_forward_off(xf);
    }

    frame.test_jitter_flag();
    const std::uint32_t afx = memory.load32(src_alt_fwd_x_load, alt_fwd_src + 0x00u);
    memory.store32(local_alt_fwd_x_store, frame.local(0x58u), afx);
    const std::uint32_t afy = memory.load32(src_alt_fwd_y_load, alt_fwd_src + 0x04u);
    const std::uint32_t afz = memory.load32(src_alt_fwd_z_load, alt_fwd_src + 0x08u);
    memory.store32(local_alt_fwd_y_store, frame.local(0x5cu), afy);
    memory.store32(local_alt_fwd_z_store, frame.local(0x60u), afz);

    std::uint32_t up_src = 0u;
    if (frame.jitter_active()) {
        up_src = frame.set_edx_global_up();
    } else {
        const std::uint32_t xf = memory.load32(arg_xform_up_load, frame.local(0x74u));
        up_src = frame.add_xform_up_off(xf);
    }

    frame.test_jitter_flag();
    const std::uint32_t ux = memory.load32(src_up_x_load, up_src + 0x00u);
    (void)memory.load32(local_fwd_z_xmm3_load, frame.local(0x48u));
    (void)memory.load32(local_fwd_x_xmm2_load, frame.local(0x40u));
    memory.store32(local_up_x_store, frame.local(0x64u), ux);
    const std::uint32_t uy = memory.load32(src_up_y_load, up_src + 0x04u);
    const std::uint32_t uz = memory.load32(src_up_z_load, up_src + 0x08u);
    (void)memory.load32(local_up_x_xmm7_load, frame.local(0x64u));
    memory.store32(local_up_y_store, frame.local(0x68u), uy);
    (void)memory.load32(local_up_y_xmm4_load, frame.local(0x68u));
    memory.store32(local_up_z_store, frame.local(0x6cu), uz);
    (void)memory.load32(local_up_z_xmm6_load, frame.local(0x6cu));

    if (frame.jitter_active()) {
        frame.x87_push(memory.load32(jit_time_x_fld_load, global_time_origin_ptr));
        (void)memory.load32(jit_fwd_y_xmm5_load, frame.local(0x44u));
        frame.x87_mul_mem(memory.load32(jit_freq_d_fmul_load, const_trig_freq_d_addr));
        memory.store32(jit_cross_t1_store, frame.local(0x28u), frame.jit_cross_part1());
        frame.x87_add_mem(memory.load32(jit_time_y_fadd_load, global_time_y_addr));
        const std::uint32_t cz = frame.jit_cross_z_and_fsin();
        memory.store32(jit_cross_z_store, frame.local(0x24u), cz);
        memory.store32(jit_cross_t2_store, frame.local(0x2cu), frame.jit_cross_part2());
        memory.store32(jit_cross_y_store, frame.local(0x20u), frame.jit_cross_y());
        memory.store32(jit_cross_t3_store, frame.local(0x30u), frame.jit_cross_part3());
        memory.store32(jit_cross_x_store, frame.local(0x4cu), frame.jit_cross_x());
        memory.store32(jit_sin_u_fstp_store, frame.local(0x1cu), frame.x87_spill_pop());

        frame.x87_push(memory.load32(jit_time_x_fld2_load, global_time_origin_ptr));
        frame.x87_mul_mem(memory.load32(jit_freq_c_fmul_load, const_trig_freq_c_addr));
        frame.x87_push(memory.load32(jit_time_x_fld3_load, global_time_origin_ptr));
        frame.x87_fsin();
        frame.x87_push(memory.load32(jit_time_y_fld1_load, global_time_y_addr));
        frame.x87_mul_mem(memory.load32(jit_freq_b_fmul_load, const_trig_freq_b_addr));
        frame.x87_fcos();
        frame.x87_push(memory.load32(jit_time_y_fld2_load, global_time_y_addr));
        frame.x87_mul_mem(memory.load32(jit_freq_a_fmul_load, const_trig_freq_a_addr));
        frame.x87_fcos();
        frame.x87_combine_trig();
        frame.x87_mul_mem(memory.load32(jit_half_fmul_load, const_half_addr));
        memory.store32(jit_sin_v_fstp_store, frame.local(0x18u), frame.x87_spill_pop());

        (void)memory.load32(jit_sin_v_xmm0_load, frame.local(0x18u));
        frame.jit_scale_v_and_cleanup_x87(memory.load32(jit_scale_v_mul_load, const_jitter_scale_v_addr));
        memory.store32(jit_origin_x_store1, frame.local(0x34u),
            frame.jit_add_xmm5(memory.load32(jit_origin_x_add1_load, frame.local(0x34u))));
        frame.jit_mul_up_y();
        memory.store32(jit_origin_y_store1, frame.local(0x38u),
            frame.jit_add_xmm5(memory.load32(jit_origin_y_add1_load, frame.local(0x38u))));
        frame.jit_mul_up_z();
        const std::uint32_t oz1 = frame.jit_add_xmm5(memory.load32(jit_origin_z_add1_load, frame.local(0x3cu)));
        (void)memory.load32(jit_sin_u_xmm0_load, frame.local(0x1cu));
        frame.jit_mul_xmm0(memory.load32(jit_scale_u_mul_load, const_jitter_scale_u_addr));
        memory.store32(jit_origin_z_store1, frame.local(0x3cu), oz1);

        frame.jit_scale_cross(memory.load32(jit_cross_x_mul_load, frame.local(0x4cu)));
        memory.store32(jit_origin_x_store2, frame.local(0x34u),
            frame.jit_add_xmm5(memory.load32(jit_origin_x_add2_load, frame.local(0x34u))));
        frame.jit_scale_cross(memory.load32(jit_cross_y_mul_load, frame.local(0x20u)));
        const std::uint32_t oy2 = frame.jit_add_xmm5(memory.load32(jit_origin_y_add2_load, frame.local(0x38u)));
        const std::uint32_t lx = frame.jit_sub_xmm1(memory.load32(jit_cross_t1_sub_load, frame.local(0x28u)));
        const std::uint32_t ly = frame.jit_sub_xmm2(memory.load32(jit_cross_t2_sub_load, frame.local(0x2cu)));
        const std::uint32_t lz = frame.jit_sub_xmm3(memory.load32(jit_cross_t3_sub_load, frame.local(0x30u)));
        frame.jit_mul_xmm0(memory.load32(jit_cross_z_mul_load, frame.local(0x24u)));
        const std::uint32_t oz2 = frame.jit_add_xmm0(memory.load32(jit_origin_z_add2_load, frame.local(0x3cu)));
        memory.store32(jit_origin_y_store2, frame.local(0x38u), oy2);
        (void)memory.load32(jit_origin_y_ebp_load, frame.local(0x38u));
        (void)memory.load32(jit_inv_range_xmm5_load, frame.local(0x10u));
        memory.store32(jit_left_x_store, frame.local(0x4cu), lz);
        (void)memory.load32(jit_fwd_z_restore_load, frame.local(0x48u));
        memory.store32(jit_left_y_store, frame.local(0x50u), ly);
        (void)memory.load32(jit_fwd_x_restore_load, frame.local(0x40u));
        memory.store32(jit_left_z_store, frame.local(0x54u), lx);
        (void)memory.load32(jit_range_num_restore_load, const_range_num_addr);
        memory.store32(jit_origin_z_store2, frame.local(0x3cu), oz2);
    } else {
        const std::uint32_t left_src = frame.set_ecx_geom_basis(geom);
        const std::uint32_t lx = memory.load32(nojit_left_x_load, left_src + 0x00u);
        memory.store32(nojit_left_x_store, frame.local(0x4cu), lx);
        const std::uint32_t ly = memory.load32(nojit_left_y_load, left_src + 0x04u);
        const std::uint32_t lz = memory.load32(nojit_left_z_load, left_src + 0x08u);
        memory.store32(nojit_left_y_store, frame.local(0x50u), ly);
        memory.store32(nojit_left_z_store, frame.local(0x54u), lz);
    }

    const std::uint32_t def2 = memory.load32(arg_def_falloff_load, frame.local(0x78u));
    const std::uint32_t fmode = memory.load16(def_falloff_mode_load, def2 + offsetof(LightDefinition, falloff_mode));
    bool do_div = true;
    if (frame.falloff_mode_is_one(fmode)) {
        if (frame.has_frustum_for_falloff(frustum_ptr)) {
            (void)memory.load32(frustum_far_mode1_load, frustum_ptr + offsetof(FrustumParams, far_clip));
            frame.sub_xmm0_mem(memory.load32(frustum_near_mode1_load, frustum_ptr + offsetof(FrustumParams, near_clip)));
        } else {
            do_div = false;
        }
    } else {
        const std::uint32_t sp = memory.load32(local_sphere_ptr_falloff_load, frame.local(0x14u));
        if (frame.has_sphere_for_falloff(sp)) {
            (void)memory.load32(sphere_radius_load, sp + offsetof(SphereParams, radius));
        } else {
            (void)memory.load32(frustum_far_other_load, frustum_ptr + offsetof(FrustumParams, far_clip));
        }
    }
    if (do_div) {
        memory.store32(local_inv_range_div_store, frame.local(0x10u), frame.div_range_num_into_xmm5());
    }

    const std::uint32_t gtype_orig = memory.load32(geom_type_origin_load, geom + offsetof(LightGeometry, type));
    if (frame.geom_type_not_directional(gtype_orig)) {
        const std::uint32_t ox1 = memory.load32(orig_local_x_load1, frame.local(0x34u));
        const std::uint32_t one_bits = memory.load32(orig_const_one_load, const_one_addr);
        frame.copy_out_to_ecx(out_c);
        memory.store32(out_orig_a_x_store, out_c + offsetof(ShaderLightConstants, origin_a) + 0x00u, ox1);
        const std::uint32_t oz1 = memory.load32(orig_local_z_load1, frame.local(0x3cu));
        memory.store32(out_orig_a_y_store, out_c + offsetof(ShaderLightConstants, origin_a) + 0x04u, frame.ebp_val());
        memory.store32(out_orig_a_z_store, out_c + offsetof(ShaderLightConstants, origin_a) + 0x08u, oz1);
        const std::uint32_t ox2 = memory.load32(orig_local_x_load2, frame.local(0x34u));
        frame.set_ecx_origin_b(out_c);
        memory.store32(out_orig_b_x_store, out_c + offsetof(ShaderLightConstants, origin_b) + 0x00u, ox2);
        const std::uint32_t oz2 = memory.load32(orig_local_z_load2, frame.local(0x3cu));
        memory.store32(out_orig_b_y_store, out_c + offsetof(ShaderLightConstants, origin_b) + 0x04u, frame.ebp_val());
        memory.store32(out_orig_w_store, out_c + offsetof(ShaderLightConstants, origin_w), one_bits);
        memory.store32(out_orig_b_z_store, out_c + offsetof(ShaderLightConstants, origin_b) + 0x08u, oz2);
    }

    const std::uint32_t gtype_proj = memory.load32(geom_type_proj_load, geom + offsetof(LightGeometry, type));
    std::uint32_t xform_ptr = 0u;
    if (frame.proj_type_is_sphere(gtype_proj)) {
        (void)memory.load32(sph_basis_x_load, geom + offsetof(LightGeometry, basis_x));
        xform_ptr = memory.load32(sph_arg_xform_load, frame.local(0x74u));
        memory.store32(out_sph_u_x_store, out_c + offsetof(ShaderLightConstants, proj_u) + 0x00u, frame.mul_xmm1_xmm5());
        (void)memory.load32(sph_basis_y_load, geom + offsetof(LightGeometry, basis_y));
        memory.store32(out_sph_u_y_store, out_c + offsetof(ShaderLightConstants, proj_u) + 0x04u, frame.mul_xmm1_xmm5());
        (void)memory.load32(sph_basis_z_load, geom + offsetof(LightGeometry, basis_z));
        memory.store32(out_sph_u_z_store, out_c + offsetof(ShaderLightConstants, proj_u) + 0x08u, frame.mul_xmm1_xmm5());
        (void)memory.load32(sph_up_x_load, xform_ptr + offsetof(LightTransform, up) + 0x00u);
        memory.store32(out_sph_v_x_store, out_c + offsetof(ShaderLightConstants, proj_v) + 0x00u, frame.mul_xmm1_xmm5());
        (void)memory.load32(sph_up_y_load, xform_ptr + offsetof(LightTransform, up) + 0x04u);
        memory.store32(out_sph_v_y_store, out_c + offsetof(ShaderLightConstants, proj_v) + 0x04u, frame.mul_xmm1_xmm5());
        (void)memory.load32(sph_up_z_load, xform_ptr + offsetof(LightTransform, up) + 0x08u);
        memory.store32(out_sph_v_z_store, out_c + offsetof(ShaderLightConstants, proj_v) + 0x08u, frame.mul_xmm1_xmm5());
        memory.store32(out_sph_u_w_store, out_c + offsetof(ShaderLightConstants, proj_u) + 0x0cu, frame.xmm0_bits());
        memory.store32(out_sph_v_w_store, out_c + offsetof(ShaderLightConstants, proj_v) + 0x0cu, frame.xmm0_bits());
        (void)memory.load32(nonfru_half_xmm7_load, const_half_addr);
    } else if (frame.proj_type_is_directional(gtype_proj)) {
        xform_ptr = memory.load32(dir_arg_xform_load, frame.local(0x74u));
        (void)memory.load32(nonfru_half_xmm7_load, const_half_addr);
    } else {
        (void)memory.load32(fru_alt_fwd_y_load, frame.local(0x5cu));
        (void)memory.load32(fru_alt_fwd_x_load, frame.local(0x58u));
        (void)memory.load32(fru_alt_fwd_z_load, frame.local(0x60u));
        frame.fru_cross_u_part1();
        (void)memory.load32(fru_left_x_load, frame.local(0x4cu));
        frame.fru_cross_u_part2();
        (void)memory.load32(fru_alt_fwd_x_load2, frame.local(0x58u));
        frame.fru_cross_u_part3();
        (void)memory.load32(fru_left_y_load, frame.local(0x50u));
        frame.fru_cross_v_part1(memory.load32(fru_left_z_mul_load, frame.local(0x54u)));
        (void)memory.load32(fru_alt_fwd_z_load2, frame.local(0x60u));
        xform_ptr = memory.load32(fru_arg_xform_load, frame.local(0x74u));
        frame.fru_cross_v_part2();
        (void)memory.load32(fru_left_z_load2, frame.local(0x54u));
        frame.fru_cross_v_part3();
        (void)memory.load32(fru_alt_fwd_z_load3, frame.local(0x60u));
        frame.fru_cross_v_part4(memory.load32(fru_left_y_mul_load, frame.local(0x50u)));
        (void)memory.load32(fru_range_num_w_load, const_range_num_addr);
        frame.fru_div_fov(memory.load32(fru_fov_w_div_load, frustum_ptr + offsetof(FrustumParams, fov_w)));
        frame.fru_scale_u_and_add_x(memory.load32(fru_fwd_x_add1_load, frame.local(0x40u)));
        (void)memory.load32(fru_range_num_h_load, const_range_num_addr);
        frame.fru_div_fov(memory.load32(fru_fov_h_div_load, frustum_ptr + offsetof(FrustumParams, fov_h)));
        frame.fru_add_u_y_and_finish_v_z(memory.load32(fru_fwd_y_add1_load, frame.local(0x44u)));
        (void)memory.load32(fru_fwd_z_xmm7_load, frame.local(0x48u));
        frame.fru_scale_v_x_add(memory.load32(fru_fwd_x_add2_load, frame.local(0x40u)));
        frame.fru_scale_v_yz_add(memory.load32(fru_fwd_y_add2_load, frame.local(0x44u)));
        memory.store32(fru_tmp_v_x_store, frame.local(0x64u), frame.xmm5_bits());
        (void)memory.load32(fru_inv_range_xmm5_load, frame.local(0x10u));
        frame.fru_add_xmm3_xmm7();
        (void)memory.load32(fru_half_xmm7_load, const_half_addr);
        memory.store32(out_fru_u_z_store, out_c + offsetof(ShaderLightConstants, proj_u) + 0x08u, frame.fru_scale_half_u_z());
        memory.store32(out_fru_u_x_store, out_c + offsetof(ShaderLightConstants, proj_u) + 0x00u, frame.fru_scale_u_x());
        (void)memory.load32(fru_fwd_x_restore_load, frame.local(0x40u));
        memory.store32(out_fru_u_y_store, out_c + offsetof(ShaderLightConstants, proj_u) + 0x04u, frame.fru_scale_u_y());
        const std::uint32_t vx = frame.fru_scale_v_x(memory.load32(fru_tmp_v_x_mul_load, frame.local(0x64u)));
        memory.store32(out_fru_v_x_store, out_c + offsetof(ShaderLightConstants, proj_v) + 0x00u, vx);
        memory.store32(out_fru_v_z_store, out_c + offsetof(ShaderLightConstants, proj_v) + 0x08u, frame.fru_zero_xmm0_and_scale_v_z());
        (void)memory.load32(fru_fwd_z_restore_load, frame.local(0x48u));
        memory.store32(out_fru_v_y_store, out_c + offsetof(ShaderLightConstants, proj_v) + 0x04u, frame.fru_scale_v_y());
        memory.store32(out_fru_u_w_store, out_c + offsetof(ShaderLightConstants, proj_u) + 0x0cu, frame.xmm0_bits());
        memory.store32(out_fru_v_w_store, out_c + offsetof(ShaderLightConstants, proj_v) + 0x0cu, frame.xmm0_bits());
    }

    const std::uint32_t def3 = memory.load32(arg_def_wq_load, frame.local(0x78u));
    const std::uint32_t fmode2 = memory.load16(def_falloff_wq_load, def3 + offsetof(LightDefinition, falloff_mode));
    if (!frame.wq_falloff_is_one(fmode2)) {
        const std::uint32_t zvec = memory.load32(wq_other_zero_vec_ptr_load, zero_vec3_ptr_addr);
        memory.store32(out_wq_other_w_x_store, out_c + offsetof(ShaderLightConstants, proj_w) + 0x00u, frame.mul_xmm2_xmm5());
        (void)memory.load32(wq_other_fwd_y_load, frame.local(0x44u));
        const auto [wy, wz] = frame.mul_xmm2_xmm3_by_xmm5();
        memory.store32(out_wq_other_w_y_store, out_c + offsetof(ShaderLightConstants, proj_w) + 0x04u, wy);
        memory.store32(out_wq_other_w_z_store, out_c + offsetof(ShaderLightConstants, proj_w) + 0x08u, wz);
        memory.store32(out_wq_other_w_w_store, out_c + offsetof(ShaderLightConstants, proj_w) + 0x0cu, frame.mul_xmm5_xmm7());
        const std::uint32_t zx = memory.load32(wq_other_zvec_x_load, zvec + 0x00u);
        frame.set_ecx_proj_q(out_c);
        memory.store32(out_wq_other_q_x_store, out_c + offsetof(ShaderLightConstants, proj_q) + 0x00u, zx);
        const std::uint32_t zy = memory.load32(wq_other_zvec_y_load, zvec + 0x04u);
        memory.store32(out_wq_other_q_y_store, out_c + offsetof(ShaderLightConstants, proj_q) + 0x04u, zy);
        const std::uint32_t zz = memory.load32(wq_other_zvec_z_load, zvec + 0x08u);
        memory.store32(out_wq_other_q_z_store, out_c + offsetof(ShaderLightConstants, proj_q) + 0x08u, zz);
        memory.store32(out_wq_other_q_w_store, out_c + offsetof(ShaderLightConstants, proj_q) + 0x0cu, frame.xmm0_bits());
    } else {
        const std::uint32_t w_src = frame.select_wq_m1_fwd_src(xform_ptr);
        const std::uint32_t gt_m1 = memory.load32(wq_m1_geom_type_load, geom + offsetof(LightGeometry, type));
        if (frame.wq_m1_not_directional(gt_m1)) {
            memory.store32(out_wq_m1_w_x_store, out_c + offsetof(ShaderLightConstants, proj_w) + 0x00u,
                frame.wq_m1_mul_xmm5_mem(memory.load32(wq_m1_fwd_x_load, w_src + 0x00u)));
            (void)memory.load32(wq_m1_fwd_y_load, w_src + 0x04u);
            memory.store32(out_wq_m1_w_y_store, out_c + offsetof(ShaderLightConstants, proj_w) + 0x04u, frame.mul_xmm1_xmm5());
            (void)memory.load32(wq_m1_fwd_z_load, w_src + 0x08u);
            memory.store32(out_wq_m1_w_z_store, out_c + offsetof(ShaderLightConstants, proj_w) + 0x08u, frame.mul_xmm1_xmm5());
            (void)memory.load32(wq_m1_near_clip_load, frustum_ptr + offsetof(FrustumParams, near_clip));
            const std::uint32_t ww = frame.wq_m1_add_bias_mul_xmm5(
                memory.load32(wq_m1_near_bias_load, geom + offsetof(LightGeometry, near_bias)));
            memory.store32(out_wq_m1_w_w_store, out_c + offsetof(ShaderLightConstants, proj_w) + 0x0cu, ww);

            const std::uint32_t def_b = memory.load8(wq_m1_def_flag_load, def3 + offsetof(LightDefinition, flags));
            if (frame.wq_m1_def_flag5_set(def_b)) {
                const std::uint32_t zvec = memory.load32(wq_m1_f5_zvec_ptr_load, zero_vec3_ptr_addr);
                const std::uint32_t zx = memory.load32(wq_m1_f5_zvec_x_load, zvec + 0x00u);
                const std::uint32_t one_bits = memory.load32(wq_m1_f5_const_one_load, const_one_addr);
                frame.set_ecx_proj_q(out_c);
                memory.store32(out_wq_m1_f5_q_x_store, out_c + offsetof(ShaderLightConstants, proj_q) + 0x00u, zx);
                const std::uint32_t zy = memory.load32(wq_m1_f5_zvec_y_load, zvec + 0x04u);
                memory.store32(out_wq_m1_f5_q_y_store, out_c + offsetof(ShaderLightConstants, proj_q) + 0x04u, zy);
                const std::uint32_t zz = memory.load32(wq_m1_f5_zvec_z_load, zvec + 0x08u);
                memory.store32(out_wq_m1_f5_q_z_store, out_c + offsetof(ShaderLightConstants, proj_q) + 0x08u, zz);
                memory.store32(out_wq_m1_q_w_store, out_c + offsetof(ShaderLightConstants, proj_q) + 0x0cu, one_bits);
            } else {
                (void)memory.load32(wq_m1_nf5_far_load, frustum_ptr + offsetof(FrustumParams, far_clip));
                frame.sub_xmm2_mem(memory.load32(wq_m1_nf5_near_load, frustum_ptr + offsetof(FrustumParams, near_clip)));
                frame.mul_xmm2_mem(memory.load32(wq_m1_nf5_scale_u_load, const_jitter_scale_u_addr));
                (void)memory.load32(wq_m1_nf5_w_x_load, out_c + offsetof(ShaderLightConstants, proj_w) + 0x00u);
                memory.store32(out_wq_m1_nf5_q_x_store, out_c + offsetof(ShaderLightConstants, proj_q) + 0x00u,
                    frame.wq_m1_nf5_scale_q_x());
                memory.store32(out_wq_m1_nf5_q_y_store, out_c + offsetof(ShaderLightConstants, proj_q) + 0x04u,
                    frame.wq_m1_nf5_scale_q_y(memory.load32(wq_m1_nf5_w_y_load, out_c + offsetof(ShaderLightConstants, proj_w) + 0x04u)));
                (void)memory.load32(wq_m1_nf5_w_z_load, out_c + offsetof(ShaderLightConstants, proj_w) + 0x08u);
                memory.store32(out_wq_m1_nf5_q_z_store, out_c + offsetof(ShaderLightConstants, proj_q) + 0x08u,
                    frame.mul_xmm1_xmm2());
                (void)memory.load32(wq_m1_nf5_near_bias_load, geom + offsetof(LightGeometry, near_bias));
                const std::uint32_t qw = frame.wq_m1_nf5_compute_qw(
                    memory.load32(wq_m1_nf5_bias_const_load, const_frustum_bias_addr));
                memory.store32(out_wq_m1_q_w_store, out_c + offsetof(ShaderLightConstants, proj_q) + 0x0cu, qw);
            }
        }
    }

    // Copy proj_u and proj_v to caller output buffers, then apply UV scroll.
    const std::uint32_t plane_u = memory.load32(arg_out_plane_u_load, frame.local(0x8cu));
    const std::uint32_t out_u = frame.set_ecx_esi_proj_u(out_c);
    memory.store32(copy_u0_store, plane_u + 0x00u, memory.load32(copy_u0_load, out_u + 0x00u));
    memory.store32(copy_u1_store, plane_u + 0x04u, memory.load32(copy_u1_load, out_u + 0x04u));
    memory.store32(copy_u2_store, plane_u + 0x08u, memory.load32(copy_u2_load, out_u + 0x08u));
    memory.store32(copy_u3_store, plane_u + 0x0cu, memory.load32(copy_u3_load, out_u + 0x0cu));

    const std::uint32_t plane_v = memory.load32(arg_out_plane_v_load, frame.local(0x90u));
    const std::uint32_t out_v = frame.set_edx_edi_proj_v(out_c);
    memory.store32(copy_v0_store, plane_v + 0x00u, memory.load32(copy_v0_load, out_v + 0x00u));
    memory.store32(copy_v1_store, plane_v + 0x04u, memory.load32(copy_v1_load, out_v + 0x04u));
    memory.store32(copy_v2_store, plane_v + 0x08u, memory.load32(copy_v2_load, out_v + 0x08u));
    memory.store32(copy_v3_store, plane_v + 0x0cu, memory.load32(copy_v3_load, out_v + 0x0cu));

    (void)memory.load32(uv_off_u_load, xform_ptr + offsetof(LightTransform, uv_offset_u));
    (void)memory.load32(uv_u_wx_load, out_c + offsetof(ShaderLightConstants, proj_w) + 0x00u);
    frame.mul_xmm1_xmm2_void();
    memory.store32(uv_u_ux_store, out_u + 0x00u, frame.add_xmm1_mem(memory.load32(uv_u_ux_load, out_u + 0x00u)));
    (void)memory.load32(uv_u_wy_load, out_c + offsetof(ShaderLightConstants, proj_w) + 0x04u);
    frame.mul_xmm1_xmm2_void();
    memory.store32(uv_u_uy_store, out_u + 0x04u, frame.add_xmm1_mem(memory.load32(uv_u_uy_load, out_u + 0x04u)));
    (void)memory.load32(uv_u_wz_load, out_c + offsetof(ShaderLightConstants, proj_w) + 0x08u);
    frame.mul_xmm1_xmm2_void();
    memory.store32(uv_u_uz_store, out_u + 0x08u, frame.add_xmm1_mem(memory.load32(uv_u_uz_load, out_u + 0x08u)));

    (void)memory.load32(uv_off_v_load, xform_ptr + offsetof(LightTransform, uv_offset_v));
    (void)memory.load32(uv_v_wx_load, out_c + offsetof(ShaderLightConstants, proj_w) + 0x00u);
    const std::uint32_t diff_ptr = memory.load32(arg_diffuse_ptr_load, frame.local(0x7cu));
    frame.mul_xmm1_xmm2_void();
    memory.store32(uv_v_vx_store, out_v + 0x00u, frame.add_xmm1_mem(memory.load32(uv_v_vx_load, out_v + 0x00u)));
    (void)memory.load32(uv_v_wy_load, out_c + offsetof(ShaderLightConstants, proj_w) + 0x04u);
    frame.mul_xmm1_xmm2_void();
    memory.store32(uv_v_vy_store, out_v + 0x04u, frame.add_xmm1_mem(memory.load32(uv_v_vy_load, out_v + 0x04u)));
    (void)memory.load32(uv_v_wz_load, out_c + offsetof(ShaderLightConstants, proj_w) + 0x08u);
    frame.mul_xmm1_xmm2_void();
    const std::uint32_t vz_sum = frame.add_xmm1_mem(memory.load32(uv_v_vz_load, out_v + 0x08u));
    (void)memory.load32(arg_intensity_load, frame.local(0x84u));
    memory.store32(uv_v_vz_store, out_v + 0x08u, vz_sum);

    // Load diffuse & specular RGB, scale by intensity, and pop callee-saved regs.
    memory.store32(local_diff_r_store, frame.local(0x64u), memory.load32(diff_r_load, diff_ptr + 0x00u));
    const std::uint32_t dg = memory.load32(diff_g_load, diff_ptr + 0x04u);
    const std::uint32_t db = memory.load32(diff_b_load, diff_ptr + 0x08u);
    (void)memory.load32(local_diff_r_xmm4_load, frame.local(0x64u));
    memory.store32(local_diff_b_store, frame.local(0x6cu), db);
    const std::uint32_t spec_ptr = memory.load32(arg_specular_ptr_load, frame.local(0x80u));
    (void)memory.load32(local_diff_b_xmm5_load, frame.local(0x6cu));
    memory.store32(local_diff_g_store, frame.local(0x68u), dg);
    const std::uint32_t sr = memory.load32(spec_r_load, spec_ptr + 0x00u);
    (void)memory.load32(local_diff_g_xmm3_load, frame.local(0x68u));
    memory.store32(local_spec_r_store, frame.local(0x34u), sr);
    const std::uint32_t sg = memory.load32(spec_g_load, spec_ptr + 0x04u);
    (void)memory.load32(local_spec_r_xmm1_load, frame.local(0x34u));
    const std::uint32_t sb = memory.load32(spec_b_load, spec_ptr + 0x08u);
    const std::uint32_t sr_scaled = frame.scale_spec_r_and_pop_edi();
    memory.store32(local_spec_g_store, frame.local(0x34u), sg);
    memory.store32(local_spec_b_store, frame.local(0x38u), sb);
    (void)memory.load32(local_spec_b_xmm6_load, frame.local(0x38u));
    memory.store32(local_spec_r_scaled_store, frame.local(0x30u), sr_scaled);
    (void)memory.load32(local_spec_g_xmm1_load, frame.local(0x34u));
    const auto [sg_scaled, sb_scaled] = frame.pop_esi_and_scale_remaining();
    memory.store32(local_spec_g_scaled_store, frame.local(0x30u), sg_scaled);
    memory.store32(local_spec_b_scaled_store, frame.local(0x34u), sb_scaled);
    frame.pop_ebp_ebx_and_compute_max_diff();

    // Compute max specular channel and max overall channel.
    (void)memory.load32(max_spec_b_load, frame.local(0x2cu));
    frame.cmp_max_spec_gb();
    (void)memory.load32(max_spec_r_load, frame.local(0x24u));
    if (!frame.cmp_max_spec_r()) {
        (void)memory.load32(max_spec_g_reload, frame.local(0x28u));
        (void)memory.load32(max_spec_b_reload, frame.local(0x2cu));
        frame.recompute_max_spec_gb();
        (void)memory.load32(max_spec_r_reload, frame.local(0x24u));
    }
    frame.finalize_max_all();

    const std::uint32_t thresh2 = memory.load32(hdr_thresh_2_load, const_hdr_thresh_2_addr);
    if (frame.hdr_above_two(thresh2)) {
        (void)memory.load32(m2_quarter_load, const_quarter_addr);
        (void)memory.load32(m2_one_load, const_one_addr);
        const std::uint32_t dr = frame.m2_clamp_dR_and_start_dG();
        memory.store32(out_m2_diff_r_store, out_c + offsetof(ShaderLightConstants, diffuse_rgb) + 0x00u, dr);
        const std::uint32_t dg2 = frame.m2_finish_dG_and_start_dB();
        memory.store32(out_m2_diff_g_store, out_c + offsetof(ShaderLightConstants, diffuse_rgb) + 0x04u, dg2);
        const std::uint32_t db2 = frame.m2_finish_dB_and_start_sR();
        memory.store32(out_m2_diff_b_store, out_c + offsetof(ShaderLightConstants, diffuse_rgb) + 0x08u, db2);
        memory.store32(out_m2_spec_r_store, out_c + offsetof(ShaderLightConstants, specular_rgb) + 0x00u,
            frame.m2_finish_sR());
        (void)memory.load32(m2_spec_g_load, frame.local(0x28u));
        memory.store32(out_m2_spec_g_store, out_c + offsetof(ShaderLightConstants, specular_rgb) + 0x04u,
            frame.m2_clamp_sG());
        (void)memory.load32(m2_spec_b_load, frame.local(0x2cu));
        const std::uint32_t sb2 = frame.m2_clamp_sB();
        const std::uint32_t sm_ptr = memory.load32(arg_m2_scale_mode_load, frame.local(0x78u));
        memory.store32(out_m2_spec_b_store, out_c + offsetof(ShaderLightConstants, specular_rgb) + 0x08u, sb2);
        memory.store32(out_m2_scale_mode_store, sm_ptr, 2u);
        frame.finish_mode2();
        return;
    }

    (void)memory.load32(hdr_thresh_1_load, const_one_addr);
    if (frame.hdr_above_one()) {
        const std::uint32_t dr = frame.m1_clamp_dR_and_start_dG();
        memory.store32(out_m1_diff_r_store, out_c + offsetof(ShaderLightConstants, diffuse_rgb) + 0x00u, dr);
        const std::uint32_t dg2 = frame.m1_finish_dG_and_start_dB();
        memory.store32(out_m1_diff_g_store, out_c + offsetof(ShaderLightConstants, diffuse_rgb) + 0x04u, dg2);
        const std::uint32_t db2 = frame.m1_finish_dB_and_start_sR();
        memory.store32(out_m1_diff_b_store, out_c + offsetof(ShaderLightConstants, diffuse_rgb) + 0x08u, db2);
        memory.store32(out_m1_spec_r_store, out_c + offsetof(ShaderLightConstants, specular_rgb) + 0x00u,
            frame.m1_finish_sR());
        (void)memory.load32(m1_spec_g_load, frame.local(0x28u));
        memory.store32(out_m1_spec_g_store, out_c + offsetof(ShaderLightConstants, specular_rgb) + 0x04u,
            frame.m1_clamp_sG());
        (void)memory.load32(m1_spec_b_load, frame.local(0x2cu));
        const std::uint32_t sb2 = frame.m1_clamp_sB();
        memory.store32(out_m1_spec_b_store, out_c + offsetof(ShaderLightConstants, specular_rgb) + 0x08u, sb2);
        const std::uint32_t sm_ptr = memory.load32(arg_m1_scale_mode_load, frame.local(0x78u));
        memory.store32(out_m1_scale_mode_store, sm_ptr, 1u);
        frame.finish_mode1();
        return;
    }

    const std::uint32_t dr = frame.m0_clamp_dR_and_start_dG();
    memory.store32(out_m0_diff_r_store, out_c + offsetof(ShaderLightConstants, diffuse_rgb) + 0x00u, dr);
    const std::uint32_t dg2 = frame.m0_finish_dG_and_start_dB();
    memory.store32(out_m0_diff_g_store, out_c + offsetof(ShaderLightConstants, diffuse_rgb) + 0x04u, dg2);
    const std::uint32_t db2 = frame.m0_finish_dB_and_start_sR();
    memory.store32(out_m0_diff_b_store, out_c + offsetof(ShaderLightConstants, diffuse_rgb) + 0x08u, db2);
    memory.store32(out_m0_spec_r_store, out_c + offsetof(ShaderLightConstants, specular_rgb) + 0x00u,
        frame.m0_finish_sR());
    (void)memory.load32(m0_spec_g_load, frame.local(0x28u));
    const std::uint32_t sg2 = frame.m0_clamp_sG();
    (void)memory.load32(m0_spec_b_load, frame.local(0x2cu));
    frame.m0_start_sB();
    memory.store32(out_m0_spec_g_store, out_c + offsetof(ShaderLightConstants, specular_rgb) + 0x04u, sg2);
    const std::uint32_t sb2 = frame.m0_finish_sB();
    const std::uint32_t sm_ptr = memory.load32(arg_m0_scale_mode_load, frame.local(0x78u));
    memory.store32(out_m0_spec_b_store, out_c + offsetof(ShaderLightConstants, specular_rgb) + 0x08u, sb2);
    memory.store32(out_m0_scale_mode_store, sm_ptr, 0u);
    frame.finish_mode0();
}

} // namespace halo2::native_light_constants_pack
