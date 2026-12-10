#pragma once
// Pure game logic for object looping sound stop, 117560.
// Resolves an object handle, locates its inline sound state block via the
// signed 16-bit offset at +0x342, detaches any active looping sound datum via
// 218190, and zeroes the 16-bit sound state field at +0xC.
#include <cstddef>
#include <cstdint>

namespace halo2::native_object_looping_sound_stop {

inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t object_header_table_global = 0x4ecbd0u;
inline constexpr std::uint32_t detach_looping_sound_target = 0x218190u;

struct ObjectHeaderTable {
    std::uint8_t reserved_00[0x44];
    std::uint32_t entries_ptr;
};
static_assert(offsetof(ObjectHeaderTable, entries_ptr) == 0x44u);

struct ObjectHeaderEntry {
    std::uint8_t reserved_00[0x8];
    std::uint32_t object_ptr;
};
static_assert(offsetof(ObjectHeaderEntry, object_ptr) == 0x8u);

struct ObjectRecord {
    std::uint8_t reserved_00[0x342];
    std::int16_t sound_block_offset;
};
static_assert(offsetof(ObjectRecord, sound_block_offset) == 0x342u);

struct ObjectSoundBlock {
    std::uint8_t reserved_00[0xc];
    std::uint16_t active_flags;
    std::uint8_t reserved_0e[0xe];
    std::uint32_t looping_sound_datum;
};
static_assert(offsetof(ObjectSoundBlock, active_flags) == 0xcu);
static_assert(offsetof(ObjectSoundBlock, looping_sound_datum) == 0x1cu);

namespace object_looping_sound_stop {

enum class Access : unsigned {
    table_ptr_read,
    table_data_read,
    header_object_read,
    sound_block_offset_read,
    sound_datum_read,
    active_flags_clear_write,
};

enum class Outcome : unsigned {
    no_active_sound,
    stopped_active_sound,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t handle = frame.object_handle();
    const std::uint32_t table_ptr = memory.load32(table_ptr_read, object_header_table_global);
    const std::uint32_t entries_base = memory.load32(
        table_data_read, table_ptr + offsetof(ObjectHeaderTable, entries_ptr));
    const std::uint32_t scaled_idx = frame.compute_entry_index_x3(handle);
    const std::uint32_t object_ptr = memory.load32(
        header_object_read, entries_base + scaled_idx * 4u + offsetof(ObjectHeaderEntry, object_ptr));

    frame.push_esi();
    const std::uint16_t raw_off = memory.load16(
        sound_block_offset_read, object_ptr + offsetof(ObjectRecord, sound_block_offset));
    const std::uint32_t sound_block = frame.resolve_sound_block(object_ptr, raw_off);

    frame.push_edi();
    const std::uint32_t datum = memory.load32(
        sound_datum_read, sound_block + offsetof(ObjectSoundBlock, looping_sound_datum));

    Outcome outcome = Outcome::no_active_sound;
    if (!frame.is_invalid_datum(datum)) {
        frame.call_detach(detach_looping_sound_target);
        outcome = Outcome::stopped_active_sound;
    }

    frame.pop_edi();
    const std::uint32_t current_block = frame.sound_block();
    memory.store16(active_flags_clear_write, current_block + offsetof(ObjectSoundBlock, active_flags), 0u);
    frame.finish();
    return outcome;
}

} // namespace object_looping_sound_stop
} // namespace halo2::native_object_looping_sound_stop
