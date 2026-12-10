#pragma once
// Boundary adapter for Havok static action-group atexit destructor B, 383C00
// (native_tu15_havok_static_group_dtor_b_systems.hpp).
// ABI: void -> sets ECX = 0x48D0A0 and tail-calls run_31f810.
// HALO2_REFERENCE_HAVOK_STATIC_GROUP_DTOR_B=1 restores the translated body.
// HALO2_VERIFY_HAVOK_STATIC_GROUP_DTOR_B=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/native_tu15_havok_static_group_dtor_b_systems.hpp"

namespace halo2::native_havok_static_group_dtor_b_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_havok_static_group_dtor_b;
using Access = logic::havok_static_group_dtor_b::Access;
using Outcome = logic::havok_static_group_dtor_b::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_HAVOK_STATIC_GROUP_DTOR_B"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_HAVOK_STATIC_GROUP_DTOR_B"); return v; }
enum Branch : unsigned { dispatched, branch_count };
static_assert(unsigned(Outcome::dispatched) == Branch::dispatched);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Havok static group dtor B"}; return v; }

template<class State, class DtorThunk> struct Adapter : Port<State> {
    DtorThunk dtor_thunk;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, DtorThunk d)
        : Port<State>(s, c, t, {}), dtor_thunk(d) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0x383c00u; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void bind_and_tail_call(std::uint32_t instance_addr, std::uint32_t target) {
        this->gp[ecx] = instance_addr;
        this->at(0x383c05u);
        this->enter(target, dtor_thunk);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::havok_static_group_dtor_b::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class DtorThunk>
bool bridge(State &s, Reference reference, DtorThunk dtor_thunk) {
    return run_owner(s, 0x383c00u, 0x383c05u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, DtorThunk>(v, c, t, dtor_thunk);
        });
}
} // namespace halo2::native_havok_static_group_dtor_b_detail
