#pragma once
// Boundary adapter for DirectSound MCPX hardware voice deallocation, 3888A8
// (native_tu15_sound_sdk_free_hw_voices_systems.hpp).
// ABI: thiscall (ECX = apu, [ESP+4] = voice) -> void, RET 4.
#include "audio/native_tu15_sound_sdk_free_hw_voices_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_free_hw_voices_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_free_hw_voices;
using Access = logic::sound_sdk_free_hw_voices::Access;
using Outcome = logic::sound_sdk_free_hw_voices::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_FREE_HW_VOICES"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_FREE_HW_VOICES"); return v; }
enum Branch : unsigned { zero_voices, freed_voices, branch_count };
static_assert(unsigned(Outcome::freed_voices) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK free HW voices"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x3888adu, 0x3888adu, 0x3888bdu, 0x3888c0u, 0x3888c0u, 0x3888c9u, 0x3888d6u, 0x3888d9u, 0x3888d9u,
    0x3888deu, 0x3888deu, 0x3888ebu, 0x3888f0u, 0x3888f3u, 0x3888f3u, 0x3888f5u, 0x388900u, 0x388900u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::apu_guard_dec_w) + 1u);

inline void set_low16(std::uint32_t &reg, std::uint32_t v) { reg = (reg & 0xffff0000u) | (v & 0xffffu); }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_voice_r) this->gp[edx] = v;
        else if (a == Access::hw_idx_r) this->gp[ecx] = v;
        else if (a == Access::free_3d_ptr_r || a == Access::free_2d_ptr_r) this->gp[eax] = v;
        else if (a == Access::voice_count_loop_r) set_low16(this->gp[eax], v & 0xffu);
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog_frame() {
        this->push(0x3888a8u, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
        this->push(0x3888abu, this->gp[ecx]);
        this->push(0x3888acu, this->gp[ecx]);
        return this->gp[ebp];
    }
    std::uint32_t clear32(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    std::uint32_t enter_irql_guard(std::uint32_t guard_addr) {
        this->push(0x3888b1u, this->gp[esi]);
        this->gp[esi] = this->gp[ecx];
        this->push(0x3888b4u, this->gp[edi]);
        this->gp[ecx] = guard_addr;
        this->call_routed(route, 0x3888b8u, 0x3888bdu, logic::kRaiseIrqlTarget);
        return this->gp[esi];
    }
    std::uint32_t add1(std::uint32_t v) { return this->flags.plus(v, 1u, 4); }
    std::uint32_t sub1(std::uint32_t v) { return this->flags.minus(v, 1u, 4); }
    void zero_edi() { this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4); }
    bool count_nonzero(std::uint32_t count) {
        this->flags.minus(count & 0xffu, 0u, 1);
        return !(this->flags.cf || this->flags.zf);
    }
    std::uint32_t hw_index_addr(std::uint32_t voice, std::uint32_t i) {
        this->gp[eax] = i & 0xffffu;
        this->gp[eax] = voice + 0xcu + this->gp[eax] * 2u;
        return this->gp[eax];
    }
    std::uint32_t or_ffff(std::uint32_t v) { return this->flags.logic((v & 0xffffu) | 0xffffu, 2); }
    bool is_3d_slot(std::uint32_t hw_idx) {
        this->flags.minus(hw_idx, logic::kFirst2dVoiceIndex, 4);
        return this->flags.cf;
    }
    std::uint32_t inc32(std::uint32_t v) { return this->flags.increment(v, 4, false); }
    bool step_loop(std::uint32_t &i, std::uint32_t limit) {
        this->gp[edi] = this->flags.increment(this->gp[edi], 4, false);
        i = this->gp[edi];
        this->flags.minus(this->gp[edi] & 0xffffu, limit & 0xffu, 2);
        return this->flags.cf;
    }
    void leave_irql_and_finish(std::uint32_t guard_addr) {
        this->gp[ecx] = guard_addr;
        this->call_routed(route, 0x38890au, 0x38890fu, logic::kLowerIrqlTarget);
        this->gp[edi] = this->pop(0x38890fu);
        this->gp[esi] = this->pop(0x388910u);
        this->gp[esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x388911u);
        this->ret(0x388912u, 4u);
        this->publish(0x388912u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_free_hw_voices::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x3888a8u, 0x388912u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_sdk_free_hw_voices_detail
