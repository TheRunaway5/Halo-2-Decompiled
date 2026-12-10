#pragma once
// Boundary adapter for DirectSound MCPX scheduled voice unlink, 389148
// (native_tu15_sound_frontend_dpc_unlink_scheduled_voice_systems.hpp).
// ABI: thiscall (ECX = mcpx_apu, [ESP+4] = item) -> void, RET 4.
#include "audio/native_tu15_sound_frontend_dpc_unlink_scheduled_voice_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_unlink_scheduled_voice_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_unlink_scheduled_voice;
using Access = logic::sound_frontend_dpc_unlink_scheduled_voice::Access;
using Outcome = logic::sound_frontend_dpc_unlink_scheduled_voice::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_UNLINK_SCHEDULED_VOICE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_UNLINK_SCHEDULED_VOICE"); return v; }
enum Branch : unsigned { not_scheduled, unlinked_list_entry, canceled_deferred_item, branch_count };
static_assert(unsigned(Outcome::canceled_deferred_item) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC unlink scheduled voice"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38914du, 0x38914du, 0x38915du, 0x389160u, 0x38917au, 0x38917au,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::item_flags_clr_rmw_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_item_r) this->gp[esi] = v;
        else if (a == Access::item_flags_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog_frame() {
        this->push(0x389148u, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
        this->push(0x38914bu, this->gp[ecx]);
        this->push(0x38914cu, this->gp[ecx]);
        return this->gp[ebp];
    }
    std::uint32_t clear32(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    std::uint32_t enter_irql_guard(std::uint32_t guard_addr) {
        this->push(0x389151u, this->gp[esi]);
        this->push(0x389152u, this->gp[edi]);
        this->gp[edi] = this->gp[ecx];
        this->gp[ecx] = guard_addr;
        this->call_routed(route, 0x389158u, 0x38915du, logic::kRaiseIrqlTarget);
        return this->gp[edi];
    }
    bool test_mask8(std::uint32_t v, std::uint32_t mask) {
        this->flags.logic((v & 0xffu) & (mask & 0xffu), 1);
        return this->flags.zf;
    }
    void push_item(std::uint32_t item) { this->push(0x389169u, item); }
    void call_remove_entry() { this->call_routed(route, 0x38916cu, 0x389171u, logic::kRemoveListEntryTarget); }
    void call_cancel_deferred(std::uint32_t apu) {
        this->gp[ecx] = apu;
        this->call_routed(route, 0x389175u, 0x38917au, logic::kCancelDeferredItemTarget);
    }
    std::uint32_t clear_bit2(std::uint32_t v) { return this->flags.logic(v & 0xfffffffdu, 4); }
    void leave_irql_and_finish(std::uint32_t guard_addr) {
        this->gp[ecx] = guard_addr;
        this->call_routed(route, 0x389181u, 0x389186u, logic::kLowerIrqlTarget);
        this->gp[edi] = this->pop(0x389186u);
        this->gp[esi] = this->pop(0x389187u);
        this->gp[esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x389188u);
        this->ret(0x389189u, 4u);
        this->publish(0x389189u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_unlink_scheduled_voice::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x389148u, 0x389189u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_frontend_dpc_unlink_scheduled_voice_detail
