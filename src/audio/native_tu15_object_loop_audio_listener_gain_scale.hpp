#pragma once
// Boundary adapter for object loop audio listener gain scale (1904D0).
// ABI: custom(), returns gain scale in XMM0, RET 0.
#include "audio/native_tu15_object_loop_audio_listener_gain_scale_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_object_loop_audio_listener_gain_scale_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_loop_audio_listener_gain_scale;
using Outcome = logic::object_loop_audio_listener_gain_scale::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_OBJECT_LOOP_AUDIO_LISTENER_GAIN_SCALE");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_OBJECT_LOOP_AUDIO_LISTENER_GAIN_SCALE");
    return v;
}
enum Branch : unsigned {
    empty_env_table_none_tag,
    empty_env_table_loaded_tag,
    populated_env_none_tag,
    populated_env_loaded_tag,
    branch_count,
};
static_assert(unsigned(Outcome::populated_env_loaded_tag) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object loop audio listener gain scale"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }

    bool select_env_table() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        gp[eax] = this->read(0x1904d0u, logic::globals::kBspGlobalsPtr, 4);
        gp[ecx] = this->read(0x1904d5u, gp[eax] + logic::kSoundEnvCountOff, 4);
        flags.logic(gp[ecx] & gp[ecx], 4);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x1904ddu, logic::globals::kDefaultGainScale, 4)));
        if (!flags.zf) {
            gp[eax] = this->read(0x1904e7u, gp[eax] + logic::kSoundEnvTableOff, 4);
            return true;
        }
        gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
        return false;
    }

    bool resolve_env_gain() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        gp[eax] = this->read(0x1904f1u, gp[eax] + logic::kSoundEnvTagOff, 4);
        flags.minus(gp[eax], 0xffffffffu, 4);
        if (flags.zf) return false;
        gp[ecx] = this->read(0x1904f9u, logic::globals::kTagInstancesPtr, 4);
        gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        gp[eax] = flags.shift(gp[eax], 4u, 4);
        gp[edx] = this->read(0x190507u, logic::kTagDataPtrOff + gp[eax] + gp[ecx], 4);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x19050bu, gp[edx] + logic::kEnvGainScaleOff, 4)));
        return true;
    }

    void finish() {
        this->ret(0x190510u, 0u);
        this->publish(0x190510u);
    }

    void run() {
        const auto outcome = logic::object_loop_audio_listener_gain_scale::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
inline bool bridge(State &s, Reference reference) {
    return run_owner(
        s, 0x1904d0u, 0x190510u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>{v, c, t}; });
}
} // namespace halo2::native_object_loop_audio_listener_gain_scale_detail
