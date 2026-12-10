#pragma once
// Boundary adapter for DirectSound MCPX DPC synchronized work loop, 3890F0
// (native_tu15_sound_frontend_dpc_run_dpc_work_systems.hpp).
// ABI: thiscall (ECX = mcpx_apu) -> void, RET 0.
#include "audio/native_tu15_sound_frontend_dpc_run_dpc_work_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_run_dpc_work_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_run_dpc_work;
using Access = logic::sound_frontend_dpc_run_dpc_work::Access;
using Outcome = logic::sound_frontend_dpc_run_dpc_work::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_RUN_DPC_WORK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_RUN_DPC_WORK"); return v; }
enum Branch : unsigned { no_work, cleared_without_voices, serviced_voices, branch_count };
static_assert(unsigned(Outcome::serviced_voices) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC run DPC work"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x3890f4u, 0x389124u, 0x389108u, 0x389118u, 0x389118u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::pending_clear_rmw_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::sync_fn_r) this->gp[edi] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void push_regs() {
        this->push(0x3890f0u, this->gp[ebx]);
        this->push(0x3890f1u, this->gp[ebp]);
        this->push(0x3890f2u, this->gp[esi]);
        this->push(0x3890f3u, this->gp[edi]);
    }
    std::uint32_t setup_loop_regs() {
        this->gp[esi] = this->gp[ecx];
        this->gp[ebp] = logic::kSyncCallbackAddr;
        this->gp[ebx] = logic::kInterruptObjectAddr;
        return this->gp[esi];
    }
    void call_sync(std::uint32_t sync_fn, std::uint32_t apu) {
        this->push(0x38911fu, apu);
        this->push(0x389120u, this->gp[ebp]);
        this->push(0x389121u, this->gp[ebx]);
        this->call_routed(route, 0x389122u, 0x389124u, sync_fn);
    }
    bool test_mask8(std::uint32_t v, std::uint32_t mask) {
        this->flags.logic((v & 0xffu) & (mask & 0xffu), 1);
        return this->flags.zf;
    }
    void call_service_voices(std::uint32_t apu) {
        this->gp[ecx] = apu;
        this->call_routed(route, 0x389113u, 0x389118u, logic::kServiceVoiceListsTarget);
    }
    std::uint32_t clear32(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    void finish() {
        this->gp[edi] = this->pop(0x38912du);
        this->gp[esi] = this->pop(0x38912eu);
        this->gp[ebp] = this->pop(0x38912fu);
        this->gp[ebx] = this->pop(0x389130u);
        this->ret(0x389131u, 0u);
        this->publish(0x389131u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_run_dpc_work::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x3890f0u, 0x389131u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_frontend_dpc_run_dpc_work_detail
