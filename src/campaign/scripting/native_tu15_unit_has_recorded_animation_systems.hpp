#pragma once
// Native TU1.5 unit recorded-animation predicate (2039B0).
// Scans allocated slots of the recorded animations data_array (0x5021FC) using
// its in-use bitset (+0x48), and returns AL=1 if any active slot matches the
// requested unit datum ([slot+4] == unit_datum) with finished flag bit 0 clear
// (([slot+0xA] & 1) == 0); otherwise AL=0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_unit_has_recorded_animation {

inline constexpr std::uint32_t recorded_animations_global = 0x5021fcu;
inline constexpr std::uint32_t invalid_index = 0xffffffffu;
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;
inline constexpr std::uint32_t inactive_flag_mask = 1u;

struct DataArrayHeaderLayout {
    std::byte pad_00[0x24u];
    std::uint32_t element_stride;   // +0x24
    std::byte pad_28[0x10u];
    std::uint32_t first_unallocated; // +0x38
    std::byte pad_3c[0x08u];
    std::uint32_t data_base;        // +0x44
    std::uint32_t in_use_bits;      // +0x48
};
static_assert(offsetof(DataArrayHeaderLayout, element_stride) == 0x24u);
static_assert(offsetof(DataArrayHeaderLayout, first_unallocated) == 0x38u);
static_assert(offsetof(DataArrayHeaderLayout, data_base) == 0x44u);
static_assert(offsetof(DataArrayHeaderLayout, in_use_bits) == 0x48u);

struct RecordedAnimationThreadLayout {
    std::byte pad_00[0x04u];
    std::uint32_t unit_datum; // +0x04
    std::byte pad_08[0x02u];
    std::uint8_t flags;       // +0x0A
};
static_assert(offsetof(RecordedAnimationThreadLayout, unit_datum) == 0x04u);
static_assert(offsetof(RecordedAnimationThreadLayout, flags) == 0x0au);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct unit_has_recorded_animation {
    enum class Access : unsigned {
        header_ptr_read,
        outer_limit_read,
        in_use_bits_ptr_read,
        bitset_word_read,
        inner_limit_read,
        element_stride_read,
        data_base_read,
        target_unit_arg_read,
        slot_unit_datum_read,
        slot_flags_read,
    };

    enum class Outcome : unsigned {
        empty_or_limit_reached,
        bitset_exhausted,
        null_slot_abort,
        matched_active_unit,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.prologue_save();
        const std::uint32_t header = memory.load32(header_ptr_read, recorded_animations_global);
        frame.init_search();

        for (;;) {
            if (!frame.inc_index_non_negative()) {
                frame.finish(stack_cleanup_bytes);
                return Outcome::empty_or_limit_reached;
            }
            const std::uint32_t limit = memory.load32(
                outer_limit_read, at(header, offsetof(DataArrayHeaderLayout, first_unallocated)));
            if (!frame.index_below_limit(limit)) {
                frame.finish(stack_cleanup_bytes);
                return Outcome::empty_or_limit_reached;
            }

            const std::uint32_t bits_base = memory.load32(
                in_use_bits_ptr_read, at(header, offsetof(DataArrayHeaderLayout, in_use_bits)));

            for (;;) {
                const std::uint32_t word_idx = frame.compute_bit_mask_and_word_idx();
                const std::uint32_t word = memory.load32(bitset_word_read, bits_base + word_idx * 4u);
                if (frame.bit_is_set(word)) {
                    break;
                }
                const std::uint32_t inner_limit = memory.load32(
                    inner_limit_read, at(header, offsetof(DataArrayHeaderLayout, first_unallocated)));
                if (!frame.inc_and_below_inner_limit(inner_limit)) {
                    frame.finish_bitset_exhausted(stack_cleanup_bytes);
                    return Outcome::bitset_exhausted;
                }
            }

            if (frame.index_is_invalid()) {
                frame.finish(stack_cleanup_bytes);
                return Outcome::empty_or_limit_reached;
            }

            const std::uint32_t stride = memory.load32(
                element_stride_read, at(header, offsetof(DataArrayHeaderLayout, element_stride)));
            const std::uint32_t data_base = memory.load32(
                data_base_read, at(header, offsetof(DataArrayHeaderLayout, data_base)));
            const std::uint32_t slot = frame.compute_slot_ptr(stride, data_base);
            if (frame.slot_is_null()) {
                frame.finish(stack_cleanup_bytes);
                return Outcome::null_slot_abort;
            }

            const std::uint32_t target_unit = memory.load32(target_unit_arg_read, frame.esp_off(0x10u));
            const std::uint32_t slot_unit = memory.load32(
                slot_unit_datum_read, at(slot, offsetof(RecordedAnimationThreadLayout, unit_datum)));
            if (!frame.unit_matches(slot_unit, target_unit)) {
                continue;
            }

            const std::uint32_t slot_flags = memory.load8(
                slot_flags_read, at(slot, offsetof(RecordedAnimationThreadLayout, flags)));
            if (!frame.flag_is_clear(slot_flags, inactive_flag_mask)) {
                continue;
            }

            frame.set_found_true();
            frame.finish(stack_cleanup_bytes);
            return Outcome::matched_active_unit;
        }
    }
};

} // namespace halo2::native_unit_has_recorded_animation
