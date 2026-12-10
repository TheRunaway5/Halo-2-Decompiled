#pragma once
// Pure native logic for CTF tracked objective holder timestamp sync (0x00160D40).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ctf_activation_sync_tracked_object_time {

inline constexpr std::uint32_t kGameEngineGlobalsAddr = 0x4f63b8u;
inline constexpr std::uint32_t kGameEngineVtableTable = 0x56dfa0u;
inline constexpr std::uint32_t kObjectsDataArrayAddr = 0x4ecbd0u;
inline constexpr std::uint32_t kInvalidDatum = 0xffffffffu;

struct HolderObjectTime {
    std::uint8_t pad0[0x13c];
    std::uint32_t active_timestamp;
};
static_assert(offsetof(HolderObjectTime, active_timestamp) == 0x13cu);

struct TrackedTimeEntry {
    std::uint32_t object_datum;
    std::uint32_t slot_type_word;
    std::uint32_t holder_datum;
    std::uint32_t synced_time;
};
static_assert(offsetof(TrackedTimeEntry, holder_datum) == 0x8u);
static_assert(offsetof(TrackedTimeEntry, synced_time) == 0xcu);
static_assert(sizeof(TrackedTimeEntry) == 0x10u);

namespace ctf_activation_sync_tracked_object_time {

enum class Access : unsigned {
    globals_r,
    etype_r,
    engine_r,
    tracked_count_r,
    entry_datum_r,
    entry_holder_r,
    objects_array_r,
    objects_base_r,
    holder_ptr_r,
    holder_time_r,
    entry_time_w,
};

enum class Outcome : unsigned {
    no_active_engine,
    no_holder,
    synced_time,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control, std::uint32_t target_datum) {
    const std::uint32_t eg = memory.load32(Access::globals_r, kGameEngineGlobalsAddr);
    const std::uint32_t etype = memory.load32(Access::etype_r, eg + 0xc14u);
    const std::uint32_t engine = memory.load32(Access::engine_r, kGameEngineVtableTable + etype * 4u);
    if (!control.test_nonnull(engine)) {
        control.finish();
        return Outcome::no_active_engine;
    }
    std::uint32_t count = memory.load32(Access::tracked_count_r, eg + 0xc18u);
    std::uint32_t found = 0u;
    if (control.begin_scan(count)) {
        std::uint32_t cursor = control.add_eax_c1c(eg);
        do {
            const std::uint32_t d = memory.load32(Access::entry_datum_r, cursor);
            found = control.cmov_match(d, target_datum, cursor, found);
            cursor = control.add_eax_10(cursor);
            count = control.dec_ecx(count);
        } while (!control.is_zero());
    }
    const std::uint32_t holder = memory.load32(Access::entry_holder_r, found + 8u);
    if (control.is_invalid(holder)) {
        control.finish();
        return Outcome::no_holder;
    }
    const std::uint32_t obj_arr = memory.load32(Access::objects_array_r, kObjectsDataArrayAddr);
    const std::uint32_t obj_base = memory.load32(Access::objects_base_r, obj_arr + 0x44u);
    const std::uint32_t slot3 = control.scale_holder_slot(holder);
    const std::uint32_t holder_ptr = memory.load32(Access::holder_ptr_r, obj_base + slot3 * 4u + 8u);
    const std::uint32_t htime = memory.load32(Access::holder_time_r, holder_ptr + 0x13cu);
    memory.store32(Access::entry_time_w, found + 0xcu, htime);
    control.finish();
    return Outcome::synced_time;
}

} // namespace ctf_activation_sync_tracked_object_time
} // namespace halo2::native_ctf_activation_sync_tracked_object_time
