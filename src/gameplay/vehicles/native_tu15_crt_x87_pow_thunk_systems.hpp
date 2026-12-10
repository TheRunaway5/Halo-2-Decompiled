#pragma once
// Native TU1.5 CRT x87 pow thunk (37CDE8).
// Pure logic: reserves a 0x14-byte stack frame, swaps ST(0)/ST(1), spills the
// double-precision base ([ESP+0]) and exponent ([ESP+8]), loads the high dword
// of the exponent into EAX, dispatches to the core pow implementation (0x37CE0C),
// and cleans up the stack frame.
#include <cstddef>
#include <cstdint>

namespace halo2::native_crt_x87_pow_thunk {

inline constexpr std::uint32_t stack_frame_bytes = 0x14u;
inline constexpr std::uint32_t pow_core_target = 0x37ce0cu;

struct PowThunkFrame {
    std::uint64_t base_bits;
    std::uint32_t exp_lo;
    std::uint32_t exp_hi;
    std::uint32_t reserved10;
};
static_assert(offsetof(PowThunkFrame, base_bits) == 0x0u);
static_assert(offsetof(PowThunkFrame, exp_lo) == 0x8u);
static_assert(offsetof(PowThunkFrame, exp_hi) == 0xcu);

namespace crt_x87_pow_thunk {

enum class Access : unsigned {
    exp_hi_read,
};

enum class Outcome : unsigned {
    dispatched,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.reserve_and_swap_operands();
    frame.spill_base_and_pop();
    frame.spill_exponent_keep_top();
    (void)memory.load32(exp_hi_read, frame.esp_off(offsetof(PowThunkFrame, exp_hi)));
    frame.call_pow_core(pow_core_target);
    frame.finish();
    return Outcome::dispatched;
}

} // namespace crt_x87_pow_thunk
} // namespace halo2::native_crt_x87_pow_thunk
