#pragma once
// Boundary adapter for initializing the static effect render globals struct, 380E70.
#include "rendering/effects/native_tu15_effect_particle_frame_init_effect_render_globals_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_effect_particle_frame_init_effect_render_globals_detail {
using native_object_tick_detail::Trace;
inline void set_low_word(std::uint32_t &reg, std::uint32_t value) { reg = (reg & 0xffff0000u) | (value & 0xffffu); }
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_particle_frame_init_effect_render_globals;
using Access = logic::effect_particle_frame_init_effect_render_globals::Access;
using Outcome = logic::effect_particle_frame_init_effect_render_globals::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_INIT_EFFECT_RENDER_GLOBALS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_INIT_EFFECT_RENDER_GLOBALS"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame init_effect_render_globals"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x380e76u, 0x380e85u, 0x380e8cu, 0x380e92u, 0x380e98u, 0x380e9eu, 0x380ea4u,
    0x380ea9u, 0x380eafu, 0x380eb5u, 0x380ebbu, 0x380ec3u, 0x380ecbu, 0x380ed3u,
    0x380edbu, 0x380ee3u, 0x380ee9u, 0x380eefu, 0x380ef5u, 0x380efbu, 0x380f03u,
    0x380f0bu, 0x380f11u, 0x380f17u, 0x380f1fu, 0x380f27u, 0x380f2fu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::float_54_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::seed_word_r) set_low_word(this->gp[esi], v);
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    void enter() {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->push(0x380e75u, this->gp[esi]);
    }
    void prepare_constants() {
        this->gp[edx] = logic::kEffectTagGroup;
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | logic::kInvalidHandle, 4);
    }
    void finish() {
        this->gp[esi] = this->pop(0x380f37u);
        this->ret(0x380f38u, 0u);
        this->publish(0x380f38u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_init_effect_render_globals::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x380e70u, 0x380f38u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_effect_particle_frame_init_effect_render_globals_detail
