#pragma once
// Pure native logic for DirectSound SGE mapping entry list insertion (0x0038A2DD).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_insert_mapping_entry {

struct SgeMappingEntry {
    std::uint32_t flink;
    std::uint32_t blink;
    std::uint16_t start_page;
    std::uint16_t page_count;
    std::uint32_t in_use;
    std::uint32_t owner_tag;
};
static_assert(offsetof(SgeMappingEntry, flink) == 0x0u);
static_assert(offsetof(SgeMappingEntry, blink) == 0x4u);
static_assert(offsetof(SgeMappingEntry, start_page) == 0x8u);
static_assert(offsetof(SgeMappingEntry, page_count) == 0xau);
static_assert(offsetof(SgeMappingEntry, in_use) == 0xcu);
static_assert(offsetof(SgeMappingEntry, owner_tag) == 0x10u);

namespace sound_sdk_insert_mapping_entry {

enum class Access : unsigned {
    arg_entry_r,
    arg_after_r,
    after_flink_r,
    entry_blink_w,
    entry_flink_w,
    next_blink_w,
    entry_blink_reload_r,
    after_flink_w,
    arg_start_r,
    in_use_rmw_r,
    in_use_rmw_w,
    owner_tag_rmw_r,
    owner_tag_rmw_w,
    entry_start_w,
    arg_count_r,
    entry_count_w,
};

enum class Outcome : unsigned {
    inserted,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t esp = control.esp();
    const std::uint32_t entry = memory.load32(Access::arg_entry_r, esp + 4u);
    const std::uint32_t after = memory.load32(Access::arg_after_r, esp + 0x10u);
    const std::uint32_t next = memory.load32(Access::after_flink_r, after + std::uint32_t(offsetof(SgeMappingEntry, flink)));
    memory.store32(Access::entry_blink_w, entry + std::uint32_t(offsetof(SgeMappingEntry, blink)), after);
    control.set_ecx(next);
    memory.store32(Access::entry_flink_w, entry + std::uint32_t(offsetof(SgeMappingEntry, flink)), next);
    memory.store32(Access::next_blink_w, next + std::uint32_t(offsetof(SgeMappingEntry, blink)), entry);
    const std::uint32_t prev = memory.load32(Access::entry_blink_reload_r, entry + std::uint32_t(offsetof(SgeMappingEntry, blink)));
    memory.store32(Access::after_flink_w, prev + std::uint32_t(offsetof(SgeMappingEntry, flink)), entry);

    const std::uint32_t start = memory.load16(Access::arg_start_r, esp + 8u);
    const std::uint32_t u0 = memory.load32(Access::in_use_rmw_r, entry + std::uint32_t(offsetof(SgeMappingEntry, in_use)));
    memory.store32(Access::in_use_rmw_w, entry + std::uint32_t(offsetof(SgeMappingEntry, in_use)), control.clear32(u0));
    const std::uint32_t t0 = memory.load32(Access::owner_tag_rmw_r, entry + std::uint32_t(offsetof(SgeMappingEntry, owner_tag)));
    memory.store32(Access::owner_tag_rmw_w, entry + std::uint32_t(offsetof(SgeMappingEntry, owner_tag)), control.clear32(t0));
    memory.store16(Access::entry_start_w, entry + std::uint32_t(offsetof(SgeMappingEntry, start_page)), start);
    const std::uint32_t count = memory.load16(Access::arg_count_r, esp + 0xcu);
    memory.store16(Access::entry_count_w, entry + std::uint32_t(offsetof(SgeMappingEntry, page_count)), count);
    control.finish();
    return Outcome::inserted;
}

} // namespace sound_sdk_insert_mapping_entry
} // namespace halo2::native_sound_sdk_insert_mapping_entry
