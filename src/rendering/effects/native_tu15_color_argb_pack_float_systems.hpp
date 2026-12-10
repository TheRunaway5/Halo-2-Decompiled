#pragma once
// Native TU1.5 ARGB float-to-byte color packer (134A50).
// Pure logic: multiplies (alpha, r, g, b) by 255.0f on the x87 stack, converts
// each to integer via FISTP, masks/shifts into packed 0xAARRGGBB in EAX.
#include <cstdint>

namespace halo2::native_color_argb_pack_float {

inline constexpr std::uint32_t scale_255_global = 0x46a148u;
inline constexpr std::uint32_t stack_frame_bytes = 0x8u;

namespace color_argb_pack_float {

enum class Access : unsigned {
    scale_255_read,
    local_scale_write,
    local_accum_zero_write,
    arg_rgb_ptr_read,
    arg_alpha_read,
    rgb_r_read,
    rgb_g_read,
    rgb_b_read,
    local_scale_x87_read,
    spill_b_write,
    spill_b_mask_read,
    spill_b_mask_write,
    spill_b_load_read,
    spill_g_write,
    spill_g_mask_read,
    spill_g_mask_write,
    spill_g_shl_read,
    spill_g_shl_write,
    spill_g_or_read,
    spill_r_write,
    spill_r_mask_read,
    spill_r_mask_write,
    spill_r_shl_read,
    spill_r_shl_write,
    spill_r_or_read,
    spill_a_write,
    spill_a_shl_read,
    spill_a_shl_write,
    spill_a_or_read,
    local_result_write,
    local_result_read,
};

enum class Outcome : unsigned {
    packed,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.sub_esp();
    const std::uint32_t scale_bits = memory.load32(scale_255_read, scale_255_global);
    frame.set_xmm0(scale_bits);
    memory.store32(local_scale_write, frame.esp_off(0x4u), scale_bits);
    memory.store32(local_accum_zero_write, frame.esp_off(0x0u), 0u);

    const std::uint32_t rgb_ptr = memory.load32(arg_rgb_ptr_read, frame.esp_off(0x10u));
    const std::uint32_t alpha_bits = memory.load32(arg_alpha_read, frame.esp_off(0xcu));
    frame.x87_push(alpha_bits);
    const std::uint32_t r_bits = memory.load32(rgb_r_read, rgb_ptr + 0x0u);
    frame.x87_push(r_bits);
    const std::uint32_t g_bits = memory.load32(rgb_g_read, rgb_ptr + 0x4u);
    frame.x87_push(g_bits);
    const std::uint32_t b_bits = memory.load32(rgb_b_read, rgb_ptr + 0x8u);
    frame.x87_push(b_bits);
    const std::uint32_t s_bits = memory.load32(local_scale_x87_read, frame.esp_off(0x4u));
    frame.x87_push_and_scale_all(s_bits);

    // Blue channel (bits 0..7)
    memory.store32(spill_b_write, frame.esp_off(0x0u), frame.x87_integer_spill());
    const std::uint32_t b_raw = memory.load32(spill_b_mask_read, frame.esp_off(0x0u));
    memory.store32(spill_b_mask_write, frame.esp_off(0x0u), frame.mask_byte(b_raw));
    std::uint32_t acc = memory.load32(spill_b_load_read, frame.esp_off(0x0u));

    // Green channel (bits 8..15)
    memory.store32(spill_g_write, frame.esp_off(0x0u), frame.x87_integer_spill());
    const std::uint32_t g_raw = memory.load32(spill_g_mask_read, frame.esp_off(0x0u));
    memory.store32(spill_g_mask_write, frame.esp_off(0x0u), frame.mask_byte(g_raw));
    const std::uint32_t g_masked = memory.load32(spill_g_shl_read, frame.esp_off(0x0u));
    memory.store32(spill_g_shl_write, frame.esp_off(0x0u), frame.shl_bits(g_masked, 8u));
    const std::uint32_t g_shifted = memory.load32(spill_g_or_read, frame.esp_off(0x0u));
    acc = frame.or_accum(acc, g_shifted);

    // Red channel (bits 16..23)
    memory.store32(spill_r_write, frame.esp_off(0x0u), frame.x87_integer_spill());
    const std::uint32_t r_raw = memory.load32(spill_r_mask_read, frame.esp_off(0x0u));
    memory.store32(spill_r_mask_write, frame.esp_off(0x0u), frame.mask_byte(r_raw));
    const std::uint32_t r_masked = memory.load32(spill_r_shl_read, frame.esp_off(0x0u));
    memory.store32(spill_r_shl_write, frame.esp_off(0x0u), frame.shl_bits(r_masked, 16u));
    const std::uint32_t r_shifted = memory.load32(spill_r_or_read, frame.esp_off(0x0u));
    acc = frame.or_accum(acc, r_shifted);

    // Alpha channel (bits 24..31)
    memory.store32(spill_a_write, frame.esp_off(0x0u), frame.x87_integer_spill());
    const std::uint32_t a_raw = memory.load32(spill_a_shl_read, frame.esp_off(0x0u));
    memory.store32(spill_a_shl_write, frame.esp_off(0x0u), frame.shl_bits(a_raw, 24u));
    const std::uint32_t a_shifted = memory.load32(spill_a_or_read, frame.esp_off(0x0u));
    acc = frame.or_accum(acc, a_shifted);

    memory.store32(local_result_write, frame.esp_off(0x0u), acc);
    (void)memory.load32(local_result_read, frame.esp_off(0x0u));
    frame.finish();
    return Outcome::packed;
}

} // namespace color_argb_pack_float
} // namespace halo2::native_color_argb_pack_float
