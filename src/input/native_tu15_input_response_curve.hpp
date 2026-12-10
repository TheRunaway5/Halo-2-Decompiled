#pragma once

#include "halo2/detail/native_process_startup.hpp"
#include <cmath>
#include <xmmintrin.h>

namespace halo2::native_tu15_input_response_curve {

// The authored table uses a signed-16 sample count. Keep the sign extension
// at each original boundary, including after the integer clamp.
inline std::uint32_t signed_index(std::uint32_t word) {
    return std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(word)));
}

template<class State, class MultiplyExtended, class SpillSingle>
void sample(State &state, MultiplyExtended multiply_extended, SpillSingle spill_single) {
    native_process_startup::Frame<State> frame{state};
    auto &x = state.xmm;
    const auto signed_word = [](std::uint32_t word) { return std::bit_cast<std::int32_t>(word); };
    const auto scalar = [](std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); };

    frame.push(0x188920u, frame.scratch);
    frame.at(0x188921u);
    x[2] = _mm_setzero_ps();
    frame.flags().scalar_compare(x[2], scalar(frame.read(0x188924u, frame.stack + 8)), false);
    frame.push(0x188929u, frame.enabled);
    frame.at(0x18892au);
    if (frame.flags().cf || frame.flags().zf) {
        frame.at(0x188930u);
        frame.enabled = (frame.enabled & 0xffffff00u) | frame.flags().logic(0, 1);
    } else {
        frame.at(0x18892cu);
        frame.enabled = (frame.enabled & 0xffffff00u) | 1u;
        frame.at(0x18892eu);
    }

    // The table coordinate is computed in x87 precision and rounded to the
    // caller's single-precision slot before entering SSE interpolation.
    state.fp.push(static_cast<long double>(std::bit_cast<float>(frame.read(0x188932u, frame.stack + 12))));
    frame.at(0x188936u);
    frame.result = signed_index(frame.result);
    frame.at(0x188939u);
    state.fp.st(0) = std::fabs(state.fp.st(0));
    state.fp.status &= ~0x200u;
    frame.at(0x18893bu);
    frame.scratch = frame.result - 1;
    frame.store(0x18893eu, frame.stack + 4, frame.scratch);
    const auto segments = signed_word(frame.read(0x188942u, frame.stack + 4));
    std::uint16_t multiply_status{};
    state.fp.st(0) = multiply_extended(state.fp.st(0), segments, multiply_status);
    state.fp.status = (state.fp.status & ~0x200u) | (multiply_status & 0x23fu);
    frame.at(0x188946u);
    const auto rounded = spill_single(state.fp.st(0), state.fp.status);
    physics_step_detail::w(state.memory, state.observe, 0x188946u, frame.stack + 12, 4, rounded);
    state.fp.push(static_cast<long double>(std::bit_cast<float>(frame.read(0x18894au, 0x46a0e8u))));
    frame.at(0x188950u);
    state.compare_and_pop(state.fp.st(1));
    frame.at(0x188952u);
    state.fp.status &= ~0x200u;
    state.fp.pop();

    frame.at(0x188954u);
    if (frame.flags().cf || frame.flags().zf) {
        x[1] = scalar(frame.read(0x18895bu, frame.stack + 12));
        frame.at(0x188961u);
        x[0] = _mm_cvtsi32_ss(x[0], signed_word(frame.result));
        x[0] = _mm_sub_ss(x[0], scalar(frame.read(0x188965u, 0x46a0d0u)));
        frame.at(0x18896du);
        frame.flags().scalar_compare(x[1], x[0], false);
        frame.at(0x188970u);
        if (!frame.flags().cf && !frame.flags().zf) {
            frame.at(0x188972u);
            x[1] = x[0];
        }
    } else {
        frame.at(0x188956u);
        x[1] = x[2];
        frame.at(0x188959u);
    }

    frame.at(0x188975u);
    frame.result = std::uint32_t(_mm_cvttss_si32(x[1]));
    frame.at(0x188979u);
    frame.flags().logic(frame.result, 2);
    frame.at(0x18897cu);
    if (frame.flags().sf != frame.flags().of) {
        frame.at(0x18897eu);
        frame.result = frame.flags().logic(0, 4);
        frame.at(0x188980u);
    } else {
        frame.at(0x188982u);
        frame.result = signed_index(frame.result);
        frame.at(0x188985u);
        frame.flags().minus(frame.result, frame.scratch, 4);
        frame.at(0x188987u);
        if (!frame.flags().zf && frame.flags().sf == frame.flags().of) {
            frame.at(0x188989u);
            frame.result = frame.scratch;
        }
    }
    frame.at(0x18898bu);
    frame.result = signed_index(frame.result);
    frame.at(0x18898eu);
    frame.link = frame.result + 1;
    frame.at(0x188991u);
    frame.flags().minus(frame.link, frame.scratch, 4);
    frame.at(0x188993u);
    if (frame.flags().zf || frame.flags().sf != frame.flags().of)
        frame.scratch = frame.link;
    frame.at(0x188996u);
    frame.scratch = signed_index(frame.scratch);

    const auto low_sample = frame.record + frame.result * 4;
    const auto high_sample = frame.record + frame.scratch * 4;
    x[0] = scalar(frame.read(0x188999u, high_sample));
    x[0] = _mm_sub_ss(x[0], scalar(frame.read(0x18899eu, low_sample)));
    frame.at(0x1889a3u);
    x[3] = _mm_cvtsi32_ss(x[3], signed_word(frame.result));
    frame.at(0x1889a7u);
    x[1] = _mm_sub_ss(x[1], x[3]);
    frame.at(0x1889abu);
    // Preserve the original destination operand for two NaN inputs.
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm volatile("mulss %1,%0" : "+x"(x[0]) : "x"(x[1]));
#else
    x[0] = _mm_mul_ss(x[0], x[1]);
#endif
    const auto low = scalar(frame.read(0x1889afu, low_sample));
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm volatile("addss %1,%0" : "+x"(x[0]) : "x"(low));
#else
    x[0] = _mm_add_ss(x[0], low);
#endif
    frame.at(0x1889b4u);
    frame.flags().logic(frame.enabled, 1);
    frame.enabled = frame.pop(0x1889b6u);
    frame.at(0x1889b7u);
    if (!frame.flags().zf) {
        frame.at(0x1889b9u);
        x[2] = _mm_sub_ss(x[2], x[0]);
        frame.at(0x1889bdu);
        x[0] = x[2];
    }
    frame.scratch = frame.pop(0x1889c0u);
    (void)frame.pop(0x1889c1u);
    frame.stack += 4;
}

} // namespace halo2::native_tu15_input_response_curve
