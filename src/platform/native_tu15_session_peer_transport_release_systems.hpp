#pragma once
// Native game logic for session peer transport release, 6C190.
// Loads the session's active peer transport pointer from [session + 0x1208],
// invokes transport teardown (0x130030), then clears the transport pointer to
// null and resets [session + 0x1204] to NONE (-1).
#include <cstddef>
#include <cstdint>

namespace halo2::native_session_peer_transport_release {

inline constexpr std::uint32_t transport_teardown_target = 0x130030u;
inline constexpr std::uint32_t invalid_peer_index = 0xffffffffu;

struct SessionTransportFields {
    std::uint8_t pad_0000[0x1204];
    std::uint32_t transport_peer_index;
    std::uint32_t transport_ptr;
};
static_assert(offsetof(SessionTransportFields, transport_peer_index) == 0x1204u);
static_assert(offsetof(SessionTransportFields, transport_ptr) == 0x1208u);

namespace session_peer_transport_release {

enum class Access : unsigned {
    transport_ptr_read,
    transport_ptr_clear,
    transport_peer_index_reset,
};

enum class Outcome : unsigned {
    released,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    frame.save_esi();
    const std::uint32_t session = frame.session_ptr();
    (void)memory.load32(Access::transport_ptr_read,
        session + offsetof(SessionTransportFields, transport_ptr));
    frame.call_transport_teardown(transport_teardown_target);

    const std::uint32_t session_after = frame.session_ptr();
    memory.store32(Access::transport_ptr_clear,
        session_after + offsetof(SessionTransportFields, transport_ptr), 0u);
    memory.store32(Access::transport_peer_index_reset,
        session_after + offsetof(SessionTransportFields, transport_peer_index), invalid_peer_index);
    frame.finish();
    return Outcome::released;
}

} // namespace session_peer_transport_release
} // namespace halo2::native_session_peer_transport_release
