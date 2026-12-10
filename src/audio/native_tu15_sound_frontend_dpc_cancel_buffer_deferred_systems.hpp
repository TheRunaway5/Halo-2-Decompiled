#pragma once
// Pure native logic for DirectSound MCPX buffer deferred command cancellation (0x0038CBE8).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_cancel_buffer_deferred {

inline constexpr std::uint32_t kUnlinkVoiceTarget = 0x389148u;

struct BufferVoiceCancelLayout {
    std::uint8_t pad0[0x8];
    std::uint32_t apu_ptr;
    std::uint8_t pad1[0x7c];
    std::uint8_t slots[6 * 0x20];
};
static_assert(offsetof(BufferVoiceCancelLayout, apu_ptr) == 0x8u);
static_assert(offsetof(BufferVoiceCancelLayout, slots) == 0x88u);

namespace sound_frontend_dpc_cancel_buffer_deferred {

enum class Access : unsigned {
    arg_slot_r,
    apu_ptr_r,
};

enum class Outcome : unsigned {
    canceled,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t voice = control.voice_ptr();
    const std::uint32_t slot_idx = memory.load32(Access::arg_slot_r, control.esp() + 4u);
    const std::uint32_t slot = control.compute_slot_addr(voice, slot_idx);
    (void)memory.load32(Access::apu_ptr_r, voice + std::uint32_t(offsetof(BufferVoiceCancelLayout, apu_ptr)));
    control.call_unlink(slot);
    control.finish();
    return Outcome::canceled;
}

} // namespace sound_frontend_dpc_cancel_buffer_deferred
} // namespace halo2::native_sound_frontend_dpc_cancel_buffer_deferred
