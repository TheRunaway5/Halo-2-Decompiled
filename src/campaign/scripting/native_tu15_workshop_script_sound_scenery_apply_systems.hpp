#pragma once
// Native TU1.5 workshop script sound preload trigger (128A20).
// Resolves sound tag definition via tag table *(0x4F0414) and sound gestalt
// *(0x52D664), dispatching sound cache preload 0x21F260 for its permutation.
#include <cstddef>
#include <cstdint>

namespace halo2::native_workshop_script_sound_scenery_apply {

struct SoundGestaltLayout {
    std::uint8_t pad0[0x24];
    std::uint32_t pitch_ranges_base;
    std::uint8_t pad1[0x2c - 0x28];
    std::uint32_t permutations_base;
    std::uint8_t pad2[0x44 - 0x30];
    std::uint32_t chunks_base;
};
static_assert(offsetof(SoundGestaltLayout, pitch_ranges_base) == 0x24u);
static_assert(offsetof(SoundGestaltLayout, permutations_base) == 0x2cu);
static_assert(offsetof(SoundGestaltLayout, chunks_base) == 0x44u);

inline constexpr std::uint32_t kTagInstancesGlobal = 0x4f0414u;
inline constexpr std::uint32_t kSoundGestaltGlobal = 0x52d664u;
inline constexpr std::uint32_t kPreloadTarget = 0x21f260u;

struct workshop_script_sound_scenery_apply {
    enum class Access : unsigned {
        tag_table_r, tag_data_r, pr_count_r, pr_index_r, gestalt_r,
        pr_base_r, pr_perm_cnt_r, pr_first_perm_r, perm_base_r, chunks_base_r, perm_chunk_idx_r,
    };
    enum class Outcome : unsigned {
        invalid_or_empty_sound,
        zero_permutations,
        dispatched_preload,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t tag_handle = port.entry_handle();
        if (!port.check_valid(tag_handle)) {
            port.epilog();
            return Outcome::invalid_or_empty_sound;
        }
        const std::uint32_t tag_tbl = memory.load32(tag_table_r, kTagInstancesGlobal);
        const std::uint32_t off = port.compute_tag_off(tag_handle);
        const std::uint32_t snd = memory.load32(tag_data_r, tag_tbl + off + 8u);
        const std::uint8_t pr_cnt = std::uint8_t(memory.load8(pr_count_r, snd + 0xau));
        if (!port.check_nonzero8(pr_cnt)) {
            port.epilog();
            return Outcome::invalid_or_empty_sound;
        }
        const std::uint16_t pr_idx = std::uint16_t(memory.load16(pr_index_r, snd + 8u));
        const std::uint32_t gestalt = memory.load32(gestalt_r, kSoundGestaltGlobal);
        port.save_esi();
        const std::uint32_t pr_base = memory.load32(pr_base_r, gestalt + offsetof(SoundGestaltLayout, pitch_ranges_base));
        const std::uint32_t pr_off = port.compute_pr_off(pr_idx);
        const std::uint16_t perm_cnt = std::uint16_t(memory.load16(pr_perm_cnt_r, pr_base + pr_off + 0xau));
        const std::uint32_t pr_ptr = port.set_pr_ptr(pr_base + pr_off);
        if (!port.check_nonzero16(perm_cnt)) {
            port.restore_esi_and_epilog();
            return Outcome::zero_permutations;
        }
        const std::uint16_t first_perm = std::uint16_t(memory.load16(pr_first_perm_r, pr_ptr + 8u));
        const std::uint32_t perm_base = memory.load32(perm_base_r, gestalt + offsetof(SoundGestaltLayout, permutations_base));
        const std::uint32_t chunks_base = memory.load32(chunks_base_r, gestalt + offsetof(SoundGestaltLayout, chunks_base));
        const std::uint32_t perm_off = port.shift_perm(first_perm);
        const std::uint16_t chunk_idx = std::uint16_t(memory.load16(perm_chunk_idx_r, perm_base + perm_off + 0xcu));
        port.call_preload(chunks_base, chunk_idx, tag_handle);
        port.restore_esi_and_epilog();
        return Outcome::dispatched_preload;
    }
};

} // namespace halo2::native_workshop_script_sound_scenery_apply
