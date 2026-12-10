#pragma once
// Pure native logic for DirectSound MCPX hardware voice stop (0x0038BFD8).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_stop_voice {

inline constexpr std::uint32_t kMmioFifoStatusAddr = 0xfe820010u;
inline constexpr std::uint32_t kMmioVoiceSelectReg = 0xfe8202f8u;
inline constexpr std::uint32_t kMmioVoiceCfgReg = 0xfe820304u;
inline constexpr std::uint32_t kMmioVoiceOffReg = 0xfe820128u;
inline constexpr std::uint32_t kCancelTimerImportAddr = 0x41b668u;
inline constexpr std::uint32_t kUpdatePauseTarget = 0x38b2dau;
inline constexpr std::uint32_t kRaiseIrqlTarget = 0x383d70u;
inline constexpr std::uint32_t kLowerIrqlTarget = 0x383d92u;
inline constexpr std::uint32_t kClearStatusBitsTarget = 0x38c5cau;
inline constexpr std::uint32_t kSetStatusBitsTarget = 0x38a99eu;
inline constexpr std::uint32_t kSubmixStopTarget = 0x38ceb2u;
inline constexpr std::uint32_t kReleaseVoiceResourcesTarget = 0x38beeeu;

struct McpxVoiceStopLayout {
    std::uint32_t vtable;
    std::uint32_t ref_count;
    std::uint32_t apu_ptr;
    std::uint16_t hw_voice_indices[3];
    std::uint16_t status_word;
    std::uint32_t hw_cfg_word;
    std::uint8_t pad0[0x4c];
    std::uint8_t hw_voice_count;
    std::uint8_t hw_mode;
    std::uint8_t pad1[0xa];
    std::uint32_t settings_ptr;
    std::uint32_t pad2;
    std::uint32_t dpc_timer_anchor;
};
static_assert(offsetof(McpxVoiceStopLayout, vtable) == 0x0u);
static_assert(offsetof(McpxVoiceStopLayout, apu_ptr) == 0x8u);
static_assert(offsetof(McpxVoiceStopLayout, hw_voice_indices) == 0xcu);
static_assert(offsetof(McpxVoiceStopLayout, status_word) == 0x12u);
static_assert(offsetof(McpxVoiceStopLayout, hw_cfg_word) == 0x14u);
static_assert(offsetof(McpxVoiceStopLayout, hw_voice_count) == 0x64u);
static_assert(offsetof(McpxVoiceStopLayout, hw_mode) == 0x65u);
static_assert(offsetof(McpxVoiceStopLayout, settings_ptr) == 0x70u);
static_assert(offsetof(McpxVoiceStopLayout, dpc_timer_anchor) == 0x78u);

namespace sound_frontend_dpc_stop_voice {

enum class Access : unsigned {
    status_pause_r,
    guard_zero_w,
    status_active_r,
    apu_inc_ptr_r,
    apu_guard_inc_r,
    apu_guard_inc_w,
    cfg_hi_rmw_r,
    cfg_hi_rmw_w,
    hw_mode_r,
    voice_count_r,
    fifo_status_r,
    hw_idx1_r,
    mmio_sel_w,
    hw_cfg_r,
    mmio_cfg_w,
    hw_idx2_r,
    mmio_off_w,
    voice_count_loop_r,
    apu_dec_ptr_r,
    apu_guard_dec_r,
    apu_guard_dec_w,
    cancel_timer_fn_r,
    arg_release1_r,
    vtable_stop_cb_r,
    stop_cb_fn_r,
    settings_ptr_r,
    submix_ptr_r,
    submix_voice_r,
    submix_settings_r,
    submix_flags_r,
    submix_head_r,
    submix_node_status_r,
    submix_node_next_r,
    status_inactive_r,
    vtable_inact_r,
    inact_fn_r,
    arg_release2_r,
};

enum class Outcome : unsigned {
    stopped_active,
    inactive_notified,
    inactive_skipped,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t ebp = control.prolog_frame();
    const std::uint32_t voice = control.voice_ptr();
    const std::uint32_t status_addr = control.status_addr();
    const std::uint32_t status0 = memory.load16(Access::status_pause_r, status_addr);
    control.prepare_clear_pause(status0);
    memory.store32(Access::guard_zero_w, ebp - 4u, 0u);
    control.call_update_pause();

    const std::uint32_t act = memory.load8(Access::status_active_r, status_addr);
    Outcome outcome = Outcome::inactive_skipped;
    if (control.is_voice_active(act)) {
        outcome = Outcome::stopped_active;
        control.call_raise_irql(ebp - 8u);
        const std::uint32_t apu1 = memory.load32(Access::apu_inc_ptr_r, voice + std::uint32_t(offsetof(McpxVoiceStopLayout, apu_ptr)));
        const std::uint32_t g1 = memory.load32(Access::apu_guard_inc_r, apu1 + 0x84u);
        memory.store32(Access::apu_guard_inc_w, apu1 + 0x84u, control.add1(g1));
        control.call_clear_status_bits(status_addr);
        const std::uint32_t cfg_hi = memory.load16(Access::cfg_hi_rmw_r, voice + 0x16u);
        memory.store16(Access::cfg_hi_rmw_w, voice + 0x16u, control.mask_cfg_hi(cfg_hi));
        const std::uint32_t mode = memory.load8(Access::hw_mode_r, voice + std::uint32_t(offsetof(McpxVoiceStopLayout, hw_mode)));
        if (control.below3_u8(mode)) {
            control.call_set_stopped_bit();
            const std::uint32_t vcount = memory.load8(Access::voice_count_r, voice + std::uint32_t(offsetof(McpxVoiceStopLayout, hw_voice_count)));
            const std::uint32_t needed = control.triple_count(vcount);
            for (;;) {
                const std::uint32_t fifo = memory.load32(Access::fifo_status_r, kMmioFifoStatusAddr);
                if (!control.fifo_below(fifo, needed)) break;
            }
            if (control.has_hw_voices(vcount)) {
                std::uint32_t ptr = control.init_hw_ptr(voice);
                std::uint32_t idx = 0u;
                for (;;) {
                    const bool is_first = control.idx_is_zero(idx);
                    const std::uint32_t h1 = memory.load16(Access::hw_idx1_r, ptr);
                    memory.store32(Access::mmio_sel_w, kMmioVoiceSelectReg, h1);
                    std::uint32_t cfg = memory.load32(Access::hw_cfg_r, voice + std::uint32_t(offsetof(McpxVoiceStopLayout, hw_cfg_word)));
                    if (!is_first) cfg = control.or_secondary_voice(cfg);
                    memory.store32(Access::mmio_cfg_w, kMmioVoiceCfgReg, cfg);
                    const std::uint32_t h2 = memory.load16(Access::hw_idx2_r, ptr);
                    memory.store32(Access::mmio_off_w, kMmioVoiceOffReg, h2);
                    const std::uint32_t limit = memory.load8(Access::voice_count_loop_r, voice + std::uint32_t(offsetof(McpxVoiceStopLayout, hw_voice_count)));
                    if (!control.step_hw_loop(idx, ptr, limit)) break;
                }
            }
        }
        const std::uint32_t apu2 = memory.load32(Access::apu_dec_ptr_r, voice + std::uint32_t(offsetof(McpxVoiceStopLayout, apu_ptr)));
        const std::uint32_t g2 = memory.load32(Access::apu_guard_dec_r, apu2 + 0x84u);
        memory.store32(Access::apu_guard_dec_w, apu2 + 0x84u, control.sub1(g2));
        control.push_timer_addr(voice + std::uint32_t(offsetof(McpxVoiceStopLayout, dpc_timer_anchor)));
        const std::uint32_t cancel_fn = memory.load32(Access::cancel_timer_fn_r, kCancelTimerImportAddr);
        control.call_cancel_timer(cancel_fn);

        const std::uint32_t rel1 = memory.load32(Access::arg_release1_r, ebp + 8u);
        if (control.equals_ebx(rel1)) {
            const std::uint32_t vtbl = memory.load32(Access::vtable_stop_cb_r, voice);
            control.push_four_zeros_and_this(voice);
            const std::uint32_t fn = memory.load32(Access::stop_cb_fn_r, vtbl + 0x1cu);
            control.call_stop_cb(fn);
        }

        const std::uint32_t settings = memory.load32(Access::settings_ptr_r, voice + std::uint32_t(offsetof(McpxVoiceStopLayout, settings_ptr)));
        const std::uint32_t submix = memory.load32(Access::submix_ptr_r, settings + 0xb0u);
        if (!control.equals_ebx(submix)) {
            const std::uint32_t sub_voice = memory.load32(Access::submix_voice_r, submix + 0x20u);
            if (!control.equals_ebx(sub_voice)) {
                const std::uint32_t sub_set = memory.load32(Access::submix_settings_r, sub_voice + 0x80u);
                const std::uint32_t sub_flags = memory.load32(Access::submix_flags_r, sub_set + 8u);
                if (!control.test_mask32(sub_flags, 0x82000u)) {
                    const std::uint32_t head = control.set_submix_head(sub_voice);
                    std::uint32_t cur = memory.load32(Access::submix_head_r, head);
                    for (;;) {
                        if (control.equals32(cur, head)) {
                            control.call_submix_stop();
                            break;
                        }
                        const std::uint32_t st = memory.load8(Access::submix_node_status_r, cur + 0xffffffb6u);
                        if (control.node_is_active(st)) break;
                        cur = memory.load32(Access::submix_node_next_r, cur);
                    }
                }
            }
        }
        control.call_lower_irql(ebp - 8u);
    } else {
        const std::uint32_t w = memory.load16(Access::status_inactive_r, status_addr);
        if (control.test_mask16(w, 0x8000u)) {
            outcome = Outcome::inactive_notified;
            const std::uint32_t vtbl = memory.load32(Access::vtable_inact_r, voice);
            control.push_zero_and_this(voice);
            const std::uint32_t fn = memory.load32(Access::inact_fn_r, vtbl + 0x20u);
            control.call_inactive_cb(fn);
        }
    }

    const std::uint32_t rel2 = memory.load32(Access::arg_release2_r, ebp + 8u);
    if (!control.equals_ebx(rel2)) {
        control.call_release_resources(voice);
    }
    control.finish();
    return outcome;
}

} // namespace sound_frontend_dpc_stop_voice
} // namespace halo2::native_sound_frontend_dpc_stop_voice
