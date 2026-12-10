#pragma once
// Pure game logic for object looping sound detach, 218190.
// Resolves the owning object's cluster via 0x217310 and the looping sound
// entry from [0x505E70]. For primary entries (+0x41 == 0), releases any active
// secondary handle (+0x2C) via 0x215840, propagates removal marks via 218070,
// and prunes the cluster chain via 2180F0; for secondary entries, marks +0x48
// directly and prunes via 2180F0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_object_looping_sound_detach {

inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t object_header_table_global = 0x4ecbd0u;
inline constexpr std::uint32_t looping_sound_table_global = 0x505e70u;
inline constexpr std::uint32_t sound_clusters_base_global = 0x505e74u;
inline constexpr std::uint32_t cluster_lookup_target = 0x217310u;
inline constexpr std::uint32_t sound_release_target = 0x215840u;
inline constexpr std::uint32_t mark_chain_target = 0x218070u;
inline constexpr std::uint32_t prune_chain_target = 0x2180f0u;
inline constexpr std::uint32_t cluster_stride = 0x7dcu;
inline constexpr std::uint32_t entry_stride = 0x54u;

struct DatumTable {
    std::uint8_t reserved_00[0x44];
    std::uint32_t entries_ptr;
};
static_assert(offsetof(DatumTable, entries_ptr) == 0x44u);

struct ObjectHeaderEntry {
    std::uint8_t reserved_00[0x8];
    std::uint32_t object_ptr;
};
static_assert(offsetof(ObjectHeaderEntry, object_ptr) == 0x8u);

struct ObjectRecord {
    std::uint8_t reserved_00[0x138];
    std::int16_t sound_cluster_hint;
};
static_assert(offsetof(ObjectRecord, sound_cluster_hint) == 0x138u);

struct LoopingSoundEntry {
    std::uint32_t reserved_00;
    std::uint32_t object_handle;
    std::uint8_t reserved_08[0x1c];
    std::uint32_t release_context;
    std::uint32_t reserved_28;
    std::uint32_t active_secondary;
    std::uint8_t reserved_30[0x11];
    std::uint8_t secondary_flag;
    std::uint8_t reserved_42[0x6];
    std::uint8_t marked_for_removal;
};
static_assert(offsetof(LoopingSoundEntry, object_handle) == 0x4u);
static_assert(offsetof(LoopingSoundEntry, release_context) == 0x24u);
static_assert(offsetof(LoopingSoundEntry, active_secondary) == 0x2cu);
static_assert(offsetof(LoopingSoundEntry, secondary_flag) == 0x41u);
static_assert(offsetof(LoopingSoundEntry, marked_for_removal) == 0x48u);

namespace object_looping_sound_detach {

enum class Access : unsigned {
    obj_table_ptr_read,
    obj_table_data_read,
    obj_header_ptr_read,
    obj_cluster_hint_read,
    sound_table_ptr_read,
    clusters_base_read,
    sound_table_data_read,
    entry_secondary_flag_read,
    entry_active_secondary_read,
    entry_object_handle_read,
    entry_mark_write,
};

enum class Outcome : unsigned {
    invalid_datum_return,
    primary_no_release,
    primary_with_release,
    secondary_mark_and_prune,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t sound_datum = frame.sound_datum();
    if (frame.is_invalid_datum(sound_datum)) {
        frame.finish_early();
        return Outcome::invalid_datum_return;
    }

    const std::uint32_t obj_handle = frame.object_handle();
    const std::uint32_t obj_table = memory.load32(obj_table_ptr_read, object_header_table_global);
    const std::uint32_t obj_headers = memory.load32(
        obj_table_data_read, obj_table + offsetof(DatumTable, entries_ptr));
    const std::uint32_t scaled_idx = frame.compute_obj_index_x3(obj_handle);
    const std::uint32_t obj_ptr = memory.load32(
        obj_header_ptr_read, obj_headers + scaled_idx * 4u + offsetof(ObjectHeaderEntry, object_ptr));
    (void)memory.load16(obj_cluster_hint_read, obj_ptr + offsetof(ObjectRecord, sound_cluster_hint));
    frame.push_esi_and_call_cluster_lookup(cluster_lookup_target);

    const std::uint32_t sound_table = memory.load32(sound_table_ptr_read, looping_sound_table_global);
    const std::uint32_t cluster_idx_sext = frame.sext_cluster_index();
    const std::uint32_t clusters_base = memory.load32(clusters_base_read, sound_clusters_base_global);
    const std::uint32_t entry_off = frame.compute_cluster_and_entry_offsets(cluster_idx_sext, clusters_base);
    const std::uint32_t entries_base = memory.load32(
        sound_table_data_read, sound_table + offsetof(DatumTable, entries_ptr));
    const std::uint32_t entry_ptr = frame.add_entry_base(entries_base, entry_off);

    const std::uint8_t sec_flag = memory.load8(
        entry_secondary_flag_read, entry_ptr + offsetof(LoopingSoundEntry, secondary_flag));
    if (frame.is_nonzero_byte(sec_flag)) {
        frame.push_cluster_ptr_secondary();
        memory.store8(entry_mark_write, entry_ptr + offsetof(LoopingSoundEntry, marked_for_removal), 1u);
        frame.call_prune_secondary(prune_chain_target);
        frame.finish_after_esi_secondary();
        return Outcome::secondary_mark_and_prune;
    }

    const std::uint32_t active_sec = memory.load32(
        entry_active_secondary_read, entry_ptr + offsetof(LoopingSoundEntry, active_secondary));
    Outcome outcome = Outcome::primary_no_release;
    if (frame.is_nonzero_dword(active_sec)) {
        const std::uint32_t owner_obj = memory.load32(
            entry_object_handle_read, entry_ptr + offsetof(LoopingSoundEntry, object_handle));
        frame.call_sound_release(entry_ptr + offsetof(LoopingSoundEntry, release_context), owner_obj, sound_release_target);
        outcome = Outcome::primary_with_release;
    }

    frame.call_mark_and_prune_primary(mark_chain_target, prune_chain_target);
    frame.finish_after_esi_primary();
    return outcome;
}

} // namespace object_looping_sound_detach
} // namespace halo2::native_object_looping_sound_detach
