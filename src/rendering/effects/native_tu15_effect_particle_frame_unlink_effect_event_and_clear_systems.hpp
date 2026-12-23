#pragma once
// Pure native domain logic for unlinking an event from an effect and tail-clearing its slot (17DE10).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_unlink_effect_event_and_clear {

inline constexpr std::uint32_t kEffectsTablePtrAddr = 0x4f720cu;
inline constexpr std::uint32_t kEventsTablePtrAddr = 0x51df74u;
inline constexpr std::uint32_t kEffectDatumStride = 0x190u;
inline constexpr std::uint32_t kEventDatumStride = 0x54u;
inline constexpr std::uint32_t kUnlinkTarget = 0x177fa0u;
inline constexpr std::uint32_t kClearSlotTarget = 0x17ba10u;

struct DatumTable {
    std::uint8_t pad_00[0x44u];
    std::uint32_t data_ptr;
};
static_assert(offsetof(DatumTable, data_ptr) == 0x44u);

struct EffectDatum {
    std::uint8_t pad_00[0xfcu];
    std::uint32_t event_list_head;
    std::uint32_t event_list_tail;
};
static_assert(offsetof(EffectDatum, event_list_head) == 0xfcu);
static_assert(offsetof(EffectDatum, event_list_tail) == 0x100u);

namespace effect_particle_frame_unlink_effect_event_and_clear {

enum class Access : unsigned {
    effects_table_r,
    effects_data_r,
    events_table_r,
    events_data_r,
};

enum class Outcome : unsigned {
    unlinked_and_cleared,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t effects_table = memory.load32(Access::effects_table_r, kEffectsTablePtrAddr);
    const std::uint32_t effects_data = memory.load32(Access::effects_data_r, effects_table + offsetof(DatumTable, data_ptr));
    const std::uint32_t event_offset = adapter.prepare_effect_and_event_offsets(effects_data);
    const std::uint32_t events_table = memory.load32(Access::events_table_r, kEventsTablePtrAddr);
    adapter.push_tail_ptr();
    const std::uint32_t events_data = memory.load32(Access::events_data_r, events_table + offsetof(DatumTable, data_ptr));
    adapter.call_unlink(event_offset, events_data);
    adapter.tail_call_clear();
    return Outcome::unlinked_and_cleared;
}

} // namespace effect_particle_frame_unlink_effect_event_and_clear
} // namespace halo2::native_effect_particle_frame_unlink_effect_event_and_clear
