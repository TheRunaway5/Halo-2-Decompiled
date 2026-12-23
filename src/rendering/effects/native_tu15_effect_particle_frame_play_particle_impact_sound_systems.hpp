#pragma once
// Pure native domain logic for emitting a collision sound from a particle impact (250310).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_play_particle_impact_sound {

inline constexpr std::uint32_t kFrameSize = 0x24u;
inline constexpr std::uint32_t kDefaultForwardPtrAddr = 0x474d08u;
inline constexpr std::uint32_t kDefaultVelocityPtrAddr = 0x474d04u;
inline constexpr std::uint32_t kEncodeNormalTarget = 0x18bbc0u;
inline constexpr std::uint32_t kLocateClusterTarget = 0x11e600u;
inline constexpr std::uint32_t kComputeSpeedTarget = 0x2501c0u;
inline constexpr std::uint32_t kPlaySoundTarget = 0x18c3e0u;

struct ParticleDatum {
    std::uint8_t pad_00[0x1cu];
    std::uint32_t pos_x;
    std::uint32_t pos_y;
    std::uint32_t pos_z;
};
static_assert(offsetof(ParticleDatum, pos_x) == 0x1cu);
static_assert(offsetof(ParticleDatum, pos_y) == 0x20u);
static_assert(offsetof(ParticleDatum, pos_z) == 0x24u);

struct Vec3Bits {
    std::uint32_t x;
    std::uint32_t y;
    std::uint32_t z;
};
static_assert(offsetof(Vec3Bits, x) == 0x0u);
static_assert(offsetof(Vec3Bits, y) == 0x4u);
static_assert(offsetof(Vec3Bits, z) == 0x8u);

struct SoundEmitParams {
    std::uint32_t pos_x;
    std::uint32_t pos_y;
    std::uint32_t pos_z;
    std::uint32_t encoded_normal;
    std::uint32_t vel_x;
    std::uint32_t vel_y;
    std::uint32_t vel_z;
    std::uint32_t location_words[2];
};
static_assert(offsetof(SoundEmitParams, pos_x) == 0x0u);
static_assert(offsetof(SoundEmitParams, pos_y) == 0x4u);
static_assert(offsetof(SoundEmitParams, pos_z) == 0x8u);
static_assert(offsetof(SoundEmitParams, encoded_normal) == 0xcu);
static_assert(offsetof(SoundEmitParams, vel_x) == 0x10u);
static_assert(offsetof(SoundEmitParams, vel_y) == 0x14u);
static_assert(offsetof(SoundEmitParams, vel_z) == 0x18u);
static_assert(offsetof(SoundEmitParams, location_words) == 0x1cu);

namespace effect_particle_frame_play_particle_impact_sound {

enum class Access : unsigned {
    pos_x_r,
    pos_y_r,
    pos_z_r,
    pos_z_w,
    default_forward_r,
    pos_x_w,
    pos_y_w,
    default_vel_ptr_r,
    vel_x_r,
    encoded_normal_w,
    vel_y_r,
    vel_z_r,
    vel_x_w,
    vel_y_w,
    vel_z_w,
    sound_tag_r,
};

enum class Outcome : unsigned {
    played,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t pos_ptr = adapter.enter();
    const std::uint32_t px = memory.load32(Access::pos_x_r, pos_ptr + 0x0u);
    const std::uint32_t py = memory.load32(Access::pos_y_r, pos_ptr + 0x4u);
    const std::uint32_t pz = memory.load32(Access::pos_z_r, pos_ptr + 0x8u);
    memory.store32(Access::pos_z_w, adapter.esp_pre_push() + 0x8u, pz);
    memory.load32(Access::default_forward_r, kDefaultForwardPtrAddr);
    const std::uint32_t params_base = adapter.push_esi_and_params_base();
    memory.store32(Access::pos_x_w, params_base + offsetof(SoundEmitParams, pos_x), px);
    memory.store32(Access::pos_y_w, params_base + offsetof(SoundEmitParams, pos_y), py);
    const std::uint32_t encoded = adapter.call_encode_normal();
    const std::uint32_t vel_ptr = memory.load32(Access::default_vel_ptr_r, kDefaultVelocityPtrAddr);
    const std::uint32_t vx = memory.load32(Access::vel_x_r, vel_ptr + offsetof(Vec3Bits, x));
    const std::uint32_t pbase = adapter.params_base();
    memory.store32(Access::encoded_normal_w, pbase + offsetof(SoundEmitParams, encoded_normal), encoded);
    const std::uint32_t vy = memory.load32(Access::vel_y_r, vel_ptr + offsetof(Vec3Bits, y));
    const std::uint32_t vz = memory.load32(Access::vel_z_r, vel_ptr + offsetof(Vec3Bits, z));
    memory.store32(Access::vel_x_w, pbase + offsetof(SoundEmitParams, vel_x), vx);
    adapter.prepare_locate_cluster(pbase);
    memory.store32(Access::vel_y_w, pbase + offsetof(SoundEmitParams, vel_y), vy);
    memory.store32(Access::vel_z_w, pbase + offsetof(SoundEmitParams, vel_z), vz);
    adapter.call_locate_cluster();
    adapter.call_compute_speed();
    const std::uint32_t tag = memory.load32(Access::sound_tag_r, adapter.sound_tag_addr());
    adapter.call_play_sound(tag);
    adapter.finish();
    return Outcome::played;
}

} // namespace effect_particle_frame_play_particle_impact_sound
} // namespace halo2::native_effect_particle_frame_play_particle_impact_sound
