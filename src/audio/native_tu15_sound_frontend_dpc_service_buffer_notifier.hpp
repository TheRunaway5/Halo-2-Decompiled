#pragma once
// Boundary adapter for DirectSound MCPX buffer notifier servicing, 38CAD7
// (native_tu15_sound_frontend_dpc_service_buffer_notifier_systems.hpp).
// ABI: thiscall (ECX = buffer_voice) -> uint32 signaled, RET 0.
#include "audio/native_tu15_sound_frontend_dpc_service_buffer_notifier_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_service_buffer_notifier_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_service_buffer_notifier;
using Access = logic::sound_frontend_dpc_service_buffer_notifier::Access;
using Outcome = logic::sound_frontend_dpc_service_buffer_notifier::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_SERVICE_BUFFER_NOTIFIER"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_SERVICE_BUFFER_NOTIFIER"); return v; }
enum Branch : unsigned { not_signaled, stopped_one_shot, restarted_loop, branch_count };
static_assert(unsigned(Outcome::restarted_loop) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC service buffer notifier"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38caeeu, 0x38caf4u, 0x38cafdu, 0x38cb03u, 0x38cb09u, 0x38cb15u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::restart_fn_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::notifier_entries_r || a == Access::buffer_settings_r || a == Access::voice_vtbl_r)
            this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog() {
        this->push(0x38cad7u, this->gp[ebx]);
        this->push(0x38cad8u, this->gp[esi]);
        this->gp[esi] = this->gp[ecx];
        this->push(0x38cadbu, this->gp[edi]);
        return this->gp[esi];
    }
    std::uint32_t call_check_notifier(std::uint32_t notif_addr) {
        this->gp[edi] = notif_addr;
        this->push(0x38cadfu, logic::kEndOfBufferNotifierIndex);
        this->gp[ecx] = notif_addr;
        this->call_routed(route, 0x38cae3u, 0x38cae8u, logic::kCheckNotifierTarget);
        this->gp[ebx] = this->gp[eax];
        return this->gp[ebx];
    }
    bool test_zero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return this->flags.zf;
    }
    void prepare_stop_voice(std::uint32_t voice) {
        this->push(0x38caf0u, 0u);
        this->gp[ecx] = voice;
    }
    void call_stop_voice() {
        this->call_routed(route, 0x38caf8u, 0x38cafdu, logic::kStopVoiceTarget);
    }
    bool test_mask8(std::uint32_t v, std::uint32_t mask) {
        this->flags.logic((v & 0xffu) & (mask & 0xffu), 1);
        return this->flags.zf;
    }
    void push_restart_args(std::uint32_t voice) {
        this->push(0x38cb0bu, 0u);
        this->push(0x38cb0du, 0u);
        this->push(0x38cb0fu, 0u);
        this->push(0x38cb11u, 1u);
        this->gp[ecx] = voice;
    }
    void call_restart(std::uint32_t target) {
        this->call_routed(route, 0x38cb15u, 0x38cb18u, target);
    }
    void finish() {
        this->gp[edi] = this->pop(0x38cb18u);
        this->gp[esi] = this->pop(0x38cb19u);
        this->gp[eax] = this->gp[ebx];
        this->gp[ebx] = this->pop(0x38cb1cu);
        this->ret(0x38cb1du, 0u);
        this->publish(0x38cb1du);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_service_buffer_notifier::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38cad7u, 0x38cb1du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_frontend_dpc_service_buffer_notifier_detail
