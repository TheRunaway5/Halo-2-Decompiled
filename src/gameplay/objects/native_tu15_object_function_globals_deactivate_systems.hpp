#pragma once
// Native TU1.5 object function globals deactivate (10FB60).
// Pure logic: clears the active flag on the object function override globals.
#include <cstddef>
#include <cstdint>

namespace halo2::native_object_function_globals_deactivate {

inline constexpr std::uint32_t object_function_globals_global = 0x51daf4u;
inline constexpr std::uint8_t inactive_flag_value = 0u;

struct ObjectFunctionGlobals {
    std::uint8_t reserved[0x300];
    std::uint8_t active;
};
static_assert(offsetof(ObjectFunctionGlobals, active) == 0x300u);

namespace object_function_globals_deactivate {

enum class Access : unsigned {
    globals_ptr_read,
    active_flag_clear_write,
};

enum class Outcome : unsigned {
    deactivated,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    const std::uint32_t globals = memory.load32(Access::globals_ptr_read, object_function_globals_global);
    memory.store8(Access::active_flag_clear_write,
                  globals + std::uint32_t(offsetof(ObjectFunctionGlobals, active)),
                  inactive_flag_value);
    frame.finish();
    return Outcome::deactivated;
}

} // namespace object_function_globals_deactivate
} // namespace halo2::native_object_function_globals_deactivate
