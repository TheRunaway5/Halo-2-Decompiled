#pragma once
// Boundary adapter for particle frame emitter parameter getter, 22ACD0.
#include "rendering/effects/native_tu15_effect_particle_frame_read_emitter_param_80_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_effect_particle_frame_read_emitter_param_80_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_particle_frame_read_emitter_param_80;
using Access = logic::effect_particle_frame_read_emitter_param_80::Access;
using Outcome = logic::effect_particle_frame_read_emitter_param_80::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_READ_EMITTER_PARAM_80"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_READ_EMITTER_PARAM_80"); return v; }
enum Branch : unsigned { loaded, branch_count };
static_assert(unsigned(Outcome::loaded) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame read_emitter_param_80"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x22acd0u, 0x22acd3u };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::field_r) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t holder_ptr() const { return this->gp[ecx]; }
    void loaded(Access, std::uint32_t, std::uint32_t v) { this->gp[eax] = v; }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    void finish() {
        this->ret(0x22acd9u, 0u);
        this->publish(0x22acd9u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        try {
            this->reached(unsigned(logic::effect_particle_frame_read_emitter_param_80::run(memory, *this)));
        } catch (...) {
            // Both MOVs retire into EAX. A fault at the next load or RET
            // leaves the last completed MOV visible and ESP unchanged.
            this->s.gp[eax] = this->gp[eax];
            throw;
        }
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x22acd0u, 0x22acd9u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_effect_particle_frame_read_emitter_param_80_detail
