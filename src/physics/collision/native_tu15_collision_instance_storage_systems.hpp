#pragma once
// Native TU1.5 collision instance storage initializer, entered at 219080
// (source_collision_instance_storage, source_final_startup_storage, and
// source_map_world_support units): bump-allocates 0x40 bytes from the
// game-state arena (base 0x4F2950, offset 0x4F2954), calls 166A80 to validate
// the allocation, and stores the allocated pointer at 0x505E7C.
//
//   collision_instance_storage::initialize   219080()
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstdint>

namespace halo2::native_collision_instance_storage {

inline constexpr std::uint32_t arena_base_global = 0x4f2950u;
inline constexpr std::uint32_t arena_offset_global = 0x4f2954u;
inline constexpr std::uint32_t arena_limit_global = 0x4f295cu;
inline constexpr std::uint32_t storage_ptr_global = 0x505e7cu;
inline constexpr std::uint32_t allocation_size = 0x40u;
inline constexpr std::uint32_t arena_check_target = 0x166a80u;

namespace collision_instance_storage {
enum class Access {
    arena_offset_load,
    arena_base_load,
    arena_offset_store,
    size_slot_store,
    storage_ptr_store,
};

enum class Outcome { initialized };

template<class Memory, class Frame>
Outcome initialize(Memory &memory, Frame &frame) {
    using enum Access;
    frame.push_ecx();
    const std::uint32_t offset = memory.load32(arena_offset_load, arena_offset_global);
    const std::uint32_t base = memory.load32(arena_base_load, arena_base_global);
    const std::uint32_t next_offset = frame.compute_allocation(offset, base);
    memory.store32(arena_offset_store, arena_offset_global, next_offset);
    frame.prepare_check_call();
    memory.store32(size_slot_store, frame.size_slot_addr(), allocation_size);
    frame.call_arena_check();
    memory.store32(storage_ptr_store, storage_ptr_global, frame.allocated_ptr());
    return Outcome::initialized;
}
} // namespace collision_instance_storage
} // namespace halo2::native_collision_instance_storage
