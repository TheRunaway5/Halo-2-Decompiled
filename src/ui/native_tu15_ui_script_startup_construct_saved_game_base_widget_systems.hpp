#pragma once
// Pure native logic for saved-game base widget constructor (0x0023B823).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_construct_saved_game_base_widget {

inline constexpr std::uint32_t kBaseWidgetVtable = 0x465ca0u;
inline constexpr std::uint32_t kDefaultSlotIndex = 4u;

struct SavedGameBaseWidget {
    std::uint32_t vtable;
    std::uint32_t slot_index;
    std::uint32_t field_08;
    std::uint32_t field_0c;
    std::uint8_t mid_10[0xc];
    std::uint32_t field_1c;
    std::uint8_t mid_20[0x10];
    std::uint32_t field_30;
    std::uint32_t field_34;
};
static_assert(offsetof(SavedGameBaseWidget, vtable) == 0x0u);
static_assert(offsetof(SavedGameBaseWidget, slot_index) == 0x4u);
static_assert(offsetof(SavedGameBaseWidget, field_08) == 0x8u);
static_assert(offsetof(SavedGameBaseWidget, field_0c) == 0xcu);
static_assert(offsetof(SavedGameBaseWidget, field_1c) == 0x1cu);
static_assert(offsetof(SavedGameBaseWidget, field_30) == 0x30u);
static_assert(offsetof(SavedGameBaseWidget, field_34) == 0x34u);

namespace ui_script_startup_construct_saved_game_base_widget {

enum class Access : unsigned {
    vtable_w,
    slot_index_w,
    field_08_w,
    field_0c_w,
    field_1c_w,
    field_30_w,
    field_34_w,
};

enum class Outcome : unsigned {
    constructed,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t widget = control.prepare_this();
    memory.store32(Access::vtable_w, widget + std::uint32_t(offsetof(SavedGameBaseWidget, vtable)), kBaseWidgetVtable);
    memory.store32(Access::slot_index_w, widget + std::uint32_t(offsetof(SavedGameBaseWidget, slot_index)), kDefaultSlotIndex);
    memory.store32(Access::field_08_w, widget + std::uint32_t(offsetof(SavedGameBaseWidget, field_08)), 0u);
    memory.store32(Access::field_0c_w, widget + std::uint32_t(offsetof(SavedGameBaseWidget, field_0c)), 0u);
    memory.store32(Access::field_1c_w, widget + std::uint32_t(offsetof(SavedGameBaseWidget, field_1c)), 0u);
    memory.store32(Access::field_30_w, widget + std::uint32_t(offsetof(SavedGameBaseWidget, field_30)), 0u);
    memory.store32(Access::field_34_w, widget + std::uint32_t(offsetof(SavedGameBaseWidget, field_34)), 0u);
    control.finish();
    return Outcome::constructed;
}

} // namespace ui_script_startup_construct_saved_game_base_widget
} // namespace halo2::native_ui_script_startup_construct_saved_game_base_widget
