#pragma once
// Pure native logic for CTF unit tag team lookup from datum (0x00106350).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ctf_activation_unit_team_from_datum {

inline constexpr std::uint32_t kObjectsDataArrayAddr = 0x4ecbd0u;
inline constexpr std::uint32_t kTagInstancesBaseAddr = 0x4f0414u;

struct DatumArrayHeader {
    std::uint8_t pad0[0x44];
    std::uint32_t entries_base;
};
static_assert(offsetof(DatumArrayHeader, entries_base) == 0x44u);

struct ObjectDatumSlot {
    std::uint32_t header_word0;
    std::uint32_t header_word1;
    std::uint32_t object_ptr;
};
static_assert(offsetof(ObjectDatumSlot, object_ptr) == 0x8u);
static_assert(sizeof(ObjectDatumSlot) == 0xcu);

struct TagInstanceSlot {
    std::uint32_t group_tag;
    std::uint32_t datum_index;
    std::uint32_t data_ptr;
    std::uint32_t data_size;
};
static_assert(offsetof(TagInstanceSlot, data_ptr) == 0x8u);
static_assert(sizeof(TagInstanceSlot) == 0x10u);

struct UnitTagDefinition {
    std::uint8_t pad0[0x290];
    std::uint16_t default_team;
};
static_assert(offsetof(UnitTagDefinition, default_team) == 0x290u);

namespace ctf_activation_unit_team_from_datum {

enum class Access : unsigned {
    objects_array_r,
    objects_base_r,
    object_ptr_r,
    object_tag_datum_r,
    tag_instances_r,
    tag_data_ptr_r,
    unit_default_team_r,
};

enum class Outcome : unsigned { resolved };

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control, std::uint32_t unit_datum) {
    const std::uint32_t obj_array = memory.load32(Access::objects_array_r, kObjectsDataArrayAddr);
    const std::uint32_t obj_base = memory.load32(
        Access::objects_base_r, obj_array + std::uint32_t(offsetof(DatumArrayHeader, entries_base)));
    const std::uint32_t slot_stride = control.scale_object_slot(unit_datum);
    const std::uint32_t obj_ptr = memory.load32(
        Access::object_ptr_r, obj_base + slot_stride * 4u + std::uint32_t(offsetof(ObjectDatumSlot, object_ptr)));
    const std::uint32_t tag_datum = memory.load32(Access::object_tag_datum_r, obj_ptr);
    const std::uint32_t tag_base = memory.load32(Access::tag_instances_r, kTagInstancesBaseAddr);
    const std::uint32_t tag_off = control.scale_tag_slot(tag_datum);
    const std::uint32_t tag_data = memory.load32(
        Access::tag_data_ptr_r, tag_base + tag_off + std::uint32_t(offsetof(TagInstanceSlot, data_ptr)));
    (void)memory.load16(
        Access::unit_default_team_r, tag_data + std::uint32_t(offsetof(UnitTagDefinition, default_team)));
    control.finish();
    return Outcome::resolved;
}

} // namespace ctf_activation_unit_team_from_datum
} // namespace halo2::native_ctf_activation_unit_team_from_datum
