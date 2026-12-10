#pragma once
// Native TU1.5 float-to-ARGB-alpha byte packer (134AD0).
// Multiplies float arg ([ESP+4]) by scale constant [0x46A148] (255.0f) via x87,
// spills the rounded integer to the stack, shifts left by 24 bits (0x18), and
// returns the packed alpha mask in EAX (cdecl RET 0).
#include <cstdint>

namespace halo2::native_float_to_argb_alpha {

inline constexpr std::uint32_t alpha_scale_global = 0x46a148u;
inline constexpr std::uint32_t stack_frame_bytes = 8u;
inline constexpr std::uint32_t alpha_shift_bits = 0x18u;

struct float_to_argb_alpha {
    enum class Access : unsigned {
        scale_global_read,
        local_scale_write,
        local_out_zero_write,
        alpha_arg_fld,
        local_scale_fld,
        local_int_fistp,
        local_shift_read,
        local_shift_write,
        local_ret_read,
    };

    enum class Outcome : unsigned {
        packed_alpha,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.sub_stack();
        const std::uint32_t scale_bits = memory.load32(scale_global_read, alpha_scale_global);
        memory.store32(local_scale_write, frame.esp_off(4u), scale_bits);
        memory.store32(local_out_zero_write, frame.esp_off(0u), 0u);
        const std::uint32_t arg_bits = memory.load32(alpha_arg_fld, frame.esp_off(0x0cu));
        frame.x87_push(arg_bits);
        const std::uint32_t sc_bits = memory.load32(local_scale_fld, frame.esp_off(4u));
        const std::uint32_t spilled = frame.x87_mul_spill(sc_bits);
        memory.store32(local_int_fistp, frame.esp_off(0u), spilled);
        const std::uint32_t raw_i = memory.load32(local_shift_read, frame.esp_off(0u));
        const std::uint32_t shifted = frame.shift_alpha(raw_i);
        memory.store32(local_shift_write, frame.esp_off(0u), shifted);
        (void)memory.load32(local_ret_read, frame.esp_off(0u));
        frame.finish();
        return Outcome::packed_alpha;
    }
};

} // namespace halo2::native_float_to_argb_alpha
