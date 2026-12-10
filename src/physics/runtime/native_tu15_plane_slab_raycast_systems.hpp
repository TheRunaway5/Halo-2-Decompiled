#pragma once
// Native TU1.5 convex plane-slab raycast (307B50).
// Clips a ray [from, to] against a shape's array of plane equations (ax+by+cz+d)
// in reverse index order, narrowing [t_min, t_max] in x87 and publishing the
// entry plane normal, fraction, feature=-1, and hit flag on a positive hit.
#include <cstdint>

namespace halo2::native_plane_slab_raycast {

inline constexpr std::uint32_t zero_constant = 0x46a0e8u;
inline constexpr std::uint32_t neg_one_bits = 0xbf800000u;
inline constexpr std::uint32_t no_feature = 0xffffffffu;

namespace shape_field {
inline constexpr std::uint32_t planes = 0xd4u;
inline constexpr std::uint32_t plane_count = 0xd8u;
} // namespace shape_field

namespace ray_field {
inline constexpr std::uint32_t from = 0x00u;
inline constexpr std::uint32_t to = 0x10u;
} // namespace ray_field

namespace result_field {
inline constexpr std::uint32_t normal = 0x00u;
inline constexpr std::uint32_t feature = 0x10u;
inline constexpr std::uint32_t fraction = 0x14u;
} // namespace result_field

namespace local {
inline constexpr std::uint32_t d_from = 0x10u;
inline constexpr std::uint32_t t_min = 0x14u;
inline constexpr std::uint32_t d_to = 0x18u;
inline constexpr std::uint32_t t_max = 0x1cu;
inline constexpr std::uint32_t initial_normal = 0x20u;
} // namespace local

namespace arg {
inline constexpr std::uint32_t hit_out = 0x08u;
inline constexpr std::uint32_t ray = 0x0cu;
inline constexpr std::uint32_t result = 0x10u;
} // namespace arg

enum class Access {
    plane_count,
    result_arg,
    initial_fraction,
    init_t_min,
    init_t_max,
    ray_arg,
    ray_from,
    ray_to,
    planes_ptr,
    init_normal,
    plane_load,
    store_d_from,
    load_d_from_cmp,
    load_zero_from,
    store_d_to,
    load_d_to_cmp,
    load_zero_to,
    enter_d_from_a,
    enter_d_to,
    enter_d_from_b,
    enter_t_min_load,
    enter_t_min_store,
    exit_d_from_a,
    exit_d_to,
    exit_d_from_b,
    exit_t_max_load,
    exit_t_max_store,
    slab_t_max_load,
    slab_t_min_load,
    final_t_min_load,
    final_zero_load,
    miss_hit_out_arg,
    miss_hit_out_store,
    hit_t_min_load,
    hit_out_arg,
    hit_normal_store,
    hit_fraction_store,
    hit_feature_store,
    hit_out_store,
    count,
};

template<class Memory, class Frame>
void raycast(Memory &memory, Frame &frame, std::uint32_t shape) {
    using enum Access;
    frame.open_frame();
    const auto last_index = frame.decrement_count(memory.load32(plane_count, shape + shape_field::plane_count));
    frame.save_callees();
    const auto result = memory.load32(result_arg, frame.arg(arg::result));
    const auto initial_max = memory.load32(initial_fraction, result + result_field::fraction);
    memory.store32(init_t_min, frame.local(local::t_min), neg_one_bits);
    memory.store32(init_t_max, frame.local(local::t_max), initial_max);

    auto finish_miss = [&]() {
        const auto hit_out = memory.load32(miss_hit_out_arg, frame.arg(arg::hit_out));
        memory.store8(miss_hit_out_store, hit_out, 0u);
        frame.finish_miss();
    };

    if (frame.no_planes()) {
        finish_miss();
        return;
    }

    const auto ray = memory.load32(ray_arg, frame.arg(arg::ray));
    frame.set_ray_from(memory.load128(ray_from, ray + ray_field::from));
    frame.set_ray_to(memory.load128(ray_to, ray + ray_field::to));
    const auto planes = memory.load32(planes_ptr, shape + shape_field::planes);
    frame.set_normal(memory.load128(init_normal, frame.local(local::initial_normal)));
    auto cursor = frame.initial_plane_cursor(planes, last_index);
    auto index = last_index;

    for (;;) {
        const auto plane = memory.load128(plane_load, cursor);
        const auto d_from_bits = frame.eval_d_from(plane);
        const auto d_from_slot = frame.publish_d_from_slot();
        memory.store32(store_d_from, d_from_slot, d_from_bits);
        frame.push_x87(memory.load32(load_d_from_cmp, frame.local(local::d_from)));
        frame.compare_x87_pop(memory.load32(load_zero_from, zero_constant));

        const auto d_to_bits = frame.eval_d_to();
        const auto d_to_slot = frame.publish_d_to_slot();
        memory.store32(store_d_to, d_to_slot, d_to_bits);
        frame.push_x87(memory.load32(load_d_to_cmp, frame.local(local::d_to)));
        frame.capture_x87_status();
        frame.compare_x87_pop(memory.load32(load_zero_to, zero_constant));

        const bool from_outside = frame.from_nonnegative_and_capture_to();
        bool check_slab = true;
        if (from_outside) {
            if (frame.to_also_nonnegative()) {
                finish_miss();
                return;
            }
            frame.push_x87(memory.load32(enter_d_from_a, frame.local(local::d_from)));
            frame.sub_x87(memory.load32(enter_d_to, frame.local(local::d_to)));
            frame.rdiv_x87(memory.load32(enter_d_from_b, frame.local(local::d_from)));
            frame.push_x87(memory.load32(enter_t_min_load, frame.local(local::t_min)));
            if (frame.should_update_enter()) {
                memory.store32(enter_t_min_store, frame.local(local::t_min), frame.spill_x87());
                frame.pop_x87();
                frame.capture_hit_normal();
            } else {
                frame.pop_x87();
            }
        } else {
            if (frame.to_also_negative()) {
                check_slab = false;
            } else {
                frame.push_x87(memory.load32(exit_d_from_a, frame.local(local::d_from)));
                frame.sub_x87(memory.load32(exit_d_to, frame.local(local::d_to)));
                frame.rdiv_x87(memory.load32(exit_d_from_b, frame.local(local::d_from)));
                frame.push_x87(memory.load32(exit_t_max_load, frame.local(local::t_max)));
                if (frame.should_update_exit()) {
                    memory.store32(exit_t_max_store, frame.local(local::t_max), frame.spill_x87());
                    frame.pop_x87();
                } else {
                    frame.pop_x87();
                }
            }
        }

        if (check_slab) {
            frame.push_x87(memory.load32(slab_t_max_load, frame.local(local::t_max)));
            frame.compare_x87_pop(memory.load32(slab_t_min_load, frame.local(local::t_min)));
            if (frame.slab_is_empty()) {
                finish_miss();
                return;
            }
        }

        if (!frame.step_plane(index, cursor)) break;
    }

    frame.push_x87(memory.load32(final_t_min_load, frame.local(local::t_min)));
    frame.compare_x87_pop(memory.load32(final_zero_load, zero_constant));
    if (!frame.has_hit()) {
        finish_miss();
        return;
    }

    const auto fraction = memory.load32(hit_t_min_load, frame.local(local::t_min));
    const auto hit_out = memory.load32(hit_out_arg, frame.arg(arg::hit_out));
    memory.store128(hit_normal_store, result + result_field::normal, frame.hit_normal());
    memory.store32(hit_fraction_store, result + result_field::fraction, fraction);
    memory.store32(hit_feature_store, result + result_field::feature, no_feature);
    frame.restore_result_register();
    memory.store8(hit_out_store, hit_out, 1u);
    frame.finish_hit();
}

} // namespace halo2::native_plane_slab_raycast
