#pragma once
// Boundary adapter for render object decal datum tables allocator, 17E640
// (native_tu15_render_object_alloc_decal_tables_systems.hpp).
// ABI: void -> void, vtable allocs + 16E450, RET 0.
// HALO2_REFERENCE_RENDER_OBJECT_ALLOC_DECAL_TABLES=1 restores translated body.
// HALO2_VERIFY_RENDER_OBJECT_ALLOC_DECAL_TABLES=1 verifies against reference.
#include "rendering/renderer/native_tu15_render_object_alloc_decal_tables_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_render_object_alloc_decal_tables_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_render_object_alloc_decal_tables;
using Access = logic::render_object_alloc_decal_tables::Access;
using Outcome = logic::render_object_alloc_decal_tables::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDER_OBJECT_ALLOC_DECAL_TABLES"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDER_OBJECT_ALLOC_DECAL_TABLES"); return v; }
enum Branch : unsigned { both_allocated, both_null, cleared_first_on_second_null, cleared_second_on_first_null, branch_count };
static_assert(unsigned(Outcome::cleared_second_on_first_null) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Render object alloc decal tables"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x17e640u, 0x17e646u, 0x17e652u, 0x17e672u, 0x17e672u,
    0x17e676u, 0x17e67cu, 0x17e683u, 0x17e68bu, 0x17e6abu, 0x17e6abu,
    0x17e6afu, 0x17e6b9u, 0x17e6c5u, 0x17e6d4u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::p1_clear_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::a0_alloc_r || a == Access::a1_alloc_r || a == Access::p0_reload_r) this->gp[ecx] = v;
        else if (a == Access::a0_vtbl_r) this->gp[eax] = v;
        else if (a == Access::a1_vtbl_r) this->gp[edx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void prolog_push0(std::uint32_t al0) {
        this->push(0x17e648u, this->gp[ebx]);
        this->push(0x17e649u, this->gp[esi]);
        this->push(0x17e64au, this->gp[edi]);
        this->push(0x17e64bu, 0x486cu);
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
    bool cmp_nonnull_zero_eax(std::uint32_t t0) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->flags.minus(t0, 0u, 4);
        return !this->flags.zf;
    }
    bool cmp_second_nonnull(std::uint32_t t1) {
        this->flags.minus(t1, 0u, 4);
        return !this->flags.zf;
    }
    void epilog_common() {
        this->gp[edi] = this->pop(0x17e6cau);
        this->gp[esi] = this->pop(0x17e6cbu);
        this->gp[ebx] = this->pop(0x17e6ccu);
        this->ret(0x17e6cdu, 0u);
        this->publish(0x17e6cdu);
    }
    void pop_edi_esi_for_clear1() {
        this->gp[edi] = this->pop(0x17e6d2u);
        this->gp[esi] = this->pop(0x17e6d3u);
    }
    void epilog_after_clear1() {
        this->gp[ebx] = this->pop(0x17e6d9u);
        this->ret(0x17e6dau, 0u);
        this->publish(0x17e6dau);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::render_object_alloc_decal_tables::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x17e640u, 0x17e6dau, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_render_object_alloc_decal_tables_detail
