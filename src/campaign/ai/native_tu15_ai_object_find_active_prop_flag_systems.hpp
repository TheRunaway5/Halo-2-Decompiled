#pragma once
// Native game logic for AI object active prop flag finder, 26EEF0.
// Resolves object handle EAX in objects_table (0x4ECBD0); when bit 2 of
// [obj + 0x10A] is set, scans [obj + 0x120] >> 3 eight-byte entries starting
// at obj + int16([obj + 0x122]) for the first entry whose word at +4 has any
// bit in 0xFFF8 set and (word >> 3) < 0x7FFF. Writes the found value (or
// 0xFFFF) to optional [ESP+4] out_ptr and returns bool AL.
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_object_find_active_prop_flag {

inline constexpr std::uint32_t objects_table_ptr_global = 0x4ecbd0u;
inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t flag_word_mask = 0xfff8u;
inline constexpr std::uint32_t max_prop_value = 0x7fffu;
inline constexpr std::uint32_t invalid_prop_word = 0xffffu;

struct DatumTableHeader {
    std::uint8_t pad_00[0x44];
    std::uint32_t data_base;
};
static_assert(offsetof(DatumTableHeader, data_base) == 0x44u);

struct ObjectHeaderEntry {
    std::uint32_t pad_00[2];
    std::uint32_t object_ptr;
};
static_assert(offsetof(ObjectHeaderEntry, object_ptr) == 0x08u);
static_assert(sizeof(ObjectHeaderEntry) == 0x0cu);

struct ObjectPropHeader {
    std::uint8_t pad_000[0x10a];
    std::uint8_t prop_flags;
    std::uint8_t pad_10b[0x15];
    std::int16_t prop_block_size;
    std::int16_t prop_block_offset;
};
static_assert(offsetof(ObjectPropHeader, prop_flags) == 0x10au);
static_assert(offsetof(ObjectPropHeader, prop_block_size) == 0x120u);
static_assert(offsetof(ObjectPropHeader, prop_block_offset) == 0x122u);

namespace ai_object_find_active_prop_flag {

enum class Access : unsigned {
    objects_table_read,
    objects_data_read,
    object_ptr_read,
    object_flags_read,
    prop_block_size_read,
    prop_block_offset_read,
    entry_word_scan_read,
    entry_word_accept_read,
    arg_out_ptr_read,
    out_value_write,
    out_invalid_write,
};

enum class Outcome : unsigned {
    flag_bit_clear_null_out,
    flag_bit_clear_write_invalid,
    empty_or_no_match,
    matched_valid_null_out,
    matched_valid_write_value,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    const std::uint32_t table = memory.load32(Access::objects_table_read, objects_table_ptr_global);
    const std::uint32_t data_base = memory.load32(Access::objects_data_read,
        table + offsetof(DatumTableHeader, data_base));
    const std::uint32_t slot_off = frame.compute_object_slot_offset(datum_index_mask);
    const std::uint32_t obj = memory.load32(Access::object_ptr_read,
        data_base + slot_off + offsetof(ObjectHeaderEntry, object_ptr));
    const std::uint32_t flags_byte = memory.load8(Access::object_flags_read,
        obj + offsetof(ObjectPropHeader, prop_flags));

    const bool has_block = frame.save_ebx_and_test_flag_bit(flags_byte);
    bool scanned = false;
    bool found = false;

    if (has_block) {
        scanned = true;
        (void)memory.load16(Access::prop_block_size_read, obj + offsetof(ObjectPropHeader, prop_block_size));
        frame.save_esi();
        (void)memory.load16(Access::prop_block_offset_read, obj + offsetof(ObjectPropHeader, prop_block_offset));
        if (frame.prepare_scan_loop(obj, max_prop_value)) {
            frame.save_ebp_and_clear_ecx();
            while (true) {
                const std::uint32_t entry_addr = frame.current_entry_word_address();
                frame.clear_ebp();
                (void)memory.load16(Access::entry_word_scan_read, entry_addr);
                if (frame.test_entry_mask_nonzero(flag_word_mask)) {
                    (void)memory.load16(Access::entry_word_accept_read, entry_addr);
                    if (frame.accept_if_below_limit(max_prop_value)) {
                        found = true;
                    }
                    break;
                }
                if (!frame.advance_scan_index()) break;
            }
            frame.restore_ebp();
        }
        frame.restore_edi_esi();
    }

    const std::uint32_t out_ptr = memory.load32(Access::arg_out_ptr_read, frame.current_esp() + 8u);
    if (frame.test_out_ptr_nonzero(out_ptr)) {
        if (frame.test_result_nonzero()) {
            memory.store16(Access::out_value_write, out_ptr, frame.result_word());
            frame.finish_after_valid_write();
            return Outcome::matched_valid_write_value;
        }
        memory.store16(Access::out_invalid_write, out_ptr, invalid_prop_word);
        frame.finish_common();
        return scanned ? Outcome::empty_or_no_match : Outcome::flag_bit_clear_write_invalid;
    }

    frame.finish_common();
    if (found) return Outcome::matched_valid_null_out;
    return scanned ? Outcome::empty_or_no_match : Outcome::flag_bit_clear_null_out;
}

} // namespace ai_object_find_active_prop_flag
} // namespace halo2::native_ai_object_find_active_prop_flag
