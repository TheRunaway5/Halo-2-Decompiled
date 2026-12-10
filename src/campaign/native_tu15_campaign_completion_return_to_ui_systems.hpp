#pragma once
// Native TU1.5 campaign completion return-to-UI handler (191FB0).
// If already in mainmenu UI (mode 3), notifies UI screen directly (14AF00);
// otherwise builds a mainmenu transition options struct and commits via 191580.
#include <cstddef>
#include <cstdint>

namespace halo2::native_campaign_completion_return_to_ui {

struct GameGlobalsLayout {
    std::uint8_t pad0[0x8];
    std::uint32_t game_mode;
    std::uint8_t pad1[0x1120 - 0xc];
    std::uint8_t is_active;
};
static_assert(offsetof(GameGlobalsLayout, game_mode) == 0x8u);
static_assert(offsetof(GameGlobalsLayout, is_active) == 0x1120u);

struct UiTransitionOptionsLayout {
    std::uint32_t game_mode;
    std::uint8_t pad0[0x11b - 0x4];
    std::uint8_t path_terminator;
    std::uint8_t pad1[0x264 - 0x11c];
    std::uint32_t ui_destination;
};
static_assert(offsetof(UiTransitionOptionsLayout, game_mode) == 0x0u);
static_assert(offsetof(UiTransitionOptionsLayout, path_terminator) == 0x11bu);
static_assert(offsetof(UiTransitionOptionsLayout, ui_destination) == 0x264u);

inline constexpr std::uint32_t kGameGlobalsPtr = 0x4f3218u;
inline constexpr std::uint32_t kMainMenuMapPath = 0x45f124u;

struct campaign_completion_return_to_ui {
    enum class Access : unsigned {
        game_globals_read,
        is_active_read,
        game_mode_read,
        ui_arg_fast_read,
        options_mode_write,
        ui_arg_build_read,
        path_term_write,
        ui_dest_write,
    };

    enum class Outcome : unsigned {
        already_in_ui_dispatched,
        committed_ui_transition,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        port.prolog_alloca();
        const std::uint32_t globals = memory.load32(game_globals_read, kGameGlobalsPtr);
        bool in_ui = false;
        if (port.check_globals(globals)) {
            const std::uint8_t active = std::uint8_t(memory.load8(is_active_read, globals + offsetof(GameGlobalsLayout, is_active)));
            if (port.check_active(active)) {
                const std::uint32_t mode = memory.load32(game_mode_read, globals + offsetof(GameGlobalsLayout, game_mode));
                if (port.check_mode_ui(mode)) {
                    in_ui = true;
                }
            }
        }
        if (in_ui) {
            const std::uint32_t ui_arg = memory.load32(ui_arg_fast_read, port.esp() + 0x111cu);
            port.dispatch_in_ui(ui_arg);
            port.leave_frame_fast();
            return Outcome::already_in_ui_dispatched;
        }
        port.begin_ui_options();
        memory.store32(options_mode_write, port.esp() + 0x10u, 3u);
        port.call_strncpy();
        const std::uint32_t ui_arg = memory.load32(ui_arg_build_read, port.esp() + 0x112cu);
        port.prepare_ui_finalize();
        memory.store8(path_term_write, port.esp() + 0x12bu, 0u);
        memory.store32(ui_dest_write, port.esp() + 0x270u, ui_arg);
        port.call_finalize_and_commit();
        port.leave_frame();
        return Outcome::committed_ui_transition;
    }
};

} // namespace halo2::native_campaign_completion_return_to_ui
