#pragma once
// Boundary adapter for DirectSound MCPX buffer deferred command scheduling, 38CBB9
// (native_tu15_sound_frontend_dpc_schedule_buffer_deferred_systems.hpp).
// ABI: thiscall (ECX = buffer_voice, slot, param0, param1, timestamp) -> BOOL, RET 16.
#include "audio/native_tu15_sound_frontend_dpc_schedule_buffer_deferred_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_schedule_buffer_deferred_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_schedule_buffer_deferred;
using Access = logic::sound_frontend_dpc_schedule_buffer_deferred::Access;
using Outcome = logic::sound_frontend_dpc_schedule_buffer_deferred::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_SCHEDULE_BUFFER_DEFERRED"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_SCHEDULE_BUFFER_DEFERRED"); return v; }
enum Branch : unsigned { scheduled, branch_count };
static_assert(unsigned(Outcome::scheduled) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC schedule buffer deferred"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38cbb9u, 0x38cbbdu, 0x38cbcbu, 0x38cbceu, 0x38cbd2u, 0x38cbd5u, 0x38cbd9u, 0x38cbdcu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::apu_ptr_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    std::uint32_t voice_ptr() const { return this->gp[ecx]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_slot_r) this->gp[eax] = v;
        else if (a == Access::arg_param0_r || a == Access::arg_param1_r || a == Access::arg_time_r) this->gp[edx] = v;
        else if (a == Access::apu_ptr_r) this->gp[ecx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t compute_slot_addr(std::uint32_t voice, std::uint32_t slot_idx) {
        this->gp[eax] = this->flags.shift(slot_idx, 5u, 4);
        this->gp[eax] = this->gp[eax] + voice + 0x88u;
        return this->gp[eax];
    }
    void call_schedule(std::uint32_t slot) {
        this->push(0x38cbdfu, slot);
        this->call_routed(route, 0x38cbe0u, 0x38cbe5u, logic::kScheduleVoiceUpdateTarget);
    }
    void finish() {
        this->ret(0x38cbe5u, 16u);
        this->publish(0x38cbe5u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_schedule_buffer_deferred::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38cbb9u, 0x38cbe5u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_frontend_dpc_schedule_buffer_deferred_detail
