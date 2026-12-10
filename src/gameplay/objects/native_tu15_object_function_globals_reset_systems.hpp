#pragma once
// Native TU1.5 object function globals reset for map (10FA90).
// Pure logic: invalidates all 32 override object-handle slots and marks the
// object function override table active.
#include <cstddef>
#include <cstdint>

namespace halo2::native_object_function_globals_reset {

inline constexpr std::uint32_t object_function_globals_global = 0x51daf4u;
inline constexpr std::uint32_t override_slot_count = 32u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint8_t active_flag_value = 1u;

struct ObjectFunctionGlobals {
    std::uint8_t entries[0x280];
    std::uint32_t object_handles[32u];
    std::uint8_t active;
};
static_assert(offsetof(ObjectFunctionGlobals, object_handles) == 0x280u);
static_assert(offsetof(ObjectFunctionGlobals, active) == 0x300u);

namespace object_function_globals_reset {

enum class Access : unsigned {
    globals_ptr_read,
    slot_handle_write,
    active_flag_write,
};

enum class Outcome : unsigned {
    reset_complete,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    const std::uint32_t globals = memory.load32(Access::globals_ptr_read, object_function_globals_global);
    const std::uint32_t sentinel = frame.set_invalid_sentinel();
    for (std::uint32_t i = 0u; i < override_slot_count; ++i) {
        frame.set_slot_index(i);
        memory.store32(Access::slot_handle_write,
                       globals + std::uint32_t(offsetof(ObjectFunctionGlobals, object_handles)) + i * 4u,
                       sentinel);
    }
    memory.store8(Access::active_flag_write,
                  globals + std::uint32_t(offsetof(ObjectFunctionGlobals, active)),
                  active_flag_value);
    frame.finish();
    return Outcome::reset_complete;
}

} // namespace object_function_globals_reset
} // namespace halo2::native_object_function_globals_reset
