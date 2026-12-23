#pragma once
// Pure native domain logic for cosine ease-in-out curve (137730).
#include <cstdint>

namespace halo2::native_campaign_environment_cosine_ease {

inline constexpr std::uint32_t kOneFloatAddr = 0x46a0d0u;
inline constexpr std::uint32_t kPiFloatAddr = 0x46a2ecu;
inline constexpr std::uint32_t kHalfFloatAddr = 0x46a0ccu;
inline constexpr std::uint32_t kEpsilonFloatAddr = 0x46a0e8u;

namespace campaign_environment_cosine_ease {

enum class Access : unsigned {
    one_const_r,
    s1_zero_w,
    s1_one_w,
    s1_raw_w,
    s1_slot_r,
    s1_pi_r,
    s1_half1_r,
    s1_half2_r,
    s1_eps_r,
    s2_zero_w,
    s2_one_w,
    s2_raw_w,
    s2_slot_r,
    s2_pi_r,
    s2_half1_r,
    s2_half2_r,
    s2_one_r,
    s3_zero_w,
    s3_one_w,
    s3_raw_w,
    s3_slot_r,
    s3_pi_r,
    s3_half1_r,
    s3_half2_r,
    s3_result_w,
    s3_result_r,
};

enum class Outcome : unsigned {
    clamped_zero,
    clamped_one,
    eased_interior,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t slot = adapter.enter_and_cmp_zero();
    const std::uint32_t one = memory.load32(Access::one_const_r, kOneFloatAddr);
    adapter.load_one(one);

    // Stage 1: check eased < epsilon
    if (adapter.s1_below_zero()) {
        memory.store32(Access::s1_zero_w, slot, adapter.xmm1_bits());
    } else {
        const bool le_one = adapter.cmp_input_vs_one();
        memory.store32(Access::s1_one_w, slot, adapter.xmm2_bits());
        if (le_one) memory.store32(Access::s1_raw_w, slot, adapter.xmm0_bits());
    }
    const std::uint32_t s1_v = memory.load32(Access::s1_slot_r, slot);
    const std::uint32_t s1_pi = memory.load32(Access::s1_pi_r, kPiFloatAddr);
    const std::uint32_t s1_h1 = memory.load32(Access::s1_half1_r, kHalfFloatAddr);
    const std::uint32_t s1_h2 = memory.load32(Access::s1_half2_r, kHalfFloatAddr);
    adapter.fp_eval_cosine(s1_v, s1_pi, s1_h1, s1_h2);
    if (adapter.fp_lt_const_pop(memory.load32(Access::s1_eps_r, kEpsilonFloatAddr))) {
        adapter.finish_zero();
        return Outcome::clamped_zero;
    }

    // Stage 2: check eased > 1.0
    if (adapter.cmp_zero_vs_input()) {
        memory.store32(Access::s2_zero_w, slot, adapter.xmm1_bits());
    } else {
        const bool le_one = adapter.cmp_input_vs_one();
        memory.store32(Access::s2_one_w, slot, adapter.xmm2_bits());
        if (le_one) memory.store32(Access::s2_raw_w, slot, adapter.xmm0_bits());
    }
    const std::uint32_t s2_v = memory.load32(Access::s2_slot_r, slot);
    const std::uint32_t s2_pi = memory.load32(Access::s2_pi_r, kPiFloatAddr);
    const std::uint32_t s2_h1 = memory.load32(Access::s2_half1_r, kHalfFloatAddr);
    const std::uint32_t s2_h2 = memory.load32(Access::s2_half2_r, kHalfFloatAddr);
    adapter.fp_eval_cosine(s2_v, s2_pi, s2_h1, s2_h2);
    if (adapter.fp_gt_const_swap_pop(memory.load32(Access::s2_one_r, kOneFloatAddr))) {
        adapter.finish_one();
        return Outcome::clamped_one;
    }

    // Stage 3: compute final eased value
    if (adapter.cmp_zero_vs_input()) {
        memory.store32(Access::s3_zero_w, slot, adapter.xmm1_bits());
    } else {
        const bool le_one = adapter.cmp_input_vs_one();
        memory.store32(Access::s3_one_w, slot, adapter.xmm2_bits());
        if (le_one) memory.store32(Access::s3_raw_w, slot, adapter.xmm0_bits());
    }
    const std::uint32_t s3_v = memory.load32(Access::s3_slot_r, slot);
    const std::uint32_t s3_pi = memory.load32(Access::s3_pi_r, kPiFloatAddr);
    const std::uint32_t s3_h1 = memory.load32(Access::s3_half1_r, kHalfFloatAddr);
    const std::uint32_t s3_h2 = memory.load32(Access::s3_half2_r, kHalfFloatAddr);
    adapter.fp_eval_cosine(s3_v, s3_pi, s3_h1, s3_h2);
    const std::uint32_t res = adapter.fp_spill_pop();
    memory.store32(Access::s3_result_w, slot, res);
    memory.load32(Access::s3_result_r, slot);
    adapter.finish_interior();
    return Outcome::eased_interior;
}

} // namespace campaign_environment_cosine_ease
} // namespace halo2::native_campaign_environment_cosine_ease
