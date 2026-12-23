#pragma once
// Pure native domain logic for lens query occlusion reciprocal initializer (3803B0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_lens_query_init_occlusion_reciprocal {

inline constexpr std::uint32_t kReciprocalConstAddr = 0x46a0c4u;
inline constexpr std::uint32_t kOcclusionScaleGlobalAddr = 0x532098u;

struct OcclusionScaleSlot {
    std::uint32_t reciprocal_bits;
};
static_assert(offsetof(OcclusionScaleSlot, reciprocal_bits) == 0u);

namespace lens_query_init_occlusion_reciprocal {

enum class Access : unsigned { const_r, global_w };
enum class Outcome : unsigned { initialized };

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t bits = memory.load32(Access::const_r, kReciprocalConstAddr);
    const std::uint32_t stored = adapter.load_to_xmm0(bits);
    memory.store32(Access::global_w, kOcclusionScaleGlobalAddr, stored);
    adapter.finish();
    return Outcome::initialized;
}

} // namespace lens_query_init_occlusion_reciprocal
} // namespace halo2::native_lens_query_init_occlusion_reciprocal
