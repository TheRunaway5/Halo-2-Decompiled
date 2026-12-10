#pragma once
// Boundary adapter for DirectSound MCPX APU hardware init sequence, 38EC8B
// (native_tu15_sound_sdk_init_apu_hardware_systems.hpp).
// ABI: thiscall (ECX = apu_hw_base) -> HRESULT, RET 0.
#include "audio/native_tu15_sound_sdk_init_apu_hardware_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_init_apu_hardware_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_init_apu_hardware;
using Access = logic::sound_sdk_init_apu_hardware::Access;
using Outcome = logic::sound_sdk_init_apu_hardware::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_INIT_APU_HARDWARE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_INIT_APU_HARDWARE"); return v; }
enum Branch : unsigned { failed_sge, failed_voice_mem, failed_gp_dsp, failed_ep_dsp, failed_ac97, initialized_all, branch_count };
static_assert(unsigned(Outcome::initialized_all) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK init APU hardware"}; return v; }

inline constexpr std::uint32_t sites[]{0x38ecdeu, 0x38ece8u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::analog_chan_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t v) { this->gp[ecx] = v; }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog_and_reset() {
        this->push(0x38ec8bu, this->gp[esi]);
        this->push(0x38ec8cu, this->gp[edi]);
        this->gp[esi] = this->gp[ecx];
        this->call_routed(route, 0x38ec8fu, 0x38ec94u, logic::kResetHwTarget);
        return this->gp[esi];
    }
    bool run_stage_failed(std::uint32_t pc_call, std::uint32_t pc_ret, std::uint32_t target, std::uint32_t hw) {
        this->gp[ecx] = hw;
        this->call_routed(route, pc_call, pc_ret, target);
        this->gp[edi] = this->gp[eax];
        this->flags.logic(this->gp[edi] & this->gp[edi], 4);
        return this->flags.sf != this->flags.of;
    }
    void call_enable_engine(std::uint32_t hw) {
        this->push(0x38ecd5u, 1u);
        this->gp[ecx] = hw;
        this->call_routed(route, 0x38ecd9u, 0x38ecdeu, logic::kEnableApuEngineTarget);
    }
    void call_start_channel(std::uint32_t pc_push, std::uint32_t pc_call, std::uint32_t pc_ret) {
        this->push(pc_push, 0xffffffffu);
        this->call_routed(route, pc_call, pc_ret, logic::kStartAc97ChannelTarget);
    }
    void finish() {
        this->gp[eax] = this->gp[edi];
        this->gp[edi] = this->pop(0x38ecf4u);
        this->gp[esi] = this->pop(0x38ecf5u);
        this->ret(0x38ecf6u, 0u);
        this->publish(0x38ecf6u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_init_apu_hardware::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38ec8bu, 0x38ecf6u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_sdk_init_apu_hardware_detail
