#pragma once
// Pure native domain logic for blending or halving an effect event packed RGB color (178920).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_blend_event_color_channel {

inline constexpr std::uint32_t kFrameSize = 0x18u;
inline constexpr std::uint32_t kHalfFloatAddr = 0x46a0ccu;
inline constexpr std::uint32_t kUnpackRgbTarget = 0x1346c0u;
inline constexpr std::uint32_t kPackRgbTarget = 0x1349e0u;

struct EventDatum {
    std::uint8_t pad_00[0x50u];
    std::uint32_t packed_color;
};
static_assert(offsetof(EventDatum, packed_color) == 0x50u);

struct FloatRgb {
    std::uint32_t r;
    std::uint32_t g;
    std::uint32_t b;
};
static_assert(sizeof(FloatRgb) == 0xcu);

namespace effect_particle_frame_blend_event_color_channel {

enum class Access : unsigned {
    mode_arg_r,
    half_const_r,
    m0_r_r,
    m0_r_w,
    m0_g_r,
    m0_g_w,
    m0_b_r,
    m0_b_w,
    m0_out_color_w,
    m1_a_r_r,
    m1_b_r_r,
    m1_a_r_w,
    m1_a_g_r,
    m1_b_g_r,
    m1_a_g_w,
    m1_a_b_r,
    m1_b_b_r,
    m1_a_b_w,
    m1_out_color_w,
    m1_copy_color_w,
};

enum class Outcome : unsigned {
    mode0_skip,
    mode0_scale_half,
    mode1_direct_copy,
    mode1_multiply,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint8_t mode = memory.load8(Access::mode_arg_r, adapter.mode_arg_addr());
    adapter.alloc_frame();
    if (adapter.is_mode_zero(mode)) {
        if (!adapter.has_color_flag()) {
            adapter.finish_mode0();
            return Outcome::mode0_skip;
        }
        adapter.call_unpack_secondary();
        const std::uint32_t half = memory.load32(Access::half_const_r, kHalfFloatAddr);
        adapter.sse_set_half(half);
        const std::uint32_t sp = adapter.current_esp();
        const std::uint32_t r0 = memory.load32(Access::m0_r_r, sp + 0x0u);
        memory.store32(Access::m0_r_w, sp + 0x0u, adapter.sse_mul_half(r0));
        const std::uint32_t g0 = memory.load32(Access::m0_g_r, sp + 0x4u);
        memory.store32(Access::m0_g_w, sp + 0x4u, adapter.sse_mul_half(g0));
        const std::uint32_t b0 = memory.load32(Access::m0_b_r, sp + 0x8u);
        const std::uint32_t b_scaled = adapter.sse_mul_half_and_push_buf(b0);
        memory.store32(Access::m0_b_w, adapter.current_esp() + 0xcu, b_scaled);
        const std::uint32_t packed = adapter.call_pack_m0();
        memory.store32(Access::m0_out_color_w, adapter.event_ptr() + offsetof(EventDatum, packed_color), packed);
        adapter.finish_mode0();
        return Outcome::mode0_scale_half;
    }

    if (!adapter.has_color_flag()) {
        memory.store32(Access::m1_copy_color_w, adapter.event_ptr() + offsetof(EventDatum, packed_color), adapter.default_color());
        adapter.finish_mode1_copy();
        return Outcome::mode1_direct_copy;
    }

    adapter.call_unpack_pair();
    const std::uint32_t sp = adapter.current_esp();
    const std::uint32_t ar = memory.load32(Access::m1_a_r_r, sp + 0x0u);
    const std::uint32_t br = memory.load32(Access::m1_b_r_r, sp + 0xcu);
    memory.store32(Access::m1_a_r_w, sp + 0x0u, adapter.sse_mul_pair(ar, br));
    const std::uint32_t ag = memory.load32(Access::m1_a_g_r, sp + 0x4u);
    const std::uint32_t bg = memory.load32(Access::m1_b_g_r, sp + 0x10u);
    memory.store32(Access::m1_a_g_w, sp + 0x4u, adapter.sse_mul_pair(ag, bg));
    const std::uint32_t ab = memory.load32(Access::m1_a_b_r, sp + 0x8u);
    const std::uint32_t bb = memory.load32(Access::m1_b_b_r, sp + 0x14u);
    const std::uint32_t b_prod = adapter.sse_mul_pair_and_push_buf(ab, bb);
    memory.store32(Access::m1_a_b_w, adapter.current_esp() + 0xcu, b_prod);
    const std::uint32_t packed = adapter.call_pack_m1();
    memory.store32(Access::m1_out_color_w, adapter.event_ptr() + offsetof(EventDatum, packed_color), packed);
    adapter.finish_mode1_mul();
    return Outcome::mode1_multiply;
}

} // namespace effect_particle_frame_blend_event_color_channel
} // namespace halo2::native_effect_particle_frame_blend_event_color_channel
