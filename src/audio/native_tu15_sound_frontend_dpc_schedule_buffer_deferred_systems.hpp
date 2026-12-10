#pragma once
// Pure native logic for DirectSound MCPX buffer deferred command scheduling (0x0038CBB9).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_schedule_buffer_deferred {

inline constexpr std::uint32_t kScheduleVoiceUpdateTarget = 0x389325u;

struct BufferDeferredSlot {
    std::uint32_t flink;
    std::uint32_t blink;
    std::uint32_t flags;
    std::uint32_t voice_ptr;
    std::uint32_t slot_index;
    std::uint32_t timestamp;
    std::uint32_t param0;
    std::uint32_t param1;
};
static_assert(offsetof(BufferDeferredSlot, timestamp) == 0x14u);
static_assert(offsetof(BufferDeferredSlot, param0) == 0x18u);
static_assert(offsetof(BufferDeferredSlot, param1) == 0x1cu);
static_assert(sizeof(BufferDeferredSlot) == 0x20u);

struct BufferVoiceSlots {
    std::uint8_t pad0[0x8];
    std::uint32_t apu_ptr;
    std::uint8_t pad1[0x7c];
    BufferDeferredSlot slots[6];
};
static_assert(offsetof(BufferVoiceSlots, apu_ptr) == 0x8u);
static_assert(offsetof(BufferVoiceSlots, slots) == 0x88u);

namespace sound_frontend_dpc_schedule_buffer_deferred {

enum class Access : unsigned {
    arg_slot_r,
    arg_param0_r,
    slot_param0_w,
    arg_param1_r,
    slot_param1_w,
    arg_time_r,
    slot_time_w,
    apu_ptr_r,
};

enum class Outcome : unsigned {
    scheduled,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t esp = control.esp();
    const std::uint32_t voice = control.voice_ptr();
    const std::uint32_t slot_idx = memory.load32(Access::arg_slot_r, esp + 4u);
    const std::uint32_t param0 = memory.load32(Access::arg_param0_r, esp + 8u);
    const std::uint32_t slot = control.compute_slot_addr(voice, slot_idx);
    memory.store32(Access::slot_param0_w, slot + std::uint32_t(offsetof(BufferDeferredSlot, param0)), param0);
    const std::uint32_t param1 = memory.load32(Access::arg_param1_r, esp + 0xcu);
    memory.store32(Access::slot_param1_w, slot + std::uint32_t(offsetof(BufferDeferredSlot, param1)), param1);
    const std::uint32_t timestamp = memory.load32(Access::arg_time_r, esp + 0x10u);
    memory.store32(Access::slot_time_w, slot + std::uint32_t(offsetof(BufferDeferredSlot, timestamp)), timestamp);
    (void)memory.load32(Access::apu_ptr_r, voice + std::uint32_t(offsetof(BufferVoiceSlots, apu_ptr)));
    control.call_schedule(slot);
    control.finish();
    return Outcome::scheduled;
}

} // namespace sound_frontend_dpc_schedule_buffer_deferred
} // namespace halo2::native_sound_frontend_dpc_schedule_buffer_deferred
