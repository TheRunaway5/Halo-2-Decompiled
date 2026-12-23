#pragma once
// Pure native logic for per-player UI slot table reset (0x00059670).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_reset_player_ui_slot_table {

inline constexpr std::uint32_t kActivePlayerSlotAddr = 0x4d61e0u;
inline constexpr std::uint32_t kPlayerHeaderIdsAddr = 0x4d61e4u;
inline constexpr std::uint32_t kPlayerSlotTableBaseAddr = 0x4d61f4u;
inline constexpr std::uint32_t kPlayerFooterIdsAddr = 0x4da074u;
inline constexpr std::uint32_t kSlotStrideBytes = 0xfa0u;
inline constexpr std::uint32_t kSlotDwordCount = 0x3e8u;
inline constexpr std::uint32_t kInvalidSlotId = 0xffffffffu;

struct PlayerUiSlotTable {
    std::uint32_t active_slot;
    std::uint32_t header_ids[4];
    std::uint8_t slot_entries[4][kSlotStrideBytes];
    std::uint32_t footer_ids[4];
};
static_assert(offsetof(PlayerUiSlotTable, active_slot) == 0x0u);
static_assert(offsetof(PlayerUiSlotTable, header_ids) == 0x4u);
static_assert(offsetof(PlayerUiSlotTable, slot_entries) == 0x14u);
static_assert(offsetof(PlayerUiSlotTable, footer_ids) == 0x3e94u);

namespace ui_script_startup_reset_player_ui_slot_table {

enum class Access : unsigned {
    active_slot_w,
    header_id_w,
    table_zero_w,
    footer_id_w,
};

enum class Outcome : unsigned {
    cleared_forward,
    cleared_backward,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    control.enter();
    const std::uint32_t player_index = control.player_index();
    const std::uint32_t entry_offset = control.compute_slot_offset(player_index);
    memory.store32(Access::active_slot_w, kActivePlayerSlotAddr, kInvalidSlotId);
    const std::uint32_t entry_base = control.advance_to_entry_base(entry_offset);
    memory.store32(Access::header_id_w, kPlayerHeaderIdsAddr + player_index * 4u, kInvalidSlotId);
    const bool backward = control.direction_backward();
    control.prepare_clear_loop();
    const std::uint32_t step = backward ? 0xfffffffcu : 4u;
    std::uint32_t dst = entry_base;
    for (std::uint32_t left = kSlotDwordCount; left > 0u; --left) {
        memory.store32(Access::table_zero_w, dst, 0u);
        dst += step;
        control.step_clear(dst, left - 1u);
    }
    memory.store32(Access::footer_id_w, kPlayerFooterIdsAddr + player_index * 4u, kInvalidSlotId);
    control.finish();
    return backward ? Outcome::cleared_backward : Outcome::cleared_forward;
}

} // namespace ui_script_startup_reset_player_ui_slot_table
} // namespace halo2::native_ui_script_startup_reset_player_ui_slot_table
