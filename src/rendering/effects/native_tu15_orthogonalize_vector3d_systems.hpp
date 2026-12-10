#pragma once
// Native TU1.5 vector orthogonalization, entered at 31B30
// (source_first_person_light_pose_tu15_generated.cpp): orthogonalizes an
// in/out 3D vector (up, in EAX) against a reference forward vector (in ECX)
// via right = normalize(up x forward) (when |right| >= epsilon at 0x46A0EC),
// then writes up = forward x right and tail-calls normalize3d (30BD0).
//
//   orthogonalize_vector3d::apply   31B30(EAX = up_inout, ECX = forward)
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_orthogonalize_vector3d {
using native_object_update::at;

inline constexpr std::uint32_t stack_frame_bytes = 0x10u;
inline constexpr std::uint32_t one_global = 0x46a0d0u;
inline constexpr std::uint32_t epsilon_global = 0x46a0ecu;
inline constexpr std::uint32_t normalize3d_target = 0x30bd0u;

struct Vector3dLayout {
    std::uint32_t x;
    std::uint32_t y;
    std::uint32_t z;
};
static_assert(offsetof(Vector3dLayout, x) == 0x0u);
static_assert(offsetof(Vector3dLayout, y) == 0x4u);
static_assert(offsetof(Vector3dLayout, z) == 0x8u);

struct LocalFrameLayout {
    std::uint32_t length;
    std::uint32_t right_x;
    std::uint32_t right_y;
    std::uint32_t right_z;
};
static_assert(offsetof(LocalFrameLayout, length) == 0x0u);
static_assert(offsetof(LocalFrameLayout, right_x) == 0x4u);
static_assert(offsetof(LocalFrameLayout, right_y) == 0x8u);
static_assert(offsetof(LocalFrameLayout, right_z) == 0xcu);

namespace orthogonalize_vector3d {
enum class Access {
    rx_up_y,
    rx_fwd_z,
    rx_fwd_y,
    rx_up_z,
    rx_spill,
    ry_fwd_x,
    ry_up_z,
    ry_up_x,
    ry_fwd_z,
    ry_spill,
    ry_reload_sse,
    rz_fwd_y,
    rz_up_x,
    rz_up_y,
    rz_fwd_x,
    rz_spill,
    rz_reload_sse,
    len_rz_mul,
    len_ry_load,
    len_ry_mul,
    len_rx_load,
    len_rx_mul,
    len_spill,
    epsilon_read,
    one_read,
    len_read_inv,
    rx_scale_read,
    rx_unscaled_read,
    out_fwd_x_a,
    out_fwd_y_a,
    out_fwd_z_a,
    out_fwd_z_b,
    out_fwd_x_b,
    out_fwd_y_b,
    out_up_x_store,
    out_up_y_store,
    out_up_z_store,
};

enum class Outcome {
    normalized_right,
    unnormalized_right,
};

template<class Memory, class Frame>
Outcome apply(Memory &memory, Frame &frame, std::uint32_t up_ptr, std::uint32_t fwd_ptr) {
    using enum Access;
    const std::uint32_t locals = frame.enter_frame();

    // right.x = up.y * fwd.z - fwd.y * up.z
    (void)memory.load32(rx_up_y, at(up_ptr, offsetof(Vector3dLayout, y)));
    (void)memory.load32(rx_fwd_z, at(fwd_ptr, offsetof(Vector3dLayout, z)));
    (void)memory.load32(rx_fwd_y, at(fwd_ptr, offsetof(Vector3dLayout, y)));
    (void)memory.load32(rx_up_z, at(up_ptr, offsetof(Vector3dLayout, z)));
    memory.store32(rx_spill, at(locals, offsetof(LocalFrameLayout, right_x)), frame.spill_pop());

    // right.y = fwd.x * up.z - up.x * fwd.z
    (void)memory.load32(ry_fwd_x, at(fwd_ptr, offsetof(Vector3dLayout, x)));
    (void)memory.load32(ry_up_z, at(up_ptr, offsetof(Vector3dLayout, z)));
    (void)memory.load32(ry_up_x, at(up_ptr, offsetof(Vector3dLayout, x)));
    (void)memory.load32(ry_fwd_z, at(fwd_ptr, offsetof(Vector3dLayout, z)));
    memory.store32(ry_spill, at(locals, offsetof(LocalFrameLayout, right_y)), frame.spill_pop());
    (void)memory.load32(ry_reload_sse, at(locals, offsetof(LocalFrameLayout, right_y)));

    // right.z = fwd.y * up.x - up.y * fwd.x (kept on x87 TOS)
    (void)memory.load32(rz_fwd_y, at(fwd_ptr, offsetof(Vector3dLayout, y)));
    (void)memory.load32(rz_up_x, at(up_ptr, offsetof(Vector3dLayout, x)));
    (void)memory.load32(rz_up_y, at(up_ptr, offsetof(Vector3dLayout, y)));
    (void)memory.load32(rz_fwd_x, at(fwd_ptr, offsetof(Vector3dLayout, x)));
    memory.store32(rz_spill, at(locals, offsetof(LocalFrameLayout, right_z)), frame.spill_keep());
    (void)memory.load32(rz_reload_sse, at(locals, offsetof(LocalFrameLayout, right_z)));

    // length = sqrt(right.z * right.z + right.y * right.y + right.x * right.x)
    (void)memory.load32(len_rz_mul, at(locals, offsetof(LocalFrameLayout, right_z)));
    (void)memory.load32(len_ry_load, at(locals, offsetof(LocalFrameLayout, right_y)));
    (void)memory.load32(len_ry_mul, at(locals, offsetof(LocalFrameLayout, right_y)));
    (void)memory.load32(len_rx_load, at(locals, offsetof(LocalFrameLayout, right_x)));
    (void)memory.load32(len_rx_mul, at(locals, offsetof(LocalFrameLayout, right_x)));
    memory.store32(len_spill, at(locals, offsetof(LocalFrameLayout, length)), frame.spill_keep());
    (void)memory.load32(epsilon_read, epsilon_global);

    Outcome outcome = Outcome::unnormalized_right;
    if (frame.should_normalize()) {
        outcome = Outcome::normalized_right;
        (void)memory.load32(one_read, one_global);
        (void)memory.load32(len_read_inv, at(locals, offsetof(LocalFrameLayout, length)));
        (void)memory.load32(rx_scale_read, at(locals, offsetof(LocalFrameLayout, right_x)));
    } else {
        (void)memory.load32(rx_unscaled_read, at(locals, offsetof(LocalFrameLayout, right_x)));
    }

    // up = forward x right
    (void)memory.load32(out_fwd_x_a, at(fwd_ptr, offsetof(Vector3dLayout, x)));
    (void)memory.load32(out_fwd_y_a, at(fwd_ptr, offsetof(Vector3dLayout, y)));
    (void)memory.load32(out_fwd_z_a, at(fwd_ptr, offsetof(Vector3dLayout, z)));
    (void)memory.load32(out_fwd_z_b, at(fwd_ptr, offsetof(Vector3dLayout, z)));
    (void)memory.load32(out_fwd_x_b, at(fwd_ptr, offsetof(Vector3dLayout, x)));
    (void)memory.load32(out_fwd_y_b, at(fwd_ptr, offsetof(Vector3dLayout, y)));

    memory.store32(out_up_x_store, at(up_ptr, offsetof(Vector3dLayout, x)), frame.out_x());
    memory.store32(out_up_y_store, at(up_ptr, offsetof(Vector3dLayout, y)), frame.out_y());
    memory.store32(out_up_z_store, at(up_ptr, offsetof(Vector3dLayout, z)), frame.out_z());
    return outcome;
}
} // namespace orthogonalize_vector3d
} // namespace halo2::native_orthogonalize_vector3d
