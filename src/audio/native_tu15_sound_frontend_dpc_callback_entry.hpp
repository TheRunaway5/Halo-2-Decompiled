#pragma once
// Boundary adapter for DirectSound MCPX KDPC callback thunk, 38918C
// (native_tu15_sound_frontend_dpc_callback_entry_systems.hpp).
// ABI: stdcall (dpc, deferred_context, arg1, arg2) -> void (calls 3890F0 with ECX = deferred_context), RET 16.
#include "audio/native_tu15_sound_frontend_dpc_callback_entry_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_callback_entry_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_callback_entry;
using Access = logic::sound_frontend_dpc_callback_entry::Access;
using Outcome = logic::sound_frontend_dpc_callback_entry::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_CALLBACK_ENTRY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_CALLBACK_ENTRY"); return v; }
enum Branch : unsigned { dispatched, branch_count };
static_assert(unsigned(Outcome::dispatched) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC callback entry"}; return v; }

inline constexpr std::uint32_t sites[]{0x38918cu};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_context_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_context_r) this->gp[ecx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void call_work_loop(std::uint32_t) {
        this->call_routed(route, 0x389190u, 0x389195u, logic::kRunDpcWorkTarget);
    }
    void finish() {
        this->ret(0x389195u, 16u);
        this->publish(0x389195u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_callback_entry::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38918cu, 0x389195u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_frontend_dpc_callback_entry_detail
