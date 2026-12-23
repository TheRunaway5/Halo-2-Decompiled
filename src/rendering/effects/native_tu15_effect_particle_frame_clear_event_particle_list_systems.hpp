#pragma once
// Pure native domain logic for deleting all particle systems linked to an effect event (178290).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_clear_event_particle_list {

inline constexpr std::uint32_t kParticleSystemsTablePtrAddr = 0x52d71cu;
inline constexpr std::uint32_t kParticleSystemStride = 0x34u;
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;
inline constexpr std::uint32_t kDeleteParticleSystemTarget = 0x2519f0u;

struct EventDatum {
    std::uint8_t pad_00[0x30u];
    std::uint32_t first_particle_system;
    std::uint32_t last_particle_system;
};
static_assert(offsetof(EventDatum, first_particle_system) == 0x30u);
static_assert(offsetof(EventDatum, last_particle_system) == 0x34u);

struct ParticleSystemTable {
    std::uint8_t pad_00[0x44u];
    std::uint32_t data_ptr;
};
static_assert(offsetof(ParticleSystemTable, data_ptr) == 0x44u);

struct ParticleSystemDatum {
    std::uint8_t pad_00[0xcu];
    std::uint32_t next_handle;
};
static_assert(offsetof(ParticleSystemDatum, next_handle) == 0xcu);

namespace effect_particle_frame_clear_event_particle_list {

enum class Access : unsigned {
    first_handle_r,
    table_ptr_r,
    data_ptr_r,
    next_handle_r,
    first_handle_w,
    last_handle_w,
};

enum class Outcome : unsigned {
    empty,
    cleared,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t event_ptr = adapter.event_ptr();
    std::uint32_t handle = memory.load32(Access::first_handle_r, event_ptr + offsetof(EventDatum, first_particle_system));
    if (adapter.is_empty_list(handle)) {
        const std::uint32_t sentinel = adapter.sentinel_value();
        const std::uint32_t ev = adapter.event_ptr();
        memory.store32(Access::first_handle_w, ev + offsetof(EventDatum, first_particle_system), sentinel);
        memory.store32(Access::last_handle_w, ev + offsetof(EventDatum, last_particle_system), sentinel);
        adapter.finish();
        return Outcome::empty;
    }
    adapter.enter_loop();
    const std::uint32_t table = memory.load32(Access::table_ptr_r, kParticleSystemsTablePtrAddr);
    for (;;) {
        const std::uint32_t tbl = adapter.loop_table_ptr();
        const std::uint32_t data = memory.load32(Access::data_ptr_r, tbl + offsetof(ParticleSystemTable, data_ptr));
        const std::uint32_t offset = adapter.compute_system_offset(handle);
        const std::uint32_t next = memory.load32(Access::next_handle_r, data + offset + offsetof(ParticleSystemDatum, next_handle));
        adapter.delete_particle_system(handle);
        if (!adapter.continue_loop(handle)) {
            break;
        }
        (void)next;
    }
    adapter.leave_loop();
    const std::uint32_t sentinel = adapter.sentinel_value();
    const std::uint32_t ev = adapter.event_ptr();
    memory.store32(Access::first_handle_w, ev + offsetof(EventDatum, first_particle_system), sentinel);
    memory.store32(Access::last_handle_w, ev + offsetof(EventDatum, last_particle_system), sentinel);
    adapter.finish();
    (void)table;
    return Outcome::cleared;
}

} // namespace effect_particle_frame_clear_event_particle_list
} // namespace halo2::native_effect_particle_frame_clear_event_particle_list
