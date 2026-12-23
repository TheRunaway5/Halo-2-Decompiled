#pragma once
// Pure native logic for saved-game UI singleton constructor thunk (0x00381390).
#include <cstdint>

namespace halo2::native_ui_script_startup_construct_saved_game_ui_singleton {

inline constexpr std::uint32_t kSavedGameUiSingletonAddr = 0x55c428u;
inline constexpr std::uint32_t kConstructContextTarget = 0x14a17du;

namespace ui_script_startup_construct_saved_game_ui_singleton {

enum class Access : unsigned { unused };

enum class Outcome : unsigned {
    constructed,
};

template<class Memory, class Control>
Outcome run(Memory &, Control &control) {
    control.call_construct_context(kSavedGameUiSingletonAddr);
    control.finish();
    return Outcome::constructed;
}

} // namespace ui_script_startup_construct_saved_game_ui_singleton
} // namespace halo2::native_ui_script_startup_construct_saved_game_ui_singleton
