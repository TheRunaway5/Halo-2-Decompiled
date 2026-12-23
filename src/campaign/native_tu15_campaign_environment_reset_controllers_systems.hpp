#pragma once
// Pure native domain logic for zeroing campaign environment controller bank (1378C0).
#include <cstdint>

namespace halo2::native_campaign_environment_reset_controllers {

inline constexpr std::uint32_t kEnvControllersPtrAddr = 0x4f3010u;
inline constexpr std::uint32_t kControllerBankDwords = 0x81u;

namespace campaign_environment_reset_controllers {

enum class Access : unsigned {
    controllers_ptr_r,
    clear_dword_w,
};

enum class Outcome : unsigned {
    null_bank,
    cleared_forward,
    cleared_backward,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.push_edi();
    const std::uint32_t bank = memory.load32(Access::controllers_ptr_r, kEnvControllersPtrAddr);
    if (adapter.is_null(bank)) {
        adapter.finish();
        return Outcome::null_bank;
    }
    adapter.prepare_clear();
    const bool backward = adapter.direction_backward();
    const std::uint32_t delta = backward ? 0xfffffffcu : 4u;
    std::uint32_t cursor = bank;
    for (std::uint32_t rem = kControllerBankDwords; rem > 0u; --rem) {
        memory.store32(Access::clear_dword_w, cursor, 0u);
        cursor += delta;
        adapter.step_clear(cursor, rem - 1u);
    }
    adapter.finish();
    return backward ? Outcome::cleared_backward : Outcome::cleared_forward;
}

} // namespace campaign_environment_reset_controllers
} // namespace halo2::native_campaign_environment_reset_controllers
