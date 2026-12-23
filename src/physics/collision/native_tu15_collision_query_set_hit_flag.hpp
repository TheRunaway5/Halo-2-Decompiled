#pragma once
// Boundary adapter for Havok collision query hit-flag setter, 325D80
// (native_tu15_collision_query_set_hit_flag_systems.hpp).
// ABI: __stdcall(bool *flag), RET 4.
// HALO2_REFERENCE_COLLISION_QUERY_SET_HIT_FLAG=1 restores the translated body.
// HALO2_VERIFY_COLLISION_QUERY_SET_HIT_FLAG=1 records the native run and
// replays the unmodified translated body against it.
#include "physics/collision/native_tu15_collision_query_set_hit_flag_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_collision_query_set_hit_flag_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_set_hit_flag;
using Outcome = logic::collision_query_set_hit_flag::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_SET_HIT_FLAG");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_SET_HIT_FLAG");
    return v;
}
enum Branch : unsigned {
    marked,
    branch_count,
};
static_assert(unsigned(Outcome::marked) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query set hit flag"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    void mark_hit_flag() {
        auto &gp = this->gp;
        gp[eax] = this->read(0x325d80u, gp[esp] + logic::kFlagArgOffset, 4);
        this->store(0x325d84u, gp[eax], 1, logic::kHitValue);
        this->ret(0x325d87u, 4u);
        this->publish(0x325d87u);
    }

    void run() {
        const auto outcome = logic::collision_query_set_hit_flag::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
inline bool bridge(State &s, Reference reference) {
    return run_owner(
        s, 0x325d80u, 0x325d87u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>{v, c, t}; });
}
} // namespace halo2::native_collision_query_set_hit_flag_detail
