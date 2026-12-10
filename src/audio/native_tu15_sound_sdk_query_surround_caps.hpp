#pragma once
// Boundary adapter for Xbox audio surround/NV capability query, 37DA9A
// (native_tu15_sound_sdk_query_surround_caps_systems.hpp).
// ABI: void -> uint32 audio_flags (calls 2E101C and required 33C29D), RET 0.
#include "audio/native_tu15_sound_sdk_query_surround_caps_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_query_surround_caps_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_query_surround_caps;
using Access = logic::sound_sdk_query_surround_caps::Access;
using Outcome = logic::sound_sdk_query_surround_caps::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_QUERY_SURROUND_CAPS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_QUERY_SURROUND_CAPS"); return v; }
enum Branch : unsigned { forced_mono_config, cleared_high_caps, kept_nv_caps, branch_count };
static_assert(unsigned(Outcome::kept_nv_caps) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK query surround caps"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x37dab6u, 0x37dab6u, 0x37dac9u, 0x37dac9u, 0x37dad0u, 0x37dad7u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::flags_ret_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::flags_ret_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog_and_query_nv() {
        this->push(0x37da9au, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
        this->push(0x37da9du, this->gp[ecx]);
        this->push(0x37da9eu, this->gp[ecx]);
        this->push(0x37da9fu, 0u);
        this->push(0x37daa1u, 4u);
        this->gp[eax] = this->gp[ebp] + 0xfffffffcu;
        this->push(0x37daa6u, this->gp[eax]);
        this->gp[eax] = this->gp[ebp] + 0xfffffff8u;
        this->push(0x37daaau, this->gp[eax]);
        this->push(0x37daabu, logic::kNvAudioSettingIndex);
        this->call_routed(route, 0x37daadu, 0x37dab2u, logic::kQueryNvSettingTarget);
        return this->gp[ebp];
    }
    bool query_failed() {
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t clear32(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    std::uint32_t clear16(std::uint32_t v) { return this->flags.logic((v & 0xffffu) & 0u, 2); }
    std::uint32_t call_required_speaker_config() {
        this->call(0x37dabau, 0x37dabfu, logic::kGetSpeakerConfigTarget,
                   [](State &v) { v.required(0x37dabau, logic::kGetSpeakerConfigTarget, false); });
        return this->gp[eax];
    }
    bool equals32(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf;
    }
    void finish() {
        this->gp[esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x37dadau);
        this->ret(0x37dadbu, 0u);
        this->publish(0x37dadbu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_query_surround_caps::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x37da9au, 0x37dadbu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_sdk_query_surround_caps_detail
