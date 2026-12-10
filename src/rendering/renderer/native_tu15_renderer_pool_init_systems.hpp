#pragma once
// Native TU1.5 renderer pool initializer, entered at 1C7F0
// (source_renderer_pool_tu15_generated.cpp): zeroes renderer pool global state
// (0x52DF98..0x52DFCC), allocates a 0x180-byte pool descriptor via the
// allocator vtable at [0x474CB8], initializes the memory pool via 13FC50, and
// stores the pool handle in 0x494328.
//
//   renderer_pool_init::initialize   1C7F0() -> void
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstdint>

namespace halo2::native_renderer_pool_init {

inline constexpr std::uint32_t pool_allocator_global = 0x474cb8u;
inline constexpr std::uint32_t renderer_pool_handle_global = 0x494328u;
inline constexpr std::uint32_t pool_name_string_addr = 0x45c468u;
inline constexpr std::uint32_t pool_lock_fn_addr = 0x1c7d0u;
inline constexpr std::uint32_t pool_unlock_fn_addr = 0x25bcb0u;
inline constexpr std::uint32_t memory_pool_init_target = 0x13fc50u;
inline constexpr std::uint32_t pool_descriptor_bytes = 0x180u;
inline constexpr std::uint32_t pool_element_bytes = 0x88u;
inline constexpr std::uint32_t pool_alignment_arg = 0x8u;

inline constexpr std::uint32_t state_slot_a0 = 0x52df98u;
inline constexpr std::uint32_t state_slot_a1 = 0x52df9cu;
inline constexpr std::uint32_t state_slot_a2 = 0x52dfa0u;
inline constexpr std::uint32_t state_slot_a3 = 0x52dfa4u;
inline constexpr std::uint32_t state_slot_b0 = 0x52dfa8u;
inline constexpr std::uint32_t state_slot_b1 = 0x52dfacu;
inline constexpr std::uint32_t state_slot_b2 = 0x52dfb0u;
inline constexpr std::uint32_t state_slot_b3 = 0x52dfb4u;
inline constexpr std::uint32_t state_flag_0 = 0x52dfc0u;
inline constexpr std::uint32_t state_dword_0 = 0x52dfc4u;
inline constexpr std::uint32_t state_dword_1 = 0x52dfc8u;
inline constexpr std::uint32_t state_flag_1 = 0x52dfccu;

namespace renderer_pool_init {
enum class Access {
    clear_b0,
    clear_a0,
    clear_b1,
    clear_b2,
    clear_a1,
    clear_a2,
    clear_b3,
    allocator_ptr,
    clear_flag0,
    clear_dword0,
    clear_dword1,
    clear_flag1,
    clear_a3,
    allocator_vtable,
    allocator_fn,
    store_pool_handle,
};

enum class Outcome {
    initialized,
};

template<class Memory, class Frame>
Outcome initialize(Memory &memory, Frame &frame) {
    using enum Access;
    frame.zero_ecx();
    memory.store32(clear_b0, state_slot_b0, 0u);
    frame.zero_eax_push_ebx();
    memory.store32(clear_a0, state_slot_a0, 0u);
    memory.store32(clear_b1, state_slot_b1, 0u);
    memory.store32(clear_b2, state_slot_b2, 0u);
    memory.store32(clear_a1, state_slot_a1, 0u);
    frame.push_esi_zero_ebx();
    memory.store32(clear_a2, state_slot_a2, 0u);
    memory.store32(clear_b3, state_slot_b3, 0u);

    const std::uint32_t alloc = memory.load32(allocator_ptr, pool_allocator_global);
    frame.push_edi();
    memory.store8(clear_flag0, state_flag_0, 0u);
    memory.store32(clear_dword0, state_dword_0, 0u);
    memory.store32(clear_dword1, state_dword_1, 0u);
    memory.store8(clear_flag1, state_flag_1, 0u);
    memory.store32(clear_a3, state_slot_a3, 0u);

    const std::uint32_t vtable = memory.load32(allocator_vtable, alloc);
    frame.prepare_alloc_call(alloc);
    const std::uint32_t alloc_fn = memory.load32(allocator_fn, vtable);
    const std::uint32_t pool = frame.call_alloc(alloc_fn);

    frame.call_init_pool(pool);
    frame.pop_edi();
    memory.store32(store_pool_handle, renderer_pool_handle_global, pool);
    frame.epilogue();
    return Outcome::initialized;
}
} // namespace renderer_pool_init
} // namespace halo2::native_renderer_pool_init
