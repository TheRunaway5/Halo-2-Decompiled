#pragma once
// Native TU1.5 particle swarm cohesion/separation steering force (2C3480).
// Computes separation (inside radius) or cohesion (outside radius) steering
// between a particle and its nearest neighbor, accumulating the resulting
// 3D acceleration vector at EDX.
#include <cstddef>
#include <cstdint>

namespace halo2::native_particle_swarm_apply_cohesion_separation {

inline constexpr std::uint32_t kStrengthEpsilonAddr = 0x46a0ecu;
inline constexpr std::uint32_t kMinRadiusAddr = 0x46a178u;
inline constexpr std::uint32_t kUnitThresholdAddr = 0x46a0d0u;
inline constexpr std::uint32_t kFastSqrtBias = 0x1fc00000u;
inline constexpr std::uint32_t kRadiusStackOff = 0x8u;
inline constexpr std::uint32_t kStrengthStackOff = 0xcu;
inline constexpr std::uint32_t kStackPopBytes = 8u;

struct SwarmParticle {
    std::byte pad0[0x1c];
    float pos_x;
    float pos_y;
    float pos_z;
};
static_assert(offsetof(SwarmParticle, pos_x) == 0x1cu);
static_assert(offsetof(SwarmParticle, pos_y) == 0x20u);
static_assert(offsetof(SwarmParticle, pos_z) == 0x24u);

struct Vec3 {
    float x;
    float y;
    float z;
};
static_assert(offsetof(Vec3, x) == 0x0u);
static_assert(offsetof(Vec3, y) == 0x4u);
static_assert(offsetof(Vec3, z) == 0x8u);

struct particle_swarm_apply_cohesion_separation {
    enum class Access : unsigned {
        strength_arg_check_read,
        strength_eps_read,
        self_pos_y_1_read,
        nbr_pos_y_1_read,
        self_pos_x_1_read,
        nbr_pos_x_1_read,
        self_pos_z_1_read,
        nbr_pos_z_1_read,
        radius_arg_read,
        min_radius_read,
        nbr_pos_y_2_read,
        self_pos_y_2_read,
        nbr_pos_x_2_read,
        self_pos_x_2_read,
        dist_sq_spill_write,
        dist_sq_bits_read,
        approx_dist_write,
        approx_dist_read,
        nbr_pos_z_2_read,
        self_pos_z_2_read,
        norm_sq_write,
        norm_sq_read,
        rsqrt_write,
        rsqrt_read,
        unit_threshold_read,
        strength_repulse_read,
        strength_attract_read,
        accel_x_read,
        accel_y_read,
        accel_z_read,
        accel_x_write,
        accel_y_write,
        accel_z_write,
    };

    enum class Outcome : unsigned {
        strength_below_epsilon,
        coincident_repulsion,
        coincident_attraction,
        normalized_repulsion,
        normalized_attraction,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        const std::uint32_t nbr = abi.eax_val();
        const std::uint32_t self = abi.ecx_val();
        const std::uint32_t accel = abi.edx_val();
        abi.push_ecx();
        const std::uint32_t str_bits = memory.load32(Access::strength_arg_check_read, abi.esp_val() + kStrengthStackOff);
        abi.x87_load_abs(str_bits);
        const std::uint32_t eps_bits = memory.load32(Access::strength_eps_read, kStrengthEpsilonAddr);
        if (abi.x87_is_below_epsilon(eps_bits)) {
            abi.finish(kStackPopBytes);
            return Outcome::strength_below_epsilon;
        }
        const std::uint32_t sy1 = memory.load32(Access::self_pos_y_1_read, self + offsetof(SwarmParticle, pos_y));
        const std::uint32_t ny1 = memory.load32(Access::nbr_pos_y_1_read, nbr + offsetof(SwarmParticle, pos_y));
        abi.sub_y_to_xmm2(sy1, ny1);
        const std::uint32_t sx1 = memory.load32(Access::self_pos_x_1_read, self + offsetof(SwarmParticle, pos_x));
        const std::uint32_t nx1 = memory.load32(Access::nbr_pos_x_1_read, nbr + offsetof(SwarmParticle, pos_x));
        abi.sub_x_to_xmm1(sx1, nx1);
        const std::uint32_t sz1 = memory.load32(Access::self_pos_z_1_read, self + offsetof(SwarmParticle, pos_z));
        const std::uint32_t nz1 = memory.load32(Access::nbr_pos_z_1_read, nbr + offsetof(SwarmParticle, pos_z));
        abi.square_dist_start(sz1, nz1);
        const std::uint32_t rad_bits = memory.load32(Access::radius_arg_read, abi.esp_val() + kRadiusStackOff);
        abi.finish_dist_sq_and_load_radius(rad_bits);
        const std::uint32_t min_rad = memory.load32(Access::min_radius_read, kMinRadiusAddr);
        abi.clamp_radius(min_rad);

        const std::uint32_t ny2 = memory.load32(Access::nbr_pos_y_2_read, nbr + offsetof(SwarmParticle, pos_y));
        const std::uint32_t sy2 = memory.load32(Access::self_pos_y_2_read, self + offsetof(SwarmParticle, pos_y));
        abi.sub_delta_y(ny2, sy2);
        const std::uint32_t nx2 = memory.load32(Access::nbr_pos_x_2_read, nbr + offsetof(SwarmParticle, pos_x));
        const std::uint32_t sx2 = memory.load32(Access::self_pos_x_2_read, self + offsetof(SwarmParticle, pos_x));
        abi.sub_delta_x(nx2, sx2);

        memory.store32(Access::dist_sq_spill_write, abi.esp_val() + kRadiusStackOff, abi.xmm0_bits());
        abi.push_esi();
        const std::uint32_t dsq_bits = memory.load32(Access::dist_sq_bits_read, abi.esp_val() + kStrengthStackOff);
        const std::uint32_t approx = abi.fast_sqrt_bits(dsq_bits, kFastSqrtBias);
        memory.store32(Access::approx_dist_write, abi.esp_val() + kStrengthStackOff, approx);
        const std::uint32_t approx_reload = memory.load32(Access::approx_dist_read, abi.esp_val() + kStrengthStackOff);
        abi.divide_approx_by_radius(approx_reload);

        const std::uint32_t nz2 = memory.load32(Access::nbr_pos_z_2_read, nbr + offsetof(SwarmParticle, pos_z));
        const std::uint32_t sz2 = memory.load32(Access::self_pos_z_2_read, self + offsetof(SwarmParticle, pos_z));
        const bool normalized = abi.compute_delta_norm_and_pop_esi(nz2, sz2);
        if (normalized) {
            memory.store32(Access::norm_sq_write, abi.esp_val() + kRadiusStackOff, abi.xmm0_bits());
            const std::uint32_t nsq = memory.load32(Access::norm_sq_read, abi.esp_val() + kRadiusStackOff);
            const std::uint32_t inv = abi.compute_rsqrt_into_xmm0(nsq);
            memory.store32(Access::rsqrt_write, abi.esp_val(), inv);
            const std::uint32_t inv_reload = memory.load32(Access::rsqrt_read, abi.esp_val());
            abi.scale_delta_by_inv(inv_reload);
        }

        const std::uint32_t unit_bits = memory.load32(Access::unit_threshold_read, kUnitThresholdAddr);
        bool repulsed = false;
        if (abi.is_within_unit_radius(unit_bits)) {
            const std::uint32_t s_bits = memory.load32(Access::strength_repulse_read, abi.esp_val() + kStrengthStackOff);
            abi.apply_repulsion_scale(s_bits);
            repulsed = true;
        } else {
            const std::uint32_t s_bits = memory.load32(Access::strength_attract_read, abi.esp_val() + kStrengthStackOff);
            abi.apply_attraction_scale(s_bits);
        }

        const std::uint32_t ax = memory.load32(Access::accel_x_read, accel + offsetof(Vec3, x));
        const std::uint32_t ay = memory.load32(Access::accel_y_read, accel + offsetof(Vec3, y));
        abi.add_xy_and_scale_z(ax, ay);
        const std::uint32_t az = memory.load32(Access::accel_z_read, accel + offsetof(Vec3, z));
        abi.finish_accel_add(az);
        memory.store32(Access::accel_x_write, accel + offsetof(Vec3, x), abi.xmm2_bits());
        memory.store32(Access::accel_y_write, accel + offsetof(Vec3, y), abi.xmm0_bits());
        memory.store32(Access::accel_z_write, accel + offsetof(Vec3, z), abi.xmm1_bits());
        abi.finish(kStackPopBytes);

        if (normalized) {
            return repulsed ? Outcome::normalized_repulsion : Outcome::normalized_attraction;
        }
        return repulsed ? Outcome::coincident_repulsion : Outcome::coincident_attraction;
    }
};

} // namespace halo2::native_particle_swarm_apply_cohesion_separation
