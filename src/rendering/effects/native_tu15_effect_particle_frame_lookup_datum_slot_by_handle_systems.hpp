#pragma once
// Pure native domain logic for resolving a datum handle against a datum table (16E940).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_lookup_datum_slot_by_handle {

inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;

struct DatumTable {
    std::uint8_t pad_00[0x24u];
    std::uint32_t datum_size;
    std::uint8_t pad_28[0x10u];
    std::uint32_t max_count;
    std::uint8_t pad_3c[0x8u];
    std::uint32_t data_ptr;
};
static_assert(offsetof(DatumTable, datum_size) == 0x24u);
static_assert(offsetof(DatumTable, max_count) == 0x38u);
static_assert(offsetof(DatumTable, data_ptr) == 0x44u);

struct DatumHeader {
    std::uint16_t salt;
};
static_assert(offsetof(DatumHeader, salt) == 0x0u);

namespace effect_particle_frame_lookup_datum_slot_by_handle {

enum class Access : unsigned {
    max_count_r,
    datum_size_r,
    data_ptr_r,
    slot_salt_r,
};

enum class Outcome : unsigned {
    invalid_handle,
    out_of_range,
    empty_slot,
    salt_mismatch,
    matched,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t handle = adapter.begin();
    if (adapter.is_invalid_handle(handle)) {
        adapter.finish();
        return Outcome::invalid_handle;
    }
    const std::uint32_t table = adapter.table_ptr();
    const std::uint32_t max_count = memory.load32(Access::max_count_r, table + offsetof(DatumTable, max_count));
    const std::uint32_t index = adapter.check_index_range(handle, max_count);
    if (adapter.index_out_of_range()) {
        adapter.finish();
        return Outcome::out_of_range;
    }
    const std::uint32_t stride = memory.load32(Access::datum_size_r, table + offsetof(DatumTable, datum_size));
    const std::uint32_t offset = adapter.scale_index(stride, index);
    const std::uint32_t data = memory.load32(Access::data_ptr_r, table + offsetof(DatumTable, data_ptr));
    const std::uint32_t slot = adapter.add_data_base(offset, data);
    const std::uint16_t salt = memory.load16(Access::slot_salt_r, slot + offsetof(DatumHeader, salt));
    if (adapter.is_empty_salt(salt)) {
        adapter.finish();
        return Outcome::empty_slot;
    }
    if (!adapter.compare_salt(salt)) {
        adapter.finish();
        return Outcome::salt_mismatch;
    }
    adapter.select_slot(slot);
    adapter.finish();
    return Outcome::matched;
}

} // namespace effect_particle_frame_lookup_datum_slot_by_handle
} // namespace halo2::native_effect_particle_frame_lookup_datum_slot_by_handle
