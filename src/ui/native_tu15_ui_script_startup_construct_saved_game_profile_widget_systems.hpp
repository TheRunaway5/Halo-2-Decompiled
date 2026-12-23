#pragma once
// Pure native logic for saved-game profile widget constructor (0x0023BE50).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_construct_saved_game_profile_widget {

inline constexpr std::uint32_t kBaseWidgetCtorTarget = 0x23b823u;
inline constexpr std::uint32_t kProfileWidgetVtable = 0x465c40u;

struct SavedGameProfileWidget {
    std::uint32_t vtable;
    std::uint8_t base_fields[0x34];
    std::uint32_t profile_handle;
    std::uint8_t state_3c;
    std::uint8_t state_3d;
};
static_assert(offsetof(SavedGameProfileWidget, vtable) == 0x0u);
static_assert(offsetof(SavedGameProfileWidget, profile_handle) == 0x38u);
static_assert(offsetof(SavedGameProfileWidget, state_3c) == 0x3cu);
static_assert(offsetof(SavedGameProfileWidget, state_3d) == 0x3du);

namespace ui_script_startup_construct_saved_game_profile_widget {

enum class Access : unsigned {
    profile_handle_w,
    state_3c_w,
    state_3d_w,
    vtable_w,
};

enum class Outcome : unsigned {
    constructed,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t widget = control.construct_base();
    control.zero_eax();
    memory.store32(Access::profile_handle_w, widget + std::uint32_t(offsetof(SavedGameProfileWidget, profile_handle)), 0u);
    memory.store8(Access::state_3c_w, widget + std::uint32_t(offsetof(SavedGameProfileWidget, state_3c)), 0u);
    memory.store8(Access::state_3d_w, widget + std::uint32_t(offsetof(SavedGameProfileWidget, state_3d)), 0u);
    memory.store32(Access::vtable_w, widget + std::uint32_t(offsetof(SavedGameProfileWidget, vtable)), kProfileWidgetVtable);
    control.finish(widget);
    return Outcome::constructed;
}

} // namespace ui_script_startup_construct_saved_game_profile_widget
} // namespace halo2::native_ui_script_startup_construct_saved_game_profile_widget
