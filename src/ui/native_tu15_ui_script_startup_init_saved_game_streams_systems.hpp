#pragma once
// Pure native logic for saved-game file streams table initializer (0x0019E0AB).
#include <cstdint>

namespace halo2::native_ui_script_startup_init_saved_game_streams {

inline constexpr std::uint32_t kSavedGameStreamsTableAddr = 0x56d370u;
inline constexpr std::uint32_t kInitFileStreamsTarget = 0x25d841u;

namespace ui_script_startup_init_saved_game_streams {

enum class Access : unsigned { unused };

enum class Outcome : unsigned {
    initialized,
};

template<class Memory, class Control>
Outcome run(Memory &, Control &control) {
    control.call_init_file_streams(kSavedGameStreamsTableAddr);
    control.finish();
    return Outcome::initialized;
}

} // namespace ui_script_startup_init_saved_game_streams
} // namespace halo2::native_ui_script_startup_init_saved_game_streams
