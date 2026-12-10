#pragma once
// Native TU1.5 sound startup silence buffer allocator (227EA0).
// Creates a 1000-byte 8-bit mono PCM DirectSound buffer via 3878BE, reserves
// a 4-byte-aligned 1000-byte block in the startup arena (zero-filled via REP
// STOSD honoring DF), attaches the PCM data via 386D2A, configures loop/mute/
// play state (385787/38574F/3857BF), and writes the buffer pointer to [arg].
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_startup_alloc_silence_buffer {

inline constexpr std::uint32_t kArenaBasePtrAddr = 0x51db00u;
inline constexpr std::uint32_t kArenaOffsetAddr = 0x51db04u;
inline constexpr std::uint32_t kArenaNameAddr = 0x51db08u;

inline constexpr std::uint32_t kStackFrameSize = 0x44u;
inline constexpr std::uint32_t kAlignPad = 0x3u;
inline constexpr std::uint32_t kAlignMask = 0xfffffffcu;
inline constexpr std::uint32_t kSilenceBytes = 0x3e8u;
inline constexpr std::uint32_t kSilenceDwords = 0xfau;
inline constexpr std::uint32_t kLogTag = 0x4u;
inline constexpr std::uint32_t kMuteVolume = 0xffffd8f0u; // -10000 mB
inline constexpr std::uint32_t kStackPopBytes = 4u;

inline constexpr std::uint32_t kCreateSoundBufTarget = 0x3878beu;
inline constexpr std::uint32_t kLogAllocTarget = 0x166a80u;
inline constexpr std::uint32_t kSetBufferDataTarget = 0x386d2au;
inline constexpr std::uint32_t kSetLoopRegionTarget = 0x385787u;
inline constexpr std::uint32_t kSetVolumeTarget = 0x38574fu;
inline constexpr std::uint32_t kPlayBufferTarget = 0x3857bfu;

struct PcmWaveFormat {
    std::uint16_t format_tag;
    std::uint16_t channels;
    std::uint32_t sample_rate;
    std::uint32_t avg_bytes_per_sec;
    std::uint16_t block_align;
    std::uint16_t bits_per_sample;
    std::uint16_t extra_size;
};
static_assert(offsetof(PcmWaveFormat, format_tag) == 0x0u);
static_assert(offsetof(PcmWaveFormat, channels) == 0x2u);
static_assert(offsetof(PcmWaveFormat, sample_rate) == 0x4u);
static_assert(offsetof(PcmWaveFormat, avg_bytes_per_sec) == 0x8u);
static_assert(offsetof(PcmWaveFormat, block_align) == 0xcu);
static_assert(offsetof(PcmWaveFormat, bits_per_sample) == 0xeu);
static_assert(offsetof(PcmWaveFormat, extra_size) == 0x10u);

struct sound_startup_alloc_silence_buffer {
    enum class Access : unsigned {
        zero_init_0_write,
        zero_init_1_write,
        zero_init_2_write,
        zero_init_3_write,
        zero_init_4_write,
        zero_init_5_write,
        zero_init_6_write,
        zero_init_7_write,
        zero_init_8_write,
        zero_init_9_write,
        desc_fmt_ptr_write,
        desc_mixbins_ptr_write,
        desc_tail_write,
        buf_out_zero_write,
        wav_tag_write,
        wav_channels_write,
        wav_rate_write,
        wav_bps_write,
        wav_align_write,
        wav_bits_write,
        wav_cbsize_write,
        desc_size_write,
        desc_flags_write,
        mixbins_cnt_write,
        mixbins_ptr_write,
        mb_id_write,
        mb_vol_write,
        arena_offset_read,
        arena_base_read,
        delta_slot_write,
        arena_offset_write,
        silence_zero_dword_write,
        buf_ptr_data_read,
        buf_ptr_loop_read,
        buf_ptr_vol_read,
        buf_ptr_play_read,
        buf_ptr_out_read,
        arg_out_ptr_read,
        out_buf_ptr_write,
    };

    enum class Outcome : unsigned {
        allocated_silence_buffer,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        abi.sub_frame_and_zero_eax(kStackFrameSize);
        memory.store32(Access::zero_init_0_write, abi.esp_val() + 0x18u, 0u);
        abi.zero_ecx();
        memory.store32(Access::zero_init_1_write, abi.esp_val() + 0x2cu, 0u);
        memory.store32(Access::zero_init_2_write, abi.esp_val() + 0x1cu, 0u);
        abi.push_ebx();
        memory.store32(Access::zero_init_3_write, abi.esp_val() + 0x24u, 0u);
        memory.store32(Access::zero_init_4_write, abi.esp_val() + 0x34u, 0u);
        abi.push_ebp();
        memory.store32(Access::zero_init_5_write, abi.esp_val() + 0x2cu, 0u);
        memory.store32(Access::zero_init_6_write, abi.esp_val() + 0x3cu, 0u);
        abi.push_esi();
        memory.store16(Access::zero_init_7_write, abi.esp_val() + 0x34u, 0u);
        memory.store32(Access::zero_init_8_write, abi.esp_val() + 0x44u, 0u);
        const std::uint32_t fmt_ptr = abi.prep_fmt_ptr_and_push_edi();
        memory.store32(Access::zero_init_9_write, abi.esp_val() + 0x4cu, 0u);
        memory.store32(Access::desc_fmt_ptr_write, abi.esp_val() + 0x48u, fmt_ptr);

        const std::uint32_t mb_desc_ptr = abi.prep_mixbins_and_regs();
        memory.store32(Access::desc_mixbins_ptr_write, abi.esp_val() + 0x4cu, mb_desc_ptr);
        memory.store32(Access::desc_tail_write, abi.esp_val() + 0x50u, 0u);
        const std::uint32_t mb_pair_ptr = abi.push_create_args(kSilenceBytes);
        memory.store32(Access::buf_out_zero_write, abi.esp_val() + 0x18u, 0u);
        memory.store16(Access::wav_tag_write, abi.esp_val() + 0x30u, 1u);
        memory.store16(Access::wav_channels_write, abi.esp_val() + 0x32u, 1u);
        memory.store32(Access::wav_rate_write, abi.esp_val() + 0x34u, kSilenceBytes);
        memory.store32(Access::wav_bps_write, abi.esp_val() + 0x38u, kSilenceBytes);
        memory.store16(Access::wav_align_write, abi.esp_val() + 0x3cu, 1u);
        memory.store16(Access::wav_bits_write, abi.esp_val() + 0x3eu, 8u);
        memory.store16(Access::wav_cbsize_write, abi.esp_val() + 0x40u, 0u);
        memory.store32(Access::desc_size_write, abi.esp_val() + 0x44u, 0x18u);
        memory.store32(Access::desc_flags_write, abi.esp_val() + 0x4cu, 0u);
        memory.store32(Access::mixbins_cnt_write, abi.esp_val() + 0x20u, 1u);
        memory.store32(Access::mixbins_ptr_write, abi.esp_val() + 0x24u, mb_pair_ptr);
        memory.store32(Access::mb_id_write, abi.esp_val() + 0x28u, 0xeu);
        memory.store32(Access::mb_vol_write, abi.esp_val() + 0x2cu, 0u);
        abi.call_create_sound_buf(kCreateSoundBufTarget);

        const std::uint32_t cur_off = memory.load32(Access::arena_offset_read, kArenaOffsetAddr);
        const std::uint32_t base = memory.load32(Access::arena_base_read, kArenaBasePtrAddr);
        const auto alloc = abi.compute_aligned_alloc(base, cur_off, kAlignPad, kAlignMask);
        memory.store32(Access::delta_slot_write, abi.esp_val() + 0x14u, alloc.delta);
        abi.prepare_log_call(kArenaNameAddr, kLogTag);
        memory.store32(Access::arena_offset_write, kArenaOffsetAddr, alloc.new_off);
        abi.call_log_alloc(kLogAllocTarget);

        abi.prepare_zero_fill(kSilenceBytes, kSilenceDwords, alloc.aligned_ptr);
        for (std::uint32_t i = 0u; i < kSilenceDwords; ++i) {
            memory.store32(Access::silence_zero_dword_write, abi.edi_val(), 0u);
            abi.step_zero_fill();
        }

        const std::uint32_t b0 = memory.load32(Access::buf_ptr_data_read, abi.esp_val() + 0x14u);
        abi.call_set_buffer_data(alloc.aligned_ptr, b0, kSetBufferDataTarget);
        const std::uint32_t b1 = memory.load32(Access::buf_ptr_loop_read, abi.esp_val() + 0x10u);
        abi.call_set_loop_region(b1, kSetLoopRegionTarget);
        const std::uint32_t b2 = memory.load32(Access::buf_ptr_vol_read, abi.esp_val() + 0x10u);
        abi.call_set_volume(kMuteVolume, b2, kSetVolumeTarget);
        const std::uint32_t b3 = memory.load32(Access::buf_ptr_play_read, abi.esp_val() + 0x10u);
        abi.call_play_buffer(b3, kPlayBufferTarget);

        const std::uint32_t b_out = memory.load32(Access::buf_ptr_out_read, abi.esp_val() + 0x10u);
        const std::uint32_t out_ptr = memory.load32(Access::arg_out_ptr_read, abi.esp_val() + 0x58u);
        abi.pop_edi_esi_ebp();
        memory.store32(Access::out_buf_ptr_write, out_ptr, b_out);
        abi.finish(kStackFrameSize, kStackPopBytes);
        return Outcome::allocated_silence_buffer;
    }
};

} // namespace halo2::native_sound_startup_alloc_silence_buffer
