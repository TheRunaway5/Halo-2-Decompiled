#pragma once
// Boundary adapter for HS script globals datum tables setup, 1E6FB0
// (native_tu15_ui_script_startup_init_script_globals_tables_systems.hpp).
// ABI: void -> initializes globals tables at [0x5020B0] and [0x5020AC], RET 0.
#include "ui/native_tu15_ui_script_startup_init_script_globals_tables_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_init_script_globals_tables_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_init_script_globals_tables;
using Access = logic::ui_script_startup_init_script_globals_tables::Access;
using Outcome = logic::ui_script_startup_init_script_globals_tables::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_INIT_SCRIPT_GLOBALS_TABLES"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_INIT_SCRIPT_GLOBALS_TABLES"); return v; }
enum Branch : unsigned { alloc_failed, allocated_both, branch_count };
static_assert(unsigned(Outcome::allocated_both) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup init script globals tables"}; return v; }

inline constexpr std::uint32_t sites[]{0x1e6fb0u, 0x1e6fb6u, 0x1e6fc2u, 0x1e6fe2u, 0x1e6fe2u, 0x1e6ff2u, 0x1e6fffu};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::secondary_table_ptr_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::allocator_ptr_r) this->gp[ecx] = v;
        else if (a == Access::allocator_vtable_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter_and_push_alloc(std::uint32_t allocator) {
        this->push(0x1e6fb8u, this->gp[ebx]);
        this->push(0x1e6fb9u, this->gp[esi]);
        this->push(0x1e6fbau, this->gp[edi]);
        this->push(0x1e6fbbu, logic::kGlobalsAllocBytes);
        this->at(0x1e6fc0u);
        this->gp[edi] = allocator;
    }

    std::uint32_t call_allocator(std::uint32_t alloc_fn) {
        this->call(0x1e6fc2u, 0x1e6fc4u, alloc_fn, [&](State &v) { route(v, alloc_fn, 0x1e6fc2u, false); });
        this->at(0x1e6fc4u);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }

    bool is_nonnull(std::uint32_t ptr) {
        this->at(0x1e6fc6u);
        this->flags.logic(ptr & ptr, 4);
        this->at(0x1e6fc8u);
        return !this->flags.zf;
    }

    void call_init_datum_array(std::uint32_t table, std::uint32_t allocator) {
        this->push(0x1e6fcau, allocator);
        this->push(0x1e6fcbu, logic::kGlobalsNameAddr);
        this->push(0x1e6fd0u, table);
        this->at(0x1e6fd1u);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->at(0x1e6fd3u);
        this->gp[edx] = logic::kGlobalsElementSize;
        this->at(0x1e6fd8u);
        this->gp[ebx] = logic::kGlobalsCapacity;
        this->call(0x1e6fddu, 0x1e6fe2u, logic::kInitDatumArrayTarget,
                   [&](State &v) { route(v, logic::kInitDatumArrayTarget, 0x1e6fddu, false); });
    }

    std::uint32_t or_dynamic_flag(std::uint32_t old_flags) {
        return this->flags.logic((old_flags & 0xffu) | logic::kDynamicFlagBit, 1);
    }

    void prepare_secondary_table() {
        this->push(0x1e6fe6u, 0u);
        this->at(0x1e6fe8u);
        this->gp[ebx] = logic::kSecondaryCapacity;
        this->at(0x1e6fedu);
        this->gp[eax] = logic::kSecondaryNameAddr;
    }

    std::uint32_t call_create_secondary() {
        this->call(0x1e6ff8u, 0x1e6ffdu, logic::kCreateNamedDatumArrayTarget,
                   [&](State &v) { route(v, logic::kCreateNamedDatumArrayTarget, 0x1e6ff8u, false); });
        this->gp[edi] = this->pop(0x1e6ffdu);
        this->gp[esi] = this->pop(0x1e6ffeu);
        return this->gp[eax];
    }

    void finish() {
        this->gp[ebx] = this->pop(0x1e7004u);
        this->ret(0x1e7005u, 0u);
        this->publish(0x1e7005u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_init_script_globals_tables::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x1e6fb0u, 0x1e7005u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_init_script_globals_tables_detail
