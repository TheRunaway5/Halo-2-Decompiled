#pragma once
// Boundary adapter for DirectSound MCPX buffer voice constructor, 38CC02
// (native_tu15_sound_frontend_dpc_construct_buffer_voice_systems.hpp).
// ABI: thiscall (ECX = buffer_voice, [ESP+4] = apu, [ESP+8] = settings) -> buffer_voice*, RET 8.
#include "audio/native_tu15_sound_frontend_dpc_construct_buffer_voice_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_construct_buffer_voice_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_construct_buffer_voice;
using Access = logic::sound_frontend_dpc_construct_buffer_voice::Access;
using Outcome = logic::sound_frontend_dpc_construct_buffer_voice::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_CONSTRUCT_BUFFER_VOICE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_CONSTRUCT_BUFFER_VOICE"); return v; }
enum Branch : unsigned { constructed, branch_count };
static_assert(unsigned(Outcome::constructed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC construct buffer voice"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38cc03u, 0x38cc09u, 0x38cc12u, 0x38cc16u, 0x38cc21u, 0x38cc2fu, 0x38cc32u, 0x38cc35u,
    0x38cc37u, 0x38cc43u, 0x38cc43u, 0x38cc4au, 0x38cc4au, 0x38cc51u, 0x38cc51u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::slot2_flags_rmw_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void push_esi() { this->push(0x38cc02u, this->gp[esi]); }
    std::uint32_t push_and_capture_voice(std::uint32_t s1) {
        this->push(0x38cc03u, s1);
        this->gp[esi] = this->gp[ecx];
        return this->gp[esi];
    }
    void call_base_ctor(std::uint32_t apu) {
        this->push(0x38cc09u, apu);
        this->call_routed(route, 0x38cc0du, 0x38cc12u, logic::kConstructBaseVoiceTarget);
    }
    void push_settings(std::uint32_t s2) { this->push(0x38cc12u, s2); }
    std::uint32_t call_add_ref() {
        this->call_routed(route, 0x38cc1cu, 0x38cc21u, logic::kAddRefNullableTarget);
        return this->gp[eax];
    }
    std::uint32_t init_slot_loop(std::uint32_t voice) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->gp[eax] = voice + 0x88u;
        return this->gp[eax];
    }
    bool step_slot_loop(std::uint32_t &idx, std::uint32_t &slot_addr) {
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, false);
        this->gp[eax] = this->flags.plus(this->gp[eax], 0x20u, 4);
        idx = this->gp[ecx];
        slot_addr = this->gp[eax];
        this->flags.minus(this->gp[ecx], logic::kDeferredSlotCount, 4);
        return this->flags.cf;
    }
    std::uint32_t or5(std::uint32_t v) { return this->flags.logic(v | 5u, 4); }
    void finish(std::uint32_t voice) {
        this->gp[eax] = voice;
        this->gp[esi] = this->pop(0x38cc5au);
        this->ret(0x38cc5bu, 8u);
        this->publish(0x38cc5bu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_construct_buffer_voice::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38cc02u, 0x38cc5bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_frontend_dpc_construct_buffer_voice_detail
