#pragma once
// Native TU1.5 looping sound combined speaker gains publication (2216D0).
// Validates looping-sound datum ([ESP+4]) in datum array [0x50EBE8] (index <
// count, non-zero matching salt, and [entry+8] == ([entry+4] | 0x6000)). When
// valid, resolves tag_datum ([ESP+8]) via [0x4F0414], iterates 4 speaker gains
// at entry+0xC4..0xD3 converting each through run_220200 and run_127cf0 +
// entry+0x14 into out_packet+0x28..0x37, sets bit 0x10 on out_packet->flags,
// and returns AL=1 (else AL=0). Returns RET 16.
#include <cstddef>
#include <cstdint>

namespace halo2::native_loop_combined_publication {

inline constexpr std::uint32_t looping_sounds_array_global = 0x50ebe8u;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t db_convert_target = 0x220200u;
inline constexpr std::uint32_t gain_combine_target = 0x127cf0u;

inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t ready_state_mask = 0x6000u;
inline constexpr std::uint32_t speaker_channel_count = 4u;
inline constexpr std::uint32_t published_flag_bit = 0x10u;
inline constexpr std::uint32_t stack_cleanup_bytes = 16u;

struct DatumArrayHeaderLayout {
    std::byte pad_00[0x24u];
    std::uint32_t datum_size; // +0x24
    std::byte pad_28[0x10u];
    std::uint32_t count;      // +0x38
    std::byte pad_3c[0x08u];
    std::uint32_t data;       // +0x44
};
static_assert(offsetof(DatumArrayHeaderLayout, datum_size) == 0x24u);
static_assert(offsetof(DatumArrayHeaderLayout, count) == 0x38u);
static_assert(offsetof(DatumArrayHeaderLayout, data) == 0x44u);

struct TagInstanceEntryLayout {
    std::byte pad_00[0x08u];
    std::uint32_t definition_ptr; // +0x08
    std::uint32_t pad_0c;
};
static_assert(offsetof(TagInstanceEntryLayout, definition_ptr) == 0x08u);
static_assert(sizeof(TagInstanceEntryLayout) == 0x10u);

struct LoopingSoundEntryLayout {
    std::uint16_t salt;           // +0x00
    std::uint16_t pad_02;
    std::uint32_t active_mask;    // +0x04
    std::uint32_t ready_mask;     // +0x08
    std::uint32_t pad_0c;
    std::uint32_t combine_param;  // +0x10
    float base_offset_gain;       // +0x14
    std::byte pad_18[0xacu];
    float speaker_gains[4];       // +0xC4..+0xD3
};
static_assert(offsetof(LoopingSoundEntryLayout, active_mask) == 0x04u);
static_assert(offsetof(LoopingSoundEntryLayout, ready_mask) == 0x08u);
static_assert(offsetof(LoopingSoundEntryLayout, combine_param) == 0x10u);
static_assert(offsetof(LoopingSoundEntryLayout, base_offset_gain) == 0x14u);
static_assert(offsetof(LoopingSoundEntryLayout, speaker_gains) == 0xc4u);

struct OutputPacketLayout {
    std::uint32_t flags;          // +0x00
    std::byte pad_04[0x24u];
    float speaker_gains[4];       // +0x28..+0x37
};
static_assert(offsetof(OutputPacketLayout, speaker_gains) == 0x28u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct loop_combined_publication {
    enum class Access : unsigned {
        datum_arg_read,
        array_ptr_read,
        array_count_read,
        datum_size_read,
        array_data_read,
        entry_salt_read,
        entry_active_mask_read,
        entry_ready_mask_read,
        tag_arg_read,
        tag_instances_read,
        out_packet_arg_read,
        tag_def_read,
        local_loop_init_write,
        speaker_gain_read,
        combine_param_read,
        local_combined_write,
        base_offset_read,
        local_combined_sse_read,
        local_offset_write,
        local_offset_sse_read,
        local_loop_read,
        out_gain_write,
        local_loop_write,
        out_packet_flag_arg_read,
        out_flags_read,
        out_flags_write,
    };

    enum class Outcome : unsigned {
        invalid_datum_arg,
        index_out_of_range,
        salt_zero_or_mismatch,
        ready_mask_mismatch,
        published_gains,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.prologue_begin();
        const std::uint32_t datum = memory.load32(datum_arg_read, frame.esp_off(0x0cu));
        frame.zero_al();
        if (frame.eq32(datum, invalid_datum)) {
            frame.finish_after_esi();
            return Outcome::invalid_datum_arg;
        }

        const std::uint32_t arr = memory.load32(array_ptr_read, looping_sounds_array_global);
        frame.copy_ecx_and_push_edi(datum);
        const std::uint32_t cnt = memory.load32(array_count_read, at(arr, offsetof(DatumArrayHeaderLayout, count)));
        const std::uint32_t idx = frame.mask_index(datum);
        if (!frame.signed_lt(idx, cnt)) {
            frame.finish_after_edi();
            return Outcome::index_out_of_range;
        }

        const std::uint32_t dsize = memory.load32(
            datum_size_read, at(arr, offsetof(DatumArrayHeaderLayout, datum_size)));
        const std::uint32_t byte_off = frame.mul_index_push_ebx(dsize, idx);
        const std::uint32_t data_base = memory.load32(array_data_read, at(arr, offsetof(DatumArrayHeaderLayout, data)));
        const std::uint32_t salt = memory.load16(entry_salt_read, byte_off + data_base);
        const std::uint32_t entry = frame.add_entry_base(byte_off, data_base);
        if (frame.test_zero16(salt)) {
            frame.finish_after_ebx();
            return Outcome::salt_zero_or_mismatch;
        }
        if (!frame.salt_matches_datum(salt, datum)) {
            frame.finish_after_ebx();
            return Outcome::salt_zero_or_mismatch;
        }

        const std::uint32_t active_m = memory.load32(
            entry_active_mask_read, at(entry, offsetof(LoopingSoundEntryLayout, active_mask)));
        const std::uint32_t ready_m = memory.load32(
            entry_ready_mask_read, at(entry, offsetof(LoopingSoundEntryLayout, ready_mask)));
        if (!frame.ready_mask_matches(active_m, ready_m)) {
            frame.finish_after_ebx();
            return Outcome::ready_mask_mismatch;
        }

        const std::uint32_t tag_datum = memory.load32(tag_arg_read, frame.esp_off(0x18u));
        const std::uint32_t tags = memory.load32(tag_instances_read, tag_instances_global);
        frame.mask_tag_and_push_ebp(tag_datum);
        const std::uint32_t out_pkt = memory.load32(out_packet_arg_read, frame.esp_off(0x24u));
        const std::uint32_t tag_off = frame.shift_tag_off();
        (void)memory.load32(tag_def_read, tags + tag_off + offsetof(TagInstanceEntryLayout, definition_ptr));

        std::uint32_t out_cursor = frame.init_loop_pointers(out_pkt, entry);
        std::uint32_t src_cursor = at(entry, offsetof(LoopingSoundEntryLayout, speaker_gains));
        memory.store32(local_loop_init_write, frame.esp_off(0x18u), speaker_channel_count);

        for (;;) {
            const std::uint32_t raw_gain = memory.load32(speaker_gain_read, src_cursor);
            const std::uint32_t conv = frame.call_db_convert(raw_gain);
            const std::uint32_t param = memory.load32(
                combine_param_read, at(entry, offsetof(LoopingSoundEntryLayout, combine_param)));
            const std::uint32_t comb = frame.call_gain_combine(param, conv);
            memory.store32(local_combined_write, frame.esp_off(0x1cu), comb);
            const std::uint32_t offset_g = memory.load32(
                base_offset_read, at(entry, offsetof(LoopingSoundEntryLayout, base_offset_gain)));
            const std::uint32_t lhs = memory.load32(local_combined_sse_read, frame.esp_off(0x1cu));
            memory.store32(local_offset_write, frame.esp_off(0x10u), offset_g);
            const std::uint32_t rhs = memory.load32(local_offset_sse_read, frame.esp_off(0x10u));
            const std::uint32_t summed = frame.add_gain_offset(lhs, rhs);
            const std::uint32_t rem = memory.load32(local_loop_read, frame.esp_off(0x18u));
            memory.store32(out_gain_write, out_cursor, summed);
            const std::uint32_t next_rem = frame.advance_channel(src_cursor, out_cursor, rem);
            memory.store32(local_loop_write, frame.esp_off(0x18u), next_rem);
            if (next_rem == 0u) {
                break;
            }
        }

        const std::uint32_t pkt_final = memory.load32(out_packet_flag_arg_read, frame.esp_off(0x24u));
        const std::uint32_t old_flags = memory.load32(
            out_flags_read, at(pkt_final, offsetof(OutputPacketLayout, flags)));
        const std::uint32_t new_flags = frame.or_published_flag(old_flags);
        memory.store32(out_flags_write, at(pkt_final, offsetof(OutputPacketLayout, flags)), new_flags);
        frame.finish_published();
        return Outcome::published_gains;
    }
};

} // namespace halo2::native_loop_combined_publication
