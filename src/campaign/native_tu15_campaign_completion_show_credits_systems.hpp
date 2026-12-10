#pragma once
// Native TU1.5 campaign completion credits display trigger (12E490).
// Triggers one-shot campaign completion credits overlay and localized message
// formatting for the first active local player controller.
#include <cstddef>
#include <cstdint>

namespace halo2::native_campaign_completion_show_credits {

struct GameGlobalsLayout {
    std::uint8_t pad0[0x8];
    std::uint32_t game_mode;
    std::uint8_t pad1[0x1120 - 0xc];
    std::uint8_t is_active;
};
static_assert(offsetof(GameGlobalsLayout, game_mode) == 0x8u);
static_assert(offsetof(GameGlobalsLayout, is_active) == 0x1120u);

struct LocalPlayersLayout {
    std::uint8_t pad0[0xc];
    std::uint32_t controller_handles[4];
};
static_assert(offsetof(LocalPlayersLayout, controller_handles) == 0xcu);

struct UiStringsGlobalsLayout {
    std::uint8_t pad0[0x3fc];
    std::uint32_t string_list_tag;
};
static_assert(offsetof(UiStringsGlobalsLayout, string_list_tag) == 0x3fcu);

inline constexpr std::uint32_t kCreditsShownGlobal = 0x556e06u;
inline constexpr std::uint32_t kGameGlobalsPtr = 0x4f3218u;
inline constexpr std::uint32_t kLocalPlayersPtr = 0x4f54f0u;
inline constexpr std::uint32_t kUiStringsGlobalsPtr = 0x51df94u;
inline constexpr std::uint32_t kCreditsStringId = 0x100006a4u;

struct campaign_completion_show_credits {
    enum class Access : unsigned {
        shown_flag_read,
        game_globals_read,
        shown_flag_write,
        game_active_read,
        game_mode_read,
        local_players_read,
        slot_handle_read,
        ui_globals_read,
        stack_str_zero_write,
        ui_tag_read,
    };

    enum class Outcome : unsigned {
        already_shown,
        not_active_campaign,
        shown_without_string,
        shown_with_string,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint8_t shown = std::uint8_t(memory.load8(shown_flag_read, kCreditsShownGlobal));
        port.enter_frame();
        if (!port.check_not_shown(shown)) {
            port.leave_frame();
            return Outcome::already_shown;
        }
        const std::uint32_t globals = memory.load32(game_globals_read, kGameGlobalsPtr);
        const bool has_globals = port.mark_shown_prep(globals);
        memory.store8(shown_flag_write, kCreditsShownGlobal, 1u);
        if (!has_globals) {
            port.leave_frame();
            return Outcome::not_active_campaign;
        }
        const std::uint8_t active = std::uint8_t(memory.load8(game_active_read, globals + offsetof(GameGlobalsLayout, is_active)));
        if (!port.check_active(active)) {
            port.leave_frame();
            return Outcome::not_active_campaign;
        }
        const std::uint32_t mode = memory.load32(game_mode_read, globals + offsetof(GameGlobalsLayout, game_mode));
        if (!port.check_campaign_mode(mode)) {
            port.leave_frame();
            return Outcome::not_active_campaign;
        }
        port.call_begin_credits();
        const std::uint32_t players = memory.load32(local_players_read, kLocalPlayersPtr);
        std::uint32_t slot_ptr = port.init_slot_scan(players);
        for (std::uint32_t i = 0u; i < 4u; ++i) {
            const std::uint32_t handle = memory.load32(slot_handle_read, slot_ptr);
            if (port.check_slot_handle(handle, i)) {
                break;
            }
            slot_ptr = port.advance_slot(i);
        }
        const std::uint32_t ui_globals = memory.load32(ui_globals_read, kUiStringsGlobalsPtr);
        const bool has_ui = port.test_ui_globals(ui_globals);
        memory.store16(stack_str_zero_write, port.esp() + 4u, 0u);
        Outcome outcome = Outcome::shown_without_string;
        if (has_ui) {
            const std::uint32_t tag = memory.load32(ui_tag_read, ui_globals + offsetof(UiStringsGlobalsLayout, string_list_tag));
            if (port.check_ui_tag(tag)) {
                port.call_format_string();
                outcome = Outcome::shown_with_string;
            }
        }
        port.call_present_credits();
        port.leave_frame();
        return outcome;
    }
};

} // namespace halo2::native_campaign_completion_show_credits
