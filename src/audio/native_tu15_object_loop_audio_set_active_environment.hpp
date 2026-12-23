#pragma once
// Boundary adapter for object loop audio set-active-environment (129DD0).
// ABI: custom(env_tag=ECX), RET 0.
#include "audio/native_tu15_object_loop_audio_set_active_environment_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_object_loop_audio_set_active_environment_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_loop_audio_set_active_environment;
using Outcome = logic::object_loop_audio_set_active_environment::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_OBJECT_LOOP_AUDIO_SET_ACTIVE_ENVIRONMENT");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_OBJECT_LOOP_AUDIO_SET_ACTIVE_ENVIRONMENT");
    return v;
}
enum Branch : unsigned {
    unchanged,
    restored_previous,
    switched_to_new,
    branch_count,
};
static_assert(unsigned(Outcome::switched_to_new) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object loop audio set active environment"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    Outcome update_environment() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        gp[eax] = this->read(0x129dd0u, logic::globals::kSoundStatePtr, 4);
        this->push(0x129dd5u, gp[esi]);
        gp[esi] = this->read(0x129dd6u, gp[eax] + logic::kCurrentEnvOff, 4);
        flags.minus(gp[ecx], gp[esi], 4);
        if (flags.zf) {
            gp[esi] = this->pop(0x129e2du);
            this->ret(0x129e2eu, 0u);
            this->publish(0x129e2eu);
            return Outcome::unchanged;
        }
        flags.minus(gp[ecx], 0xffffffffu, 4);
        if (!flags.zf) {
            gp[edx] = this->read(0x129de5u, gp[eax] + logic::kPreviousEnvOff, 4);
            flags.minus(gp[ecx], gp[edx], 4);
            if (flags.zf) {
                gp[ecx] = this->read(0x129defu, gp[eax] + logic::kPreviousBlendOff, 4);
                xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
                this->store(0x129df8u, gp[eax] + logic::kCurrentEnvOff, 4, gp[edx]);
                this->store(0x129dfeu, gp[eax] + logic::kCurrentBlendOff, 4, gp[ecx]);
                this->store(0x129e04u, gp[eax] + logic::kPreviousBlendOff, 4,
                            std::bit_cast<std::uint32_t>(_mm_cvtss_f32(xmm[0])));
                gp[esi] = this->pop(0x129e0cu);
                this->ret(0x129e0du, 0u);
                this->publish(0x129e0du);
                return Outcome::restored_previous;
            }
        }
        xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
        const auto zero = std::bit_cast<std::uint32_t>(_mm_cvtss_f32(xmm[0]));
        this->store(0x129e11u, gp[eax] + logic::kPreviousEnvOff, 4, gp[esi]);
        this->store(0x129e17u, gp[eax] + logic::kCurrentEnvOff, 4, gp[ecx]);
        this->store(0x129e1du, gp[eax] + logic::kCurrentBlendOff, 4, zero);
        this->store(0x129e25u, gp[eax] + logic::kPreviousBlendOff, 4, zero);
        gp[esi] = this->pop(0x129e2du);
        this->ret(0x129e2eu, 0u);
        this->publish(0x129e2eu);
        return Outcome::switched_to_new;
    }

    void run() {
        const auto outcome = logic::object_loop_audio_set_active_environment::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
inline bool bridge(State &s, Reference reference) {
    return run_owner(
        s, 0x129dd0u, 0x129e2eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>{v, c, t}; });
}
} // namespace halo2::native_object_loop_audio_set_active_environment_detail
