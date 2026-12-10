#pragma once
// Native TU1.5 bitmap mipmap count calculator (359D0).
// Verifies power-of-2 width (CX), height (arg0), and depth (AX), checks linear
// flag (arg2), computes max dimension (dividing width & height by 4 for DXT
// formats 14..16), evaluates floor(log2(max_dim)) via 140E80, and clamps the
// result to max_mips (arg3).
#include <cstdint>

namespace halo2::native_bitmap_mipmap_count {

inline constexpr std::uint32_t dxt_format_min = 0x0eu;
inline constexpr std::uint32_t dxt_format_max = 0x10u;
inline constexpr std::uint32_t stack_cleanup_bytes = 16u;

struct bitmap_mipmap_count {
    enum class Access : unsigned {
        arg_height_pow2_read,
        arg_linear_flag_read,
        arg_format_read,
        arg_height_uncomp_read,
        arg_max_mips_read,
    };

    enum class Outcome : unsigned {
        non_pow2_width,
        non_pow2_height_or_depth,
        linear_no_mips,
        dxt_compressed_mips,
        uncompressed_mips,
        clamped_to_max_mips,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        Outcome outcome = Outcome::uncompressed_mips;
        if (!frame.prologue_check_width_pow2()) {
            outcome = Outcome::non_pow2_width;
        } else {
            const std::uint32_t h_raw = memory.load16(arg_height_pow2_read, frame.esp_off(0x0cu));
            const bool h_pow2 = frame.push_edi_check_height_pow2(h_raw);
            if (!h_pow2) {
                outcome = Outcome::non_pow2_height_or_depth;
            } else if (!frame.check_depth_pow2()) {
                outcome = Outcome::non_pow2_height_or_depth;
            } else {
                const std::uint32_t lin_flag = memory.load8(arg_linear_flag_read, frame.esp_off(0x18u));
                if (frame.is_linear_flag_set(lin_flag)) {
                    frame.zero_eax_linear();
                    outcome = Outcome::linear_no_mips;
                } else {
                    const std::uint32_t fmt = memory.load16(arg_format_read, frame.esp_off(0x14u));
                    if (frame.is_dxt_format(fmt)) {
                        frame.prepare_dxt_max_dim();
                        outcome = Outcome::dxt_compressed_mips;
                    } else {
                        (void)memory.load32(arg_height_uncomp_read, frame.esp_off(0x10u));
                        frame.prepare_uncomp_max_dim();
                        outcome = Outcome::uncompressed_mips;
                    }
                    frame.call_floor_log2();
                }
            }
            frame.pop_edi();
        }

        const std::uint32_t max_mips = memory.load32(arg_max_mips_read, frame.esp_off(0x18u));
        const bool clamped = frame.clamp_to_max_and_finish(max_mips);
        if (clamped && (outcome == Outcome::dxt_compressed_mips || outcome == Outcome::uncompressed_mips)) {
            return Outcome::clamped_to_max_mips;
        }
        return outcome;
    }
};

} // namespace halo2::native_bitmap_mipmap_count
