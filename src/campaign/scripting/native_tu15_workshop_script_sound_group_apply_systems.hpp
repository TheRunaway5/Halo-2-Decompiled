#pragma once
// Native TU1.5 workshop script sound group preloader (18D1D0).
// Looks up a sound-looping/group tag in *(0x4F0414), iterates its entries
// (+0x1C count, +0x20 array, stride 0x58), and calls 128A20 on each sound tag.
#include <cstddef>
#include <cstdint>

namespace halo2::native_workshop_script_sound_group_apply {

struct SoundGroupTagLayout {
    std::uint8_t pad0[0x1c];
    std::int32_t entry_count;
    std::uint32_t entries_base;
};
static_assert(offsetof(SoundGroupTagLayout, entry_count) == 0x1cu);
static_assert(offsetof(SoundGroupTagLayout, entries_base) == 0x20u);

inline constexpr std::uint32_t kTagInstancesGlobal = 0x4f0414u;

struct workshop_script_sound_group_apply {
    enum class Access : unsigned {
        tag_table_r, tag_data_r, count_init_r, entries_base_r, entry_sound_r, count_loop_r,
    };
    enum class Outcome : unsigned { invalid_handle, empty_group, preloaded_entries };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t handle = port.entry_handle();
        if (!port.check_valid(handle)) {
            port.epilog_skip();
            return Outcome::invalid_handle;
        }
        const std::uint32_t tbl = memory.load32(tag_table_r, kTagInstancesGlobal);
        const std::uint32_t off = port.compute_tag_off(handle);
        const std::uint32_t tag = memory.load32(tag_data_r, tbl + off + 8u);
        const std::uint32_t cnt = memory.load32(count_init_r, tag + offsetof(SoundGroupTagLayout, entry_count));
        if (!port.begin_loop_positive(cnt)) {
            port.epilog_pop();
            return Outcome::empty_group;
        }
        std::uint32_t idx = port.zero_idx();
        for (;;) {
            const std::uint32_t arr = memory.load32(entries_base_r, tag + offsetof(SoundGroupTagLayout, entries_base));
            const std::uint32_t elem_off = port.mul_stride(idx);
            const std::uint32_t snd = memory.load32(entry_sound_r, arr + elem_off + 0x20u);
            port.call_sound_apply(snd);
            const std::uint32_t cur_cnt = memory.load32(count_loop_r, tag + offsetof(SoundGroupTagLayout, entry_count));
            if (!port.step_loop(idx, cur_cnt)) break;
        }
        port.epilog_pop();
        return Outcome::preloaded_entries;
    }
};

} // namespace halo2::native_workshop_script_sound_group_apply
