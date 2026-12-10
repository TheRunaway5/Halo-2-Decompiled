#pragma once
// Boundary adapter for render object effect datum tables allocator, 176C80
// (native_tu15_render_object_alloc_effect_tables_systems.hpp).
// ABI: void -> void, vtable allocs + 16E450, RET 0.
// HALO2_REFERENCE_RENDER_OBJECT_ALLOC_EFFECT_TABLES=1 restores translated body.
// HALO2_VERIFY_RENDER_OBJECT_ALLOC_EFFECT_TABLES=1 verifies against reference.
#include "rendering/renderer/native_tu15_render_object_alloc_effect_tables_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_render_object_alloc_effect_tables_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_render_object_alloc_effect_tables;
using Access = logic::render_object_alloc_effect_tables::Access;
using Outcome = logic::render_object_alloc_effect_tables::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDER_OBJECT_ALLOC_EFFECT_TABLES"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDER_OBJECT_ALLOC_EFFECT_TABLES"); return v; }
enum Branch : unsigned { all_allocated, some_or_all_null, branch_count };
static_assert(unsigned(Outcome::some_or_all_null) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Render object alloc effect tables"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x176c80u, 0x176c86u, 0x176c93u, 0x176cb8u, 0x176cb8u,
    0x176cbcu, 0x176cc2u, 0x176cc9u, 0x176cd1u, 0x176cf1u, 0x176cf1u,
    0x176cf5u, 0x176cfbu, 0x176d02u, 0x176d0au, 0x176d2au, 0x176d2au,
    0x176d2eu, 0x176d34u, 0x176d3bu, 0x176d43u, 0x176d63u, 0x176d63u,
    0x176d68u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::p3_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::a0_alloc_r: case Access::a1_alloc_r: case Access::a2_alloc_r: case Access::a3_alloc_r:
            this->gp[ecx] = v; break;
        case Access::a0_vtbl_r: case Access::a2_vtbl_r:
            this->gp[eax] = v; break;
        case Access::a1_vtbl_r: case Access::a3_vtbl_r:
            this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void prolog_push0(std::uint32_t al0) {
        this->push(0x176c88u, this->gp[ebx]);
        this->push(0x176c89u, this->gp[ebp]);
        this->push(0x176c8au, this->gp[esi]);
        this->push(0x176c8bu, this->gp[edi]);
        this->push(0x176c8cu, 0x2a5cu);
        this->gp[edi] = al0;
    }
    std::uint32_t call_alloc0(std::uint32_t fn) {
        this->call_routed(route, 0x176c93u, 0x176c95u, fn);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }
    bool check_nonnull_set_ebp4(std::uint32_t t) {
        this->flags.logic(t & t, 4);
        this->gp[ebp] = 4u;
        return !this->flags.zf;
    }
    void call_init0(std::uint32_t t) {
        this->push(0x176ca0u, this->gp[edi]);
        this->push(0x176ca1u, 0x45f864u);
        this->push(0x176ca6u, t);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->gp[edx] = 0x54u;
        this->gp[ebx] = 0x80u;
        this->call_routed(route, 0x176cb3u, 0x176cb8u, 0x16e450u);
    }
    void push_size(std::uint32_t pc, std::uint32_t sz) { this->push(pc, sz); }
    void set_edi(std::uint32_t al) { this->gp[edi] = al; }
    std::uint32_t call_alloc_n(std::uint32_t site, std::uint32_t next, std::uint32_t fn) {
        this->call_routed(route, site, next, fn);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }
    bool check_nonnull(std::uint32_t t) { this->flags.logic(t & t, 4); return !this->flags.zf; }
    void call_init_n(std::uint32_t t, std::uint32_t p1, std::uint32_t p2, std::uint32_t name,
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
    std::uint16_t or_flag4_w(std::uint16_t f) {
        return std::uint16_t(this->flags.logic(f | (this->gp[ebp] & 0xffffu), 2));
    }
    void restore_edi() { this->gp[edi] = this->pop(0x176d67u); }
    void epilog() {
        this->gp[esi] = this->pop(0x176d6eu);
        this->gp[ebp] = this->pop(0x176d6fu);
        this->gp[ebx] = this->pop(0x176d70u);
        this->ret(0x176d71u, 0u);
        this->publish(0x176d71u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::render_object_alloc_effect_tables::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x176c80u, 0x176d71u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_render_object_alloc_effect_tables_detail
