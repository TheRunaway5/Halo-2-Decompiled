#pragma once
// Native TU1.5 weighted sound permutation selector (21FB20).
// Pure logic: picks an unplayed permutation index in [0, perm_count) using an
// LCG RNG and played-bitmask reset (preserving last_played exclusion when
// perm_count > 1), then accepts or retries (up to 2 * perm_count attempts)
// against the permutation's skip fraction (optionally inverted when >= 0.5).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_perm_select_weighted {

inline constexpr std::uint32_t sound_gestalt_global = 0x52d664u;
inline constexpr std::uint32_t inv_65535_global = 0x46a160u;
inline constexpr std::uint32_t half_threshold_global = 0x46a0ccu;
inline constexpr std::uint32_t one_float_global = 0x46a0d0u;
inline constexpr std::uint32_t u32_sign_bias_global = 0x46a0c8u;
inline constexpr std::uint32_t stack_frame_bytes = 0x10u;
inline constexpr std::uint32_t lcg_multiplier = 0x19660du;
inline constexpr std::uint32_t lcg_increment = 0x3c6ef35fu;
inline constexpr std::uint16_t min_multi_perm_count = 1u;
inline constexpr std::uint16_t invalid_last_played16 = 0xffffu;
inline constexpr std::uint32_t invalid_last_played32 = 0xffffffffu;
inline constexpr std::uint32_t perm_entry_shift = 4u;
inline constexpr std::uint32_t ret_pop_bytes = 16u;

struct SoundDefHeader {
    std::uint8_t reserved[0x8];
    std::uint16_t first_pitch_range_index;
};
static_assert(offsetof(SoundDefHeader, first_pitch_range_index) == 0x8u);

struct SoundGestalt {
    std::uint8_t reserved0[0x24];
    std::uint32_t pitch_ranges_ptr;
    std::uint32_t reserved1;
    std::uint32_t permutations_ptr;
};
static_assert(offsetof(SoundGestalt, pitch_ranges_ptr) == 0x24u);
static_assert(offsetof(SoundGestalt, permutations_ptr) == 0x2cu);

struct PitchRangeEntry {
    std::uint8_t reserved[0x8];
    std::uint16_t first_permutation;
    std::uint16_t permutation_count;
};
static_assert(offsetof(PitchRangeEntry, first_permutation) == 0x8u);
static_assert(offsetof(PitchRangeEntry, permutation_count) == 0xau);

struct PermutationEntry {
    std::uint16_t reserved;
    std::uint16_t skip_fraction_raw;
};
static_assert(offsetof(PermutationEntry, skip_fraction_raw) == 0x2u);

namespace sound_perm_select_weighted {

enum class Access : unsigned {
    first_pitch_range_read,
    arg_out_wrapped_init_read,
    sound_gestalt_init_read,
    pitch_ranges_ptr_read,
    perm_count_init_read,
    local_perm_count_write,
    out_wrapped_clear_write,
    inv_65535_read,
    half_threshold_read,
    one_float_read,
    local_retry_init_write,
    arg_rng_ptr_pick_read,
    rng_seed_pick_read,
    rng_seed_pick_write,
    local_perm_count_pick_read,
    perm_count_byte_read,
    played_mask_full_check_read,
    played_mask_reset_zero_write,
    perm_count_multi_check_read,
    arg_last_played_read,
    played_mask_set_last_write,
    arg_last_played_clear_write,
    played_mask_bit_check_read,
    played_mask_mark_write,
    local_perm_count_wrap_read,
    arg_out_wrapped_reload_read,
    out_wrapped_set_write,
    first_perm_index_read,
    sound_gestalt_perm_read,
    perms_ptr_read,
    perm_skip_fraction_read,
    arg_invert_flag_read,
    local_skip_thresh_write,
    local_skip_thresh_invert_write,
    arg_rng_ptr_skip_read,
    rng_seed_skip_read,
    rng_seed_skip_write,
    local_rand_int_spill_write,
    local_rand_int_spill_read,
    x87_u32_bias_read,
    x87_inv_65535_read,
    local_skip_thresh_x87_read,
    local_retry_read,
    local_perm_count_retry_read,
    local_retry_write,
};

enum class Outcome : unsigned {
    accepted_normal,
    accepted_inverted_skip,
    accepted_after_mask_reset_with_last,
    accepted_after_mask_reset_no_last,
    accepted_with_wrapped_output,
    exhausted_retries,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.sub_esp();
    const std::uint32_t sound_def = frame.eax_reg();
    const std::uint16_t first_pr = memory.load16(first_pitch_range_read, sound_def + offsetof(SoundDefHeader, first_pitch_range_index));
    const std::uint32_t pr_sum = frame.add_pitch_range_index(first_pr);
    frame.push_ebx();
    const std::uint32_t out_wrapped_init = memory.load32(arg_out_wrapped_init_read, frame.esp_off(0x20u));
    const bool has_out_wrapped = frame.test_out_wrapped_and_scale(out_wrapped_init, pr_sum);

    const std::uint32_t gestalt = memory.load32(sound_gestalt_init_read, sound_gestalt_global);
    const std::uint32_t pr_base = memory.load32(pitch_ranges_ptr_read, gestalt + offsetof(SoundGestalt, pitch_ranges_ptr));
    const std::uint32_t pr_ptr = frame.push_ebp_edi_resolve_pr(pr_base);

    const std::uint16_t raw_perm_count = memory.load16(perm_count_init_read, pr_ptr + offsetof(PitchRangeEntry, permutation_count));
    const std::uint32_t perm_count32 = frame.sext_perm_count(raw_perm_count);
    memory.store32(local_perm_count_write, frame.esp_off(0xcu), perm_count32);
    if (has_out_wrapped) {
        memory.store8(out_wrapped_clear_write, out_wrapped_init, 0u);
    }

    const std::uint32_t inv_bits = memory.load32(inv_65535_read, inv_65535_global);
    const std::uint32_t half_bits = memory.load32(half_threshold_read, half_threshold_global);
    const std::uint32_t one_bits = memory.load32(one_float_read, one_float_global);
    frame.load_float_constants(inv_bits, half_bits, one_bits);
    memory.store32(local_retry_init_write, frame.esp_off(0x14u), 0u);

    const std::uint32_t mask_ptr = frame.mask_ptr();
    bool did_reset_with_last = false;
    bool did_reset_no_last = false;
    bool did_set_wrapped = false;
    bool did_invert_skip = false;
    bool exhausted = false;

    while (true) {
        const std::uint32_t rng_ptr = memory.load32(arg_rng_ptr_pick_read, frame.esp_off(0x24u));
        const std::uint32_t seed_in = memory.load32(rng_seed_pick_read, rng_ptr);
        const std::uint32_t seed_next = frame.step_lcg_eax(seed_in);
        memory.store32(rng_seed_pick_write, rng_ptr, seed_next);

        const std::uint16_t local_cnt16 = memory.load16(local_perm_count_pick_read, frame.esp_off(0xcu));
        const std::uint32_t cand_pre = frame.compute_candidate_pre(seed_next, local_cnt16);
        const std::uint8_t cnt_byte = memory.load8(perm_count_byte_read, pr_ptr + offsetof(PitchRangeEntry, permutation_count));
        const std::uint32_t full_mask = frame.build_full_mask_edx1(cnt_byte);
        const std::uint32_t cur_mask = memory.load32(played_mask_full_check_read, mask_ptr);
        const std::uint32_t cand = frame.finish_candidate_check_full(cand_pre, cur_mask, full_mask);

        if (frame.was_full_mask_zero()) {
            memory.store32(played_mask_reset_zero_write, mask_ptr, 0u);
            const std::uint16_t cnt_check = memory.load16(perm_count_multi_check_read, pr_ptr + offsetof(PitchRangeEntry, permutation_count));
            if (frame.is_count_gt_one(cnt_check)) {
                const std::uint32_t last_val = memory.load32(arg_last_played_read, frame.esp_off(0x20u));
                if (!frame.is_invalid_last_played(last_val)) {
                    const std::uint32_t last_bit = frame.shift_one_by_last(last_val);
                    memory.store32(played_mask_set_last_write, mask_ptr, last_bit);
                    did_reset_with_last = true;
                } else {
                    did_reset_no_last = true;
                }
            } else {
                did_reset_no_last = true;
            }
            memory.store32(arg_last_played_clear_write, frame.esp_off(0x20u), invalid_last_played32);
        }

        const std::uint32_t cand_bit = frame.build_candidate_bit(cand);
        const std::uint32_t live_mask = memory.load32(played_mask_bit_check_read, mask_ptr);
        if (frame.is_candidate_already_played(live_mask, cand_bit)) {
            continue;
        }

        const std::uint32_t new_mask = frame.mark_candidate_check_wrapped_ptr(live_mask, cand_bit);
        memory.store32(played_mask_mark_write, mask_ptr, new_mask);
        if (frame.has_wrapped_ptr_after_mark()) {
            const std::uint32_t cnt_wrap = memory.load32(local_perm_count_wrap_read, frame.esp_off(0xcu));
            const bool now_full = frame.check_now_full(new_mask, cnt_wrap);
            const std::uint32_t wrap_ptr = memory.load32(arg_out_wrapped_reload_read, frame.esp_off(0x28u));
            if (now_full) {
                memory.store8(out_wrapped_set_write, wrap_ptr, 1u);
                did_set_wrapped = true;
            }
        }

        const std::uint16_t first_perm = memory.load16(first_perm_index_read, pr_ptr + offsetof(PitchRangeEntry, first_permutation));
        const std::uint32_t gestalt2 = memory.load32(sound_gestalt_perm_read, sound_gestalt_global);
        const std::uint32_t perms_base = memory.load32(perms_ptr_read, gestalt2 + offsetof(SoundGestalt, permutations_ptr));
        const std::uint32_t perm_off = frame.compute_perm_offset(first_perm);
        const std::uint16_t skip_raw = memory.load16(perm_skip_fraction_read, perms_base + perm_off + offsetof(PermutationEntry, skip_fraction_raw));
        const std::uint8_t invert_flag = memory.load8(arg_invert_flag_read, frame.esp_off(0x2cu));
        const std::uint32_t skip_bits = frame.compute_skip_float(skip_raw, invert_flag);
        memory.store32(local_skip_thresh_write, frame.esp_off(0x10u), skip_bits);
        if (frame.should_invert_skip()) {
            const std::uint32_t inv_skip_bits = frame.compute_inverted_skip();
            memory.store32(local_skip_thresh_invert_write, frame.esp_off(0x10u), inv_skip_bits);
            did_invert_skip = true;
        }

        const std::uint32_t rng_ptr2 = memory.load32(arg_rng_ptr_skip_read, frame.esp_off(0x24u));
        const std::uint32_t seed2_in = memory.load32(rng_seed_skip_read, rng_ptr2);
        const std::uint32_t seed2_next = frame.step_lcg_ecx(seed2_in);
        memory.store32(rng_seed_skip_write, rng_ptr2, seed2_next);
        const std::uint32_t rand_u16 = frame.extract_rand_u16(seed2_next);
        memory.store32(local_rand_int_spill_write, frame.esp_off(0x18u), rand_u16);
        const std::uint32_t spilled_u16 = memory.load32(local_rand_int_spill_read, frame.esp_off(0x18u));
        if (frame.x87_load_int_check_neg(spilled_u16)) {
            const std::uint32_t bias_bits = memory.load32(x87_u32_bias_read, u32_sign_bias_global);
            frame.x87_add_bias(bias_bits);
        }
        const std::uint32_t inv2_bits = memory.load32(x87_inv_65535_read, inv_65535_global);
        frame.x87_mul_inv(inv2_bits);
        const std::uint32_t thresh_bits = memory.load32(local_skip_thresh_x87_read, frame.esp_off(0x10u));
        const bool rejected = frame.x87_compare_rand_lt_skip(thresh_bits);
        if (!rejected) {
            break;
        }

        const std::uint32_t retries = memory.load32(local_retry_read, frame.esp_off(0x14u));
        const std::uint32_t cnt_retry = memory.load32(local_perm_count_retry_read, frame.esp_off(0xcu));
        const std::uint32_t next_retries = frame.increment_and_check_retries(retries, cnt_retry);
        memory.store32(local_retry_write, frame.esp_off(0x14u), next_retries);
        if (frame.retries_exhausted()) {
            exhausted = true;
            break;
        }
    }

    frame.finish();
    if (exhausted) return Outcome::exhausted_retries;
    if (did_invert_skip) return Outcome::accepted_inverted_skip;
    if (did_reset_with_last) return Outcome::accepted_after_mask_reset_with_last;
    if (did_reset_no_last) return Outcome::accepted_after_mask_reset_no_last;
    if (did_set_wrapped) return Outcome::accepted_with_wrapped_output;
    return Outcome::accepted_normal;
}

} // namespace sound_perm_select_weighted
} // namespace halo2::native_sound_perm_select_weighted
