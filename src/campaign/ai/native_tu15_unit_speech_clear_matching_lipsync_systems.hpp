#pragma once
// Native TU1.5 unit speech matching lipsync sound clearer (D3300).
// Pure logic: resolves the unit object from the object header table and clears
// its active lipsync sound handle (+0x38 from the anim sub-block) to -1 if it
// matches the given sound handle.
#include <cstddef>
#include <cstdint>

namespace halo2::native_unit_speech_clear_matching_lipsync {

inline constexpr std::uint32_t object_header_table_global = 0x4ecbd0u;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t invalid_sound_handle = 0xffffffffu;
inline constexpr std::uint32_t ret_pop_bytes = 4u;

struct ObjectHeaderTable {
    std::uint8_t reserved[0x44];
    std::uint32_t data_ptr;
};
static_assert(offsetof(ObjectHeaderTable, data_ptr) == 0x44u);

struct ObjectHeaderEntry {
    std::uint8_t reserved[0x8];
    std::uint32_t object_ptr;
};
static_assert(sizeof(ObjectHeaderEntry) == 0xcu);
static_assert(offsetof(ObjectHeaderEntry, object_ptr) == 0x8u);

struct UnitObject {
    std::uint8_t reserved[0x33e];
    std::int16_t anim_block_offset;
};
static_assert(offsetof(UnitObject, anim_block_offset) == 0x33eu);

struct UnitAnimBlock {
    std::uint8_t reserved[0x30];
    std::uint8_t lipsync_header[0x8];
    std::uint32_t lipsync_sound_handle;
};
static_assert(offsetof(UnitAnimBlock, lipsync_header) == 0x30u);
static_assert(offsetof(UnitAnimBlock, lipsync_sound_handle) == 0x38u);

namespace unit_speech_clear_matching_lipsync {

enum class Access : unsigned {
    object_table_read,
    object_data_read,
    object_ptr_read,
    anim_offset_read,
    lipsync_handle_read,
    arg_sound_handle_read,
    lipsync_handle_clear,
};

enum class Outcome : unsigned {
    mismatch_unchanged,
    matched_and_cleared,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t table = memory.load32(object_table_read, object_header_table_global);
    const std::uint32_t data = memory.load32(object_data_read, table + offsetof(ObjectHeaderTable, data_ptr));
    const std::uint32_t entry_off = frame.compute_object_entry_offset(handle_index_mask);
    const std::uint32_t unit = memory.load32(object_ptr_read, data + entry_off + offsetof(ObjectHeaderEntry, object_ptr));
    const std::uint32_t anim_off = frame.sign_extend_i16(
        memory.load16(anim_offset_read, unit + offsetof(UnitObject, anim_block_offset)));
    const std::uint32_t current = memory.load32(
        lipsync_handle_read, unit + anim_off + offsetof(UnitAnimBlock, lipsync_sound_handle));
    const std::uint32_t lipsync_base = frame.compute_lipsync_base(
        unit + anim_off + std::uint32_t(offsetof(UnitAnimBlock, lipsync_header)));
    const std::uint32_t target = memory.load32(arg_sound_handle_read, frame.esp_off(4u));
    if (!frame.handles_match(current, target)) {
        frame.finish();
        return Outcome::mismatch_unchanged;
    }
    memory.store32(lipsync_handle_clear, lipsync_base + 0x8u, invalid_sound_handle);
    frame.finish();
    return Outcome::matched_and_cleared;
}

} // namespace unit_speech_clear_matching_lipsync
} // namespace halo2::native_unit_speech_clear_matching_lipsync
