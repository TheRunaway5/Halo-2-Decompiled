#pragma once
// Boundary adapter for Havok static action-group destructor thunk, 31F810
// (native_tu15_havok_action_group_dtor_thunk_systems.hpp).
// ABI: ECX = this -> tail-calls run_31f660.
// HALO2_REFERENCE_HAVOK_ACTION_GROUP_DTOR_THUNK=1 restores the translated body.
// HALO2_VERIFY_HAVOK_ACTION_GROUP_DTOR_THUNK=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/native_tu15_havok_action_group_dtor_thunk_systems.hpp"

namespace halo2::native_havok_action_group_dtor_thunk_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_havok_action_group_dtor_thunk;
using Access = logic::havok_action_group_dtor_thunk::Access;
using Outcome = logic::havok_action_group_dtor_thunk::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_HAVOK_ACTION_GROUP_DTOR_THUNK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_HAVOK_ACTION_GROUP_DTOR_THUNK"); return v; }
enum Branch : unsigned { forwarded, branch_count };
static_assert(unsigned(Outcome::forwarded) == Branch::forwarded);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Havok action group dtor thunk"}; return v; }

template<class State, class DtorChild> struct Adapter : Port<State> {
    DtorChild dtor_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, DtorChild d)
        : Port<State>(s, c, t, {}), dtor_child(d) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0x31f810u; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void tail_call_dtor(std::uint32_t target) {
        this->at(0x31f810u);
        this->enter(target, dtor_child);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::havok_action_group_dtor_thunk::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class DtorChild>
bool bridge(State &s, Reference reference, DtorChild dtor_child) {
    return run_owner(s, 0x31f810u, 0x31f810u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, DtorChild>(v, c, t, dtor_child);
        });
}
} // namespace halo2::native_havok_action_group_dtor_thunk_detail
