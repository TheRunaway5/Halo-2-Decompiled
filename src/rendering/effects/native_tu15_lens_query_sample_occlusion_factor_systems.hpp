#pragma once
// Pure native domain logic for lens flare occlusion factor sampling (20D60).
#include <cstddef>
#include <cstdint>

namespace halo2::native_lens_query_sample_occlusion_factor {

inline constexpr std::uint32_t kOneFloatConstAddr = 0x46a0d0u;
inline constexpr std::uint32_t kOcclusionReciprocalAddr = 0x532098u;
inline constexpr std::uint32_t kQueryCountAddr = 0x531fbcu;
inline constexpr std::uint32_t kQueryTableBaseAddr = 0x52dfdcu;
inline constexpr std::uint32_t kQueryEntryStride = 0x20u;

struct LensOcclusionEntry {
    std::uint8_t header_bytes[3];
    std::uint8_t visibility_u8;
    std::uint32_t flags_and_link;
};
static_assert(offsetof(LensOcclusionEntry, visibility_u8) == 3u);
static_assert(offsetof(LensOcclusionEntry, flags_and_link) == 4u);

namespace lens_query_sample_occlusion_factor {

enum class Access : unsigned {
    entry_flags_r,
    one_const_r,
    entry_vis_r,
    recip_scale_r,
    arg_single_only_r,
    query_count_r,
    linked_flags_r,
    linked_hdr_r,
    entry_hdr_r,
    linked_vis_r,
};

enum class Outcome : unsigned {
    default_unoccluded,
    primary_only,
    combined_with_linked,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t entry = adapter.entry_ptr();
    const std::uint32_t flags = memory.load32(Access::entry_flags_r, entry + offsetof(LensOcclusionEntry, flags_and_link));
    const bool bit1 = adapter.test_flag_bit1(flags);
    const std::uint32_t one = memory.load32(Access::one_const_r, kOneFloatConstAddr);
    adapter.init_one(one);
    if (!bit1 || !adapter.test_flag_bit0(flags)) {
        adapter.finish_ret();
        return Outcome::default_unoccluded;
    }
    const std::uint8_t vis = memory.load8(Access::entry_vis_r, entry + offsetof(LensOcclusionEntry, visibility_u8));
    const std::uint32_t recip = memory.load32(Access::recip_scale_r, kOcclusionReciprocalAddr);
    adapter.scale_and_clamp_primary(vis, recip);

    const std::uint8_t single_only = memory.load8(Access::arg_single_only_r, adapter.esp_off(4u));
    if (adapter.is_nonzero_u8(single_only)) {
        adapter.finish_ret();
        return Outcome::primary_only;
    }
    const std::uint32_t link_idx = adapter.extract_link_index(flags);
    if (link_idx == 0x1ffu) {
        adapter.finish_ret();
        return Outcome::primary_only;
    }
    const std::uint32_t count = memory.load32(Access::query_count_r, kQueryCountAddr);
    if (!adapter.link_in_range(link_idx, count)) {
        adapter.finish_ret();
        return Outcome::primary_only;
    }
    const std::uint32_t linked = adapter.compute_linked_entry(link_idx);
    const std::uint32_t lflags = memory.load32(Access::linked_flags_r, linked + offsetof(LensOcclusionEntry, flags_and_link));
    if (!adapter.linked_is_root(lflags)) {
        adapter.finish_ret();
        return Outcome::primary_only;
    }
    const std::uint32_t lhdr = memory.load32(Access::linked_hdr_r, linked + 0u);
    const std::uint32_t ehdr = memory.load32(Access::entry_hdr_r, entry + 0u);
    if (!adapter.same_player_group(lhdr, ehdr) || !adapter.test_linked_bits(lflags)) {
        adapter.finish_ret();
        return Outcome::primary_only;
    }
    const std::uint8_t lvis = memory.load8(Access::linked_vis_r, linked + offsetof(LensOcclusionEntry, visibility_u8));
    adapter.combine_linked_and_return(lvis);
    return Outcome::combined_with_linked;
}

} // namespace lens_query_sample_occlusion_factor
} // namespace halo2::native_lens_query_sample_occlusion_factor
