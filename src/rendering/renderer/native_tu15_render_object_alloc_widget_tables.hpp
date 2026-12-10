#pragma once
// Boundary adapter for render object widget/contrail tables allocator, 1800B0
// (native_tu15_render_object_alloc_widget_tables_systems.hpp).
// ABI: void -> void, vtable alloc + 16E450 + 166A80 + 43880, RET 0.
// HALO2_REFERENCE_RENDER_OBJECT_ALLOC_WIDGET_TABLES=1 restores translated body.
// HALO2_VERIFY_RENDER_OBJECT_ALLOC_WIDGET_TABLES=1 verifies against reference.
#include "rendering/renderer/native_tu15_render_object_alloc_widget_tables_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_render_object_alloc_widget_tables_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_render_object_alloc_widget_tables;
using Access = logic::render_object_alloc_widget_tables::Access;
using Outcome = logic::render_object_alloc_widget_tables::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDER_OBJECT_ALLOC_WIDGET_TABLES"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDER_OBJECT_ALLOC_WIDGET_TABLES"); return v; }
enum Branch : unsigned { table_null, table_allocated, branch_count };
static_assert(unsigned(Outcome::table_allocated) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Render object alloc widget tables"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1800b1u, 0x1800b7u, 0x1800c2u, 0x1800e3u, 0x1800e3u,
    0x1800e8u, 0x1800edu, 0x1800f3u, 0x180101u, 0x180114u, 0x180121u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::heap_ptr_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::alloc_ptr_r || a == Access::heap_base_r) this->gp[ecx] = v;
        else if (a == Access::vtbl_r || a == Access::heap_off_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void prolog_save_ecx() { this->push(0x1800b0u, this->gp[ecx]); }
    void push_alloc_args(std::uint32_t alloc) {
        this->push(0x1800b9u, this->gp[esi]);
        this->push(0x1800bau, this->gp[edi]);
        this->push(0x1800bbu, 0x100ccu);
        this->gp[edi] = alloc;
    }
    std::uint32_t call_alloc(std::uint32_t fn) {
        this->call_routed(route, 0x1800c2u, 0x1800c4u, fn);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }
    bool check_nonnull(std::uint32_t t) { this->flags.logic(t & t, 4); return !this->flags.zf; }
    void call_init_datum(std::uint32_t tbl) {
        this->push(0x1800cau, this->gp[ebx]);
        this->push(0x1800cbu, this->gp[edi]);
        this->push(0x1800ccu, 0x45f8a8u);
        this->push(0x1800d1u, tbl);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->gp[edx] = 0x40u;
        this->gp[ebx] = 0x400u;
        this->call_routed(route, 0x1800deu, 0x1800e3u, 0x16e450u);
    }
    std::uint8_t or_flag4(std::uint8_t f) { return std::uint8_t(this->flags.logic(f | 4u, 1)); }
    void restore_ebx() { this->gp[ebx] = this->pop(0x1800e7u); }
    std::uint32_t bump_heap(std::uint32_t off, std::uint32_t base) {
        this->gp[esi] = off + base;
        this->gp[eax] = this->flags.plus(off, 0x3c2cu, 4);
        return this->gp[esi];
    }
    void prepare_register() {
        this->push(0x180106u, logic::kHeapTagGlobal);
        this->gp[edi] = 4u;
        this->gp[eax] = this->gp[Register::esp] + 0xcu;
    }
    void call_register() {
        this->call_routed(route, 0x18011cu, 0x180121u, 0x166a80u);
    }
    void call_cache_buffers_and_epilog() {
        this->call_routed(route, 0x180127u, 0x18012cu, 0x43880u);
        this->gp[edi] = this->pop(0x18012cu);
        this->gp[esi] = this->pop(0x18012du);
        this->gp[ecx] = this->pop(0x18012eu);
        this->ret(0x18012fu, 0u);
        this->publish(0x18012fu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::render_object_alloc_widget_tables::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x1800b0u, 0x18012fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_render_object_alloc_widget_tables_detail
