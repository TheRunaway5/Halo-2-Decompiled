#pragma once
// Boundary adapter for world-point to viewport screen projection, 48AF0.
#include "rendering/effects/native_tu15_lens_query_project_world_point_to_viewport_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_lens_query_project_world_point_to_viewport_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_tu15_leaves::ordered_sum_ss;
namespace logic = halo2::native_lens_query_project_world_point_to_viewport;
using Access = logic::lens_query_project_world_point_to_viewport::Access;
using Outcome = logic::lens_query_project_world_point_to_viewport::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LENS_QUERY_PROJECT_WORLD_POINT_TO_VIEWPORT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LENS_QUERY_PROJECT_WORLD_POINT_TO_VIEWPORT"); return v; }
enum Branch : unsigned { rejected_radius, rejected_behind_clip, projected_visible, branch_count };
static_assert(unsigned(Outcome::projected_visible) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Lens query project world point to viewport"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x48af6u, 0x48afeu, 0x48b08u, 0x48b0fu, 0x48b15u, 0x48b1bu, 0x48b23u, 0x48b27u,
    0x48b2cu, 0x48b32u, 0x48b3cu, 0x48b64u, 0x48b6cu, 0x48b74u, 0x48b8cu, 0x48b98u,
    0x48ba4u, 0x48bacu, 0x48bbcu, 0x48bccu, 0x48bd4u, 0x48be0u, 0x48becu, 0x48bf8u,
    0x48c08u, 0x48c14u, 0x48c1cu, 0x48c2cu, 0x48c3cu, 0x48c44u, 0x48c58u, 0x48c68u,
    0x48c70u, 0x48c78u, 0x48c8bu, 0x48c9bu, 0x48ca3u, 0x48cafu, 0x48cb5u, 0x48cc1u,
    0x48ccdu, 0x48cdcu, 0x48ce2u, 0x48ceeu, 0x48cfau, 0x48d06u, 0x48d12u, 0x48d1eu,
    0x48d32u, 0x48d4bu, 0x48d53u, 0x48d57u, 0x48d87u, 0x48d8du, 0x48d95u, 0x48da9u,
    0x48db3u, 0x48dbfu, 0x48dc4u, 0x48dccu, 0x48dd6u, 0x48de0u, 0x48deau, 0x48df8u,
    0x48dfdu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_rad_y_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    std::uint32_t point_ptr() const { return this->gp[eax]; }
    std::uint32_t out_point_ptr() const { return this->gp[esi]; }
    static __m128 from_bits(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t xmm1_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1])); }
    std::uint32_t xmm6_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[6])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_out_rad_r) this->gp[ebp] = v;
        else if (a == Access::vp_right_r) this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | (v & 0xffffu);
        else if (a == Access::vp_bottom_r) this->gp[edx] = v;
        else if (a == Access::vp_left_r) this->gp[edi] = (this->gp[edi] & ~0xffffu) | (v & 0xffffu);
        else if (a == Access::vp_top_r) this->gp[eax] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(v)));
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter() {
        this->gp[Register::esp] = this->flags.minus(this->gp[Register::esp], 0xcu, 4);
        this->push(0x48af3u, this->gp[ebx]);
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | this->flags.logic(0u, 1);
    }
    bool check_radius_and_push_ebp(std::uint32_t eps1) {
        this->flags.scalar_compare(this->s.xmm[7], from_bits(eps1), false);
        this->push(0x48afdu, this->gp[ebp]);
        return !this->flags.cf && !this->flags.zf;
    }
    void prep_viewport_and_point(std::uint16_t, std::uint32_t vp_bot, std::uint32_t vp_top,
                                 std::uint32_t cam_scale, std::uint32_t px, std::uint32_t py, std::uint32_t pz) {
        this->gp[edx] = this->flags.minus(vp_bot, vp_top, 4);
        this->s.xmm[0] = from_bits(cam_scale);
        this->s.xmm[3] = from_bits(px);
        this->s.xmm[4] = from_bits(py);
        this->s.xmm[5] = from_bits(pz);
        this->push(0x48b31u, this->gp[edi]);
    }
    void compute_width_and_maybe_scale_point(std::uint16_t vp_r, std::uint16_t vp_l, std::uint32_t one_s) {
        const auto w = this->flags.minus(vp_r, vp_l, 2);
        this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | (w & 0xffffu);
        this->flags.scalar_compare(this->s.xmm[0], from_bits(one_s), true);
        const auto ah = static_cast<std::uint8_t>(this->flags.bits() | 2u);
        this->gp[eax] = (this->gp[eax] & ~0xff00u) | (std::uint32_t(ah) << 8u);
        this->flags.logic(ah & 0x44u, 1);
        if (this->flags.pf) {
            this->s.xmm[1] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[3]);
            this->s.xmm[3] = this->s.xmm[1];
            this->s.xmm[1] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[4]);
            this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[5]);
            this->s.xmm[4] = this->s.xmm[1];
            this->s.xmm[5] = this->s.xmm[0];
        }
    }
    bool transform_view_and_clip_yzw(
        std::uint32_t v20, std::uint32_t v10, std::uint32_t v11, std::uint32_t v00, std::uint32_t p21,
        std::uint32_t v21, std::uint32_t v30, std::uint32_t v01, std::uint32_t v22, std::uint32_t v31,
        std::uint32_t v12, std::uint32_t v02, std::uint32_t p11, std::uint32_t p22, std::uint32_t v32,
        std::uint32_t p23, std::uint32_t p01, std::uint32_t p12, std::uint32_t p31, std::uint32_t p02,
        std::uint32_t p24, std::uint32_t p32, std::uint32_t eps_c, std::uint32_t p03, std::uint32_t p00_r,
        std::uint32_t p33) {
        auto &x = this->s.xmm;
        x[0] = ordered_mul_ss(from_bits(v20), x[5]);
        x[1] = ordered_mul_ss(from_bits(v10), x[4]);
        x[2] = ordered_mul_ss(from_bits(v11), x[4]);
        x[0] = ordered_sum_ss(x[0], x[1]);
        x[1] = ordered_mul_ss(from_bits(v00), x[3]);
        x[6] = from_bits(p21);
        x[0] = ordered_sum_ss(x[0], x[1]);
        x[1] = ordered_mul_ss(from_bits(v21), x[5]);
        x[0] = ordered_sum_ss(x[0], from_bits(v30));
        x[1] = ordered_sum_ss(x[1], x[2]);
        x[2] = ordered_mul_ss(from_bits(v01), x[3]);
        x[1] = ordered_sum_ss(x[1], x[2]);
        x[2] = ordered_mul_ss(from_bits(v22), x[5]);
        x[1] = ordered_sum_ss(x[1], from_bits(v31));
        x[5] = ordered_mul_ss(from_bits(v12), x[4]);
        x[4] = ordered_mul_ss(from_bits(v02), x[3]);
        x[3] = ordered_mul_ss(from_bits(p11), x[1]);
        x[2] = ordered_sum_ss(x[2], x[5]);
        x[2] = ordered_sum_ss(x[2], x[4]);
        x[2] = ordered_sum_ss(x[2], from_bits(v32));
        x[4] = from_bits(p23);
        x[5] = ordered_mul_ss(from_bits(p22), x[2]);
        x[5] = ordered_sum_ss(x[5], x[3]);
        x[3] = ordered_mul_ss(from_bits(p01), x[0]);
        x[5] = ordered_sum_ss(x[5], x[3]);
        x[3] = ordered_mul_ss(from_bits(p12), x[1]);
        x[5] = ordered_sum_ss(x[5], from_bits(p31));
        x[4] = ordered_mul_ss(x[4], x[2]);
        x[4] = ordered_sum_ss(x[4], x[3]);
        x[3] = ordered_mul_ss(from_bits(p02), x[0]);
        x[4] = ordered_sum_ss(x[4], x[3]);
        x[3] = from_bits(p24);
        x[4] = ordered_sum_ss(x[4], from_bits(p32));
        this->flags.scalar_compare(x[4], from_bits(eps_c), false);
        x[6] = ordered_mul_ss(x[6], x[1]);
        x[3] = ordered_mul_ss(x[3], x[2]);
        x[3] = ordered_sum_ss(x[3], x[6]);
        x[6] = ordered_mul_ss(from_bits(p03), x[0]);
        x[3] = ordered_sum_ss(x[3], x[6]);
        x[6] = from_bits(p00_r);
        x[3] = ordered_sum_ss(x[3], from_bits(p33));
        x[6] = ordered_mul_ss(x[6], x[7]);
        return !this->flags.cf && !this->flags.zf;
    }
    std::uint32_t scale_rad_y(std::uint32_t p11_r) {
        this->s.xmm[6] = ordered_mul_ss(from_bits(p11_r), this->s.xmm[7]);
        return xmm6_bits();
    }
    std::uint32_t convert_vp_width(std::uint32_t one_n) {
        this->s.xmm[6] = from_bits(one_n);
        this->gp[eax] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(this->gp[ecx])));
        this->s.xmm[7] = _mm_cvtsi32_ss(this->s.xmm[7], static_cast<std::int32_t>(this->gp[eax]));
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[7]));
    }
    std::uint32_t compute_screen_x(std::uint32_t p20, std::uint32_t p10, std::uint32_t p00, std::uint32_t two_c,
                                   std::uint32_t one_2, std::uint32_t p30, std::uint32_t vpw_m, std::uint32_t half_x) {
        auto &x = this->s.xmm;
        x[7] = ordered_mul_ss(from_bits(p20), x[2]);
        x[2] = ordered_mul_ss(from_bits(p10), x[1]);
        x[1] = from_bits(p00);
        x[7] = ordered_sum_ss(x[7], x[2]);
        x[2] = from_bits(two_c);
        x[1] = ordered_mul_ss(x[1], x[0]);
        x[0] = from_bits(one_2);
        x[7] = ordered_sum_ss(x[7], x[1]);
        x[7] = ordered_sum_ss(x[7], from_bits(p30));
        x[6] = _mm_div_ss(x[6], x[3]);
        x[7] = ordered_mul_ss(x[7], x[6]);
        x[7] = ordered_sum_ss(x[7], x[0]);
        x[7] = ordered_mul_ss(x[7], from_bits(vpw_m));
        this->gp[ecx] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(this->gp[edi])));
        x[1] = _mm_cvtsi32_ss(x[1], static_cast<std::int32_t>(this->gp[ecx]));
        x[1] = ordered_mul_ss(x[1], x[2]);
        x[7] = ordered_sum_ss(x[7], x[1]);
        x[7] = ordered_difference_ss(x[7], x[0]);
        x[7] = ordered_mul_ss(x[7], from_bits(half_x));
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(x[7]));
    }
    std::uint32_t compute_screen_y_prehalf(std::uint16_t) {
        auto &x = this->s.xmm;
        this->gp[edx] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(this->gp[edx])));
        x[7] = ordered_mul_ss(x[6], x[5]);
        x[5] = ordered_difference_ss(x[0], x[7]);
        x[1] = _mm_cvtsi32_ss(x[1], static_cast<std::int32_t>(this->gp[edx]));
        x[5] = ordered_mul_ss(x[5], x[1]);
        x[7] = _mm_cvtsi32_ss(x[7], static_cast<std::int32_t>(this->gp[eax]));
        x[7] = ordered_mul_ss(x[7], x[2]);
        x[5] = ordered_sum_ss(x[5], x[7]);
        x[5] = ordered_difference_ss(x[5], x[0]);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(x[5]));
    }
    std::uint32_t compute_screen_y_and_depth_cmp(std::uint32_t half_y, std::uint32_t y_tmp) {
        auto &x = this->s.xmm;
        x[5] = from_bits(half_y);
        x[7] = from_bits(y_tmp);
        x[2] = ordered_mul_ss(x[6], x[4]);
        this->flags.scalar_compare(x[0], x[2], false);
        x[7] = ordered_mul_ss(x[7], x[5]);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(x[7]));
    }
    std::uint32_t finish_depth(std::uint32_t dscale) {
        auto &x = this->s.xmm;
        if (!this->flags.cf && !this->flags.zf) x[0] = x[2];
        x[2] = from_bits(dscale);
        x[0] = ordered_mul_ss(x[0], x[2]);
        return xmm0_bits();
    }
    std::uint32_t compute_w_and_radii(std::uint32_t far_c, std::uint32_t vpw_r, std::uint32_t rx_in, std::uint32_t ry_in) {
        auto &x = this->s.xmm;
        x[3] = _mm_div_ss(x[3], from_bits(far_c));
        x[0] = ordered_mul_ss(ordered_mul_ss(from_bits(vpw_r), x[6]), from_bits(rx_in));
        x[1] = ordered_mul_ss(ordered_mul_ss(x[1], x[6]), from_bits(ry_in));
        x[3] = ordered_mul_ss(x[3], x[2]);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(x[3]));
    }
    void finish_radii() {
        this->gp[edi] = this->pop(0x48defu);
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[5]);
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[5]);
    }
    void epilog_visible() {
        this->gp[ebp] = this->pop(0x48e02u);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | 1u;
        this->gp[ebx] = this->pop(0x48e05u);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0xcu, 4);
        this->ret(0x48e09u, 4u);
        this->publish(0x48e09u);
    }
    void epilog_early_with_edi() {
        this->gp[edi] = this->pop(0x48e0cu);
        this->gp[ebp] = this->pop(0x48e0du);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (this->gp[ebx] & 0xffu);
        this->gp[ebx] = this->pop(0x48e10u);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0xcu, 4);
        this->ret(0x48e14u, 4u);
        this->publish(0x48e14u);
    }
    void epilog_early_no_edi() {
        this->gp[ebp] = this->pop(0x48e17u);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (this->gp[ebx] & 0xffu);
        this->gp[ebx] = this->pop(0x48e1au);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0xcu, 4);
        this->ret(0x48e1eu, 4u);
        this->publish(0x48e1eu);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::lens_query_project_world_point_to_viewport::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x48af0u, 0x48e1eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_lens_query_project_world_point_to_viewport_detail
