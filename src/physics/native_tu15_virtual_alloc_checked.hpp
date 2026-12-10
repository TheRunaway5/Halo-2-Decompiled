#pragma once
// Boundary adapter for checked VirtualAlloc wrapper, 11E150
// (native_tu15_virtual_alloc_checked_systems.hpp).
// ABI: [ESP+4] = size_bytes -> EAX = ptr (RET 4).
// HALO2_REFERENCE_VIRTUAL_ALLOC_CHECKED=1 restores the translated body.
// HALO2_VERIFY_VIRTUAL_ALLOC_CHECKED=1 records the native run and replays
// the unmodified translated body against it.
#include "physics/native_tu15_virtual_alloc_checked_systems.hpp"
#include "physics/native_tu15_pool_startup_port.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_virtual_alloc_checked_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_virtual_alloc_checked;
using Access = logic::virtual_alloc_checked::Access;
using Outcome = logic::virtual_alloc_checked::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_VIRTUAL_ALLOC_CHECKED"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_VIRTUAL_ALLOC_CHECKED"); return v; }
enum Branch : unsigned { succeeded, failed_null, branch_count };
static_assert(unsigned(Outcome::failed_null) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Virtual alloc checked"}; return v; }

template<class State, class Route, class VirtualAlloc> struct Adapter : halo2::native_pool_startup_detail::PoolStartupPort<State, 0x12a0u> {
    Route &route;
    VirtualAlloc &virtual_alloc;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, VirtualAlloc &va)
        : halo2::native_pool_startup_detail::PoolStartupPort<State, 0x12a0u>(s, c, t, {}), route(r), virtual_alloc(va) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0x11e150u; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }

    std::uint32_t push_and_call_alloc(std::uint32_t sz, std::uint32_t prot, std::uint32_t flg, std::uint32_t base) {
        this->push(0x11e154u, this->gp[esi]);
        this->push(0x11e155u, prot);
        this->push(0x11e157u, flg);
        this->push(0x11e15cu, sz);
        this->push(0x11e15du, base);
        this->call(0x11e15fu, 0x11f404u, 0x33785cu, virtual_alloc);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }

    bool is_null_ptr(std::uint32_t ptr) {
        this->flags.logic(ptr & ptr, 4);
        return this->flags.zf;
    }

    void call_fail_handler(std::uint32_t target) {
        this->call_routed(route, 0x11e16au, 0x11f40fu, target);
    }

    void finish() {
        this->gp[eax] = this->gp[esi];
        this->gp[esi] = this->pop(0x11e171u);
        this->ret(0x11e172u, logic::ret_pop_bytes);
        this->publish(0x11e172u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        if (a == Access::arg_size_read) this->gp[eax] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::virtual_alloc_checked::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class VirtualAlloc>
bool bridge(State &s, Reference reference, Route route, VirtualAlloc virtual_alloc) {
    return run_owner(s, 0x11f3f0u, 0x11f412u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, VirtualAlloc>(v, c, t, route, virtual_alloc);
        });
}
} // namespace halo2::native_virtual_alloc_checked_detail
