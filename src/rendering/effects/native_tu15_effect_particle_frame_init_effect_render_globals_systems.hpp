#pragma once
// Pure native domain logic for initializing the static effect render globals struct (380E70).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_init_effect_render_globals {

inline constexpr std::uint32_t kDefaultSeedWordAddr = 0x55d728u;
inline constexpr std::uint32_t kEffectRenderGlobalsAddr = 0x5564f0u;
inline constexpr std::uint32_t kEffectTagGroup = 0x65666665u;
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;

struct EffectRenderGlobals {
    std::uint16_t field_00;
    std::uint16_t field_02;
    std::uint32_t tag_group_a;
    std::uint32_t handle_a;
    std::uint32_t field_0c;
    std::uint16_t seed_word;
    std::uint16_t field_12;
    std::uint16_t field_14;
    std::uint16_t field_16;
    std::uint32_t float_18;
    std::uint32_t float_1c;
    std::uint32_t float_20;
    std::uint32_t float_24;
    std::uint32_t float_28;
    std::uint32_t tag_group_b;
    std::uint32_t handle_b;
    std::uint16_t field_34;
    std::uint16_t field_36;
    std::uint32_t float_38;
    std::uint32_t float_3c;
    std::uint32_t tag_group_c;
    std::uint32_t handle_c;
    std::uint32_t float_48;
    std::uint32_t float_4c;
    std::uint32_t float_50;
    std::uint32_t float_54;
};
static_assert(offsetof(EffectRenderGlobals, seed_word) == 0x10u);
static_assert(offsetof(EffectRenderGlobals, tag_group_b) == 0x2cu);
static_assert(offsetof(EffectRenderGlobals, tag_group_c) == 0x40u);
static_assert(offsetof(EffectRenderGlobals, float_54) == 0x54u);
static_assert(sizeof(EffectRenderGlobals) == 0x58u);

namespace effect_particle_frame_init_effect_render_globals {

enum class Access : unsigned {
    seed_word_r,
    seed_word_w,
    field_00_w,
    field_02_w,
    tag_group_a_w,
    handle_a_w,
    field_0c_w,
    field_12_w,
    field_14_w,
    field_16_w,
    float_18_w,
    float_1c_w,
    float_20_w,
    float_24_w,
    float_28_w,
    tag_group_b_w,
    handle_b_w,
    field_34_w,
    field_36_w,
    float_38_w,
    float_3c_w,
    tag_group_c_w,
    handle_c_w,
    float_48_w,
    float_4c_w,
    float_50_w,
    float_54_w,
};

enum class Outcome : unsigned {
    initialized,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.enter();
    const std::uint16_t seed = memory.load16(Access::seed_word_r, kDefaultSeedWordAddr);
    adapter.prepare_constants();
    constexpr std::uint32_t base = kEffectRenderGlobalsAddr;
    memory.store16(Access::seed_word_w, base + offsetof(EffectRenderGlobals, seed_word), seed);
    memory.store16(Access::field_00_w, base + offsetof(EffectRenderGlobals, field_00), 0u);
    memory.store16(Access::field_02_w, base + offsetof(EffectRenderGlobals, field_02), 0u);
    memory.store32(Access::tag_group_a_w, base + offsetof(EffectRenderGlobals, tag_group_a), kEffectTagGroup);
    memory.store32(Access::handle_a_w, base + offsetof(EffectRenderGlobals, handle_a), kInvalidHandle);
    memory.store32(Access::field_0c_w, base + offsetof(EffectRenderGlobals, field_0c), 0u);
    memory.store16(Access::field_12_w, base + offsetof(EffectRenderGlobals, field_12), 0u);
    memory.store16(Access::field_14_w, base + offsetof(EffectRenderGlobals, field_14), 0u);
    memory.store16(Access::field_16_w, base + offsetof(EffectRenderGlobals, field_16), 0u);
    memory.store32(Access::float_18_w, base + offsetof(EffectRenderGlobals, float_18), 0u);
    memory.store32(Access::float_1c_w, base + offsetof(EffectRenderGlobals, float_1c), 0u);
    memory.store32(Access::float_20_w, base + offsetof(EffectRenderGlobals, float_20), 0u);
    memory.store32(Access::float_24_w, base + offsetof(EffectRenderGlobals, float_24), 0u);
    memory.store32(Access::float_28_w, base + offsetof(EffectRenderGlobals, float_28), 0u);
    memory.store32(Access::tag_group_b_w, base + offsetof(EffectRenderGlobals, tag_group_b), kEffectTagGroup);
    memory.store32(Access::handle_b_w, base + offsetof(EffectRenderGlobals, handle_b), kInvalidHandle);
    memory.store16(Access::field_34_w, base + offsetof(EffectRenderGlobals, field_34), 0u);
    memory.store16(Access::field_36_w, base + offsetof(EffectRenderGlobals, field_36), 0u);
    memory.store32(Access::float_38_w, base + offsetof(EffectRenderGlobals, float_38), 0u);
    memory.store32(Access::float_3c_w, base + offsetof(EffectRenderGlobals, float_3c), 0u);
    memory.store32(Access::tag_group_c_w, base + offsetof(EffectRenderGlobals, tag_group_c), kEffectTagGroup);
    memory.store32(Access::handle_c_w, base + offsetof(EffectRenderGlobals, handle_c), kInvalidHandle);
    memory.store32(Access::float_48_w, base + offsetof(EffectRenderGlobals, float_48), 0u);
    memory.store32(Access::float_4c_w, base + offsetof(EffectRenderGlobals, float_4c), 0u);
    memory.store32(Access::float_50_w, base + offsetof(EffectRenderGlobals, float_50), 0u);
    memory.store32(Access::float_54_w, base + offsetof(EffectRenderGlobals, float_54), 0u);
    adapter.finish();
    return Outcome::initialized;
}

} // namespace effect_particle_frame_init_effect_render_globals
} // namespace halo2::native_effect_particle_frame_init_effect_render_globals
