#pragma once
// Pure native domain logic for computing clamped normalized particle speed (2501C0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_compute_particle_speed_clamped {

inline constexpr std::uint32_t kSpeedOffsetFloatAddr = 0x46a0ccu;
inline constexpr std::uint32_t kEpsilonFloatAddr = 0x46a0e8u;
inline constexpr std::uint32_t kOneFloatAddr = 0x46a0d0u;

struct ParticleDatum {
    std::uint8_t pad_00[0x28u];
    std::uint32_t vel_x;
    std::uint32_t vel_y;
    std::uint32_t vel_z;
};
static_assert(offsetof(ParticleDatum, vel_x) == 0x28u);
static_assert(offsetof(ParticleDatum, vel_y) == 0x2cu);
static_assert(offsetof(ParticleDatum, vel_z) == 0x30u);

namespace effect_particle_frame_compute_particle_speed_clamped {

enum class Access : unsigned {
    vel_z_r,
    vel_y_r,
    vel_x_r,
    speed_offset_r,
    spilled_speed_w,
    epsilon_r,
    spilled_speed_r,
    one_r,
};

enum class Outcome : unsigned {
    below_floor,
    in_range,
    clamped_high,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t scratch_addr = adapter.enter();
    const std::uint32_t particle = adapter.particle_ptr();
    const std::uint32_t vz = memory.load32(Access::vel_z_r, particle + offsetof(ParticleDatum, vel_z));
    adapter.fp_push_vel_z(vz);
    const std::uint32_t vy = memory.load32(Access::vel_y_r, particle + offsetof(ParticleDatum, vel_y));
    adapter.fp_push_vel_y(vy);
    const std::uint32_t vx = memory.load32(Access::vel_x_r, particle + offsetof(ParticleDatum, vel_x));
    adapter.fp_push_vel_x_and_length(vx);
    const std::uint32_t offset_bits = memory.load32(Access::speed_offset_r, kSpeedOffsetFloatAddr);
    const std::uint32_t spilled = adapter.fp_subtract_and_spill(offset_bits);
    memory.store32(Access::spilled_speed_w, scratch_addr, spilled);
    const std::uint32_t eps_bits = memory.load32(Access::epsilon_r, kEpsilonFloatAddr);
    if (adapter.fp_is_below_floor(eps_bits)) {
        adapter.finish_zero();
        return Outcome::below_floor;
    }
    const std::uint32_t val_bits = memory.load32(Access::spilled_speed_r, scratch_addr);
    const std::uint32_t one_bits = memory.load32(Access::one_r, kOneFloatAddr);
    if (adapter.clamp_to_one(val_bits, one_bits)) {
        adapter.finish_clamped();
        return Outcome::clamped_high;
    }
    adapter.finish_clamped();
    return Outcome::in_range;
}

} // namespace effect_particle_frame_compute_particle_speed_clamped
} // namespace halo2::native_effect_particle_frame_compute_particle_speed_clamped
