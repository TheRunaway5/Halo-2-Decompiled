#pragma once
// Native TU1.5 object partition detach and cleanup sweep (C3750).
// Pure systems logic: walks the active objects data array, matches entries by
// owner handle at +0x58, optionally removes linked objects from the cluster
// partition (1D30F0) and clears flag bit 3, and optionally invokes per-object
// cleanup (C4D30), returning the number of matched objects.
#include <cstddef>
#include <cstdint>

namespace halo2::native_object_partition_detach {

inline constexpr std::uint32_t objects_array_ptr = 0x4ecbdcu;
inline constexpr std::uint32_t cluster_partition_ptr = 0x4ecbe0u;
inline constexpr std::uint32_t frame_size = 0x14u;
inline constexpr std::uint32_t invalid_index = 0xffffffffu;
inline constexpr std::uint32_t fixed_record_stride = 0x110u;
inline constexpr std::uint8_t flag_linked_mask = 0x02u;
inline constexpr std::uint8_t flag_clear_mask = 0xf7u;

struct DataArray {
    std::byte pad0[0x24];
    std::uint32_t datum_size;
    std::byte pad28[0x10];
    std::uint32_t count;
    std::byte pad3c[0x08];
    std::uint32_t data;
    std::uint32_t active_bits;
};
static_assert(offsetof(DataArray, datum_size) == 0x24u);
static_assert(offsetof(DataArray, count) == 0x38u);
static_assert(offsetof(DataArray, data) == 0x44u);
static_assert(offsetof(DataArray, active_bits) == 0x48u);

struct ObjectRecord {
    std::int16_t salt;
    std::uint8_t flags;
    std::byte pad03[0x0d];
    std::uint32_t cluster_ref;
    std::byte pad14[0x44];
    std::uint32_t owner_handle;
};
static_assert(offsetof(ObjectRecord, salt) == 0x00u);
static_assert(offsetof(ObjectRecord, flags) == 0x02u);
static_assert(offsetof(ObjectRecord, cluster_ref) == 0x10u);
static_assert(offsetof(ObjectRecord, owner_handle) == 0x58u);

enum class Access : unsigned {
    array_ptr,
    init_index_store,
    saved_count_store,
    iter_index_load,
    array_count,
    active_bits_ptr,
    active_bits_word,
    datum_size,
    data_ptr,
    target_owner_arg,
    entry_salt,
    iter_index_store,
    entry_owner,
    unlink_flag_arg,
    unlink_data_ptr,
    unlink_flags_check,
    unlink_flags_read,
    unlink_flags_write,
    saved_count_reload,
    cleanup_flag_arg,
    count,
};

template<class Memory, class Frame>
void detach_matching_objects(Memory &memory, Frame &frame) {
    using enum Access;
    frame.open_frame();
    const std::uint32_t array = memory.load32(array_ptr, objects_array_ptr);
    frame.save_regs_and_zero_count();
    memory.store32(init_index_store, frame.local(0x20u), invalid_index);

    for (;;) {
        memory.store32(saved_count_store, frame.local(0x10u), frame.matched_count());
        frame.iteration_start();
        for (;;) {
            const std::uint32_t prev = memory.load32(iter_index_load, frame.local(0x20u));
            const std::uint32_t start_idx = frame.advance_index(prev);
            if (!frame.index_nonnegative(start_idx)) {
                frame.finish();
                return;
            }
            const std::uint32_t limit = memory.load32(array_count, array + offsetof(DataArray, count));
            if (!frame.index_below_limit(start_idx, limit)) {
                frame.finish();
                return;
            }
            const std::uint32_t bits = memory.load32(active_bits_ptr, array + offsetof(DataArray, active_bits));
            std::uint32_t idx = start_idx;
            bool found = false;
            for (;;) {
                const std::uint32_t bit_mask = frame.prepare_bit_mask(idx);
                const std::uint32_t word_index = frame.prepare_word_index(idx);
                const std::uint32_t bit_word = memory.load32(active_bits_word, bits + word_index * 4u);
                if (frame.bit_is_set(bit_word, bit_mask)) {
                    found = true;
                    break;
                }
                idx = frame.increment_scan_index(idx);
                if (!frame.scan_continues(idx, limit)) break;
            }
            if (!found) {
                frame.finish();
                return;
            }
            if (frame.found_index_is_invalid(idx)) {
                frame.finish();
                return;
            }
            const std::uint32_t stride = memory.load32(datum_size, array + offsetof(DataArray, datum_size));
            const std::uint32_t data = memory.load32(data_ptr, array + offsetof(DataArray, data));
            const std::uint32_t offset = frame.scale_datum_offset(stride, idx);
            const std::uint32_t target_owner = memory.load32(target_owner_arg, frame.local(0x28u));
            const std::uint32_t entry = frame.compute_entry_ptr(offset, data);
            const std::uint32_t salt = memory.load16(entry_salt, entry + offsetof(ObjectRecord, salt));
            const std::uint32_t handle = frame.compose_datum_handle(salt, idx);
            memory.store32(iter_index_store, frame.local(0x20u), idx);
            const std::uint32_t owner = memory.load32(entry_owner, entry + offsetof(ObjectRecord, owner_handle));
            if (!frame.owner_matches(owner, target_owner)) continue;

            const std::uint32_t unlink_flag = memory.load8(unlink_flag_arg, frame.local(0x2cu));
            if (frame.should_unlink(unlink_flag)) {
                const std::uint32_t data_base = memory.load32(unlink_data_ptr, array + offsetof(DataArray, data));
                const std::uint32_t fixed_off = frame.compute_fixed_offset(handle);
                const std::uint32_t flags_byte = memory.load8(
                    unlink_flags_check, data_base + fixed_off + offsetof(ObjectRecord, flags));
                const std::uint32_t fixed_entry = frame.compute_fixed_entry(fixed_off, data_base);
                if (frame.is_linked(flags_byte)) {
                    frame.call_unlink(fixed_entry + offsetof(ObjectRecord, cluster_ref), handle);
                    const std::uint32_t cur_flags = memory.load8(
                        unlink_flags_read, fixed_entry + offsetof(ObjectRecord, flags));
                    memory.store8(unlink_flags_write, fixed_entry + offsetof(ObjectRecord, flags),
                                  frame.clear_partition_flag(cur_flags));
                    (void)memory.load32(saved_count_reload, frame.local(0x10u));
                }
            }

            const std::uint32_t cleanup_flag = memory.load8(cleanup_flag_arg, frame.local(0x30u));
            if (frame.should_cleanup(cleanup_flag)) {
                frame.call_cleanup(handle);
            }
            frame.increment_matched_count();
            break;
        }
    }
}

} // namespace halo2::native_object_partition_detach
