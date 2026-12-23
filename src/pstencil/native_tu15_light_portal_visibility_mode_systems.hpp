#pragma once
// Pure domain logic for TU1.5 portal visibility mode classifier (30D80).
// Evaluates global visibility mode flags (0x4C6834), active state flags
// (*(uint8*)*(uint32*)0x4920E4 & 0x20), and two boolean overrides to return
// visibility mode enum {0, 1, 2, 3, 4}.
#include <cstdint>

namespace halo2::native_light_portal_visibility_mode {

namespace globals {
inline constexpr std::uint32_t kModeFlags = 0x4c6834u;
inline constexpr std::uint32_t kStatePtr = 0x4920e4u;
} // namespace globals

inline constexpr std::uint32_t kStateOverrideMask = 0x20u;

namespace light_portal_visibility_mode {
enum class Outcome : unsigned {
    mode_1_bit0,
    mode_4_state_flag,
    mode_0_bit1_override,
    mode_2_bit2_override,
    mode_3_default,
};

template<class Port>
Outcome classify(Port &port) {
    if (port.check_mode_bit0()) {
        port.return_mode_1();
        return Outcome::mode_1_bit0;
    }
    if (port.check_state_override()) {
        port.return_mode_4();
        return Outcome::mode_4_state_flag;
    }
    if (port.check_bit1_and_arg1()) {
        port.return_mode_0();
        return Outcome::mode_0_bit1_override;
    }
    if (port.check_bit2_and_arg2()) {
        return Outcome::mode_2_bit2_override;
    }
    port.set_mode_3();
    return Outcome::mode_3_default;
}
} // namespace light_portal_visibility_mode

} // namespace halo2::native_light_portal_visibility_mode
