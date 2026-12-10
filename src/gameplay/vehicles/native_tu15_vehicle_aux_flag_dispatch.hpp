#pragma once
// Boundary adapter for vehicle auxiliary state flag toggle dispatch, 1DA710
// (native_tu15_vehicle_aux_flag_dispatch_systems.hpp).
// ABI: ECX = item_ptr -> RET 0.
// HALO2_REFERENCE_VEHICLE_AUX_FLAG_DISPATCH=1 restores the translated body.
// HALO2_VERIFY_VEHICLE_AUX_FLAG_DISPATCH=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/vehicles/native_tu15_vehicle_aux_flag_dispatch_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_vehicle_aux_flag_dispatch_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_vehicle_aux_flag_dispatch;
using Access = logic::vehicle_aux_flag_dispatch::Access;
using Outcome = logic::vehicle_aux_flag_dispatch::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_VEHICLE_AUX_FLAG_DISPATCH"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_VEHICLE_AUX_FLAG_DISPATCH"); return v; }
enum Branch : unsigned {
    gate_inactive,
    low_branch_not_ready,
    low_branch_secondary_set,
    low_branch_dispatched,
    high_branch_secondary_clear,
    high_branch_dispatched,
    branch_count,
};
static_assert(unsigned(Outcome::high_branch_dispatched) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Vehicle aux flag dispatch"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1da710u, // item_flags_read
    0x1da72du, // item_target_enable_read
    0x1da740u, // item_target_disable_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::item_target_disable_read) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t ecx_val() const { return this->gp[ecx]; }

    bool test_mask32(std::uint32_t flags, std::uint32_t mask) {
        this->flags.logic(flags & mask, 4);
        return !this->flags.zf;
    }
    bool test_ah_mask(std::uint32_t flags, std::uint8_t mask) {
        this->flags.logic(((flags >> 8u) & 0xffu) & mask, 1);
        return !this->flags.zf;
    }
    void call_enable_and_finish(std::uint32_t tid, std::uint32_t mode, std::uint32_t target) {
        this->push(0x1da730u, mode);
        this->push(0x1da732u, tid);
        this->call_routed(route, 0x1da733u, 0x1da738u, target);
        this->ret(0x1da738u, 0u);
        this->publish(0x1da738u);
    }
    void call_disable(std::uint32_t tid, std::uint32_t mode, std::uint32_t target) {
        this->push(0x1da743u, mode);
        this->push(0x1da748u, tid);
        this->call_routed(route, 0x1da749u, 0x1da74eu, target);
    }
    void finish_common() {
        this->ret(0x1da74eu, 0u);
        this->publish(0x1da74eu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == item_flags_read || a == item_target_enable_read) this->gp[eax] = value;
        else if (a == item_target_disable_read) this->gp[ecx] = value;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::vehicle_aux_flag_dispatch::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x1da710u, 0x1da74eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_vehicle_aux_flag_dispatch_detail
