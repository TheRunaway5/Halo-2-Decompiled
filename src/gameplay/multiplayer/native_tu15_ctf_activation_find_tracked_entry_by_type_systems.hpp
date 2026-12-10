#pragma once
// Pure native logic for CTF tracked objective entry lookup by type (0x00160E50).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ctf_activation_find_tracked_entry_by_type {

inline constexpr std::uint32_t kGameEngineGlobalsAddr = 0x4f63b8u;
inline constexpr std::uint32_t kGameEngineVtableTable = 0x56dfa0u;

struct TrackedObjectiveRow {
    std::uint32_t object_datum;
    std::uint16_t slot_type;
    std::uint16_t pad6;
    std::uint32_t holder_datum;
    std::uint32_t sync_time;
};
static_assert(offsetof(TrackedObjectiveRow, slot_type) == 0x4u);
static_assert(sizeof(TrackedObjectiveRow) == 0x10u);

namespace ctf_activation_find_tracked_entry_by_type {

enum class Access : unsigned {
    globals_r,
    etype_r,
    engine_r,
    count_r,
    slot_type_r,
};

enum class Outcome : unsigned {
    no_active_engine,
    empty_table,
    not_found,
    found_entry,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control, std::uint16_t target_type) {
    control.push_edi();
    const std::uint32_t eg = memory.load32(Access::globals_r, kGameEngineGlobalsAddr);
    const std::uint32_t etype = memory.load32(Access::etype_r, eg + 0xc14u);
    const std::uint32_t engine = memory.load32(Access::engine_r, kGameEngineVtableTable + etype * 4u);
    if (!control.zero_eax_and_test_engine(engine)) {
        control.finish_pop_edi();
        return Outcome::no_active_engine;
    }
    control.push_esi();
    const std::uint32_t count = memory.load32(Access::count_r, eg + 0xc18u);
    if (!control.begin_scan(count)) {
        control.finish_pop_esi_edi();
        return Outcome::empty_table;
    }
    std::uint32_t idx = 0u;
    std::uint32_t ptr = control.set_edx_first_type(eg + 0xc20u);
    while (true) {
        const std::uint16_t cur_type = std::uint16_t(memory.load16(Access::slot_type_r, ptr));
        if (control.match_type(cur_type, target_type)) {
            control.select_entry(eg, idx);
            control.finish_pop_esi_edi();
            return Outcome::found_entry;
        }
        if (!control.step_scan(idx, ptr, count)) break;
    }
    control.finish_pop_esi_edi_not_found();
    return Outcome::not_found;
}

} // namespace ctf_activation_find_tracked_entry_by_type
} // namespace halo2::native_ctf_activation_find_tracked_entry_by_type
