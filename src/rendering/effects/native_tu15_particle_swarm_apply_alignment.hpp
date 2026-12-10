#pragma once
// Boundary adapter for particle swarm velocity alignment steering, 2C35E0
// (native_tu15_particle_swarm_apply_alignment_systems.hpp).
// ABI: EAX = self*, ECX = accel_vec3*, stdcall [esp+4]=neighbor*, [esp+8]=weight -> RET 8.
// HALO2_REFERENCE_PARTICLE_SWARM_APPLY_ALIGNMENT=1 restores the translated body.
// HALO2_VERIFY_PARTICLE_SWARM_APPLY_ALIGNMENT=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/effects/native_tu15_particle_swarm_apply_alignment_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_particle_swarm_apply_alignment_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_particle_swarm_apply_alignment;
using Access = logic::particle_swarm_apply_alignment::Access;
using Outcome = logic::particle_swarm_apply_alignment::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PARTICLE_SWARM_APPLY_ALIGNMENT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PARTICLE_SWARM_APPLY_ALIGNMENT"); return v; }
enum Branch : unsigned {
    neither_normalized,
    self_only_normalized,
    neighbor_only_normalized,
    both_normalized,
    branch_count,
};
static_assert(unsigned(Outcome::both_normalized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Particle swarm apply alignment"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x2c35e6u, 0x2c35e8u, 0x2c35ecu, 0x2c35efu, 0x2c35f2u, 0x2c35f8u,
    0x2c35fcu, 0x2c3600u, 0x2c3606u, 0x2c360au, 0x2c3613u, 0x2c3627u,
    0x2c362bu, 0x2c362eu, 0x2c363cu, 0x2c3643u, 0x2c364bu,
    0x2c3651u, 0x2c3657u, 0x2c365du, 0x2c3662u,
    0x2c367fu, 0x2c3685u, 0x2c369du, 0x2c36aeu,
    0x2c36bbu, 0x2c36c1u, 0x2c36c7u, 0x2c36ccu,
    0x2c36e3u, 0x2c3701u, 0x2c3709u, 0x2c370du, 0x2c3716u, 0x2c371bu, 0x2c3724u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::accel_z_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }
    std::uint32_t ecx_val() const { return this->gp[ecx]; }
    std::uint32_t xmm0_bits() const { return scalar_bits(this->s.xmm[0]); }

    std::uint32_t prologue_and_self_vel(std::uint32_t frame, std::uint32_t vel_off) {
        this->gp[esp] = this->flags.minus(this->gp[esp], frame, 4);
        this->gp[eax] = this->flags.plus(this->gp[eax], vel_off, 4);
        return this->gp[eax];
    }
    void set_xmm4(std::uint32_t bits) { this->s.xmm[4] = scalar(bits); }
    void set_xmm5(std::uint32_t bits) { this->s.xmm[5] = scalar(bits); }
    std::uint32_t set_xmm6_and_nbr_vel(std::uint32_t lz, std::uint32_t nbr, std::uint32_t vel_off) {
        this->s.xmm[6] = scalar(lz);
        this->gp[edx] = this->flags.plus(nbr, vel_off, 4);
        return this->gp[edx];
    }
    void self_square_xz() {
        this->s.xmm[0] = this->s.xmm[6];
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[6]);
        this->s.xmm[1] = this->s.xmm[4];
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[4]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[1]);
    }
    void self_square_y_add() {
        this->s.xmm[1] = this->s.xmm[5];
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[5]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[1]);
    }
    void self_ucomiss(std::uint32_t thresh) {
        this->flags.scalar_compare(this->s.xmm[0], scalar(thresh), true);
    }
    bool lahf_test_pf() {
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
    void scale_self_vel(std::uint32_t inv_bits) {
        this->s.xmm[0] = scalar(inv_bits);
        this->s.xmm[1] = this->s.xmm[0];
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[4]);
        this->s.xmm[4] = this->s.xmm[1];
        this->s.xmm[1] = this->s.xmm[0];
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[5]);
        this->s.xmm[5] = this->s.xmm[1];
        this->s.xmm[6] = _mm_mul_ss(this->s.xmm[6], this->s.xmm[0]);
    }
    void nbr_square_zy(std::uint32_t lnz, std::uint32_t lny) {
        this->s.xmm[3] = scalar(lnz);
        this->s.xmm[2] = scalar(lny);
        this->s.xmm[0] = this->s.xmm[3];
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[3]);
        this->s.xmm[1] = this->s.xmm[2];
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[2]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[1]);
    }
    void nbr_square_x_add(std::uint32_t lnx) {
        this->s.xmm[1] = scalar(lnx);
        this->s.xmm[7] = this->s.xmm[1];
        this->s.xmm[7] = _mm_mul_ss(this->s.xmm[7], this->s.xmm[1]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[7]);
    }
    bool nbr_ucomiss_and_test_pf(std::uint32_t thresh) {
        this->flags.scalar_compare(this->s.xmm[0], scalar(thresh), true);
        return lahf_test_pf();
    }
    void scale_nbr_vel(std::uint32_t inv_bits) {
        this->s.xmm[0] = scalar(inv_bits);
        this->s.xmm[7] = this->s.xmm[0];
        this->s.xmm[7] = _mm_mul_ss(this->s.xmm[7], this->s.xmm[1]);
        this->s.xmm[1] = this->s.xmm[7];
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[0]);
        this->s.xmm[3] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[0]);
    }
    void compute_weighted_delta(std::uint32_t w_bits) {
        this->s.xmm[0] = scalar(w_bits);
        this->s.xmm[1] = _mm_sub_ss(this->s.xmm[1], this->s.xmm[4]);
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[0]);
        this->s.xmm[2] = _mm_sub_ss(this->s.xmm[2], this->s.xmm[5]);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[0]);
        this->s.xmm[3] = _mm_sub_ss(this->s.xmm[3], this->s.xmm[6]);
        this->s.xmm[3] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[0]);
    }
    std::uint32_t add_delta_x(std::uint32_t ax) {
        this->s.xmm[0] = _mm_add_ss(scalar(ax), this->s.xmm[1]);
        return scalar_bits(this->s.xmm[0]);
    }
    std::uint32_t add_delta_y(std::uint32_t ay) {
        this->s.xmm[0] = _mm_add_ss(scalar(ay), this->s.xmm[2]);
        return scalar_bits(this->s.xmm[0]);
    }
    std::uint32_t add_delta_z(std::uint32_t az) {
        this->s.xmm[0] = _mm_add_ss(scalar(az), this->s.xmm[3]);
        return scalar_bits(this->s.xmm[0]);
    }
    void finish(std::uint32_t frame, std::uint32_t pop_bytes) {
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x2c372cu, pop_bytes);
        this->publish(0x2c372cu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case self_vel_x_read:
        case self_vel_y_read:
        case arg_neighbor_read:
        case nbr_vel_z_read: this->gp[edx] = v; break;
        case self_vel_z_read:
        case nbr_vel_x_read:
        case nbr_vel_y_read: this->gp[eax] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::particle_swarm_apply_alignment::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x2c35e0u, 0x2c372cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_particle_swarm_apply_alignment_detail
