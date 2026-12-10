#pragma once
// Native TU1.5 sound frontend voice completion guard & retire trigger (388B72).
// Pure logic: validates voice_id < 0x100, idle frontend state, inactive HW
// voice flag bit 0x800000, matching tail sub-voice ID, and linked active list
// node before invoking 38AFC1(queue_dpc=1).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_voice_complete {

inline constexpr std::uint32_t hw_voice_table_global = 0x391390u;
inline constexpr std::uint32_t max_voice_count = 0x100u;
inline constexpr std::uint32_t hw_voice_stride_shift = 7u;
inline constexpr std::uint32_t hw_voice_active_mask = 0x800000u;
inline constexpr std::uint32_t queue_dpc_arg = 1u;
inline constexpr std::uint32_t ret_pop_bytes = 4u;

struct FrontendCtx {
    std::uint8_t reserved[0x84];
    std::uint32_t busy_state;
    std::uint32_t voice_slots[256];
};
static_assert(offsetof(FrontendCtx, busy_state) == 0x84u);
static_assert(offsetof(FrontendCtx, voice_slots) == 0x88u);

struct HwVoiceDesc {
    std::uint32_t reserved;
    std::uint32_t status_flags;
};
static_assert(offsetof(HwVoiceDesc, status_flags) == 0x4u);

struct FrontendVoice {
    std::uint8_t reserved0[0xa];
    std::uint16_t subvoice_ids_minus1[1];
    std::uint8_t reserved1[0x40];
    std::uint32_t list_next;
    std::uint8_t reserved2[0x14];
    std::uint8_t subvoice_count;
};
static_assert(offsetof(FrontendVoice, subvoice_ids_minus1) == 0xau);
static_assert(offsetof(FrontendVoice, list_next) == 0x4cu);
static_assert(offsetof(FrontendVoice, subvoice_count) == 0x64u);

namespace sound_frontend_voice_complete {

enum class Access : unsigned {
    arg_voice_id_read,
    ctx_busy_read,
    hw_table_ptr_read,
    hw_status_flags_read,
    voice_slot_ptr_read,
    voice_subcount_read,
    voice_tail_id_read,
    voice_link_next_read,
};

enum class Outcome : unsigned {
    voice_id_out_of_range,
    ctx_busy,
    hw_voice_active,
    tail_id_mismatch,
    voice_unlinked,
    retire_dispatched,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t vid = memory.load32(arg_voice_id_read, frame.esp_off(4u));
    if (!frame.is_voice_in_range(vid, max_voice_count)) {
        frame.finish(ret_pop_bytes);
        return Outcome::voice_id_out_of_range;
    }
    const std::uint32_t busy = memory.load32(ctx_busy_read, frame.ecx_val() + offsetof(FrontendCtx, busy_state));
    if (!frame.is_zero(busy)) {
        frame.finish(ret_pop_bytes);
        return Outcome::ctx_busy;
    }
    frame.push_esi();
    const std::uint32_t hwtbl = memory.load32(hw_table_ptr_read, hw_voice_table_global);
    const std::uint32_t hwoff = frame.shift_hw_voice(vid, hw_voice_stride_shift);
    const std::uint32_t hwflags = memory.load32(hw_status_flags_read, hwtbl + hwoff + offsetof(HwVoiceDesc, status_flags));
    if (frame.test_hw_active_and_pop_esi(hwflags, hw_voice_active_mask)) {
        frame.finish(ret_pop_bytes);
        return Outcome::hw_voice_active;
    }
    const std::uint32_t voice = memory.load32(voice_slot_ptr_read, frame.ecx_val() + offsetof(FrontendCtx, voice_slots) + vid * 4u);
    const std::uint8_t subcnt = memory.load8(voice_subcount_read, voice + offsetof(FrontendVoice, subvoice_count));
    const std::uint16_t tail_id = memory.load16(voice_tail_id_read, voice + offsetof(FrontendVoice, subvoice_ids_minus1) + std::uint32_t(subcnt) * 2u);
    if (!frame.tail_id_matches(vid, tail_id)) {
        frame.finish(ret_pop_bytes);
        return Outcome::tail_id_mismatch;
    }
    const std::uint32_t link_addr = frame.compute_link_addr(voice + offsetof(FrontendVoice, list_next));
    const std::uint32_t next = memory.load32(voice_link_next_read, link_addr);
    if (frame.is_self_linked(next, link_addr)) {
        frame.finish(ret_pop_bytes);
        return Outcome::voice_unlinked;
    }
    frame.call_voice_retire(queue_dpc_arg);
    frame.finish(ret_pop_bytes);
    return Outcome::retire_dispatched;
}

} // namespace sound_frontend_voice_complete
} // namespace halo2::native_sound_frontend_voice_complete
