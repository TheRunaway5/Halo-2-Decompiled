#pragma once
// Native TU1.5 unit speech mouth aperture smoother (18F7A0).
// Pure logic: gates on lipsync globals enabled flag and object type mask (bit 3),
// then steps unit+0x208 toward target aperture (XMM0) clamped to [min_delta, max_delta].
#include <cstddef>
#include <cstdint>

namespace halo2::native_unit_speech_mouth_aperture_step {

inline constexpr std::uint32_t lipsync_globals_global = 0x4f9b5cu;
inline constexpr std::uint32_t object_header_table_global = 0x4ecbd0u;
inline constexpr std::uint32_t min_delta_global = 0x46a468u;
inline constexpr std::uint32_t max_delta_global = 0x456918u;
inline constexpr std::uint32_t unit_type_mask = 0x3u;
inline constexpr std::uint32_t object_type_check_target = 0xbcdf0u;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;

struct LipsyncGlobals {
    std::uint8_t reserved[0x29];
    std::uint8_t enabled;
};
static_assert(offsetof(LipsyncGlobals, enabled) == 0x29u);

struct ObjectHeaderTable {
    std::uint8_t reserved[0x44];
    std::uint32_t data_ptr;
};
static_assert(offsetof(ObjectHeaderTable, data_ptr) == 0x44u);

struct ObjectHeaderEntry {
    std::uint8_t reserved[0x8];
    std::uint32_t object_ptr;
};
static_assert(sizeof(ObjectHeaderEntry) == 0xcu);
static_assert(offsetof(ObjectHeaderEntry, object_ptr) == 0x8u);

struct UnitAperture {
    std::uint8_t reserved[0x208];
    std::uint32_t mouth_aperture_bits;
};
static_assert(offsetof(UnitAperture, mouth_aperture_bits) == 0x208u);

namespace unit_speech_mouth_aperture_step {

enum class Access : unsigned {
    lipsync_globals_read,
    lipsync_enabled_read,
    object_table_read,
    object_data_read,
    min_delta_read,
    object_ptr_read,
    cur_aperture_sub_read,
    max_delta_read,
    cur_aperture_add_read,
    cur_aperture_write,
};

enum class Outcome : unsigned {
    lipsync_disabled,
    not_unit_type,
    clamped_min,
    clamped_max,
    unclamped_step,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t unit_handle = frame.save_esi_take_handle();
    const std::uint32_t lg = memory.load32(lipsync_globals_read, lipsync_globals_global);
    const std::uint8_t enabled = memory.load8(lipsync_enabled_read, lg + offsetof(LipsyncGlobals, enabled));
    if (!frame.is_byte_nonzero(enabled)) {
        frame.finish();
        return Outcome::lipsync_disabled;
    }
    if (!frame.check_object_is_unit(unit_handle, unit_type_mask, object_type_check_target)) {
        frame.finish();
        return Outcome::not_unit_type;
    }
    const std::uint32_t table = memory.load32(object_table_read, object_header_table_global);
    const std::uint32_t data = memory.load32(object_data_read, table + offsetof(ObjectHeaderTable, data_ptr));
    const std::uint32_t min_bits = memory.load32(min_delta_read, min_delta_global);
    const std::uint32_t entry_off = frame.load_min_and_entry_offset(min_bits, handle_index_mask);
    const std::uint32_t unit = memory.load32(object_ptr_read, data + entry_off + offsetof(ObjectHeaderEntry, object_ptr));
    const std::uint32_t aperture_addr = unit + std::uint32_t(offsetof(UnitAperture, mouth_aperture_bits));
    const std::uint32_t cur_bits = memory.load32(cur_aperture_sub_read, aperture_addr);
    const bool below_min = frame.sub_cur_and_check_below_min(cur_bits, aperture_addr);
    Outcome out = Outcome::unclamped_step;
    if (below_min) {
        frame.select_bound_xmm1();
        out = Outcome::clamped_min;
    } else {
        const std::uint32_t max_bits = memory.load32(max_delta_read, max_delta_global);
        if (frame.load_max_and_check_above_max(max_bits)) {
            frame.select_bound_xmm1();
            out = Outcome::clamped_max;
        }
    }
    const std::uint32_t cur_bits2 = memory.load32(cur_aperture_add_read, aperture_addr);
    const std::uint32_t next_bits = frame.add_step(cur_bits2);
    memory.store32(cur_aperture_write, aperture_addr, next_bits);
    frame.finish();
    return out;
}

} // namespace unit_speech_mouth_aperture_step
} // namespace halo2::native_unit_speech_mouth_aperture_step
