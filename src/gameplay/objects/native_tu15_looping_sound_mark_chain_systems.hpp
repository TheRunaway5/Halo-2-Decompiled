#pragma once
// Pure game logic for looping sound chain mark propagation, 218070.
// Marks the starting looping sound entry for removal, then walks its linked
// chain via +0x50 and propagates removal marks to any entry whose validated
// parent datum at +0x44 is already marked.
#include <cstddef>
#include <cstdint>

namespace halo2::native_looping_sound_mark_chain {

inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t looping_sound_table_global = 0x505e70u;
inline constexpr std::uint32_t entry_stride = 0x54u;

struct LoopingSoundTable {
    std::uint8_t reserved_00[0x24];
    std::uint32_t element_size;
    std::uint8_t reserved_28[0x10];
    std::uint32_t allocated_count;
    std::uint8_t reserved_3c[0x8];
    std::uint32_t entries_ptr;
};
static_assert(offsetof(LoopingSoundTable, element_size) == 0x24u);
static_assert(offsetof(LoopingSoundTable, allocated_count) == 0x38u);
static_assert(offsetof(LoopingSoundTable, entries_ptr) == 0x44u);

struct LoopingSoundEntry {
    std::uint16_t salt;
    std::uint8_t reserved_02[0x42];
    std::uint32_t parent_datum;
    std::uint8_t marked_for_removal;
    std::uint8_t reserved_49[0x7];
    std::uint32_t next_datum;
};
static_assert(sizeof(LoopingSoundEntry) == 0x54u);
static_assert(offsetof(LoopingSoundEntry, salt) == 0x0u);
static_assert(offsetof(LoopingSoundEntry, parent_datum) == 0x44u);
static_assert(offsetof(LoopingSoundEntry, marked_for_removal) == 0x48u);
static_assert(offsetof(LoopingSoundEntry, next_datum) == 0x50u);

namespace looping_sound_mark_chain {

enum class Access : unsigned {
    table_ptr_read,
    initial_table_data_read,
    initial_next_read,
    initial_mark_write,
    loop_table_data_read,
    node_parent_read,
    table_count_read,
    table_elem_size_read,
    parent_salt_read,
    parent_mark_read,
    node_mark_write,
    node_next_read,
};

enum class Outcome : unsigned {
    single_entry,
    parent_invalid,
    parent_oob,
    parent_zero_salt,
    parent_salt_mismatch,
    parent_not_marked,
    propagated_mark,
};

template<class Memory, class Frame>
void run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t start_off = frame.compute_entry_offset(frame.start_datum());
    frame.push_ebp();
    const std::uint32_t table_ptr = memory.load32(table_ptr_read, looping_sound_table_global);
    const std::uint32_t init_base = memory.load32(
        initial_table_data_read, table_ptr + offsetof(LoopingSoundTable, entries_ptr));
    const std::uint32_t start_entry = frame.add_initial_base(start_off, init_base);
    std::uint32_t cur_datum = memory.load32(
        initial_next_read, start_entry + offsetof(LoopingSoundEntry, next_datum));
    const bool has_next = !frame.is_invalid_datum(cur_datum);
    memory.store8(initial_mark_write, start_entry + offsetof(LoopingSoundEntry, marked_for_removal), 1u);
    if (!has_next) {
        frame.note(Outcome::single_entry);
        frame.finish(false);
        return;
    }

    frame.push_esi_edi();
    for (;;) {
        const std::uint32_t entries_base = memory.load32(
            loop_table_data_read, table_ptr + offsetof(LoopingSoundTable, entries_ptr));
        const std::uint32_t node_off = frame.compute_entry_offset(cur_datum);
        const std::uint32_t parent_datum = memory.load32(
            node_parent_read, entries_base + node_off + offsetof(LoopingSoundEntry, parent_datum));
        const std::uint32_t cur_entry = frame.add_node_base(node_off, entries_base);

        if (frame.is_invalid_datum(parent_datum)) {
            frame.note(Outcome::parent_invalid);
        } else {
            const std::uint32_t alloc_count = memory.load32(
                table_count_read, table_ptr + offsetof(LoopingSoundTable, allocated_count));
            const std::uint32_t parent_idx = frame.extract_parent_index(parent_datum);
            if (!frame.is_parent_in_range(parent_idx, alloc_count)) {
                frame.note(Outcome::parent_oob);
            } else {
                const std::uint32_t elem_size = memory.load32(
                    table_elem_size_read, table_ptr + offsetof(LoopingSoundTable, element_size));
                const std::uint32_t parent_off = frame.scale_parent_offset(elem_size, parent_idx);
                const std::uint16_t parent_salt = memory.load16(
                    parent_salt_read, entries_base + parent_off + offsetof(LoopingSoundEntry, salt));
                const std::uint32_t parent_entry = frame.add_parent_base(parent_off, entries_base);
                if (frame.is_zero_salt(parent_salt)) {
                    frame.note(Outcome::parent_zero_salt);
                } else if (!frame.salt_matches(parent_salt, parent_datum)) {
                    frame.note(Outcome::parent_salt_mismatch);
                } else {
                    const std::uint8_t parent_marked = memory.load8(
                        parent_mark_read, parent_entry + offsetof(LoopingSoundEntry, marked_for_removal));
                    if (!frame.is_marked(parent_marked)) {
                        frame.note(Outcome::parent_not_marked);
                    } else {
                        memory.store8(node_mark_write, cur_entry + offsetof(LoopingSoundEntry, marked_for_removal), 1u);
                        frame.note(Outcome::propagated_mark);
                    }
                }
            }
        }

        cur_datum = memory.load32(node_next_read, cur_entry + offsetof(LoopingSoundEntry, next_datum));
        if (frame.is_invalid_datum(cur_datum)) break;
    }

    frame.finish(true);
}

} // namespace looping_sound_mark_chain
} // namespace halo2::native_looping_sound_mark_chain
