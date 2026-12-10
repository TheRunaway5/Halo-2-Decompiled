#pragma once
// Pure TU1.5 UI screen viewport-blocking predicate (14CD61).
#include <cstddef>
#include <cstdint>

namespace halo2::native_texture_camera_screen_blocks_viewport {

struct GameGlobalsModeLayout {
    std::uint32_t reserved_00[2];
    std::uint32_t game_mode;
};
static_assert(offsetof(GameGlobalsModeLayout, game_mode) == 0x8u);

inline constexpr std::uint32_t game_globals_ptr_addr = 0x4f3218u;
inline constexpr std::uint32_t ui_active_target = 0x13b2e0u;
inline constexpr std::uint32_t active_screen_id_target = 0x14aa8cu;
inline constexpr std::uint32_t main_menu_mode = 3u;
inline constexpr std::uint32_t blocking_screen_a = 6u;
inline constexpr std::uint32_t blocking_screen_b = 9u;

enum class Access : unsigned {
    game_globals_ptr_read,
    game_mode_read,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        mem.prologue();
        if (mem.call_ui_active()) {
            const auto gg = mem.template read<4>(Access::game_globals_ptr_read, game_globals_ptr_addr);
            const auto mode = mem.template read<4>(Access::game_mode_read, gg + offsetof(GameGlobalsModeLayout, game_mode));
            if (mem.mode_is_main_menu(mode)) {
                const auto sid = mem.call_active_screen_id();
                if (mem.screen_eq(sid, blocking_screen_a)) {
                    mem.mark_screen_6();
                    mem.set_blocked();
                } else if (mem.screen_eq(sid, blocking_screen_b)) {
                    mem.mark_screen_9();
                    mem.set_blocked();
                } else {
                    mem.mark_screen_other();
                }
            } else {
                mem.mark_not_main_menu();
            }
        } else {
            mem.mark_ui_inactive();
        }
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_texture_camera_screen_blocks_viewport
