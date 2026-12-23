#pragma once
// Boundary adapter for campaign activation sky fog parameter scaling (219300).
// ABI: void -> scales [eax+8] and [eax+4] by [0x46A2FC] into 0x505E88 and 0x505E84, RET 0.
#include "campaign/native_tu15_campaign_activation_scale_sky_fog_parameters_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_campaign_activation_scale_sky_fog_parameters_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_activation_scale_sky_fog_parameters;
using Outcome = logic::campaign_activation_scale_sky_fog_parameters::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ACTIVATION_SCALE_SKY_FOG_PARAMETERS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ACTIVATION_SCALE_SKY_FOG_PARAMETERS");
    return v;
}
enum Branch : unsigned {
    scaled,
    branch_count,
};
static_assert(unsigned(Outcome::branch_count) == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign activation scale sky fog parameters"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    Outcome scale_sky_fog_parameters() {
        auto &gp = this->gp;
        auto &xmm = this->s.xmm;
        gp[eax] = this->read(0x219300u, logic::globals::kSkyFogGlobalsPtr, 4);
        xmm[0] = _mm_set_ss(std::bit_cast<float>(this->read(0x219305u, logic::globals::kScaleFactorAddress, 4)));
        xmm[1] = _mm_set_ss(std::bit_cast<float>(this->read(0x21930du, gp[eax] + logic::layout::kSecondaryFieldOffset, 4)));
        xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
        this->store(0x219316u, logic::globals::kScaledSecondaryOut, 4, std::bit_cast<std::uint32_t>(_mm_cvtss_f32(xmm[1])));
        xmm[1] = _mm_set_ss(std::bit_cast<float>(this->read(0x21931eu, gp[eax] + logic::layout::kPrimaryFieldOffset, 4)));
        xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
        this->store(0x219327u, logic::globals::kScaledPrimaryOut, 4, std::bit_cast<std::uint32_t>(_mm_cvtss_f32(xmm[1])));
        this->ret(0x21932fu, 0u);
        this->publish(0x21932fu);
        return Outcome::scaled;
    }

    void run() {
        this->reached(unsigned(scale_sky_fog_parameters()));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x219300u, 0x21932fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_campaign_activation_scale_sky_fog_parameters_detail
