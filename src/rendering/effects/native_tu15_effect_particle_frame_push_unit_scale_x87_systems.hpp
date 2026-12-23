#pragma once
// Pure native domain logic for particle frame unit scale x87 load (22B780).
#include <cstdint>

namespace halo2::native_effect_particle_frame_push_unit_scale_x87 {

inline constexpr std::uint32_t kOneFloatAddr = 0x46a0d0u;

namespace effect_particle_frame_push_unit_scale_x87 {

enum class Access : unsigned {
    one_const_r,
};

enum class Outcome : unsigned {
    pushed,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t v = memory.load32(Access::one_const_r, kOneFloatAddr);
    adapter.push_and_finish(v);
    return Outcome::pushed;
}

} // namespace effect_particle_frame_push_unit_scale_x87
} // namespace halo2::native_effect_particle_frame_push_unit_scale_x87
