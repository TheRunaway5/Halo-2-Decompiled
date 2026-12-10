#pragma once
// Native TU1.5 unit lipsync weight scale static initializer (380DD0).
// Pure logic: copies the float constant at 0x46A49C into global 0x5564D8.
#include <cstdint>

namespace halo2::native_unit_lipsync_weight_scale_init {

inline constexpr std::uint32_t scale_constant_global = 0x46a49cu;
inline constexpr std::uint32_t scale_target_global = 0x5564d8u;

namespace unit_lipsync_weight_scale_init {

enum class Access : unsigned {
    constant_read,
    target_write,
};

enum class Outcome : unsigned {
    initialized,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t bits = memory.load32(constant_read, scale_constant_global);
    const std::uint32_t out_bits = frame.load_scalar_xmm0(bits);
    memory.store32(target_write, scale_target_global, out_bits);
    frame.finish();
    return Outcome::initialized;
}

} // namespace unit_lipsync_weight_scale_init
} // namespace halo2::native_unit_lipsync_weight_scale_init
