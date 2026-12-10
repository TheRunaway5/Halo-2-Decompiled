#pragma once
// Native TU1.5 campaign screen state buffer clear (1FCB0).
// If global screen state pointer [0x515EC0] is non-null, zeroes 0xFF dwords at
// that buffer and disables render-target slot 18 ([0x4C1EBD] = 1) if target 18
// is allocated ([0x4C1EB0] != 0) and currently enabled ([0x4C1EBD] == 0).
#include <cstdint>

namespace halo2::native_campaign_screen_clear {

inline constexpr std::uint32_t screen_state_ptr_global = 0x515ec0u;
inline constexpr std::uint32_t screen_state_dwords = 0xffu;
inline constexpr std::uint32_t target_18_handle_global = 0x4c1eb0u;
inline constexpr std::uint32_t target_18_disabled_global = 0x4c1ebdu;

struct campaign_screen_clear {
    enum class Access : unsigned {
        screen_state_ptr_read,
        screen_buffer_zero_write,
        target18_handle_read,
        target18_disabled_read,
        target18_disabled_write,
    };

    enum class Outcome : unsigned {
        null_screen_state,
        cleared_target18_unallocated,
        cleared_target18_already_disabled,
        cleared_and_disabled_target18,
        cleared_backward_direction,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.push_edi();
        const std::uint32_t ptr = memory.load32(screen_state_ptr_read, screen_state_ptr_global);
        if (!frame.test_dword_nonzero(ptr)) {
            frame.finish();
            return Outcome::null_screen_state;
        }

        const bool backward = frame.direction_backward();
        const std::uint32_t step = backward ? 0xfffffffcu : 4u;
        std::uint32_t dst = frame.begin_zero(ptr);
        for (std::uint32_t left = screen_state_dwords; left > 0u; --left) {
            memory.store32(screen_buffer_zero_write, dst, 0u);
            dst += step;
            frame.step_stosd(dst, left - 1u);
        }

        const std::uint32_t handle = memory.load32(target18_handle_read, target_18_handle_global);
        if (!frame.test_dword_nonzero(handle)) {
            frame.finish();
            return backward ? Outcome::cleared_backward_direction : Outcome::cleared_target18_unallocated;
        }

        const std::uint32_t dis = memory.load8(target18_disabled_read, target_18_disabled_global);
        if (!frame.test_byte_zero(dis)) {
            frame.finish();
            return backward ? Outcome::cleared_backward_direction : Outcome::cleared_target18_already_disabled;
        }

        memory.store8(target18_disabled_write, target_18_disabled_global, 1u);
        frame.finish();
        return backward ? Outcome::cleared_backward_direction : Outcome::cleared_and_disabled_target18;
    }
};

} // namespace halo2::native_campaign_screen_clear
