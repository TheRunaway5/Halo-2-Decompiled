#pragma once
// Boundary adapter for 3D vector unsigned angle computation, 11F7E0
// (native_tu15_vector3d_angle_between_systems.hpp).
// ABI: ECX = vec_a_ptr, EDX = vec_b_ptr -> XMM0 = angle_radians (RET 0).
// HALO2_REFERENCE_VECTOR3D_ANGLE_BETWEEN=1 restores the translated body.
// HALO2_VERIFY_VECTOR3D_ANGLE_BETWEEN=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/vehicles/native_tu15_vector3d_angle_between_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "audio/native_tu15_sound_x87_primitives.hpp"
#include <bit>
#include <cstddef>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_vector3d_angle_between_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_vector3d_angle_between;
namespace x87 = halo2::native_sound_x87_detail;
using Access = logic::vector3d_angle_between::Access;
using Outcome = logic::vector3d_angle_between::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_VECTOR3D_ANGLE_BETWEEN"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_VECTOR3D_ANGLE_BETWEEN"); return v; }
enum Branch : unsigned {
    zero_or_nan_norm,
    clamped_low_acute,
    clamped_high_acute,
    clamped_high_obtuse,
    in_range_acute,
    in_range_obtuse,
    branch_count,
};
static_assert(unsigned(Outcome::in_range_obtuse) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Vector3d angle between"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x11f7e3u, // v2_y_norm_read
    0x11f7e8u, // v2_z_norm_read
    0x11f7edu, // v1_x_norm_read
    0x11f7f1u, // v1_y_norm_read
    0x11f7f6u, // v1_z_norm_read
    0x11f7fbu, // v2_x_norm_read
    0x11f844u, // local_angle_zero_write
    0x11f84fu, // v2_z_dot_read
    0x11f854u, // v1_z_dot_read
    0x11f859u, // v2_y_dot_read
    0x11f85eu, // v1_y_dot_read
    0x11f867u, // v2_x_dot_read
    0x11f86bu, // v1_x_dot_read
    0x11f87au, // const_one_read
    0x11f886u, // const_two_read
    0x11f88eu, // local_dot_write
    0x11f894u, // const_neg_one_read
    0x11f8b9u, // local_cos_clamp_neg_write
    0x11f8c3u, // local_cos_clamp_pos_write
    0x11f8cau, // local_cos_write
    0x11f8cfu, // local_cos_fld_read
    0x11f8dau, // local_dot_sign_read
    0x11f8dfu, // const_half_read
    0x11f8e5u, // local_half_angle_write
    0x11f8eau, // const_pi_read
    0x11f8f2u, // local_half_angle_sub_read
    0x11f8fbu, // local_angle_ret_read
};

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t v1_ptr() const { return this->gp[ecx]; }
    std::uint32_t v2_ptr() const { return this->gp[edx]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }

    static float as_f(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t as_u(float v) { return std::bit_cast<std::uint32_t>(v); }
    std::uint32_t xmm0_bits() const { return as_u(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t xmm1_bits() const { return as_u(_mm_cvtss_f32(this->s.xmm[1])); }
    std::uint32_t xmm2_bits() const { return as_u(_mm_cvtss_f32(this->s.xmm[2])); }

    void reserve_stack() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
    }

    bool compute_norm_product_and_test(std::uint32_t v1x, std::uint32_t v1y, std::uint32_t v1z,
                                       std::uint32_t v2x, std::uint32_t v2y, std::uint32_t v2z) {
        auto &x = this->s.xmm;
        x[6] = _mm_set_ss(as_f(v2y));
        x[5] = _mm_set_ss(as_f(v2z));
        x[4] = _mm_set_ss(as_f(v1x));
        x[3] = _mm_set_ss(as_f(v1y));
        x[2] = _mm_set_ss(as_f(v1z));
        x[1] = _mm_set_ss(as_f(v2x));
        x[0] = _mm_xor_ps(x[0], x[0]);
        x[7] = x[6];
        x[7] = _mm_mul_ss(x[7], x[6]);
        x[6] = x[5];
        x[6] = _mm_mul_ss(x[6], x[5]);
        x[5] = x[4];
        x[5] = _mm_mul_ss(x[5], x[4]);
        x[4] = x[3];
        x[4] = _mm_mul_ss(x[4], x[3]);
        x[1] = _mm_mul_ss(x[1], x[1]);
        x[1] = _mm_add_ss(x[1], x[7]);
        x[3] = x[2];
        x[5] = _mm_add_ss(x[5], x[4]);
        x[3] = _mm_mul_ss(x[3], x[2]);
        x[1] = _mm_add_ss(x[1], x[6]);
        x[5] = _mm_add_ss(x[5], x[3]);
        x[1] = _mm_mul_ss(x[1], x[5]);
        this->flags.scalar_compare(x[1], x[0], true);
        const std::uint32_t ah = (this->flags.bits() | 2u) & 0xffu;
        this->gp[eax] = (this->gp[eax] & ~0xff00u) | (ah << 8u);
        this->flags.logic(ah & 0x44u, 1);
        return this->flags.pf;
    }

    void dot_step_z(std::uint32_t v2z, std::uint32_t v1z) {
        auto &x = this->s.xmm;
        x[2] = _mm_set_ss(as_f(v2z));
        x[2] = _mm_mul_ss(x[2], _mm_set_ss(as_f(v1z)));
    }

    void dot_step_y(std::uint32_t v2y, std::uint32_t v1y) {
        auto &x = this->s.xmm;
        x[0] = _mm_set_ss(as_f(v2y));
        x[0] = _mm_mul_ss(x[0], _mm_set_ss(as_f(v1y)));
        x[2] = _mm_add_ss(x[2], x[0]);
    }

    void dot_step_x_and_div(std::uint32_t v2x, std::uint32_t v1x) {
        auto &x = this->s.xmm;
        x[0] = _mm_set_ss(as_f(v2x));
        x[0] = _mm_mul_ss(x[0], _mm_set_ss(as_f(v1x)));
        x[2] = _mm_add_ss(x[2], x[0]);
        x[0] = x[2];
        x[0] = _mm_div_ss(x[0], x[1]);
    }

    void set_xmm1_and_mul_dot(std::uint32_t one_bits) {
        auto &x = this->s.xmm;
        x[1] = _mm_set_ss(as_f(one_bits));
        x[0] = _mm_mul_ss(x[0], x[2]);
    }

    void mul_two(std::uint32_t two_bits) {
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], _mm_set_ss(as_f(two_bits)));
    }

    void set_xmm2_and_sub_one(std::uint32_t neg_one_bits) {
        auto &x = this->s.xmm;
        x[2] = _mm_set_ss(as_f(neg_one_bits));
        x[0] = _mm_sub_ss(x[0], x[1]);
    }

    bool is_xmm2_gt_xmm0() {
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }

    bool is_xmm0_gt_xmm1() {
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        return !this->flags.cf && !this->flags.zf;
    }

    void assign_xmm0_from_xmm2() { this->s.xmm[0] = this->s.xmm[2]; }
    void assign_xmm0_from_xmm1() { this->s.xmm[0] = this->s.xmm[1]; }

    void fld_and_call_acos(std::uint32_t cos_bits, std::uint32_t target) {
        this->s.fp.push(static_cast<long double>(as_f(cos_bits)));
        this->s.fp.status &= ~0x200u;
        this->call_routed(route, 0x11f8d2u, 0x11f8d7u, target);
    }

    bool zero_xmm0_compare_dot_lt_zero(std::uint32_t dot_bits) {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->flags.scalar_compare(this->s.xmm[0], _mm_set_ss(as_f(dot_bits)), false);
        return !this->flags.cf && !this->flags.zf;
    }

    std::uint32_t mul_half_and_spill(std::uint32_t half_bits) {
        this->s.fp.st(0) = this->s.fp.st(0) * static_cast<long double>(as_f(half_bits));
        const std::uint32_t out = x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }

    void finish_obtuse(std::uint32_t pi_bits, std::uint32_t half_angle_bits) {
        this->s.xmm[0] = _mm_set_ss(as_f(pi_bits));
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], _mm_set_ss(as_f(half_angle_bits)));
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x11f8fau, 0u);
        this->publish(0x11f8fau);
    }

    void finish_return_loaded(std::uint32_t angle_bits) {
        this->s.xmm[0] = _mm_set_ss(as_f(angle_bits));
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x11f903u, 0u);
        this->publish(0x11f903u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::vector3d_angle_between::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x11f7e0u, 0x11f903u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_vector3d_angle_between_detail
