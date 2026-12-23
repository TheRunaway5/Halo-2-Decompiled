#pragma once
// Boundary adapter for computing a vector perpendicular to an input Vec3, 11F9C0.
#include "rendering/effects/native_tu15_effect_particle_frame_compute_perpendicular_vector_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include <bit>
#include <cmath>

namespace halo2::native_effect_particle_frame_compute_perpendicular_vector_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_particle_frame_compute_perpendicular_vector;
using Access = logic::effect_particle_frame_compute_perpendicular_vector::Access;
using Outcome = logic::effect_particle_frame_compute_perpendicular_vector::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_COMPUTE_PERPENDICULAR_VECTOR"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_COMPUTE_PERPENDICULAR_VECTOR"); return v; }
enum Branch : unsigned { x_smallest, y_smallest, z_smallest, branch_count };
static_assert(unsigned(Outcome::z_smallest) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame compute_perpendicular_vector"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x11f9c3u, 0x11f9c7u, 0x11f9cau, 0x11f9cfu, 0x11f9d3u, 0x11f9d8u,
    0x11f9dcu, 0x11f9dfu, 0x11f9e5u,
    0x11f9efu, 0x11f9f8u, 0x11f9fcu, 0x11f9ffu, 0x11fa02u, 0x11fa07u,
    0x11fa10u, 0x11fa1du, 0x11fa22u, 0x11fa26u, 0x11fa2bu, 0x11fa2du,
    0x11fa34u, 0x11fa37u, 0x11fa39u, 0x11fa3du, 0x11fa42u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::z_out_z_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::x_in_z_r:
        case Access::z_in_y_r: this->gp[edx] = v; break;
        case Access::y_in_x_r: this->gp[ecx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    std::uint32_t in_ptr() const { return this->gp[ecx]; }
    std::uint32_t out_ptr() const { return this->gp[eax]; }
    std::uint32_t enter() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::kFrameSize, 4);
        return this->gp[esp];
    }
    std::uint32_t fp_abs_spill_x(std::uint32_t bits) {
        auto &fp = this->s.fp;
        this->publish(0x11f9c3u);
        fp.push(static_cast<long double>(std::bit_cast<float>(bits)));
        fp.st(0) = std::fabs(fp.st(0));
        return native_tu15_x87::single_spill(fp.st(0), fp.status);
    }
    std::uint32_t fp_abs_spill_y(std::uint32_t bits) {
        auto &fp = this->s.fp;
        this->publish(0x11f9cau);
        fp.push(static_cast<long double>(std::bit_cast<float>(bits)));
        fp.st(0) = std::fabs(fp.st(0));
        return native_tu15_x87::single_spill(fp.st(0), fp.status);
    }
    std::uint32_t fp_abs_spill_z(std::uint32_t bits) {
        auto &fp = this->s.fp;
        this->publish(0x11f9d3u);
        fp.push(static_cast<long double>(std::bit_cast<float>(bits)));
        fp.st(0) = std::fabs(fp.st(0));
        return native_tu15_x87::single_spill(fp.st(0), fp.status);
    }
    void fp_pop() { this->s.fp.pop(); }
    void fp_push_abs_x(std::uint32_t bits) {
        this->publish(0x11f9dcu);
        this->s.fp.push(static_cast<long double>(std::bit_cast<float>(bits)));
    }
    void sse_load_abs_z(std::uint32_t bits) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(bits));
    }
    bool fp_ay_lt_ax(std::uint32_t bits) {
        auto &fp = this->s.fp;
        this->publish(0x11f9e5u);
        fp.push(static_cast<long double>(std::bit_cast<float>(bits)));
        this->s.flags = this->flags;
        this->s.compare_and_pop(fp.st(1));
        this->flags = this->s.flags;
        fp.st(0) = fp.st(0);
        fp.pop();
        return this->flags.cf;
    }
    bool sse_az_lt(std::uint32_t bits) {
        this->flags.scalar_compare(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(bits)), false);
        return this->flags.cf;
    }
    std::uint32_t zero_xmm0() {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }
    std::uint32_t negate_xmm0(std::uint32_t bits) {
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(bits)));
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }
    bool compare_az_lt_ay_and_zero(std::uint32_t bits) {
        this->flags.scalar_compare(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(bits)), false);
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->s.xmm[1] = this->s.xmm[0];
        return this->flags.cf;
    }
    std::uint32_t negate_xmm1(std::uint32_t bits) {
        this->s.xmm[1] = _mm_sub_ss(this->s.xmm[1], _mm_set_ss(std::bit_cast<float>(bits)));
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1]));
    }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }
    void finish_x() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameSize, 4);
        this->ret(0x11fa0fu, 0u);
        this->publish(0x11fa0fu);
    }
    void finish_y() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameSize, 4);
        this->ret(0x11fa33u, 0u);
        this->publish(0x11fa33u);
    }
    void finish_z() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameSize, 4);
        this->ret(0x11fa4au, 0u);
        this->publish(0x11fa4au);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_compute_perpendicular_vector::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x11f9c0u, 0x11fa4au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_effect_particle_frame_compute_perpendicular_vector_detail
