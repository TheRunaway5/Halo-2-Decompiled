#pragma once
// Boundary adapter for profile binding COM vtable dispatcher, 33C971
// (native_tu15_profile_binding_vtable_invoke_systems.hpp).
// ABI: stdcall (host*, idx, param) -> HRESULT, RET 12. Routed: indirect vtable+0x54.
// HALO2_REFERENCE_PROFILE_BINDING_VTABLE_INVOKE=1 restores the translated body.
// HALO2_VERIFY_PROFILE_BINDING_VTABLE_INVOKE=1 records and replays against reference.
#include "input/native_tu15_profile_binding_vtable_invoke_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "input/native_tu15_profile_binding_port.hpp"

namespace halo2::native_profile_binding_vtable_invoke_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_profile_binding_vtable_invoke;
using Access = logic::profile_binding_vtable_invoke::Access;
using Outcome = logic::profile_binding_vtable_invoke::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PROFILE_BINDING_VTABLE_INVOKE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PROFILE_BINDING_VTABLE_INVOKE"); return v; }
enum Branch : unsigned {
    entry_null,
    both_targets_null,
    invoked_primary_48,
    invoked_fallback_44,
    branch_count,
};
static_assert(unsigned(Outcome::invoked_fallback_44) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Profile binding vtable invoke"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x33c971u, 0x33c975u, 0x33c979u, 0x33c981u, 0x33c987u,
    0x33c998u, 0x33c99eu, 0x33c98au, 0x33c98eu, 0x33c993u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::vtable_method_read) + 1u);

template<class State, class Route, bool PublishInstructions = false>
struct Adapter : native_profile_binding_detail::Port<State, PublishInstructions> {
    Route &route;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : native_profile_binding_detail::Port<State, PublishInstructions>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }

    bool is_nonzero32(std::uint32_t v) {
        this->at(0x33c97du);
        this->flags.logic(v & v, 4);
        this->at(0x33c97fu);
        return !this->flags.zf;
    }
    bool is_nonzero_cmp0(std::uint32_t v, std::uint32_t site) {
        this->flags.minus(v, 0u, 4);
        this->at(site);
        return !this->flags.zf;
    }
    void push_arg2(std::uint32_t arg2) { this->push_after_read(0x33c98au, arg2); }
    void push_entry_and_set_this(std::uint32_t entry, std::uint32_t target_obj) {
        this->push(0x33c990u, entry);
        this->at(0x33c991u);
        this->gp[ecx] = target_obj;
    }
    void call_method(std::uint32_t target) {
        this->push_after_read(0x33c993u, 0x33c996u);
        this->enter(target, [&](State &v) { route(v, target, 0x33c993u); });
        this->at(0x33c996u);
    }
    void set_fail_and_finish(std::uint32_t hr, std::uint32_t pop_bytes) {
        this->at(0x33c9a3u);
        this->gp[eax] = hr;
        this->ret(0x33c9a8u, pop_bytes);
        this->publish(0x33c9a8u);
    }
    void finish(std::uint32_t pop_bytes) {
        this->ret(0x33c9a8u, pop_bytes);
        this->publish(0x33c9a8u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case arg_host_read:
        case primary_load_read:
        case fallback_load_read: this->gp[eax] = v; break;
        case arg_index_read:
        case entry_read: this->gp[ecx] = v; break;
        case target_vtable_read: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::profile_binding_vtable_invoke::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Route>
void run_native(State &s, Route route) {
    Adapter<State, Route, true> owner(s, nullptr, nullptr, route);
    owner.run();
}

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x33c971u, 0x33c9a8u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_profile_binding_vtable_invoke_detail
