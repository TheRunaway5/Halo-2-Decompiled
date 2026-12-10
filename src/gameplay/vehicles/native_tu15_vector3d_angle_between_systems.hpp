#pragma once
// Native TU1.5 3D vector unsigned angle computation (11F7E0).
// Pure logic: computes the angle in radians between two 3D vectors (ECX, EDX)
// using the half-angle identity 0.5 * acos(clamp(2*dot^2/(|a|^2*|b|^2) - 1, -1, 1)),
// returning 0 when |a|^2*|b|^2 == 0 or NaN, and (pi - half_angle) when dot < 0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_vector3d_angle_between {

inline constexpr std::uint32_t float_one_global = 0x46a0d0u;
inline constexpr std::uint32_t float_two_global = 0x46a11cu;
inline constexpr std::uint32_t float_neg_one_global = 0x46a0dcu;
inline constexpr std::uint32_t float_half_global = 0x46a0ccu;
inline constexpr std::uint32_t float_pi_global = 0x556554u;
inline constexpr std::uint32_t stack_frame_bytes = 0x8u;
inline constexpr std::uint32_t crt_acos_target = 0x32ccd8u;

struct Vec3 {
    std::uint32_t x;
    std::uint32_t y;
    std::uint32_t z;
};
static_assert(offsetof(Vec3, x) == 0x0u);
static_assert(offsetof(Vec3, y) == 0x4u);
static_assert(offsetof(Vec3, z) == 0x8u);

namespace vector3d_angle_between {

enum class Access : unsigned {
    v2_y_norm_read,
    v2_z_norm_read,
    v1_x_norm_read,
    v1_y_norm_read,
    v1_z_norm_read,
    v2_x_norm_read,
    local_angle_zero_write,
    v2_z_dot_read,
    v1_z_dot_read,
    v2_y_dot_read,
    v1_y_dot_read,
    v2_x_dot_read,
    v1_x_dot_read,
    const_one_read,
    const_two_read,
    local_dot_write,
    const_neg_one_read,
    local_cos_clamp_neg_write,
    local_cos_clamp_pos_write,
    local_cos_write,
    local_cos_fld_read,
    local_dot_sign_read,
    const_half_read,
    local_half_angle_write,
    const_pi_read,
    local_half_angle_sub_read,
    local_angle_ret_read,
};

enum class Outcome : unsigned {
    zero_or_nan_norm,
    clamped_low_acute,
    clamped_high_acute,
    clamped_high_obtuse,
    in_range_acute,
    in_range_obtuse,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.reserve_stack();
    const std::uint32_t v1 = frame.v1_ptr();
    const std::uint32_t v2 = frame.v2_ptr();

    const std::uint32_t v2y = memory.load32(v2_y_norm_read, v2 + offsetof(Vec3, y));
    const std::uint32_t v2z = memory.load32(v2_z_norm_read, v2 + offsetof(Vec3, z));
    const std::uint32_t v1x = memory.load32(v1_x_norm_read, v1 + offsetof(Vec3, x));
    const std::uint32_t v1y = memory.load32(v1_y_norm_read, v1 + offsetof(Vec3, y));
    const std::uint32_t v1z = memory.load32(v1_z_norm_read, v1 + offsetof(Vec3, z));
    const std::uint32_t v2x = memory.load32(v2_x_norm_read, v2 + offsetof(Vec3, x));

    const bool norm_nonzero = frame.compute_norm_product_and_test(v1x, v1y, v1z, v2x, v2y, v2z);
    memory.store32(local_angle_zero_write, frame.esp_off(0x0u), frame.xmm0_bits());
    if (!norm_nonzero) {
        const std::uint32_t ans = memory.load32(local_angle_ret_read, frame.esp_off(0x0u));
        frame.finish_return_loaded(ans);
        return Outcome::zero_or_nan_norm;
    }

    const std::uint32_t d_v2z = memory.load32(v2_z_dot_read, v2 + offsetof(Vec3, z));
    const std::uint32_t d_v1z = memory.load32(v1_z_dot_read, v1 + offsetof(Vec3, z));
    frame.dot_step_z(d_v2z, d_v1z);
    const std::uint32_t d_v2y = memory.load32(v2_y_dot_read, v2 + offsetof(Vec3, y));
    const std::uint32_t d_v1y = memory.load32(v1_y_dot_read, v1 + offsetof(Vec3, y));
    frame.dot_step_y(d_v2y, d_v1y);
    const std::uint32_t d_v2x = memory.load32(v2_x_dot_read, v2 + offsetof(Vec3, x));
    const std::uint32_t d_v1x = memory.load32(v1_x_dot_read, v1 + offsetof(Vec3, x));
    frame.dot_step_x_and_div(d_v2x, d_v1x);

    const std::uint32_t one_bits = memory.load32(const_one_read, float_one_global);
    frame.set_xmm1_and_mul_dot(one_bits);
    const std::uint32_t two_bits = memory.load32(const_two_read, float_two_global);
    frame.mul_two(two_bits);
    memory.store32(local_dot_write, frame.esp_off(0x4u), frame.xmm2_bits());
    const std::uint32_t neg_one_bits = memory.load32(const_neg_one_read, float_neg_one_global);
    frame.set_xmm2_and_sub_one(neg_one_bits);

    int clamp_kind = 0; // 0 = in range, -1 = low, +1 = high
    if (frame.is_xmm2_gt_xmm0()) {
        frame.assign_xmm0_from_xmm2();
        memory.store32(local_cos_write, frame.esp_off(0x0u), frame.xmm0_bits());
        clamp_kind = -1;
    } else if (frame.is_xmm0_gt_xmm1()) {
        frame.assign_xmm0_from_xmm1();
        memory.store32(local_cos_write, frame.esp_off(0x0u), frame.xmm0_bits());
        clamp_kind = 1;
    } else {
        if (frame.is_xmm2_gt_xmm0()) {
            memory.store32(local_cos_clamp_neg_write, frame.esp_off(0x0u), frame.xmm2_bits());
        } else {
            const bool gt_one = frame.is_xmm0_gt_xmm1();
            memory.store32(local_cos_clamp_pos_write, frame.esp_off(0x0u), frame.xmm1_bits());
            if (!gt_one) {
                memory.store32(local_cos_write, frame.esp_off(0x0u), frame.xmm0_bits());
            }
        }
    }

    const std::uint32_t cos_arg = memory.load32(local_cos_fld_read, frame.esp_off(0x0u));
    frame.fld_and_call_acos(cos_arg, crt_acos_target);

    const std::uint32_t dot_bits = memory.load32(local_dot_sign_read, frame.esp_off(0x4u));
    const bool obtuse = frame.zero_xmm0_compare_dot_lt_zero(dot_bits);
    const std::uint32_t half_bits = memory.load32(const_half_read, float_half_global);
    const std::uint32_t half_angle = frame.mul_half_and_spill(half_bits);
    memory.store32(local_half_angle_write, frame.esp_off(0x0u), half_angle);

    if (obtuse) {
        const std::uint32_t pi_bits = memory.load32(const_pi_read, float_pi_global);
        const std::uint32_t sub_bits = memory.load32(local_half_angle_sub_read, frame.esp_off(0x0u));
        frame.finish_obtuse(pi_bits, sub_bits);
        return clamp_kind > 0 ? Outcome::clamped_high_obtuse : Outcome::in_range_obtuse;
    }

    const std::uint32_t ans = memory.load32(local_angle_ret_read, frame.esp_off(0x0u));
    frame.finish_return_loaded(ans);
    if (clamp_kind < 0) return Outcome::clamped_low_acute;
    if (clamp_kind > 0) return Outcome::clamped_high_acute;
    return Outcome::in_range_acute;
}

} // namespace vector3d_angle_between
} // namespace halo2::native_vector3d_angle_between
