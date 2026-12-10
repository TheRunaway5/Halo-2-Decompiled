#pragma once
// Boundary adapter for render object particle datum tables allocator, 1789F0
// (native_tu15_render_object_alloc_particle_tables_systems.hpp).
// ABI: void -> void, vtable allocs + 16E450 + tail call 176C80.
// HALO2_REFERENCE_RENDER_OBJECT_ALLOC_PARTICLE_TABLES=1 restores translated body.
// HALO2_VERIFY_RENDER_OBJECT_ALLOC_PARTICLE_TABLES=1 verifies against reference.
#include "rendering/renderer/native_tu15_render_object_alloc_particle_tables_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_render_object_alloc_particle_tables_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_render_object_alloc_particle_tables;
using Access = logic::render_object_alloc_particle_tables::Access;
using Outcome = logic::render_object_alloc_particle_tables::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDER_OBJECT_ALLOC_PARTICLE_TABLES"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDER_OBJECT_ALLOC_PARTICLE_TABLES"); return v; }
enum Branch : unsigned { all_allocated, had_null_table, branch_count };
static_assert(unsigned(Outcome::had_null_table) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Render object alloc particle tables"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1789f0u, 0x1789f6u, 0x178a02u, 0x178a22u, 0x178a22u,
    0x178a26u, 0x178a2cu, 0x178a33u, 0x178a3bu, 0x178a5bu, 0x178a5bu,
    0x178a60u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::p1_w) + 1u);

template<class State, class Route, class TailChild>
struct Adapter : Port<State> {
    Route &route;
    TailChild &tail_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, TailChild &tc)
        : Port<State>(s, c, t, {}), route(r), tail_child(tc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::a0_alloc_r || a == Access::a1_alloc_r) this->gp[ecx] = v;
        else if (a == Access::a0_vtbl_r) this->gp[eax] = v;
        else if (a == Access::a1_vtbl_r) this->gp[edx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void prolog_push0(std::uint32_t al0) {
        this->push(0x1789f8u, this->gp[ebx]);
        this->push(0x1789f9u, this->gp[esi]);
        this->push(0x1789fau, this->gp[edi]);
        this->push(0x1789fbu, 0x1906cu);
        this->gp[edi] = al0;
    }
    void push_size(std::uint32_t pc, std::uint32_t sz) { this->push(pc, sz); }
    void set_edi(std::uint32_t al) { this->gp[edi] = al; }
    std::uint32_t call_alloc(std::uint32_t site, std::uint32_t next, std::uint32_t fn) {
        this->call_routed(route, site, next, fn);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }
    bool check_nonnull(std::uint32_t t) { this->flags.logic(t & t, 4); return !this->flags.zf; }
    void call_init(std::uint32_t t, std::uint32_t p1, std::uint32_t p2, std::uint32_t name,
                   std::uint32_t p3, std::uint32_t elem_sz, std::uint32_t cap,
                   std::uint32_t site, std::uint32_t next) {
        this->push(p1, this->gp[edi]);
        this->push(p2, name);
        this->push(p3, t);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->gp[edx] = elem_sz;
        this->gp[ebx] = cap;
        this->call_routed(route, site, next, 0x16e450u);
    }
    std::uint8_t or_flag4(std::uint8_t f) { return std::uint8_t(this->flags.logic(f | 4u, 1)); }
    void restore_edi() { this->gp[edi] = this->pop(0x178a5fu); }
    void tail_effect_tables() {
        this->gp[esi] = this->pop(0x178a66u);
        this->gp[ebx] = this->pop(0x178a67u);
        this->at(0x178a68u);
        this->enter(0x176c80u, tail_child);
        this->publish(0x178a68u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::render_object_alloc_particle_tables::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class TailChild>
bool bridge(State &s, Reference reference, Route route, TailChild tail_child) {
    return run_owner(s, 0x1789f0u, 0x178a68u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, TailChild>(v, c, t, route, tail_child);
        });
}
} // namespace halo2::native_render_object_alloc_particle_tables_detail
