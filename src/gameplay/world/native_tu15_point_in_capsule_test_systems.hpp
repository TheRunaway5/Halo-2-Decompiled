#pragma once
// Native TU1.5 point-vs-capsule containment test (24EEE0).
// Pure logic: projects the point onto the capsule axis, rejects outside
// [0, |axis|^2] or outside capsule radius, computes the radial normal via
// 0x30BD0 (with Z-up fallback 0x46A0D0 when degenerate), and writes the
// contact plane (out_plane) and penetration depth (out_depth).
#include <cstddef>
#include <cstdint>

namespace halo2::native_point_in_capsule_test {

inline constexpr std::uint32_t zero_float_global = 0x46a0e8u;
inline constexpr std::uint32_t one_float_global = 0x46a0d0u;
inline constexpr std::uint32_t normalize_vec3_target = 0x30bd0u;
inline constexpr std::uint32_t frame_bytes = 0xcu;
inline constexpr std::uint32_t ret_pop_bytes = 4u;

struct Vec3 {
    std::uint32_t x_bits;
    std::uint32_t y_bits;
    std::uint32_t z_bits;
};
static_assert(offsetof(Vec3, x_bits) == 0x0u);
static_assert(offsetof(Vec3, y_bits) == 0x4u);
static_assert(offsetof(Vec3, z_bits) == 0x8u);

struct Plane3 {
    std::uint32_t nx_bits;
    std::uint32_t ny_bits;
    std::uint32_t nz_bits;
    std::uint32_t d_bits;
};
static_assert(offsetof(Plane3, nx_bits) == 0x0u);
static_assert(offsetof(Plane3, ny_bits) == 0x4u);
static_assert(offsetof(Plane3, nz_bits) == 0x8u);
static_assert(offsetof(Plane3, d_bits) == 0xcu);

struct CapsuleShape {
    std::uint8_t reserved[0x10];
    Vec3 origin;
    Vec3 axis;
    std::uint32_t radius_bits;
};
static_assert(offsetof(CapsuleShape, origin) == 0x10u);
static_assert(offsetof(CapsuleShape, axis) == 0x1cu);
static_assert(offsetof(CapsuleShape, radius_bits) == 0x28u);

namespace point_in_capsule_test {

enum class Access : unsigned {
    pt_y_read, cap_oy_read,
    pt_z_read, cap_oz_read,
    cap_az_read, cap_ay_read,
    pt_x_read, cap_ox_read,
    cap_ax_read,
    zero_float_dot_read,
    local_dx_write, local_dy_write, local_dz_write,
    cap_ay_len_read, cap_az_len_read, cap_ax_len_read,
    cap_radius_read,
    zero_float_len_read,
    cap_ay_proj_read, cap_az_proj_read, cap_ax_proj_read,
    out_nx_proj_write, out_ny_proj_write, out_nz_proj_write,
    local_dx_copy_read, local_dy_copy_read,
    out_nx_copy_write, local_dz_copy_read, out_ny_copy_write, out_nz_copy_write,
    out_nx_zero_write, out_ny_zero_write, one_float_read, out_nz_one_write,
    cap_oz_d_read, out_nz_d_read,
    cap_oy_d_read, out_ny_d_read,
    arg_depth_ptr_read,
    cap_ox_d_read, out_nx_d_read,
    cap_radius_d_read, out_plane_d_write,
    cap_radius_depth_read, out_depth_write,
};

enum class Outcome : unsigned {
    below_base_plane,
    above_top_plane,
    outside_radius,
    inside_projected_normal,
    inside_projected_z_fallback,
    inside_zero_axis_normal,
    inside_zero_axis_z_fallback,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.alloc_frame(frame_bytes);
    const std::uint32_t pt = frame.eax_val();
    const std::uint32_t cap = frame.esi_val();
    const std::uint32_t out_plane = frame.edi_val();

    const std::uint32_t py = memory.load32(pt_y_read, pt + offsetof(Vec3, y_bits));
    const std::uint32_t oy = memory.load32(cap_oy_read, cap + offsetof(CapsuleShape, origin) + 4u);
    frame.compute_dy(py, oy);
    const std::uint32_t pz = memory.load32(pt_z_read, pt + offsetof(Vec3, z_bits));
    const std::uint32_t oz = memory.load32(cap_oz_read, cap + offsetof(CapsuleShape, origin) + 8u);
    frame.compute_dz(pz, oz);
    const std::uint32_t az = memory.load32(cap_az_read, cap + offsetof(CapsuleShape, axis) + 8u);
    const std::uint32_t ay = memory.load32(cap_ay_read, cap + offsetof(CapsuleShape, axis) + 4u);
    frame.set_axis_yz(az, ay);
    const std::uint32_t px = memory.load32(pt_x_read, pt + offsetof(Vec3, x_bits));
    const std::uint32_t ox = memory.load32(cap_ox_read, cap + offsetof(CapsuleShape, origin) + 0u);
    frame.compute_dx_and_partial_dot(px, ox);
    const std::uint32_t ax = memory.load32(cap_ax_read, cap + offsetof(CapsuleShape, axis) + 0u);
    const std::uint32_t zero_b = memory.load32(zero_float_dot_read, zero_float_global);
    const bool dot_neg = frame.finish_dot_and_is_lt_zero(ax, zero_b);
    memory.store32(local_dx_write, frame.esp_off(0u), frame.xmm1_bits());
    memory.store32(local_dy_write, frame.esp_off(4u), frame.xmm2_bits());
    memory.store32(local_dz_write, frame.esp_off(8u), frame.xmm3_bits());
    if (dot_neg) {
        frame.finish_false(frame_bytes, ret_pop_bytes);
        return Outcome::below_base_plane;
    }

    const std::uint32_t ay2 = memory.load32(cap_ay_len_read, cap + offsetof(CapsuleShape, axis) + 4u);
    const std::uint32_t az2 = memory.load32(cap_az_len_read, cap + offsetof(CapsuleShape, axis) + 8u);
    const std::uint32_t ax2 = memory.load32(cap_ax_len_read, cap + offsetof(CapsuleShape, axis) + 0u);
    if (frame.axis_len_sq_lt_dot(ay2, az2, ax2)) {
        frame.finish_false(frame_bytes, ret_pop_bytes);
        return Outcome::above_top_plane;
    }

    const std::uint32_t rad = memory.load32(cap_radius_read, cap + offsetof(CapsuleShape, radius_bits));
    if (frame.is_outside_radius(rad)) {
        frame.finish_false(frame_bytes, ret_pop_bytes);
        return Outcome::outside_radius;
    }

    const std::uint32_t zero_b2 = memory.load32(zero_float_len_read, zero_float_global);
    const bool zero_axis = frame.is_axis_len_sq_le_zero(zero_b2);
    if (!zero_axis) {
        const std::uint32_t ay3 = memory.load32(cap_ay_proj_read, cap + offsetof(CapsuleShape, axis) + 4u);
        const std::uint32_t az3 = memory.load32(cap_az_proj_read, cap + offsetof(CapsuleShape, axis) + 8u);
        const std::uint32_t ax3 = memory.load32(cap_ax_proj_read, cap + offsetof(CapsuleShape, axis) + 0u);
        frame.project_radial(ay3, az3, ax3);
        memory.store32(out_nx_proj_write, out_plane + offsetof(Plane3, nx_bits), frame.xmm1_bits());
        memory.store32(out_ny_proj_write, out_plane + offsetof(Plane3, ny_bits), frame.xmm2_bits());
        memory.store32(out_nz_proj_write, out_plane + offsetof(Plane3, nz_bits), frame.xmm3_bits());
    } else {
        const std::uint32_t dx = memory.load32(local_dx_copy_read, frame.esp_off(0u));
        const std::uint32_t dy = memory.load32(local_dy_copy_read, frame.esp_off(4u));
        frame.set_eax_out_plane(out_plane);
        memory.store32(out_nx_copy_write, out_plane + offsetof(Plane3, nx_bits), dx);
        const std::uint32_t dz = memory.load32(local_dz_copy_read, frame.esp_off(8u));
        memory.store32(out_ny_copy_write, out_plane + offsetof(Plane3, ny_bits), dy);
        memory.store32(out_nz_copy_write, out_plane + offsetof(Plane3, nz_bits), dz);
    }

    const bool z_fallback = frame.normalize_and_is_zero(out_plane, normalize_vec3_target);
    if (z_fallback) {
        memory.store32(out_nx_zero_write, out_plane + offsetof(Plane3, nx_bits), frame.xmm1_bits());
        memory.store32(out_ny_zero_write, out_plane + offsetof(Plane3, ny_bits), frame.xmm1_bits());
        const std::uint32_t one_b = memory.load32(one_float_read, one_float_global);
        frame.set_xmm1(one_b);
        memory.store32(out_nz_one_write, out_plane + offsetof(Plane3, nz_bits), frame.xmm1_bits());
    }

    const std::uint32_t oz_d = memory.load32(cap_oz_d_read, cap + offsetof(CapsuleShape, origin) + 8u);
    const std::uint32_t nz_d = memory.load32(out_nz_d_read, out_plane + offsetof(Plane3, nz_bits));
    frame.plane_d_z(oz_d, nz_d);
    const std::uint32_t oy_d = memory.load32(cap_oy_d_read, cap + offsetof(CapsuleShape, origin) + 4u);
    const std::uint32_t ny_d = memory.load32(out_ny_d_read, out_plane + offsetof(Plane3, ny_bits));
    const std::uint32_t depth_ptr = memory.load32(arg_depth_ptr_read, frame.esp_off(0x10u));
    frame.plane_d_y(oy_d, ny_d);
    const std::uint32_t ox_d = memory.load32(cap_ox_d_read, cap + offsetof(CapsuleShape, origin) + 0u);
    const std::uint32_t nx_d = memory.load32(out_nx_d_read, out_plane + offsetof(Plane3, nx_bits));
    const std::uint32_t rad_d = memory.load32(cap_radius_d_read, cap + offsetof(CapsuleShape, radius_bits));
    frame.plane_d_x_and_rad(ox_d, nx_d, rad_d);
    memory.store32(out_plane_d_write, out_plane + offsetof(Plane3, d_bits), frame.xmm1_bits());
    const std::uint32_t rad_dp = memory.load32(cap_radius_depth_read, cap + offsetof(CapsuleShape, radius_bits));
    frame.compute_depth(rad_dp);
    memory.store32(out_depth_write, depth_ptr, frame.xmm1_bits());
    frame.finish_true(frame_bytes, ret_pop_bytes);

    if (zero_axis)
        return z_fallback ? Outcome::inside_zero_axis_z_fallback : Outcome::inside_zero_axis_normal;
    return z_fallback ? Outcome::inside_projected_z_fallback : Outcome::inside_projected_normal;
}

} // namespace point_in_capsule_test
} // namespace halo2::native_point_in_capsule_test
