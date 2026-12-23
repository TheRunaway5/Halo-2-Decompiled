#pragma once
// Pure native logic for saved-game list widget constructor (0x0023C1BE).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_construct_saved_game_list_widget {

inline constexpr std::uint32_t kBaseWidgetCtorTarget = 0x23b823u;
inline constexpr std::uint32_t kListWidgetVtable = 0x465cccu;
inline constexpr std::uint32_t kEntriesDwordCount = 0x60u;

struct SavedGameListWidget {
    std::uint32_t vtable;
    std::uint8_t base_fields[0x34];
    std::uint32_t list_head;
    std::uint32_t list_count;
    std::uint32_t entries[kEntriesDwordCount];
    std::uint32_t list_footer;
};
static_assert(offsetof(SavedGameListWidget, vtable) == 0x0u);
static_assert(offsetof(SavedGameListWidget, list_head) == 0x38u);
static_assert(offsetof(SavedGameListWidget, list_count) == 0x3cu);
static_assert(offsetof(SavedGameListWidget, entries) == 0x40u);
static_assert(offsetof(SavedGameListWidget, list_footer) == 0x1c0u);

namespace ui_script_startup_construct_saved_game_list_widget {

enum class Access : unsigned {
    list_head_w,
    list_count_w,
    list_footer_w,
    vtable_w,
    entries_zero_w,
};

enum class Outcome : unsigned {
    constructed_forward,
    constructed_backward,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t widget = control.enter_and_construct_base();
    control.prepare_clear_count();
    memory.store32(Access::list_head_w, widget + std::uint32_t(offsetof(SavedGameListWidget, list_head)), 0u);
    memory.store32(Access::list_count_w, widget + std::uint32_t(offsetof(SavedGameListWidget, list_count)), 0u);
    memory.store32(Access::list_footer_w, widget + std::uint32_t(offsetof(SavedGameListWidget, list_footer)), 0u);
    std::uint32_t dst = control.set_entries_dst(widget + std::uint32_t(offsetof(SavedGameListWidget, entries)));
    memory.store32(Access::vtable_w, widget, kListWidgetVtable);
    const bool backward = control.direction_backward();
    const std::uint32_t step = backward ? 0xfffffffcu : 4u;
    for (std::uint32_t left = kEntriesDwordCount; left > 0u; --left) {
        memory.store32(Access::entries_zero_w, dst, 0u);
        dst += step;
        control.step_clear(dst, left - 1u);
    }
    control.finish(widget);
    return backward ? Outcome::constructed_backward : Outcome::constructed_forward;
}

} // namespace ui_script_startup_construct_saved_game_list_widget
} // namespace halo2::native_ui_script_startup_construct_saved_game_list_widget
