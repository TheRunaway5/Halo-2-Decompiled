#pragma once
// Boundary adapter for Havok static action-group atexit destructor A, 383BF0
// (native_tu15_havok_static_group_dtor_a_systems.hpp).
// ABI: void -> sets ECX = 0x48D1B0 and tail-calls run_31f660.
// HALO2_REFERENCE_HAVOK_STATIC_GROUP_DTOR_A=1 restores the translated body.
// HALO2_VERIFY_HAVOK_STATIC_GROUP_DTOR_A=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/native_tu15_havok_static_group_dtor_a_systems.hpp"

namespace halo2::native_havok_static_group_dtor_a_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_havok_static_group_dtor_a;
using Access = logic::havok_static_group_dtor_a::Access;
using Outcome = logic::havok_static_group_dtor_a::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_HAVOK_STATIC_GROUP_DTOR_A"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_HAVOK_STATIC_GROUP_DTOR_A"); return v; }
enum Branch : unsigned { dispatched, branch_count };
static_assert(unsigned(Outcome::dispatched) == Branch::dispatched);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Havok static group dtor A"}; return v; }

template<class State, class DtorChild> struct Adapter : Port<State> {
    DtorChild dtor_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, DtorChild d)
        : Port<State>(s, c, t, {}), dtor_child(d) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0x383bf0u; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void bind_and_tail_call(std::uint32_t instance_addr, std::uint32_t target) {
        this->gp[ecx] = instance_addr;
        this->at(0x383bf5u);
        this->enter(target, dtor_child);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::havok_static_group_dtor_a::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class DtorChild>
bool bridge(State &s, Reference reference, DtorChild dtor_child) {
    return run_owner(s, 0x383bf0u, 0x383bf5u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, DtorChild>(v, c, t, dtor_child);
        });
}
} // namespace halo2::native_havok_static_group_dtor_a_detail
