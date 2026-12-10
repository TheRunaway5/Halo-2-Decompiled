#pragma once
// Pure native logic for DirectSound MCPX buffer voice constructor (0x0038CC02).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_construct_buffer_voice {

inline constexpr std::uint32_t kBufferVoiceVtableAddr = 0x42132cu;
inline constexpr std::uint32_t kConstructBaseVoiceTarget = 0x38bf73u;
inline constexpr std::uint32_t kAddRefNullableTarget = 0x38524fu;
inline constexpr std::uint32_t kDeferredSlotCount = 6u;

struct DeferredSlotHeader {
    std::uint32_t flink;
    std::uint32_t blink;
    std::uint32_t flags;
    std::uint32_t owner_voice;
    std::uint32_t slot_index;
    std::uint32_t pad[3];
};
static_assert(offsetof(DeferredSlotHeader, flink) == 0x0u);
static_assert(offsetof(DeferredSlotHeader, blink) == 0x4u);
static_assert(offsetof(DeferredSlotHeader, flags) == 0x8u);
static_assert(offsetof(DeferredSlotHeader, owner_voice) == 0xcu);
static_assert(offsetof(DeferredSlotHeader, slot_index) == 0x10u);
static_assert(sizeof(DeferredSlotHeader) == 0x20u);

struct McpxBufferVoiceInit {
    std::uint32_t vtable;
    std::uint8_t pad0[0x7c];
    std::uint32_t buffer_settings_ptr;
    std::uint32_t pad1;
    DeferredSlotHeader slots[kDeferredSlotCount];
};
static_assert(offsetof(McpxBufferVoiceInit, vtable) == 0x0u);
static_assert(offsetof(McpxBufferVoiceInit, buffer_settings_ptr) == 0x80u);
static_assert(offsetof(McpxBufferVoiceInit, slots) == 0x88u);

namespace sound_frontend_dpc_construct_buffer_voice {

enum class Access : unsigned {
    arg_settings1_r,
    arg_apu_r,
    arg_settings2_r,
    vtable_w,
    buffer_settings_w,
    slot_index_w,
    slot_blink_w,
    slot_flink_w,
    slot_owner_w,
    slot0_flags_rmw_r,
    slot0_flags_rmw_w,
    slot1_flags_rmw_r,
    slot1_flags_rmw_w,
    slot2_flags_rmw_r,
    slot2_flags_rmw_w,
};

enum class Outcome : unsigned {
    constructed,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    control.push_esi();
    const std::uint32_t s1 = memory.load32(Access::arg_settings1_r, control.esp() + 0xcu);
    const std::uint32_t voice = control.push_and_capture_voice(s1);
    const std::uint32_t apu = memory.load32(Access::arg_apu_r, control.esp() + 0xcu);
    control.call_base_ctor(apu);
    const std::uint32_t s2 = memory.load32(Access::arg_settings2_r, control.esp() + 0xcu);
    control.push_settings(s2);
    memory.store32(Access::vtable_w, voice + std::uint32_t(offsetof(McpxBufferVoiceInit, vtable)), kBufferVoiceVtableAddr);
    const std::uint32_t settings = control.call_add_ref();
    memory.store32(Access::buffer_settings_w, voice + std::uint32_t(offsetof(McpxBufferVoiceInit, buffer_settings_ptr)), settings);

    std::uint32_t slot_addr = control.init_slot_loop(voice);
    std::uint32_t idx = 0u;
    for (;;) {
        memory.store32(Access::slot_index_w, slot_addr + std::uint32_t(offsetof(DeferredSlotHeader, slot_index)), idx);
        memory.store32(Access::slot_blink_w, slot_addr + std::uint32_t(offsetof(DeferredSlotHeader, blink)), slot_addr);
        memory.store32(Access::slot_flink_w, slot_addr + std::uint32_t(offsetof(DeferredSlotHeader, flink)), slot_addr);
        memory.store32(Access::slot_owner_w, slot_addr + std::uint32_t(offsetof(DeferredSlotHeader, owner_voice)), voice);
        if (!control.step_slot_loop(idx, slot_addr)) break;
    }

    const std::uint32_t f0 = memory.load32(Access::slot0_flags_rmw_r, voice + 0x90u);
    memory.store32(Access::slot0_flags_rmw_w, voice + 0x90u, control.or5(f0));
    const std::uint32_t f1 = memory.load32(Access::slot1_flags_rmw_r, voice + 0xb0u);
    memory.store32(Access::slot1_flags_rmw_w, voice + 0xb0u, control.or5(f1));
    const std::uint32_t f2 = memory.load32(Access::slot2_flags_rmw_r, voice + 0xd0u);
    memory.store32(Access::slot2_flags_rmw_w, voice + 0xd0u, control.or5(f2));

    control.finish(voice);
    return Outcome::constructed;
}

} // namespace sound_frontend_dpc_construct_buffer_voice
} // namespace halo2::native_sound_frontend_dpc_construct_buffer_voice
