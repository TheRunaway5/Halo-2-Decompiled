#pragma once
// Native TU1.5 render frustum builder, entered at 166C90
// (source_shadow_frame_tu15_generated.cpp): validates a 2D projection rectangle
// (ECX), writes near-plane corners and transforms them via 1454D0, initializes
// and expands world bounds via 122130, builds and normalizes (via 30BD0) and
// world-transforms the six frustum planes (supporting an optional custom clip
// plane at camera +0x6C/+0x74), computes the four corner rays from the camera
// origin, and performs the x87 plane-incidence verification checks that clear
// the one-shot debug flag at 0x48C7A6 on discrepancy.
//
//   render_frustum_build::build
//       166C90(ECX = bounds, EDI = frustum, [ESP+4] = camera, [ESP+8] = tag) -> AL
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_render_frustum_build {
using native_object_update::at;

inline constexpr std::uint32_t one_global = 0x46a0d0u;
inline constexpr std::uint32_t neg_one_global = 0x46a0dcu;
inline constexpr std::uint32_t check_epsilon_global = 0x46a18cu;
inline constexpr std::uint32_t init_bounds_ptr_global = 0x474d40u;
inline constexpr std::uint32_t debug_flag_global = 0x48c7a6u;

inline constexpr std::uint32_t err_corner1_str = 0x45f824u;
inline constexpr std::uint32_t err_corner3_str = 0x45f7f4u;
inline constexpr std::uint32_t err_corner0_str = 0x45f7c8u;
inline constexpr std::uint32_t err_corner2_str = 0x45f79cu;
inline constexpr std::uint32_t err_origin_str = 0x45f774u;

inline constexpr std::uint32_t transform_points_target = 0x1454d0u;
inline constexpr std::uint32_t expand_bounds_target = 0x122130u;
inline constexpr std::uint32_t normalize3d_target = 0x30bd0u;

struct Rect2dLayout {
    std::uint32_t x0;
    std::uint32_t x1;
    std::uint32_t y0;
    std::uint32_t y1;
};
static_assert(offsetof(Rect2dLayout, x0) == 0x0u);
static_assert(offsetof(Rect2dLayout, x1) == 0x4u);
static_assert(offsetof(Rect2dLayout, y0) == 0x8u);
static_assert(offsetof(Rect2dLayout, y1) == 0xcu);

struct Vec3Layout {
    std::uint32_t x;
    std::uint32_t y;
    std::uint32_t z;
};
static_assert(sizeof(Vec3Layout) == 0xcu);

struct Plane3dLayout {
    std::uint32_t nx;
    std::uint32_t ny;
    std::uint32_t nz;
    std::uint32_t d;
};
static_assert(sizeof(Plane3dLayout) == 0x10u);

struct Matrix4x3Layout {
    std::uint32_t scale;
    std::uint32_t forward[3];
    std::uint32_t left[3];
    std::uint32_t up[3];
    std::uint32_t position[3];
};
static_assert(offsetof(Matrix4x3Layout, scale) == 0x0u);
static_assert(offsetof(Matrix4x3Layout, forward) == 0x4u);
static_assert(offsetof(Matrix4x3Layout, left) == 0x10u);
static_assert(offsetof(Matrix4x3Layout, up) == 0x1cu);
static_assert(offsetof(Matrix4x3Layout, position) == 0x28u);

struct CameraLayout {
    std::uint8_t pad0[0x38u];
    Matrix4x3Layout world_transform;
    std::uint8_t has_custom_clip;
    std::uint8_t pad1[0x7u];
    Plane3dLayout custom_clip_plane;
    std::uint32_t pad2;
    std::uint32_t near_z;
};
static_assert(offsetof(CameraLayout, world_transform) == 0x38u);
static_assert(offsetof(CameraLayout, world_transform) + offsetof(Matrix4x3Layout, position) == 0x60u);
static_assert(offsetof(CameraLayout, has_custom_clip) == 0x6cu);
static_assert(offsetof(CameraLayout, custom_clip_plane) == 0x74u);
static_assert(offsetof(CameraLayout, near_z) == 0x88u);

struct FrustumLayout {
    std::uint32_t tag_word;
    std::uint32_t pad0[3];
    Rect2dLayout bounds;
    std::uint32_t pad1;
    Vec3Layout corners[4];
    Vec3Layout origin;
    std::uint32_t world_bounds[6];
    Plane3dLayout planes[6];
    Vec3Layout corner_rays[4];
};
static_assert(offsetof(FrustumLayout, bounds) == 0x10u);
static_assert(offsetof(FrustumLayout, corners) == 0x24u);
static_assert(offsetof(FrustumLayout, origin) == 0x54u);
static_assert(offsetof(FrustumLayout, world_bounds) == 0x60u);
static_assert(offsetof(FrustumLayout, planes) == 0x78u);
static_assert(offsetof(FrustumLayout, corner_rays) == 0xd8u);

namespace render_frustum_build {
enum class Branch : unsigned {
    invalid_x_bounds,
    invalid_y_bounds,
    near_custom_clip,
    near_default_plane,
    g1_fail_plane0,
    g1_fail_plane2,
    g1_fail_plane5,
    g1_pass,
    g2_fail_plane1,
    g2_fail_plane2,
    g2_fail_plane5,
    g2_pass,
    g3_fail_plane0,
    g3_fail_plane3,
    g3_fail_plane5,
    g3_pass,
    g4_fail_plane1,
    g4_fail_plane3,
    g4_fail_plane5,
    g4_pass,
    g5_fail_plane0,
    g5_fail_plane1,
    g5_fail_plane2,
    g5_fail_plane3,
    g5_pass,
    debug_flag_off,
    debug_flag_no_error,
    debug_flag_cleared,
    branch_count,
};

enum class PlaneSchedule : unsigned {
    p04, // P0 and P4
    p1,  // P1: loads p.x after m10, and nx before m28
    p23, // P2 and P3: d accumulates m30*nz first; P3 interleaves camera reload
    p5,  // P5: scratch in xmm4, loads origin ptr into ecx before add
};

template<class Frame>
void build(Frame &frame, std::uint32_t bounds_ptr, std::uint32_t frustum_ptr) {
    // Validate projection rectangle bounds: x1 > x0 and y1 > y0.
    if (!frame.validate_x_bounds(bounds_ptr)) {
        frame.mark(Branch::invalid_x_bounds);
        frame.return_invalid();
        return;
    }
    if (!frame.validate_y_bounds(bounds_ptr)) {
        frame.mark(Branch::invalid_y_bounds);
        frame.return_invalid();
        return;
    }

    const std::uint32_t camera_ptr = frame.enter_and_copy_bounds(bounds_ptr, frustum_ptr);
    frame.build_and_transform_near_corners(camera_ptr, frustum_ptr);
    frame.copy_origin_and_expand_bounds(frustum_ptr);

    // Plane 0 (left), Plane 1 (right), Plane 2 (bottom), Plane 3 (top)
    frame.build_plane0(frustum_ptr);
    frame.build_plane1(frustum_ptr);
    frame.build_plane2(frustum_ptr);
    const std::uint32_t reloaded_camera = frame.build_plane3(frustum_ptr);

    // Plane 4 (near): either negated custom clip plane or transformed default +Z plane
    if (frame.has_custom_clip(reloaded_camera)) {
        frame.mark(Branch::near_custom_clip);
        frame.build_plane4_custom(reloaded_camera, frustum_ptr);
    } else {
        frame.mark(Branch::near_default_plane);
        frame.build_plane4_default(frustum_ptr);
    }

    // Plane 5 (far)
    frame.build_plane5(reloaded_camera, frustum_ptr);

    // Corner rays: corner[i] - origin
    frame.compute_corner_rays(frustum_ptr);

    // Plane-incidence checks on corners 1, 3, 0, 2 and origin (x87 extended precision)
    const std::uint32_t plane0 = frame.plane0_ptr();
    const std::uint32_t plane1 = frame.plane1_ptr();
    const std::uint32_t plane3 = frame.plane3_ptr();
    const std::uint32_t origin = frame.origin_ptr();
    const std::uint32_t plane5 = at(frustum_ptr, offsetof(FrustumLayout, planes) + 5u * sizeof(Plane3dLayout));

    const std::uint32_t corner0 = at(frustum_ptr, offsetof(FrustumLayout, corners) + 0u * sizeof(Vec3Layout));
    const std::uint32_t corner1 = at(frustum_ptr, offsetof(FrustumLayout, corners) + 1u * sizeof(Vec3Layout));
    const std::uint32_t corner2 = at(frustum_ptr, offsetof(FrustumLayout, corners) + 2u * sizeof(Vec3Layout));
    const std::uint32_t corner3 = at(frustum_ptr, offsetof(FrustumLayout, corners) + 3u * sizeof(Vec3Layout));

    // Group 1: corner1 vs plane0, plane2 (reloaded from stack during X0), plane5
    std::uint32_t plane2 = 0u;
    if (frame.check_incidence_x0(plane0, corner1, plane2)) {
        frame.mark(Branch::g1_fail_plane0);
        frame.set_error_str(err_corner1_str);
    } else if (frame.check_incidence(1u, plane2, corner1)) {
        frame.mark(Branch::g1_fail_plane2);
        frame.set_error_str(err_corner1_str);
    } else if (frame.check_incidence(2u, plane5, corner1)) {
        frame.mark(Branch::g1_fail_plane5);
        frame.set_error_str(err_corner1_str);
    } else {
        frame.mark(Branch::g1_pass);
    }

    // Group 2: corner3 vs plane1, plane2, plane5
    if (frame.check_incidence(3u, plane1, corner3)) {
        frame.mark(Branch::g2_fail_plane1);
        frame.set_error_str(err_corner3_str);
    } else if (frame.check_incidence(4u, plane2, corner3)) {
        frame.mark(Branch::g2_fail_plane2);
        frame.set_error_str(err_corner3_str);
    } else if (frame.check_incidence(5u, plane5, corner3)) {
        frame.mark(Branch::g2_fail_plane5);
        frame.set_error_str(err_corner3_str);
    } else {
        frame.mark(Branch::g2_pass);
    }

    // Group 3: corner0 vs plane0, plane3, plane5
    if (frame.check_incidence(6u, plane0, corner0)) {
        frame.mark(Branch::g3_fail_plane0);
        frame.set_error_str(err_corner0_str);
    } else if (frame.check_incidence(7u, plane3, corner0)) {
        frame.mark(Branch::g3_fail_plane3);
        frame.set_error_str(err_corner0_str);
    } else if (frame.check_incidence(8u, plane5, corner0)) {
        frame.mark(Branch::g3_fail_plane5);
        frame.set_error_str(err_corner0_str);
    } else {
        frame.mark(Branch::g3_pass);
    }

    // Group 4: corner2 vs plane1, plane3, plane5
    if (frame.check_incidence(9u, plane1, corner2)) {
        frame.mark(Branch::g4_fail_plane1);
        frame.set_error_str(err_corner2_str);
    } else if (frame.check_incidence(10u, plane3, corner2)) {
        frame.mark(Branch::g4_fail_plane3);
        frame.set_error_str(err_corner2_str);
    } else if (frame.check_incidence(11u, plane5, corner2)) {
        frame.mark(Branch::g4_fail_plane5);
        frame.set_error_str(err_corner2_str);
    } else {
        frame.mark(Branch::g4_pass);
    }

    // Group 5: origin vs plane0, plane1, plane2, plane3
    if (frame.check_incidence(12u, plane0, origin)) {
        frame.mark(Branch::g5_fail_plane0);
        frame.set_error_str(err_origin_str);
    } else if (frame.check_incidence(13u, plane1, origin)) {
        frame.mark(Branch::g5_fail_plane1);
        frame.set_error_str(err_origin_str);
    } else if (frame.check_incidence(14u, plane2, origin)) {
        frame.mark(Branch::g5_fail_plane2);
        frame.set_error_str(err_origin_str);
    } else if (frame.check_incidence(15u, plane3, origin)) {
        frame.mark(Branch::g5_fail_plane3);
        frame.set_error_str(err_origin_str);
    } else {
        frame.mark(Branch::g5_pass);
    }

    // Clear one-shot debug flag if enabled and any check failed
    frame.update_debug_flag();
    frame.return_valid();
}
} // namespace render_frustum_build
} // namespace halo2::native_render_frustum_build
