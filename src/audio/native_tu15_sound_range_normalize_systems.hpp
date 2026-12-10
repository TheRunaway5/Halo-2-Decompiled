#pragma once
// Native TU1.5 clamped scalar range normalizer (12DB00).
// Normalizes value ([ESP+12]) across [lo ([ESP+4]), hi ([ESP+8])] into [0, 1]
// in XMM0, with x87 epsilon guard (0x46A0EC) for degenerate intervals where
// result steps to 0.0 or 1.0 depending on (lo > value) == CL. Returns RET 12.
#include <cstdint>

namespace halo2::native_sound_range_normalize {

inline constexpr std::uint32_t epsilon_global = 0x46a0ecu;
inline constexpr std::uint32_t unit_one_global = 0x46a0d0u;
inline constexpr std::uint32_t lo_arg_offset = 0x04u;
inline constexpr std::uint32_t hi_arg_offset = 0x08u;
inline constexpr std::uint32_t val_arg_offset = 0x0cu;
inline constexpr std::uint32_t stack_cleanup_bytes = 12u;

struct sound_range_normalize {
    enum class Access : unsigned {
        lo_x87_read,
        hi_x87_read,
        epsilon_read,
        lo_sse_read,
        val_sse_read,
        hi_sse_read,
        unit_one_clamp_read,
        degen_lo_read,
        degen_val_read,
        unit_one_degen_read,
    };

    enum class Outcome : unsigned {
        clamped_zero,
        normalized_in_range,
        clamped_one,
        degenerate_zero,
        degenerate_one,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t lo_f = memory.load32(lo_x87_read, frame.arg_addr(lo_arg_offset));
        frame.push_x87_lo(lo_f);
        const std::uint32_t hi_f = memory.load32(hi_x87_read, frame.arg_addr(hi_arg_offset));
        frame.sub_abs_x87_hi(hi_f);
        const std::uint32_t eps_f = memory.load32(epsilon_read, frame.epsilon_addr());

        if (frame.is_degenerate_span(eps_f)) {
            const std::uint32_t d_lo = memory.load32(degen_lo_read, frame.arg_addr(lo_arg_offset));
            const std::uint32_t d_val = memory.load32(degen_val_read, frame.arg_addr(val_arg_offset));
            if (frame.degenerate_selects_zero(d_lo, d_val)) {
                frame.finish_zero();
                return Outcome::degenerate_zero;
            }
            (void)memory.load32(unit_one_degen_read, unit_one_global);
            frame.finish_degen_one();
            return Outcome::degenerate_one;
        }

        const std::uint32_t lo_bits = memory.load32(lo_sse_read, frame.arg_addr(lo_arg_offset));
        const std::uint32_t val_bits = memory.load32(val_sse_read, frame.arg_addr(val_arg_offset));
        const std::uint32_t hi_bits = memory.load32(hi_sse_read, frame.arg_addr(hi_arg_offset));
        if (frame.compute_t_below_zero(lo_bits, val_bits, hi_bits)) {
            frame.clamp_xmm0_from_xmm1();
            frame.finish_ret();
            return Outcome::clamped_zero;
        }

        const std::uint32_t one_bits = memory.load32(unit_one_clamp_read, unit_one_global);
        if (frame.t_at_or_below_one(one_bits)) {
            frame.finish_ret();
            return Outcome::normalized_in_range;
        }
        frame.clamp_xmm0_from_xmm1();
        frame.finish_ret();
        return Outcome::clamped_one;
    }
};

} // namespace halo2::native_sound_range_normalize
