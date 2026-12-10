#pragma once
// Native TU1.5 campaign screen active-flag reset (1FCE0).
// If global screen state pointer [0x515EC0] is non-null, clears the active byte
// at offset +0xA0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_campaign_screen_flag_reset {

inline constexpr std::uint32_t screen_state_ptr_global = 0x515ec0u;

struct CampaignScreenStateLayout {
    std::byte pad_00[0xa0u];
    std::uint8_t active_flag; // +0xA0
};
static_assert(offsetof(CampaignScreenStateLayout, active_flag) == 0xa0u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct campaign_screen_flag_reset {
    enum class Access : unsigned {
        screen_state_ptr_read,
        active_flag_write,
    };

    enum class Outcome : unsigned {
        null_screen_state,
        flag_cleared,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t ptr = memory.load32(screen_state_ptr_read, screen_state_ptr_global);
        if (!frame.test_nonnull(ptr)) {
            frame.finish();
            return Outcome::null_screen_state;
        }
        memory.store8(active_flag_write, at(ptr, offsetof(CampaignScreenStateLayout, active_flag)), 0u);
        frame.finish();
        return Outcome::flag_cleared;
    }
};

} // namespace halo2::native_campaign_screen_flag_reset
