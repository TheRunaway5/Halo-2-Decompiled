#pragma once
// Native TU1.5 Havok swept-sphere broadphase cast wrapper (185670).
// Clamps ray endpoints [origin, origin+delta] against world bounds [ESI+0x60..0x78],
// builds a local ray collector, masks CRT/SSE FP exceptions (32B3D6 / MXCSR),
// invokes the Havok raycast broadphase (315190), restores FP state (32B3C5 / 32B3D6),
// and returns the collector's hit flag in AL.
#include <cstdint>

namespace halo2::native_havok_swept_sphere_cast {

inline constexpr std::uint32_t one_constant = 0x46a0d0u;
inline constexpr std::uint32_t init_fraction_constant = 0x45695cu;
inline constexpr std::uint32_t collector_vtable = 0x45f8d0u;

namespace ray_field {
inline constexpr std::uint32_t from_x = 0x00u;
inline constexpr std::uint32_t from_y = 0x04u;
inline constexpr std::uint32_t from_z = 0x08u;
inline constexpr std::uint32_t delta_x = 0x0cu;
inline constexpr std::uint32_t delta_y = 0x10u;
inline constexpr std::uint32_t delta_z = 0x14u;
inline constexpr std::uint32_t best_fraction = 0x18u;
} // namespace ray_field

namespace world_field {
inline constexpr std::uint32_t min_x = 0x60u;
inline constexpr std::uint32_t min_y = 0x64u;
inline constexpr std::uint32_t min_z = 0x68u;
inline constexpr std::uint32_t max_x = 0x70u;
inline constexpr std::uint32_t max_y = 0x74u;
inline constexpr std::uint32_t max_z = 0x78u;
} // namespace world_field

namespace local {
inline constexpr std::uint32_t collector_vptr = 0x0cu;
inline constexpr std::uint32_t collector_fraction = 0x10u;
inline constexpr std::uint32_t collector_ray = 0x14u;
inline constexpr std::uint32_t collector_context = 0x18u;
inline constexpr std::uint32_t collector_hit = 0x1cu;
inline constexpr std::uint32_t clamped_from_x = 0x20u;
inline constexpr std::uint32_t clamped_from_y = 0x24u;
inline constexpr std::uint32_t clamped_from_z = 0x28u;
inline constexpr std::uint32_t clamped_from_w = 0x2cu;
inline constexpr std::uint32_t clamped_to_x = 0x30u;
inline constexpr std::uint32_t clamped_to_y = 0x34u;
inline constexpr std::uint32_t clamped_to_z_after_push = 0x40u;
inline constexpr std::uint32_t clamped_to_w = 0x3cu;
inline constexpr std::uint32_t collector_pad_flag = 0x40u;
} // namespace local

enum class Access {
    load_one,
    load_delta_x,
    load_delta_y,
    load_delta_z,
    add_from_x,
    add_from_y,
    add_from_z,
    store_collector_fraction,
    load_init_fraction,
    store_pad_flag,
    store_collector_vptr,
    store_collector_ray,
    store_collector_context,
    store_ray_fraction,
    load_from_x,
    load_from_y,
    load_from_z,
    store_from_w,
    store_to_w,
    load_min_x_from,
    store_collector_hit,
    load_max_x_from_cmp,
    load_max_x_from_val,
    store_clamped_from_x,
    load_min_x_to,
    load_max_x_to_cmp,
    load_max_x_to_val,
    store_clamped_to_x,
    load_min_y_from,
    load_max_y_from_cmp,
    load_max_y_from_val,
    store_clamped_from_y,
    load_min_y_to,
    load_max_y_to_cmp,
    load_max_y_to_val,
    load_min_z_from,
    store_clamped_to_y,
    load_max_z_from_cmp,
    load_max_z_from_val,
    store_clamped_from_z,
    load_min_z_to,
    load_max_z_to_cmp,
    load_max_z_to_val,
    store_clamped_to_z,
    store_mxcsr_before,
    load_mxcsr_before,
    store_mxcsr_masked,
    load_mxcsr_masked,
    store_mxcsr_after,
    load_mxcsr_after,
    store_mxcsr_cleared,
    load_mxcsr_cleared,
    load_result_hit,
    count,
};

template<class Memory, class Frame>
void cast_swept_sphere(Memory &memory, Frame &frame, std::uint32_t ray, std::uint32_t context, std::uint32_t world) {
    using enum Access;
    frame.open_frame();
    const auto one_bits = memory.load32(load_one, one_constant);
    frame.set_xmm1(one_bits);
    frame.set_xmm0(memory.load32(load_delta_x, ray + ray_field::delta_x));
    frame.set_xmm2(memory.load32(load_delta_y, ray + ray_field::delta_y));
    frame.set_xmm4(memory.load32(load_delta_z, ray + ray_field::delta_z));
    frame.zero_xmm3();
    frame.add_to_x(memory.load32(add_from_x, ray + ray_field::from_x));
    frame.add_to_y(memory.load32(add_from_y, ray + ray_field::from_y));
    frame.add_to_z(memory.load32(add_from_z, ray + ray_field::from_z));
    frame.clear_cl();
    memory.store32(store_collector_fraction, frame.slot(local::collector_fraction), one_bits);
    const auto init_frac = memory.load32(load_init_fraction, init_fraction_constant);
    frame.set_xmm1(init_frac);
    memory.store8(store_pad_flag, frame.slot(local::collector_pad_flag), 0u);
    memory.store32(store_collector_vptr, frame.slot(local::collector_vptr), collector_vtable);
    memory.store32(store_collector_ray, frame.slot(local::collector_ray), ray);
    memory.store32(store_collector_context, frame.slot(local::collector_context), context);
    memory.store32(store_ray_fraction, ray + ray_field::best_fraction, init_frac);

    frame.set_xmm1(memory.load32(load_from_x, ray + ray_field::from_x));
    frame.set_xmm5(memory.load32(load_from_y, ray + ray_field::from_y));
    frame.set_xmm6(memory.load32(load_from_z, ray + ray_field::from_z));
    memory.store32(store_from_w, frame.slot(local::clamped_from_w), 0u);
    memory.store32(store_to_w, frame.slot(local::clamped_to_w), 0u);

    // Clamp from.x (xmm1)
    frame.compare_from_x_min(memory.load32(load_min_x_from, world + world_field::min_x));
    memory.store8(store_collector_hit, frame.slot(local::collector_hit), 0u);
    if (frame.take_from_x_min()) {
        frame.assign_from_x_min();
    } else if (frame.exceeds_from_x_max(memory.load32(load_max_x_from_cmp, world + world_field::max_x))) {
        frame.set_xmm1(memory.load32(load_max_x_from_val, world + world_field::max_x));
    }
    memory.store32(store_clamped_from_x, frame.slot(local::clamped_from_x), frame.xmm_bits(1u));

    // Clamp to.x (xmm0)
    if (frame.below_to_x_min(memory.load32(load_min_x_to, world + world_field::min_x))) {
        frame.assign_to_x_min();
    } else if (frame.exceeds_to_x_max(memory.load32(load_max_x_to_cmp, world + world_field::max_x))) {
        frame.set_xmm0(memory.load32(load_max_x_to_val, world + world_field::max_x));
    }
    memory.store32(store_clamped_to_x, frame.slot(local::clamped_to_x), frame.xmm_bits(0u));

    // Clamp from.y (xmm5 -> xmm0)
    if (frame.below_from_y_min(memory.load32(load_min_y_from, world + world_field::min_y))) {
        // xmm0 already holds min_y
    } else if (frame.exceeds_from_y_max(memory.load32(load_max_y_from_cmp, world + world_field::max_y))) {
        frame.set_xmm0(memory.load32(load_max_y_from_val, world + world_field::max_y));
    } else {
        frame.assign_from_y_mid();
    }
    memory.store32(store_clamped_from_y, frame.slot(local::clamped_from_y), frame.xmm_bits(0u));

    // Clamp to.y (xmm2) — interleaved with loading min.z for from.z compare
    if (frame.below_to_y_min(memory.load32(load_min_y_to, world + world_field::min_y))) {
        frame.assign_to_y_min();
    } else if (frame.exceeds_to_y_max(memory.load32(load_max_y_to_cmp, world + world_field::max_y))) {
        frame.set_xmm2(memory.load32(load_max_y_to_val, world + world_field::max_y));
    }
    frame.compare_from_z_min(memory.load32(load_min_z_from, world + world_field::min_z));
    memory.store32(store_clamped_to_y, frame.slot(local::clamped_to_y), frame.xmm_bits(2u));

    // Clamp from.z (xmm6 -> xmm0)
    if (frame.take_from_z_min()) {
        // xmm0 already holds min_z
    } else if (frame.exceeds_from_z_max(memory.load32(load_max_z_from_cmp, world + world_field::max_z))) {
        frame.set_xmm0(memory.load32(load_max_z_from_val, world + world_field::max_z));
    } else {
        frame.assign_from_z_mid();
    }
    memory.store32(store_clamped_from_z, frame.slot(local::clamped_from_z), frame.xmm_bits(0u));

    // Clamp to.z (xmm4)
    if (frame.below_to_z_min(memory.load32(load_min_z_to, world + world_field::min_z))) {
        frame.assign_to_z_min();
    } else if (frame.exceeds_to_z_max(memory.load32(load_max_z_to_cmp, world + world_field::max_z))) {
        frame.set_xmm4(memory.load32(load_max_z_to_val, world + world_field::max_z));
    }

    if (!frame.mask_cast_exceptions()) {
        frame.push_controlfp_mask_args();
        memory.store32(store_clamped_to_z, frame.slot(local::clamped_to_z_after_push), frame.xmm_bits(4u));
        frame.call_controlfp_enter();
    }

    memory.store32(store_mxcsr_before, frame.slot(0x10u), frame.get_mxcsr());
    const auto mxcsr_in = memory.load32(load_mxcsr_before, frame.slot(0x10u));
    const auto mxcsr_masked = frame.prepare_broadphase_call(mxcsr_in);
    memory.store32(store_mxcsr_masked, frame.slot(0x0cu), mxcsr_masked);
    frame.set_mxcsr(memory.load32(load_mxcsr_masked, frame.slot(0x0cu)));
    frame.call_broadphase();

    memory.store32(store_mxcsr_after, frame.slot(0x08u), frame.get_mxcsr());
    const auto mxcsr_out = memory.load32(load_mxcsr_after, frame.slot(0x08u));
    const auto mxcsr_cleared = frame.clear_mxcsr_flags(mxcsr_out);
    memory.store32(store_mxcsr_cleared, frame.slot(0x08u), mxcsr_cleared);
    frame.set_mxcsr(memory.load32(load_mxcsr_cleared, frame.slot(0x08u)));

    frame.call_clearfp_and_restore_controlfp();
    (void)memory.load8(load_result_hit, frame.slot(0x24u));
    frame.finish();
}

} // namespace halo2::native_havok_swept_sphere_cast
