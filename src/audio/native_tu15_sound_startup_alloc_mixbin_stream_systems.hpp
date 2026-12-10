#pragma once
// Native TU1.5 sound startup mixbin stream allocator (2275A0).
// Allocates a slot in SoundHwState::mixbins (max 64), creates and starts a
// primary DirectSound buffer (38759E/38574F/3866C4/3857BF), and optionally
// creates a secondary 3D buffer with 5 mixbin routes and max-distance cone
// settings (386700/386724), rolling back the slot count on secondary failure.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_startup_alloc_mixbin_stream {

inline constexpr std::uint32_t kSoundHwStatePtrAddr = 0x52d674u;
inline constexpr std::uint32_t kStackFrameSize = 0x80u;
inline constexpr std::uint16_t kMaxMixbinSlots = 0x40u;
inline constexpr std::uint32_t kMixbinSlotStride = 0x3cu;
inline constexpr std::uint32_t kArgMixbinIdOff = 0x94u;
inline constexpr std::uint32_t kSavedSlotIdxEarlyOff = 0x8u;
inline constexpr std::uint32_t kSavedSlotIdxLateOff = 0x14u;
inline constexpr std::uint32_t kSavedPlayBitEarlyOff = 0xbu;
inline constexpr std::uint32_t kSavedPlayBitLateOff = 0x13u;
inline constexpr std::uint32_t kDescStructSize = 0x18u;
inline constexpr std::uint32_t kPrimaryFlags = 0x100000u;
inline constexpr std::uint32_t kMaxFloatBits = 0x7f7fffffu;
inline constexpr std::uint32_t kStackPopBytes = 4u;

inline constexpr std::uint32_t kCreateBufferTarget = 0x38759eu;
inline constexpr std::uint32_t kSetVolumeTarget = 0x38574fu;
inline constexpr std::uint32_t kSetMixbinsTarget = 0x3866c4u;
inline constexpr std::uint32_t kPlayBufferTarget = 0x3857bfu;
inline constexpr std::uint32_t kSetMinDistTarget = 0x386700u;
inline constexpr std::uint32_t kSetMaxDistTarget = 0x386724u;

struct MixbinSlot {
    std::uint32_t mixbin_id;
    std::byte pad0[0x30];
    std::uint32_t secondary_buf;
    std::uint32_t primary_buf;
};
static_assert(offsetof(MixbinSlot, mixbin_id) == 0x0u);
static_assert(offsetof(MixbinSlot, secondary_buf) == 0x34u);
static_assert(offsetof(MixbinSlot, primary_buf) == 0x38u);
static_assert(sizeof(MixbinSlot) == kMixbinSlotStride);

struct SoundHwState {
    std::byte pad0[0x6];
    std::int16_t mixbin_count;
    std::byte pad1[0x1a10];
    MixbinSlot mixbins[kMaxMixbinSlots];
    std::byte pad2[0x198];
    std::uint32_t dsound_ptr;
};
static_assert(offsetof(SoundHwState, mixbin_count) == 0x6u);
static_assert(offsetof(SoundHwState, mixbins) == 0x1a18u);
static_assert(offsetof(SoundHwState, dsound_ptr) == 0x2ab0u);

struct sound_startup_alloc_mixbin_stream {
    enum class Access : unsigned {
        hw_state_ptr_read,
        mixbin_count_read,
        saved_slot_idx_write,
        saved_play_bit_write,
        mixbin_count_inc_write,
        pri_desc_0_write,
        pri_desc_4_write,
        pri_desc_8_write,
        dsound_ptr_pri_read,
        arg_mixbin_id_pri_read,
        pri_desc_c_write,
        pri_desc_10_write,
        pri_desc_14_write,
        pri_desc_size_write,
        pri_desc_flags_write,
        pri_desc_mixbin_write,
        pri_buf_vol_read,
        pri_buf_mix_read,
        pri_mb_0_id_write,
        pri_mb_0_vol_write,
        pri_mb_1_id_write,
        pri_mb_1_vol_write,
        pri_mb_2_id_write,
        pri_mb_2_vol_write,
        pri_mb_3_id_write,
        pri_mb_3_vol_write,
        pri_mb_4_id_write,
        pri_mb_4_vol_write,
        pri_mb_5_id_write,
        pri_mb_5_vol_write,
        pri_mb_ptr_write,
        pri_mb_cnt_write,
        pri_buf_play_read,
        saved_play_bit_read,
        arg_mixbin_id_sec_read,
        sec_desc_0_write,
        sec_desc_4_write,
        sec_desc_8_write,
        sec_desc_c_write,
        sec_desc_10_write,
        sec_desc_14_write,
        hw_state_sec_read,
        dsound_ptr_sec_read,
        sec_desc_flags_write,
        sec_desc_size_write,
        sec_desc_mixbin_write,
        sec_buf_mix_read,
        sec_mb_0_id_write,
        sec_mb_0_vol_write,
        sec_mb_1_id_write,
        sec_mb_1_vol_write,
        sec_mb_2_id_write,
        sec_mb_2_vol_write,
        sec_mb_3_id_write,
        sec_mb_3_vol_write,
        sec_mb_4_id_write,
        sec_mb_4_vol_write,
        sec_mb_ptr_write,
        sec_mb_cnt_write,
        sec_buf_mindist_read,
        arg_mixbin_id_store_read,
        slot_mixbin_id_write,
        sec_buf_maxdist_read,
        sec_buf_play_read,
        return_slot_sec_read,
        hw_state_rollback_read,
        mixbin_count_dec_read,
        mixbin_count_dec_write,
        slot_sec_clear_write,
        return_slot_pri_read,
    };

    enum class Outcome : unsigned {
        slots_full,
        primary_only,
        secondary_failed,
        secondary_unplayed,
        secondary_played,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        abi.sub_frame(kStackFrameSize);
        const std::uint32_t hw = memory.load32(Access::hw_state_ptr_read, kSoundHwStatePtrAddr);
        abi.push_esi_and_clear();
        const std::uint16_t slot_idx = memory.load16(Access::mixbin_count_read, hw + offsetof(SoundHwState, mixbin_count));
        const bool has_room = abi.check_slot_capacity(slot_idx, kMaxMixbinSlots);
        memory.store32(Access::saved_slot_idx_write, abi.esp_val() + kSavedSlotIdxEarlyOff, slot_idx);
        if (!has_room) {
            abi.finish_full(kStackFrameSize, kStackPopBytes);
            return Outcome::slots_full;
        }
        const std::uint8_t play_bit = abi.push_ebx_and_extract_play_bit();
        memory.store8(Access::saved_play_bit_write, abi.esp_val() + kSavedPlayBitEarlyOff, play_bit);
        const std::uint32_t byte_off = abi.compute_slot_offset(slot_idx, kMixbinSlotStride);
        memory.store16(Access::mixbin_count_inc_write, hw + offsetof(SoundHwState, mixbin_count), std::uint16_t(slot_idx + 1u));

        abi.clear_eax();
        memory.store32(Access::pri_desc_0_write, abi.esp_val() + 0x18u, 0u);
        memory.store32(Access::pri_desc_4_write, abi.esp_val() + 0x1cu, 0u);
        abi.push_ebp_edi();
        memory.store32(Access::pri_desc_8_write, abi.esp_val() + 0x28u, 0u);

        const std::uint32_t slot_ptr = abi.set_slot_ptr(hw, byte_off, offsetof(SoundHwState, mixbins));
        const std::uint32_t ds = memory.load32(Access::dsound_ptr_pri_read, hw + offsetof(SoundHwState, dsound_ptr));
        const std::uint32_t mixbin_id = memory.load32(Access::arg_mixbin_id_pri_read, abi.esp_val() + kArgMixbinIdOff);
        memory.store32(Access::pri_desc_c_write, abi.esp_val() + 0x2cu, 0u);
        memory.store32(Access::pri_desc_10_write, abi.esp_val() + 0x30u, 0u);
        abi.zero_ebp_and_push0_pri();
        memory.store32(Access::pri_desc_14_write, abi.esp_val() + 0x38u, 0u);
        const std::uint32_t pri_slot_ptr = abi.push_create_pri_args(slot_ptr, offsetof(MixbinSlot, primary_buf), ds);
        memory.store32(Access::pri_desc_size_write, abi.esp_val() + 0x30u, kDescStructSize);
        memory.store32(Access::pri_desc_flags_write, abi.esp_val() + 0x34u, kPrimaryFlags);
        memory.store32(Access::pri_desc_mixbin_write, abi.esp_val() + 0x44u, mixbin_id);
        if (abi.call_create_primary(kCreateBufferTarget)) {
            const std::uint32_t pbuf0 = memory.load32(Access::pri_buf_vol_read, pri_slot_ptr);
            abi.call_set_volume_zero(pbuf0, kSetVolumeTarget);
            const std::uint32_t pbuf1 = memory.load32(Access::pri_buf_mix_read, pri_slot_ptr);
            const std::uint32_t mb_arr = abi.push_pri_mixbins_args(pbuf1);
            memory.store32(Access::pri_mb_0_id_write, abi.esp_val() + 0x68u, 0u);
            memory.store32(Access::pri_mb_0_vol_write, abi.esp_val() + 0x6cu, 0u);
            memory.store32(Access::pri_mb_1_id_write, abi.esp_val() + 0x70u, 1u);
            memory.store32(Access::pri_mb_1_vol_write, abi.esp_val() + 0x74u, 0u);
            memory.store32(Access::pri_mb_2_id_write, abi.esp_val() + 0x78u, 2u);
            memory.store32(Access::pri_mb_2_vol_write, abi.esp_val() + 0x7cu, 0u);
            memory.store32(Access::pri_mb_3_id_write, abi.esp_val() + 0x80u, 3u);
            memory.store32(Access::pri_mb_3_vol_write, abi.esp_val() + 0x84u, 0u);
            memory.store32(Access::pri_mb_4_id_write, abi.esp_val() + 0x88u, 4u);
            memory.store32(Access::pri_mb_4_vol_write, abi.esp_val() + 0x8cu, 0u);
            memory.store32(Access::pri_mb_5_id_write, abi.esp_val() + 0x90u, 5u);
            memory.store32(Access::pri_mb_5_vol_write, abi.esp_val() + 0x94u, 0u);
            memory.store32(Access::pri_mb_ptr_write, abi.esp_val() + 0x24u, mb_arr);
            memory.store32(Access::pri_mb_cnt_write, abi.esp_val() + 0x20u, 6u);
            abi.call_set_pri_mixbins(kSetMixbinsTarget);
            const std::uint32_t pbuf2 = memory.load32(Access::pri_buf_play_read, pri_slot_ptr);
            abi.call_play_primary(pbuf2, kPlayBufferTarget);
        }

        if (!abi.wants_secondary()) {
            memory.store32(Access::slot_sec_clear_write, slot_ptr + offsetof(MixbinSlot, secondary_buf), 0u);
            const std::uint16_t ret_idx = memory.load16(Access::return_slot_pri_read, abi.esp_val() + kSavedSlotIdxLateOff);
            abi.finish_normal_alt(ret_idx, kStackFrameSize, kStackPopBytes);
            return Outcome::primary_only;
        }

        const std::uint8_t sec_play_bit = memory.load8(Access::saved_play_bit_read, abi.esp_val() + kSavedPlayBitLateOff);
        const std::uint32_t sec_mixbin_id = memory.load32(Access::arg_mixbin_id_sec_read, abi.esp_val() + kArgMixbinIdOff);
        abi.prep_sec_neg_cl(sec_play_bit);
        memory.store32(Access::sec_desc_0_write, abi.esp_val() + 0x48u, 0u);
        memory.store32(Access::sec_desc_4_write, abi.esp_val() + 0x4cu, 0u);
        memory.store32(Access::sec_desc_8_write, abi.esp_val() + 0x50u, 0u);
        memory.store32(Access::sec_desc_c_write, abi.esp_val() + 0x54u, 0u);
        memory.store32(Access::sec_desc_10_write, abi.esp_val() + 0x58u, 0u);
        const std::uint32_t sec_flags = abi.push0_and_compute_sec_flags();
        memory.store32(Access::sec_desc_14_write, abi.esp_val() + 0x60u, 0u);
        const std::uint32_t hw2 = memory.load32(Access::hw_state_sec_read, kSoundHwStatePtrAddr);
        const std::uint32_t ds2 = memory.load32(Access::dsound_ptr_sec_read, hw2 + offsetof(SoundHwState, dsound_ptr));
        memory.store32(Access::sec_desc_flags_write, abi.esp_val() + 0x50u, sec_flags);
        const std::uint32_t sec_slot_ptr = abi.push_create_sec_args(slot_ptr, offsetof(MixbinSlot, secondary_buf), ds2);
        memory.store32(Access::sec_desc_size_write, abi.esp_val() + 0x58u, kDescStructSize);
        memory.store32(Access::sec_desc_mixbin_write, abi.esp_val() + 0x6cu, sec_mixbin_id);
        if (!abi.call_create_secondary(kCreateBufferTarget)) {
            const std::uint32_t hw_rb = memory.load32(Access::hw_state_rollback_read, kSoundHwStatePtrAddr);
            abi.rollback_pop_and_neg1();
            const std::uint16_t cur_cnt = memory.load16(Access::mixbin_count_dec_read, hw_rb + offsetof(SoundHwState, mixbin_count));
            const std::uint16_t dec_cnt = abi.dec16(cur_cnt);
            memory.store16(Access::mixbin_count_dec_write, hw_rb + offsetof(SoundHwState, mixbin_count), dec_cnt);
            abi.finish_rollback(kStackFrameSize, kStackPopBytes);
            return Outcome::secondary_failed;
        }

        const std::uint32_t sbuf0 = memory.load32(Access::sec_buf_mix_read, sec_slot_ptr);
        const std::uint32_t smb_arr = abi.push_sec_mixbins_args(sbuf0);
        memory.store32(Access::sec_mb_0_id_write, abi.esp_val() + 0x28u, 6u);
        memory.store32(Access::sec_mb_0_vol_write, abi.esp_val() + 0x2cu, 0u);
        memory.store32(Access::sec_mb_1_id_write, abi.esp_val() + 0x30u, 8u);
        memory.store32(Access::sec_mb_1_vol_write, abi.esp_val() + 0x34u, 0u);
        memory.store32(Access::sec_mb_2_id_write, abi.esp_val() + 0x38u, 7u);
        memory.store32(Access::sec_mb_2_vol_write, abi.esp_val() + 0x3cu, 0u);
        memory.store32(Access::sec_mb_3_id_write, abi.esp_val() + 0x40u, 9u);
        memory.store32(Access::sec_mb_3_vol_write, abi.esp_val() + 0x44u, 0u);
        memory.store32(Access::sec_mb_4_id_write, abi.esp_val() + 0x48u, 10u);
        memory.store32(Access::sec_mb_4_vol_write, abi.esp_val() + 0x4cu, 0u);
        memory.store32(Access::sec_mb_ptr_write, abi.esp_val() + 0x24u, smb_arr);
        memory.store32(Access::sec_mb_cnt_write, abi.esp_val() + 0x20u, 5u);
        abi.call_set_sec_mixbins(kSetMixbinsTarget);

        const std::uint32_t sbuf1 = memory.load32(Access::sec_buf_mindist_read, sec_slot_ptr);
        const std::uint32_t id_store = memory.load32(Access::arg_mixbin_id_store_read, abi.esp_val() + kArgMixbinIdOff);
        abi.push_min_dist_args(sbuf1, kMaxFloatBits);
        memory.store32(Access::slot_mixbin_id_write, slot_ptr + offsetof(MixbinSlot, mixbin_id), id_store);
        abi.call_set_min_dist(kSetMinDistTarget);

        const std::uint32_t sbuf2 = memory.load32(Access::sec_buf_maxdist_read, sec_slot_ptr);
        abi.call_set_max_dist(sbuf2, kMaxFloatBits, kSetMaxDistTarget);

        if (!abi.wants_secondary_play(sec_play_bit)) {
            const std::uint16_t ret_idx = memory.load16(Access::return_slot_pri_read, abi.esp_val() + kSavedSlotIdxLateOff);
            abi.finish_normal_alt(ret_idx, kStackFrameSize, kStackPopBytes);
            return Outcome::secondary_unplayed;
        }
        const std::uint32_t sbuf3 = memory.load32(Access::sec_buf_play_read, sec_slot_ptr);
        abi.call_play_secondary(sbuf3, kPlayBufferTarget);
        const std::uint16_t ret_idx = memory.load16(Access::return_slot_sec_read, abi.esp_val() + kSavedSlotIdxLateOff);
        abi.finish_normal_sec(ret_idx, kStackFrameSize, kStackPopBytes);
        return Outcome::secondary_played;
    }
};

} // namespace halo2::native_sound_startup_alloc_mixbin_stream
