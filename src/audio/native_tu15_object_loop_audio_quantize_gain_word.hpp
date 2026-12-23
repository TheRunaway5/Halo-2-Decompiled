#pragma once
// Boundary adapter for object loop audio quantize-gain-word (18B580).
// ABI: custom(gain=XMM1), returns quantized uint16 in AX, RET 0.
#include "audio/native_tu15_object_loop_audio_quantize_gain_word_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_object_loop_audio_quantize_gain_word_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_loop_audio_quantize_gain_word;
using Outcome = logic::object_loop_audio_quantize_gain_word::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_OBJECT_LOOP_AUDIO_QUANTIZE_GAIN_WORD");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_OBJECT_LOOP_AUDIO_QUANTIZE_GAIN_WORD");
    return v;
}
enum Branch : unsigned {
    clamped_low,
    clamped_high,
    in_range,
    branch_count,
};
static_assert(unsigned(Outcome::in_range) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object loop audio quantize gain word"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t as_u32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static void set_low_word(std::uint32_t &reg, std::uint32_t v) {
        reg = (reg & 0xffff0000u) | (v & 0xffffu);
    }

    Outcome clamp_gain() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        flags.scalar_compare(xmm[0], xmm[1], false);
        if (!flags.cf && !flags.zf) return Outcome::clamped_low;
        xmm[0] = _mm_set_ss(as_f32(this->read(0x18b58bu, logic::globals::kMaxGain, 4)));
        flags.scalar_compare(xmm[1], xmm[0], false);
        if (!flags.cf && !flags.zf) return Outcome::clamped_high;
        xmm[0] = xmm[1];
        return Outcome::in_range;
    }

    void scale_and_spill() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;
        const auto scale = as_f32(this->read(0x18b59bu, logic::globals::kQuantizeScale, 4));
        xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(scale));
        this->store(0x18b5a3u, gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[0])));
        fp.push(static_cast<long double>(as_f32(this->read(0x18b5a8u, gp[esp], 4))));
        fp.status &= ~0x200u;
        const auto rounded = native_tu15_x87::integer_spill(fp.st(0), fp.status);
        this->store(0x18b5abu, gp[esp] + 4u, 4, rounded);
        fp.pop();
        set_low_word(gp[eax], this->read(0x18b5afu, gp[esp] + 4u, 2));
        gp[esp] = flags.plus(gp[esp], logic::kFrameBytes, 4);
        this->ret(0x18b5b7u, 0u);
        this->publish(0x18b5b7u);
    }

    void run() {
        const auto outcome = logic::object_loop_audio_quantize_gain_word::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
inline bool bridge(State &s, Reference reference) {
    return run_owner(
        s, 0x18b580u, 0x18b5b7u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>{v, c, t}; });
}
} // namespace halo2::native_object_loop_audio_quantize_gain_word_detail
