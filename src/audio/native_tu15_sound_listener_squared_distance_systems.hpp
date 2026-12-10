#pragma once
// Native TU1.5 sound-to-listener squared distance query (12A930).
// Evaluates squared distance from a sound instance (ECX) to listener slot EDX:
//   - packed mode 0: 0.0f (UI / non-positioned)
//   - packed mode 1, shape 0: 3D Euclidean squared distance to listener
//   - packed mode 1, shape != 0: vertical cylinder Z-range check, returning 2D
//     XY squared distance when inside [0, cylinder_height] or far sentinel
//     [0x45695C] when outside
//   - other packed modes: x87 3D Euclidean vector length sqrt(x^2+y^2+z^2).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_listener_squared_distance {

inline constexpr std::uint32_t sound_globals_ptr_global = 0x4f2c50u;
inline constexpr std::uint32_t far_distance_sentinel_global = 0x45695cu;
inline constexpr std::uint32_t listener_array_offset = 0x88u;
inline constexpr std::uint32_t listener_entry_stride = 0x48u;

struct SoundSpatialParamsLayout {
    std::uint8_t pad_00[0x02];
    std::int8_t shape_type;
    std::uint8_t mode_packed;
    std::uint8_t pad_04[0x08];
    std::uint32_t pos_x;
    std::uint32_t pos_y;
    std::uint32_t pos_z;
    std::uint8_t pad_18[0x18];
    std::uint32_t cylinder_height;
};
static_assert(offsetof(SoundSpatialParamsLayout, shape_type) == 0x02u);
static_assert(offsetof(SoundSpatialParamsLayout, mode_packed) == 0x03u);
static_assert(offsetof(SoundSpatialParamsLayout, pos_x) == 0x0cu);
static_assert(offsetof(SoundSpatialParamsLayout, pos_y) == 0x10u);
static_assert(offsetof(SoundSpatialParamsLayout, pos_z) == 0x14u);
static_assert(offsetof(SoundSpatialParamsLayout, cylinder_height) == 0x30u);

struct ListenerEntryLayout {
    std::uint8_t pad_00[0x30];
    std::uint32_t pos_x;
    std::uint32_t pos_y;
    std::uint32_t pos_z;
};
static_assert(offsetof(ListenerEntryLayout, pos_x) == 0x30u);
static_assert(offsetof(ListenerEntryLayout, pos_y) == 0x34u);
static_assert(offsetof(ListenerEntryLayout, pos_z) == 0x38u);

struct sound_listener_squared_distance {
    enum class Access : unsigned {
        mode_byte_read,
        vec_z_read,
        vec_y_read,
        vec_x_read,
        local_len_write,
        local_len_read,
        sound_globals_read,
        listener_z_read,
        sound_z_read,
        shape_type_read,
        cyl_height_cmp_read,
        cyl_height_load_read,
        cyl_sound_y_read,
        cyl_listener_y_read,
        cyl_sound_x_read,
        cyl_listener_x_read,
        far_dist_read,
        pt_listener_y_read,
        pt_sound_y_read,
        pt_listener_x_read,
        pt_sound_x_read,
    };

    enum class Outcome : unsigned {
        mode_zero_distance,
        mode_other_vector_length,
        point_3d_squared_distance,
        cylinder_xy_squared_distance,
        cylinder_out_of_height,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t sound = frame.prologue_push_ecx();
        const std::uint32_t mode_raw = memory.load8(
            mode_byte_read, sound + offsetof(SoundSpatialParamsLayout, mode_packed));
        const int mode_kind = frame.decode_mode_kind(mode_raw);
        if (mode_kind == 0) {
            frame.finish_zero_distance();
            return Outcome::mode_zero_distance;
        }
        if (mode_kind != 1) {
            const std::uint32_t z = memory.load32(vec_z_read, sound + offsetof(SoundSpatialParamsLayout, pos_z));
            frame.x87_push_float(z);
            const std::uint32_t y = memory.load32(vec_y_read, sound + offsetof(SoundSpatialParamsLayout, pos_y));
            frame.x87_push_float(y);
            const std::uint32_t x = memory.load32(vec_x_read, sound + offsetof(SoundSpatialParamsLayout, pos_x));
            const std::uint32_t len_bits = frame.x87_vector_length_spill(x);
            memory.store32(local_len_write, frame.esp_off(0u), len_bits);
            (void)memory.load32(local_len_read, frame.esp_off(0u));
            frame.finish_vector_length();
            return Outcome::mode_other_vector_length;
        }

        const std::uint32_t globals = memory.load32(sound_globals_read, sound_globals_ptr_global);
        const std::uint32_t listener_off = frame.scale_listener_index_x9();
        (void)memory.load32(listener_z_read, globals + listener_array_offset + listener_off + offsetof(ListenerEntryLayout, pos_z));
        const std::uint32_t sz = memory.load32(sound_z_read, sound + offsetof(SoundSpatialParamsLayout, pos_z));
        const std::uint32_t listener = frame.sub_z_and_compute_listener_ptr(sz, globals, listener_off);

        const std::uint32_t shape_raw = memory.load8(
            shape_type_read, sound + offsetof(SoundSpatialParamsLayout, shape_type));
        if (frame.is_point_shape(shape_raw)) {
            (void)memory.load32(pt_listener_y_read, listener + offsetof(ListenerEntryLayout, pos_y));
            const std::uint32_t sy = memory.load32(pt_sound_y_read, sound + offsetof(SoundSpatialParamsLayout, pos_y));
            frame.sub_pt_y(sy);
            (void)memory.load32(pt_listener_x_read, listener + offsetof(ListenerEntryLayout, pos_x));
            const std::uint32_t sx = memory.load32(pt_sound_x_read, sound + offsetof(SoundSpatialParamsLayout, pos_x));
            frame.finish_point_3d(sx);
            return Outcome::point_3d_squared_distance;
        }

        if (frame.cyl_dz_nonnegative()) {
            const std::uint32_t h_cmp = memory.load32(
                cyl_height_cmp_read, sound + offsetof(SoundSpatialParamsLayout, cylinder_height));
            if (frame.cyl_dz_above_height(h_cmp)) {
                (void)memory.load32(
                    cyl_height_load_read, sound + offsetof(SoundSpatialParamsLayout, cylinder_height));
            } else {
                frame.cyl_set_clamped_to_dz();
            }
        }
        if (frame.cyl_is_out_of_height()) {
            (void)memory.load32(far_dist_read, far_distance_sentinel_global);
            frame.finish_cylinder_far();
            return Outcome::cylinder_out_of_height;
        }

        (void)memory.load32(cyl_sound_y_read, sound + offsetof(SoundSpatialParamsLayout, pos_y));
        const std::uint32_t ly = memory.load32(cyl_listener_y_read, listener + offsetof(ListenerEntryLayout, pos_y));
        frame.sub_cyl_y(ly);
        (void)memory.load32(cyl_sound_x_read, sound + offsetof(SoundSpatialParamsLayout, pos_x));
        const std::uint32_t lx = memory.load32(cyl_listener_x_read, listener + offsetof(ListenerEntryLayout, pos_x));
        frame.finish_cylinder_xy(lx);
        return Outcome::cylinder_xy_squared_distance;
    }
};

} // namespace halo2::native_sound_listener_squared_distance
