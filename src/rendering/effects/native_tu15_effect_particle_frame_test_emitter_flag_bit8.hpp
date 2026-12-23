#pragma once
// Boundary adapter for particle frame emitter flag bit 8 query, 22AD50.
#include "rendering/effects/native_tu15_effect_particle_frame_test_emitter_flag_bit8_systems.hpp"
#include "gameplay/units/native_tu15_observed_effect_owner.hpp"

namespace halo2::native_effect_particle_frame_test_emitter_flag_bit8_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_effect_particle_frame_test_emitter_flag_bit8;
using Access = logic::effect_particle_frame_test_emitter_flag_bit8::Access;
using Outcome = logic::effect_particle_frame_test_emitter_flag_bit8::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_TEST_EMITTER_FLAG_BIT8"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_TEST_EMITTER_FLAG_BIT8"); return v; }
enum Branch : unsigned { flag_clear, flag_set, branch_count };
static_assert(unsigned(Outcome::flag_set) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame test_emitter_flag_bit8"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x22ad50u, 0x22ad53u };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::flags_r) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t holder_ptr() const { return this->gp[ecx]; }
    void loaded(Access, std::uint32_t, std::uint32_t v) { this->gp[eax] = v; }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    bool extract_bit_and_finish(std::uint32_t fl) {
        this->gp[eax] = this->flags.right(fl, 0x8u, 4, false);
        this->gp[eax] = this->flags.logic(this->gp[eax] & 1u, 4);
        this->ret(0x22ad5bu, 0u);
        this->publish(0x22ad5bu);
        return this->gp[eax] != 0u;
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_test_emitter_flag_bit8::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return native_observed_effect::run(s, true, 0x22ad50u, 0x22ad5bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_effect_particle_frame_test_emitter_flag_bit8_detail
