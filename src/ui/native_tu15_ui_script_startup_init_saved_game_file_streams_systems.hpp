#pragma once
// Pure native logic for saved-game file streams table initialization (0x0025D841).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_init_saved_game_file_streams {

inline constexpr std::uint32_t kStreamSlotStrideBytes = 0x26cu;
inline constexpr std::uint32_t kPerPlayerCallbackFn = 0x25de89u;
inline constexpr std::uint32_t kGlobalStreamCallbackFn = 0x25de9eu;
inline constexpr std::uint32_t kInitStreamSlotTarget = 0x25d886u;
inline constexpr std::uint32_t kNextControllerSlotTarget = 0x19307au;
inline constexpr std::uint32_t kNoSlot = 0xffffffffu;

struct SavedGameStreamsTable {
    std::uint8_t player_streams[4][kStreamSlotStrideBytes];
    std::uint8_t global_stream[0x278];
    std::uint8_t initialized_flag;
};
static_assert(offsetof(SavedGameStreamsTable, global_stream) == 0x9b0u);
static_assert(offsetof(SavedGameStreamsTable, initialized_flag) == 0xc28u);

struct StreamSlotCallbackView {
    std::uint8_t prefix[0x54];
    std::uint32_t callback_fn;
};
static_assert(offsetof(StreamSlotCallbackView, callback_fn) == 0x54u);

namespace ui_script_startup_init_saved_game_file_streams {

enum class Access : unsigned {
    player_callback_w,
    global_callback_w,
    initialized_flag_w,
};

enum class Outcome : unsigned {
    initialized,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t table = control.enter();
    std::uint32_t slot = 0u;
    do {
        const std::uint32_t stream = control.call_init_player_stream(table, slot);
        memory.store32(Access::player_callback_w,
                       stream + std::uint32_t(offsetof(StreamSlotCallbackView, callback_fn)),
                       kPerPlayerCallbackFn);
    } while (control.next_slot_and_continue(slot));
    control.call_init_global_stream(table + std::uint32_t(offsetof(SavedGameStreamsTable, global_stream)));
    memory.store32(Access::global_callback_w, table + 0xa04u, kGlobalStreamCallbackFn);
    memory.store8(Access::initialized_flag_w, table + std::uint32_t(offsetof(SavedGameStreamsTable, initialized_flag)), 1u);
    control.finish();
    return Outcome::initialized;
}

} // namespace ui_script_startup_init_saved_game_file_streams
} // namespace halo2::native_ui_script_startup_init_saved_game_file_streams
