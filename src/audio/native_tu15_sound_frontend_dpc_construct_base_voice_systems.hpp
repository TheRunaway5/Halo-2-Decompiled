#pragma once
// Pure native logic for DirectSound MCPX base voice constructor (0x0038BF73).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_construct_base_voice {

inline constexpr std::uint32_t kBaseVoiceVtableAddr = 0x421304u;
inline constexpr std::uint32_t kAddRefNullableTarget = 0x38524fu;

struct McpxBaseVoice {
    std::uint32_t vtable;
    std::uint32_t ref_count;
    std::uint32_t apu_ptr;
    std::uint16_t hw_voice_indices[3];
    std::uint8_t pad0[0x32];
    std::uint32_t list_44_flink;
    std::uint32_t list_44_blink;
    std::uint32_t list_4c_flink;
    std::uint32_t list_4c_blink;
    std::uint32_t list_54_flink;
    std::uint32_t list_54_blink;
    std::uint32_t list_5c_flink;
    std::uint32_t list_5c_blink;
    std::uint8_t pad1;
    std::uint8_t voice_priority;
    std::uint8_t pad2[2];
    std::uint32_t notifier_entries;
    std::uint32_t notifier_count;
    std::uint32_t settings_ptr;
};
static_assert(offsetof(McpxBaseVoice, vtable) == 0x0u);
static_assert(offsetof(McpxBaseVoice, ref_count) == 0x4u);
static_assert(offsetof(McpxBaseVoice, apu_ptr) == 0x8u);
static_assert(offsetof(McpxBaseVoice, hw_voice_indices) == 0xcu);
static_assert(offsetof(McpxBaseVoice, list_44_flink) == 0x44u);
static_assert(offsetof(McpxBaseVoice, list_4c_flink) == 0x4cu);
static_assert(offsetof(McpxBaseVoice, list_54_flink) == 0x54u);
static_assert(offsetof(McpxBaseVoice, list_5c_flink) == 0x5cu);
static_assert(offsetof(McpxBaseVoice, voice_priority) == 0x65u);
static_assert(offsetof(McpxBaseVoice, notifier_entries) == 0x68u);
static_assert(offsetof(McpxBaseVoice, notifier_count) == 0x6cu);
static_assert(offsetof(McpxBaseVoice, settings_ptr) == 0x70u);

namespace sound_frontend_dpc_construct_base_voice {

enum class Access : unsigned {
    arg_apu_r,
    ref_count_w,
    vtable_w,
    notif_entries_rmw_r,
    notif_entries_rmw_w,
    notif_count_rmw_r,
    notif_count_rmw_w,
    arg_settings_r,
    apu_ptr_w,
    settings_ptr_w,
    list4c_blink_w,
    list4c_flink_w,
    list54_blink_w,
    list54_flink_w,
    list5c_blink_w,
    list5c_flink_w,
    list44_blink_w,
    list44_flink_w,
    priority_w,
};

enum class Outcome : unsigned {
    constructed,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t voice = control.prolog();
    const std::uint32_t apu_arg = memory.load32(Access::arg_apu_r, control.esp() + 0xcu);
    control.push_arg(0x38bf77u, apu_arg);
    memory.store32(Access::ref_count_w, voice + std::uint32_t(offsetof(McpxBaseVoice, ref_count)), 1u);
    memory.store32(Access::vtable_w, voice + std::uint32_t(offsetof(McpxBaseVoice, vtable)), kBaseVoiceVtableAddr);
    const std::uint32_t n1 = memory.load32(Access::notif_entries_rmw_r, voice + std::uint32_t(offsetof(McpxBaseVoice, notifier_entries)));
    memory.store32(Access::notif_entries_rmw_w, voice + std::uint32_t(offsetof(McpxBaseVoice, notifier_entries)), control.clear32(n1));
    const std::uint32_t n2 = memory.load32(Access::notif_count_rmw_r, voice + std::uint32_t(offsetof(McpxBaseVoice, notifier_count)));
    memory.store32(Access::notif_count_rmw_w, voice + std::uint32_t(offsetof(McpxBaseVoice, notifier_count)), control.clear32(n2));

    const std::uint32_t apu = control.call_add_ref(0x38bf90u, 0x38bf95u);
    const std::uint32_t settings_arg = memory.load32(Access::arg_settings_r, control.esp() + 0x10u);
    control.push_arg(0x38bf95u, settings_arg);
    memory.store32(Access::apu_ptr_w, voice + std::uint32_t(offsetof(McpxBaseVoice, apu_ptr)), apu);
    const std::uint32_t settings = control.call_add_ref(0x38bf9cu, 0x38bfa1u);
    memory.store32(Access::settings_ptr_w, voice + std::uint32_t(offsetof(McpxBaseVoice, settings_ptr)), settings);

    const std::uint32_t l4c = control.set_eax(voice + 0x4cu);
    memory.store32(Access::list4c_blink_w, voice + 0x50u, l4c);
    memory.store32(Access::list4c_flink_w, l4c, l4c);
    const std::uint32_t l54 = control.set_eax(voice + 0x54u);
    memory.store32(Access::list54_blink_w, voice + 0x58u, l54);
    memory.store32(Access::list54_flink_w, l54, l54);
    const std::uint32_t l5c = control.set_eax(voice + 0x5cu);
    memory.store32(Access::list5c_blink_w, voice + 0x60u, l5c);
    memory.store32(Access::list5c_flink_w, l5c, l5c);
    const std::uint32_t l44 = control.set_eax(voice + 0x44u);
    memory.store32(Access::list44_blink_w, voice + 0x48u, l44);
    memory.store32(Access::list44_flink_w, l44, l44);

    memory.store8(Access::priority_w, voice + std::uint32_t(offsetof(McpxBaseVoice, voice_priority)), 0xffu);
    control.fill_invalid_voice_indices(voice + std::uint32_t(offsetof(McpxBaseVoice, hw_voice_indices)));
    control.finish(voice);
    return Outcome::constructed;
}

} // namespace sound_frontend_dpc_construct_base_voice
} // namespace halo2::native_sound_frontend_dpc_construct_base_voice
