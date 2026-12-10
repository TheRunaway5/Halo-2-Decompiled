#pragma once
// Native TU1.5 particle swarm collision avoidance raycast steering (2C3730).
// Normalizes the particle's velocity (if nonzero), scales by lookahead distance,
// invokes world collision raycast 0x16C620, and on hit adds the impact surface
// normal to the particle's 3D acceleration accumulator at ESI.
#include <cstddef>
#include <cstdint>

namespace halo2::native_particle_swarm_apply_collision_avoidance {

inline constexpr std::uint32_t kZeroLenThresholdAddr = 0x46a0e8u;
inline constexpr std::uint32_t kStackFrameSize = 0x70u;
inline constexpr std::uint32_t kArgLookaheadOff = 0x74u;
inline constexpr std::uint32_t kHitResultOff = 0x14u;
inline constexpr std::uint32_t kHitNormalOff = 0x3cu;
inline constexpr std::uint32_t kHitMatSlotOff = 0x38u;
inline constexpr std::uint32_t kCollisionFlags = 0x800005u;
inline constexpr std::uint32_t kInvalidDatum = 0xffffffffu;
inline constexpr std::uint32_t kCollisionRaycastTarget = 0x16c620u;
inline constexpr std::uint32_t kStackPopBytes = 4u;

struct SwarmParticle {
    std::byte pad0[0x1c];
    float pos_x;
    float pos_y;
    float pos_z;
    float vel_x;
    float vel_y;
    float vel_z;
};
static_assert(offsetof(SwarmParticle, pos_x) == 0x1cu);
static_assert(offsetof(SwarmParticle, vel_x) == 0x28u);
static_assert(offsetof(SwarmParticle, vel_y) == 0x2cu);
static_assert(offsetof(SwarmParticle, vel_z) == 0x30u);

struct Vec3 {
    float x;
    float y;
    float z;
};
static_assert(offsetof(Vec3, x) == 0x0u);
static_assert(offsetof(Vec3, y) == 0x4u);
static_assert(offsetof(Vec3, z) == 0x8u);

struct particle_swarm_apply_collision_avoidance {
    enum class Access : unsigned {
        vel_x_read,
        local_vx_write,
        vel_y_read,
        vel_z_read,
        local_vz_write,
        local_vz_read,
        local_vy_write,
        local_vy_read,
        local_vx_read,
        zero_thresh_read,
        hit_mat_init_write,
        lsq_spill_write,
        lsq_spill_read,
        rsqrt_spill_write,
        rsqrt_spill_read,
        norm_vy_read,
        norm_vz_read,
        norm_vx_read,
        arg_lookahead_read,
        ray_vec_x_write,
        ray_vec_y_write,
        ray_vec_z_write,
        accel_x_read,
        hit_norm_x_read,
        accel_x_write,
        accel_y_read,
        hit_norm_y_read,
        accel_y_write,
        accel_z_read,
        hit_norm_z_read,
        accel_z_write,
    };

    enum class Outcome : unsigned {
        zero_vel_no_hit,
        zero_vel_hit,
        normalized_no_hit,
        normalized_hit,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        const std::uint32_t accel = abi.esi_val();
        const std::uint32_t vel_ptr = abi.prologue_and_vel_ptr(kStackFrameSize, offsetof(SwarmParticle, vel_x));
        const std::uint32_t sp = abi.esp_val();

        const std::uint32_t vx = memory.load32(Access::vel_x_read, vel_ptr + 0x0u);
        memory.store32(Access::local_vx_write, sp + 0x8u, vx);
        const std::uint32_t vy = memory.load32(Access::vel_y_read, vel_ptr + 0x4u);
        const std::uint32_t vz = memory.load32(Access::vel_z_read, vel_ptr + 0x8u);
        memory.store32(Access::local_vz_write, sp + 0x10u, vz);
        const std::uint32_t lvz = memory.load32(Access::local_vz_read, sp + 0x10u);
        abi.set_xmm2(lvz);
        memory.store32(Access::local_vy_write, sp + 0xcu, vy);
        const std::uint32_t lvy = memory.load32(Access::local_vy_read, sp + 0xcu);
        abi.square_zy(lvy);
        const std::uint32_t lvx = memory.load32(Access::local_vx_read, sp + 0x8u);
        abi.square_x_add(lvx);
        const std::uint32_t thresh = memory.load32(Access::zero_thresh_read, kZeroLenThresholdAddr);
        const bool normalized = abi.ucomiss_and_test_pf(thresh);
        memory.store16(Access::hit_mat_init_write, sp + kHitMatSlotOff, 0xffffu);
        if (normalized) {
            memory.store32(Access::lsq_spill_write, sp + 0x0u, abi.xmm3_bits());
            const std::uint32_t lsq = memory.load32(Access::lsq_spill_read, sp + 0x0u);
            const std::uint32_t inv = abi.compute_rsqrt_into_xmm0(lsq);
            memory.store32(Access::rsqrt_spill_write, sp + 0x4u, inv);
            const std::uint32_t inv_r = memory.load32(Access::rsqrt_spill_read, sp + 0x4u);
            const std::uint32_t nvy = memory.load32(Access::norm_vy_read, sp + 0xcu);
            const std::uint32_t nvz = memory.load32(Access::norm_vz_read, sp + 0x10u);
            const std::uint32_t nvx = memory.load32(Access::norm_vx_read, sp + 0x8u);
            abi.scale_vel_by_inv(inv_r, nvy, nvz, nvx);
        }

        const std::uint32_t lookahead = memory.load32(Access::arg_lookahead_read, sp + kArgLookaheadOff);
        abi.scale_ray_and_push_args(lookahead, kHitResultOff, kInvalidDatum, offsetof(SwarmParticle, pos_x), kCollisionFlags);
        const std::uint32_t sp_pushed = abi.esp_val();
        memory.store32(Access::ray_vec_x_write, sp_pushed + 0x20u, abi.xmm0_bits());
        memory.store32(Access::ray_vec_y_write, sp_pushed + 0x24u, abi.xmm1_bits());
        memory.store32(Access::ray_vec_z_write, sp_pushed + 0x28u, abi.xmm2_bits());

        const bool hit = abi.call_raycast(kCollisionRaycastTarget);
        if (hit) {
            const std::uint32_t sp_post = abi.esp_val();
            const std::uint32_t ax = memory.load32(Access::accel_x_read, accel + offsetof(Vec3, x));
            const std::uint32_t hx = memory.load32(Access::hit_norm_x_read, sp_post + kHitNormalOff + 0x0u);
            memory.store32(Access::accel_x_write, accel + offsetof(Vec3, x), abi.add_scalar(ax, hx));
            const std::uint32_t ay = memory.load32(Access::accel_y_read, accel + offsetof(Vec3, y));
            const std::uint32_t hy = memory.load32(Access::hit_norm_y_read, sp_post + kHitNormalOff + 0x4u);
            memory.store32(Access::accel_y_write, accel + offsetof(Vec3, y), abi.add_scalar(ay, hy));
            const std::uint32_t az = memory.load32(Access::accel_z_read, accel + offsetof(Vec3, z));
            const std::uint32_t hz = memory.load32(Access::hit_norm_z_read, sp_post + kHitNormalOff + 0x8u);
            memory.store32(Access::accel_z_write, accel + offsetof(Vec3, z), abi.add_scalar(az, hz));
        }

        abi.finish(kStackFrameSize, kStackPopBytes);
        if (normalized) {
            return hit ? Outcome::normalized_hit : Outcome::normalized_no_hit;
        }
        return hit ? Outcome::zero_vel_hit : Outcome::zero_vel_no_hit;
    }
};

} // namespace halo2::native_particle_swarm_apply_collision_avoidance
