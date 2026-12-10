#pragma once
// Boundary adapter for Havok vehicle auxiliary static initializer, 383130
// (native_tu15_havok_aux_static_init_systems.hpp).
// ABI: void -> RET 0.
// HALO2_REFERENCE_HAVOK_AUX_STATIC_INIT=1 restores the translated body.
// HALO2_VERIFY_HAVOK_AUX_STATIC_INIT=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/vehicles/native_tu15_havok_aux_static_init_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_havok_aux_static_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_havok_aux_static_init;
using Outcome = logic::havok_aux_static_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_HAVOK_AUX_STATIC_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_HAVOK_AUX_STATIC_INIT"); return v; }
enum Branch : unsigned {
    initialized,
    branch_count,
};
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Havok aux static init"}; return v; }

template<class State, class Route, class CtorChild> struct Adapter : Port<State> {
    Route &route;
    CtorChild &ctor_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, CtorChild &cc)
        : Port<State>(s, c, t, {}), route(r), ctor_child(cc) {}

    void call_ctor(std::uint32_t singleton_addr) {
        this->gp[ecx] = singleton_addr;
        this->call(0x383135u, 0x38313au, 0x30bae0u, ctor_child);
    }
    void call_atexit(std::uint32_t dtor, std::uint32_t target) {
        this->push(0x38313au, dtor);
        this->call_routed(route, 0x38313fu, 0x383144u, target);
    }
    void finish() {
        this->gp[ecx] = this->pop(0x383144u);
        this->ret(0x383145u, 0u);
        this->publish(0x383145u);
    }

    void run() {
        const auto outcome = logic::havok_aux_static_init::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class CtorChild>
bool bridge(State &s, Reference reference, Route route, CtorChild ctor_child) {
    return run_owner(s, 0x383130u, 0x383145u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route, CtorChild>(v, c, t, route, ctor_child); });
}
} // namespace halo2::native_havok_aux_static_init_detail
