#pragma once
// Native TU1.5 linear-amplitude-to-decibels converter (220200).
// Clamps linear amplitude (XMM0) to [0.0f, 1.0f], computes 20 * log10(amp)
// using x87 FLDLG2/FYL2X when amp > 0, clamps the result to [-64.0f, 0.0f],
// and returns the IEEE-754 float bits in EAX.
#include <cstdint>

namespace halo2::native_sound_linear_to_db {

inline constexpr std::uint32_t unit_one_global = 0x46a0d0u;  // 1.0f
inline constexpr std::uint32_t min_db_global = 0x455b0cu;    // -64.0f
inline constexpr std::uint32_t twenty_global = 0x46a118u;    // 20.0f
inline constexpr std::uint32_t min_db_bits = 0xc2800000u;    // -64.0f

struct sound_linear_to_db {
    enum class Access : unsigned {
        local_zero_write,
        unit_one_read,
        local_one_write,
        local_amp_write,
        min_db_read,
        local_amp_fld,
        twenty_read,
        local_db_spill_write,
        min_db_fld,
        local_db_reload,
        local_out_write,
        local_ret_read,
    };

    enum class Outcome : unsigned {
        nonpositive_silence,
        below_floor_silence,
        in_range_db,
        clamped_unity_zero_db,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.push_ecx_and_zero_xmm1();
        bool clamped_to_one = false;
        if (frame.is_amp_negative()) {
            memory.store32(local_zero_write, frame.esp_off(0u), frame.xmm1_bits());
        } else {
            (void)memory.load32(unit_one_read, unit_one_global);
            const bool above_one = frame.is_amp_above_one();
            memory.store32(local_one_write, frame.esp_off(0u), frame.xmm2_bits());
            if (above_one) {
                clamped_to_one = true;
            } else {
                memory.store32(local_amp_write, frame.esp_off(0u), frame.xmm0_bits());
            }
        }

        const bool amp_pos = frame.cmp_amp_positive();
        (void)memory.load32(min_db_read, min_db_global);

        Outcome outcome = Outcome::nonpositive_silence;
        if (!amp_pos) {
            frame.set_xmm0_min_db();
        } else {
            const std::uint32_t clamped_amp = memory.load32(local_amp_fld, frame.esp_off(0u));
            frame.x87_push_amp_log10(clamped_amp);
            const std::uint32_t twenty = memory.load32(twenty_read, twenty_global);
            const std::uint32_t spilled_db = frame.x87_mul_twenty_and_spill(twenty);
            memory.store32(local_db_spill_write, frame.esp_off(0u), spilled_db);
            const std::uint32_t min_db_val = memory.load32(min_db_fld, min_db_global);
            if (frame.x87_is_below_min_db(min_db_val)) {
                frame.set_xmm0_min_db();
                outcome = Outcome::below_floor_silence;
            } else {
                (void)memory.load32(local_db_reload, frame.esp_off(0u));
                frame.clamp_xmm0_le_zero();
                outcome = clamped_to_one ? Outcome::clamped_unity_zero_db : Outcome::in_range_db;
            }
        }

        const bool final_below_min = frame.cmp_min_db_above_xmm0();
        memory.store32(local_out_write, frame.esp_off(0u), frame.xmm0_bits());
        if (final_below_min) {
            frame.finish_min_db_const();
            return outcome;
        }
        if (frame.cmp_xmm0_above_zero()) {
            frame.finish_zero_const();
            return outcome;
        }
        (void)memory.load32(local_ret_read, frame.esp_off(0u));
        frame.finish_loaded();
        return outcome;
    }
};

} // namespace halo2::native_sound_linear_to_db
