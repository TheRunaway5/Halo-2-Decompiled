#pragma once
// Native TU1.5 level handles startup (1A5410).
// Allocates two datum-array pools (0xF0 and 0x1E4 bytes) from the allocator at
// 0x474CB8, initializes each non-null pool via 0x16E450 and sets flags bit 2
// (+0x2A), stores them in 0x4FAFBC / 0x4FAFB8, and resets the 64-entry
// (0x200-byte) handle table at 0x4FADB8 to {-1, 0}.
#include <cstddef>
#include <cstdint>

namespace halo2::native_level_handles_startup {

inline constexpr std::uint32_t allocator_global = 0x474cb8u;
inline constexpr std::uint32_t pool_1_name_addr = 0x4607ecu;
inline constexpr std::uint32_t pool_2_name_addr = 0x4607d0u;
inline constexpr std::uint32_t pool_1_global = 0x4fafbcu;
inline constexpr std::uint32_t pool_2_global = 0x4fafb8u;
inline constexpr std::uint32_t handle_table_base = 0x4fadb8u;
inline constexpr std::uint32_t datum_array_init_target = 0x16e450u;
inline constexpr std::uint32_t pool_1_alloc_bytes = 0xf0u;
inline constexpr std::uint32_t pool_2_alloc_bytes = 0x1e4u;
inline constexpr std::uint32_t pool_1_max_count = 0x14u;
inline constexpr std::uint32_t pool_2_max_count = 0x32u;
inline constexpr std::uint32_t pool_element_size = 8u;
inline constexpr std::uint8_t pool_initialized_bit = 0x04u;
inline constexpr std::uint32_t handle_table_bytes = 0x200u;
inline constexpr std::uint32_t handle_entry_stride = 8u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;

struct AllocatorVtableLayout {
    std::uint32_t allocate_fn; // +0x00
};
static_assert(offsetof(AllocatorVtableLayout, allocate_fn) == 0x00u);

struct DatumArrayHeaderLayout {
    std::byte pad_00[0x2au];
    std::uint8_t flags; // +0x2a
};
static_assert(offsetof(DatumArrayHeaderLayout, flags) == 0x2au);

struct HandleTableEntryLayout {
    std::uint32_t handle; // +0x00
    std::uint32_t value;  // +0x04
};
static_assert(offsetof(HandleTableEntryLayout, handle) == 0x00u);
static_assert(offsetof(HandleTableEntryLayout, value) == 0x04u);
static_assert(sizeof(HandleTableEntryLayout) == handle_entry_stride);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct level_handles_startup {
    enum class Access : unsigned {
        alloc1_obj_read,
        alloc1_vtable_read,
        alloc1_fn_read,
        pool1_flags_read,
        pool1_flags_write,
        alloc2_obj_read,
        alloc2_vtable_read,
        pool1_global_write,
        alloc2_fn_read,
        pool2_flags_read,
        pool2_flags_write,
        pool2_global_write,
        table_handle_write,
        table_value_write,
    };

    enum class Outcome : unsigned {
        both_null,
        first_only,
        second_only,
        both_allocated,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t alloc1_obj = memory.load32(alloc1_obj_read, allocator_global);
        const std::uint32_t alloc1_vt = memory.load32(alloc1_vtable_read, alloc1_obj);
        frame.push_saved_and_size1(alloc1_obj);
        const std::uint32_t alloc1_fn = memory.load32(
            alloc1_fn_read, at(alloc1_vt, offsetof(AllocatorVtableLayout, allocate_fn)));
        const std::uint32_t pool1 = frame.call_alloc_1(alloc1_fn);

        const bool has_pool1 = frame.test_nonzero(pool1);
        if (has_pool1) {
            frame.call_init_pool_1(alloc1_obj, pool1);
            const std::uint32_t fl1 = memory.load8(
                pool1_flags_read, at(pool1, offsetof(DatumArrayHeaderLayout, flags)));
            memory.store8(pool1_flags_write, at(pool1, offsetof(DatumArrayHeaderLayout, flags)),
                          frame.or_init_bit(fl1));
        }

        const std::uint32_t alloc2_obj = memory.load32(alloc2_obj_read, allocator_global);
        const std::uint32_t alloc2_vt = memory.load32(alloc2_vtable_read, alloc2_obj);
        frame.push_size2();
        memory.store32(pool1_global_write, pool_1_global, pool1);
        frame.save_alloc2_obj(alloc2_obj);
        const std::uint32_t alloc2_fn = memory.load32(
            alloc2_fn_read, at(alloc2_vt, offsetof(AllocatorVtableLayout, allocate_fn)));
        const std::uint32_t pool2 = frame.call_alloc_2(alloc2_fn);

        const bool has_pool2 = frame.test_nonzero(pool2);
        if (has_pool2) {
            frame.call_init_pool_2(alloc2_obj, pool2);
            const std::uint32_t fl2 = memory.load8(
                pool2_flags_read, at(pool2, offsetof(DatumArrayHeaderLayout, flags)));
            memory.store8(pool2_flags_write, at(pool2, offsetof(DatumArrayHeaderLayout, flags)),
                          frame.or_init_bit(fl2));
        }

        frame.pop_edi();
        memory.store32(pool2_global_write, pool_2_global, pool2);
        frame.prepare_table_reset();

        std::uint32_t off = 0u;
        do {
            memory.store32(table_handle_write,
                           at(handle_table_base + off, offsetof(HandleTableEntryLayout, handle)),
                           invalid_handle);
            memory.store32(table_value_write,
                           at(handle_table_base + off, offsetof(HandleTableEntryLayout, value)),
                           0u);
            off = frame.advance_table_offset(off);
        } while (frame.cmp_below_table_end(off));

        frame.finish();
        if (has_pool1 && has_pool2) return Outcome::both_allocated;
        if (has_pool1) return Outcome::first_only;
        if (has_pool2) return Outcome::second_only;
        return Outcome::both_null;
    }
};

} // namespace halo2::native_level_handles_startup
