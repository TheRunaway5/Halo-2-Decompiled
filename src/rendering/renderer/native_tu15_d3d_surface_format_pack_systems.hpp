#pragma once
// Native TU1.5 Xbox D3D surface format descriptor packer (1D6D0).
// Packs EAX (format high byte), CL (format variant flag), DL (linear flag),
// and stack width/height ([ESP+4], [ESP+8]) into the 32-bit NV2A D3DSurface
// format register word returned in EAX (stdcall RET 8).
#include <cstdint>

namespace halo2::native_d3d_surface_format_pack {

inline constexpr std::uint32_t linear_variant_delta = 0x1cu;
inline constexpr std::uint32_t linear_base_format = 0x12u;
inline constexpr std::uint32_t swizzled_variant_delta = 0x28u;
inline constexpr std::uint32_t swizzled_base_format = 0x06u;
inline constexpr std::uint32_t surface_descriptor_low_byte = 0x29u;
inline constexpr std::uint32_t stack_cleanup_bytes = 8u;

struct d3d_surface_format_pack {
    enum class Access : unsigned {
        height_arg_read,
        width_arg_read,
    };

    enum class Outcome : unsigned {
        linear_format,
        swizzled_small,
        swizzled_scaled_w_only,
        swizzled_scaled_h_only,
        swizzled_scaled_both,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const bool is_linear = frame.test_linear_and_push_ebx();
        const std::uint32_t height = memory.load32(height_arg_read, frame.esp_off(0x0cu));
        frame.push_edi();
        const std::uint32_t width = memory.load32(width_arg_read, frame.esp_off(0x0cu));

        if (is_linear) {
            frame.compute_linear_fmt_byte();
        } else {
            frame.compute_swizzled_fmt_byte();
        }
        frame.pack_base_format();

        if (frame.retest_linear()) {
            frame.finish_linear();
            return Outcome::linear_format;
        }

        const bool scale_w = frame.begin_swizzle_dim_log2(width);
        if (scale_w) {
            frame.compute_log2_width(width);
        }
        const bool scale_h = frame.needs_log2_height(height);
        if (scale_h) {
            frame.compute_log2_height(height);
        }
        frame.finish_swizzled();

        if (scale_w && scale_h) return Outcome::swizzled_scaled_both;
        if (scale_w) return Outcome::swizzled_scaled_w_only;
        if (scale_h) return Outcome::swizzled_scaled_h_only;
        return Outcome::swizzled_small;
    }
};

} // namespace halo2::native_d3d_surface_format_pack
