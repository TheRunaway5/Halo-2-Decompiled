#pragma once
// Native TU1.5 auxiliary object state storage initializer, entered at 10FA30
// (source_aux_object_state and source_object_functions units): bump-allocates
// 0x304 bytes from the game-state arena (base 0x4F2950, offset 0x4F2954),
// invokes 166A80 to validate/register the allocation, publishes the base
// pointer at 0x51DAF4, and clears byte +0x300.
//
//   aux_object_state::initialize   10FA30()
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstdint>

namespace halo2::native_aux_object_state {
using native_object_update::at;

inline constexpr std::uint32_t arena_base_global = 0x4f2950u;
inline constexpr std::uint32_t arena_offset_global = 0x4f2954u;
inline constexpr std::uint32_t arena_limit_global = 0x4f295cu;
inline constexpr std::uint32_t aux_state_ptr_global = 0x51daf4u;
inline constexpr std::uint32_t allocation_size = 0x304u;
inline constexpr std::uint32_t ready_flag_offset = 0x300u;
inline constexpr std::uint32_t arena_check_target = 0x166a80u;

namespace aux_object_state {
enum class Access {
    arena_offset_load,
    arena_base_load,
    arena_offset_store,
    size_slot_store,
    state_ptr_store,
    ready_flag_store,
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
    const std::uint32_t allocated = frame.allocated_ptr();
    memory.store32(state_ptr_store, aux_state_ptr_global, allocated);
    memory.store8(ready_flag_store, at(allocated, ready_flag_offset), 0u);
    return Outcome::initialized;
}
} // namespace aux_object_state
} // namespace halo2::native_aux_object_state
