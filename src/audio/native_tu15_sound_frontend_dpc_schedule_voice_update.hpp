#pragma once
// Boundary adapter for DirectSound MCPX voice deferred update scheduling, 389325
// (native_tu15_sound_frontend_dpc_schedule_voice_update_systems.hpp).
// ABI: thiscall (ECX = mcpx_apu, [ESP+4] = item) -> BOOL scheduled, RET 4.
#include "audio/native_tu15_sound_frontend_dpc_schedule_voice_update_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_schedule_voice_update_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_schedule_voice_update;
using Access = logic::sound_frontend_dpc_schedule_voice_update::Access;
using Outcome = logic::sound_frontend_dpc_schedule_voice_update::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_SCHEDULE_VOICE_UPDATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_SCHEDULE_VOICE_UPDATE"); return v; }
enum Branch : unsigned { active_scheduled, active_not_scheduled, deferred_scheduled, deferred_not_scheduled, branch_count };
static_assert(unsigned(Outcome::deferred_not_scheduled) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC schedule voice update"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38932au, 0x38932au, 0x38933au, 0x38933du, 0x389358u, 0x389358u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::item_flags_set_rmw_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_item_r) this->gp[esi] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog_frame() {
        this->push(0x389325u, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
        this->push(0x389328u, this->gp[ecx]);
        this->push(0x389329u, this->gp[ecx]);
        return this->gp[ebp];
    }
    std::uint32_t clear32(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    std::uint32_t enter_irql_guard(std::uint32_t guard_addr) {
        this->push(0x38932eu, this->gp[esi]);
        this->push(0x38932fu, this->gp[edi]);
        this->gp[edi] = this->gp[ecx];
        this->gp[ecx] = guard_addr;
        this->call_routed(route, 0x389335u, 0x38933au, logic::kRaiseIrqlTarget);
        return this->gp[edi];
    }
    bool test_bit1_and_push(std::uint32_t flags, std::uint32_t apu, std::uint32_t item) {
        this->flags.logic((flags & 0xffu) & 1u, 1);
        this->gp[ecx] = apu;
        this->push(0x389343u, item);
        return this->flags.zf;
    }
    std::uint32_t call_schedule_active() {
        this->call_routed(route, 0x389346u, 0x38934bu, logic::kScheduleActiveTarget);
        return this->gp[eax];
    }
    std::uint32_t call_schedule_deferred() {
        this->call_routed(route, 0x38934du, 0x389352u, logic::kScheduleDeferredTarget);
        return this->gp[eax];
    }
    bool capture_result_is_zero(std::uint32_t ok) {
        this->gp[edi] = ok;
        this->flags.logic(ok & ok, 4);
        return this->flags.zf;
    }
    std::uint32_t set_bit2(std::uint32_t v) { return this->flags.logic(v | 2u, 4); }
    void leave_irql_and_finish(std::uint32_t guard_addr) {
        this->gp[ecx] = guard_addr;
        this->call_routed(route, 0x38935fu, 0x389364u, logic::kLowerIrqlTarget);
        this->gp[eax] = this->gp[edi];
        this->gp[edi] = this->pop(0x389366u);
        this->gp[esi] = this->pop(0x389367u);
        this->gp[esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x389368u);
        this->ret(0x389369u, 4u);
        this->publish(0x389369u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_schedule_voice_update::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x389325u, 0x389369u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_frontend_dpc_schedule_voice_update_detail
