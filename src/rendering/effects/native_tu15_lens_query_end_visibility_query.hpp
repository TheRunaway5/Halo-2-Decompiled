#pragma once
// Boundary adapter for D3D visibility query end, 405560.
#include "rendering/effects/native_tu15_lens_query_end_visibility_query_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_lens_query_end_visibility_query_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_lens_query_end_visibility_query;
using Access = logic::lens_query_end_visibility_query::Access;
using Outcome = logic::lens_query_end_visibility_query::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LENS_QUERY_END_VISIBILITY_QUERY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LENS_QUERY_END_VISIBILITY_QUERY"); return v; }
enum Branch : unsigned { inline_no_kick, inline_kicked, flushed_no_kick, flushed_kicked, branch_count };
static_assert(unsigned(Outcome::flushed_kicked) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Lens query end visibility query"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x405561u, 0x405567u, 0x405569u, 0x40556eu, 0x40557du,
    0x405583u, 0x40558du, 0x40558fu, 0x40559du,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::device_flags_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::device_ptr_r) this->gp[esi] = v;
        else if (a == Access::push_put_r || a == Access::min_space_r || a == Access::device_flags_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter() { this->push(0x405560u, this->gp[esi]); }
    bool needs_flush(std::uint32_t put, std::uint32_t lim) {
        this->flags.minus(put, lim, 4);
        return !this->flags.cf;
    }
    std::uint32_t flush_push_buffer(std::uint32_t min_sp) {
        this->gp[ecx] = this->flags.right(min_sp, 1u, 4, false);
        this->push(0x405577u, this->gp[ecx]);
        this->call_routed(route, 0x405578u, 0x40557du, logic::kFlushPushBufferTarget);
        return this->gp[eax];
    }
    std::uint32_t advance_put(std::uint32_t put) {
        this->gp[eax] = this->flags.plus(put, 8u, 4);
        return this->gp[eax];
    }
    std::uint32_t clear_active_flags_and_test_kick(std::uint32_t flags) {
        this->gp[edx] = this->flags.logic(flags & 0xffffe7ffu, 4);
        this->flags.logic(((flags >> 8u) & 0xffu) & 0x10u, 1);
        return this->gp[edx];
    }
    bool pop_esi_and_needs_kick() {
        this->gp[esi] = this->pop(0x4055a0u);
        return !this->flags.zf;
    }
    void kick_push_buffer() {
        this->push(0x4055a3u, 1u);
        this->call_routed(route, 0x4055a5u, 0x4055aau, logic::kKickPushBufferTarget);
    }
    void finish() {
        this->ret(0x4055aau, 0u);
        this->publish(0x4055aau);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::lens_query_end_visibility_query::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x405560u, 0x4055aau, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_lens_query_end_visibility_query_detail
