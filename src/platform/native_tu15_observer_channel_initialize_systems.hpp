#pragma once
// Native game logic for observer channel initializer, 88470.
// Populates an observer channel descriptor at EAX from three stack parameters,
// a 12-byte vector at ECX, a 6-byte endpoint identifier at EDX, and the owning
// session pointer in ESI, configures the mode-dependent flag at +0x25 (1 when
// session->mode is 3 or 5, else 0), sets +0x28 to NONE (-1), and invokes the
// sub-channel initializer at 0x14FB60 with EDX = channel + 0x2C.
#include <cstddef>
#include <cstdint>

namespace halo2::native_observer_channel_initialize {

inline constexpr std::uint32_t session_mode_three = 3u;
inline constexpr std::uint32_t session_mode_five = 5u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t subchannel_init_target = 0x14fb60u;

struct ObserverChannel {
    std::uint32_t peer_index;
    std::uint32_t peer_datum;
    std::uint32_t policy_flags;
    std::uint32_t identity_words[3];
    std::uint32_t endpoint_lo;
    std::uint16_t endpoint_hi;
    std::uint16_t pad_1e;
    std::uint32_t session_ptr;
    std::uint8_t connected_flag;
    std::uint8_t local_mode_flag;
    std::uint16_t pad_26;
    std::uint32_t channel_handle;
    std::uint32_t subchannel_start;
};
static_assert(offsetof(ObserverChannel, peer_index) == 0x00u);
static_assert(offsetof(ObserverChannel, peer_datum) == 0x04u);
static_assert(offsetof(ObserverChannel, policy_flags) == 0x08u);
static_assert(offsetof(ObserverChannel, identity_words) == 0x0cu);
static_assert(offsetof(ObserverChannel, endpoint_lo) == 0x18u);
static_assert(offsetof(ObserverChannel, endpoint_hi) == 0x1cu);
static_assert(offsetof(ObserverChannel, session_ptr) == 0x20u);
static_assert(offsetof(ObserverChannel, connected_flag) == 0x24u);
static_assert(offsetof(ObserverChannel, local_mode_flag) == 0x25u);
static_assert(offsetof(ObserverChannel, channel_handle) == 0x28u);
static_assert(offsetof(ObserverChannel, subchannel_start) == 0x2cu);

struct SessionHeader {
    std::uint32_t pad_00[2];
    std::uint32_t session_mode;
};
static_assert(offsetof(SessionHeader, session_mode) == 0x08u);

namespace observer_channel_initialize {

enum class Access : unsigned {
    arg0_read,
    channel_arg0_write,
    arg1_read,
    channel_arg1_write,
    arg2_read,
    channel_arg2_write,
    identity_word0_read,
    channel_identity0_write,
    identity_word1_read,
    channel_identity1_write,
    identity_word2_read,
    channel_identity2_write,
    endpoint_lo_read,
    channel_endpoint_lo_write,
    endpoint_hi_read,
    channel_endpoint_hi_write,
    channel_connected_clear,
    channel_session_write,
    session_mode_read,
    channel_local_mode_write,
    channel_handle_reset,
};

enum class Outcome : unsigned {
    mode_three,
    mode_five,
    other_mode,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    frame.save_ebx_edi();
    const std::uint32_t channel = frame.channel_ptr();
    const std::uint32_t identity_src = frame.identity_ptr();
    const std::uint32_t endpoint_src = frame.endpoint_ptr();
    const std::uint32_t session = frame.session_ptr();
    const std::uint32_t esp_after_push = frame.current_esp();

    const std::uint32_t arg0 = memory.load32(Access::arg0_read, esp_after_push + 0x0cu);
    memory.store32(Access::channel_arg0_write, channel + offsetof(ObserverChannel, peer_index), arg0);

    const std::uint32_t arg1 = memory.load32(Access::arg1_read, esp_after_push + 0x10u);
    memory.store32(Access::channel_arg1_write, channel + offsetof(ObserverChannel, peer_datum), arg1);

    const std::uint32_t arg2 = memory.load32(Access::arg2_read, esp_after_push + 0x14u);
    memory.store32(Access::channel_arg2_write, channel + offsetof(ObserverChannel, policy_flags), arg2);

    const std::uint32_t id0 = memory.load32(Access::identity_word0_read, identity_src + 0x00u);
    const std::uint32_t id_dst = frame.set_identity_dest(channel + offsetof(ObserverChannel, identity_words));
    memory.store32(Access::channel_identity0_write, id_dst + 0x00u, id0);

    const std::uint32_t id1 = memory.load32(Access::identity_word1_read, identity_src + 0x04u);
    memory.store32(Access::channel_identity1_write, id_dst + 0x04u, id1);

    const std::uint32_t id2 = memory.load32(Access::identity_word2_read, identity_src + 0x08u);
    memory.store32(Access::channel_identity2_write, id_dst + 0x08u, id2);

    const std::uint32_t ep_lo = memory.load32(Access::endpoint_lo_read, endpoint_src + 0x00u);
    const std::uint32_t ep_dst = frame.set_endpoint_dest(channel + offsetof(ObserverChannel, endpoint_lo));
    memory.store32(Access::channel_endpoint_lo_write, ep_dst + 0x00u, ep_lo);

    const std::uint32_t ep_hi = memory.load16(Access::endpoint_hi_read, endpoint_src + 0x04u);
    memory.store16(Access::channel_endpoint_hi_write, ep_dst + 0x04u, ep_hi);

    memory.store8(Access::channel_connected_clear, channel + offsetof(ObserverChannel, connected_flag), 0u);
    memory.store32(Access::channel_session_write, channel + offsetof(ObserverChannel, session_ptr), session);

    const std::uint32_t mode = memory.load32(Access::session_mode_read, session + offsetof(SessionHeader, session_mode));
    const bool is_mode_three = frame.compare_mode_and_restore_regs(mode, session_mode_three);

    Outcome outcome;
    if (is_mode_three) {
        frame.clear_mode_flag_reg();
        outcome = Outcome::mode_three;
    } else if (frame.compare_mode_five(mode, session_mode_five)) {
        frame.clear_mode_flag_reg();
        outcome = Outcome::mode_five;
    } else {
        frame.set_mode_flag_one();
        outcome = Outcome::other_mode;
    }

    const std::uint8_t local_mode_byte = frame.invert_flag_and_prepare_subchannel(channel + offsetof(ObserverChannel, subchannel_start));
    memory.store8(Access::channel_local_mode_write, channel + offsetof(ObserverChannel, local_mode_flag), local_mode_byte);
    memory.store32(Access::channel_handle_reset, channel + offsetof(ObserverChannel, channel_handle), invalid_handle);
    frame.call_subchannel_init(subchannel_init_target);
    frame.finish();
    return outcome;
}

} // namespace observer_channel_initialize
} // namespace halo2::native_observer_channel_initialize
