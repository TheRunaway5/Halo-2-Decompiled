#pragma once
// Pure native logic for DirectSound voice status bitmask OR helper (0x0038A99E).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_set_status_bits {

struct VoiceStatusWord {
    std::uint16_t status_bits;
};
static_assert(offsetof(VoiceStatusWord, status_bits) == 0x0u);

namespace sound_frontend_dpc_set_status_bits {

enum class Access : unsigned {
    status_rmw_r,
    status_rmw_w,
};

enum class Outcome : unsigned {
    updated,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t addr = control.status_addr();
    const std::uint32_t cur = memory.load16(Access::status_rmw_r, addr + std::uint32_t(offsetof(VoiceStatusWord, status_bits)));
    const std::uint32_t updated = control.or16_mask(cur);
    memory.store16(Access::status_rmw_w, addr + std::uint32_t(offsetof(VoiceStatusWord, status_bits)), updated);
    control.finish();
    return Outcome::updated;
}

} // namespace sound_frontend_dpc_set_status_bits
} // namespace halo2::native_sound_frontend_dpc_set_status_bits
