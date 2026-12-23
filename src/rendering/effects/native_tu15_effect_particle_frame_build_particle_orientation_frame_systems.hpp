#pragma once
// Pure native domain logic for populating a particle collision orientation frame (2C4110).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_build_particle_orientation_frame {

inline constexpr std::uint32_t kFrameSize = 0xcu;
inline constexpr std::uint32_t kFallbackDirPtrAddr = 0x474d1cu;
inline constexpr std::uint32_t kNormalizeOrFallbackTarget = 0x122b60u;

struct Vec3Bits {
    std::uint32_t x;
    std::uint32_t y;
    std::uint32_t z;
};
static_assert(offsetof(Vec3Bits, x) == 0x0u);
static_assert(offsetof(Vec3Bits, y) == 0x4u);
static_assert(offsetof(Vec3Bits, z) == 0x8u);

struct ParticleOrientationFrame {
    Vec3Bits position;
    Vec3Bits normal;
    Vec3Bits velocity;
    std::uint16_t material_index;
};
static_assert(offsetof(ParticleOrientationFrame, position) == 0x0u);
static_assert(offsetof(ParticleOrientationFrame, normal) == 0xcu);
static_assert(offsetof(ParticleOrientationFrame, velocity) == 0x18u);
static_assert(offsetof(ParticleOrientationFrame, material_index) == 0x24u);

namespace effect_particle_frame_build_particle_orientation_frame {

enum class Access : unsigned {
    norm_y_r,
    norm_x_r,
    norm_z_r,
    local_norm_x_w,
    fallback_dir_r,
    local_norm_z_w,
    local_norm_y_w,
    material_arg_r,
    out_material_w,
    pos_x_r,
    out_pos_x_w,
    pos_y_r,
    out_pos_y_w,
    pos_z_r,
    out_pos_z_w,
    local_norm_x_r,
    local_norm_y_r,
    out_norm_x_w,
    local_norm_z_r,
    out_norm_y_w,
    out_norm_z_w,
    vel_x_r,
    out_vel_x_w,
    vel_y_r,
    out_vel_y_w,
    vel_z_r,
    out_vel_z_w,
};

enum class Outcome : unsigned {
    built,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.enter_frame();
    const std::uint32_t norm_ptr = adapter.normal_ptr();
    const std::uint32_t ny = memory.load32(Access::norm_y_r, norm_ptr + offsetof(Vec3Bits, y));
    adapter.save_esi_and_frame_ptr();
    const std::uint32_t nx = memory.load32(Access::norm_x_r, norm_ptr + offsetof(Vec3Bits, x));
    const std::uint32_t nz = memory.load32(Access::norm_z_r, norm_ptr + offsetof(Vec3Bits, z));
    const std::uint32_t local_norm = adapter.local_norm_ptr();
    memory.store32(Access::local_norm_x_w, local_norm + offsetof(Vec3Bits, x), nx);
    memory.load32(Access::fallback_dir_r, kFallbackDirPtrAddr);
    memory.store32(Access::local_norm_z_w, local_norm + offsetof(Vec3Bits, z), nz);
    adapter.set_eax_local_norm(local_norm);
    memory.store32(Access::local_norm_y_w, local_norm + offsetof(Vec3Bits, y), ny);
    adapter.call_normalize();

    const std::uint16_t mat = memory.load16(Access::material_arg_r, adapter.material_arg_addr());
    const std::uint32_t out = adapter.out_frame_ptr();
    memory.store16(Access::out_material_w, out + offsetof(ParticleOrientationFrame, material_index), mat);

    const std::uint32_t pos_ptr = adapter.pos_ptr();
    const std::uint32_t px = memory.load32(Access::pos_x_r, pos_ptr + offsetof(Vec3Bits, x));
    adapter.set_edx_out(out);
    memory.store32(Access::out_pos_x_w, out + offsetof(ParticleOrientationFrame, position) + 0x0u, px);
    const std::uint32_t py = memory.load32(Access::pos_y_r, pos_ptr + offsetof(Vec3Bits, y));
    memory.store32(Access::out_pos_y_w, out + offsetof(ParticleOrientationFrame, position) + 0x4u, py);
    const std::uint32_t pz = memory.load32(Access::pos_z_r, pos_ptr + offsetof(Vec3Bits, z));
    memory.store32(Access::out_pos_z_w, out + offsetof(ParticleOrientationFrame, position) + 0x8u, pz);

    const std::uint32_t lnorm = adapter.local_norm_ptr();
    const std::uint32_t lnx = memory.load32(Access::local_norm_x_r, lnorm + 0x0u);
    const std::uint32_t lny = memory.load32(Access::local_norm_y_r, lnorm + 0x4u);
    const std::uint32_t out_norm = adapter.select_out_normal(out);
    memory.store32(Access::out_norm_x_w, out_norm + 0x0u, lnx);
    const std::uint32_t lnz = memory.load32(Access::local_norm_z_r, lnorm + 0x8u);
    memory.store32(Access::out_norm_y_w, out_norm + 0x4u, lny);
    memory.store32(Access::out_norm_z_w, out_norm + 0x8u, lnz);

    const std::uint32_t vel_ptr = adapter.vel_ptr();
    const std::uint32_t vx = memory.load32(Access::vel_x_r, vel_ptr + 0x0u);
    const std::uint32_t out_vel = adapter.advance_to_out_velocity();
    memory.store32(Access::out_vel_x_w, out_vel + 0x0u, vx);
    const std::uint32_t vy = memory.load32(Access::vel_y_r, vel_ptr + 0x4u);
    memory.store32(Access::out_vel_y_w, out_vel + 0x4u, vy);
    const std::uint32_t vz = memory.load32(Access::vel_z_r, vel_ptr + 0x8u);
    memory.store32(Access::out_vel_z_w, out_vel + 0x8u, vz);

    adapter.finish();
    return Outcome::built;
}

} // namespace effect_particle_frame_build_particle_orientation_frame
} // namespace halo2::native_effect_particle_frame_build_particle_orientation_frame
