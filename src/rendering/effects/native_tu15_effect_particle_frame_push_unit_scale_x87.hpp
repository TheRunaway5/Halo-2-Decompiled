#pragma once
// Boundary adapter for particle frame unit scale x87 load, 22B780.
#include "rendering/effects/native_tu15_effect_particle_frame_push_unit_scale_x87_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_effect_particle_frame_push_unit_scale_x87_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_particle_frame_push_unit_scale_x87;
using Access = logic::effect_particle_frame_push_unit_scale_x87::Access;
using Outcome = logic::effect_particle_frame_push_unit_scale_x87::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_PUSH_UNIT_SCALE_X87"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_PUSH_UNIT_SCALE_X87"); return v; }
enum Branch : unsigned { pushed, branch_count };
static_assert(unsigned(Outcome::pushed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame push unit scale x87"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x22b780u };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::one_const_r) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}
    void push_and_finish(std::uint32_t bits) {
        this->publish(0x22b780u);
        this->s.fp.push(static_cast<long double>(std::bit_cast<float>(bits)));
        this->ret(0x22b786u, 0u);
        this->publish(0x22b786u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_push_unit_scale_x87::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x22b780u, 0x22b786u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_effect_particle_frame_push_unit_scale_x87_detail
