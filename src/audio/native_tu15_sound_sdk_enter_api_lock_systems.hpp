#pragma once
// Pure native logic for DirectSound API critical-section acquisition (0x00383F7E).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_enter_api_lock {

inline constexpr std::uint32_t kKpcrIrqlOffset = 0x24u;
inline constexpr std::uint32_t kApiCritSecAddr = 0x390bf8u;
inline constexpr std::uint32_t kEnterCritSecImportAddr = 0x41b680u;

struct KpcrHeader {
    std::uint8_t pad0[0x24];
    std::uint8_t current_irql;
};
static_assert(offsetof(KpcrHeader, current_irql) == kKpcrIrqlOffset);

namespace sound_sdk_enter_api_lock {

enum class Access : unsigned {
    irql_r,
    enter_cs_fn_r,
};

enum class Outcome : unsigned {
    elevated_irql_skipped,
    acquired_lock,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t irql = memory.load8(Access::irql_r, control.fs_base() + kKpcrIrqlOffset);
    if (!control.test_zero8(irql)) {
        control.return_false();
        return Outcome::elevated_irql_skipped;
    }
    control.push_cs_addr(kApiCritSecAddr);
    const std::uint32_t enter_fn = memory.load32(Access::enter_cs_fn_r, kEnterCritSecImportAddr);
    control.call_enter_cs(enter_fn);
    control.return_true();
    return Outcome::acquired_lock;
}

} // namespace sound_sdk_enter_api_lock
} // namespace halo2::native_sound_sdk_enter_api_lock
