#pragma once
// Boundary adapter for Havok conveyor surface response constructor A, 31F720
// (native_tu15_havok_conveyor_surface_ctor_a_systems.hpp).
// ABI: ECX = this -> EAX = this (RET 0).
// HALO2_REFERENCE_HAVOK_CONVEYOR_SURFACE_CTOR_A=1 restores the translated body.
// HALO2_VERIFY_HAVOK_CONVEYOR_SURFACE_CTOR_A=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/world/native_tu15_havok_conveyor_surface_ctor_a_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_havok_conveyor_surface_ctor_a_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_havok_conveyor_surface_ctor_a;
using Access = logic::havok_conveyor_surface_ctor_a::Access;
using Outcome = logic::havok_conveyor_surface_ctor_a::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_HAVOK_CONVEYOR_SURFACE_CTOR_A"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_HAVOK_CONVEYOR_SURFACE_CTOR_A"); return v; }
enum Branch : unsigned { constructed, branch_count };
static_assert(unsigned(Outcome::constructed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Havok conveyor surface ctor A"}; return v; }

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const {
        return a == Access::primary_vtable_write ? 0x31f728u : 0x31f72eu;
    }

    std::uint32_t save_self_and_call_base(std::uint32_t target) {
        this->push(0x31f720u, this->gp[esi]);
        this->gp[esi] = this->gp[ecx];
        this->call_routed(route, 0x31f723u, 0x31f728u, target);
        return this->gp[esi];
    }

    void finish() {
        this->gp[eax] = this->gp[esi];
        this->gp[esi] = this->pop(0x31f737u);
        this->ret(0x31f738u, 0u);
        this->publish(0x31f738u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::havok_conveyor_surface_ctor_a::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x31f720u, 0x31f738u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_havok_conveyor_surface_ctor_a_detail
