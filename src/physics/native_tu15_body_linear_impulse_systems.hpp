#pragma once
// Native TU1.5 Havok body linear impulse accumulator (324E60).
// Accumulates a 4-lane linear impulse vector into motion+0x100 and marks the
// accumulator active by writing w = 1.0f at motion+0x10C.
#include "physics/runtime/native_tu15_packed_sse.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_body_linear_impulse {

inline constexpr std::uint32_t stack_align_mask = 0xfffffff0u;
inline constexpr std::uint32_t float_one_bits = 0x3f800000u;

struct HavokMotionLinearImpulseLayout {
    std::byte pad_00[0x100];
    float accumulated_impulse[4]; // +0x100..+0x10f (w overwritten with 1.0f at +0x10c)
};
static_assert(offsetof(HavokMotionLinearImpulseLayout, accumulated_impulse) == 0x100u);

inline constexpr std::uint32_t accumulated_w_offset =
    offsetof(HavokMotionLinearImpulseLayout, accumulated_impulse) + 0xcu;
static_assert(accumulated_w_offset == 0x10cu);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct body_linear_impulse {
    enum class Access : unsigned {
        impulse_ptr_arg,
        impulse_vector_read,
        accumulator_read,
        accumulator_write,
        accumulator_w_write,
    };

    enum class Outcome : unsigned {
        accumulated,
    };

    template<class Memory, class Frame>
    static Outcome apply(Memory &memory, Frame &frame, std::uint32_t motion_ptr) {
        using enum Access;
        namespace sse = halo2::native_packed_sse;

        frame.open_frame();
        const std::uint32_t impulse_ptr = memory.load32(impulse_ptr_arg, frame.impulse_arg_addr());
        const __m128 impulse = memory.load128(impulse_vector_read, impulse_ptr);
        const std::uint32_t accum_addr = at(motion_ptr, offsetof(HavokMotionLinearImpulseLayout, accumulated_impulse));
        const __m128 current = memory.load128(accumulator_read, accum_addr);
        const __m128 updated = sse::add(current, impulse);
        frame.publish_accum(updated);
        memory.store128(accumulator_write, accum_addr, updated);
        frame.align_stack();
        memory.store32(accumulator_w_write, at(motion_ptr, accumulated_w_offset), float_one_bits);
        frame.close_frame();
        return Outcome::accumulated;
    }
};

} // namespace halo2::native_body_linear_impulse
