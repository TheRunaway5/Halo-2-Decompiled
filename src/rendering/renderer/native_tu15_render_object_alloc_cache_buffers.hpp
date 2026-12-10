#pragma once
// Boundary adapter for render object cache & vertex buffer initializer, 43880
// (native_tu15_render_object_alloc_cache_buffers_systems.hpp).
// ABI: void -> void, children 33B3AC, 2DBC2E, 166A80, vtable alloc, 13FC50, RET 0.
// HALO2_REFERENCE_RENDER_OBJECT_ALLOC_CACHE_BUFFERS=1 restores translated body.
// HALO2_VERIFY_RENDER_OBJECT_ALLOC_CACHE_BUFFERS=1 verifies against reference.
#include "rendering/renderer/native_tu15_render_object_alloc_cache_buffers_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_render_object_alloc_cache_buffers_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_render_object_alloc_cache_buffers;
using Access = logic::render_object_alloc_cache_buffers::Access;
using Outcome = logic::render_object_alloc_cache_buffers::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDER_OBJECT_ALLOC_CACHE_BUFFERS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDER_OBJECT_ALLOC_CACHE_BUFFERS"); return v; }
enum Branch : unsigned { type_unmasked, type_masked_physical, branch_count };
static_assert(unsigned(Outcome::type_masked_physical) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Render object alloc cache buffers"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x4389fu, 0x438a5u, 0x438aau, 0x438b7u, 0x438cau, 0x438d0u,
    0x438e3u, 0x438efu, 0x438f2u, 0x43901u, 0x43907u, 0x4390au,
    0x43913u, 0x43948u, 0x4394bu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::cache_ptr_write) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    bool df_set() const { return (this->s.other_flags & 0x400u) != 0u; }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::heap_top_read: this->gp[eax] = v; break;
        case Access::heap_base_read: this->gp[ebx] = v; break;
        case Access::res_common_read: this->gp[eax] = v; break;
        case Access::allocator_ptr_read: this->gp[ecx] = v; break;
        case Access::allocator_vtable_read: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void prolog_and_push_res_alloc() {
        this->push(0x43880u, this->gp[ecx]);
        this->push(0x43881u, this->gp[ebx]);
        this->push(0x43882u, this->gp[esi]);
        this->push(0x43883u, this->gp[edi]);
        this->push(0x43884u, 4u);
        this->push(0x43886u, 0x101000u);
        this->push(0x4388bu, 0xcu);
        this->push(0x4388du, 0u);
    }
    std::uint32_t call_alloc_res() {
        this->call_routed(route, 0x4388fu, 0x43894u, 0x33b3acu);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }
    bool check_nonnull(std::uint32_t p) { this->flags.logic(p & p, 4); return !this->flags.zf; }
    std::uint32_t call_oom() {
        this->call_routed(route, 0x4389au, 0x4389fu, 0x2dbc2eu);
        return this->gp[esi];
    }
    std::uint32_t compute_top_alloc(std::uint32_t top, std::uint32_t base) {
        this->gp[eax] = this->flags.plus(top, 0x14000u, 4);
        this->gp[ebx] = this->flags.minus(base, this->gp[eax], 4);
        return this->gp[ebx];
    }
    void prepare_register_alloc() {
        this->push(0x438bcu, logic::kHeapTagGlobal);
        this->gp[edi] = 4u;
        this->gp[eax] = this->gp[Register::esp] + 0x10u;
    }
    std::uint32_t add_heap_offset_and_register(std::uint32_t buf_addr) {
        this->gp[ebx] = this->flags.plus(buf_addr, 0x3fe000u, 4);
        this->call_routed(route, 0x438deu, 0x438e3u, 0x166a80u);
        return this->gp[ebx];
    }
    bool check_type_0x20000(std::uint32_t common) {
        this->gp[eax] = this->flags.logic(common & 0x70000u, 4);
        this->flags.minus(this->gp[eax], 0x20000u, 4);
        return this->flags.zf;
    }
    std::uint32_t mask_physical_addr(std::uint32_t buf_addr) {
        this->gp[ebx] = this->flags.logic(buf_addr & 0xfffffffu, 4);
        return this->gp[ebx];
    }
    void push_cache_alloc(std::uint32_t alloc) {
        this->push(0x4390cu, 0x613cu);
        this->gp[edi] = alloc;
    }
    std::uint32_t call_alloc_and_init_lru(std::uint32_t fn) {
        this->call_routed(route, 0x43913u, 0x43915u, fn);
        this->push(0x43915u, this->gp[edi]);
        this->push(0x43916u, 0u);
        this->push(0x43918u, 0x43840u);
        this->push(0x4391du, 0x43810u);
        this->push(0x43922u, 0x400u);
        this->push(0x43927u, 6u);
        this->push(0x43929u, 0x500u);
        this->gp[esi] = this->gp[eax];
        this->push(0x43930u, 0x45c600u);
        this->push(0x43935u, this->gp[esi]);
        this->call_routed(route, 0x43936u, 0x4393bu, 0x13fc50u);
        return this->gp[esi];
    }
    std::uint32_t begin_fill_table() {
        this->gp[ecx] = 0x400u;
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
        this->gp[edi] = logic::kCacheTableGlobal;
        return this->gp[edi];
    }
    void step_stosd(std::uint32_t &dst, std::uint32_t step4) {
        this->gp[edi] = dst + step4;
        --this->gp[ecx];
        dst = this->gp[edi];
    }
    void restore_edi() { this->gp[edi] = this->pop(0x4394au); }
    void epilog() {
        this->gp[esi] = this->pop(0x43951u);
        this->gp[ebx] = this->pop(0x43952u);
        this->gp[ecx] = this->pop(0x43953u);
        this->ret(0x43954u, 0u);
        this->publish(0x43954u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::render_object_alloc_cache_buffers::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x43880u, 0x43954u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_render_object_alloc_cache_buffers_detail
