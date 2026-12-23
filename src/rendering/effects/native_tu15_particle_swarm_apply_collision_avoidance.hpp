#pragma once
// Boundary adapter for particle swarm collision avoidance raycast steering, 2C3730
// (native_tu15_particle_swarm_apply_collision_avoidance_systems.hpp).
// ABI: ECX = particle*, ESI = accel_vec3*, stdcall [esp+4] = lookahead_dist -> RET 4.
// HALO2_REFERENCE_PARTICLE_SWARM_APPLY_COLLISION_AVOIDANCE=1 restores the translated body.
// HALO2_VERIFY_PARTICLE_SWARM_APPLY_COLLISION_AVOIDANCE=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/effects/native_tu15_particle_swarm_apply_collision_avoidance_systems.hpp"
#include "physics/runtime/native_tu15_frame_collision_ray.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_particle_swarm_apply_collision_avoidance_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_particle_swarm_apply_collision_avoidance;
using Access = logic::particle_swarm_apply_collision_avoidance::Access;
using Outcome = logic::particle_swarm_apply_collision_avoidance::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PARTICLE_SWARM_APPLY_COLLISION_AVOIDANCE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PARTICLE_SWARM_APPLY_COLLISION_AVOIDANCE"); return v; }
enum Branch : unsigned {
    zero_vel_no_hit,
    zero_vel_hit,
    normalized_no_hit,
    normalized_hit,
    branch_count,
};
static_assert(unsigned(Outcome::normalized_hit) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Particle swarm apply collision avoidance"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x2c3736u, 0x2c3738u, 0x2c373cu, 0x2c373fu, 0x2c3742u, 0x2c3746u,
    0x2c374cu, 0x2c3750u, 0x2c3768u, 0x2c3779u, 0x2c3784u,
    0x2c378du, 0x2c3792u, 0x2c3797u, 0x2c379du, 0x2c37a3u, 0x2c37a9u, 0x2c37b2u,
    0x2c37c0u, 0x2c37e9u, 0x2c37efu, 0x2c37f5u,
    0x2c3804u, 0x2c3808u, 0x2c380eu,
    0x2c3812u, 0x2c3817u, 0x2c381du,
    0x2c3822u, 0x2c3827u, 0x2c382du,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::accel_z_write) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }
    std::uint32_t esi_val() const { return this->gp[esi]; }
    std::uint32_t xmm0_bits() const { return scalar_bits(this->s.xmm[0]); }
    std::uint32_t xmm1_bits() const { return scalar_bits(this->s.xmm[1]); }
    std::uint32_t xmm2_bits() const { return scalar_bits(this->s.xmm[2]); }
    std::uint32_t xmm3_bits() const { return scalar_bits(this->s.xmm[3]); }

    std::uint32_t prologue_and_vel_ptr(std::uint32_t frame, std::uint32_t vel_off) {
        this->gp[esp] = this->flags.minus(this->gp[esp], frame, 4);
        this->gp[eax] = vel_off + this->gp[ecx];
        return this->gp[eax];
    }
    void set_xmm2(std::uint32_t bits) { this->s.xmm[2] = scalar(bits); }
    void square_zy(std::uint32_t lvy) {
        this->s.xmm[1] = scalar(lvy);
        this->s.xmm[3] = this->s.xmm[2];
        this->s.xmm[3] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[2]);
        this->s.xmm[0] = this->s.xmm[1];
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[1]);
        this->s.xmm[3] = _mm_add_ss(this->s.xmm[3], this->s.xmm[0]);
    }
    void square_x_add(std::uint32_t lvx) {
        this->s.xmm[0] = scalar(lvx);
        this->s.xmm[4] = this->s.xmm[0];
        this->s.xmm[4] = _mm_mul_ss(this->s.xmm[4], this->s.xmm[0]);
        this->s.xmm[3] = _mm_add_ss(this->s.xmm[3], this->s.xmm[4]);
    }
    bool ucomiss_and_test_pf(std::uint32_t thresh) {
        this->flags.scalar_compare(this->s.xmm[3], scalar(thresh), true);
        const std::uint8_t ah = std::uint8_t((this->flags.bits() | 2u) & 0xffu);
        this->gp[eax] = (this->gp[eax] & ~0xff00u) | (std::uint32_t(ah) << 8u);
        this->flags.logic(ah & 0x44u, 1);
        return this->flags.pf;
    }
    std::uint32_t compute_rsqrt_into_xmm0(std::uint32_t lsq_bits) {
        if (!this->s.services.reciprocal_sqrt) {
            throw std::runtime_error("Required original contact RSQRTSS owner unavailable");
        }
        const std::uint32_t est = this->s.services.reciprocal_sqrt(lsq_bits);
        this->s.xmm[0] = _mm_move_ss(this->s.xmm[0], _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(est))));
        return scalar_bits(this->s.xmm[0]);
    }
    void scale_vel_by_inv(std::uint32_t inv_r, std::uint32_t nvy, std::uint32_t nvz, std::uint32_t nvx) {
        this->s.xmm[3] = scalar(inv_r);
        this->s.xmm[1] = scalar(nvy);
        this->s.xmm[2] = scalar(nvz);
        this->s.xmm[0] = this->s.xmm[3];
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], scalar(nvx));
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[3]);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[3]);
    }
    void scale_ray_and_push_args(std::uint32_t lookahead, std::uint32_t hit_off, std::uint32_t inv_datum,
                                 std::uint32_t pos_off, std::uint32_t col_flags) {
        this->s.xmm[3] = scalar(lookahead);
        this->gp[edx] = this->gp[esp] + hit_off;
        this->push(0x2c37cau, this->gp[edx]);
        this->push(0x2c37cbu, inv_datum);
        this->push(0x2c37cdu, inv_datum);
        this->gp[eax] = this->gp[esp] + hit_off;
        this->push(0x2c37d3u, this->gp[eax]);
        this->gp[ecx] = this->flags.plus(this->gp[ecx], pos_off, 4);
        this->push(0x2c37d7u, this->gp[ecx]);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[3]);
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[3]);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[3]);
        this->push(0x2c37e4u, col_flags);
    }
    bool call_raycast(std::uint32_t target) {
        this->call(0x2c37fbu, 0x2c3800u, target, [&](State &s) {
            // The three vector stores following 2C37E4 preserve these
            // registers. Compare the values after the final push.
            const auto &g = s.gp;
            const native_frame_collision_ray::Arguments args{
                g[esp], logic::kCollisionFlags, g[ecx], g[eax], logic::kInvalidDatum, logic::kInvalidDatum, g[edx]};
            if (target != logic::kCollisionRaycastTarget ||
                !native_frame_collision_ray::Scope::invoke(s, 0x2c37fbu, args, this->trace != nullptr))
                route(s, target, 0x2c37fbu);
        });
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    std::uint32_t add_scalar(std::uint32_t a, std::uint32_t b) {
        this->s.xmm[0] = _mm_add_ss(scalar(a), scalar(b));
        return scalar_bits(this->s.xmm[0]);
    }
    void finish(std::uint32_t frame, std::uint32_t pop_bytes) {
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x2c3835u, pop_bytes);
        this->publish(0x2c3835u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case vel_x_read:
        case vel_y_read: this->gp[edx] = v; break;
        case vel_z_read: this->gp[eax] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::particle_swarm_apply_collision_avoidance::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x2c3730u, 0x2c3835u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_particle_swarm_apply_collision_avoidance_detail
