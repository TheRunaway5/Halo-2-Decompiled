#pragma once
// Native TU1.5 effect light distance fade calculation (C2A80).
// Computes 1.0f - clamp((|light_pos - camera_pos| - light_radius - table[idx])
// / max(range_scale, min_range), 0.0f, 1.0f), spilling the distance excess
// back into the light_radius stack argument slot.
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_light_fade {

inline constexpr std::uint32_t min_range_global = 0x46a178u;
inline constexpr std::uint32_t unit_one_global = 0x46a0d0u;
inline constexpr std::uint32_t camera_pos_global = 0x4c65c0u;

struct Vec3Layout {
    float x; // +0x00
    float y; // +0x04
    float z; // +0x08
};
static_assert(offsetof(Vec3Layout, x) == 0x00u);
static_assert(offsetof(Vec3Layout, y) == 0x04u);
static_assert(offsetof(Vec3Layout, z) == 0x08u);

struct LightFadeStackArgsLayout {
    std::uint32_t return_address; // +0x00
    float light_radius;           // +0x04 (overwritten with spilled excess)
    std::uint32_t table_ptr;      // +0x08
};
static_assert(offsetof(LightFadeStackArgsLayout, light_radius) == 0x04u);
static_assert(offsetof(LightFadeStackArgsLayout, table_ptr) == 0x08u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct effect_light_fade {
    enum class Access : unsigned {
        light_pos_x,
        min_range_read,
        camera_pos_x,
        light_pos_y,
        camera_pos_y,
        light_pos_z,
        table_ptr_arg,
        camera_pos_z,
        light_radius_arg,
        table_offset_read,
        excess_spill_write,
        excess_reload,
        unit_one_read,
    };

    enum class Outcome : unsigned {
        clamped_below_gt_min,
        clamped_below_le_min,
        clamped_above_gt_min,
        clamped_above_le_min,
        interpolated_gt_min,
        interpolated_le_min,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t light_pos, std::uint32_t table_index) {
        using enum Access;

        const std::uint32_t px = memory.load32(light_pos_x, at(light_pos, offsetof(Vec3Layout, x)));
        frame.push_x87_single(px);

        const std::uint32_t min_range_bits = memory.load32(min_range_read, min_range_global);
        const bool range_gt_min = frame.compare_range_gt_min(min_range_bits);

        const std::uint32_t cx = memory.load32(camera_pos_x, at(camera_pos_global, offsetof(Vec3Layout, x)));
        frame.sub_x87_single(cx);

        const std::uint32_t py = memory.load32(light_pos_y, at(light_pos, offsetof(Vec3Layout, y)));
        frame.push_x87_single(py);
        frame.copy_range_to_xmm0();

        const std::uint32_t cy = memory.load32(camera_pos_y, at(camera_pos_global, offsetof(Vec3Layout, y)));
        frame.sub_x87_single(cy);

        const std::uint32_t pz = memory.load32(light_pos_z, at(light_pos, offsetof(Vec3Layout, z)));
        frame.push_x87_single(pz);

        const std::uint32_t table_ptr = memory.load32(table_ptr_arg, frame.table_ptr_addr());

        const std::uint32_t cz = memory.load32(camera_pos_z, at(camera_pos_global, offsetof(Vec3Layout, z)));
        frame.sub_x87_single(cz);

        frame.compute_distance_x87();

        const std::uint32_t radius_bits = memory.load32(light_radius_arg, frame.radius_arg_addr());
        frame.sub_x87_single(radius_bits);

        const std::uint32_t table_off_bits = memory.load32(table_offset_read, table_ptr + table_index * 4u);
        frame.sub_x87_single(table_off_bits);

        const std::uint32_t excess_bits = frame.spill_excess_x87();
        memory.store32(excess_spill_write, frame.radius_arg_addr(), excess_bits);
        frame.pop_x87();

        if (!range_gt_min) {
            frame.select_min_into_xmm0();
        }

        const std::uint32_t reloaded_excess = memory.load32(excess_reload, frame.radius_arg_addr());
        const bool below_zero = frame.divide_and_test_below_zero(reloaded_excess);
        (void)memory.load32(unit_one_read, unit_one_global);

        if (below_zero) {
            frame.finish_clamped_below();
            return range_gt_min ? Outcome::clamped_below_gt_min : Outcome::clamped_below_le_min;
        }

        const bool above_one = frame.recompute_and_test_above_one();
        if (above_one) {
            frame.finish_clamped_above();
            return range_gt_min ? Outcome::clamped_above_gt_min : Outcome::clamped_above_le_min;
        }

        frame.finish_interpolated();
        return range_gt_min ? Outcome::interpolated_gt_min : Outcome::interpolated_le_min;
    }
};

} // namespace halo2::native_effect_light_fade
