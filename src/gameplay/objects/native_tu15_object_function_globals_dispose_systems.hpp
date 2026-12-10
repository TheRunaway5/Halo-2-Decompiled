#pragma once
// Native TU1.5 object function globals dispose (10FA80).
// Pure logic: clears the global object-function-overrides pointer on disposal.
#include <cstdint>

namespace halo2::native_object_function_globals_dispose {

inline constexpr std::uint32_t object_function_globals_global = 0x51daf4u;

namespace object_function_globals_dispose {

enum class Access : unsigned {
    globals_ptr_clear_write,
};

enum class Outcome : unsigned {
    disposed,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    memory.store32(Access::globals_ptr_clear_write, object_function_globals_global, 0u);
    frame.finish();
    return Outcome::disposed;
}

} // namespace object_function_globals_dispose
} // namespace halo2::native_object_function_globals_dispose
