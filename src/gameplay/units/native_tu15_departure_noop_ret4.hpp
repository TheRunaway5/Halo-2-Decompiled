#pragma once
// Boundary adapter for departure no-op stdcall stub, 2E4D60
// (native_tu15_departure_noop_ret4_systems.hpp).
// ABI: stdcall (1 stack arg) -> no-op, RET 4.
// HALO2_REFERENCE_DEPARTURE_NOOP_RET4=1 restores the translated body.
// HALO2_VERIFY_DEPARTURE_NOOP_RET4=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/units/native_tu15_departure_noop_ret4_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_departure_noop_ret4_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_departure_noop_ret4;
using Outcome = logic::departure_noop_ret4::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_DEPARTURE_NOOP_RET4"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_DEPARTURE_NOOP_RET4"); return v; }
enum Branch : unsigned {
    returned_noop,
    branch_count,
};
static_assert(unsigned(Outcome::returned_noop) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Departure noop ret4"}; return v; }

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    void finish(std::uint32_t pop_bytes) {
        this->ret(0x2e4d60u, pop_bytes);
        this->publish(0x2e4d60u);
    }

    void run() {
        const auto outcome = logic::departure_noop_ret4::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x2e4d60u, 0x2e4d60u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_departure_noop_ret4_detail
