#pragma once
// Pure native domain logic for clearing a matching event slot on an effect datum (17BA10).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_clear_effect_event_slot {

inline constexpr std::uint32_t kEffectsTablePtrAddr = 0x4f720cu;
inline constexpr std::uint32_t kEffectDatumStride = 0x190u;
inline constexpr std::uint32_t kEventSlotCount = 16u;
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;

struct EffectTable {
    std::uint8_t pad_00[0x44u];
    std::uint32_t data_ptr;
};
static_assert(offsetof(EffectTable, data_ptr) == 0x44u);

struct EffectEventSlot {
    std::uint32_t state;
    std::uint32_t handle;
};
static_assert(offsetof(EffectEventSlot, state) == 0x0u);
static_assert(offsetof(EffectEventSlot, handle) == 0x4u);
static_assert(sizeof(EffectEventSlot) == 0x8u);

struct EffectDatum {
    std::uint8_t pad_00[0x110u];
    EffectEventSlot slots[kEventSlotCount];
};
static_assert(offsetof(EffectDatum, slots) == 0x110u);

namespace effect_particle_frame_clear_effect_event_slot {

enum class Access : unsigned {
    table_ptr_r,
    data_ptr_r,
    slot_handle_r,
    slot_handle_w,
    slot_state_w,
};

enum class Outcome : unsigned {
    cleared,
    not_found,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t table = memory.load32(Access::table_ptr_r, kEffectsTablePtrAddr);
    const std::uint32_t offset = adapter.compute_datum_offset();
    const std::uint32_t data = memory.load32(Access::data_ptr_r, table + offsetof(EffectTable, data_ptr));
    std::uint32_t slot_ptr = adapter.init_slot_scan(offset, data);
    const std::uint32_t target = adapter.target_handle();
    for (std::uint32_t idx = 0u;;) {
        const std::uint32_t cur = memory.load32(Access::slot_handle_r, slot_ptr + offsetof(EffectEventSlot, handle));
        if (adapter.compare_slot_handle(cur, target)) {
            memory.store32(Access::slot_handle_w, slot_ptr + offsetof(EffectEventSlot, handle), kInvalidHandle);
            memory.store32(Access::slot_state_w, slot_ptr + offsetof(EffectEventSlot, state), 0u);
            adapter.finish_cleared();
            return Outcome::cleared;
        }
        if (!adapter.advance_slot(idx, slot_ptr)) {
            adapter.finish_not_found();
            return Outcome::not_found;
        }
    }
}

} // namespace effect_particle_frame_clear_effect_event_slot
} // namespace halo2::native_effect_particle_frame_clear_effect_event_slot
