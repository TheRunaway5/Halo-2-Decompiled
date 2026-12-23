#pragma once
// Pure native logic for global UI tag datum lookup by signed index (0x001410F5).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_resolve_global_ui_tag_datum {

inline constexpr std::uint32_t kGlobalsTagPtrAddr = 0x4ecc1cu;

struct GlobalsTagBlock {
    std::uint8_t prefix[0x110];
    std::uint32_t ui_tag_count;
    std::uint32_t ui_tag_table_ptr;
};
static_assert(offsetof(GlobalsTagBlock, ui_tag_count) == 0x110u);
static_assert(offsetof(GlobalsTagBlock, ui_tag_table_ptr) == 0x114u);

struct UiTagReferenceEntry {
    std::uint32_t tag_group;
    std::uint32_t tag_datum;
};
static_assert(offsetof(UiTagReferenceEntry, tag_datum) == 0x4u);
static_assert(sizeof(UiTagReferenceEntry) == 0x8u);

namespace ui_script_startup_resolve_global_ui_tag_datum {

enum class Access : unsigned {
    globals_ptr_r,
    tag_count_r,
    tag_table_ptr_r,
    tag_datum_r,
};

enum class Outcome : unsigned {
    empty_block,
    loaded_from_block,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t globals = memory.load32(Access::globals_ptr_r, kGlobalsTagPtrAddr);
    const std::uint32_t count = memory.load32(
        Access::tag_count_r, globals + std::uint32_t(offsetof(GlobalsTagBlock, ui_tag_count)));
    std::uint32_t table = 0u;
    Outcome outcome = Outcome::empty_block;
    if (control.compare_count_nonzero(count)) {
        table = memory.load32(
            Access::tag_table_ptr_r, globals + std::uint32_t(offsetof(GlobalsTagBlock, ui_tag_table_ptr)));
        outcome = Outcome::loaded_from_block;
    } else {
        control.zero_table_ptr();
    }
    const std::uint32_t index = control.sign_extend_index();
    (void)memory.load32(
        Access::tag_datum_r,
        table + index * std::uint32_t(sizeof(UiTagReferenceEntry)) + std::uint32_t(offsetof(UiTagReferenceEntry, tag_datum)));
    control.finish();
    return outcome;
}

} // namespace ui_script_startup_resolve_global_ui_tag_datum
} // namespace halo2::native_ui_script_startup_resolve_global_ui_tag_datum
