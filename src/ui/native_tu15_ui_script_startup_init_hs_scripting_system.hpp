#pragma once
// Boundary adapter for HS scripting subsystem startup, 2129D0
// (native_tu15_ui_script_startup_init_hs_scripting_system_systems.hpp).
// ABI: void -> allocates syntax node array [0x505E6C], calls 1E6FB0 & 2112B0, tail-calls 212A20.
#include "ui/native_tu15_ui_script_startup_init_hs_scripting_system_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_init_hs_scripting_system_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_init_hs_scripting_system;
using Access = logic::ui_script_startup_init_hs_scripting_system::Access;
using Outcome = logic::ui_script_startup_init_hs_scripting_system::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_INIT_HS_SCRIPTING_SYSTEM"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_INIT_HS_SCRIPTING_SYSTEM"); return v; }
enum Branch : unsigned { alloc_failed, allocated_and_initialized, branch_count };
static_assert(unsigned(Outcome::allocated_and_initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup init HS scripting system"}; return v; }

inline constexpr std::uint32_t sites[]{0x2129d0u, 0x2129d6u, 0x2129e1u, 0x212a01u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::syntax_ptr_w) + 1u);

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
        this->push(0x2129d8u, this->gp[esi]);
        this->push(0x2129d9u, this->gp[edi]);
        this->push(0x2129dau, logic::kSyntaxHeaderAllocBytes);
        this->at(0x2129dfu);
        this->gp[edi] = allocator;
    }

    std::uint32_t call_allocator(std::uint32_t alloc_fn) {
        this->call(0x2129e1u, 0x2129e3u, alloc_fn, [&](State &v) { route(v, alloc_fn, 0x2129e1u, false); });
        this->at(0x2129e3u);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }

    bool is_nonnull(std::uint32_t ptr) {
        this->at(0x2129e5u);
        this->flags.logic(ptr & ptr, 4);
        this->at(0x2129e7u);
        return !this->flags.zf;
    }

    void call_init_syntax_array(std::uint32_t syntax_array, std::uint32_t allocator) {
        this->at(0x2129e9u);
        this->gp[ecx] = syntax_array + logic::kSyntaxNodesOffset;
        this->push(0x2129ecu, this->gp[ecx]);
        this->push(0x2129edu, allocator);
        this->push(0x2129eeu, 0u);
        this->push(0x2129f0u, logic::kSyntaxNodeSize);
        this->push(0x2129f2u, logic::kSyntaxNodeCapacity);
        this->push(0x2129f7u, logic::kSyntaxNodesNameAddr);
        this->call(0x2129fcu, 0x212a01u, logic::kInitExternalDatumArrayTarget,
                   [&](State &v) { route(v, logic::kInitExternalDatumArrayTarget, 0x2129fcu, false); });
    }

    void call_subsystems_and_tail_reset() {
        this->call(0x212a07u, 0x212a0cu, logic::kInitScriptGlobalsTarget,
                   [&](State &v) { route(v, logic::kInitScriptGlobalsTarget, 0x212a07u, false); });
        this->call(0x212a0cu, 0x212a11u, logic::kInitHsRuntimeTablesTarget,
                   [&](State &v) { route(v, logic::kInitHsRuntimeTablesTarget, 0x212a0cu, false); });
        this->gp[edi] = this->pop(0x212a11u);
        this->gp[esi] = this->pop(0x212a12u);
        this->at(0x212a13u);
        this->enter(logic::kResetHsScriptingTarget,
                    [&](State &v) { route(v, logic::kResetHsScriptingTarget, 0x212a13u, true); });
        this->publish(0x212a13u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_init_hs_scripting_system::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x2129d0u, 0x212a13u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_init_hs_scripting_system_detail
