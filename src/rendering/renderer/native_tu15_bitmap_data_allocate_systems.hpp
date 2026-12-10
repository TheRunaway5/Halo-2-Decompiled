#pragma once
// Native TU1.5 bitmap descriptor & pixel buffer allocator (1383C0).
// Allocates a 0x74-byte BitmapDataLayout via 33B3AC, zeroes it, writes the
// 'bitm' signature and dimensions/format/flags (including power-of-2, DXT
// compressed, and palettized bits), and unless bit 11 (0x800) is set, computes
// pixel byte size via 138F70 and allocates the backing pixel buffer via 33B3AC.
#include <cstddef>
#include <cstdint>

namespace halo2::native_bitmap_data_allocate {

inline constexpr std::uint32_t bitmap_signature = 0x6269746du; // 'bitm'
inline constexpr std::uint32_t bitmap_struct_bytes = 0x74u;
inline constexpr std::uint32_t bitmap_struct_dwords = 0x1du;
inline constexpr std::uint32_t alloc_flags = 0x101000u;
inline constexpr std::uint32_t alloc_alignment = 4u;
inline constexpr std::uint32_t base_bitmap_flag = 0x100u;
inline constexpr std::uint32_t skip_pixels_flag_bit = 0x800u;
inline constexpr std::uint32_t dxt_format_min = 0x0eu;
inline constexpr std::uint32_t dxt_format_max = 0x10u;
inline constexpr std::uint32_t palettized_format = 0x11u;
inline constexpr std::uint32_t stack_cleanup_bytes = 16u;

inline constexpr std::uint32_t alloc_fail_log_target = 0x2dbc2eu;
inline constexpr std::uint32_t pixel_size_target = 0x138f70u;

struct BitmapDataLayout {
    std::uint32_t signature;   // +0x00
    std::uint16_t width;       // +0x04
    std::uint16_t height;      // +0x06
    std::uint8_t depth;        // +0x08
    std::uint8_t pad_09;
    std::uint16_t type;        // +0x0A
    std::uint16_t format;      // +0x0C
    std::uint16_t flags;       // +0x0E
    std::uint8_t pad_10[0x04];
    std::uint16_t mipmap_count;// +0x14
    std::uint8_t pad_16[0x3e];
    std::uint32_t pixels;      // +0x54
};
static_assert(offsetof(BitmapDataLayout, signature) == 0x00u);
static_assert(offsetof(BitmapDataLayout, width) == 0x04u);
static_assert(offsetof(BitmapDataLayout, height) == 0x06u);
static_assert(offsetof(BitmapDataLayout, depth) == 0x08u);
static_assert(offsetof(BitmapDataLayout, type) == 0x0au);
static_assert(offsetof(BitmapDataLayout, format) == 0x0cu);
static_assert(offsetof(BitmapDataLayout, flags) == 0x0eu);
static_assert(offsetof(BitmapDataLayout, mipmap_count) == 0x14u);
static_assert(offsetof(BitmapDataLayout, pixels) == 0x54u);

struct bitmap_data_allocate {
    enum class Access : unsigned {
        arg_height_read,
        arg_format_read,
        struct_zero_write,
        arg_mips_read,
        arg_flags_read,
        field_mips_write,
        field_type_write,
        field_width_write,
        field_sig_write,
        field_height_write,
        field_depth_write,
        field_format_write,
        field_flags_init_write,
        field_flags_pow2_write,
        field_flags_dxt_read,
        field_flags_dxt_write,
        field_flags_pal_read,
        field_flags_pal_write,
        field_pixels_zero_write,
        field_pixels_alloc_write,
    };

    enum class Outcome : unsigned {
        header_alloc_failed,
        skip_pixels_pow2_uncomp,
        pixels_allocated_dxt,
        pixels_allocated_palettized,
        pixel_alloc_failed_non_pow2,
        backward_zero_fill,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.push_ebx_ebp();
        const std::uint32_t height = memory.load16(arg_height_read, frame.esp_off(0x0cu));
        const std::uint32_t bmp = frame.alloc_header_struct(height);
        if (!frame.test_nonnull_esi(bmp)) {
            frame.call_fail_log_and_finish_null();
            return Outcome::header_alloc_failed;
        }

        const std::uint32_t fmt = memory.load16(arg_format_read, frame.esp_off(0x18u));
        const bool backward = frame.direction_backward();
        const std::uint32_t step = backward ? 0xfffffffcu : 4u;
        std::uint32_t dst = frame.begin_struct_zero(bmp);
        for (std::uint32_t left = bitmap_struct_dwords; left > 0u; --left) {
            memory.store32(struct_zero_write, dst, 0u);
            dst += step;
            frame.step_stosd(dst, left - 1u);
        }

        const std::uint32_t mips = memory.load16(arg_mips_read, frame.esp_off(0x18u));
        const std::uint32_t flags_in = memory.load32(arg_flags_read, frame.esp_off(0x20u));
        memory.store16(field_mips_write, bmp + offsetof(BitmapDataLayout, mipmap_count), mips & 0xffffu);
        const std::uint32_t width = frame.widen_width_ecx();
        memory.store16(field_type_write, bmp + offsetof(BitmapDataLayout, type), 0u);
        memory.store16(field_width_write, bmp + offsetof(BitmapDataLayout, width), width & 0xffffu);
        const std::uint32_t base_flags = frame.or_base_flag_and_test_width_pow2(flags_in);
        const bool width_pow2 = frame.last_zf();

        memory.store32(field_sig_write, bmp + offsetof(BitmapDataLayout, signature), bitmap_signature);
        memory.store16(field_height_write, bmp + offsetof(BitmapDataLayout, height), height & 0xffffu);
        memory.store8(field_depth_write, bmp + offsetof(BitmapDataLayout, depth), 1u);
        memory.store16(field_format_write, bmp + offsetof(BitmapDataLayout, format), fmt & 0xffffu);
        memory.store16(field_flags_init_write, bmp + offsetof(BitmapDataLayout, flags), base_flags & 0xffffu);

        bool both_pow2 = false;
        if (width_pow2 && frame.test_height_pow2(height)) {
            both_pow2 = true;
            const std::uint32_t pow2_flags = frame.or_pow2_flag();
            memory.store16(field_flags_pow2_write, bmp + offsetof(BitmapDataLayout, flags), pow2_flags & 0xffffu);
        }

        bool is_dxt = false;
        if (frame.is_dxt_format(fmt)) {
            is_dxt = true;
            const std::uint32_t cur_lo = memory.load8(field_flags_dxt_read, bmp + offsetof(BitmapDataLayout, flags));
            const std::uint32_t next_lo = frame.or_flag_byte(cur_lo, 2u);
            memory.store8(field_flags_dxt_write, bmp + offsetof(BitmapDataLayout, flags), next_lo);
        }

        bool is_pal = false;
        if (frame.is_palettized_format(fmt)) {
            is_pal = true;
            const std::uint32_t cur_lo = memory.load8(field_flags_pal_read, bmp + offsetof(BitmapDataLayout, flags));
            const std::uint32_t next_lo = frame.or_flag_byte(cur_lo, 4u);
            memory.store8(field_flags_pal_write, bmp + offsetof(BitmapDataLayout, flags), next_lo);
        }

        const bool skip_pixels = frame.test_skip_pixels_flag(flags_in);
        memory.store32(field_pixels_zero_write, bmp + offsetof(BitmapDataLayout, pixels), 0u);
        frame.set_eax_bmp(bmp);

        bool pixel_alloc_failed = false;
        if (!skip_pixels) {
            const std::uint32_t pix = frame.alloc_pixel_buffer();
            if (!frame.test_nonnull_edi(pix)) {
                pixel_alloc_failed = true;
                frame.call_fail_log_pixels();
            }
            memory.store32(field_pixels_alloc_write, bmp + offsetof(BitmapDataLayout, pixels), pix);
            frame.set_eax_bmp(bmp);
        }

        frame.finish_allocated();
        if (backward) return Outcome::backward_zero_fill;
        if (skip_pixels) return Outcome::skip_pixels_pow2_uncomp;
        if (pixel_alloc_failed) return Outcome::pixel_alloc_failed_non_pow2;
        if (is_dxt) return Outcome::pixels_allocated_dxt;
        if (is_pal) return Outcome::pixels_allocated_palettized;
        return both_pow2 ? Outcome::skip_pixels_pow2_uncomp : Outcome::pixel_alloc_failed_non_pow2;
    }
};

} // namespace halo2::native_bitmap_data_allocate
