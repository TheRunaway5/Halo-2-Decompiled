#pragma once
// Pure domain logic for TU1.5 portal cluster ring queue enqueue (1769F0).
// Enqueues a 16-bit portal cluster index into a 256-entry ring buffer, wrapping
// the tail cursor back to zero when it reaches capacity.
#include <cstdint>

namespace halo2::native_light_portal_queue_push {

inline constexpr std::uint32_t kTailOffset = 0x4u;
inline constexpr std::uint32_t kEntriesOffset = 0x8u;
inline constexpr std::uint32_t kCapacity = 0x100u;

namespace light_portal_queue_push {
enum class Outcome : unsigned {
    advance_tail,
    wrap_tail,
};

template<class Port>
Outcome enqueue(Port &port) {
    const std::uint32_t old_tail = port.read_tail();
    const std::uint32_t next_tail = old_tail + 1u;
    const bool wrapped = port.write_next_tail(next_tail);
    port.write_entry(old_tail);
    return wrapped ? Outcome::wrap_tail : Outcome::advance_tail;
}
} // namespace light_portal_queue_push

} // namespace halo2::native_light_portal_queue_push
