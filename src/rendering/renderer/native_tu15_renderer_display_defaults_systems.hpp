#pragma once
// Native TU1.5 renderer display defaults initializer (169D0).
// Resets renderer frame flags at 0x4922C0/0x4922C4, copies display timing
// defaults from 0x473574/0x473578 into 0x4922F4/0x4922F8, and defaults the
// refresh rate at 0x4922E0 to 60 Hz (0x3C) when currently zero.
#include <cstdint>

namespace halo2::native_renderer_display_defaults {

inline constexpr std::uint32_t refresh_rate_global = 0x4922e0u;
inline constexpr std::uint32_t default_param_a_global = 0x473574u;
inline constexpr std::uint32_t default_param_b_global = 0x473578u;
inline constexpr std::uint32_t display_flag_c0_global = 0x4922c0u;
inline constexpr std::uint32_t display_flag_c4_global = 0x4922c4u;
inline constexpr std::uint32_t active_param_a_global = 0x4922f4u;
inline constexpr std::uint32_t active_param_b_global = 0x4922f8u;
inline constexpr std::uint16_t default_refresh_hz = 0x3cu;

struct renderer_display_defaults {
    enum class Access : unsigned {
        refresh_rate_read,
        default_param_a_read,
        default_param_b_read,
        display_flag_c0_write,
        display_flag_c4_write,
        active_param_a_write,
        active_param_b_write,
        refresh_rate_write,
    };

    enum class Outcome : unsigned {
        refresh_rate_kept,
        refresh_rate_defaulted,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t rate = memory.load16(refresh_rate_read, refresh_rate_global);
        const bool is_zero = frame.test_rate_zero(rate);
        const std::uint32_t param_a = memory.load32(default_param_a_read, default_param_a_global);
        const std::uint32_t param_b = memory.load32(default_param_b_read, default_param_b_global);
        memory.store32(display_flag_c0_write, display_flag_c0_global, 1u);
        memory.store32(display_flag_c4_write, display_flag_c4_global, 0u);
        memory.store32(active_param_a_write, active_param_a_global, param_a);
        memory.store32(active_param_b_write, active_param_b_global, param_b);

        if (is_zero) {
            memory.store16(refresh_rate_write, refresh_rate_global, default_refresh_hz);
            frame.finish();
            return Outcome::refresh_rate_defaulted;
        }
        frame.finish();
        return Outcome::refresh_rate_kept;
    }
};

} // namespace halo2::native_renderer_display_defaults
