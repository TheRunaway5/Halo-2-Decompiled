#pragma once
// Pure native logic for saved-game UI context constructor (0x0014A17D).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_construct_saved_game_ui_context {

inline constexpr std::uint32_t kCtorHeaderWidgetTarget = 0x23b649u;
inline constexpr std::uint32_t kVectorCtorTarget = 0x20650u;
inline constexpr std::uint32_t kSlotWidgetCtorAddr = 0x23b813u;
inline constexpr std::uint32_t kBaseWidgetCtorAddr = 0x23b823u;
inline constexpr std::uint32_t kItemWidgetCtorAddr = 0x23c1aeu;
inline constexpr std::uint32_t kCtorMetadataWidgetTarget = 0x23c17au;
inline constexpr std::uint32_t kCtorListWidgetTarget = 0x23c1beu;
inline constexpr std::uint32_t kArraySlotCount = 5u;

struct SavedGameFooterState {
    std::uint32_t field_00;
    std::uint32_t field_04;
    std::uint32_t field_08;
    std::uint32_t field_0c;
    std::uint32_t flags_10;
};
static_assert(offsetof(SavedGameFooterState, field_00) == 0x0u);
static_assert(offsetof(SavedGameFooterState, field_04) == 0x4u);
static_assert(offsetof(SavedGameFooterState, field_08) == 0x8u);
static_assert(offsetof(SavedGameFooterState, field_0c) == 0xcu);
static_assert(offsetof(SavedGameFooterState, flags_10) == 0x10u);

struct SavedGameUiContext {
    std::uint8_t header_prefix[0x2c];
    std::uint8_t header_widget[0x68];
    std::uint8_t slot_widgets[kArraySlotCount * 0x40];
    std::uint8_t base_widgets[kArraySlotCount * 0x38];
    std::uint8_t item_widgets[kArraySlotCount * 0x38];
    std::uint8_t metadata_widget[0x44];
    std::uint8_t list_widget[0x1c8];
    std::uint8_t primary_widget[0xc38];
    SavedGameFooterState footer;
};
static_assert(offsetof(SavedGameUiContext, header_widget) == 0x2cu);
static_assert(offsetof(SavedGameUiContext, slot_widgets) == 0x94u);
static_assert(offsetof(SavedGameUiContext, base_widgets) == 0x1d4u);
static_assert(offsetof(SavedGameUiContext, item_widgets) == 0x2ecu);
static_assert(offsetof(SavedGameUiContext, metadata_widget) == 0x404u);
static_assert(offsetof(SavedGameUiContext, list_widget) == 0x448u);
static_assert(offsetof(SavedGameUiContext, primary_widget) == 0x610u);
static_assert(offsetof(SavedGameUiContext, footer) == 0x1248u);

namespace ui_script_startup_construct_saved_game_ui_context {

enum class Access : unsigned {
    footer_flags_r,
    footer_flags_w,
    footer_00_w,
    footer_04_w,
    footer_0c_w,
    footer_08_w,
};

enum class Outcome : unsigned {
    constructed,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t ctx = control.context_ptr();
    control.construct_members(ctx);
    const std::uint32_t footer = control.select_footer(ctx + std::uint32_t(offsetof(SavedGameUiContext, footer)));
    const std::uint32_t prev_flags = memory.load32(
        Access::footer_flags_r, footer + std::uint32_t(offsetof(SavedGameFooterState, flags_10)));
    const std::uint32_t next_flags = control.or_invalid_flags(prev_flags);
    memory.store32(Access::footer_flags_w, footer + std::uint32_t(offsetof(SavedGameFooterState, flags_10)), next_flags);
    control.clear_zero_reg();
    memory.store32(Access::footer_00_w, footer + std::uint32_t(offsetof(SavedGameFooterState, field_00)), 0u);
    memory.store32(Access::footer_04_w, footer + std::uint32_t(offsetof(SavedGameFooterState, field_04)), 0u);
    memory.store32(Access::footer_0c_w, footer + std::uint32_t(offsetof(SavedGameFooterState, field_0c)), 0u);
    memory.store32(Access::footer_08_w, footer + std::uint32_t(offsetof(SavedGameFooterState, field_08)), 0u);
    control.finish(ctx);
    return Outcome::constructed;
}

} // namespace ui_script_startup_construct_saved_game_ui_context
} // namespace halo2::native_ui_script_startup_construct_saved_game_ui_context
