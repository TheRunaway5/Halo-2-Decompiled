#pragma once
// Native TU1.5 effect lights update-all loop (C35D0).
// Iterates all active records in the lights datum array (0x4ECBDC) — starting
// via run_16ea60(array, 0) and advancing via inline active-bitmap scan — and
// calls run_c3300(datum) for every light with flags bit 1 (+0x02) set.
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_lights_update_all {

inline constexpr std::uint32_t lights_datum_array_global = 0x4ecbdcu;
inline constexpr std::uint32_t find_first_active_target = 0x16ea60u;
inline constexpr std::uint32_t light_view_update_target = 0xc3300u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t light_record_stride = 0x110u;
inline constexpr std::uint8_t light_update_flag_bit = 0x02u;

struct DatumArrayLayout {
    std::byte pad_00[0x24u];
    std::uint32_t element_size;      // +0x24
    std::byte pad_28[0x10u];
    std::int32_t first_unallocated;  // +0x38
    std::byte pad_3c[0x08u];
    std::uint32_t data;              // +0x44
    std::uint32_t active_bitmap;     // +0x48
};
static_assert(offsetof(DatumArrayLayout, element_size) == 0x24u);
static_assert(offsetof(DatumArrayLayout, first_unallocated) == 0x38u);
static_assert(offsetof(DatumArrayLayout, data) == 0x44u);
static_assert(offsetof(DatumArrayLayout, active_bitmap) == 0x48u);

struct LightRecordHeaderLayout {
    std::int16_t salt;  // +0x00
    std::uint8_t flags; // +0x02
    std::byte pad_03[0x10du];
};
static_assert(offsetof(LightRecordHeaderLayout, salt) == 0x00u);
static_assert(offsetof(LightRecordHeaderLayout, flags) == 0x02u);
static_assert(sizeof(LightRecordHeaderLayout) == light_record_stride);

inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}
inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct effect_lights_update_all {
    enum class Access : unsigned {
        lights_array_ptr,
        first_elem_size_read,
        first_data_ptr_read,
        first_salt_read,
        loop_data_ptr_read,
        light_flags_read,
        first_unalloc_read,
        active_bitmap_ptr_read,
        bitmap_word_read,
        next_elem_size_read,
        next_data_ptr_read,
        next_salt_read,
    };

    enum class Outcome : unsigned {
        empty_no_first_bit,
        empty_sentinel_first_datum,
        single_skipped_past_bound,
        single_updated_scan_exhausted,
        multi_iterated,
        multi_sentinel_terminated,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.push_ebp();
        const std::uint32_t arr = memory.load32(lights_array_ptr, lights_datum_array_global);
        frame.push_edi();

        const std::uint32_t first_idx = frame.call_find_first_active(arr);
        std::uint32_t datum = frame.set_edi_sentinel();
        const bool had_first_bit = !frame.cmp_sentinel(first_idx);
        if (had_first_bit) {
            const std::uint32_t elem_sz = memory.load32(
                first_elem_size_read, at(arr, offsetof(DatumArrayLayout, element_size)));
            const std::uint32_t data = memory.load32(
                first_data_ptr_read, at(arr, offsetof(DatumArrayLayout, data)));
            const std::uint32_t off = frame.mul_ecx(elem_sz, first_idx);
            const std::uint32_t salt = widen16(memory.load16(first_salt_read, off + data));
            datum = frame.pack_first_datum(salt, first_idx);
        }

        if (frame.cmp_sentinel(datum)) {
            frame.finish_empty();
            return had_first_bit ? Outcome::empty_sentinel_first_datum : Outcome::empty_no_first_bit;
        }

        frame.push_ebx_esi();

        unsigned visited = 0u;
        bool any_updated = false;
        bool ended_by_bound = false;
        bool ended_by_sentinel_salt = false;

        for (;;) {
            ++visited;
            const std::uint32_t data = memory.load32(
                loop_data_ptr_read, at(arr, offsetof(DatumArrayLayout, data)));
            const std::uint32_t idx = frame.extract_index(datum);
            const std::uint32_t rec_off = frame.mul_light_stride(idx);
            const std::uint32_t fl = memory.load8(
                light_flags_read, rec_off + data + offsetof(LightRecordHeaderLayout, flags));
            if (frame.test_update_flag(fl)) {
                any_updated = true;
                frame.call_light_view_update(datum);
            }

            const std::uint32_t start = frame.cmp_sentinel(datum) ? frame.zero_eax() : frame.next_start(idx);
            std::uint32_t found = frame.set_esi_sentinel();
            ended_by_bound = false;
            if (frame.test_nonneg(start)) {
                const std::uint32_t limit = memory.load32(
                    first_unalloc_read, at(arr, offsetof(DatumArrayLayout, first_unallocated)));
                if (frame.signed_lt(start, limit)) {
                    const std::uint32_t bitmap = memory.load32(
                        active_bitmap_ptr_read, at(arr, offsetof(DatumArrayLayout, active_bitmap)));
                    std::uint32_t cur = start;
                    for (;;) {
                        const std::uint32_t mask = frame.bit_mask(cur);
                        const std::uint32_t word_idx = frame.word_index(cur);
                        const std::uint32_t word = memory.load32(bitmap_word_read, bitmap + word_idx * 4u);
                        if (frame.test_bitmap_word(word, mask)) {
                            found = frame.record_found(cur);
                            break;
                        }
                        cur = frame.inc_eax(cur);
                        if (!frame.signed_lt(cur, limit)) {
                            break;
                        }
                    }
                } else {
                    ended_by_bound = true;
                }
            }

            std::uint32_t next_datum = frame.set_eax_sentinel();
            ended_by_sentinel_salt = false;
            if (!frame.cmp_sentinel(found)) {
                const std::uint32_t elem_sz = memory.load32(
                    next_elem_size_read, at(arr, offsetof(DatumArrayLayout, element_size)));
                const std::uint32_t next_data = memory.load32(
                    next_data_ptr_read, at(arr, offsetof(DatumArrayLayout, data)));
                const std::uint32_t off = frame.mul_edx(elem_sz, found);
                const std::uint32_t salt = widen16(memory.load16(next_salt_read, off + next_data));
                next_datum = frame.pack_next_datum(salt, found);
                if (next_datum == invalid_datum) {
                    ended_by_sentinel_salt = true;
                }
            }

            const bool cont = frame.assign_next_and_test(next_datum);
            datum = next_datum;
            if (!cont) {
                break;
            }
        }

        frame.finish_loop();
        if (ended_by_sentinel_salt) return Outcome::multi_sentinel_terminated;
        if (visited > 1u) return Outcome::multi_iterated;
        if (!any_updated && ended_by_bound) return Outcome::single_skipped_past_bound;
        return Outcome::single_updated_scan_exhausted;
    }
};

} // namespace halo2::native_effect_lights_update_all
