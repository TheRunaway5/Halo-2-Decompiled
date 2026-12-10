#pragma once
// Native TU1.5 sound random scalar range evaluator, entered at 127D70
// (source_sound_random_scalar_tu15_generated.cpp): indexes the sound gestalt
// scale table ([0x52D664]+4, stride 0x38) by int16 [EAX+6], advances the global
// LCG seed at [[0x4F3CD8]+4] (seed = seed * 0x19660D + 0x3C6EF35F), converts
// (seed >> 16) to float via x87 (* [0x46A160]), and computes
// (range_max - 0.0f) * t + 0.0f + range_base in SSE, returning bits in EAX.
//
//   sound_random_scalar::sample   127D70(EAX = sound_def_ptr) -> EAX (float bits)
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_random_scalar {
using native_object_update::at;
using native_object_update::widen16;

inline constexpr std::uint32_t sound_gestalt_global = 0x52d664u;
inline constexpr std::uint32_t gestalt_scales_ptr_offset = 0x4u;
inline constexpr std::uint32_t scale_entry_stride = 0x38u;
inline constexpr std::uint32_t rng_state_ptr_global = 0x4f3cd8u;
inline constexpr std::uint32_t rng_seed_offset = 0x4u;
inline constexpr std::uint32_t lcg_multiplier = 0x19660du;
inline constexpr std::uint32_t lcg_increment = 0x3c6ef35fu;
inline constexpr std::uint32_t uint32_fixup_global = 0x46a0c8u;
inline constexpr std::uint32_t inv_65536_global = 0x46a160u;
inline constexpr std::uint32_t stack_frame_bytes = 0xcu;

struct SoundScaleRefLayout {
    std::uint8_t pad0[0x6u];
    std::int16_t scale_index;
};
static_assert(offsetof(SoundScaleRefLayout, scale_index) == 0x6u);

struct SoundScaleEntryLayout {
    std::uint8_t pad0[0x10u];
    std::uint32_t range_base;
    std::uint32_t range_max;
};
static_assert(offsetof(SoundScaleEntryLayout, range_base) == 0x10u);
static_assert(offsetof(SoundScaleEntryLayout, range_max) == 0x14u);

namespace sound_random_scalar {
enum class Access {
    scale_index,
    sound_gestalt_ptr,
    scales_base_ptr,
    rng_state_ptr,
    rng_seed_load,
    rng_seed_store,
    rand_u16_spill,
    rand_u16_fild,
    uint32_fixup_const,
    inv_65536_const,
    range_max_load,
    range_base_load,
    range_max_spill,
    range_max_sse,
    rand_t_spill,
    zero_spill,
    zero_sse,
    rand_t_sse,
    range_base_spill,
    range_base_sse,
    result_spill,
    result_load,
};

enum class Outcome {
    sampled,
    signed_fixup,
};

template<class Memory, class Frame>
Outcome sample(Memory &memory, Frame &frame, std::uint32_t sound_def) {
    using enum Access;
    frame.open_frame();
    const std::uint32_t idx = widen16(memory.load16(scale_index, at(sound_def, offsetof(SoundScaleRefLayout, scale_index))));
    const std::uint32_t gestalt = memory.load32(sound_gestalt_ptr, sound_gestalt_global);
    const std::uint32_t idx_off = frame.scale_offset(idx);
    const std::uint32_t scales_base = memory.load32(scales_base_ptr, at(gestalt, gestalt_scales_ptr_offset));
    const std::uint32_t entry = frame.add_scales_base(idx_off, scales_base);

    const std::uint32_t rng_state = memory.load32(rng_state_ptr, rng_state_ptr_global);
    const std::uint32_t seed = memory.load32(rng_seed_load, at(rng_state, rng_seed_offset));
    const std::uint32_t next_seed = frame.advance_seed(seed);
    memory.store32(rng_seed_store, at(rng_state, rng_seed_offset), next_seed);

    const std::uint32_t rand_u16 = frame.extract_u16(next_seed);
    const std::uint32_t slot0 = frame.slot_addr(0u);
    const std::uint32_t slot4 = frame.slot_addr(4u);
    const std::uint32_t slot8 = frame.slot_addr(8u);

    memory.store32(rand_u16_spill, slot8, rand_u16);
    const std::uint32_t fild_bits = memory.load32(rand_u16_fild, slot8);
    frame.push_i32_x87(fild_bits);

    Outcome outcome = Outcome::sampled;
    if (frame.needs_signed_fixup()) {
        outcome = Outcome::signed_fixup;
        const std::uint32_t fixup_bits = memory.load32(uint32_fixup_const, uint32_fixup_global);
        frame.add_x87_f32(fixup_bits);
    }
    const std::uint32_t scale_bits = memory.load32(inv_65536_const, inv_65536_global);
    frame.mul_x87_f32(scale_bits);

    const std::uint32_t range_max = memory.load32(range_max_load, at(entry, offsetof(SoundScaleEntryLayout, range_max)));
    const std::uint32_t range_base = memory.load32(range_base_load, at(entry, offsetof(SoundScaleEntryLayout, range_base)));

    memory.store32(range_max_spill, slot0, range_max);
    frame.load_xmm0_ss(memory.load32(range_max_sse, slot0));
    const std::uint32_t t_bits = frame.spill_pop_x87_f32();
    memory.store32(rand_t_spill, slot8, t_bits);
    memory.store32(zero_spill, slot4, 0u);
    frame.load_xmm1_ss(memory.load32(zero_sse, slot4));
    frame.sub_xmm0_xmm1();
    frame.mul_xmm0_ss(memory.load32(rand_t_sse, slot8));
    memory.store32(range_base_spill, slot0, range_base);
    frame.add_xmm0_xmm1();
    frame.add_xmm0_ss(memory.load32(range_base_sse, slot0));
    memory.store32(result_spill, slot0, frame.xmm0_low_bits());
    (void)memory.load32(result_load, slot0);
    frame.close_frame();
    return outcome;
}
} // namespace sound_random_scalar
} // namespace halo2::native_sound_random_scalar
