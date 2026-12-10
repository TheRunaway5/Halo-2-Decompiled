#pragma once
// Pure native logic for DirectSound MCPX DPC synchronized work loop (0x003890F0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_run_dpc_work {

inline constexpr std::uint32_t kSyncExecImportAddr = 0x41b7f4u;
inline constexpr std::uint32_t kSyncCallbackAddr = 0x3889f1u;
inline constexpr std::uint32_t kInterruptObjectAddr = 0x3912d8u;
inline constexpr std::uint32_t kServiceVoiceListsTarget = 0x388978u;

struct McpxDpcState {
    std::uint8_t pad0[0x4c0];
    std::uint32_t pending_events;
};
static_assert(offsetof(McpxDpcState, pending_events) == 0x4c0u);

namespace sound_frontend_dpc_run_dpc_work {

enum class Access : unsigned {
    sync_fn_r,
    pending_continue_r,
    pending_voice_r,
    pending_clear_rmw_r,
    pending_clear_rmw_w,
};

enum class Outcome : unsigned {
    no_work,
    cleared_without_voices,
    serviced_voices,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    control.push_regs();
    const std::uint32_t sync_fn = memory.load32(Access::sync_fn_r, kSyncExecImportAddr);
    const std::uint32_t apu = control.setup_loop_regs();
    bool any_work = false;
    bool did_voices = false;
    for (;;) {
        control.call_sync(sync_fn, apu);
        const std::uint32_t flag1 = memory.load8(Access::pending_continue_r, apu + std::uint32_t(offsetof(McpxDpcState, pending_events)));
        if (control.test_mask8(flag1, 1u)) break;
        any_work = true;
        const std::uint32_t flag40 = memory.load8(Access::pending_voice_r, apu + std::uint32_t(offsetof(McpxDpcState, pending_events)));
        if (!control.test_mask8(flag40, 0x40u)) {
            did_voices = true;
            control.call_service_voices(apu);
        }
        const std::uint32_t cur = memory.load32(Access::pending_clear_rmw_r, apu + std::uint32_t(offsetof(McpxDpcState, pending_events)));
        memory.store32(Access::pending_clear_rmw_w, apu + std::uint32_t(offsetof(McpxDpcState, pending_events)), control.clear32(cur));
    }
    control.finish();
    if (!any_work) return Outcome::no_work;
    return did_voices ? Outcome::serviced_voices : Outcome::cleared_without_voices;
}

} // namespace sound_frontend_dpc_run_dpc_work
} // namespace halo2::native_sound_frontend_dpc_run_dpc_work
