#pragma once
// Pure game logic for looping sound marked-chain pruner, 2180F0.
// Walks a cluster's intrusive looping-sound list at cluster+0x7D0, unlinks and
// deletes entries marked at +0x48 via 0x16E8A0, clears matching back-pointers
// on owning objects, and decrements cluster->active_count at +0x7D4.
#include <cstddef>
#include <cstdint>

namespace halo2::native_looping_sound_prune_chain {

inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t looping_sound_table_global = 0x505e70u;
inline constexpr std::uint32_t object_header_table_global = 0x4ecbd0u;
inline constexpr std::uint32_t datum_delete_target = 0x16e8a0u;
inline constexpr std::uint32_t entry_stride = 0x54u;
inline constexpr std::uint32_t ret_pop_bytes = 4u;

struct SoundCluster {
    std::uint8_t reserved_00[0x7d0];
    std::uint32_t list_head_datum;
    std::uint16_t active_count;
};
static_assert(offsetof(SoundCluster, list_head_datum) == 0x7d0u);
static_assert(offsetof(SoundCluster, active_count) == 0x7d4u);

struct DatumTable {
    std::uint8_t reserved_00[0x44];
    std::uint32_t entries_ptr;
};
static_assert(offsetof(DatumTable, entries_ptr) == 0x44u);

struct LoopingSoundEntry {
    std::uint32_t reserved_00;
    std::uint32_t object_handle;
    std::uint8_t reserved_08[0x40];
    std::uint8_t marked_for_removal;
    std::uint8_t reserved_49[0x7];
    std::uint32_t next_datum;
};
static_assert(sizeof(LoopingSoundEntry) == 0x54u);
static_assert(offsetof(LoopingSoundEntry, object_handle) == 0x4u);
static_assert(offsetof(LoopingSoundEntry, marked_for_removal) == 0x48u);
static_assert(offsetof(LoopingSoundEntry, next_datum) == 0x50u);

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
    std::uint8_t reserved_00[0x1c];
    std::uint32_t looping_sound_datum;
};
static_assert(offsetof(ObjectSoundBlock, looping_sound_datum) == 0x1cu);

namespace looping_sound_prune_chain {

enum class Access : unsigned {
    arg_cluster_read,
    initial_head_read,
    sound_table_ptr_read,
    link_datum_read,
    sound_table_data_read,
    entry_mark_read,
    entry_next_read,
    entry_object_handle_read,
    obj_table_ptr_read,
    obj_table_data_read,
    obj_header_ptr_read,
    obj_sound_off_read,
    obj_sound_datum_read,
    obj_sound_datum_clear_write,
    link_unlink_write,
    cluster_count_read,
    cluster_count_write,
    loop_link_check_read,
};

enum class Outcome : unsigned {
    empty_list,
    kept_unmarked,
    pruned_no_object,
    pruned_object_mismatch,
    pruned_cleared_object,
};

template<class Memory, class Frame>
void run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.push_ebp();
    const std::uint32_t cluster_ptr = memory.load32(arg_cluster_read, frame.esp_off(8u));
    const std::uint32_t head_datum = memory.load32(
        initial_head_read, cluster_ptr + offsetof(SoundCluster, list_head_datum));
    const bool is_empty = frame.is_invalid_datum(head_datum);
    frame.push_edi_set_link(cluster_ptr + offsetof(SoundCluster, list_head_datum));
    if (is_empty) {
        frame.note(Outcome::empty_list);
        frame.finish(false);
        return;
    }

    (void)memory.load32(sound_table_ptr_read, looping_sound_table_global);
    frame.push_ebx_esi();

    for (;;) {
        const std::uint32_t link_ptr = frame.link_ptr();
        const std::uint32_t cur_datum = memory.load32(link_datum_read, link_ptr);
        const std::uint32_t sound_table_ptr = frame.sound_table_ptr();
        const std::uint32_t entries_base = memory.load32(
            sound_table_data_read, sound_table_ptr + offsetof(DatumTable, entries_ptr));
        const std::uint32_t entry_off = frame.compute_entry_offset(cur_datum);
        const std::uint8_t marked = memory.load8(
            entry_mark_read, entries_base + entry_off + offsetof(LoopingSoundEntry, marked_for_removal));
        const std::uint32_t entry_ptr = frame.add_entry_base(entry_off, entries_base);

        if (!frame.is_marked(marked)) {
            frame.advance_link_ptr(entry_ptr + offsetof(LoopingSoundEntry, next_datum));
            frame.note(Outcome::kept_unmarked);
        } else {
            (void)memory.load32(entry_next_read, entry_ptr + offsetof(LoopingSoundEntry, next_datum));
            const std::uint32_t entry_off2 = frame.compute_entry_offset(cur_datum);
            const std::uint32_t entry_ptr2 = frame.add_entry_base(entry_off2, entries_base);
            const std::uint32_t obj_handle = memory.load32(
                entry_object_handle_read, entry_ptr2 + offsetof(LoopingSoundEntry, object_handle));

            if (frame.is_invalid_datum(obj_handle)) {
                frame.note(Outcome::pruned_no_object);
            } else {
                const std::uint32_t obj_table = memory.load32(obj_table_ptr_read, object_header_table_global);
                const std::uint32_t obj_headers = memory.load32(
                    obj_table_data_read, obj_table + offsetof(DatumTable, entries_ptr));
                const std::uint32_t obj_idx_x3 = frame.compute_obj_index_x3(obj_handle);
                const std::uint32_t obj_ptr = memory.load32(
                    obj_header_ptr_read, obj_headers + obj_idx_x3 * 4u + offsetof(ObjectHeaderEntry, object_ptr));
                const std::uint16_t raw_off = memory.load16(
                    obj_sound_off_read, obj_ptr + offsetof(ObjectRecord, sound_block_offset));
                const std::uint32_t sound_block = frame.resolve_sound_block(obj_ptr, raw_off);
                const std::uint32_t block_datum = memory.load32(
                    obj_sound_datum_read, sound_block + offsetof(ObjectSoundBlock, looping_sound_datum));
                if (frame.datum_equals(block_datum, cur_datum)) {
                    memory.store32(
                        obj_sound_datum_clear_write,
                        sound_block + offsetof(ObjectSoundBlock, looping_sound_datum),
                        invalid_datum);
                    frame.note(Outcome::pruned_cleared_object);
                } else {
                    frame.note(Outcome::pruned_object_mismatch);
                }
            }

            frame.call_datum_delete(datum_delete_target);
            memory.store32(link_unlink_write, frame.link_ptr(), frame.saved_next_datum());
            const std::uint32_t count_addr = frame.cluster_ptr() + offsetof(SoundCluster, active_count);
            const std::uint16_t cur_count = memory.load16(cluster_count_read, count_addr);
            const std::uint16_t dec_count = frame.decrement_count16(cur_count);
            memory.store16(cluster_count_write, count_addr, dec_count);
        }

        const std::uint32_t next_check = memory.load32(loop_link_check_read, frame.link_ptr());
        if (frame.is_invalid_datum(next_check)) break;
    }

    frame.finish(true);
}

} // namespace looping_sound_prune_chain
} // namespace halo2::native_looping_sound_prune_chain
