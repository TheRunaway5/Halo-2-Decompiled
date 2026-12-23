#pragma once
// Boundary adapter for HS thread & global tables initialization, 2112B0
// (native_tu15_ui_script_startup_init_hs_runtime_tables_systems.hpp).
// ABI: void -> allocates & initializes HS thread/global datum arrays, tail-calls 212470.
#include "ui/native_tu15_ui_script_startup_init_hs_runtime_tables_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_init_hs_runtime_tables_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_init_hs_runtime_tables;
using Access = logic::ui_script_startup_init_hs_runtime_tables::Access;
using Outcome = logic::ui_script_startup_init_hs_runtime_tables::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_INIT_HS_RUNTIME_TABLES"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_INIT_HS_RUNTIME_TABLES"); return v; }
enum Branch : unsigned { both_null, threads_only, globals_only, both_populated, branch_count };
static_assert(unsigned(Outcome::both_populated) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup init HS runtime tables"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2112b0u, 0x2112b6u, 0x2112c2u, 0x2112e2u, 0x2112e2u, 0x2112e6u, 0x2112ecu,
    0x2112f3u, 0x2112fbu, 0x21131bu, 0x21131bu, 0x21131fu, 0x211326u, 0x211332u, 0x21133bu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::globals_ptr_loop_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::alloc1_ptr_r:
        case Access::alloc2_ptr_r: this->gp[ecx] = v; break;
        case Access::alloc1_vtable_r:
        case Access::threads_ptr_check_r: this->gp[eax] = v; break;
        case Access::alloc2_vtable_r:
        case Access::globals_ptr_loop_r: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter_and_push_threads_alloc(std::uint32_t alloc1) {
        this->push(0x2112b8u, this->gp[ebx]);
        this->push(0x2112b9u, this->gp[esi]);
        this->push(0x2112bau, this->gp[edi]);
        this->push(0x2112bbu, logic::kThreadsAllocBytes);
        this->at(0x2112c0u);
        this->gp[edi] = alloc1;
    }

    std::uint32_t call_alloc_threads(std::uint32_t fn1) {
        this->call(0x2112c2u, 0x2112c4u, fn1, [&](State &v) { route(v, fn1, 0x2112c2u, false); });
        this->at(0x2112c4u);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }

    bool test_threads_nonnull(std::uint32_t ptr) {
        this->at(0x2112c6u);
        this->flags.logic(ptr & ptr, 4);
        this->at(0x2112c8u);
        return !this->flags.zf;
    }

    void call_init_threads(std::uint32_t threads, std::uint32_t alloc1) {
        this->push(0x2112cau, alloc1);
        this->push(0x2112cbu, logic::kThreadsNameAddr);
        this->push(0x2112d0u, threads);
        this->at(0x2112d1u);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->at(0x2112d3u);
        this->gp[edx] = logic::kThreadsElementSize;
        this->at(0x2112d8u);
        this->gp[ebx] = logic::kThreadsCapacity;
        this->call(0x2112ddu, 0x2112e2u, logic::kInitDatumArrayTarget,
                   [&](State &v) { route(v, logic::kInitDatumArrayTarget, 0x2112ddu, false); });
    }

    void push_globals_alloc() { this->push(0x2112eeu, logic::kGlobalsAllocBytes); }
    void set_edi(std::uint32_t v) { this->at(0x2112f9u); this->gp[edi] = v; }

    std::uint32_t call_alloc_globals(std::uint32_t fn2) {
        this->call(0x2112fbu, 0x2112fdu, fn2, [&](State &v) { route(v, fn2, 0x2112fbu, false); });
        this->at(0x2112fdu);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }

    bool test_globals_nonnull(std::uint32_t ptr) {
        this->at(0x2112ffu);
        this->flags.logic(ptr & ptr, 4);
        this->at(0x211301u);
        return !this->flags.zf;
    }

    void call_init_globals(std::uint32_t globals, std::uint32_t alloc2) {
        this->push(0x211303u, alloc2);
        this->push(0x211304u, logic::kGlobalsNameAddr);
        this->push(0x211309u, globals);
        this->at(0x21130au);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->at(0x21130cu);
        this->gp[edx] = logic::kGlobalsElementSize;
        this->at(0x211311u);
        this->gp[ebx] = logic::kGlobalsCapacity;
        this->call(0x211316u, 0x21131bu, logic::kInitDatumArrayTarget,
                   [&](State &v) { route(v, logic::kInitDatumArrayTarget, 0x211316u, false); });
    }

    std::uint32_t or_dynamic_flag(std::uint32_t old_flags) {
        return this->flags.logic((old_flags & 0xffu) | logic::kDynamicFlagBit, 1);
    }

    bool test_stored_threads(std::uint32_t ptr) {
        this->at(0x211324u);
        this->flags.logic(ptr & ptr, 4);
        return !this->flags.zf;
    }

    bool test_globals_after_store(std::uint32_t ptr) {
        this->at(0x21132cu);
        this->at(0x21132eu);
        this->flags.logic(ptr & ptr, 4);
        this->at(0x211330u);
        return !this->flags.zf;
    }

    void call_clear_globals() {
        this->call(0x211336u, 0x21133bu, logic::kClearDatumArrayTarget,
                   [&](State &v) { route(v, logic::kClearDatumArrayTarget, 0x211336u, false); });
    }

    void begin_preclaim_loop() {
        this->at(0x211341u);
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
    }

    void call_claim_global() {
        this->call(0x211343u, 0x211348u, logic::kClaimDatumTarget,
                   [&](State &v) { route(v, logic::kClaimDatumTarget, 0x211343u, false); });
    }

    bool advance_preclaim_and_continue() {
        this->at(0x211348u);
        this->gp[edi] = this->flags.increment(this->gp[edi], 4, false);
        this->at(0x211349u);
        this->flags.minus(this->gp[edi], logic::kPreclaimGlobalCount, 4);
        this->at(0x21134fu);
        return this->flags.sf != this->flags.of;
    }

    void tail_call_init_type_parsers() {
        this->gp[edi] = this->pop(0x211351u);
        this->gp[esi] = this->pop(0x211352u);
        this->gp[ebx] = this->pop(0x211353u);
        this->at(0x211354u);
        this->enter(logic::kInitTypeParserTableTarget,
                    [&](State &v) { route(v, logic::kInitTypeParserTableTarget, 0x211354u, true); });
        this->publish(0x211354u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_init_hs_runtime_tables::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x2112b0u, 0x211354u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_init_hs_runtime_tables_detail
