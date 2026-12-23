#pragma once
// Pure domain logic for TU1.5 Havok hkLocalArray destructor (2EBC70).
// Unwinds the local buffer from the global fast stack [0x48C938] (or invokes virtual
// deallocate vtable+0x28 when at stack base/mismatch), and frees any heap-grown
// backing array (vtable+0x14) if the dont-deallocate sign bit is clear.
#include <cstdint>

namespace halo2::native_collision_query_temp_array_free {

namespace globals {
inline constexpr std::uint32_t kAllocatorPtr = 0x48c938u;
} // namespace globals

inline constexpr std::uint32_t kSehHandler = 0x37e108u;
inline constexpr std::uint32_t kAlignRound = 0xfu;
inline constexpr std::uint32_t kAlignMask = 0xfffffff0u;
inline constexpr std::uint32_t kCapacityMask = 0x7fffffffu;
inline constexpr std::uint32_t kHeapFreeClassId = 0x12u;
inline constexpr std::uint32_t kVtableStackFreeOff = 0x28u;
inline constexpr std::uint32_t kVtableHeapFreeOff = 0x14u;

namespace collision_query_temp_array_free {
enum class Outcome : unsigned {
    zero_size_no_heap,
    fast_unwind_no_heap,
    virtual_unwind_no_heap,
    fast_unwind_with_heap,
    virtual_unwind_with_heap,
};

template<class Port>
Outcome run(Port &port) {
    const bool non_zero = port.prologue_and_align_size();
    bool virtual_unwind = false;
    if (!non_zero) {
        port.fast_stack_unwind();
    } else if (port.should_virtual_unwind()) {
        port.virtual_stack_unwind();
        virtual_unwind = true;
    } else {
        port.fast_stack_unwind();
    }
    const bool freed_heap = port.maybe_free_heap_buffer();
    port.epilogue();
    if (!non_zero && !freed_heap) return Outcome::zero_size_no_heap;
    if (virtual_unwind) {
        return freed_heap ? Outcome::virtual_unwind_with_heap : Outcome::virtual_unwind_no_heap;
    }
    return freed_heap ? Outcome::fast_unwind_with_heap : Outcome::fast_unwind_no_heap;
}
} // namespace collision_query_temp_array_free

} // namespace halo2::native_collision_query_temp_array_free
