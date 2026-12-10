#pragma once
// Boundary adapter for profile binding vtable invoke tail-jump thunk, 33CE8D
// (native_tu15_profile_binding_vtable_invoke_thunk_systems.hpp).
// ABI: direct tail-jump to 33C971.
// HALO2_REFERENCE_PROFILE_BINDING_VTABLE_INVOKE_THUNK=1 restores the translated body.
// HALO2_VERIFY_PROFILE_BINDING_VTABLE_INVOKE_THUNK=1 records and replays against reference.
#include "input/native_tu15_profile_binding_vtable_invoke_thunk_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "input/native_tu15_profile_binding_port.hpp"

namespace halo2::native_profile_binding_vtable_invoke_thunk_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_profile_binding_vtable_invoke_thunk;
using Outcome = logic::profile_binding_vtable_invoke_thunk::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PROFILE_BINDING_VTABLE_INVOKE_THUNK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PROFILE_BINDING_VTABLE_INVOKE_THUNK"); return v; }
enum Branch : unsigned { tail_jumped, branch_count };
static_assert(unsigned(Outcome::tail_jumped) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Profile binding vtable invoke thunk"}; return v; }

template<class State, class InvokeChild, bool PublishInstructions = false>
struct Adapter : native_profile_binding_detail::Port<State, PublishInstructions> {
    InvokeChild &invoke_child;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, InvokeChild &ic)
        : native_profile_binding_detail::Port<State, PublishInstructions>(s, c, t, {}), invoke_child(ic) {}

    void tail_jump_invoke(std::uint32_t target) {
        this->at(0x33ce8du);
        this->enter(target, invoke_child);
        this->publish(0x33ce8du);
    }

    void run() {
        const auto outcome = logic::profile_binding_vtable_invoke_thunk::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class InvokeChild>
void run_native(State &s, InvokeChild invoke_child) {
    Adapter<State, InvokeChild, true> owner(s, nullptr, nullptr, invoke_child);
    owner.run();
}

template<class State, class Reference, class InvokeChild>
bool bridge(State &s, Reference reference, InvokeChild invoke_child) {
    return run_owner(s, 0x33ce8du, 0x33ce8du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, InvokeChild>(v, c, t, invoke_child);
        });
}
} // namespace halo2::native_profile_binding_vtable_invoke_thunk_detail
