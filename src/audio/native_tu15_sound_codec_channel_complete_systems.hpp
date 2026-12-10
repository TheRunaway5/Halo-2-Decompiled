#pragma once
// Native TU1.5 sound codec DMA channel buffer-complete handler (38F1F4).
// Advances a codec DMA channel's byte counter (+0x04) by the completed PRD
// entry length (prd_table[cur_index].length & 0xFFFF), either stops the channel
// (0x38F05C) when non-looping with <= 2 active buffers or re-arms the next
// descriptor (0x38EDF4), and invokes the optional channel callback (+0x10/+0x14).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_codec_channel_complete {

inline constexpr std::uint32_t advance_descriptor_target = 0x38edf4u;
inline constexpr std::uint32_t stop_channel_target = 0x38f05cu;
inline constexpr std::uint32_t prd_length_mask = 0xffffu;
inline constexpr std::uint8_t flag_oneshot_bit = 0x01u;
inline constexpr std::uint8_t stop_threshold_count = 0x02u;

struct CodecPrdEntryLayout {
    std::uint32_t physical_addr; // +0x00
    std::uint32_t length_flags;  // +0x04
};
static_assert(offsetof(CodecPrdEntryLayout, length_flags) == 0x04u);
static_assert(sizeof(CodecPrdEntryLayout) == 0x08u);

struct CodecChannelLayout {
    std::uint32_t hw_id;            // +0x00
    std::uint32_t bytes_completed;  // +0x04
    std::uint32_t pad_08;           // +0x08
    std::uint8_t flags;             // +0x0C
    std::byte pad_0d[3];
    std::uint32_t callback_fn;      // +0x10
    std::uint32_t callback_ctx;     // +0x14
    std::uint32_t prd_table;        // +0x18
    std::byte pad_1c[8];
    std::uint8_t active_count;      // +0x24
    std::uint8_t current_index;     // +0x25
};
static_assert(offsetof(CodecChannelLayout, bytes_completed) == 0x04u);
static_assert(offsetof(CodecChannelLayout, flags) == 0x0cu);
static_assert(offsetof(CodecChannelLayout, callback_fn) == 0x10u);
static_assert(offsetof(CodecChannelLayout, callback_ctx) == 0x14u);
static_assert(offsetof(CodecChannelLayout, prd_table) == 0x18u);
static_assert(offsetof(CodecChannelLayout, active_count) == 0x24u);
static_assert(offsetof(CodecChannelLayout, current_index) == 0x25u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_codec_channel_complete {
    enum class Access : unsigned {
        active_count_read,
        current_index_read,
        prd_table_read,
        prd_length_read,
        bytes_completed_read,
        bytes_completed_write,
        channel_flags_read,
        callback_fn_read,
        callback_ctx_read,
    };

    enum class Outcome : unsigned {
        inactive_channel,
        stopped_with_callback,
        stopped_no_callback,
        decremented_advanced,
        looping_with_callback,
        looping_no_callback,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t channel_ptr) {
        using enum Access;

        frame.prologue(channel_ptr);
        const std::uint32_t active_cnt = memory.load8(
            active_count_read, at(channel_ptr, offsetof(CodecChannelLayout, active_count)));
        if (!frame.has_active_buffers(active_cnt)) {
            frame.finish();
            return Outcome::inactive_channel;
        }

        const std::uint32_t cur_idx = memory.load8(
            current_index_read, at(channel_ptr, offsetof(CodecChannelLayout, current_index)));
        frame.push_edi();
        const std::uint32_t prd_tbl = memory.load32(
            prd_table_read, at(channel_ptr, offsetof(CodecChannelLayout, prd_table)));
        const std::uint32_t prd_idx = frame.zero_extend_index(cur_idx);
        const std::uint32_t prd_word = memory.load32(
            prd_length_read, prd_tbl + prd_idx * sizeof(CodecPrdEntryLayout) + offsetof(CodecPrdEntryLayout, length_flags));
        const std::uint32_t seg_len = frame.mask_prd_length(prd_word);

        const std::uint32_t old_bytes = memory.load32(
            bytes_completed_read, at(channel_ptr, offsetof(CodecChannelLayout, bytes_completed)));
        const std::uint32_t new_bytes = frame.add_completed_bytes(old_bytes, seg_len);
        memory.store32(
            bytes_completed_write, at(channel_ptr, offsetof(CodecChannelLayout, bytes_completed)), new_bytes);

        const std::uint32_t ch_flags = memory.load8(
            channel_flags_read, at(channel_ptr, offsetof(CodecChannelLayout, flags)));
        const bool oneshot = frame.test_oneshot_and_push_zero(ch_flags);

        bool stopped = false;
        bool decremented = false;
        if (oneshot && frame.count_at_stop_threshold(active_cnt)) {
            frame.call_stop_channel(channel_ptr);
            stopped = true;
        } else {
            if (oneshot) {
                frame.decrement_active_count();
                decremented = true;
            }
            frame.call_advance_descriptor(channel_ptr);
        }

        const std::uint32_t cb_fn = memory.load32(
            callback_fn_read, at(channel_ptr, offsetof(CodecChannelLayout, callback_fn)));
        const bool has_cb = frame.has_callback(cb_fn);
        if (has_cb) {
            const std::uint32_t cb_ctx = memory.load32(
                callback_ctx_read, at(channel_ptr, offsetof(CodecChannelLayout, callback_ctx)));
            frame.call_callback(cb_fn, cb_ctx);
        }

        frame.finish();
        if (stopped) {
            return has_cb ? Outcome::stopped_with_callback : Outcome::stopped_no_callback;
        }
        if (decremented) {
            return Outcome::decremented_advanced;
        }
        return has_cb ? Outcome::looping_with_callback : Outcome::looping_no_callback;
    }
};

} // namespace halo2::native_sound_codec_channel_complete
