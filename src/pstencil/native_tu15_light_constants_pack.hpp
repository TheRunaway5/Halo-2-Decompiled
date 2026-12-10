#pragma once
// Boundary adapter for GPU light shader constants packer, 49790
// (native_tu15_light_constants_pack_systems.hpp).
// Register args: EAX = out_constants (ShaderLightConstants*), ECX = light_geom
// (LightGeometry*); stack args (8 dwords, RET 32): [esp+4] light_transform,
// [esp+8] light_def, [esp+12] diffuse_rgb, [esp+16] specular_rgb,
// [esp+20] intensity, [esp+24] out_scale_mode, [esp+28] out_plane_u,
// [esp+32] out_plane_v.
// HALO2_REFERENCE_LIGHT_CONSTANTS_PACK=1 restores the translated body.
// HALO2_VERIFY_LIGHT_CONSTANTS_PACK=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "pstencil/native_tu15_light_constants_pack_systems.hpp"
#include <bit>
#include <iterator>
#include <stdexcept>
#include <utility>

namespace halo2::native_light_constants_pack_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_world_leaves_detail::ordered_add_ss;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_light_constants_pack;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_LIGHT_CONSTANTS_PACK");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_LIGHT_CONSTANTS_PACK");
    return value;
}

inline long double x87_fsin(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fsin\n\tfnstsw %1" : "=t"(result), "=m"(status) : "0"(x));
    return result;
#else
    (void)x;
    (void)status;
    throw std::runtime_error("Required TU1.5 FSIN backend unavailable");
#endif
}

inline long double x87_fcos(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fcos\n\tfnstsw %1" : "=t"(result), "=m"(status) : "0"(x));
    return result;
#else
    (void)x;
    (void)status;
    throw std::runtime_error("Required TU1.5 FCOS backend unavailable");
#endif
}

inline std::uint32_t x87_single_spill(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    float result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1"
                 : "=m"(result), "=m"(actual)
                 : "m"(x)
                 : "st");
    status = static_cast<std::uint16_t>((status & ~0x200u) | (actual & 0x200u));
    return std::bit_cast<std::uint32_t>(result);
#else
    (void)x;
    (void)status;
    throw std::runtime_error("Required TU1.5 FSTP32 backend unavailable");
#endif
}

enum Branch : unsigned {
    geom_is_sphere,
    geom_is_frustum,
    jitter_flag5_clear,
    jitter_flag18_clear,
    jitter_enabled,
    alt_fwd_from_frustum,
    alt_fwd_from_transform,
    falloff_mode1_sphere_keep,
    falloff_mode1_frustum_diff,
    falloff_other_sphere,
    falloff_other_frustum,
    origin_written,
    origin_skipped_dir,
    proj_sphere,
    proj_directional,
    proj_frustum,
    wq_other,
    wq_mode1_dir_skip,
    wq_mode1_flag5_set,
    wq_mode1_flag5_clear,
    max_diff_r_wins,
    max_diff_gb_wins,
    max_spec_r_wins,
    max_spec_gb_wins,
    hdr_mode_2,
    hdr_mode_1,
    hdr_mode_0,
    clamp_neg_zero,
    clamp_over_one,
    clamp_in_range,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Light constants pack"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x49793u, 0x497a3u, 0x497a9u, 0x497adu, 0x497b8u, 0x497c1u, 0x497c5u,
    0x497e4u, 0x497e6u, 0x497e9u, 0x497ecu, 0x497f0u, 0x497f4u,
    0x49801u, 0x4980au, 0x4980cu, 0x49810u, 0x49813u, 0x49816u, 0x4981au,
    0x49830u, 0x49839u, 0x4983bu, 0x4983fu, 0x49842u, 0x49845u, 0x49849u,
    0x49856u, 0x4985fu, 0x49861u, 0x49867u, 0x4986du, 0x49871u, 0x49874u,
    0x49877u, 0x4987du, 0x49881u, 0x49887u, 0x4988bu,
    // Jitter (49897..49a26)
    0x49897u, 0x4989du, 0x498a3u, 0x498b0u, 0x498b6u, 0x498c9u, 0x498d6u,
    0x498e7u, 0x498f4u, 0x49905u, 0x4990bu, 0x4990fu, 0x49915u, 0x4991bu,
    0x49923u, 0x49929u, 0x49931u, 0x49937u, 0x49949u, 0x4994fu, 0x49953u,
    0x49959u, 0x4996eu, 0x49974u, 0x49981u, 0x49987u, 0x49994u, 0x4999au,
    0x499a0u, 0x499a8u, 0x499b1u, 0x499b7u, 0x499bdu, 0x499c6u, 0x499ccu,
    0x499d2u, 0x499d8u, 0x499deu, 0x499e4u, 0x499eau, 0x499f0u, 0x499f6u,
    0x499fau, 0x49a00u, 0x49a06u, 0x49a0cu, 0x49a12u, 0x49a18u, 0x49a1eu,
    0x49a26u,
    // Non-jitter (49a31..49a41)
    0x49a31u, 0x49a33u, 0x49a37u, 0x49a3au, 0x49a3du, 0x49a41u,
    // Attenuation (49a45..49a7e)
    0x49a45u, 0x49a49u, 0x49a53u, 0x49a5bu, 0x49a62u, 0x49a6du, 0x49a72u,
    0x49a7eu,
    // Origin (49a84..49ab8)
    0x49a84u, 0x49a89u, 0x49a8du, 0x49a97u, 0x49a99u, 0x49a9du, 0x49aa0u,
    0x49aa3u, 0x49aaau, 0x49aacu, 0x49ab0u, 0x49ab3u, 0x49ab8u,
    // Proj U/V (49abb..49c99)
    0x49abbu,
    0x49ac4u, 0x49ac9u, 0x49ad1u, 0x49ad6u, 0x49adfu, 0x49ae4u, 0x49aedu,
    0x49af2u, 0x49afbu, 0x49b00u, 0x49b09u, 0x49b0eu, 0x49b17u, 0x49b1cu,
    0x49b21u,
    0x49b34u, 0x49b3au, 0x49b40u, 0x49b6eu, 0x49b7bu, 0x49b85u, 0x49b92u,
    0x49ba0u, 0x49ba6u, 0x49baeu, 0x49bb8u, 0x49bbeu, 0x49bc8u, 0x49bd0u,
    0x49bddu, 0x49be7u, 0x49befu, 0x49bf4u, 0x49bfeu, 0x49c08u, 0x49c1au,
    0x49c20u, 0x49c26u, 0x49c30u, 0x49c43u, 0x49c4cu, 0x49c51u, 0x49c5bu,
    0x49c63u, 0x49c69u, 0x49c75u, 0x49c7au, 0x49c84u, 0x49c89u, 0x49c8eu,
    0x49c95u, 0x49c99u,
    // Proj W/Q (49ca1..49dcc)
    0x49ca1u, 0x49ca5u,
    0x49cafu, 0x49cb9u, 0x49cbeu, 0x49cccu, 0x49cd1u, 0x49cdau, 0x49cdfu,
    0x49ce4u, 0x49ce6u, 0x49ce9u, 0x49cecu, 0x49cefu, 0x49cf2u,
    0x49d08u, 0x49d14u, 0x49d18u, 0x49d1du, 0x49d26u, 0x49d2bu, 0x49d34u,
    0x49d39u, 0x49d3eu, 0x49d47u, 0x49d4cu,
    0x49d51u, 0x49d57u, 0x49d59u, 0x49d64u, 0x49d66u, 0x49d69u, 0x49d6cu,
    0x49d6fu,
    0x49d74u, 0x49d79u, 0x49d7eu, 0x49d86u, 0x49d93u, 0x49d9bu, 0x49da0u,
    0x49da5u, 0x49daeu, 0x49db3u, 0x49db8u, 0x49dccu,
    // Plane copy + UV + color fetch (49dd1..49f13)
    0x49dd1u, 0x49dddu, 0x49ddfu, 0x49de1u, 0x49de4u, 0x49de7u, 0x49deau,
    0x49dedu, 0x49df0u,
    0x49df3u, 0x49dffu, 0x49e01u, 0x49e03u, 0x49e06u, 0x49e09u, 0x49e0cu,
    0x49e0fu, 0x49e12u,
    0x49e15u, 0x49e1au, 0x49e23u, 0x49e27u, 0x49e2bu, 0x49e34u, 0x49e39u,
    0x49e3eu, 0x49e47u, 0x49e4cu,
    0x49e51u, 0x49e56u, 0x49e5bu, 0x49e63u, 0x49e67u, 0x49e6bu, 0x49e74u,
    0x49e79u, 0x49e7eu, 0x49e87u, 0x49e8cu, 0x49e95u,
    0x49e9au, 0x49e9cu, 0x49ea0u, 0x49ea3u, 0x49ea6u, 0x49eacu, 0x49eb0u,
    0x49eb7u, 0x49ebdu, 0x49ec1u, 0x49ec3u, 0x49ec9u, 0x49ecdu, 0x49ed0u,
    0x49ed6u, 0x49edeu, 0x49ee2u, 0x49ee6u, 0x49eecu, 0x49ef2u, 0x49f0du,
    0x49f13u,
    // HDR max + modes 2/1/0 (49f3b..4a1c2)
    0x49f3bu, 0x49f49u, 0x49f59u, 0x49f5fu, 0x49f6du, 0x49f7bu,
    0x49f88u, 0x49f90u, 0x49fb5u, 0x49fd0u, 0x49feeu, 0x4a002u, 0x4a007u,
    0x4a023u, 0x4a028u, 0x4a042u, 0x4a046u, 0x4a04bu,
    0x4a057u, 0x4a085u, 0x4a0a0u, 0x4a0beu, 0x4a0d2u, 0x4a0d7u, 0x4a0f3u,
    0x4a0f8u, 0x4a112u, 0x4a117u, 0x4a11bu,
    0x4a13cu, 0x4a153u, 0x4a16au, 0x4a181u, 0x4a186u, 0x4a19eu, 0x4a1a7u,
    0x4a1b9u, 0x4a1bdu, 0x4a1c2u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline std::uint32_t sextend16(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
}

template<class State>
struct Adapter : Port<State> {
    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace)
        : Port<State>(state, cursor, trace, {}) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        auto &x = this->s.xmm;
        using enum Access;
        switch (access) {
        case init_range_num_load:
        case jit_range_num_restore_load:
        case sph_basis_x_load:
        case sph_basis_y_load:
        case sph_basis_z_load:
        case sph_up_x_load:
        case sph_up_y_load:
        case sph_up_z_load:
        case wq_m1_fwd_y_load:
        case wq_m1_fwd_z_load:
        case wq_m1_near_clip_load:
        case wq_m1_f5_const_one_load:
        case wq_m1_nf5_w_x_load:
        case wq_m1_nf5_w_z_load:
        case wq_m1_nf5_near_bias_load:
        case uv_u_wx_load:
        case uv_u_wy_load:
        case uv_u_wz_load:
        case uv_v_wx_load:
        case uv_v_wy_load:
        case uv_v_wz_load:
        case local_spec_r_xmm1_load:
        case local_spec_g_xmm1_load:
        case max_spec_r_load:
        case max_spec_g_reload:
        case max_spec_r_reload:
        case m0_spec_b_load:
            x[1] = _mm_set_ss(fp_math::f(value));
            break;
        case local_fwd_z_xmm3_load:
        case jit_fwd_z_restore_load:
        case fru_alt_fwd_z_load:
        case fru_left_y_load:
        case fru_fwd_z_restore_load:
        case local_diff_g_xmm3_load:
            x[3] = _mm_set_ss(fp_math::f(value));
            break;
        case local_fwd_x_xmm2_load:
        case jit_fwd_x_restore_load:
        case fru_alt_fwd_x_load:
        case fru_fwd_x_restore_load:
        case wq_other_fwd_y_load:
        case wq_m1_nf5_far_load:
        case uv_off_u_load:
        case uv_off_v_load:
        case arg_intensity_load:
        case max_spec_b_load:
        case max_spec_b_reload:
        case m2_spec_g_load:
        case m2_spec_b_load:
        case m1_spec_g_load:
        case m1_spec_b_load:
        case m0_spec_g_load:
            x[2] = _mm_set_ss(fp_math::f(value));
            break;
        case local_up_x_xmm7_load:
        case fru_left_x_load:
        case fru_left_z_load2:
        case fru_fwd_z_xmm7_load:
        case fru_half_xmm7_load:
        case nonfru_half_xmm7_load:
        case m2_one_load:
            x[7] = _mm_set_ss(fp_math::f(value));
            break;
        case local_up_y_xmm4_load:
        case fru_alt_fwd_z_load2:
        case local_diff_r_xmm4_load:
            x[4] = _mm_set_ss(fp_math::f(value));
            break;
        case local_up_z_xmm6_load:
        case fru_alt_fwd_x_load2:
        case fru_alt_fwd_z_load3:
        case fru_range_num_w_load:
        case fru_range_num_h_load:
        case local_spec_b_xmm6_load:
        case m2_quarter_load:
        case hdr_thresh_1_load:
            x[6] = _mm_set_ss(fp_math::f(value));
            break;
        case jit_fwd_y_xmm5_load:
        case jit_inv_range_xmm5_load:
        case fru_alt_fwd_y_load:
        case fru_inv_range_xmm5_load:
        case local_diff_b_xmm5_load:
            x[5] = _mm_set_ss(fp_math::f(value));
            break;
        case jit_sin_v_xmm0_load:
        case jit_sin_u_xmm0_load:
        case sphere_radius_load:
        case frustum_far_other_load:
        case frustum_far_mode1_load:
        case orig_const_one_load:
            x[0] = _mm_set_ss(fp_math::f(value));
            break;
        case arg_def_jitter_load:
        case src_origin_x_load:
        case arg_xform_fwd_load:
        case src_fwd_z_load:
        case arg_xform_alt_fwd_load:
        case src_alt_fwd_z_load:
        case arg_xform_up_load:
        case src_up_z_load:
        case nojit_left_x_load:
        case nojit_left_y_load:
        case arg_def_falloff_load:
        case orig_local_x_load1:
        case orig_local_z_load1:
        case orig_local_x_load2:
        case orig_local_z_load2:
        case arg_def_wq_load:
        case wq_other_zero_vec_ptr_load:
        case wq_other_zvec_z_load:
        case wq_m1_f5_zvec_ptr_load:
        case wq_m1_f5_zvec_z_load:
        case arg_out_plane_u_load:
        case diff_r_load:
        case diff_g_load:
        case spec_r_load:
        case spec_g_load:
        case arg_m2_scale_mode_load:
            gp[edx] = value;
            break;
        case def_flags_jitter_load:
        case src_origin_z_load:
        case src_fwd_x_load:
        case src_fwd_y_load:
        case src_alt_fwd_x_load:
        case src_alt_fwd_y_load:
        case src_up_x_load:
        case src_up_y_load:
        case nojit_left_z_load:
        case local_sphere_ptr_falloff_load:
        case geom_type_proj_load:
        case arg_diffuse_ptr_load:
        case diff_b_load:
        case arg_specular_ptr_load:
        case spec_b_load:
        case arg_m0_scale_mode_load:
            gp[ecx] = value;
            break;
        case src_origin_y_load:
        case jit_origin_y_ebp_load:
        case sph_arg_xform_load:
        case fru_arg_xform_load:
        case dir_arg_xform_load:
            gp[ebp] = value;
            break;
        case def_falloff_mode_load:
            gp[edx] = sextend16(value);
            break;
        case def_falloff_wq_load:
            gp[ecx] = sextend16(value);
            break;
        case wq_other_zvec_x_load:
        case wq_other_zvec_y_load:
        case wq_m1_f5_zvec_x_load:
        case wq_m1_f5_zvec_y_load:
        case copy_u3_load:
        case arg_out_plane_v_load:
            gp[esi] = value;
            break;
        case copy_u0_load:
        case copy_u1_load:
        case copy_u2_load:
        case copy_v3_load:
            gp[edi] = value;
            break;
        case copy_v0_load:
        case copy_v1_load:
        case copy_v2_load:
            gp[ebx] = value;
            break;
        case arg_m1_scale_mode_load:
            gp[eax] = value;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t ebp_val() const { return this->gp[ebp]; }
    std::uint32_t xmm0_bits() const { return fp_math::u(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t xmm5_bits() const { return fp_math::u(_mm_cvtss_f32(this->s.xmm[5])); }

    std::uint32_t open_frame() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::frame_size, 4);
        return this->gp[eax];
    }

    std::uint32_t save_regs_and_init(std::uint32_t) {
        auto &gp = this->gp;
        this->push(0x4979bu, gp[ebx]);
        this->push(0x4979cu, gp[ebp]);
        this->push(0x4979du, gp[esi]);
        this->push(0x4979eu, gp[edi]);
        gp[edi] = this->flags.logic(0u, 4);
        gp[esi] = gp[ecx];
        return gp[esi];
    }

    void cmp_geom_type_zero(std::uint32_t gtype16) {
        this->flags.minus(gtype16 & 0xffffu, this->gp[edi] & 0xffffu, 2);
        this->s.xmm[5] = this->s.xmm[1];
    }

    bool geom_is_sphere() {
        if (this->flags.zf) {
            this->reached(Branch::geom_is_sphere);
            return true;
        }
        this->reached(Branch::geom_is_frustum);
        return false;
    }

    std::uint32_t set_sphere_ptr(std::uint32_t geom) {
        this->gp[ecx] = geom + offsetof(logic::LightGeometry, params);
        return this->gp[ecx];
    }

    std::uint32_t set_frustum_ptr(std::uint32_t geom) {
        this->gp[edi] = geom + offsetof(logic::LightGeometry, params);
        return this->gp[edi];
    }

    std::uint32_t select_origin_source(std::uint32_t dflags, std::uint32_t geom) {
        auto &gp = this->gp;
        this->flags.logic((dflags & 0xffu) & logic::def_flag_jitter_lo, 1);
        if (this->flags.zf) {
            this->reached(Branch::jitter_flag5_clear);
            gp[ebx] = (gp[ebx] & 0xffffff00u) | this->flags.logic(0u, 1);
            gp[ecx] = geom + offsetof(logic::LightGeometry, origin_x);
            return gp[ecx];
        }
        this->flags.logic(dflags & logic::def_flag_jitter_hi, 4);
        if (this->flags.zf) {
            this->reached(Branch::jitter_flag18_clear);
            gp[ebx] = (gp[ebx] & 0xffffff00u) | this->flags.logic(0u, 1);
            gp[ecx] = geom + offsetof(logic::LightGeometry, origin_x);
            return gp[ecx];
        }
        this->reached(Branch::jitter_enabled);
        gp[ebx] = (gp[ebx] & 0xffffff00u) | 1u;
        gp[ecx] = logic::global_time_origin_ptr;
        return gp[ecx];
    }

    void test_jitter_flag() { this->flags.logic(this->gp[ebx] & 0xffu, 1); }
    bool jitter_active() const { return !this->flags.zf; }

    std::uint32_t set_edx_global_forward() {
        this->gp[edx] = logic::global_forward_ptr;
        return this->gp[edx];
    }

    std::uint32_t add_xform_forward_off(std::uint32_t xf) {
        this->gp[edx] = this->flags.plus(xf, offsetof(logic::LightTransform, forward), 4);
        return this->gp[edx];
    }

    bool has_frustum_ptr(std::uint32_t frustum_ptr) {
        this->flags.logic(frustum_ptr, 4);
        if (!this->flags.zf) {
            this->reached(Branch::alt_fwd_from_frustum);
            return true;
        }
        this->reached(Branch::alt_fwd_from_transform);
        return false;
    }

    std::uint32_t set_edx_frustum_alt_fwd(std::uint32_t frustum_ptr) {
        this->gp[edx] = frustum_ptr + offsetof(logic::FrustumParams, alt_forward);
        return this->gp[edx];
    }

    std::uint32_t set_edx_global_up() {
        this->gp[edx] = logic::global_up_ptr;
        return this->gp[edx];
    }

    std::uint32_t add_xform_up_off(std::uint32_t xf) {
        this->gp[edx] = this->flags.plus(xf, offsetof(logic::LightTransform, up), 4);
        return this->gp[edx];
    }

    // x87 & SSE jitter helpers (49897..49a2c)
    void x87_push(std::uint32_t bits) {
        this->s.fp.push(fp_math::ext(fp_math::f(bits)));
        this->s.fp.status &= ~0x200u;
    }

    void x87_mul_mem(std::uint32_t bits) {
        this->s.fp.st(0) = fp_math::mul(this->s.fp.st(0), fp_math::ext(fp_math::f(bits)));
    }

    void x87_add_mem(std::uint32_t bits) {
        this->s.fp.st(0) = fp_math::add(this->s.fp.st(0), fp_math::ext(fp_math::f(bits)));
    }

    void x87_fsin() {
        std::uint16_t st = 0;
        this->s.fp.st(0) = native_light_constants_pack_detail::x87_fsin(this->s.fp.st(0), st);
        this->s.fp.status = static_cast<std::uint16_t>((this->s.fp.status & ~0x600u) | (st & 0x600u));
    }

    void x87_fcos() {
        std::uint16_t st = 0;
        this->s.fp.st(0) = native_light_constants_pack_detail::x87_fcos(this->s.fp.st(0), st);
        this->s.fp.status = static_cast<std::uint16_t>((this->s.fp.status & ~0x600u) | (st & 0x600u));
    }

    std::uint32_t x87_spill_pop() {
        const std::uint32_t bits = x87_single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return bits;
    }

    void x87_combine_trig() {
        auto &fp = this->s.fp;
        std::swap(fp.st(0), fp.st(3));
        fp.status &= ~0x200u;
        x87_fsin();
        fp.st(0) = fp_math::mul(fp.st(0), fp.st(1));
        fp.st(0) = fp_math::mul(fp.st(0), fp.st(2));
        fp.st(0) = fp_math::add(fp.st(0), fp.st(3));
    }

    std::uint32_t jit_cross_part1() {
        auto &x = this->s.xmm;
        x[0] = x[7];
        x[0] = ordered_mul_ss(x[0], x[5]);
        return fp_math::u(_mm_cvtss_f32(x[0]));
    }

    std::uint32_t jit_cross_z_and_fsin() {
        auto &x = this->s.xmm;
        x[1] = x[4];
        x[1] = ordered_mul_ss(x[1], x[2]);
        x[0] = _mm_sub_ss(x[0], x[1]);
        x87_fsin();
        return fp_math::u(_mm_cvtss_f32(x[0]));
    }

    std::uint32_t jit_cross_part2() {
        auto &x = this->s.xmm;
        x[0] = x[6];
        x[0] = ordered_mul_ss(x[0], x[2]);
        return fp_math::u(_mm_cvtss_f32(x[0]));
    }

    std::uint32_t jit_cross_y() {
        auto &x = this->s.xmm;
        x[2] = x[7];
        x[2] = ordered_mul_ss(x[2], x[3]);
        x[0] = _mm_sub_ss(x[0], x[2]);
        return fp_math::u(_mm_cvtss_f32(x[0]));
    }

    std::uint32_t jit_cross_part3() {
        auto &x = this->s.xmm;
        x[0] = x[4];
        x[0] = ordered_mul_ss(x[0], x[3]);
        return fp_math::u(_mm_cvtss_f32(x[0]));
    }

    std::uint32_t jit_cross_x() {
        auto &x = this->s.xmm;
        x[3] = x[6];
        x[3] = ordered_mul_ss(x[3], x[5]);
        x[0] = _mm_sub_ss(x[0], x[3]);
        return fp_math::u(_mm_cvtss_f32(x[0]));
    }

    void jit_scale_v_and_cleanup_x87(std::uint32_t scale_bits) {
        auto &x = this->s.xmm;
        auto &fp = this->s.fp;
        x[0] = ordered_mul_ss(x[0], _mm_set_ss(fp_math::f(scale_bits)));
        fp.st(2) = fp.st(0);
        fp.status &= ~0x200u;
        fp.pop();
        x[5] = x[0];
        fp.st(1) = fp.st(0);
        fp.status &= ~0x200u;
        fp.pop();
        x[5] = ordered_mul_ss(x[5], x[7]);
        fp.st(0) = fp.st(0);
        fp.status &= ~0x200u;
        fp.pop();
    }

    std::uint32_t jit_add_xmm5(std::uint32_t bits) {
        auto &x = this->s.xmm;
        x[5] = ordered_add_ss(x[5], _mm_set_ss(fp_math::f(bits)));
        return fp_math::u(_mm_cvtss_f32(x[5]));
    }

    void jit_mul_up_y() {
        auto &x = this->s.xmm;
        x[5] = x[4];
        x[5] = ordered_mul_ss(x[5], x[0]);
    }

    void jit_mul_up_z() {
        auto &x = this->s.xmm;
        x[5] = x[6];
        x[5] = ordered_mul_ss(x[5], x[0]);
    }

    void jit_mul_xmm0(std::uint32_t bits) {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], _mm_set_ss(fp_math::f(bits)));
    }

    void jit_scale_cross(std::uint32_t bits) {
        auto &x = this->s.xmm;
        x[5] = x[0];
        x[5] = ordered_mul_ss(x[5], _mm_set_ss(fp_math::f(bits)));
    }

    std::uint32_t jit_sub_xmm1(std::uint32_t bits) {
        this->s.xmm[1] = _mm_sub_ss(this->s.xmm[1], _mm_set_ss(fp_math::f(bits)));
        return fp_math::u(_mm_cvtss_f32(this->s.xmm[1]));
    }

    std::uint32_t jit_sub_xmm2(std::uint32_t bits) {
        this->s.xmm[2] = _mm_sub_ss(this->s.xmm[2], _mm_set_ss(fp_math::f(bits)));
        return fp_math::u(_mm_cvtss_f32(this->s.xmm[2]));
    }

    std::uint32_t jit_sub_xmm3(std::uint32_t bits) {
        this->s.xmm[3] = _mm_sub_ss(this->s.xmm[3], _mm_set_ss(fp_math::f(bits)));
        return fp_math::u(_mm_cvtss_f32(this->s.xmm[3]));
    }

    std::uint32_t jit_add_xmm0(std::uint32_t bits) {
        this->s.xmm[0] = ordered_add_ss(this->s.xmm[0], _mm_set_ss(fp_math::f(bits)));
        return fp_math::u(_mm_cvtss_f32(this->s.xmm[0]));
    }

    std::uint32_t set_ecx_geom_basis(std::uint32_t geom) {
        this->gp[ecx] = geom + offsetof(logic::LightGeometry, basis_x);
        return this->gp[ecx];
    }

    // Attenuation helpers (49a45..49a84)
    bool falloff_mode_is_one(std::uint32_t) {
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, true);
        return this->flags.zf;
    }

    bool has_frustum_for_falloff(std::uint32_t frustum_ptr) {
        this->flags.logic(frustum_ptr, 4);
        if (this->flags.zf) {
            this->reached(Branch::falloff_mode1_sphere_keep);
            return false;
        }
        this->reached(Branch::falloff_mode1_frustum_diff);
        return true;
    }

    void sub_xmm0_mem(std::uint32_t bits) {
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], _mm_set_ss(fp_math::f(bits)));
    }

    bool has_sphere_for_falloff(std::uint32_t sp) {
        this->flags.logic(sp, 4);
        if (!this->flags.zf) {
            this->reached(Branch::falloff_other_sphere);
            return true;
        }
        this->reached(Branch::falloff_other_frustum);
        return false;
    }

    std::uint32_t div_range_num_into_xmm5() {
        auto &x = this->s.xmm;
        x[5] = x[1];
        x[5] = _mm_div_ss(x[5], x[0]);
        return fp_math::u(_mm_cvtss_f32(x[5]));
    }

    // Origin output helpers (49a84..49abb)
    bool geom_type_not_directional(std::uint32_t gtype) {
        this->flags.minus(gtype, 1u, 4);
        if (this->flags.zf) {
            this->reached(Branch::origin_skipped_dir);
            return false;
        }
        this->reached(Branch::origin_written);
        return true;
    }

    void copy_out_to_ecx(std::uint32_t out_c) { this->gp[ecx] = out_c; }
    void set_ecx_origin_b(std::uint32_t out_c) { this->gp[ecx] = out_c + offsetof(logic::ShaderLightConstants, origin_b); }

    // Proj U/V helpers (49abb..49ca1)
    bool proj_type_is_sphere(std::uint32_t gtype) {
        this->flags.logic(gtype, 4);
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        if (this->flags.zf) {
            this->reached(Branch::proj_sphere);
            return true;
        }
        return false;
    }

    bool proj_type_is_directional(std::uint32_t gtype) {
        this->flags.minus(gtype, 1u, 4);
        if (this->flags.zf) {
            this->reached(Branch::proj_directional);
            return true;
        }
        this->reached(Branch::proj_frustum);
        return false;
    }

    std::uint32_t mul_xmm1_xmm5() {
        auto &x = this->s.xmm;
        x[1] = ordered_mul_ss(x[1], x[5]);
        return fp_math::u(_mm_cvtss_f32(x[1]));
    }

    void fru_cross_u_part1() {
        auto &x = this->s.xmm;
        x[0] = x[4];
        x[0] = ordered_mul_ss(x[0], x[2]);
        x[1] = x[5];
        x[1] = ordered_mul_ss(x[1], x[7]);
        x[0] = _mm_sub_ss(x[0], x[1]);
        x[1] = x[3];
        x[3] = ordered_mul_ss(x[3], x[4]);
        x[1] = ordered_mul_ss(x[1], x[7]);
        x[7] = x[6];
        x[7] = ordered_mul_ss(x[7], x[2]);
        x[1] = _mm_sub_ss(x[1], x[7]);
    }

    void fru_cross_u_part2() {
        auto &x = this->s.xmm;
        x[2] = x[5];
        x[2] = ordered_mul_ss(x[2], x[6]);
    }

    void fru_cross_u_part3() {
        auto &x = this->s.xmm;
        x[2] = _mm_sub_ss(x[2], x[3]);
    }

    void fru_cross_v_part1(std::uint32_t left_z_bits) {
        auto &x = this->s.xmm;
        x[3] = ordered_mul_ss(x[3], x[6]);
        x[4] = x[5];
        x[5] = ordered_mul_ss(x[5], _mm_set_ss(fp_math::f(left_z_bits)));
        x[4] = ordered_mul_ss(x[4], x[7]);
        x[3] = _mm_sub_ss(x[3], x[4]);
    }

    void fru_cross_v_part2() {
        auto &x = this->s.xmm;
        x[4] = ordered_mul_ss(x[4], x[7]);
    }

    void fru_cross_v_part3() {
        auto &x = this->s.xmm;
        x[7] = ordered_mul_ss(x[7], x[6]);
    }

    void fru_cross_v_part4(std::uint32_t left_y_bits) {
        auto &x = this->s.xmm;
        x[6] = ordered_mul_ss(x[6], _mm_set_ss(fp_math::f(left_y_bits)));
        x[5] = _mm_sub_ss(x[5], x[6]);
    }

    void fru_div_fov(std::uint32_t fov_bits) {
        this->s.xmm[6] = _mm_div_ss(this->s.xmm[6], _mm_set_ss(fp_math::f(fov_bits)));
    }

    void fru_scale_u_and_add_x(std::uint32_t fwd_x_bits) {
        auto &x = this->s.xmm;
        x[0] = ordered_mul_ss(x[0], x[6]);
        x[2] = ordered_mul_ss(x[2], x[6]);
        x[2] = ordered_add_ss(x[2], _mm_set_ss(fp_math::f(fwd_x_bits)));
        x[1] = ordered_mul_ss(x[1], x[6]);
    }

    void fru_add_u_y_and_finish_v_z(std::uint32_t fwd_y_bits) {
        auto &x = this->s.xmm;
        x[1] = ordered_add_ss(x[1], _mm_set_ss(fp_math::f(fwd_y_bits)));
        x[4] = _mm_sub_ss(x[4], x[7]);
    }

    void fru_scale_v_x_add(std::uint32_t fwd_x_bits) {
        auto &x = this->s.xmm;
        x[5] = ordered_mul_ss(x[5], x[6]);
        x[5] = ordered_add_ss(x[5], _mm_set_ss(fp_math::f(fwd_x_bits)));
    }

    void fru_scale_v_yz_add(std::uint32_t fwd_y_bits) {
        auto &x = this->s.xmm;
        x[3] = ordered_mul_ss(x[3], x[6]);
        x[0] = ordered_add_ss(x[0], x[7]);
        x[4] = ordered_mul_ss(x[4], x[6]);
        x[4] = ordered_add_ss(x[4], _mm_set_ss(fp_math::f(fwd_y_bits)));
    }

    void fru_add_xmm3_xmm7() {
        auto &x = this->s.xmm;
        x[3] = ordered_add_ss(x[3], x[7]);
    }

    std::uint32_t fru_scale_half_u_z() {
        auto &x = this->s.xmm;
        x[6] = x[5];
        x[6] = ordered_mul_ss(x[6], x[7]);
        x[0] = ordered_mul_ss(x[0], x[6]);
        return fp_math::u(_mm_cvtss_f32(x[0]));
    }

    std::uint32_t fru_scale_u_x() {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(x[2], x[6]);
        return fp_math::u(_mm_cvtss_f32(x[2]));
    }

    std::uint32_t fru_scale_u_y() {
        auto &x = this->s.xmm;
        x[1] = ordered_mul_ss(x[1], x[6]);
        return fp_math::u(_mm_cvtss_f32(x[1]));
    }

    std::uint32_t fru_scale_v_x(std::uint32_t tmp_bits) {
        auto &x = this->s.xmm;
        x[0] = x[6];
        x[0] = ordered_mul_ss(x[0], _mm_set_ss(fp_math::f(tmp_bits)));
        return fp_math::u(_mm_cvtss_f32(x[0]));
    }

    std::uint32_t fru_zero_xmm0_and_scale_v_z() {
        auto &x = this->s.xmm;
        x[0] = _mm_xor_ps(x[0], x[0]);
        x[3] = ordered_mul_ss(x[3], x[6]);
        return fp_math::u(_mm_cvtss_f32(x[3]));
    }

    std::uint32_t fru_scale_v_y() {
        auto &x = this->s.xmm;
        x[4] = ordered_mul_ss(x[4], x[6]);
        return fp_math::u(_mm_cvtss_f32(x[4]));
    }

    // Proj W/Q helpers (49ca1..49dd1)
    bool wq_falloff_is_one(std::uint32_t) {
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, true);
        if (this->flags.zf) return true;
        this->reached(Branch::wq_other);
        return false;
    }

    std::uint32_t mul_xmm2_xmm5() {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(x[2], x[5]);
        return fp_math::u(_mm_cvtss_f32(x[2]));
    }

    std::pair<std::uint32_t, std::uint32_t> mul_xmm2_xmm3_by_xmm5() {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(x[2], x[5]);
        x[3] = ordered_mul_ss(x[3], x[5]);
        return {fp_math::u(_mm_cvtss_f32(x[2])), fp_math::u(_mm_cvtss_f32(x[3]))};
    }

    std::uint32_t mul_xmm5_xmm7() {
        auto &x = this->s.xmm;
        x[5] = ordered_mul_ss(x[5], x[7]);
        return fp_math::u(_mm_cvtss_f32(x[5]));
    }

    void set_ecx_proj_q(std::uint32_t out_c) {
        this->gp[ecx] = out_c + offsetof(logic::ShaderLightConstants, proj_q);
    }

    std::uint32_t select_wq_m1_fwd_src(std::uint32_t xform_ptr) {
        this->flags.logic(this->gp[ebx] & 0xffu, 1);
        this->gp[ecx] = logic::global_forward_ptr;
        if (this->flags.zf) {
            this->gp[ecx] = xform_ptr + offsetof(logic::LightTransform, forward);
        }
        return this->gp[ecx];
    }

    bool wq_m1_not_directional(std::uint32_t gtype) {
        this->flags.minus(gtype, 1u, 4);
        if (this->flags.zf) {
            this->reached(Branch::wq_mode1_dir_skip);
            return false;
        }
        return true;
    }

    std::uint32_t wq_m1_mul_xmm5_mem(std::uint32_t bits) {
        auto &x = this->s.xmm;
        x[1] = x[5];
        x[1] = ordered_mul_ss(x[1], _mm_set_ss(fp_math::f(bits)));
        return fp_math::u(_mm_cvtss_f32(x[1]));
    }

    std::uint32_t wq_m1_add_bias_mul_xmm5(std::uint32_t bias_bits) {
        auto &x = this->s.xmm;
        x[1] = ordered_add_ss(x[1], _mm_set_ss(fp_math::f(bias_bits)));
        x[1] = ordered_mul_ss(x[1], x[5]);
        return fp_math::u(_mm_cvtss_f32(x[1]));
    }

    bool wq_m1_def_flag5_set(std::uint32_t def_b) {
        this->flags.logic((def_b & 0xffu) & logic::def_flag_jitter_lo, 1);
        if (this->flags.zf) {
            this->reached(Branch::wq_mode1_flag5_clear);
            return false;
        }
        this->reached(Branch::wq_mode1_flag5_set);
        return true;
    }

    void sub_xmm2_mem(std::uint32_t bits) {
        this->s.xmm[2] = _mm_sub_ss(this->s.xmm[2], _mm_set_ss(fp_math::f(bits)));
    }

    void mul_xmm2_mem(std::uint32_t bits) {
        this->s.xmm[2] = ordered_mul_ss(this->s.xmm[2], _mm_set_ss(fp_math::f(bits)));
    }

    std::uint32_t wq_m1_nf5_scale_q_x() {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(x[2], x[7]);
        x[1] = ordered_mul_ss(x[1], x[2]);
        return fp_math::u(_mm_cvtss_f32(x[1]));
    }

    std::uint32_t wq_m1_nf5_scale_q_y(std::uint32_t wy_bits) {
        auto &x = this->s.xmm;
        x[1] = x[2];
        x[1] = ordered_mul_ss(x[1], _mm_set_ss(fp_math::f(wy_bits)));
        return fp_math::u(_mm_cvtss_f32(x[1]));
    }

    std::uint32_t mul_xmm1_xmm2() {
        auto &x = this->s.xmm;
        x[1] = ordered_mul_ss(x[1], x[2]);
        return fp_math::u(_mm_cvtss_f32(x[1]));
    }

    std::uint32_t wq_m1_nf5_compute_qw(std::uint32_t bias_c_bits) {
        auto &x = this->s.xmm;
        x[1] = ordered_add_ss(x[1], _mm_set_ss(fp_math::f(bias_c_bits)));
        x[1] = ordered_mul_ss(x[1], x[2]);
        x[1] = ordered_mul_ss(x[1], x[5]);
        x[1] = ordered_add_ss(x[1], x[7]);
        return fp_math::u(_mm_cvtss_f32(x[1]));
    }

    // Plane copy + UV + color helpers (49dd1..49f3b)
    std::uint32_t set_ecx_esi_proj_u(std::uint32_t out_c) {
        this->gp[ecx] = out_c + offsetof(logic::ShaderLightConstants, proj_u);
        this->gp[esi] = this->gp[ecx];
        return this->gp[ecx];
    }

    std::uint32_t set_edx_edi_proj_v(std::uint32_t out_c) {
        this->gp[edx] = out_c + offsetof(logic::ShaderLightConstants, proj_v);
        this->gp[edi] = this->gp[edx];
        return this->gp[edx];
    }

    void mul_xmm1_xmm2_void() {
        auto &x = this->s.xmm;
        x[1] = ordered_mul_ss(x[1], x[2]);
    }

    std::uint32_t add_xmm1_mem(std::uint32_t bits) {
        auto &x = this->s.xmm;
        x[1] = ordered_add_ss(x[1], _mm_set_ss(fp_math::f(bits)));
        return fp_math::u(_mm_cvtss_f32(x[1]));
    }

    std::uint32_t scale_spec_r_and_pop_edi() {
        auto &x = this->s.xmm;
        x[1] = ordered_mul_ss(x[1], x[2]);
        this->gp[edi] = this->pop(0x49eddu);
        return fp_math::u(_mm_cvtss_f32(x[1]));
    }

    std::pair<std::uint32_t, std::uint32_t> pop_esi_and_scale_remaining() {
        auto &x = this->s.xmm;
        this->gp[esi] = this->pop(0x49ef8u);
        x[1] = ordered_mul_ss(x[1], x[2]);
        x[6] = ordered_mul_ss(x[6], x[2]);
        x[4] = ordered_mul_ss(x[4], x[2]);
        x[3] = ordered_mul_ss(x[3], x[2]);
        x[5] = ordered_mul_ss(x[5], x[2]);
        return {fp_math::u(_mm_cvtss_f32(x[1])), fp_math::u(_mm_cvtss_f32(x[6]))};
    }

    void pop_ebp_ebx_and_compute_max_diff() {
        auto &x = this->s.xmm;
        this->gp[ebp] = this->pop(0x49f19u);
        this->flags.scalar_compare(x[3], x[5], false);
        this->gp[ebx] = this->pop(0x49f1du);
        x[2] = x[3];
        if (this->flags.cf || this->flags.zf) x[2] = x[5];
        this->flags.scalar_compare(x[4], x[2], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->reached(Branch::max_diff_r_wins);
            x[6] = x[4];
        } else {
            this->reached(Branch::max_diff_gb_wins);
            this->flags.scalar_compare(x[3], x[5], false);
            x[6] = x[3];
            if (this->flags.cf || this->flags.zf) x[6] = x[5];
        }
    }

    void cmp_max_spec_gb() {
        auto &x = this->s.xmm;
        this->flags.scalar_compare(x[1], x[2], false);
        if (!this->flags.cf && !this->flags.zf) x[2] = x[1];
    }

    bool cmp_max_spec_r() {
        auto &x = this->s.xmm;
        this->flags.scalar_compare(x[1], x[2], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->reached(Branch::max_spec_r_wins);
            x[2] = x[1];
            return true;
        }
        this->reached(Branch::max_spec_gb_wins);
        return false;
    }

    void recompute_max_spec_gb() {
        auto &x = this->s.xmm;
        this->flags.scalar_compare(x[1], x[2], false);
        if (!this->flags.cf && !this->flags.zf) x[2] = x[1];
    }

    void finalize_max_all() {
        auto &x = this->s.xmm;
        this->flags.scalar_compare(x[6], x[2], false);
        if (!this->flags.cf && !this->flags.zf) x[2] = x[6];
    }

    bool hdr_above_two(std::uint32_t thresh2_bits) {
        this->flags.scalar_compare(this->s.xmm[2], _mm_set_ss(fp_math::f(thresh2_bits)), false);
        if (this->flags.cf || this->flags.zf) return false;
        this->reached(Branch::hdr_mode_2);
        return true;
    }

    bool hdr_above_one() {
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[6], false);
        if (this->flags.cf || this->flags.zf) {
            this->reached(Branch::hdr_mode_0);
            return false;
        }
        this->reached(Branch::hdr_mode_1);
        return true;
    }

    // Clamp register `val` in-place to [xmm[0]=0.0, hi_reg] with exact comiss semantics.
    void finish_clamp_inplace(unsigned reg, unsigned hi_reg) {
        auto &x = this->s.xmm;
        if (!this->flags.cf && !this->flags.zf) {
            this->reached(Branch::clamp_neg_zero);
            x[reg] = x[0];
        } else {
            this->flags.scalar_compare(x[reg], x[hi_reg], false);
            if (!this->flags.cf && !this->flags.zf) {
                this->reached(Branch::clamp_over_one);
                x[reg] = x[hi_reg];
            } else {
                this->reached(Branch::clamp_in_range);
            }
        }
    }

    // Clamp `src_reg` into `xmm[0]` (the final sB channel pattern at 4a032 / 4a102 / 4a1a4).
    std::uint32_t finish_clamp_into_xmm0(unsigned src_reg, unsigned hi_reg) {
        auto &x = this->s.xmm;
        if (!this->flags.cf && !this->flags.zf) {
            this->reached(Branch::clamp_neg_zero);
        } else {
            this->flags.scalar_compare(x[src_reg], x[hi_reg], false);
            x[0] = x[hi_reg];
            if (!this->flags.cf && !this->flags.zf) {
                this->reached(Branch::clamp_over_one);
            } else {
                this->reached(Branch::clamp_in_range);
                x[0] = x[src_reg];
            }
        }
        return fp_math::u(_mm_cvtss_f32(x[0]));
    }

    // Mode 2 (scale by xmm[6]=0.25, upper bound xmm[7]=1.0)
    std::uint32_t m2_clamp_dR_and_start_dG() {
        auto &x = this->s.xmm;
        x[4] = ordered_mul_ss(x[4], x[6]);
        this->flags.scalar_compare(x[0], x[4], false);
        finish_clamp_inplace(4, 7);
        x[3] = ordered_mul_ss(x[3], x[6]);
        this->flags.scalar_compare(x[0], x[3], false);
        return fp_math::u(_mm_cvtss_f32(x[4]));
    }
    std::uint32_t m2_finish_dG_and_start_dB() {
        auto &x = this->s.xmm;
        finish_clamp_inplace(3, 7);
        x[5] = ordered_mul_ss(x[5], x[6]);
        this->flags.scalar_compare(x[0], x[5], false);
        return fp_math::u(_mm_cvtss_f32(x[3]));
    }
    std::uint32_t m2_finish_dB_and_start_sR() {
        auto &x = this->s.xmm;
        finish_clamp_inplace(5, 7);
        x[1] = ordered_mul_ss(x[1], x[6]);
        x[2] = x[1];
        this->flags.scalar_compare(x[0], x[2], false);
        return fp_math::u(_mm_cvtss_f32(x[5]));
    }
    std::uint32_t m2_finish_sR() {
        finish_clamp_inplace(2, 7);
        return fp_math::u(_mm_cvtss_f32(this->s.xmm[2]));
    }
    std::uint32_t m2_clamp_sG() {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(x[2], x[6]);
        this->flags.scalar_compare(x[0], x[2], false);
        finish_clamp_inplace(2, 7);
        return fp_math::u(_mm_cvtss_f32(x[2]));
    }
    std::uint32_t m2_clamp_sB() {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(x[2], x[6]);
        this->flags.scalar_compare(x[0], x[2], false);
        return finish_clamp_into_xmm0(2, 7);
    }

    // Mode 1 (scale by xmm[7]=0.5, upper bound xmm[6]=1.0)
    std::uint32_t m1_clamp_dR_and_start_dG() {
        auto &x = this->s.xmm;
        x[4] = ordered_mul_ss(x[4], x[7]);
        this->flags.scalar_compare(x[0], x[4], false);
        finish_clamp_inplace(4, 6);
        x[3] = ordered_mul_ss(x[3], x[7]);
        this->flags.scalar_compare(x[0], x[3], false);
        return fp_math::u(_mm_cvtss_f32(x[4]));
    }
    std::uint32_t m1_finish_dG_and_start_dB() {
        auto &x = this->s.xmm;
        finish_clamp_inplace(3, 6);
        x[5] = ordered_mul_ss(x[5], x[7]);
        this->flags.scalar_compare(x[0], x[5], false);
        return fp_math::u(_mm_cvtss_f32(x[3]));
    }
    std::uint32_t m1_finish_dB_and_start_sR() {
        auto &x = this->s.xmm;
        finish_clamp_inplace(5, 6);
        x[1] = ordered_mul_ss(x[1], x[7]);
        x[2] = x[1];
        this->flags.scalar_compare(x[0], x[2], false);
        return fp_math::u(_mm_cvtss_f32(x[5]));
    }
    std::uint32_t m1_finish_sR() {
        finish_clamp_inplace(2, 6);
        return fp_math::u(_mm_cvtss_f32(this->s.xmm[2]));
    }
    std::uint32_t m1_clamp_sG() {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(x[2], x[7]);
        this->flags.scalar_compare(x[0], x[2], false);
        finish_clamp_inplace(2, 6);
        return fp_math::u(_mm_cvtss_f32(x[2]));
    }
    std::uint32_t m1_clamp_sB() {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(x[2], x[7]);
        this->flags.scalar_compare(x[0], x[2], false);
        return finish_clamp_into_xmm0(2, 6);
    }

    // Mode 0 (unscaled, upper bound xmm[6]=1.0)
    std::uint32_t m0_clamp_dR_and_start_dG() {
        auto &x = this->s.xmm;
        this->flags.scalar_compare(x[0], x[4], false);
        finish_clamp_inplace(4, 6);
        this->flags.scalar_compare(x[0], x[3], false);
        return fp_math::u(_mm_cvtss_f32(x[4]));
    }
    std::uint32_t m0_finish_dG_and_start_dB() {
        auto &x = this->s.xmm;
        finish_clamp_inplace(3, 6);
        this->flags.scalar_compare(x[0], x[5], false);
        return fp_math::u(_mm_cvtss_f32(x[3]));
    }
    std::uint32_t m0_finish_dB_and_start_sR() {
        auto &x = this->s.xmm;
        finish_clamp_inplace(5, 6);
        this->flags.scalar_compare(x[0], x[1], false);
        return fp_math::u(_mm_cvtss_f32(x[5]));
    }
    std::uint32_t m0_finish_sR() {
        auto &x = this->s.xmm;
        if (!this->flags.cf && !this->flags.zf) {
            this->reached(Branch::clamp_neg_zero);
            x[2] = x[0];
        } else {
            this->flags.scalar_compare(x[1], x[6], false);
            x[2] = x[6];
            if (!this->flags.cf && !this->flags.zf) {
                this->reached(Branch::clamp_over_one);
            } else {
                this->reached(Branch::clamp_in_range);
                x[2] = x[1];
            }
        }
        return fp_math::u(_mm_cvtss_f32(x[2]));
    }
    std::uint32_t m0_clamp_sG() {
        auto &x = this->s.xmm;
        this->flags.scalar_compare(x[0], x[2], false);
        finish_clamp_inplace(2, 6);
        return fp_math::u(_mm_cvtss_f32(x[2]));
    }
    void m0_start_sB() {
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
    }
    std::uint32_t m0_finish_sB() {
        return finish_clamp_into_xmm0(1, 6);
    }

    void finish_mode2() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::frame_size, 4);
        this->ret(0x4a054u, 32u);
        this->publish(0x4a054u);
    }

    void finish_mode1() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::frame_size, 4);
        this->ret(0x4a124u, 32u);
        this->publish(0x4a124u);
    }

    void finish_mode0() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::frame_size, 4);
        this->ret(0x4a1cbu, 32u);
        this->publish(0x4a1cbu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::pack_light_constants(memory, *this);
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x49790u, 0x4a1cbu, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State>{v, cursor, trace};
        });
}

} // namespace halo2::native_light_constants_pack_detail
