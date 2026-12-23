#pragma once
// Boundary adapter for computing clamped normalized particle speed, 2501C0.
#include "rendering/effects/native_tu15_effect_particle_frame_compute_particle_speed_clamped_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include <bit>
#include <cmath>

namespace halo2::native_effect_particle_frame_compute_particle_speed_clamped_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_particle_frame_compute_particle_speed_clamped;
using Access = logic::effect_particle_frame_compute_particle_speed_clamped::Access;
using Outcome = logic::effect_particle_frame_compute_particle_speed_clamped::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_COMPUTE_PARTICLE_SPEED_CLAMPED"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_COMPUTE_PARTICLE_SPEED_CLAMPED"); return v; }
enum Branch : unsigned { below_floor, in_range, clamped_high, branch_count };
static_assert(unsigned(Outcome::clamped_high) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame compute_particle_speed_clamped"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2501c1u, 0x2501c4u, 0x2501c7u, 0x2501e2u, 0x2501e8u, 0x2501ebu, 0x2501fcu, 0x250201u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::one_r) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}
    std::uint32_t particle_ptr() const { return this->gp[eax]; }
    std::uint32_t enter() {
        this->push(0x2501c0u, this->gp[ecx]);
        return this->gp[esp];
    }
    void fp_push_vel_z(std::uint32_t vz) {
        this->publish(0x2501c1u);
        this->s.fp.push(static_cast<long double>(std::bit_cast<float>(vz)));
    }
    void fp_push_vel_y(std::uint32_t vy) {
        this->publish(0x2501c4u);
        this->s.fp.push(static_cast<long double>(std::bit_cast<float>(vy)));
    }
    void fp_push_vel_x_and_length(std::uint32_t vx) {
        auto &fp = this->s.fp;
        this->publish(0x2501c7u);
        fp.push(static_cast<long double>(std::bit_cast<float>(vx)));
        this->publish(0x2501cau);
        fp.push(fp.st(0));
        fp.st(0) = fp.st(0) * fp.st(1);
        this->publish(0x2501ceu);
        fp.push(fp.st(2));
        fp.st(0) = fp.st(0) * fp.st(3);
        fp.st(1) = fp.st(1) + fp.st(0);
        fp.pop();
        this->publish(0x2501d4u);
        fp.push(fp.st(3));
        fp.st(0) = fp.st(0) * fp.st(4);
        fp.st(1) = fp.st(1) + fp.st(0);
        fp.pop();
        fp.st(0) = std::sqrt(fp.st(0));
        fp.st(3) = fp.st(0);
        fp.pop();
        fp.st(0) = fp.st(0);
        fp.pop();
        fp.st(0) = fp.st(0);
        fp.pop();
    }
    std::uint32_t fp_subtract_and_spill(std::uint32_t offset_bits) {
        auto &fp = this->s.fp;
        fp.st(0) = fp.st(0) - static_cast<long double>(std::bit_cast<float>(offset_bits));
        return native_tu15_x87::single_spill(fp.st(0), fp.status);
    }
    bool fp_is_below_floor(std::uint32_t eps_bits) {
        auto &fp = this->s.fp;
        this->publish(0x2501ebu);
        fp.push(static_cast<long double>(std::bit_cast<float>(eps_bits)));
        this->s.flags = this->flags;
        this->s.compare_and_pop(fp.st(1));
        this->flags = this->s.flags;
        fp.st(0) = fp.st(0);
        fp.pop();
        return !(this->flags.cf || this->flags.zf);
    }
    void finish_zero() {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->gp[ecx] = this->pop(0x2501fau);
        this->ret(0x2501fbu, 0u);
        this->publish(0x2501fbu);
    }
    bool clamp_to_one(std::uint32_t val_bits, std::uint32_t one_bits) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(val_bits));
        this->s.xmm[1] = _mm_set_ss(std::bit_cast<float>(one_bits));
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        if (!(this->flags.cf || this->flags.zf)) {
            this->s.xmm[0] = this->s.xmm[1];
            return true;
        }
        return false;
    }
    void finish_clamped() {
        this->gp[ecx] = this->pop(0x250211u);
        this->ret(0x250212u, 0u);
        this->publish(0x250212u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_compute_particle_speed_clamped::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x2501c0u, 0x250212u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_effect_particle_frame_compute_particle_speed_clamped_detail
