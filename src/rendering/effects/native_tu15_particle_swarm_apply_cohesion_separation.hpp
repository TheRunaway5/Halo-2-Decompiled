#pragma once
// Boundary adapter for particle swarm cohesion/separation steering force, 2C3480
// (native_tu15_particle_swarm_apply_cohesion_separation_systems.hpp).
// ABI: EAX = neighbor*, ECX = self*, EDX = accel_vec3*, stdcall [esp+4]=radius, [esp+8]=strength -> RET 8.
// HALO2_REFERENCE_PARTICLE_SWARM_APPLY_COHESION_SEPARATION=1 restores the translated body.
// HALO2_VERIFY_PARTICLE_SWARM_APPLY_COHESION_SEPARATION=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/effects/native_tu15_particle_swarm_apply_cohesion_separation_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cmath>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_particle_swarm_apply_cohesion_separation_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_particle_swarm_apply_cohesion_separation;
using Access = logic::particle_swarm_apply_cohesion_separation::Access;
using Outcome = logic::particle_swarm_apply_cohesion_separation::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PARTICLE_SWARM_APPLY_COHESION_SEPARATION"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PARTICLE_SWARM_APPLY_COHESION_SEPARATION"); return v; }
enum Branch : unsigned {
    strength_below_epsilon,
    coincident_repulsion,
    coincident_attraction,
    normalized_repulsion,
    normalized_attraction,
    branch_count,
};
static_assert(unsigned(Outcome::normalized_attraction) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Particle swarm apply cohesion separation"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x2c3481u, 0x2c3487u,
    0x2c3497u, 0x2c349cu, 0x2c34a1u, 0x2c34a6u, 0x2c34abu, 0x2c34b0u,
    0x2c34c7u, 0x2c34d5u,
    0x2c34e5u, 0x2c34eau, 0x2c34efu, 0x2c34f4u,
    0x2c34f9u, 0x2c3500u, 0x2c350cu, 0x2c3510u,
    0x2c351au, 0x2c351fu,
    0x2c354eu, 0x2c3554u, 0x2c355au, 0x2c355fu,
    0x2c357cu, 0x2c3589u, 0x2c35a3u,
    0x2c35b7u, 0x2c35bbu, 0x2c35c4u,
    0x2c35cdu, 0x2c35d1u, 0x2c35d6u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::accel_z_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t eax_val() const { return this->gp[eax]; }
    std::uint32_t ecx_val() const { return this->gp[ecx]; }
    std::uint32_t edx_val() const { return this->gp[edx]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }
    std::uint32_t xmm0_bits() const { return scalar_bits(this->s.xmm[0]); }
    std::uint32_t xmm1_bits() const { return scalar_bits(this->s.xmm[1]); }
    std::uint32_t xmm2_bits() const { return scalar_bits(this->s.xmm[2]); }

    void push_ecx() { this->push(0x2c3480u, this->gp[ecx]); }
    void x87_load_abs(std::uint32_t str_bits) {
        this->s.fp.push(static_cast<long double>(std::bit_cast<float>(str_bits)));
        this->s.fp.st(0) = std::fabs(this->s.fp.st(0));
    }
    bool x87_is_below_epsilon(std::uint32_t eps_bits) {
        this->s.fp.push(static_cast<long double>(std::bit_cast<float>(eps_bits)));
        this->s.compare_and_pop(this->s.fp.st(1));
        this->flags = this->s.flags;
        this->s.fp.pop();
        return !this->flags.cf && !this->flags.zf;
    }
    void sub_y_to_xmm2(std::uint32_t sy, std::uint32_t ny) { this->s.xmm[2] = _mm_sub_ss(scalar(sy), scalar(ny)); }
    void sub_x_to_xmm1(std::uint32_t sx, std::uint32_t nx) { this->s.xmm[1] = _mm_sub_ss(scalar(sx), scalar(nx)); }
    void square_dist_start(std::uint32_t sz, std::uint32_t nz) {
        this->s.xmm[0] = _mm_sub_ss(scalar(sz), scalar(nz));
        this->s.xmm[3] = this->s.xmm[2];
        this->s.xmm[3] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[2]);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[0]);
        this->s.xmm[2] = this->s.xmm[1];
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[1]);
    }
    void finish_dist_sq_and_load_radius(std::uint32_t rad_bits) {
        this->s.xmm[1] = scalar(rad_bits);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[3]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[2]);
    }
    void clamp_radius(std::uint32_t min_rad) {
        this->s.xmm[2] = scalar(min_rad);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[2], false);
        if (this->flags.cf || this->flags.zf) this->s.xmm[1] = this->s.xmm[2];
    }
    void sub_delta_y(std::uint32_t ny, std::uint32_t sy) { this->s.xmm[3] = _mm_sub_ss(scalar(ny), scalar(sy)); }
    void sub_delta_x(std::uint32_t nx, std::uint32_t sx) { this->s.xmm[2] = _mm_sub_ss(scalar(nx), scalar(sx)); }
    void push_esi() { this->push(0x2c34ffu, this->gp[esi]); }
    std::uint32_t fast_sqrt_bits(std::uint32_t dsq_bits, std::uint32_t bias) {
        this->gp[esi] = this->flags.right(dsq_bits, 1u, 4, true);
        this->gp[esi] = this->flags.plus(this->gp[esi], bias, 4);
        return this->gp[esi];
    }
    void divide_approx_by_radius(std::uint32_t approx_bits) {
        this->s.xmm[4] = _mm_div_ss(scalar(approx_bits), this->s.xmm[1]);
    }
    bool compute_delta_norm_and_pop_esi(std::uint32_t nz, std::uint32_t sz) {
        this->s.xmm[1] = _mm_sub_ss(scalar(nz), scalar(sz));
        this->s.xmm[0] = this->s.xmm[1];
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[1]);
        this->s.xmm[5] = this->s.xmm[3];
        this->s.xmm[5] = _mm_mul_ss(this->s.xmm[5], this->s.xmm[3]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[5]);
        this->s.xmm[5] = this->s.xmm[2];
        this->s.xmm[5] = _mm_mul_ss(this->s.xmm[5], this->s.xmm[2]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[5]);
        this->s.xmm[5] = _mm_xor_ps(this->s.xmm[5], this->s.xmm[5]);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[5], true);
        const std::uint8_t ah = std::uint8_t((this->flags.bits() | 2u) & 0xffu);
        this->gp[eax] = (this->gp[eax] & ~0xff00u) | (std::uint32_t(ah) << 8u);
        this->flags.logic(ah & 0x44u, 1);
        this->gp[esi] = this->pop(0x2c354bu);
        return this->flags.pf;
    }
    std::uint32_t compute_rsqrt_into_xmm0(std::uint32_t nsq_bits) {
        if (!this->s.services.reciprocal_sqrt) {
            throw std::runtime_error("Required original contact RSQRTSS owner unavailable");
        }
        const std::uint32_t est = this->s.services.reciprocal_sqrt(nsq_bits);
        this->s.xmm[0] = _mm_move_ss(this->s.xmm[0], _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(est))));
        return scalar_bits(this->s.xmm[0]);
    }
    void scale_delta_by_inv(std::uint32_t inv_bits) {
        this->s.xmm[0] = scalar(inv_bits);
        this->s.xmm[6] = this->s.xmm[0];
        this->s.xmm[6] = _mm_mul_ss(this->s.xmm[6], this->s.xmm[2]);
        this->s.xmm[2] = this->s.xmm[6];
        this->s.xmm[6] = this->s.xmm[0];
        this->s.xmm[6] = _mm_mul_ss(this->s.xmm[6], this->s.xmm[3]);
        this->s.xmm[3] = this->s.xmm[6];
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[0]);
    }
    bool is_within_unit_radius(std::uint32_t unit_bits) {
        this->s.xmm[0] = scalar(unit_bits);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[4], false);
        return !this->flags.cf && !this->flags.zf;
    }
    void apply_repulsion_scale(std::uint32_t s_bits) {
        this->s.xmm[4] = _mm_mul_ss(this->s.xmm[4], scalar(s_bits));
        this->s.xmm[5] = _mm_sub_ss(this->s.xmm[5], this->s.xmm[4]);
        this->s.xmm[4] = this->s.xmm[5];
        this->s.xmm[0] = this->s.xmm[5];
        this->s.xmm[4] = _mm_mul_ss(this->s.xmm[4], this->s.xmm[2]);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[3]);
    }
    void apply_attraction_scale(std::uint32_t s_bits) {
        this->s.xmm[5] = scalar(s_bits);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[5]);
        this->s.xmm[3] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[5]);
        this->s.xmm[4] = this->s.xmm[2];
        this->s.xmm[0] = this->s.xmm[3];
    }
    void add_xy_and_scale_z(std::uint32_t ax, std::uint32_t ay) {
        this->s.xmm[2] = scalar(ax);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], scalar(ay));
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[5]);
    }
    void finish_accel_add(std::uint32_t az) {
        this->s.xmm[1] = _mm_add_ss(this->s.xmm[1], scalar(az));
        this->s.xmm[2] = _mm_add_ss(this->s.xmm[2], this->s.xmm[4]);
    }
    void finish(std::uint32_t pop_bytes) {
        this->gp[ecx] = this->pop(0x2c35dbu);
        this->ret(0x2c35dcu, pop_bytes);
        this->publish(0x2c35dcu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::dist_sq_bits_read) this->gp[esi] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::particle_swarm_apply_cohesion_separation::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x2c3480u, 0x2c35dcu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_particle_swarm_apply_cohesion_separation_detail
