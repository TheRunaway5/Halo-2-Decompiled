#pragma once
// Boundary adapter for campaign activation damage effect slot reset (2282B0).
// ABI: void -> sets [0x50EBF4]=1, clears 0x36 16-byte slots at [0x50EBF0], RET 0.
#include "campaign/native_tu15_campaign_activation_reset_damage_effect_slots_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_campaign_activation_reset_damage_effect_slots_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_activation_reset_damage_effect_slots;
using Outcome = logic::campaign_activation_reset_damage_effect_slots::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ACTIVATION_RESET_DAMAGE_EFFECT_SLOTS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ACTIVATION_RESET_DAMAGE_EFFECT_SLOTS");
    return v;
}
enum Branch : unsigned {
    reset_complete,
    branch_count,
};
static_assert(unsigned(Outcome::branch_count) == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign activation reset damage effect slots"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    Outcome reset_damage_effect_slots() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        gp[eax] = this->read(0x2282b0u, logic::globals::kDamageEffectSlotsPtr, 4);
        xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
        gp[eax] = flags.plus(gp[eax], logic::layout::kInitialFloatOffset, 4);
        this->store(0x2282bbu, logic::globals::kDamageEffectActiveFlag, 1, logic::layout::kActiveValue);
        gp[ecx] = logic::layout::kSlotCount;
        gp[edx] = flags.logic(gp[edx] ^ gp[edx], 4);
        const std::uint32_t zero_float = std::bit_cast<std::uint32_t>(_mm_cvtss_f32(xmm[0]));
        for (;;) {
            this->store(0x2282d0u, gp[eax] + 0xfffffffcu, 4, gp[edx]);
            this->store(0x2282d3u, gp[eax] + 0xfffffff8u, 4, gp[edx]);
            this->store(0x2282d6u, gp[eax], 4, zero_float);
            gp[eax] = flags.plus(gp[eax], logic::layout::kSlotStride, 4);
            gp[ecx] = flags.increment(gp[ecx], 4, true);
            if (flags.zf) break;
        }
        this->ret(0x2282e0u, 0u);
        this->publish(0x2282e0u);
        return Outcome::reset_complete;
    }

    void run() {
        this->reached(unsigned(reset_damage_effect_slots()));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x2282b0u, 0x2282e0u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_campaign_activation_reset_damage_effect_slots_detail
