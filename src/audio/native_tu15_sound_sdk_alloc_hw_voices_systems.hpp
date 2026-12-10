#pragma once
// Pure native logic for DirectSound MCPX hardware voice allocation (0x00388817).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_alloc_hw_voices {

inline constexpr std::uint32_t kRaiseIrqlTarget = 0x383d70u;
inline constexpr std::uint32_t kLowerIrqlTarget = 0x383d92u;
inline constexpr std::uint32_t kDserrNoVoices = 0x88780032u;
inline constexpr std::uint32_t kFirst2dVoiceIndex = 0x40u;

struct McpxApuVoicePool {
    std::uint8_t pad0[0x58];
    std::uint32_t free_2d_ptr;
    std::uint32_t free_3d_ptr;
    std::uint8_t pad1[0x24];
    std::uint32_t irql_guard_count;
    std::uint32_t voice_table[256];
};
static_assert(offsetof(McpxApuVoicePool, free_2d_ptr) == 0x58u);
static_assert(offsetof(McpxApuVoicePool, free_3d_ptr) == 0x5cu);
static_assert(offsetof(McpxApuVoicePool, irql_guard_count) == 0x84u);
static_assert(offsetof(McpxApuVoicePool, voice_table) == 0x88u);

struct VoiceAllocTarget {
    std::uint8_t pad0[0xc];
    std::uint16_t hw_indices[3];
    std::uint8_t pad1[0x52];
    std::uint8_t requested_voices;
    std::uint8_t pad2[0xb];
    std::uint32_t settings_ptr;
};
static_assert(offsetof(VoiceAllocTarget, hw_indices) == 0xcu);
static_assert(offsetof(VoiceAllocTarget, requested_voices) == 0x64u);
static_assert(offsetof(VoiceAllocTarget, settings_ptr) == 0x70u);

namespace sound_sdk_alloc_hw_voices {

enum class Access : unsigned {
    guard_init_w,
    apu_guard_inc_r,
    apu_guard_inc_w,
    arg_voice_r,
    settings_ptr_r,
    settings_flags_r,
    free_3d_ptr_r,
    free_2d_ptr_r,
    req_count_r,
    pool_free_r,
    pool_free_w,
    req_count_zero_r,
    slot_owner_r,
    voice_hw_idx_w,
    slot_owner_w,
    req_count_loop_r,
    apu_guard_dec_r,
    apu_guard_dec_w,
};

enum class Outcome : unsigned {
    out_of_voices,
    allocated_3d_voices,
    allocated_2d_voices,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t ebp = control.prolog_frame();
    const std::uint32_t apu = control.apu_ptr();
    memory.store32(Access::guard_init_w, ebp - 4u, 0u);
    control.call_raise_irql(ebp - 8u);
    const std::uint32_t g1 = memory.load32(Access::apu_guard_inc_r, apu + std::uint32_t(offsetof(McpxApuVoicePool, irql_guard_count)));
    memory.store32(Access::apu_guard_inc_w, apu + std::uint32_t(offsetof(McpxApuVoicePool, irql_guard_count)), control.add1(g1));

    const std::uint32_t voice = memory.load32(Access::arg_voice_r, ebp + 8u);
    const std::uint32_t settings = memory.load32(Access::settings_ptr_r, voice + std::uint32_t(offsetof(VoiceAllocTarget, settings_ptr)));
    const std::uint32_t sflags = memory.load32(Access::settings_flags_r, settings + 8u);
    std::uint32_t counter_ptr = 0u;
    bool is_3d = false;
    if (!control.test_mask32(sflags, 0x200010u)) {
        is_3d = true;
        counter_ptr = memory.load32(Access::free_3d_ptr_r, apu + std::uint32_t(offsetof(McpxApuVoicePool, free_3d_ptr)));
    } else {
        counter_ptr = memory.load32(Access::free_2d_ptr_r, apu + std::uint32_t(offsetof(McpxApuVoicePool, free_2d_ptr)));
        control.set_2d_start_index();
    }

    const std::uint32_t req = memory.load8(Access::req_count_r, voice + std::uint32_t(offsetof(VoiceAllocTarget, requested_voices)));
    const std::uint32_t avail = memory.load32(Access::pool_free_r, counter_ptr);
    Outcome outcome = Outcome::out_of_voices;
    if (control.has_enough_voices(req, avail)) {
        memory.store32(Access::pool_free_w, counter_ptr, control.sub32(avail, req));
        control.zero_dl();
        const std::uint32_t req_check = memory.load8(Access::req_count_zero_r, voice + std::uint32_t(offsetof(VoiceAllocTarget, requested_voices)));
        std::uint32_t slot = control.init_scan_slot();
        if (control.req_nonzero(req_check)) {
            std::uint32_t assigned = 0u;
            for (;;) {
                const std::uint32_t slot_addr = control.slot_entry_addr(apu, slot);
                const std::uint32_t existing = memory.load32(Access::slot_owner_r, slot_addr);
                if (control.equals_zero32(existing)) {
                    const std::uint32_t dst_idx = control.capture_assigned_index(assigned);
                    memory.store16(Access::voice_hw_idx_w, voice + std::uint32_t(offsetof(VoiceAllocTarget, hw_indices)) + dst_idx * 2u, slot & 0xffffu);
                    memory.store32(Access::slot_owner_w, slot_addr, voice);
                    assigned = control.inc_assigned_dl();
                }
                slot = control.inc_slot();
                const std::uint32_t limit = memory.load8(Access::req_count_loop_r, voice + std::uint32_t(offsetof(VoiceAllocTarget, requested_voices)));
                if (!control.below_limit_u8(assigned, limit)) break;
            }
        }
        control.set_ok_result();
        outcome = is_3d ? Outcome::allocated_3d_voices : Outcome::allocated_2d_voices;
    } else {
        control.set_no_voices_result();
    }

    const std::uint32_t g2 = memory.load32(Access::apu_guard_dec_r, apu + std::uint32_t(offsetof(McpxApuVoicePool, irql_guard_count)));
    memory.store32(Access::apu_guard_dec_w, apu + std::uint32_t(offsetof(McpxApuVoicePool, irql_guard_count)), control.sub1(g2));
    control.call_lower_irql_and_finish(ebp - 8u);
    return outcome;
}

} // namespace sound_sdk_alloc_hw_voices
} // namespace halo2::native_sound_sdk_alloc_hw_voices
