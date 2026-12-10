#pragma once
// Native TU1.5 sound random short range evaluator, entered at 127E00
// (source_sound_random_short_tu15_generated.cpp): indexes the sound gestalt
// scale table ([0x52D664]+4, stride 0x38) by int16 [EAX+6], reads int16 bounds
// [entry+0x18] (min) and [entry+0x1A] (max), advances the caller's LCG seed at
// [ECX] (seed = seed * 0x19660D + 0x3C6EF35F), and returns
// (max - min) * ((seed >> 16) * [0x46A160]) + min on x87 ST(0).
//
//   sound_random_short::sample   127E00(EAX = sound_def_ptr, ECX = seed_ptr) -> ST(0)
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_random_short {
using native_object_update::at;
using native_object_update::widen16;

inline constexpr std::uint32_t sound_gestalt_global = 0x52d664u;
inline constexpr std::uint32_t gestalt_scales_ptr_offset = 0x4u;
inline constexpr std::uint32_t scale_entry_stride = 0x38u;
inline constexpr std::uint32_t lcg_multiplier = 0x19660du;
inline constexpr std::uint32_t lcg_increment = 0x3c6ef35fu;
inline constexpr std::uint32_t uint32_fixup_global = 0x46a0c8u;
inline constexpr std::uint32_t inv_65536_global = 0x46a160u;

struct SoundScaleRefLayout {
    std::uint8_t pad0[0x6u];
    std::int16_t scale_index;
};
static_assert(offsetof(SoundScaleRefLayout, scale_index) == 0x6u);

struct SoundShortRangeLayout {
    std::uint8_t pad0[0x18u];
    std::int16_t min_short;
    std::int16_t max_short;
};
static_assert(offsetof(SoundShortRangeLayout, min_short) == 0x18u);
static_assert(offsetof(SoundShortRangeLayout, max_short) == 0x1au);

namespace sound_random_short {
enum class Access {
    scale_index,
    sound_gestalt_ptr,
    scales_base_ptr,
    max_short_load,
    min_short_load,
    max_spill,
    max_fild,
    min_spill,
    seed_load,
    min_fild,
    seed_store,
    rand_u16_spill,
    rand_u16_fild,
    uint32_fixup_const,
    inv_65536_const,
};

enum class Outcome {
    sampled,
    signed_fixup,
};

template<class Memory, class Frame>
Outcome sample(Memory &memory, Frame &frame, std::uint32_t sound_def, std::uint32_t seed_ptr) {
    using enum Access;
    frame.push_ecx();
    const std::uint32_t idx = widen16(memory.load16(scale_index, at(sound_def, offsetof(SoundScaleRefLayout, scale_index))));
    const std::uint32_t gestalt = memory.load32(sound_gestalt_ptr, sound_gestalt_global);
    const std::uint32_t idx_off = frame.scale_offset(idx);
    frame.push_esi();
    const std::uint32_t scales_base = memory.load32(scales_base_ptr, at(gestalt, gestalt_scales_ptr_offset));
    const std::uint32_t max_val = widen16(memory.load16(max_short_load, idx_off + scales_base + offsetof(SoundShortRangeLayout, max_short)));
    const std::uint32_t entry = frame.add_scales_base(idx_off, scales_base);
    const std::uint32_t min_val = widen16(memory.load16(min_short_load, at(entry, offsetof(SoundShortRangeLayout, min_short))));

    const std::uint32_t slot4 = frame.scratch_slot_addr();
    memory.store32(max_spill, slot4, max_val);
    frame.push_i32_x87(memory.load32(max_fild, slot4));

    memory.store32(min_spill, slot4, min_val);
    const std::uint32_t seed = memory.load32(seed_load, seed_ptr);
    frame.push_i32_x87(memory.load32(min_fild, slot4));

    const std::uint32_t next_seed = frame.advance_seed(seed);
    memory.store32(seed_store, seed_ptr, next_seed);
    const std::uint32_t rand_u16 = frame.extract_u16(next_seed);
    memory.store32(rand_u16_spill, slot4, rand_u16);
    frame.push_i32_x87(memory.load32(rand_u16_fild, slot4));

    Outcome outcome = Outcome::sampled;
    if (frame.needs_signed_fixup()) {
        outcome = Outcome::signed_fixup;
        frame.add_x87_f32(memory.load32(uint32_fixup_const, uint32_fixup_global));
    }
    frame.mul_x87_f32(memory.load32(inv_65536_const, inv_65536_global));
    frame.finish_x87_and_epilogue();
    return outcome;
}
} // namespace sound_random_short
} // namespace halo2::native_sound_random_short
