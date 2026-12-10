#pragma once
// Native TU1.5 object name lookup, entered at BD790
// (source_object_name_lookup_tu15_generated.cpp): validates a signed 16-bit
// object name index in AX against [0, 0x280), reads the global object name
// handle table at 0x4EABA0, and returns the handle in EAX (or -1 if invalid).
//
//   object_name_lookup::lookup   BD790(AX = name_index) -> EAX
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstdint>

namespace halo2::native_object_name_lookup {
using native_object_update::widen16;

inline constexpr std::uint32_t max_object_names = 0x280u;
inline constexpr std::uint32_t object_names_table_global = 0x4eaba0u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;

namespace object_name_lookup {
enum class Access {
    table_ptr,
    entry_handle,
};

enum class Outcome {
    negative_index,
    out_of_range,
    found,
};

template<class Memory, class Frame>
Outcome lookup(Memory &memory, Frame &frame, std::uint16_t raw_index) {
    using enum Access;
    if (!frame.test_non_negative(raw_index)) {
        frame.set_invalid();
        return Outcome::negative_index;
    }
    if (!frame.test_in_range(raw_index)) {
        frame.set_invalid();
        return Outcome::out_of_range;
    }
    const std::uint32_t table = memory.load32(table_ptr, object_names_table_global);
    const std::uint32_t index = widen16(raw_index);
    frame.set_widened_index(index);
    (void)memory.load32(entry_handle, table + index * 4u);
    return Outcome::found;
}
} // namespace object_name_lookup
} // namespace halo2::native_object_name_lookup
