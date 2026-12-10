#pragma once
// Pure native logic for DirectSound MCPX voice pause-state transition (0x0038B2DA).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_update_pause_state {

inline constexpr std::uint32_t kPauseBitsMask = 0x444u;
inline constexpr std::uint32_t kMmioFifoStatusAddr = 0xfe820010u;
inline constexpr std::uint32_t kMmioVoicePauseReg = 0xfe820140u;
inline constexpr std::uint32_t kRaiseIrqlTarget = 0x383d70u;
inline constexpr std::uint32_t kLowerIrqlTarget = 0x383d92u;
inline constexpr std::uint32_t kEnterDeferredPauseTarget = 0x388defu;
inline constexpr std::uint32_t kLeaveDeferredPauseTarget = 0x388e16u;
inline constexpr std::uint32_t kClearStatusBitsTarget = 0x38c5cau;
inline constexpr std::uint32_t kSetStatusBitsTarget = 0x38a99eu;

struct McpxVoicePauseLayout {
    std::uint8_t pad0[0x8];
    std::uint32_t apu_ptr;
    std::uint16_t hw_voice_indices[3];
    std::uint16_t status_word;
    std::uint8_t pad1[0x50];
    std::uint8_t hw_voice_count;
};
static_assert(offsetof(McpxVoicePauseLayout, apu_ptr) == 0x8u);
static_assert(offsetof(McpxVoicePauseLayout, hw_voice_indices) == 0xcu);
static_assert(offsetof(McpxVoicePauseLayout, status_word) == 0x12u);
static_assert(offsetof(McpxVoicePauseLayout, hw_voice_count) == 0x64u);

namespace sound_frontend_dpc_update_pause_state {

enum class Access : unsigned {
    hr_init_rmw_r,
    hr_init_rmw_w,
    guard_init_rmw_r,
    guard_init_rmw_w,
    status_initial_r,
    arg_mask_rmw_r,
    arg_mask_rmw_w,
    arg_cmp_r,
    arg_dpc_r,
    status_dpc_r,
    apu_ptr_r,
    hr_deferred_w,
    status_hw_r,
    arg_hw_r,
    status_active_r,
    voice_count_r,
    fifo_status_r,
    hw_voice_idx_r,
    mmio_pause_w,
    voice_count_loop_r,
    arg_apply_r,
    hr_ret_r,
};

enum class Outcome : unsigned {
    unchanged,
    updated_no_hw,
    updated_with_hw,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t ebp = control.prolog_frame();
    const std::uint32_t hr0 = memory.load32(Access::hr_init_rmw_r, ebp - 4u);
    memory.store32(Access::hr_init_rmw_w, ebp - 4u, control.clear32(hr0));
    const std::uint32_t g0 = memory.load32(Access::guard_init_rmw_r, ebp - 8u);
    memory.store32(Access::guard_init_rmw_w, ebp - 8u, control.clear32(g0));
    const std::uint32_t voice = control.enter_irql_guard(ebp - 0xcu);
    const std::uint32_t status_addr = control.init_status_addr(voice);
    const std::uint32_t cur_status = memory.load16(Access::status_initial_r, status_addr);
    control.set_pause_mask_ebx();
    const std::uint32_t raw_arg = memory.load32(Access::arg_mask_rmw_r, ebp + 8u);
    const std::uint32_t masked_arg = control.and32_ebx(raw_arg);
    memory.store32(Access::arg_mask_rmw_w, ebp + 8u, masked_arg);
    const std::uint32_t cur_masked = control.mask_eax_ebx(cur_status);
    const std::uint32_t cmp_arg = memory.load32(Access::arg_cmp_r, ebp + 8u);
    if (control.equals32(cur_masked, cmp_arg)) {
        control.leave_irql(ebp - 0xcu);
        (void)memory.load32(Access::hr_ret_r, ebp - 4u);
        control.finish();
        return Outcome::unchanged;
    }

    const std::uint32_t new_bits = memory.load32(Access::arg_dpc_r, ebp + 8u);
    control.clear_ecx();
    const std::uint32_t cur_lo = memory.load8(Access::status_dpc_r, status_addr);
    if (control.pause_bit40_changed(new_bits, cur_lo)) {
        const bool entering = control.test_eax_nonzero();
        const std::uint32_t apu = memory.load32(Access::apu_ptr_r, voice + std::uint32_t(offsetof(McpxVoicePauseLayout, apu_ptr)));
        control.push_voice(voice);
        if (entering) {
            const std::uint32_t hr = control.call_enter_deferred(apu);
            memory.store32(Access::hr_deferred_w, ebp - 4u, hr);
        } else {
            control.call_leave_deferred(apu);
        }
    }

    const std::uint32_t cur_w = memory.load16(Access::status_hw_r, status_addr);
    const std::uint32_t new_w = memory.load32(Access::arg_hw_r, ebp + 8u);
    bool wrote_hw = false;
    if (control.pause_aggregate_changed(cur_w, new_w)) {
        const std::uint32_t act = memory.load8(Access::status_active_r, status_addr);
        if (control.is_voice_active(act)) {
            const std::uint32_t vcount = memory.load8(Access::voice_count_r, voice + std::uint32_t(offsetof(McpxVoicePauseLayout, hw_voice_count)));
            const std::uint32_t hw_cmd_bit = control.compute_hw_pause_bit(new_w);
            for (;;) {
                const std::uint32_t fifo = memory.load32(Access::fifo_status_r, kMmioFifoStatusAddr);
                if (!control.fifo_below_count(fifo, vcount)) break;
            }
            if (control.has_hw_voices(vcount)) {
                wrote_hw = true;
                const std::uint32_t cmd_hi = control.prepare_hw_loop(hw_cmd_bit, voice);
                std::uint32_t idx = 0u;
                std::uint32_t ptr = voice + std::uint32_t(offsetof(McpxVoicePauseLayout, hw_voice_indices));
                for (;;) {
                    const std::uint32_t hw_idx = memory.load16(Access::hw_voice_idx_r, ptr);
                    const std::uint32_t word = control.or_hw_cmd(hw_idx, cmd_hi);
                    memory.store32(Access::mmio_pause_w, kMmioVoicePauseReg, word);
                    const std::uint32_t limit = memory.load8(Access::voice_count_loop_r, voice + std::uint32_t(offsetof(McpxVoicePauseLayout, hw_voice_count)));
                    if (!control.step_hw_loop(idx, ptr, limit)) break;
                }
            }
        }
    }

    control.call_clear_status_bits(status_addr);
    const std::uint32_t apply_bits = memory.load32(Access::arg_apply_r, ebp + 8u);
    control.call_set_status_bits(apply_bits);
    control.leave_irql(ebp - 0xcu);
    (void)memory.load32(Access::hr_ret_r, ebp - 4u);
    control.finish();
    return wrote_hw ? Outcome::updated_with_hw : Outcome::updated_no_hw;
}

} // namespace sound_frontend_dpc_update_pause_state
} // namespace halo2::native_sound_frontend_dpc_update_pause_state
