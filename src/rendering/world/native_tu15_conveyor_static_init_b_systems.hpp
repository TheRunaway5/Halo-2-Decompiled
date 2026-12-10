#pragma once
// Native TU1.5 conveyor static initializer B (383440).
// Pure logic: constructs the static conveyor surface response instance at 0x48D0A0
// via 31F720 and registers its atexit destructor (0x383C00) via CRT atexit (0x32B0B4).
#include <cstddef>
#include <cstdint>

namespace halo2::native_conveyor_static_init_b {

inline constexpr std::uint32_t instance_global = 0x48d0a0u;
inline constexpr std::uint32_t dtor_callback_target = 0x383c00u;
inline constexpr std::uint32_t crt_atexit_target = 0x32b0b4u;

namespace conveyor_static_init_b {

enum class Access : unsigned {
    none,
};

enum class Outcome : unsigned {
    initialized,
};

template<class Memory, class Frame>
Outcome run(Memory &, Frame &frame) {
    frame.construct_static_instance(instance_global);
    frame.register_atexit(dtor_callback_target, crt_atexit_target);
    frame.finish();
    return Outcome::initialized;
}

} // namespace conveyor_static_init_b
} // namespace halo2::native_conveyor_static_init_b
