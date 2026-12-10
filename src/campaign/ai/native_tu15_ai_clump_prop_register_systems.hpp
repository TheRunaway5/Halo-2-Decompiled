#pragma once
// Native game logic for AI clump prop register, 274450.
// Allocates a 16-byte stack descriptor, increments the prop-build recursion
// counter at 0x4EABCC, sets the in-progress guard byte at 0x4EABC8 to 1,
// populates the descriptor via 0x273B70, clears the guard byte, and commits
// the new prop to the clump via direct helper 0x274490.
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_clump_prop_register {

inline constexpr std::uint32_t build_guard_flag_global = 0x4eabc8u;
inline constexpr std::uint32_t build_counter_global = 0x4eabccu;
inline constexpr std::uint32_t descriptor_fill_target = 0x273b70u;
inline constexpr std::uint32_t local_descriptor_bytes = 0x10u;

namespace ai_clump_prop_register {

enum class Access : unsigned {
    build_counter_read,
    build_counter_write,
    build_guard_set_write,
    build_guard_clear_write,
};

enum class Outcome : unsigned {
    registered,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    frame.prologue(local_descriptor_bytes);
    const std::uint32_t counter = memory.load32(Access::build_counter_read, build_counter_global);
    const std::uint32_t next_counter = frame.push_fill_args_and_increment(counter);
    memory.store32(Access::build_counter_write, build_counter_global, next_counter);
    memory.store8(Access::build_guard_set_write, build_guard_flag_global, 1u);
    frame.call_descriptor_fill(descriptor_fill_target);

    frame.prepare_alloc_args();
    memory.store8(Access::build_guard_clear_write, build_guard_flag_global, 0u);
    frame.call_alloc_and_initialize();
    frame.finish(local_descriptor_bytes);
    return Outcome::registered;
}

} // namespace ai_clump_prop_register
} // namespace halo2::native_ai_clump_prop_register
