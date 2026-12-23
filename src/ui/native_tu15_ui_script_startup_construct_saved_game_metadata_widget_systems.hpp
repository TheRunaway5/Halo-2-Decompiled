#pragma once
// Pure native logic for saved-game metadata widget constructor (0x0023C17A).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_construct_saved_game_metadata_widget {

inline constexpr std::uint32_t kBaseWidgetCtorTarget = 0x23b823u;
inline constexpr std::uint32_t kMetadataWidgetVtable = 0x465c74u;

struct SavedGameMetadataWidget {
    std::uint32_t vtable;
    std::uint8_t base_fields[0x34];
    std::uint32_t meta_lo;
    std::uint32_t meta_hi;
};
static_assert(offsetof(SavedGameMetadataWidget, vtable) == 0x0u);
static_assert(offsetof(SavedGameMetadataWidget, meta_lo) == 0x38u);
static_assert(offsetof(SavedGameMetadataWidget, meta_hi) == 0x3cu);

namespace ui_script_startup_construct_saved_game_metadata_widget {

enum class Access : unsigned {
    vtable_w,
    pass1_lo_w,
    pass1_hi_w,
    pass2_lo_w,
    pass2_hi_w,
};

enum class Outcome : unsigned {
    constructed_forward,
    constructed_backward,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t widget = control.enter_and_construct_base();
    const std::uint32_t meta_addr = control.prepare_meta_clear(widget + std::uint32_t(offsetof(SavedGameMetadataWidget, meta_lo)));
    memory.store32(Access::vtable_w, widget, kMetadataWidgetVtable);
    const bool backward = control.direction_backward();
    const std::uint32_t step = backward ? 0xfffffffcu : 4u;
    std::uint32_t dst = control.set_edi_return(meta_addr);
    memory.store32(Access::pass1_lo_w, dst, 0u); dst += step; control.set_edi(dst);
    memory.store32(Access::pass1_hi_w, dst, 0u); dst += step; control.set_edi(dst);
    dst = control.reset_pass2(meta_addr);
    memory.store32(Access::pass2_lo_w, dst, 0u); dst += step; control.set_edi(dst);
    memory.store32(Access::pass2_hi_w, dst, 0u); dst += step; control.set_edi(dst);
    control.finish(widget);
    return backward ? Outcome::constructed_backward : Outcome::constructed_forward;
}

} // namespace ui_script_startup_construct_saved_game_metadata_widget
} // namespace halo2::native_ui_script_startup_construct_saved_game_metadata_widget
