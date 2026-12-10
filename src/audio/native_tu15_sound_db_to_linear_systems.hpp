#pragma once
// Native TU1.5 decibels-to-linear-amplitude converter (220000).
// Clamps the input dB gain to [-64.0f, 0.0f] and computes 10^(dB / 20) on the
// x87 FPU stack using 2^(dB * (1/20) * ln(10) * log2(e)), returning the
// extended-precision amplitude in ST(0).
#include <cstdint>

namespace halo2::native_sound_db_to_linear {

inline constexpr std::uint32_t min_db_global = 0x455b0cu;      // -64.0f
inline constexpr std::uint32_t zero_db_global = 0x46a0e8u;     // 0.0f
inline constexpr std::uint32_t inv_twenty_global = 0x46a12cu;  // 0.05f
inline constexpr std::uint32_t ln10_global = 0x455b14u;        // ln(10)
inline constexpr std::uint32_t min_db_bits = 0xc2800000u;      // -64.0f
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

struct sound_db_to_linear {
    enum class Access : unsigned {
        arg_db_read,
        min_db_read,
        arg_db_rewrite,
        arg_db_xmm_read,
        zero_db_read,
        clamped_db_write,
        clamped_db_fld,
        inv_twenty_read,
        ln10_read,
    };

    enum class Outcome : unsigned {
        clamped_min_db,
        clamped_zero_db,
        in_range_db,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        std::uint32_t db_bits = memory.load32(arg_db_read, frame.esp_off(4u));
        (void)memory.load32(min_db_read, min_db_global);
        memory.store32(arg_db_rewrite, frame.esp_off(4u), db_bits);
        (void)memory.load32(arg_db_xmm_read, frame.esp_off(4u));

        Outcome outcome = Outcome::in_range_db;
        if (frame.is_below_min_db()) {
            db_bits = frame.set_min_db_eax();
            outcome = Outcome::clamped_min_db;
        } else {
            const std::uint32_t zero_bits = memory.load32(zero_db_read, zero_db_global);
            if (frame.is_above_zero_db(zero_bits)) {
                db_bits = frame.zero_eax();
                outcome = Outcome::clamped_zero_db;
            }
        }

        memory.store32(clamped_db_write, frame.esp_off(4u), db_bits);
        const std::uint32_t clamped = memory.load32(clamped_db_fld, frame.esp_off(4u));
        frame.x87_push_float(clamped);
        const std::uint32_t inv20 = memory.load32(inv_twenty_read, inv_twenty_global);
        frame.x87_mul_float(inv20);
        const std::uint32_t ln10 = memory.load32(ln10_read, ln10_global);
        frame.x87_mul_exp_and_finish(ln10);
        return outcome;
    }
};

} // namespace halo2::native_sound_db_to_linear
