#pragma once
// Native TU1.5 datum array checked lookup (16D560).
// Pure logic: validates a 32-bit datum handle against a DatumArray header
// (sentinel check, bounds check against first_unallocated, non-zero salt, and
// salt match), returning the element pointer or null.
#include <cstddef>
#include <cstdint>

namespace halo2::native_datum_array_try_get {

inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t datum_salt_shift = 0x10u;

struct DatumArray {
    std::uint8_t reserved0[0x24];
    std::uint32_t element_stride;
    std::uint8_t reserved28[0x10];
    std::uint32_t first_unallocated;
    std::uint8_t reserved3c[0x8];
    std::uint32_t data_ptr;
};
static_assert(offsetof(DatumArray, element_stride) == 0x24u);
static_assert(offsetof(DatumArray, first_unallocated) == 0x38u);
static_assert(offsetof(DatumArray, data_ptr) == 0x44u);

namespace datum_array_try_get {

enum class Access : unsigned {
    first_unallocated_read,
    element_stride_read,
    data_ptr_read,
    entry_salt_read,
};

enum class Outcome : unsigned {
    invalid_datum,
    index_out_of_range,
    slot_free,
    salt_mismatch,
    found,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t handle = frame.prologue_and_get_handle();
    if (frame.is_invalid_handle(handle)) {
        frame.finish();
        return Outcome::invalid_datum;
    }

    const std::uint32_t array = frame.array_ptr();
    const std::uint32_t limit = memory.load32(first_unallocated_read, array + offsetof(DatumArray, first_unallocated));
    const std::uint32_t idx = frame.mask_index(handle);
    if (!frame.is_index_in_bounds(idx, limit)) {
        frame.finish();
        return Outcome::index_out_of_range;
    }

    const std::uint32_t stride = memory.load32(element_stride_read, array + offsetof(DatumArray, element_stride));
    const std::uint32_t off = frame.mul_stride_idx(stride, idx);
    const std::uint32_t data = memory.load32(data_ptr_read, array + offsetof(DatumArray, data_ptr));
    const std::uint32_t entry = frame.add_data_ptr(off, data);
    const std::uint16_t salt = memory.load16(entry_salt_read, entry);
    if (frame.is_zero_salt(salt)) {
        frame.finish();
        return Outcome::slot_free;
    }

    if (!frame.salt_matches(salt, handle)) {
        frame.finish();
        return Outcome::salt_mismatch;
    }

    frame.set_result_entry(entry);
    frame.finish();
    return Outcome::found;
}

} // namespace datum_array_try_get
} // namespace halo2::native_datum_array_try_get
