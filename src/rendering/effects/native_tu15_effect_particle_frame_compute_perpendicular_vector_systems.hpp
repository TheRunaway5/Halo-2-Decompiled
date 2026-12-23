#pragma once
// Pure native domain logic for computing a vector perpendicular to an input Vec3 (11F9C0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_compute_perpendicular_vector {

inline constexpr std::uint32_t kFrameSize = 0xcu;

struct Vec3Bits {
    std::uint32_t x;
    std::uint32_t y;
    std::uint32_t z;
};
static_assert(offsetof(Vec3Bits, x) == 0x0u);
static_assert(offsetof(Vec3Bits, y) == 0x4u);
static_assert(offsetof(Vec3Bits, z) == 0x8u);

namespace effect_particle_frame_compute_perpendicular_vector {

enum class Access : unsigned {
    in_x_r,
    abs_x_w,
    in_y_r,
    abs_y_w,
    in_z_r,
    abs_z_w,
    abs_x_fp_r,
    abs_z_sse_r,
    abs_y_fp_r,
    abs_x_cmp_r,
    x_out_x_w,
    x_in_z_r,
    x_out_y_w,
    x_in_y_r,
    x_out_z_w,
    abs_y_cmp_r,
    y_in_z_r,
    y_out_x_w,
    y_out_y_w,
    y_in_x_r,
    y_out_z_w,
    z_in_y_r,
    z_out_x_w,
    z_in_x_r,
    z_out_y_w,
    z_out_z_w,
};

enum class Outcome : unsigned {
    x_smallest,
    y_smallest,
    z_smallest,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t sp = adapter.enter();
    const std::uint32_t in_ptr = adapter.in_ptr();
    const std::uint32_t out_ptr = adapter.out_ptr();

    const std::uint32_t vx = memory.load32(Access::in_x_r, in_ptr + offsetof(Vec3Bits, x));
    const std::uint32_t ax = adapter.fp_abs_spill_x(vx);
    memory.store32(Access::abs_x_w, sp + 0x0u, ax);
    adapter.fp_pop();

    const std::uint32_t vy = memory.load32(Access::in_y_r, in_ptr + offsetof(Vec3Bits, y));
    const std::uint32_t ay = adapter.fp_abs_spill_y(vy);
    memory.store32(Access::abs_y_w, sp + 0x4u, ay);
    adapter.fp_pop();

    const std::uint32_t vz = memory.load32(Access::in_z_r, in_ptr + offsetof(Vec3Bits, z));
    const std::uint32_t az = adapter.fp_abs_spill_z(vz);
    memory.store32(Access::abs_z_w, sp + 0x8u, az);
    adapter.fp_pop();

    const std::uint32_t ax_fp = memory.load32(Access::abs_x_fp_r, sp + 0x0u);
    adapter.fp_push_abs_x(ax_fp);
    const std::uint32_t az_sse = memory.load32(Access::abs_z_sse_r, sp + 0x8u);
    adapter.sse_load_abs_z(az_sse);
    const std::uint32_t ay_fp = memory.load32(Access::abs_y_fp_r, sp + 0x4u);
    if (!adapter.fp_ay_lt_ax(ay_fp)) {
        const std::uint32_t ax_cmp = memory.load32(Access::abs_x_cmp_r, sp + 0x0u);
        if (!adapter.sse_az_lt(ax_cmp)) {
            const std::uint32_t zero_bits = adapter.zero_xmm0();
            memory.store32(Access::x_out_x_w, out_ptr + offsetof(Vec3Bits, x), zero_bits);
            const std::uint32_t in_z = memory.load32(Access::x_in_z_r, in_ptr + offsetof(Vec3Bits, z));
            memory.store32(Access::x_out_y_w, out_ptr + offsetof(Vec3Bits, y), in_z);
            const std::uint32_t in_y = memory.load32(Access::x_in_y_r, in_ptr + offsetof(Vec3Bits, y));
            const std::uint32_t neg_y = adapter.negate_xmm0(in_y);
            memory.store32(Access::x_out_z_w, out_ptr + offsetof(Vec3Bits, z), neg_y);
            adapter.finish_x();
            return Outcome::x_smallest;
        }
    }

    const std::uint32_t ay_cmp = memory.load32(Access::abs_y_cmp_r, sp + 0x4u);
    const bool z_smaller = adapter.compare_az_lt_ay_and_zero(ay_cmp);
    if (!z_smaller) {
        const std::uint32_t in_z = memory.load32(Access::y_in_z_r, in_ptr + offsetof(Vec3Bits, z));
        const std::uint32_t neg_z = adapter.negate_xmm1(in_z);
        memory.store32(Access::y_out_x_w, out_ptr + offsetof(Vec3Bits, x), neg_z);
        memory.store32(Access::y_out_y_w, out_ptr + offsetof(Vec3Bits, y), adapter.xmm0_bits());
        const std::uint32_t in_x = memory.load32(Access::y_in_x_r, in_ptr + offsetof(Vec3Bits, x));
        memory.store32(Access::y_out_z_w, out_ptr + offsetof(Vec3Bits, z), in_x);
        adapter.finish_y();
        return Outcome::y_smallest;
    }

    const std::uint32_t in_y = memory.load32(Access::z_in_y_r, in_ptr + offsetof(Vec3Bits, y));
    memory.store32(Access::z_out_x_w, out_ptr + offsetof(Vec3Bits, x), in_y);
    const std::uint32_t in_x = memory.load32(Access::z_in_x_r, in_ptr + offsetof(Vec3Bits, x));
    const std::uint32_t neg_x = adapter.negate_xmm1(in_x);
    memory.store32(Access::z_out_y_w, out_ptr + offsetof(Vec3Bits, y), neg_x);
    memory.store32(Access::z_out_z_w, out_ptr + offsetof(Vec3Bits, z), adapter.xmm0_bits());
    adapter.finish_z();
    return Outcome::z_smallest;
}

} // namespace effect_particle_frame_compute_perpendicular_vector
} // namespace halo2::native_effect_particle_frame_compute_perpendicular_vector
