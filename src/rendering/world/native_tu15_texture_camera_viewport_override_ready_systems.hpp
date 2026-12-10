#pragma once
// Pure TU1.5 UI viewport override cooldown check (14CD8D).
#include <cstdint>

namespace halo2::native_texture_camera_viewport_override_ready {

inline constexpr std::uint32_t current_time_ms_addr = 0x55c448u;
inline constexpr std::uint32_t last_event_time_ms_addr = 0x55d68cu;
inline constexpr std::uint32_t screen_blocks_target = 0x14cd61u;
inline constexpr std::uint32_t cooldown_ms = 0xc8u;

enum class Access : unsigned {
    current_time_read,
    last_event_time_read,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        if (mem.call_screen_blocks()) {
            mem.mark_blocked_by_screen();
            mem.return_false();
            return;
        }
        const auto now = mem.template read<4>(Access::current_time_read, current_time_ms_addr);
        const auto prev = mem.template read<4>(Access::last_event_time_read, last_event_time_ms_addr);
        if (mem.cooldown_elapsed(now, prev)) {
            mem.mark_override_ready();
            mem.return_true();
        } else {
            mem.mark_cooldown_active();
            mem.return_false();
        }
    }
};

} // namespace halo2::native_texture_camera_viewport_override_ready
