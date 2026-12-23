#pragma once
// Pure native logic for saved-game slot widget constructor (0x0023B813).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_construct_saved_game_slot_widget {

inline constexpr std::uint32_t kProfileWidgetCtorTarget = 0x23be50u;
inline constexpr std::uint32_t kSlotWidgetVtable = 0x465c40u;

struct SavedGameSlotWidget {
    std::uint32_t vtable;
};
static_assert(offsetof(SavedGameSlotWidget, vtable) == 0x0u);

namespace ui_script_startup_construct_saved_game_slot_widget {

enum class Access : unsigned {
    vtable_w,
};

enum class Outcome : unsigned {
    constructed,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t widget = control.construct_profile_base();
    memory.store32(Access::vtable_w, widget, kSlotWidgetVtable);
    control.finish(widget);
    return Outcome::constructed;
}

} // namespace ui_script_startup_construct_saved_game_slot_widget
} // namespace halo2::native_ui_script_startup_construct_saved_game_slot_widget
