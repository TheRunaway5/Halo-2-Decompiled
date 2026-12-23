#pragma once
// Boundary adapter for spawning an impact effect from a particle collision, 2502B0.
#include "rendering/effects/native_tu15_effect_particle_frame_spawn_particle_impact_effect_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_effect_particle_frame_spawn_particle_impact_effect_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_particle_frame_spawn_particle_impact_effect;
using Access = logic::effect_particle_frame_spawn_particle_impact_effect::Access;
using Outcome = logic::effect_particle_frame_spawn_particle_impact_effect::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_SPAWN_PARTICLE_IMPACT_EFFECT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_SPAWN_PARTICLE_IMPACT_EFFECT"); return v; }
enum Branch : unsigned { spawned, branch_count };
static_assert(unsigned(Outcome::spawned) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame spawn_particle_impact_effect"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2502c9u, 0x2502dfu, 0x2502edu, 0x2502f3u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::desc_scale_b_w) + 1u);

template<class State, class Child>
struct Adapter : Port<State> {
    Child &child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Child &ch) : Port<State>(s, c, t, {}), child(ch) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::tag_arg_r) this->gp[ecx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    void enter() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::kFrameSize, 4);
        this->push(0x2502b6u, this->gp[esi]);
        this->gp[esi] = this->gp[esp] + 0x64u;
    }
    void call_build_basis() {
        this->gp[eax] = this->gp[edi];
        this->call_routed(child, 0x2502bdu, 0x2502c2u, logic::kBuildBasisTarget);
    }
    void call_compute_speed() {
        this->gp[eax] = this->gp[edi];
        this->call_routed(child, 0x2502c4u, 0x2502c9u, logic::kComputeSpeedTarget);
    }
    std::uint32_t tag_arg_addr() const { return this->gp[esp] + 0x110u; }
    std::uint32_t prepare_init_desc(std::uint32_t tag_arg) {
        this->push(0x2502d0u, 0u);
        this->gp[eax] = this->gp[esi];
        this->push(0x2502d4u, this->gp[eax]);
        this->push(0x2502d5u, logic::kEffectCategoryImpact);
        this->push(0x2502d7u, tag_arg);
        this->gp[edx] = this->gp[esp] + 0x14u;
        this->s.xmm[1] = this->s.xmm[0];
        return this->gp[edx];
    }
    void call_init_desc() {
        this->call_routed(child, 0x2502e7u, 0x2502ecu, logic::kInitEffectDescTarget);
    }
    std::uint32_t prepare_dispatch_effect() {
        this->push(0x2502ecu, this->gp[edx]);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1]));
    }
    std::uint32_t current_esp() const { return this->gp[esp]; }
    void call_dispatch_effect() {
        this->call_routed(child, 0x2502f9u, 0x2502feu, logic::kDispatchEffectTarget);
    }
    void finish() {
        this->gp[esi] = this->pop(0x2502feu);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameSize, 4);
        this->ret(0x250305u, 4u);
        this->publish(0x250305u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_spawn_particle_impact_effect::run(memory, *this)));
    }
};

template<class State, class Reference, class Child>
bool bridge(State &s, Reference reference, Child child) {
    return run_owner(s, 0x2502b0u, 0x250305u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Child>(v, c, t, child); });
}
} // namespace halo2::native_effect_particle_frame_spawn_particle_impact_effect_detail
