#pragma once
// Native TU1.5 Havok vehicle auxiliary static initializer (383130).
// Pure logic: constructs the global singleton at 0x48CDC4 via 30BAE0 and
// registers its atexit destructor (0x383B30) through 0x32B0B4.
#include <cstdint>

namespace halo2::native_havok_aux_static_init {

inline constexpr std::uint32_t singleton_global_addr = 0x48cdc4u;
inline constexpr std::uint32_t dtor_thunk_addr = 0x383b30u;
inline constexpr std::uint32_t atexit_target = 0x32b0b4u;

namespace havok_aux_static_init {

enum class Outcome : unsigned {
    initialized,
};

template<class Frame>
Outcome run(Frame &frame) {
    frame.call_ctor(singleton_global_addr);
    frame.call_atexit(dtor_thunk_addr, atexit_target);
    frame.finish();
    return Outcome::initialized;
}

} // namespace havok_aux_static_init
} // namespace halo2::native_havok_aux_static_init
