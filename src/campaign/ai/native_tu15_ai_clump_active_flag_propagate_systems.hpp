#pragma once
// Native TU1.5 AI clump active-prop flag propagation (20A6E0).
// Pure systems logic: recursively visits child clumps in a clump subtree and
// walks each clump's linked prop list; if any descendant clump or attached prop
// (flags_2 bit 7) is active and the clump is not already marked active (+0x22),
// sets its active byte to 1.
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_clump_active_flag_propagate {

inline constexpr std::uint32_t ai_clumps_array_ptr = 0x52be80u;
inline constexpr std::uint32_t ai_props_array_ptr = 0x52be7cu;
inline constexpr std::uint32_t clump_stride = 0x38u;
inline constexpr std::uint32_t prop_stride = 0x98u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t prop_active_bit_shift = 7u;
inline constexpr std::uint8_t prop_active_bit_mask = 0x01u;
inline constexpr std::uint8_t clump_active_value = 0x01u;

struct DataArray {
    std::byte pad0[0x44];
    std::uint32_t data;
};
static_assert(offsetof(DataArray, data) == 0x44u);

struct ClumpRecord {
    std::byte pad0[0x04];
    std::uint32_t first_child_clump;
    std::uint32_t first_prop;
    std::uint32_t next_sibling_clump;
    std::byte pad10[0x12];
    std::uint8_t has_active_prop;
    std::byte pad23[0x15];
};
static_assert(offsetof(ClumpRecord, first_child_clump) == 0x04u);
static_assert(offsetof(ClumpRecord, first_prop) == 0x08u);
static_assert(offsetof(ClumpRecord, next_sibling_clump) == 0x0cu);
static_assert(offsetof(ClumpRecord, has_active_prop) == 0x22u);
static_assert(sizeof(ClumpRecord) == clump_stride);

struct PropRecord {
    std::byte pad0[0x02];
    std::uint8_t flags_2;
    std::byte pad3[0x71];
    std::int16_t next_clump_prop;
    std::byte pad76[0x22];
};
static_assert(offsetof(PropRecord, flags_2) == 0x02u);
static_assert(offsetof(PropRecord, next_clump_prop) == 0x74u);
static_assert(sizeof(PropRecord) == prop_stride);

enum class Access : unsigned {
    clumps_ptr_init,
    clumps_data_init,
    handle_arg_load,
    first_child_load,
    clumps_ptr_child,
    clumps_data_child,
    child_active_load,
    child_next_sibling_load,
    first_prop_load,
    props_ptr_load,
    props_data_load,
    prop_flags2_load,
    prop_next_load,
    self_active_load,
    clumps_data_write,
    self_active_store,
    count,
};

template<class Memory, class Frame>
void propagate_clump_active_flag(Memory &memory, Frame &frame) {
    using enum Access;
    std::uint32_t clumps_array = memory.load32(clumps_ptr_init, ai_clumps_array_ptr);
    frame.save_ebx_ebp();
    const std::uint32_t clumps_data = memory.load32(clumps_data_init, clumps_array + offsetof(DataArray, data));
    frame.save_esi_edi();
    const std::uint32_t handle = memory.load32(handle_arg_load, frame.local(0x14u));
    const std::uint32_t clump_offset = frame.scale_clump_offset(handle);
    std::uint32_t child = memory.load32(
        first_child_load, clumps_data + clump_offset + offsetof(ClumpRecord, first_child_clump));
    const std::uint32_t clump = frame.finish_init_clump(clumps_data, clump_offset);

    if (frame.has_child_clump(child)) {
        for (;;) {
            frame.recurse_child_clump(child);
            clumps_array = memory.load32(clumps_ptr_child, ai_clumps_array_ptr);
            const std::uint32_t child_handle = frame.copy_child_to_eax(child);
            const std::uint32_t child_data = memory.load32(clumps_data_child, clumps_array + offsetof(DataArray, data));
            const std::uint32_t child_offset = frame.scale_child_offset(child_handle);
            const std::uint32_t child_active = memory.load8(
                child_active_load, child_offset + child_data + offsetof(ClumpRecord, has_active_prop));
            const std::uint32_t child_ptr = frame.add_child_base(child_offset, child_data);
            child = memory.load32(child_next_sibling_load, child_ptr + offsetof(ClumpRecord, next_sibling_clump));
            frame.merge_child_active(child_active);
            if (!frame.more_child_clumps(child)) break;
        }
    }

    std::uint32_t prop_handle = memory.load32(first_prop_load, clump + offsetof(ClumpRecord, first_prop));
    if (frame.has_props(prop_handle)) {
        const std::uint32_t props_array = memory.load32(props_ptr_load, ai_props_array_ptr);
        const std::uint32_t props_data = memory.load32(props_data_load, props_array + offsetof(DataArray, data));
        for (;;) {
            const std::uint32_t prop_ptr = frame.compute_prop_ptr(prop_handle, props_data);
            const std::uint32_t flags_2 = memory.load8(prop_flags2_load, prop_ptr + offsetof(PropRecord, flags_2));
            prop_handle = frame.sextend_next_prop(
                memory.load16(prop_next_load, prop_ptr + offsetof(PropRecord, next_clump_prop)));
            frame.merge_prop_active(flags_2);
            if (!frame.more_props(prop_handle)) break;
        }
    }

    if (frame.any_active_found()) {
        const std::uint32_t cur_active = memory.load8(self_active_load, clump + offsetof(ClumpRecord, has_active_prop));
        if (frame.self_not_yet_active(cur_active)) {
            const std::uint32_t write_data = memory.load32(
                clumps_data_write, clumps_array + offsetof(DataArray, data));
            memory.store8(
                self_active_store, write_data + clump_offset + offsetof(ClumpRecord, has_active_prop), clump_active_value);
        }
    }

    frame.finish();
}

} // namespace halo2::native_ai_clump_active_flag_propagate
