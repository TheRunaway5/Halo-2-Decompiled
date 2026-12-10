#pragma once
// Native TU1.5 Havok body point impulse (324F80).
// Applies a world-space impulse at a world-space contact point to a rigid body's
// Havok motion state: updates linear velocity (+0x40) by inv_mass * impulse and
// angular velocity (+0x50) by R * (inv_inertia_diag * (R^T * ((point - com) x impulse))).
#include "physics/runtime/native_tu15_packed_sse.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_body_point_impulse {

inline constexpr std::uint32_t stack_align_mask = 0xfffffff0u;
inline constexpr std::uint32_t stack_frame_bytes = 0x10u;

struct HavokMotionPointImpulseLayout {
    std::byte pad_00[0x2c];
    float inv_mass;             // +0x2c
    std::byte pad_30[0x10];
    float linear_velocity[4];   // +0x40
    float angular_velocity[4];  // +0x50
    std::byte pad_60[0x10];
    float center_of_mass[4];    // +0x70
    float rot_col0[4];          // +0x80
    float rot_col1[4];          // +0x90
    float rot_col2[4];          // +0xa0
    std::byte pad_b0[0x30];
    float inv_inertia_diag[4];  // +0xe0
};
static_assert(offsetof(HavokMotionPointImpulseLayout, inv_mass) == 0x2cu);
static_assert(offsetof(HavokMotionPointImpulseLayout, linear_velocity) == 0x40u);
static_assert(offsetof(HavokMotionPointImpulseLayout, angular_velocity) == 0x50u);
static_assert(offsetof(HavokMotionPointImpulseLayout, center_of_mass) == 0x70u);
static_assert(offsetof(HavokMotionPointImpulseLayout, rot_col0) == 0x80u);
static_assert(offsetof(HavokMotionPointImpulseLayout, rot_col1) == 0x90u);
static_assert(offsetof(HavokMotionPointImpulseLayout, rot_col2) == 0xa0u);
static_assert(offsetof(HavokMotionPointImpulseLayout, inv_inertia_diag) == 0xe0u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct body_point_impulse {
    enum class Access : unsigned {
        inv_mass_load,
        point_ptr_arg,
        inv_mass_spill,
        inv_mass_reload,
        impulse_ptr_arg,
        impulse_linear_load,
        linear_vel_read,
        linear_vel_write,
        center_of_mass_load,
        contact_point_load,
        impulse_angular_load,
        rot_col1_first,
        rot_col0_first,
        rot_col2_first,
        inv_inertia_load,
        rot_col1_second,
        rot_col2_second,
        rot_col0_second,
        angular_vel_read,
        angular_vel_write,
    };

    enum class Outcome : unsigned {
        applied,
    };

    template<class Memory, class Frame>
    static Outcome apply(Memory &memory, Frame &frame, std::uint32_t motion_ptr) {
        using enum Access;
        namespace sse = halo2::native_packed_sse;

        frame.open_frame();
        const std::uint32_t inv_mass_bits =
            memory.load32(inv_mass_load, at(motion_ptr, offsetof(HavokMotionPointImpulseLayout, inv_mass)));
        const std::uint32_t point_ptr = memory.load32(point_ptr_arg, frame.point_arg_addr());
        const std::uint32_t spill = frame.inv_mass_spill_addr();
        memory.store32(inv_mass_spill, spill, inv_mass_bits);
        (void)memory.load32(inv_mass_reload, spill);
        const std::uint32_t impulse_ptr = memory.load32(impulse_ptr_arg, frame.impulse_arg_addr());
        const __m128 impulse_lin = memory.load128(impulse_linear_load, impulse_ptr);
        const __m128 inv_mass_vec = sse::broadcast<0>(frame.xmm(0));
        frame.set_xmm(2, inv_mass_vec);

        const std::uint32_t lin_vel_addr = at(motion_ptr, offsetof(HavokMotionPointImpulseLayout, linear_velocity));
        const __m128 lin_vel = memory.load128(linear_vel_read, lin_vel_addr);
        const __m128 dv = sse::multiply(inv_mass_vec, impulse_lin);
        frame.set_xmm(2, dv);
        const __m128 new_lin_vel = sse::add(lin_vel, dv);
        frame.set_xmm(0, new_lin_vel);
        memory.store128(linear_vel_write, lin_vel_addr, new_lin_vel);

        // Lever arm r = contact_point - center_of_mass.
        const __m128 com = memory.load128(center_of_mass_load,
            at(motion_ptr, offsetof(HavokMotionPointImpulseLayout, center_of_mass)));
        const __m128 point = memory.load128(contact_point_load, point_ptr);
        const __m128 lever = sse::subtract(point, com);
        frame.set_xmm(0, lever);

        // Cross product torque = lever x impulse (exact SSE shuffle order).
        const __m128 impulse_ang = memory.load128(impulse_angular_load, impulse_ptr);
        const __m128 r1_a = memory.load128(rot_col1_first,
            at(motion_ptr, offsetof(HavokMotionPointImpulseLayout, rot_col1)));
        const __m128 imp_yzx = _mm_shuffle_ps(impulse_ang, impulse_ang, 201);
        const __m128 lev_zxy = _mm_shuffle_ps(lever, lever, 210);
        const __m128 cross_neg = sse::multiply(lev_zxy, imp_yzx);
        const __m128 imp_zxy = _mm_shuffle_ps(impulse_ang, impulse_ang, 210);
        const __m128 lev_yzx = _mm_shuffle_ps(lever, lever, 201);
        const __m128 cross_pos = sse::multiply(lev_yzx, imp_zxy);
        frame.set_xmm(1, lev_yzx);
        frame.set_xmm(2, imp_zxy);
        frame.set_xmm(3, cross_neg);
        frame.set_xmm(0, cross_pos);

        const __m128 r0_a = memory.load128(rot_col0_first,
            at(motion_ptr, offsetof(HavokMotionPointImpulseLayout, rot_col0)));
        const __m128 torque = sse::subtract(cross_pos, cross_neg);
        frame.set_xmm(0, torque);

        // Project world torque into body-local space: local_torque = R^T * torque.
        const __m128 r2_a = memory.load128(rot_col2_first,
            at(motion_ptr, offsetof(HavokMotionPointImpulseLayout, rot_col2)));
        const __m128 r2_xy = _mm_shuffle_ps(r2_a, r2_a, 68);
        const __m128 r2_zw = _mm_shuffle_ps(r2_a, r2_a, 238);
        const __m128 r01_xy = _mm_shuffle_ps(r0_a, r1_a, 68);
        const __m128 r01_zw = _mm_shuffle_ps(r0_a, r1_a, 238);
        const __m128 t_y = sse::broadcast<1>(torque);
        const __m128 row_x = _mm_shuffle_ps(r01_xy, r2_xy, 136);
        const __m128 t_z = sse::broadcast<2>(torque);
        const __m128 row_y = _mm_shuffle_ps(r01_xy, r2_xy, 221);
        const __m128 proj_y = sse::multiply(row_y, t_y);
        const __m128 t_x = sse::broadcast<0>(torque);
        frame.set_xmm(4, r2_xy);
        frame.set_xmm(7, r2_zw);
        frame.set_xmm(1, row_x);
        frame.set_xmm(2, r01_zw);
        frame.set_xmm(5, proj_y);
        frame.set_xmm(6, t_z);
        frame.set_xmm(3, t_x);

        const __m128 inv_inertia = memory.load128(inv_inertia_load,
            at(motion_ptr, offsetof(HavokMotionPointImpulseLayout, inv_inertia_diag)));
        const __m128 proj_x = sse::multiply(row_x, t_x);
        frame.set_xmm(1, proj_x);

        const __m128 r1_b = memory.load128(rot_col1_second,
            at(motion_ptr, offsetof(HavokMotionPointImpulseLayout, rot_col1)));
        const __m128 proj_xy = sse::add(proj_x, proj_y);
        const __m128 row_z = _mm_shuffle_ps(r01_zw, r2_zw, 136);
        const __m128 proj_z = sse::multiply(row_z, t_z);
        const __m128 local_torque = sse::add(proj_xy, proj_z);
        frame.set_xmm(2, proj_z);
        frame.set_xmm(1, local_torque);

        // Scale by inverse inertia diagonal and rotate back to world space: dw = R * (I^-1 * local_torque).
        const __m128 r2_b = memory.load128(rot_col2_second,
            at(motion_ptr, offsetof(HavokMotionPointImpulseLayout, rot_col2)));
        const __m128 local_dw = sse::multiply(inv_inertia, local_torque);
        const __m128 world_dw_z = sse::multiply(r2_b, sse::broadcast<2>(local_dw));
        const __m128 world_dw_y = sse::multiply(r1_b, sse::broadcast<1>(local_dw));
        const __m128 local_dw_x = sse::broadcast<0>(local_dw);
        frame.set_xmm(0, local_dw);
        frame.set_xmm(2, world_dw_z);
        frame.set_xmm(3, world_dw_y);
        frame.set_xmm(1, local_dw_x);

        const __m128 r0_b = memory.load128(rot_col0_second,
            at(motion_ptr, offsetof(HavokMotionPointImpulseLayout, rot_col0)));
        const __m128 world_dw_x = sse::multiply(r0_b, local_dw_x);
        frame.set_xmm(0, world_dw_x);

        const std::uint32_t ang_vel_addr = at(motion_ptr, offsetof(HavokMotionPointImpulseLayout, angular_velocity));
        const __m128 ang_vel = memory.load128(angular_vel_read, ang_vel_addr);
        const __m128 world_dw_xy = sse::add(world_dw_x, world_dw_y);
        const __m128 world_dw = sse::add(world_dw_xy, world_dw_z);
        const __m128 new_ang_vel = sse::add(ang_vel, world_dw);
        frame.set_xmm(0, world_dw);
        frame.set_xmm(1, new_ang_vel);
        memory.store128(angular_vel_write, ang_vel_addr, new_ang_vel);

        frame.close_frame();
        return Outcome::applied;
    }
};

} // namespace halo2::native_body_point_impulse
