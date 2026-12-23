#pragma once
// Pure native domain logic for spawning an impact effect from a particle collision (2502B0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_spawn_particle_impact_effect {

inline constexpr std::uint32_t kFrameSize = 0x108u;
inline constexpr std::uint32_t kBuildBasisTarget = 0x250220u;
inline constexpr std::uint32_t kComputeSpeedTarget = 0x2501c0u;
inline constexpr std::uint32_t kInitEffectDescTarget = 0x1798e0u;
inline constexpr std::uint32_t kDispatchEffectTarget = 0x178e30u;
inline constexpr std::uint32_t kEffectCategoryImpact = 6u;

struct LocalEffectDesc {
    std::uint32_t flags;
    std::uint8_t pad_04[0x40u];
    std::uint32_t scale_a;
    std::uint32_t scale_b;
};
static_assert(offsetof(LocalEffectDesc, flags) == 0x0u);
static_assert(offsetof(LocalEffectDesc, scale_a) == 0x44u);
static_assert(offsetof(LocalEffectDesc, scale_b) == 0x48u);

namespace effect_particle_frame_spawn_particle_impact_effect {

enum class Access : unsigned {
    tag_arg_r,
    desc_flags_w,
    desc_scale_a_w,
    desc_scale_b_w,
};

enum class Outcome : unsigned {
    spawned,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.enter();
    adapter.call_build_basis();
    adapter.call_compute_speed();
    const std::uint32_t tag_arg = memory.load32(Access::tag_arg_r, adapter.tag_arg_addr());
    const std::uint32_t desc_ptr = adapter.prepare_init_desc(tag_arg);
    memory.store32(Access::desc_flags_w, desc_ptr + offsetof(LocalEffectDesc, flags), 0u);
    adapter.call_init_desc();
    const std::uint32_t scale_bits = adapter.prepare_dispatch_effect();
    const std::uint32_t esp_now = adapter.current_esp();
    memory.store32(Access::desc_scale_a_w, esp_now + 0x48u, scale_bits);
    memory.store32(Access::desc_scale_b_w, esp_now + 0x4cu, scale_bits);
    adapter.call_dispatch_effect();
    adapter.finish();
    return Outcome::spawned;
}

} // namespace effect_particle_frame_spawn_particle_impact_effect
} // namespace halo2::native_effect_particle_frame_spawn_particle_impact_effect
