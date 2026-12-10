#pragma once
// Native TU1.5 sound pitch-range selector, entered at 21F960
// (source_sound_range_selection_tu15_generated.cpp): validates an optional
// hint pitch-range index (AX) against sound tag ECX and target pitch XMM1
// using the sound gestalt at [0x52D664] (pitch ranges +0x24 stride 12,
// pitch range parameters +0x1C stride 10). If the hint matches and has >0
// permutations, returns AX; otherwise scans all pitch ranges for an exact
// range match or closest distance to [lo_bound, hi_bound] (initialized to
// [0x45695C]) and returns the selected int16 index in AX.
//
//   sound_range_selection::select   21F960(AX = hint, ECX = sound_tag, XMM1 = pitch) -> AX
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_range_selection {
using native_object_update::at;
using native_object_update::widen16;
using native_object_update::widen8;

inline constexpr std::uint32_t sound_gestalt_global = 0x52d664u;
inline constexpr std::uint32_t max_distance_sentinel_global = 0x45695cu;
inline constexpr std::uint32_t invalid_index = 0xffffffffu;

struct SoundTagLayout {
    std::uint8_t pad0[0x8u];
    std::int16_t first_pitch_range;
    std::int8_t pitch_range_count;
};
static_assert(offsetof(SoundTagLayout, first_pitch_range) == 0x8u);
static_assert(offsetof(SoundTagLayout, pitch_range_count) == 0xau);

struct SoundGestaltLayout {
    std::uint8_t pad0[0x1cu];
    std::uint32_t pitch_range_params_ptr;
    std::uint32_t pad1;
    std::uint32_t pitch_ranges_ptr;
};
static_assert(offsetof(SoundGestaltLayout, pitch_range_params_ptr) == 0x1cu);
static_assert(offsetof(SoundGestaltLayout, pitch_ranges_ptr) == 0x24u);

struct PitchRangeLayout {
    std::uint16_t name_index;
    std::int16_t params_index;
    std::uint8_t pad0[0x6u];
    std::int16_t permutation_count;
};
static_assert(sizeof(PitchRangeLayout) == 0xcu);
static_assert(offsetof(PitchRangeLayout, params_index) == 0x2u);
static_assert(offsetof(PitchRangeLayout, permutation_count) == 0xau);

struct PitchRangeParamsLayout {
    std::int16_t natural_pitch;
    std::int16_t bend_min;
    std::int16_t bend_max;
    std::int16_t bound_min;
    std::int16_t bound_max;
};
static_assert(sizeof(PitchRangeParamsLayout) == 0xau);
static_assert(offsetof(PitchRangeParamsLayout, bend_min) == 0x2u);
static_assert(offsetof(PitchRangeParamsLayout, bend_max) == 0x4u);
static_assert(offsetof(PitchRangeParamsLayout, bound_min) == 0x6u);
static_assert(offsetof(PitchRangeParamsLayout, bound_max) == 0x8u);

namespace sound_range_selection {
enum class Access {
    pitch_range_count,
    sound_gestalt_ptr,
    best_index_init,
    hint_first_range,
    hint_params_base,
    hint_ranges_base,
    hint_params_idx,
    hint_bound_min,
    hint_bound_max,
    hint_perm_count,
    max_distance_sentinel,
    scan_first_range,
    scan_ranges_base,
    scan_perm_count,
    scan_params_idx,
    scan_params_base,
    scan_bound_min,
    scan_bound_max,
    scan_bend_max,
    scan_bend_min,
    best_index_update,
    best_index_load,
};

template<class Memory, class Frame>
void select(Memory &memory, Frame &frame, std::uint32_t sound_tag) {
    using enum Access;
    frame.push_ecx_ebx_ebp();
    const std::uint32_t range_count = widen8(memory.load8(pitch_range_count, at(sound_tag, offsetof(SoundTagLayout, pitch_range_count))));
    frame.push_esi();
    const std::uint32_t gestalt = memory.load32(sound_gestalt_ptr, sound_gestalt_global);
    const std::uint32_t hint = frame.push_edi_capture_hint();

    const bool hint_is_none = frame.cmp_hint_none(hint);
    memory.store32(best_index_init, frame.best_index_slot(), invalid_index);
    if (!hint_is_none) {
        const std::uint32_t hint_i32 = frame.widen_hint(hint);
        if (frame.cmp_lt(hint_i32, range_count)) {
            const std::uint32_t first = widen16(memory.load16(hint_first_range, at(sound_tag, offsetof(SoundTagLayout, first_pitch_range))));
            const std::uint32_t params_base = memory.load32(hint_params_base, at(gestalt, offsetof(SoundGestaltLayout, pitch_range_params_ptr)));
            const std::uint32_t combined = frame.add_hint_index(first, hint_i32);
            const std::uint32_t ranges_base = memory.load32(hint_ranges_base, at(gestalt, offsetof(SoundGestaltLayout, pitch_ranges_ptr)));
            const std::uint32_t range_ptr = frame.compute_hint_range_ptr(ranges_base, combined);
            const std::uint32_t pidx = widen16(memory.load16(hint_params_idx, at(range_ptr, offsetof(PitchRangeLayout, params_index))));
            const std::uint32_t bounds_ptr = frame.compute_hint_bounds_ptr(params_base, pidx);

            const std::uint32_t bmin = widen16(memory.load16(hint_bound_min, bounds_ptr));
            if (frame.hint_clamp_check_min(bmin)) {
                frame.mark_hint_below_min();
            } else {
                const std::uint32_t bmax = widen16(memory.load16(hint_bound_max, at(bounds_ptr, 2u)));
                if (frame.hint_clamp_check_max(bmax)) {
                    frame.mark_hint_above_max();
                } else {
                    frame.mark_hint_in_bounds();
                    frame.assign_xmm0_xmm1();
                }
            }
            if (frame.ucomiss_equal_ordered()) {
                const std::uint32_t perms = memory.load16(hint_perm_count, at(range_ptr, offsetof(PitchRangeLayout, permutation_count)));
                if (frame.cmp_i16_positive(perms)) {
                    frame.mark_hint_accepted();
                    frame.epilogue_hint(hint);
                    return;
                }
                frame.mark_hint_zero_perms();
            } else {
                frame.mark_hint_pitch_mismatch();
            }
        } else {
            frame.mark_hint_out_of_range();
        }
    } else {
        frame.mark_hint_none();
    }

    const std::uint32_t sentinel_bits = memory.load32(max_distance_sentinel, max_distance_sentinel_global);
    frame.init_best_distance_and_zero_ebx(sentinel_bits);
    if (!frame.test_positive(range_count)) {
        frame.mark_empty_ranges();
    } else {
        const std::uint32_t first = widen16(memory.load16(scan_first_range, at(sound_tag, offsetof(SoundTagLayout, first_pitch_range))));
        const std::uint32_t ranges_base = memory.load32(scan_ranges_base, at(gestalt, offsetof(SoundGestaltLayout, pitch_ranges_ptr)));
        std::uint32_t loop_i = frame.zero_eax();
        std::uint32_t ebx_idx = 0u;
        for (;;) {
            const std::uint32_t range_off = frame.scan_range_offset(loop_i, first);
            const std::uint32_t perms = memory.load16(scan_perm_count, ranges_base + range_off + offsetof(PitchRangeLayout, permutation_count));
            const std::uint32_t range_ptr = frame.set_scan_range_ptr(ranges_base + range_off);
            if (!frame.cmp_i16_positive(perms)) {
                frame.mark_scan_skip_zero_perms();
            } else {
                const std::uint32_t pidx = widen16(memory.load16(scan_params_idx, at(range_ptr, offsetof(PitchRangeLayout, params_index))));
                const std::uint32_t params_base = memory.load32(scan_params_base, at(gestalt, offsetof(SoundGestaltLayout, pitch_range_params_ptr)));
                const std::uint32_t param_ptr = frame.compute_scan_param_ptr(params_base, pidx);

                const std::uint32_t bmin = widen16(memory.load16(scan_bound_min, at(param_ptr, offsetof(PitchRangeParamsLayout, bound_min))));
                if (frame.scan_clamp_check_min(bmin)) {
                    frame.mark_scan_below_min();
                } else {
                    const std::uint32_t bmax = widen16(memory.load16(scan_bound_max, at(param_ptr, offsetof(PitchRangeParamsLayout, bound_max))));
                    if (frame.scan_clamp_check_max(bmax)) {
                        frame.mark_scan_above_max();
                    } else {
                        frame.mark_scan_in_bounds();
                        frame.assign_xmm0_xmm1();
                    }
                }
                if (frame.ucomiss_equal_ordered()) {
                    frame.mark_scan_exact_match();
                    frame.epilogue_exact(ebx_idx);
                    return;
                }

                const std::uint32_t bend_hi = widen16(memory.load16(scan_bend_max, at(param_ptr, offsetof(PitchRangeParamsLayout, bend_max))));
                if (frame.check_pitch_above_bend_max(bend_hi)) {
                    frame.mark_dist_above_bend_max();
                    frame.compute_dist_above_max();
                } else {
                    frame.mark_dist_at_or_below_bend_max();
                    const std::uint32_t bend_lo = widen16(memory.load16(scan_bend_min, at(param_ptr, offsetof(PitchRangeParamsLayout, bend_min))));
                    frame.compute_dist_below_min(bend_lo);
                }

                if (frame.check_closer_distance()) {
                    frame.mark_dist_improved();
                    memory.store32(best_index_update, frame.best_index_slot(), ebx_idx);
                    frame.update_best_distance();
                } else {
                    frame.mark_dist_not_improved();
                }
            }

            ebx_idx = frame.inc_ebx(ebx_idx);
            loop_i = frame.widen_ebx(ebx_idx);
            if (!frame.cmp_lt(loop_i, range_count)) {
                break;
            }
            frame.mark_scan_continue();
        }
    }

    (void)memory.load16(best_index_load, frame.best_index_slot());
    frame.epilogue_best();
}
} // namespace sound_range_selection
} // namespace halo2::native_sound_range_selection
