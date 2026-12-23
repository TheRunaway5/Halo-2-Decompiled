#pragma once
// Pure domain logic for MSVC CRT x87 math result range check (33216D).
// Spills ST(0) as IEEE double to classify normal/underflow/overflow exponents,
// scales subnormal/huge results by 2^±1536, checks masked inexact control
// word bits, restores the saved x87 control word, or dispatches CRT 1-arg /
// 2-arg math error handlers (332047 / 332030).
#include <cstdint>

namespace halo2::native_crt_x87_math_range_check {

namespace globals {
inline constexpr std::uint32_t kUnderflowScaleAddr = 0x4202e0u;
inline constexpr std::uint32_t kUnderflowThresholdAddr = 0x4202d0u;
inline constexpr std::uint32_t kUnderflowAdjustAddr = 0x4202f0u;
inline constexpr std::uint32_t kOverflowScaleAddr = 0x4202d8u;
inline constexpr std::uint32_t kOverflowThresholdAddr = 0x4202c8u;
inline constexpr std::uint32_t kOverflowAdjustAddr = 0x4202e8u;
inline constexpr std::uint32_t kOneArgErrorTarget = 0x332047u;
inline constexpr std::uint32_t kTwoArgErrorTarget = 0x332030u;
} // namespace globals

inline constexpr std::uint32_t kDoubleExponentMask = 0x7ff00000u;
inline constexpr std::uint16_t kDefaultControlWord = 0x027fu;
inline constexpr std::uint16_t kInexactMaskBit = 0x0020u;
inline constexpr std::uint32_t kTwoArgOpcode = 0x1du;
inline constexpr std::uint32_t kErrOverflow = 3u;
inline constexpr std::uint32_t kErrUnderflow = 4u;
inline constexpr std::uint32_t kErrInexact = 8u;

namespace crt_x87_math_range_check {
enum class Outcome : unsigned {
    normal_default_cw,
    normal_restore_cw,
    normal_inexact_1arg,
    normal_inexact_2arg,
    underflow_scaled,
    underflow_adjusted,
    overflow_scaled,
    overflow_adjusted,
};

template<class Frame>
Outcome run(Frame &frame) {
    const std::uint32_t exp_bits = frame.spill_and_extract_exponent();
    if (exp_bits == 0u) {
        const bool adjusted = frame.handle_underflow_scale();
        frame.dispatch_error_handler_and_return();
        return adjusted ? Outcome::underflow_adjusted : Outcome::underflow_scaled;
    }
    if (exp_bits == kDoubleExponentMask) {
        const bool adjusted = frame.handle_overflow_scale();
        frame.dispatch_error_handler_and_return();
        return adjusted ? Outcome::overflow_adjusted : Outcome::overflow_scaled;
    }

    const unsigned cw_status = frame.check_saved_control_word();
    if (cw_status == 0u) {
        frame.finish_pop_edx_ret(0x3321bcu, 0x3321bdu);
        return Outcome::normal_default_cw;
    }
    if (cw_status == 1u) {
        frame.reload_saved_control_word_and_return();
        return Outcome::normal_restore_cw;
    }
    const bool two_arg = frame.dispatch_error_handler_and_return();
    return two_arg ? Outcome::normal_inexact_2arg : Outcome::normal_inexact_1arg;
}
} // namespace crt_x87_math_range_check
} // namespace halo2::native_crt_x87_math_range_check
