#pragma once
// Native TU1.5 conveyor static initializer C (383460).
// Pure logic: constructs the base static response instance at 0x48D1B0 via
// 0x326100 and registers its atexit destructor (0x383BF0) via CRT atexit (0x32B0B4).
#include <cstddef>
#include <cstdint>

namespace halo2::native_conveyor_static_init_c {

inline constexpr std::uint32_t instance_global = 0x48d1b0u;
inline constexpr std::uint32_t base_ctor_target = 0x326100u;
inline constexpr std::uint32_t dtor_callback_target = 0x383bf0u;
inline constexpr std::uint32_t crt_atexit_target = 0x32b0b4u;

namespace conveyor_static_init_c {

enum class Access : unsigned {
    none,
};

enum class Outcome : unsigned {
    initialized,
};

template<class Memory, class Frame>
Outcome run(Memory &, Frame &frame) {
    frame.construct_static_instance(instance_global, base_ctor_target);
    frame.register_atexit(dtor_callback_target, crt_atexit_target);
    frame.finish();
    return Outcome::initialized;
}

} // namespace conveyor_static_init_c
} // namespace halo2::native_conveyor_static_init_c
