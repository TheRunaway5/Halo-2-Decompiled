#pragma once
// Native TU1.5 sound permutation chooser (21FA80).
// Pure logic: resolves the sound pitch-range descriptor and either consumes a
// cached next_played permutation (clearing it and recording last_played) or
// picks a new weighted random permutation via 21FED0/21FD80/21FB20/21FF70/21FCC0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_perm_choose_next {

inline constexpr std::uint32_t sound_gestalt_global = 0x52d664u;
inline constexpr std::uint32_t sound_rng_global = 0x4f3cd8u;
inline constexpr std::uint32_t sound_rng_seed_offset = 0x4u;
inline constexpr std::uint16_t invalid_perm16 = 0xffffu;
inline constexpr std::uint32_t invalid_perm32 = 0xffffffffu;
inline constexpr std::uint32_t ret_pop_bytes = 4u;

struct SoundDefHeader {
    std::uint8_t reserved[0x8];
    std::uint16_t first_pitch_range_index;
};
static_assert(offsetof(SoundDefHeader, first_pitch_range_index) == 0x8u);

struct SoundGestalt {
    std::uint8_t reserved[0x24];
    std::uint32_t pitch_ranges_ptr;
};
static_assert(offsetof(SoundGestalt, pitch_ranges_ptr) == 0x24u);

namespace sound_perm_choose_next {

enum class Access : unsigned {
    first_pitch_range_read,
    arg_pitch_range_idx_read,
    sound_gestalt_read,
    pitch_ranges_ptr_read,
    sound_rng_ptr_read,
    local_played_mask_write,
    local_played_mask_read,
};

enum class Outcome : unsigned {
    used_cached_next,
    picked_random_perm,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t sound_def = frame.sound_def_ptr();
    const std::uint16_t first_pr = memory.load16(first_pitch_range_read, sound_def + offsetof(SoundDefHeader, first_pitch_range_index));
    frame.push_ebx_ebp();
    const std::uint32_t pr_idx_arg = memory.load32(arg_pitch_range_idx_read, frame.esp_off(0xcu));
    const std::uint32_t scaled3 = frame.compute_pitch_range_index3(first_pr, pr_idx_arg);

    const std::uint32_t gestalt = memory.load32(sound_gestalt_read, sound_gestalt_global);
    const std::uint32_t pr_base = memory.load32(pitch_ranges_ptr_read, gestalt + offsetof(SoundGestalt, pitch_ranges_ptr));
    const std::uint32_t pr_ptr = frame.push_esi_resolve_pitch_range(pr_base, scaled3);

    frame.call_get_next_played_initial(sound_def, pr_ptr);
    const bool has_cached_next = frame.check_cached_next_and_push_sound_def(sound_def);
    if (has_cached_next) {
        frame.consume_cached_next_and_finish(sound_def, pr_ptr);
        return Outcome::used_cached_next;
    }

    frame.call_read_played_mask(pr_ptr);
    const std::uint32_t played_mask = frame.eax_reg();
    const std::uint32_t rng_base = memory.load32(sound_rng_ptr_read, sound_rng_global);
    frame.prepare_random_selection_calls(rng_base, sound_def, pr_ptr);
    memory.store32(local_played_mask_write, frame.esp_off(0x24u), played_mask);
    frame.call_get_last_and_select_weighted(sound_def, pr_idx_arg, pr_ptr);
    const std::uint32_t updated_mask = memory.load32(local_played_mask_read, frame.esp_off(0x10u));
    frame.write_mask_and_last_played_and_finish(updated_mask, sound_def, pr_ptr);
    return Outcome::picked_random_perm;
}

} // namespace sound_perm_choose_next
} // namespace halo2::native_sound_perm_choose_next
