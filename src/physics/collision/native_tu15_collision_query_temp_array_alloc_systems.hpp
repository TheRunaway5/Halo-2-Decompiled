#pragma once
// Pure domain logic for TU1.5 Havok hkLocalArray stack allocator constructor (2EBBE0).
// Attempts a 16-byte aligned bump allocation from the global thread-local fast stack
// [0x48C938] (+0x8 cursor, +0xC remaining), falling back to virtual alloc (vtable+0x24).
#include <cstdint>

namespace halo2::native_collision_query_temp_array_alloc {

namespace globals {
inline constexpr std::uint32_t kAllocatorPtr = 0x48c938u;
} // namespace globals

inline constexpr std::uint32_t kSehHandler = 0x37e108u;
inline constexpr std::uint32_t kDontDeallocateFlag = 0x80000000u;
inline constexpr std::uint32_t kAlignRound = 0xfu;
inline constexpr std::uint32_t kAlignMask = 0xfffffff0u;
inline constexpr std::uint32_t kVtableFallbackAllocOff = 0x24u;

namespace collision_query_temp_array_alloc {
enum class Outcome : unsigned {
    fast_stack_alloc,
    fallback_virtual_alloc,
};

template<class Port>
Outcome run(Port &port) {
    port.setup_array_header();
    const bool used_fast = port.allocate_buffer();
    port.commit_and_epilogue();
    return used_fast ? Outcome::fast_stack_alloc : Outcome::fallback_virtual_alloc;
}
} // namespace collision_query_temp_array_alloc

} // namespace halo2::native_collision_query_temp_array_alloc
