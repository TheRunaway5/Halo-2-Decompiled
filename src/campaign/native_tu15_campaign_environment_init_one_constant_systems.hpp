#pragma once
// Pure native domain logic for campaign environment unit-scale global init (3811B0).
#include <cstdint>

namespace halo2::native_campaign_environment_init_one_constant {

inline constexpr std::uint32_t kOneConstAddr = 0x46a0d0u;
inline constexpr std::uint32_t kEnvScaleGlobalAddr = 0x556e10u;

namespace campaign_environment_init_one_constant {

enum class Access : unsigned {
    one_const_r,
    scale_global_w,
};

enum class Outcome : unsigned {
    initialized,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t val = memory.load32(Access::one_const_r, kOneConstAddr);
    memory.store32(Access::scale_global_w, kEnvScaleGlobalAddr, val);
    adapter.finish();
    return Outcome::initialized;
}

} // namespace campaign_environment_init_one_constant
} // namespace halo2::native_campaign_environment_init_one_constant
