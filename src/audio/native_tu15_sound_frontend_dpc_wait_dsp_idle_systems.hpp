#pragma once
// Pure native logic for DirectSound MCPX DSP idle fence wait (0x00388915).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_wait_dsp_idle {

inline constexpr std::uint32_t kFenceCounterAddr = 0x3911e4u;
inline constexpr std::uint32_t kFenceWritebackPtrAddr = 0x391380u;
inline constexpr std::uint32_t kFencePhysicalAddr = 0x391384u;
inline constexpr std::uint32_t kMmioFenceAddressReg = 0xfe801324u;
inline constexpr std::uint32_t kMmioFenceValueReg = 0xfe801334u;
inline constexpr std::uint32_t kStallImportAddr = 0x41b7b8u;
inline constexpr std::uint32_t kSetApuLockTarget = 0x38e574u;
inline constexpr std::uint32_t kMaxPollIterations = 0x64u;

struct McpxApuCore {
    std::uint8_t pad0[0x8];
    std::uint32_t hw_base_anchor;
};
static_assert(offsetof(McpxApuCore, hw_base_anchor) == 0x8u);

namespace sound_frontend_dpc_wait_dsp_idle {

enum class Access : unsigned {
    fence_seq_r,
    writeback_ptr_r,
    fence_seq_w,
    writeback_poison_w,
    fence_phys_r,
    mmio_addr_w,
    fence_seq_reload_r,
    mmio_val_w,
    stall_fn_r,
    writeback_poll_r,
    fence_target_r,
};

enum class Outcome : unsigned {
    completed_immediately,
    completed_after_poll,
    timed_out,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t seq = memory.load32(Access::fence_seq_r, kFenceCounterAddr);
    control.push_ebx_esi();
    const std::uint32_t writeback_ptr = memory.load32(Access::writeback_ptr_r, kFenceWritebackPtrAddr);
    const std::uint32_t next_seq = control.init_poll_and_inc(seq);
    memory.store32(Access::fence_seq_w, kFenceCounterAddr, next_seq);
    const std::uint32_t hw = control.setup_hw_and_invert(next_seq);
    memory.store32(Access::writeback_poison_w, writeback_ptr, ~next_seq);
    control.call_lock(0x388933u, 0x388937u, 0x38893cu, hw, 1u);
    const std::uint32_t phys = memory.load32(Access::fence_phys_r, kFencePhysicalAddr);
    memory.store32(Access::mmio_addr_w, kMmioFenceAddressReg, phys);
    const std::uint32_t val = memory.load32(Access::fence_seq_reload_r, kFenceCounterAddr);
    control.prepare_unlock_push(hw);
    memory.store32(Access::mmio_val_w, kMmioFenceValueReg, val);
    control.call_unlock(0x388954u, 0x388959u);

    bool polled = false;
    for (;;) {
        const std::uint32_t observed = memory.load32(Access::writeback_poll_r, writeback_ptr);
        const std::uint32_t expected = memory.load32(Access::fence_target_r, kFenceCounterAddr);
        if (control.equals32(observed, expected)) {
            control.finish();
            return polled ? Outcome::completed_after_poll : Outcome::completed_immediately;
        }
        if (control.dec_budget_is_zero()) {
            control.finish();
            return Outcome::timed_out;
        }
        control.push_stall_arg();
        const std::uint32_t stall_fn = memory.load32(Access::stall_fn_r, kStallImportAddr);
        control.call_stall(stall_fn);
        polled = true;
    }
}

} // namespace sound_frontend_dpc_wait_dsp_idle
} // namespace halo2::native_sound_frontend_dpc_wait_dsp_idle
