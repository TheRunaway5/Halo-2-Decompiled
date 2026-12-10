#pragma once
// Pure native logic for DirectSound SGE mapping entry coalescing (0x0038A4D8).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_coalesce_mapping_entry {

inline constexpr std::uint32_t kListMoveNodeTarget = 0x3886f2u;

struct SgeMappingEntryCoalesce {
    std::uint8_t pad0[0xa];
    std::uint16_t page_count;
};
static_assert(offsetof(SgeMappingEntryCoalesce, page_count) == 0xau);

namespace sound_sdk_coalesce_mapping_entry {

enum class Access : unsigned {
    arg_merged_r,
    merged_count_r,
    arg_kept_r,
    kept_count_rmw_r,
    kept_count_rmw_w,
};

enum class Outcome : unsigned {
    coalesced,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t merged = memory.load32(Access::arg_merged_r, control.esp() + 8u);
    const std::uint32_t add_pages = memory.load16(Access::merged_count_r, merged + std::uint32_t(offsetof(SgeMappingEntryCoalesce, page_count)));
    control.push_esi();
    const std::uint32_t kept = memory.load32(Access::arg_kept_r, control.esp() + 8u);
    const std::uint32_t cur_pages = memory.load16(Access::kept_count_rmw_r, kept + std::uint32_t(offsetof(SgeMappingEntryCoalesce, page_count)));
    memory.store16(Access::kept_count_rmw_w, kept + std::uint32_t(offsetof(SgeMappingEntryCoalesce, page_count)), control.add16(cur_pages, add_pages));
    control.call_move_to_free(merged);
    control.finish(kept);
    return Outcome::coalesced;
}

} // namespace sound_sdk_coalesce_mapping_entry
} // namespace halo2::native_sound_sdk_coalesce_mapping_entry
