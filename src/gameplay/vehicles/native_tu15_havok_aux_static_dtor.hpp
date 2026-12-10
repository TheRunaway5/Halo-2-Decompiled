#pragma once
// Boundary adapter for Havok vehicle auxiliary static destructor thunk, 383B30
// (native_tu15_havok_aux_static_dtor_systems.hpp).
// ABI: void -> tail JMP 0x2F7A10 with ECX = 0x48CDC4.
// HALO2_REFERENCE_HAVOK_AUX_STATIC_DTOR=1 restores the translated body.
// HALO2_VERIFY_HAVOK_AUX_STATIC_DTOR=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/vehicles/native_tu15_havok_aux_static_dtor_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_havok_aux_static_dtor_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_havok_aux_static_dtor;
using Outcome = logic::havok_aux_static_dtor::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_HAVOK_AUX_STATIC_DTOR"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_HAVOK_AUX_STATIC_DTOR"); return v; }
enum Branch : unsigned {
    tail_dispatched,
    branch_count,
};
static_assert(unsigned(Outcome::tail_dispatched) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Havok aux static dtor"}; return v; }

template<class State, class TailChild> struct Adapter : Port<State> {
    TailChild &tail_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, TailChild &tc)
        : Port<State>(s, c, t, {}), tail_child(tc) {}

    void tail_enter_dtor(std::uint32_t singleton_addr, std::uint32_t target) {
        this->gp[ecx] = singleton_addr;
        this->reached(Branch::tail_dispatched);
        this->at(0x383b35u);
        this->enter(target, tail_child);
    }

    void run() {
        (void)logic::havok_aux_static_dtor::run(*this);
    }
};

template<class State, class Reference, class TailChild>
bool bridge(State &s, Reference reference, TailChild tail_child) {
    return run_owner(s, 0x383b30u, 0x383b35u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, TailChild>(v, c, t, tail_child); });
}
} // namespace halo2::native_havok_aux_static_dtor_detail
