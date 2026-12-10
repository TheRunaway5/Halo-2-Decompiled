#pragma once
// Boundary adapter for render object cluster datum table allocator, 3D260
// (native_tu15_render_object_alloc_cluster_table_systems.hpp).
// ABI: void -> void, vtable alloc + 16E450, RET 0.
// HALO2_REFERENCE_RENDER_OBJECT_ALLOC_CLUSTER_TABLE=1 restores translated body.
// HALO2_VERIFY_RENDER_OBJECT_ALLOC_CLUSTER_TABLE=1 verifies against reference.
#include "rendering/renderer/native_tu15_render_object_alloc_cluster_table_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_render_object_alloc_cluster_table_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_render_object_alloc_cluster_table;
using Access = logic::render_object_alloc_cluster_table::Access;
using Outcome = logic::render_object_alloc_cluster_table::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDER_OBJECT_ALLOC_CLUSTER_TABLE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDER_OBJECT_ALLOC_CLUSTER_TABLE"); return v; }
enum Branch : unsigned { alloc_failed_null, allocated_and_initialized, branch_count };
static_assert(unsigned(Outcome::allocated_and_initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Render object alloc cluster table"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x3d260u, 0x3d266u, 0x3d271u, 0x3d28fu, 0x3d28fu, 0x3d295u, 0x3d29bu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::sentinel_write) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::allocator_ptr_read) this->gp[ecx] = v;
        else if (a == Access::allocator_vtable_read) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void push_alloc_args(std::uint32_t alloc) {
        this->push(0x3d268u, this->gp[esi]);
        this->push(0x3d269u, this->gp[edi]);
        this->push(0x3d26au, 0x1006cu);
        this->gp[edi] = alloc;
    }
    std::uint32_t call_alloc_vtable(std::uint32_t fn) {
        this->call_routed(route, 0x3d271u, 0x3d273u, fn);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }
    bool check_nonnull(std::uint32_t t) { this->flags.logic(t & t, 4); return !this->flags.zf; }
    void call_init_datum(std::uint32_t table) {
        this->push(0x3d279u, this->gp[ebx]);
        this->push(0x3d27au, this->gp[edi]);
        this->push(0x3d27bu, logic::kTableNameString);
        this->gp[edx] = 0x100u;
        this->push(0x3d285u, table);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->gp[ebx] = this->gp[edx];
        this->call_routed(route, 0x3d28au, 0x3d28fu, 0x16e450u);
    }
    std::uint8_t or_flag4(std::uint8_t f) { return std::uint8_t(this->flags.logic(f | 4u, 1)); }
    void restore_ebx() { this->gp[ebx] = this->pop(0x3d293u); }
    void restore_edi() { this->gp[edi] = this->pop(0x3d294u); }
    void epilog() {
        this->gp[esi] = this->pop(0x3d2a5u);
        this->ret(0x3d2a6u, 0u);
        this->publish(0x3d2a6u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::render_object_alloc_cluster_table::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x3d260u, 0x3d2a6u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_render_object_alloc_cluster_table_detail
