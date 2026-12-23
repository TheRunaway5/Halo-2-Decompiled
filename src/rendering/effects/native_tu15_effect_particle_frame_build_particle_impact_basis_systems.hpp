#pragma once
// Pure native domain logic for building a particle impact orientation basis (250220).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_build_particle_impact_basis {

inline constexpr std::uint32_t kFrameSize = 0x24u;
inline constexpr std::uint32_t kDefaultUpPtrAddr = 0x474d10u;
inline constexpr std::uint32_t kFallbackDirPtrAddr = 0x474d1cu;
inline constexpr std::uint32_t kBuildBasisFromVectorsTarget = 0x179230u;
inline constexpr std::uint32_t kNormalizeOrFallbackTarget = 0x122b60u;

struct CollisionFrame {
    std::uint8_t pad_00[0xcu];
    std::uint32_t normal_x;
    std::uint8_t pad_10[0x8u];
    std::uint32_t up_x;
};
static_assert(offsetof(CollisionFrame, normal_x) == 0xcu);
static_assert(offsetof(CollisionFrame, up_x) == 0x18u);

struct ParticleDatum {
    std::uint8_t pad_00[0x1cu];
    std::uint32_t pos_x;
    std::uint32_t pos_y;
    std::uint32_t pos_z;
    std::uint32_t vel_x;
    std::uint32_t vel_y;
    std::uint32_t vel_z;
};
static_assert(offsetof(ParticleDatum, pos_x) == 0x1cu);
static_assert(offsetof(ParticleDatum, vel_x) == 0x28u);

namespace effect_particle_frame_build_particle_impact_basis {

enum class Access : unsigned {
    pos_x_r,
    pos_x_w,
    pos_y_r,
    pos_z_r,
    pos_y_w,
    default_up_ptr_r,
    pos_z_w,
    up_x_r,
    up_x_w,
    up_y_r,
    up_z_r,
    up_y_w,
    vel_x_r,
    up_z_w,
    vel_y_r,
    vel_z_r,
    vel_x_w,
    fallback_dir_r,
    vel_z_w,
    vel_y_w,
};

enum class Outcome : unsigned {
    from_collision,
    from_particle,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.enter();
    if (adapter.has_collision_frame()) {
        adapter.call_basis_from_collision();
        adapter.finish_collision();
        return Outcome::from_collision;
    }
    const std::uint32_t sp = adapter.frame_sp();
    const std::uint32_t pos_ptr = adapter.select_particle_pos();
    const std::uint32_t px = memory.load32(Access::pos_x_r, pos_ptr + 0x0u);
    memory.store32(Access::pos_x_w, sp + 0x18u, px);
    const std::uint32_t py = memory.load32(Access::pos_y_r, pos_ptr + 0x4u);
    const std::uint32_t pz = memory.load32(Access::pos_z_r, pos_ptr + 0x8u);
    memory.store32(Access::pos_y_w, sp + 0x1cu, py);
    const std::uint32_t up_ptr = memory.load32(Access::default_up_ptr_r, kDefaultUpPtrAddr);
    memory.store32(Access::pos_z_w, sp + 0x20u, pz);
    const std::uint32_t ux = memory.load32(Access::up_x_r, up_ptr + 0x0u);
    memory.store32(Access::up_x_w, sp + 0xcu, ux);
    const std::uint32_t uy = memory.load32(Access::up_y_r, up_ptr + 0x4u);
    const std::uint32_t uz = memory.load32(Access::up_z_r, up_ptr + 0x8u);
    const std::uint32_t vel_ptr = adapter.advance_particle_to_vel();
    memory.store32(Access::up_y_w, sp + 0x10u, uy);
    const std::uint32_t vx = memory.load32(Access::vel_x_r, vel_ptr + 0x0u);
    memory.store32(Access::up_z_w, sp + 0x14u, uz);
    const std::uint32_t vy = memory.load32(Access::vel_y_r, vel_ptr + 0x4u);
    const std::uint32_t vz = memory.load32(Access::vel_z_r, vel_ptr + 0x8u);
    memory.store32(Access::vel_x_w, sp + 0x0u, vx);
    memory.load32(Access::fallback_dir_r, kFallbackDirPtrAddr);
    memory.store32(Access::vel_z_w, sp + 0x8u, vz);
    adapter.set_eax_local_vel(sp);
    memory.store32(Access::vel_y_w, sp + 0x4u, vy);
    adapter.call_normalize_and_basis();
    adapter.finish_particle();
    return Outcome::from_particle;
}

} // namespace effect_particle_frame_build_particle_impact_basis
} // namespace halo2::native_effect_particle_frame_build_particle_impact_basis
