#pragma once
// Boundary adapter for DirectSound MCPX buffer deferred command cancellation, 38CBE8
// (native_tu15_sound_frontend_dpc_cancel_buffer_deferred_systems.hpp).
// ABI: thiscall (ECX = buffer_voice, [ESP+4] = slot_index) -> void, RET 4.
#include "audio/native_tu15_sound_frontend_dpc_cancel_buffer_deferred_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_cancel_buffer_deferred_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_cancel_buffer_deferred;
using Access = logic::sound_frontend_dpc_cancel_buffer_deferred::Access;
using Outcome = logic::sound_frontend_dpc_cancel_buffer_deferred::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_CANCEL_BUFFER_DEFERRED"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_CANCEL_BUFFER_DEFERRED"); return v; }
enum Branch : unsigned { canceled, branch_count };
static_assert(unsigned(Outcome::canceled) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC cancel buffer deferred"}; return v; }

inline constexpr std::uint32_t sites[]{0x38cbe8u, 0x38cbf6u};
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
        else if (a == Access::apu_ptr_r) this->gp[ecx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t compute_slot_addr(std::uint32_t voice, std::uint32_t slot_idx) {
        this->gp[eax] = this->flags.shift(slot_idx, 5u, 4);
        this->gp[eax] = this->gp[eax] + voice + 0x88u;
        return this->gp[eax];
    }
    void call_unlink(std::uint32_t slot) {
        this->push(0x38cbf9u, slot);
        this->call_routed(route, 0x38cbfau, 0x38cbffu, logic::kUnlinkVoiceTarget);
    }
    void finish() {
        this->ret(0x38cbffu, 4u);
        this->publish(0x38cbffu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_cancel_buffer_deferred::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38cbe8u, 0x38cbffu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_frontend_dpc_cancel_buffer_deferred_detail
