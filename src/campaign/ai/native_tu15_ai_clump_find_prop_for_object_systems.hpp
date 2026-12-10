#pragma once
// Native game logic for AI clump prop lookup for object, 274E30.
// Resolves object handle EDI in objects_table (0x4ECBD0); if the object is a
// unit/crate of type 12 with [obj + 0x134] == 0 and a non-null secondary header
// at obj + int16([obj + 0x13A]), reads its secondary ID from [hdr + 4].
// Then walks the clump's prop linked list starting at clumps[clump & 0xFFFF] + 0x14
// through props_table (0x50EEF4, stride 0xC4, next at +0x14), returning the first
// prop whose object_handle (+0x08) equals EDI or whose secondary_flag (+0x22) is
// nonzero and secondary_id (+0x1C) matches the object's secondary ID, or NONE (-1).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_clump_find_prop_for_object {

inline constexpr std::uint32_t objects_table_ptr_global = 0x4ecbd0u;
inline constexpr std::uint32_t props_table_ptr_global = 0x50eef4u;
inline constexpr std::uint32_t clumps_table_ptr_global = 0x50eef8u;

inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t special_object_type = 0x0cu;
inline constexpr std::uint32_t prop_entry_stride = 0xc4u;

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

struct ObjectSecondaryFields {
    std::uint8_t pad_000[0xaa];
    std::uint8_t object_type;
    std::uint8_t pad_0ab[0x89];
    std::uint32_t primary_blocker;
    std::uint16_t pad_138;
    std::int16_t secondary_header_offset;
};
static_assert(offsetof(ObjectSecondaryFields, object_type) == 0xaau);
static_assert(offsetof(ObjectSecondaryFields, primary_blocker) == 0x134u);
static_assert(offsetof(ObjectSecondaryFields, secondary_header_offset) == 0x13au);

struct ClumpRecord {
    std::uint8_t pad_00[0x14];
    std::uint32_t first_prop_handle;
    std::uint8_t pad_18[0x38];
};
static_assert(offsetof(ClumpRecord, first_prop_handle) == 0x14u);
static_assert(sizeof(ClumpRecord) == 0x50u);

struct PropRecord {
    std::uint32_t pad_00[2];
    std::uint32_t object_handle;
    std::uint32_t pad_0c[2];
    std::uint32_t next_prop_handle;
    std::uint32_t pad_18;
    std::uint32_t secondary_id;
    std::uint16_t pad_20;
    std::uint8_t secondary_match_enabled;
};
static_assert(offsetof(PropRecord, object_handle) == 0x08u);
static_assert(offsetof(PropRecord, next_prop_handle) == 0x14u);
static_assert(offsetof(PropRecord, secondary_id) == 0x1cu);
static_assert(offsetof(PropRecord, secondary_match_enabled) == 0x22u);

namespace ai_clump_find_prop_for_object {

enum class Access : unsigned {
    objects_table_read,
    objects_data_read,
    object_ptr_read,
    object_type_read,
    object_blocker_read,
    object_sec_offset_read,
    object_sec_id_read,
    props_table_read,
    clumps_table_read,
    clumps_data_read,
    clump_first_prop_read,
    props_data_read,
    prop_object_handle_read,
    prop_next_handle_read,
    prop_sec_flag_read,
    prop_sec_id_read,
};

enum class Outcome : unsigned {
    not_found,
    matched_direct_object,
    matched_secondary_id,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    const std::uint32_t obj_slot_off = frame.prologue_and_object_slot_offset(datum_index_mask);
    const std::uint32_t obj_table = memory.load32(Access::objects_table_read, objects_table_ptr_global);
    const std::uint32_t obj_data = memory.load32(Access::objects_data_read,
        obj_table + offsetof(DatumTableHeader, data_base));
    const std::uint32_t obj = memory.load32(Access::object_ptr_read,
        obj_data + obj_slot_off + offsetof(ObjectHeaderEntry, object_ptr));

    const std::uint32_t obj_type = memory.load8(Access::object_type_read,
        obj + offsetof(ObjectSecondaryFields, object_type));
    if (frame.init_sentinels_and_check_special_type(obj_type, invalid_handle, special_object_type)) {
        const std::uint32_t blocker = memory.load32(Access::object_blocker_read,
            obj + offsetof(ObjectSecondaryFields, primary_blocker));
        if (frame.test_zero(blocker)) {
            (void)memory.load16(Access::object_sec_offset_read,
                obj + offsetof(ObjectSecondaryFields, secondary_header_offset));
            const std::uint32_t sec_hdr = frame.compute_secondary_header(obj);
            if (sec_hdr != 0u) {
                (void)memory.load32(Access::object_sec_id_read, sec_hdr + 4u);
            }
        }
    }

    const std::uint32_t clump_idx = frame.extract_clump_index(datum_index_mask);
    const std::uint32_t props_table = memory.load32(Access::props_table_read, props_table_ptr_global);
    const std::uint32_t clumps_table = memory.load32(Access::clumps_table_read, clumps_table_ptr_global);
    const std::uint32_t clumps_data = memory.load32(Access::clumps_data_read,
        clumps_table + offsetof(DatumTableHeader, data_base));
    const std::uint32_t clump_off = frame.scale_clump_offset(clump_idx);
    std::uint32_t cur_prop = memory.load32(Access::clump_first_prop_read,
        clumps_data + clump_off + offsetof(ClumpRecord, first_prop_handle));

    while (!frame.is_invalid(cur_prop, invalid_handle)) {
        const std::uint32_t props_data = memory.load32(Access::props_data_read,
            props_table + offsetof(DatumTableHeader, data_base));
        const std::uint32_t prop_entry = frame.compute_prop_entry(cur_prop, props_data, datum_index_mask, prop_entry_stride);
        const std::uint32_t prop_obj = memory.load32(Access::prop_object_handle_read,
            prop_entry + offsetof(PropRecord, object_handle));
        const bool direct_match = frame.compare_prop_object_and_save_handle(prop_obj, cur_prop);
        cur_prop = memory.load32(Access::prop_next_handle_read,
            prop_entry + offsetof(PropRecord, next_prop_handle));
        if (direct_match) {
            frame.finish_common();
            return Outcome::matched_direct_object;
        }
        const std::uint32_t sec_flag = memory.load8(Access::prop_sec_flag_read,
            prop_entry + offsetof(PropRecord, secondary_match_enabled));
        if (frame.compare_byte_nonzero(sec_flag) && frame.secondary_id_valid(invalid_handle)) {
            const std::uint32_t prop_sec_id = memory.load32(Access::prop_sec_id_read,
                prop_entry + offsetof(PropRecord, secondary_id));
            if (frame.compare_secondary_id_match(prop_sec_id)) {
                frame.finish_secondary_match();
                return Outcome::matched_secondary_id;
            }
        }
    }

    frame.set_not_found_and_finish();
    return Outcome::not_found;
}

} // namespace ai_clump_find_prop_for_object
} // namespace halo2::native_ai_clump_find_prop_for_object
