#pragma once
// Pure native logic for DirectSound MCPX buffer notifier servicing (0x0038CAD7).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_service_buffer_notifier {

inline constexpr std::uint32_t kEndOfBufferNotifierIndex = 3u;
inline constexpr std::uint32_t kCheckNotifierTarget = 0x3894e7u;
inline constexpr std::uint32_t kStopVoiceTarget = 0x38bfd8u;

struct McpxBufferVoice {
    std::uint32_t vtable;
    std::uint8_t pad0[0x64];
    std::uint32_t notifier_entries_ptr;
    std::uint8_t pad1[0x14];
    std::uint32_t buffer_settings_ptr;
};
static_assert(offsetof(McpxBufferVoice, vtable) == 0x0u);
static_assert(offsetof(McpxBufferVoice, notifier_entries_ptr) == 0x68u);
static_assert(offsetof(McpxBufferVoice, buffer_settings_ptr) == 0x80u);

namespace sound_frontend_dpc_service_buffer_notifier {

enum class Access : unsigned {
    notifier_entries_r,
    notifier_reset_w,
    buffer_settings_r,
    loop_flag_r,
    voice_vtbl_r,
    restart_fn_r,
};

enum class Outcome : unsigned {
    not_signaled,
    stopped_one_shot,
    restarted_loop,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t voice = control.prolog();
    const std::uint32_t signaled = control.call_check_notifier(voice + std::uint32_t(offsetof(McpxBufferVoice, notifier_entries_ptr)));
    if (control.test_zero32(signaled)) {
        control.finish();
        return Outcome::not_signaled;
    }
    const std::uint32_t entries = memory.load32(Access::notifier_entries_r, voice + std::uint32_t(offsetof(McpxBufferVoice, notifier_entries_ptr)));
    control.prepare_stop_voice(voice);
    memory.store8(Access::notifier_reset_w, entries + 0x3fu, 0x80u);
    control.call_stop_voice();
    const std::uint32_t buf_settings = memory.load32(Access::buffer_settings_r, voice + std::uint32_t(offsetof(McpxBufferVoice, buffer_settings_ptr)));
    const std::uint32_t flags = memory.load8(Access::loop_flag_r, buf_settings + 0xau);
    if (control.test_mask8(flags, 4u)) {
        control.finish();
        return Outcome::stopped_one_shot;
    }
    const std::uint32_t vtbl = memory.load32(Access::voice_vtbl_r, voice);
    control.push_restart_args(voice);
    const std::uint32_t fn = memory.load32(Access::restart_fn_r, vtbl + 0x1cu);
    control.call_restart(fn);
    control.finish();
    return Outcome::restarted_loop;
}

} // namespace sound_frontend_dpc_service_buffer_notifier
} // namespace halo2::native_sound_frontend_dpc_service_buffer_notifier
