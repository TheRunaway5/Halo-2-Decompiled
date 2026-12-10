#pragma once
// Native TU1.5 D3D bitmap surface header builder (1CFE0).
// Computes effective mipmap count via 359D0 and writes it back to [ESI+0x14];
// if renderer device flag [0x515E90] is zero returns true immediately, else
// dispatches D3D header construction by bitmap type [ESI+0x0A]:
//   type 0 -> 158D0 (2D texture), type 1 -> 15A40 (3D volume), else -> 15990 (cubemap).
#include <cstddef>
#include <cstdint>

namespace halo2::native_bitmap_surface_create {

inline constexpr std::uint32_t d3d_device_ready_global = 0x515e90u;
inline constexpr std::uint32_t stack_frame_bytes = 0x0cu;
inline constexpr std::uint32_t create_2d_target = 0x158d0u;
inline constexpr std::uint32_t create_3d_target = 0x15a40u;
inline constexpr std::uint32_t create_cube_target = 0x15990u;

struct BitmapSurfaceLayout {
    std::uint8_t pad_00[0x04];
    std::uint16_t width;        // +0x04
    std::uint16_t height;       // +0x06
    std::uint8_t depth;         // +0x08
    std::uint8_t pad_09;
    std::uint16_t type;         // +0x0A
    std::uint16_t format;       // +0x0C
    std::uint16_t flags;        // +0x0E
    std::uint8_t pad_10[0x04];
    std::uint16_t mipmap_count; // +0x14
    std::uint8_t pad_16[0x3a];
    std::uint32_t d3d_header;   // +0x50
};
static_assert(offsetof(BitmapSurfaceLayout, width) == 0x04u);
static_assert(offsetof(BitmapSurfaceLayout, height) == 0x06u);
static_assert(offsetof(BitmapSurfaceLayout, depth) == 0x08u);
static_assert(offsetof(BitmapSurfaceLayout, type) == 0x0au);
static_assert(offsetof(BitmapSurfaceLayout, format) == 0x0cu);
static_assert(offsetof(BitmapSurfaceLayout, flags) == 0x0eu);
static_assert(offsetof(BitmapSurfaceLayout, mipmap_count) == 0x14u);
static_assert(offsetof(BitmapSurfaceLayout, d3d_header) == 0x50u);

struct bitmap_surface_create {
    enum class Access : unsigned {
        height_read,
        flags_lo_read,
        depth_read,
        width_read,
        local_height_write,
        format_read,
        max_mips_read,
        local_linear_write,
        local_depth_write,
        d3d_header_zero_write,
        local_height_arg_read,
        mipmap_count_write,
        d3d_ready_read,
        type_read,
        type1_depth_read,
        type1_height_read,
        type0_height_read,
        type0_linear_read,
    };

    enum class Outcome : unsigned {
        device_not_ready_ok,
        created_2d_surface,
        created_3d_volume,
        created_cubemap_surface,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t bmp = frame.sub_stack_and_get_esi();
        const std::uint32_t height = memory.load16(height_read, bmp + offsetof(BitmapSurfaceLayout, height));
        const std::uint32_t flags_lo = memory.load8(flags_lo_read, bmp + offsetof(BitmapSurfaceLayout, flags));
        const std::uint32_t depth = memory.load8(depth_read, bmp + offsetof(BitmapSurfaceLayout, depth));
        frame.push_ebx();
        (void)memory.load16(width_read, bmp + offsetof(BitmapSurfaceLayout, width));
        memory.store16(local_height_write, frame.esp_off(8u), height & 0xffffu);
        frame.push_ebp();
        (void)memory.load16(format_read, bmp + offsetof(BitmapSurfaceLayout, format));
        frame.shift_linear_flag_and_zero_edx(flags_lo);
        const std::uint32_t max_mips = memory.load16(max_mips_read, bmp + offsetof(BitmapSurfaceLayout, mipmap_count));
        const std::uint32_t lin = frame.mask_linear_and_push_edi();
        memory.store8(local_linear_write, frame.esp_off(0x14u), lin & 0xffu);
        memory.store8(local_depth_write, frame.esp_off(0x0fu), depth & 0xffu);
        const std::uint32_t hdr_ptr = frame.set_edi_d3d_header(bmp);
        memory.store32(d3d_header_zero_write, hdr_ptr, 0u);

        frame.push_mips_and_linear_args(max_mips, depth);
        const std::uint32_t h_arg = memory.load32(local_height_arg_read, frame.esp_off(0x18u));
        const std::uint32_t mips = frame.call_mipmap_count(h_arg);
        memory.store16(mipmap_count_write, bmp + offsetof(BitmapSurfaceLayout, mipmap_count), mips & 0xffffu);

        const std::uint32_t ready = memory.load32(d3d_ready_read, d3d_device_ready_global);
        if (!frame.test_nonzero32(ready)) {
            frame.finish_not_ready();
            return Outcome::device_not_ready_ok;
        }

        const std::uint32_t btype = memory.load16(type_read, bmp + offsetof(BitmapSurfaceLayout, type));
        const int kind = frame.classify_bitmap_type(btype);
        if (kind == 0) {
            const std::uint32_t h16 = memory.load16(type0_height_read, frame.esp_off(0x10u));
            frame.push_2d_args(h16, mips);
            (void)memory.load8(type0_linear_read, frame.esp_off(0x24u));
            frame.call_create_2d_and_finish();
            return Outcome::created_2d_surface;
        }
        if (kind == 1) {
            const std::uint32_t d8 = memory.load8(type1_depth_read, frame.esp_off(0x0fu));
            const std::uint32_t h16 = memory.load16(type1_height_read, frame.esp_off(0x10u));
            frame.call_create_3d_and_finish(d8, h16, mips);
            return Outcome::created_3d_volume;
        }
        frame.call_create_cube_and_finish(mips);
        return Outcome::created_cubemap_surface;
    }
};

} // namespace halo2::native_bitmap_surface_create
