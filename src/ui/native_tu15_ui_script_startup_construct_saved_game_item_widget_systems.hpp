#pragma once
// Pure native logic for saved-game item widget constructor (0x0023C1AE).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_construct_saved_game_item_widget {

inline constexpr std::uint32_t kBaseWidgetCtorTarget = 0x23b823u;
inline constexpr std::uint32_t kItemWidgetVtable = 0x465ca0u;

struct SavedGameItemWidget {
    std::uint32_t vtable;
};
static_assert(offsetof(SavedGameItemWidget, vtable) == 0x0u);

namespace ui_script_startup_construct_saved_game_item_widget {

enum class Access : unsigned {
    vtable_w,
};

enum class Outcome : unsigned {
    constructed,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t widget = control.construct_base();
    memory.store32(Access::vtable_w, widget, kItemWidgetVtable);
    control.finish(widget);
    return Outcome::constructed;
}

} // namespace ui_script_startup_construct_saved_game_item_widget
} // namespace halo2::native_ui_script_startup_construct_saved_game_item_widget
