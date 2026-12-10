#pragma once
// Boundary adapter for checked VirtualFree wrapper, 11E180
// (native_tu15_virtual_free_checked_systems.hpp).
// ABI: [ESP+4] = base_ptr -> RET 4.
// HALO2_REFERENCE_VIRTUAL_FREE_CHECKED=1 restores the translated body.
// HALO2_VERIFY_VIRTUAL_FREE_CHECKED=1 records the native run and replays
// the unmodified translated body against it.
#include "physics/native_tu15_virtual_free_checked_systems.hpp"
#include "physics/native_tu15_pool_startup_port.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_virtual_free_checked_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_virtual_free_checked;
using Access = logic::virtual_free_checked::Access;
using Outcome = logic::virtual_free_checked::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_VIRTUAL_FREE_CHECKED"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_VIRTUAL_FREE_CHECKED"); return v; }
enum Branch : unsigned { succeeded, failed, branch_count };
static_assert(unsigned(Outcome::failed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Virtual free checked"}; return v; }

template<class State, class Route, class VirtualFree> struct Adapter : halo2::native_pool_startup_detail::PoolStartupPort<State, 0x12a0u> {
    Route &route;
    VirtualFree &virtual_free;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, VirtualFree &vf)
        : halo2::native_pool_startup_detail::PoolStartupPort<State, 0x12a0u>(s, c, t, {}), route(r), virtual_free(vf) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0x11e180u; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }

    std::uint32_t push_and_call_free(std::uint32_t base, std::uint32_t ftype, std::uint32_t sz) {
        this->push(0x11e184u, ftype);
        this->push(0x11e189u, sz);
        this->push(0x11e18bu, base);
        this->call(0x11e18cu, 0x11f431u, 0x33788au, virtual_free);
        return this->gp[eax];
    }

    bool is_zero_result(std::uint32_t ok) {
        this->flags.logic(ok & ok, 4);
        return this->flags.zf;
    }

    void call_fail_handler(std::uint32_t target) {
        this->call_routed(route, 0x11e195u, 0x11f43au, target);
    }

    void finish() {
        this->ret(0x11e19au, logic::ret_pop_bytes);
        this->publish(0x11e19au);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        if (a == Access::arg_base_read) this->gp[eax] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::virtual_free_checked::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class VirtualFree>
bool bridge(State &s, Reference reference, Route route, VirtualFree virtual_free) {
    return run_owner(s, 0x11f420u, 0x11f43au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, VirtualFree>(v, c, t, route, virtual_free);
        });
}
} // namespace halo2::native_virtual_free_checked_detail
