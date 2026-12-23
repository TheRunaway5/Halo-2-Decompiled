#pragma once
// Boundary adapter for building a particle impact orientation basis, 250220.
#include "rendering/effects/native_tu15_effect_particle_frame_build_particle_impact_basis_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_effect_particle_frame_build_particle_impact_basis_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_particle_frame_build_particle_impact_basis;
using Access = logic::effect_particle_frame_build_particle_impact_basis::Access;
using Outcome = logic::effect_particle_frame_build_particle_impact_basis::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_BUILD_PARTICLE_IMPACT_BASIS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_BUILD_PARTICLE_IMPACT_BASIS"); return v; }
enum Branch : unsigned { from_collision, from_particle, branch_count };
static_assert(unsigned(Outcome::from_particle) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame build_particle_impact_basis"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x25023cu, 0x25023eu, 0x250242u, 0x250245u, 0x250248u, 0x25024cu, 0x250252u,
    0x250256u, 0x250258u, 0x25025cu, 0x25025fu, 0x250265u,
    0x250269u, 0x25026bu, 0x25026fu, 0x250272u, 0x250275u, 0x250278u, 0x25027eu, 0x250285u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::vel_y_w) + 1u);

template<class State, class Child>
struct Adapter : Port<State> {
    Child &child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Child &ch) : Port<State>(s, c, t, {}), child(ch) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::pos_x_r:
        case Access::pos_y_r:
        case Access::default_up_ptr_r:
        case Access::up_z_r:
        case Access::vel_y_r: this->gp[edx] = v; break;
        case Access::pos_z_r:
        case Access::up_x_r:
        case Access::up_y_r:
        case Access::vel_x_r:
        case Access::fallback_dir_r: this->gp[ecx] = v; break;
        case Access::vel_z_r: this->gp[eax] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    void enter() { this->gp[esp] = this->flags.minus(this->gp[esp], logic::kFrameSize, 4); }
    bool has_collision_frame() {
        this->flags.logic(this->gp[ecx] & this->gp[ecx], 4);
        return !this->flags.zf;
    }
    void call_basis_from_collision() {
        this->gp[eax] = this->gp[ecx] + offsetof(logic::CollisionFrame, up_x);
        this->push(0x25022au, this->gp[eax]);
        this->gp[edx] = this->gp[ecx] + offsetof(logic::CollisionFrame, normal_x);
        this->gp[eax] = this->gp[esi];
        this->call_routed(child, 0x250230u, 0x250235u, logic::kBuildBasisFromVectorsTarget);
    }
    void finish_collision() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameSize, 4);
        this->ret(0x250238u, 0u);
        this->publish(0x250238u);
    }
    std::uint32_t frame_sp() const { return this->gp[esp]; }
    std::uint32_t select_particle_pos() {
        this->gp[ecx] = this->gp[eax] + offsetof(logic::ParticleDatum, pos_x);
        return this->gp[ecx];
    }
    std::uint32_t advance_particle_to_vel() {
        this->gp[eax] = this->flags.plus(this->gp[eax], offsetof(logic::ParticleDatum, vel_x), 4);
        return this->gp[eax];
    }
    void set_eax_local_vel(std::uint32_t sp) { this->gp[eax] = sp; }
    void call_normalize_and_basis() {
        this->call_routed(child, 0x250289u, 0x25028eu, logic::kNormalizeOrFallbackTarget);
        this->gp[ecx] = this->gp[esp] + 0xcu;
        this->push(0x250292u, this->gp[ecx]);
        this->gp[edx] = this->gp[eax];
        this->gp[ecx] = this->gp[esp] + 0x1cu;
        this->gp[eax] = this->gp[esi];
        this->call_routed(child, 0x25029bu, 0x2502a0u, logic::kBuildBasisFromVectorsTarget);
    }
    void finish_particle() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameSize, 4);
        this->ret(0x2502a3u, 0u);
        this->publish(0x2502a3u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_build_particle_impact_basis::run(memory, *this)));
    }
};

template<class State, class Reference, class Child>
bool bridge(State &s, Reference reference, Child child) {
    return run_owner(s, 0x250220u, 0x2502a3u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Child>(v, c, t, child); });
}
} // namespace halo2::native_effect_particle_frame_build_particle_impact_basis_detail
