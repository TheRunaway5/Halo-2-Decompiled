#pragma once
// Pure domain logic for MSVC CRT x87 pow core (37CE0C).
// Handles control-word preservation (332099/332122), finite base/exponent
// evaluation via fyl2x + exp2 (332084) + range check (33216D), negative-base
// integer classification (37CFD1), zero-base special cases, and nonfinite
// NaN/Inf classification (3320C9 / 332030 / FNSAVE fallback fault).
#include <cstdint>

namespace halo2::native_crt_x87_pow_core {

namespace globals {
inline constexpr std::uint32_t kMathErrorFlagAddr = 0x48d4f4u;
inline constexpr std::uint32_t kPowNameAddr = 0x473368u;
inline constexpr std::uint32_t kExtendedInfAddr = 0x4733ecu;
inline constexpr std::uint32_t kExtendedIndefAddr = 0x46ec98u;
inline constexpr std::uint32_t kTwoArgErrorTarget = 0x332030u;
inline constexpr std::uint32_t kExp2Target = 0x332084u;
inline constexpr std::uint32_t kSetDefaultCwTarget = 0x332099u;
inline constexpr std::uint32_t kLoadArgTarget = 0x3320c9u;
inline constexpr std::uint32_t kRestoreCwTarget = 0x332122u;
inline constexpr std::uint32_t kRangeCheckTarget = 0x33216du;
inline constexpr std::uint32_t kClassifyIntTarget = 0x37cfd1u;
inline constexpr std::uint32_t kSpecialInfTarget = 0x37d948u;
} // namespace globals

inline constexpr std::uint32_t kDoubleExponentMask = 0x7ff00000u;
inline constexpr std::uint32_t kDoubleMantissaMask = 0x000fffffu;
inline constexpr std::uint32_t kDoubleAbsMask = 0x7fffffffu;
inline constexpr std::uint16_t kDefaultControlWord = 0x027fu;
inline constexpr std::uint32_t kPowOpcode = 0x1du;

namespace crt_x87_pow_core {
enum class Outcome : unsigned {
    finite_positive_range_check,
    finite_positive_fast_restore,
    finite_negative_odd_int,
    finite_negative_even_int,
    finite_negative_non_int,
    zero_base_zero_exp,
    zero_base_pos_exp,
    zero_base_neg_exp_singularity,
    nonfinite_nan_signaling,
    nonfinite_nan_quiet,
};

template<class Frame>
Outcome run(Frame &frame) {
    frame.save_control_word_and_maybe_init();

    const bool exp_nonfinite = frame.check_exponent_nonfinite();
    if (exp_nonfinite) {
        const bool exp_is_nan = frame.classify_nonfinite_exponent_and_load_base();
        if (exp_is_nan) {
            if (frame.exp_nan_is_signaling()) {
                frame.emit_nan_domain_error();
                return Outcome::nonfinite_nan_signaling;
            }
            frame.increment_quiet_nan_flag();
        }
        return frame.handle_nonfinite_dispatch();
    }

    const bool base_nonfinite = frame.load_base_and_check_nonfinite();
    if (base_nonfinite) {
        frame.clear_nan_flag();
        return frame.handle_nonfinite_dispatch();
    }

    if (frame.base_exponent_is_zero() && frame.base_is_exact_zero()) {
        if (frame.exp_is_exact_zero()) {
            frame.return_one_for_zero_pow_zero();
            return Outcome::zero_base_zero_exp;
        }
        const bool neg_exp = frame.classify_zero_base_nonzero_exp();
        if (neg_exp) {
            frame.emit_zero_pow_neg_singularity();
            return Outcome::zero_base_neg_exp_singularity;
        }
        frame.return_signed_zero_for_zero_pow_pos();
        return Outcome::zero_base_pos_exp;
    }

    const bool negative_base = frame.check_base_sign_negative();
    unsigned neg_class = 0u;
    if (negative_base) {
        neg_class = frame.classify_negative_base_exponent();
        if (neg_class == 0u) {
            frame.emit_negative_base_domain_error();
            return Outcome::finite_negative_non_int;
        }
    }

    const bool range_checked = frame.compute_fyl2x_exp2_and_finish();
    if (negative_base) {
        return (neg_class == 1u) ? Outcome::finite_negative_odd_int
                                 : Outcome::finite_negative_even_int;
    }
    return range_checked ? Outcome::finite_positive_range_check
                         : Outcome::finite_positive_fast_restore;
}
} // namespace crt_x87_pow_core
} // namespace halo2::native_crt_x87_pow_core
