#pragma once
// Boundary adapter for conveyor static initializer B, 383440
// (native_tu15_conveyor_static_init_b_systems.hpp).
// ABI: void () -> RET 0.
// HALO2_REFERENCE_CONVEYOR_STATIC_INIT_B=1 restores the translated body.
// HALO2_VERIFY_CONVEYOR_STATIC_INIT_B=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/world/native_tu15_conveyor_static_init_b_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_conveyor_static_init_b_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_conveyor_static_init_b;
using Access = logic::conveyor_static_init_b::Access;
using Outcome = logic::conveyor_static_init_b::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CONVEYOR_STATIC_INIT_B"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CONVEYOR_STATIC_INIT_B"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Conveyor static init B"}; return v; }

template<class State, class Route, class CtorA> struct Adapter : Port<State> {
    Route &route;
    CtorA &ctor_a;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, CtorA &ca)
        : Port<State>(s, c, t, {}), route(r), ctor_a(ca) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0x383440u; }

    void construct_static_instance(std::uint32_t instance_addr) {
        this->gp[ecx] = instance_addr;
        this->call(0x383445u, 0x38344au, 0x31f720u, ctor_a);
    }

    void register_atexit(std::uint32_t dtor_addr, std::uint32_t atexit_target) {
        this->push(0x38344au, dtor_addr);
        this->call_routed(route, 0x38344fu, 0x383454u, atexit_target);
    }

    void finish() {
        this->gp[ecx] = this->pop(0x383454u);
        this->ret(0x383455u, 0u);
        this->publish(0x383455u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::conveyor_static_init_b::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class CtorA>
bool bridge(State &s, Reference reference, Route route, CtorA ctor_a) {
    return run_owner(s, 0x383440u, 0x383455u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, CtorA>(v, c, t, route, ctor_a);
        });
}
} // namespace halo2::native_conveyor_static_init_b_detail
