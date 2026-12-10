#pragma once
// Boundary adapter for render object pool allocator, 3B890
// (native_tu15_render_object_alloc_pools_systems.hpp).
// ABI: void -> void, children 33B3AC, 2DBC2E, RET 0.
// HALO2_REFERENCE_RENDER_OBJECT_ALLOC_POOLS=1 restores translated body.
// HALO2_VERIFY_RENDER_OBJECT_ALLOC_POOLS=1 verifies against reference.
#include "rendering/renderer/native_tu15_render_object_alloc_pools_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_render_object_alloc_pools_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_render_object_alloc_pools;
using Access = logic::render_object_alloc_pools::Access;
using Outcome = logic::render_object_alloc_pools::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDER_OBJECT_ALLOC_POOLS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDER_OBJECT_ALLOC_POOLS"); return v; }
enum Branch : unsigned { all_succeeded, had_null_fallback, branch_count };
static_assert(unsigned(Outcome::had_null_fallback) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Render object alloc pools"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x3b89fu, 0x3b8a9u, 0x3b8d1u, 0x3b8d7u, 0x3b8e1u,
    0x3b909u, 0x3b90fu, 0x3b919u, 0x3b933u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::p2_ptr_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void prolog_push_pool0() {
        this->push(0x3b890u, this->gp[esi]);
        this->push(0x3b891u, 4u);
        this->push(0x3b893u, 0x101000u);
        this->push(0x3b898u, 0xf000u);
        this->push(0x3b89du, 0u);
    }
    void push_pool1() {
        this->push(0x3b8c3u, 4u);
        this->push(0x3b8c5u, 0x101000u);
        this->push(0x3b8cau, 0x6000u);
        this->push(0x3b8cfu, 0u);
    }
    void push_pool2() {
        this->push(0x3b8fbu, 4u);
        this->push(0x3b8fdu, 0x101000u);
        this->push(0x3b902u, 0x3000u);
        this->push(0x3b907u, 0u);
    }
    std::uint32_t call_alloc(std::uint32_t site, std::uint32_t next) {
        this->call_routed(route, site, next, logic::kVirtualAllocTarget);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }
    bool check_nonnull(std::uint32_t ptr) {
        this->flags.logic(ptr & ptr, 4);
        return !this->flags.zf;
    }
    void call_oom(std::uint32_t site, std::uint32_t next) {
        this->call_routed(route, site, next, logic::kOutOfMemoryTarget);
    }
    void epilog() {
        this->gp[esi] = this->pop(0x3b939u);
        this->ret(0x3b93au, 0u);
        this->publish(0x3b93au);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::render_object_alloc_pools::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x3b890u, 0x3b93au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_render_object_alloc_pools_detail
