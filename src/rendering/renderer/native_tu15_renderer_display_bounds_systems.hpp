#pragma once
// Native TU1.5 renderer display bounds and safe-frame initializer (16A10).
// Scales base display width [0x46A290] and height [0x46A28C] by XMM0, stores
// full display bounds at 0x4922AA..0x4922B1, and stores safe-frame inset
// bounds at 0x4922B2..0x4922B9 using margins (ECX=vertical, EDX=horizontal).
#include <cstdint>

namespace halo2::native_renderer_display_bounds {

inline constexpr std::uint32_t base_height_global = 0x46a28cu;
inline constexpr std::uint32_t base_width_global = 0x46a290u;
inline constexpr std::uint32_t bounds_top_global = 0x4922aau;
inline constexpr std::uint32_t bounds_left_global = 0x4922acu;
inline constexpr std::uint32_t bounds_bottom_global = 0x4922aeu;
inline constexpr std::uint32_t bounds_right_global = 0x4922b0u;
inline constexpr std::uint32_t safe_top_global = 0x4922b2u;
inline constexpr std::uint32_t safe_left_global = 0x4922b4u;
inline constexpr std::uint32_t safe_bottom_global = 0x4922b6u;
inline constexpr std::uint32_t safe_right_global = 0x4922b8u;

struct renderer_display_bounds {
    enum class Access : unsigned {
        bounds_left_write,
        bounds_top_write,
        base_width_read,
        base_height_read,
        bounds_right_write,
        bounds_right_reload,
        bounds_bottom_write,
        safe_right_write,
        safe_left_write,
        safe_top_write,
        safe_bottom_write,
    };

    enum class Outcome : unsigned {
        initialized,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t v_margin, std::uint32_t h_margin) {
        using enum Access;

        frame.zero_eax();
        memory.store16(bounds_left_write, bounds_left_global, 0u);
        memory.store16(bounds_top_write, bounds_top_global, 0u);
        frame.copy_scale_to_xmm1();

        const std::uint32_t width_bits = memory.load32(base_width_read, base_width_global);
        frame.mul_width(width_bits);
        const std::uint32_t height_bits = memory.load32(base_height_read, base_height_global);
        frame.mul_height(height_bits);

        frame.push_esi();
        const std::uint32_t right_i = frame.trunc_width();
        memory.store16(bounds_right_write, bounds_right_global, right_i & 0xffffu);
        const std::uint32_t right_dw = memory.load32(bounds_right_reload, bounds_right_global);
        const std::uint32_t bottom_i = frame.trunc_height();
        const std::uint32_t safe_right = frame.sub_horizontal(right_dw, h_margin);
        memory.store16(bounds_bottom_write, bounds_bottom_global, bottom_i & 0xffffu);
        const std::uint32_t safe_bottom = frame.sub_vertical(bottom_i, v_margin);

        memory.store16(safe_right_write, safe_right_global, safe_right & 0xffffu);
        memory.store16(safe_left_write, safe_left_global, h_margin & 0xffffu);
        memory.store16(safe_top_write, safe_top_global, v_margin & 0xffffu);
        memory.store16(safe_bottom_write, safe_bottom_global, safe_bottom & 0xffffu);

        frame.finish();
        return Outcome::initialized;
    }
};

} // namespace halo2::native_renderer_display_bounds
