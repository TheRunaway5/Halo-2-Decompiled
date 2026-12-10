#pragma once
// Boundary adapter for particle swarm nearest-neighbor lookup, 2C33A0
// (native_tu15_particle_swarm_find_nearest_neighbor_systems.hpp).
// ABI: EDX = self_particle*, ECX = head_handle -> EAX = nearest_particle* or 0, RET 0.
// HALO2_REFERENCE_PARTICLE_SWARM_FIND_NEAREST_NEIGHBOR=1 restores the translated body.
// HALO2_VERIFY_PARTICLE_SWARM_FIND_NEAREST_NEIGHBOR=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/effects/native_tu15_particle_swarm_find_nearest_neighbor_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_particle_swarm_find_nearest_neighbor_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_particle_swarm_find_nearest_neighbor;
using Access = logic::particle_swarm_find_nearest_neighbor::Access;
using Outcome = logic::particle_swarm_find_nearest_neighbor::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PARTICLE_SWARM_FIND_NEAREST_NEIGHBOR"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PARTICLE_SWARM_FIND_NEAREST_NEIGHBOR"); return v; }
enum Branch : unsigned {
    empty_list_zero_vel,
    empty_list_nonzero_vel,
    only_self_in_list,
    found_nearest_neighbor,
    branch_count,
};
static_assert(unsigned(Outcome::found_nearest_neighbor) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Particle swarm find nearest neighbor"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x2c33abu, 0x2c33adu, 0x2c33b1u, 0x2c33b4u, 0x2c33b7u, 0x2c33bbu,
    0x2c33c1u, 0x2c33c5u, 0x2c33d2u, 0x2c33f6u, 0x2c33fcu, 0x2c3402u,
    0x2c340du, 0x2c3412u, 0x2c341fu,
    0x2c3429u, 0x2c342eu, 0x2c3433u, 0x2c3438u, 0x2c343du, 0x2c3442u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::other_pos_z_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }
    std::uint32_t ecx_val() const { return this->gp[ecx]; }
    std::uint32_t edx_val() const { return this->gp[edx]; }
    std::uint32_t xmm0_bits() const { return scalar_bits(this->s.xmm[0]); }

    std::uint32_t prologue_and_vel_ptr(std::uint32_t frame, std::uint32_t vel_off) {
        this->gp[esp] = this->flags.minus(this->gp[esp], frame, 4);
        this->s.xmm[3] = _mm_xor_ps(this->s.xmm[3], this->s.xmm[3]);
        this->push(0x2c33a6u, this->gp[esi]);
        this->gp[eax] = vel_off + this->gp[edx];
        this->push(0x2c33aau, this->gp[edi]);
        return this->gp[eax];
    }
    void square_yz_start(std::uint32_t ly, std::uint32_t lz) {
        this->s.xmm[1] = scalar(ly);
        this->s.xmm[0] = scalar(lz);
        this->s.xmm[2] = this->s.xmm[1];
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[1]);
    }
    bool finish_vel_len_sq_and_test(std::uint32_t lx) {
        this->s.xmm[1] = scalar(lx);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[0]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[2]);
        this->s.xmm[2] = this->s.xmm[1];
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[1]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[2]);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[3], true);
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
    bool is_invalid_handle(std::uint32_t h, std::uint32_t inv) {
        this->flags.minus(h, inv, 4);
        return this->flags.zf;
    }
    std::uint32_t compute_node_offset(std::uint32_t h, std::uint32_t mask, std::uint32_t shift) {
        this->gp[eax] = h;
        this->gp[eax] = this->flags.logic(this->gp[eax] & mask, 4);
        this->gp[eax] = this->flags.shift(this->gp[eax], shift, 4);
        return this->gp[eax];
    }
    std::uint32_t add_node_ptr(std::uint32_t off, std::uint32_t pdata) {
        this->gp[eax] = this->flags.plus(off, pdata, 4);
        return this->gp[eax];
    }
    bool is_same_ptr(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf;
    }
    void sub_y_to_xmm2(std::uint32_t sy, std::uint32_t ny) {
        this->s.xmm[2] = _mm_sub_ss(scalar(sy), scalar(ny));
    }
    void sub_x_to_xmm1(std::uint32_t sx, std::uint32_t nx) {
        this->s.xmm[1] = _mm_sub_ss(scalar(sx), scalar(nx));
    }
    void sub_z_and_update_best(std::uint32_t sz, std::uint32_t nz, std::uint32_t node) {
        this->s.xmm[0] = _mm_sub_ss(scalar(sz), scalar(nz));
        this->s.xmm[4] = this->s.xmm[2];
        this->s.xmm[4] = _mm_mul_ss(this->s.xmm[4], this->s.xmm[2]);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[0]);
        this->s.xmm[2] = this->s.xmm[1];
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[4]);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[1]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[2]);
        this->flags.scalar_compare(this->s.xmm[3], this->s.xmm[0], false);
        bool accept = !this->flags.cf && !this->flags.zf;
        if (!accept) {
            this->flags.logic(this->gp[esi] & this->gp[esi], 4);
            accept = this->flags.zf;
        }
        if (accept) {
            this->gp[esi] = node;
            this->s.xmm[3] = this->s.xmm[0];
        }
    }
    void finish(std::uint32_t frame) {
        this->gp[edi] = this->pop(0x2c3474u);
        this->gp[eax] = this->gp[esi];
        this->gp[esi] = this->pop(0x2c3477u);
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x2c347bu, 0u);
        this->publish(0x2c347bu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case vel_x_read:
        case vel_y_read:
        case particle_data_ptr_read: this->gp[edi] = v; break;
        case vel_z_read:
        case particle_table_ptr_read: this->gp[eax] = v; break;
        case next_handle_read: this->gp[ecx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::particle_swarm_find_nearest_neighbor::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x2c33a0u, 0x2c347bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_particle_swarm_find_nearest_neighbor_detail
