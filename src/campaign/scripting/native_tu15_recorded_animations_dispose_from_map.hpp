#pragma once
// Boundary adapter for recorded animations map-dispose helper, 203610
// (native_tu15_recorded_animations_dispose_from_map_systems.hpp).
// ABI: void -> void (RET 0).
// HALO2_REFERENCE_RECORDED_ANIMATIONS_DISPOSE_FROM_MAP=1 restores the translated body.
// HALO2_VERIFY_RECORDED_ANIMATIONS_DISPOSE_FROM_MAP=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "campaign/scripting/native_tu15_recorded_animations_dispose_from_map_systems.hpp"

namespace halo2::native_recorded_animations_dispose_from_map_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_recorded_animations_dispose_from_map;
using Access = logic::recorded_animations_dispose_from_map::Access;
using Outcome = logic::recorded_animations_dispose_from_map::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RECORDED_ANIMATIONS_DISPOSE_FROM_MAP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RECORDED_ANIMATIONS_DISPOSE_FROM_MAP"); return v; }
enum Branch : unsigned { disposed, branch_count };
static_assert(unsigned(Outcome::disposed) == Branch::disposed);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Recorded animations dispose from map"}; return v; }

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const {
        return a == Access::header_ptr_read ? 0x203610u : 0x203615u;
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        if (a == Access::header_ptr_read) {
            this->gp[eax] = value;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish() {
        this->ret(0x203619u, 0u);
        this->publish(0x203619u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::recorded_animations_dispose_from_map::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x203610u, 0x203619u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_recorded_animations_dispose_from_map_detail
