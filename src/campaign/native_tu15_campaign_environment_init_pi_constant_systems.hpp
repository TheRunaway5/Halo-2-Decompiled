#pragma once
// Pure native domain logic for campaign environment PI global init (381010).
#include <cstdint>

namespace halo2::native_campaign_environment_init_pi_constant {

inline constexpr std::uint32_t kPiConstAddr = 0x46a2ecu;
inline constexpr std::uint32_t kEnvPiGlobalAddr = 0x556554u;

namespace campaign_environment_init_pi_constant {

enum class Access : unsigned {
    pi_const_r,
    pi_global_w,
};

enum class Outcome : unsigned {
    initialized,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t val = memory.load32(Access::pi_const_r, kPiConstAddr);
    memory.store32(Access::pi_global_w, kEnvPiGlobalAddr, val);
    adapter.finish();
    return Outcome::initialized;
}

} // namespace campaign_environment_init_pi_constant
} // namespace halo2::native_campaign_environment_init_pi_constant
