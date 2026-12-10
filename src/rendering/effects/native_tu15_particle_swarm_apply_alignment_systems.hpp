#pragma once
// Native TU1.5 particle swarm velocity alignment steering (2C35E0).
// Normalizes both the current particle's and nearest neighbor's velocity vectors
// (when their squared lengths differ from 0x46A0E8), computes the weighted
// alignment steering delta, and adds it to the 3D acceleration vector at ECX.
#include <cstddef>
#include <cstdint>

namespace halo2::native_particle_swarm_apply_alignment {

inline constexpr std::uint32_t kZeroLenThresholdAddr = 0x46a0e8u;
inline constexpr std::uint32_t kStackFrameSize = 0x1cu;
inline constexpr std::uint32_t kArgNeighborOff = 0x20u;
inline constexpr std::uint32_t kArgWeightOff = 0x24u;
inline constexpr std::uint32_t kStackPopBytes = 8u;

struct SwarmParticle {
    std::byte pad0[0x28];
    float vel_x;
    float vel_y;
    float vel_z;
};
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

struct particle_swarm_apply_alignment {
    enum class Access : unsigned {
        self_vel_x_read,
        local_self_x_write,
        self_vel_y_read,
        self_vel_z_read,
        local_self_x_read,
        local_self_y_write,
        arg_neighbor_read,
        local_self_y_read,
        local_self_z_write,
        local_self_z_read,
        nbr_vel_x_read,
        local_nbr_x_write,
        nbr_vel_y_read,
        nbr_vel_z_read,
        self_thresh_read,
        local_nbr_y_write,
        local_nbr_z_write,
        self_lsq_write,
        self_lsq_read,
        self_rsqrt_write,
        self_rsqrt_read,
        local_nbr_z_read,
        local_nbr_y_read,
        local_nbr_x_read,
        nbr_thresh_read,
        nbr_lsq_write,
        nbr_lsq_read,
        nbr_rsqrt_write,
        nbr_rsqrt_read,
        arg_weight_read,
        accel_x_read,
        accel_x_write,
        accel_y_read,
        accel_y_write,
        accel_z_read,
        accel_z_write,
    };

    enum class Outcome : unsigned {
        neither_normalized,
        self_only_normalized,
        neighbor_only_normalized,
        both_normalized,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        const std::uint32_t accel = abi.ecx_val();
        const std::uint32_t self_vel = abi.prologue_and_self_vel(kStackFrameSize, offsetof(SwarmParticle, vel_x));
        const std::uint32_t sp = abi.esp_val();

        const std::uint32_t svx = memory.load32(Access::self_vel_x_read, self_vel + 0x0u);
        memory.store32(Access::local_self_x_write, sp + 0x4u, svx);
        const std::uint32_t svy = memory.load32(Access::self_vel_y_read, self_vel + 0x4u);
        const std::uint32_t svz = memory.load32(Access::self_vel_z_read, self_vel + 0x8u);
        const std::uint32_t lx = memory.load32(Access::local_self_x_read, sp + 0x4u);
        abi.set_xmm4(lx);
        memory.store32(Access::local_self_y_write, sp + 0x8u, svy);
        const std::uint32_t nbr = memory.load32(Access::arg_neighbor_read, sp + kArgNeighborOff);
        const std::uint32_t ly = memory.load32(Access::local_self_y_read, sp + 0x8u);
        abi.set_xmm5(ly);
        memory.store32(Access::local_self_z_write, sp + 0xcu, svz);
        const std::uint32_t lz = memory.load32(Access::local_self_z_read, sp + 0xcu);
        const std::uint32_t nbr_vel = abi.set_xmm6_and_nbr_vel(lz, nbr, offsetof(SwarmParticle, vel_x));

        const std::uint32_t nvx = memory.load32(Access::nbr_vel_x_read, nbr_vel + 0x0u);
        abi.self_square_xz();
        memory.store32(Access::local_nbr_x_write, sp + 0x10u, nvx);
        const std::uint32_t nvy = memory.load32(Access::nbr_vel_y_read, nbr_vel + 0x4u);
        const std::uint32_t nvz = memory.load32(Access::nbr_vel_z_read, nbr_vel + 0x8u);
        abi.self_square_y_add();
        const std::uint32_t thresh1 = memory.load32(Access::self_thresh_read, kZeroLenThresholdAddr);
        abi.self_ucomiss(thresh1);
        memory.store32(Access::local_nbr_y_write, sp + 0x14u, nvy);
        const bool norm_self = abi.lahf_test_pf();
        memory.store32(Access::local_nbr_z_write, sp + 0x18u, nvz);
        if (norm_self) {
            memory.store32(Access::self_lsq_write, sp + kArgNeighborOff, abi.xmm0_bits());
            const std::uint32_t lsq = memory.load32(Access::self_lsq_read, sp + kArgNeighborOff);
            const std::uint32_t inv = abi.compute_rsqrt_into_xmm0(lsq);
            memory.store32(Access::self_rsqrt_write, sp + 0x0u, inv);
            const std::uint32_t inv_r = memory.load32(Access::self_rsqrt_read, sp + 0x0u);
            abi.scale_self_vel(inv_r);
        }

        const std::uint32_t lnz = memory.load32(Access::local_nbr_z_read, sp + 0x18u);
        const std::uint32_t lny = memory.load32(Access::local_nbr_y_read, sp + 0x14u);
        abi.nbr_square_zy(lnz, lny);
        const std::uint32_t lnx = memory.load32(Access::local_nbr_x_read, sp + 0x10u);
        abi.nbr_square_x_add(lnx);
        const std::uint32_t thresh2 = memory.load32(Access::nbr_thresh_read, kZeroLenThresholdAddr);
        const bool norm_nbr = abi.nbr_ucomiss_and_test_pf(thresh2);
        if (norm_nbr) {
            memory.store32(Access::nbr_lsq_write, sp + kArgNeighborOff, abi.xmm0_bits());
            const std::uint32_t lsq = memory.load32(Access::nbr_lsq_read, sp + kArgNeighborOff);
            const std::uint32_t inv = abi.compute_rsqrt_into_xmm0(lsq);
            memory.store32(Access::nbr_rsqrt_write, sp + 0x0u, inv);
            const std::uint32_t inv_r = memory.load32(Access::nbr_rsqrt_read, sp + 0x0u);
            abi.scale_nbr_vel(inv_r);
        }

        const std::uint32_t weight = memory.load32(Access::arg_weight_read, sp + kArgWeightOff);
        abi.compute_weighted_delta(weight);
        const std::uint32_t ax = memory.load32(Access::accel_x_read, accel + offsetof(Vec3, x));
        memory.store32(Access::accel_x_write, accel + offsetof(Vec3, x), abi.add_delta_x(ax));
        const std::uint32_t ay = memory.load32(Access::accel_y_read, accel + offsetof(Vec3, y));
        memory.store32(Access::accel_y_write, accel + offsetof(Vec3, y), abi.add_delta_y(ay));
        const std::uint32_t az = memory.load32(Access::accel_z_read, accel + offsetof(Vec3, z));
        memory.store32(Access::accel_z_write, accel + offsetof(Vec3, z), abi.add_delta_z(az));

        abi.finish(kStackFrameSize, kStackPopBytes);
        if (norm_self && norm_nbr) return Outcome::both_normalized;
        if (norm_self) return Outcome::self_only_normalized;
        if (norm_nbr) return Outcome::neighbor_only_normalized;
        return Outcome::neither_normalized;
    }
};

} // namespace halo2::native_particle_swarm_apply_alignment
