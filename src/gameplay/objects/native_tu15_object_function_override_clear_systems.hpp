#pragma once
// Native TU1.5 object function override clear (10FD50).
// Pure logic: invalidates every override table slot matching (object_handle,
// function_name).
#include <cstdint>

namespace halo2::native_object_function_override_clear {

inline constexpr std::uint32_t object_function_globals_global = 0x51daf4u;
inline constexpr std::uint32_t override_slot_count = 0x20u;
inline constexpr std::uint32_t entry_stride = 0x14u;
inline constexpr std::uint32_t handle_table_offset = 0x280u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;

namespace object_function_override_clear {

enum class Access : unsigned {
    globals_ptr_read,
    slot_handle_read,
    slot_func_name_read,
    slot_handle_clear_write,
};

enum class Outcome : unsigned {
    invalid_object_handle,
    zero_function_name,
    invalid_function_name,
    cleared_none,
    cleared_some,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    if (frame.is_invalid_object_handle()) {
        frame.finish();
        return Outcome::invalid_object_handle;
    }
    if (frame.is_zero_func_name()) {
        frame.finish();
        return Outcome::zero_function_name;
    }
    if (frame.is_invalid_func_name()) {
        frame.finish();
        return Outcome::invalid_function_name;
    }

    const std::uint32_t globals = memory.load32(globals_ptr_read, object_function_globals_global);
    std::uint32_t handle_ptr = globals + handle_table_offset;
    std::uint32_t entry_ptr = globals;
    std::uint32_t remaining = override_slot_count;
    frame.init_scan(handle_ptr, remaining);

    bool cleared = false;
    while (true) {
        const std::uint32_t slot_handle = memory.load32(slot_handle_read, handle_ptr);
        if (frame.handle_matches(slot_handle)) {
            const std::uint32_t slot_name = memory.load32(slot_func_name_read, entry_ptr);
            if (frame.name_matches(slot_name)) {
                memory.store32(slot_handle_clear_write, handle_ptr, invalid_handle);
                cleared = true;
            }
        }
        if (!frame.advance_scan(handle_ptr, entry_ptr, remaining)) break;
    }

    frame.finish();
    return cleared ? Outcome::cleared_some : Outcome::cleared_none;
}

} // namespace object_function_override_clear
} // namespace halo2::native_object_function_override_clear
