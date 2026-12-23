#pragma once
// Pure native domain logic for detaching campaign environment controller table (1378B0).
#include <cstdint>

namespace halo2::native_campaign_environment_detach_controllers {

inline constexpr std::uint32_t kEnvControllersPtrAddr = 0x4f3010u;

namespace campaign_environment_detach_controllers {

enum class Access : unsigned {
    controllers_ptr_w,
};

enum class Outcome : unsigned {
    detached,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    memory.store32(Access::controllers_ptr_w, kEnvControllersPtrAddr, 0u);
    adapter.finish();
    return Outcome::detached;
}

} // namespace campaign_environment_detach_controllers
} // namespace halo2::native_campaign_environment_detach_controllers
