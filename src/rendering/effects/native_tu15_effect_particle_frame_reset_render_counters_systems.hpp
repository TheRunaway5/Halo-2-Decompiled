#pragma once
// Pure native domain logic for particle frame render counters reset (22C480).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_reset_render_counters {

inline constexpr std::uint32_t kRenderCountersPtrAddr = 0x52d684u;

struct ParticleRenderCounters {
    std::uint32_t slots[10];
};
static_assert(sizeof(ParticleRenderCounters) == 0x28u);

namespace effect_particle_frame_reset_render_counters {

enum class Access : unsigned {
    ptr_r,
    slot0_w, slot1_w, slot2_w, slot3_w, slot4_w,
    slot5_w, slot6_w, slot7_w, slot8_w, slot9_w,
};

enum class Outcome : unsigned {
    cleared,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t base = memory.load32(Access::ptr_r, kRenderCountersPtrAddr);
    adapter.clear_eax();
    memory.store32(Access::slot0_w, base + 0x00u, 0u);
    memory.store32(Access::slot1_w, base + 0x04u, 0u);
    memory.store32(Access::slot2_w, base + 0x08u, 0u);
    memory.store32(Access::slot3_w, base + 0x0cu, 0u);
    memory.store32(Access::slot4_w, base + 0x10u, 0u);
    memory.store32(Access::slot5_w, base + 0x14u, 0u);
    memory.store32(Access::slot6_w, base + 0x18u, 0u);
    memory.store32(Access::slot7_w, base + 0x1cu, 0u);
    memory.store32(Access::slot8_w, base + 0x20u, 0u);
    memory.store32(Access::slot9_w, base + 0x24u, 0u);
    adapter.finish();
    return Outcome::cleared;
}

} // namespace effect_particle_frame_reset_render_counters
} // namespace halo2::native_effect_particle_frame_reset_render_counters
