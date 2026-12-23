#pragma once
// Boundary adapter for particle frame render counters reset, 22C480.
#include "rendering/effects/native_tu15_effect_particle_frame_reset_render_counters_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_effect_particle_frame_reset_render_counters_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_particle_frame_reset_render_counters;
using Access = logic::effect_particle_frame_reset_render_counters::Access;
using Outcome = logic::effect_particle_frame_reset_render_counters::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_RESET_RENDER_COUNTERS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_RESET_RENDER_COUNTERS"); return v; }
enum Branch : unsigned { cleared, branch_count };
static_assert(unsigned(Outcome::cleared) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame reset render counters"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x22c480u,
    0x22c488u, 0x22c48au, 0x22c48du, 0x22c490u, 0x22c493u,
    0x22c496u, 0x22c499u, 0x22c49cu, 0x22c49fu, 0x22c4a2u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::slot9_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t v) { this->gp[ecx] = v; }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    void clear_eax() { this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4); }
    void finish() {
        this->ret(0x22c4a5u, 0u);
        this->publish(0x22c4a5u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_reset_render_counters::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x22c480u, 0x22c4a5u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_effect_particle_frame_reset_render_counters_detail
