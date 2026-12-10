#pragma once
// Native TU1.5 datum array activation and clear (16D210).
// Pure logic: marks the datum array's valid flag byte (+0x29) to 1 and invokes
// the datum array reset/clear routine (16D220).
#include <cstddef>
#include <cstdint>

namespace halo2::native_datum_array_mark_valid_and_clear {

inline constexpr std::uint8_t valid_flag_value = 1u;

struct DatumArrayHeader {
    std::uint8_t reserved[0x29];
    std::uint8_t valid;
};
static_assert(offsetof(DatumArrayHeader, valid) == 0x29u);

namespace datum_array_mark_valid_and_clear {

enum class Access : unsigned {
    valid_flag_write,
};

enum class Outcome : unsigned {
    activated,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t array = frame.push_esi_and_set_array();
    memory.store8(valid_flag_write, array + offsetof(DatumArrayHeader, valid), valid_flag_value);
    frame.call_clear_array();
    frame.finish();
    return Outcome::activated;
}

} // namespace datum_array_mark_valid_and_clear
} // namespace halo2::native_datum_array_mark_valid_and_clear
