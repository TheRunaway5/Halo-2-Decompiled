#pragma once
// Pure native logic for DirectSound MCPX hardware voice deallocation (0x003888A8).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_free_hw_voices {

inline constexpr std::uint32_t kRaiseIrqlTarget = 0x383d70u;
inline constexpr std::uint32_t kLowerIrqlTarget = 0x383d92u;
inline constexpr std::uint32_t kFirst2dVoiceIndex = 0x40u;

struct McpxApuFreePool {
    std::uint8_t pad0[0x58];
    std::uint32_t free_2d_ptr;
    std::uint32_t free_3d_ptr;
    std::uint8_t pad1[0x24];
    std::uint32_t irql_guard_count;
    std::uint32_t voice_table[256];
};
static_assert(offsetof(McpxApuFreePool, free_2d_ptr) == 0x58u);
static_assert(offsetof(McpxApuFreePool, free_3d_ptr) == 0x5cu);
static_assert(offsetof(McpxApuFreePool, irql_guard_count) == 0x84u);
static_assert(offsetof(McpxApuFreePool, voice_table) == 0x88u);

namespace sound_sdk_free_hw_voices {

enum class Access : unsigned {
    guard_init_rmw_r,
    guard_init_rmw_w,
    arg_voice_r,
    apu_guard_inc_r,
    apu_guard_inc_w,
    voice_count_check_r,
    hw_idx_r,
    hw_idx_clear_rmw_r,
    hw_idx_clear_rmw_w,
    slot_clear_rmw_r,
    slot_clear_rmw_w,
    free_3d_ptr_r,
    free_2d_ptr_r,
    pool_inc_rmw_r,
    pool_inc_rmw_w,
    voice_count_loop_r,
    apu_guard_dec_r,
    apu_guard_dec_w,
};

enum class Outcome : unsigned {
    zero_voices,
    freed_voices,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t ebp = control.prolog_frame();
    const std::uint32_t g0 = memory.load32(Access::guard_init_rmw_r, ebp - 4u);
    memory.store32(Access::guard_init_rmw_w, ebp - 4u, control.clear32(g0));
    const std::uint32_t apu = control.enter_irql_guard(ebp - 8u);
    const std::uint32_t voice = memory.load32(Access::arg_voice_r, ebp + 8u);
    const std::uint32_t g1 = memory.load32(Access::apu_guard_inc_r, apu + std::uint32_t(offsetof(McpxApuFreePool, irql_guard_count)));
    memory.store32(Access::apu_guard_inc_w, apu + std::uint32_t(offsetof(McpxApuFreePool, irql_guard_count)), control.add1(g1));
    control.zero_edi();
    const std::uint32_t count = memory.load8(Access::voice_count_check_r, voice + 0x64u);
    Outcome outcome = Outcome::zero_voices;
    if (control.count_nonzero(count)) {
        outcome = Outcome::freed_voices;
        std::uint32_t i = 0u;
        for (;;) {
            const std::uint32_t idx_addr = control.hw_index_addr(voice, i);
            const std::uint32_t hw_idx = memory.load16(Access::hw_idx_r, idx_addr);
            const std::uint32_t old_idx = memory.load16(Access::hw_idx_clear_rmw_r, idx_addr);
            memory.store16(Access::hw_idx_clear_rmw_w, idx_addr, control.or_ffff(old_idx));
            const std::uint32_t slot_addr = apu + std::uint32_t(offsetof(McpxApuFreePool, voice_table)) + hw_idx * 4u;
            const std::uint32_t old_slot = memory.load32(Access::slot_clear_rmw_r, slot_addr);
            memory.store32(Access::slot_clear_rmw_w, slot_addr, control.clear32(old_slot));
            std::uint32_t ctr_ptr = 0u;
            if (control.is_3d_slot(hw_idx)) {
                ctr_ptr = memory.load32(Access::free_3d_ptr_r, apu + std::uint32_t(offsetof(McpxApuFreePool, free_3d_ptr)));
            } else {
                ctr_ptr = memory.load32(Access::free_2d_ptr_r, apu + std::uint32_t(offsetof(McpxApuFreePool, free_2d_ptr)));
            }
            const std::uint32_t cur_free = memory.load32(Access::pool_inc_rmw_r, ctr_ptr);
            memory.store32(Access::pool_inc_rmw_w, ctr_ptr, control.inc32(cur_free));
            const std::uint32_t limit = memory.load8(Access::voice_count_loop_r, voice + 0x64u);
            if (!control.step_loop(i, limit)) break;
        }
    }
    const std::uint32_t g2 = memory.load32(Access::apu_guard_dec_r, apu + std::uint32_t(offsetof(McpxApuFreePool, irql_guard_count)));
    memory.store32(Access::apu_guard_dec_w, apu + std::uint32_t(offsetof(McpxApuFreePool, irql_guard_count)), control.sub1(g2));
    control.leave_irql_and_finish(ebp - 8u);
    return outcome;
}

} // namespace sound_sdk_free_hw_voices
} // namespace halo2::native_sound_sdk_free_hw_voices
