#pragma once
// Native game logic for session lifecycle state setter, 6C830.
// Transitions a network session's lifecycle state ([session + 0x18] = new_state):
// clears active channel flags/drains channels (6C1C0) when leaving non-paused
// state 3, updates start timestamp ([session + 0x34]) when leaving state 4,
// accumulates elapsed active time ([session + 0x3C]) and optionally tears down
// peer transport (6C190) and increments cycle count ([session + 0x30]) when
// leaving state 3.
#include <cstddef>
#include <cstdint>

namespace halo2::native_session_lifecycle_state_set {

inline constexpr std::uint32_t custom_clock_enabled_global = 0x51d048u;
inline constexpr std::uint32_t custom_clock_ms_global = 0x51d04cu;
inline constexpr std::uint32_t system_milliseconds_target = 0x33b590u;

inline constexpr std::uint32_t state_active = 3u;
inline constexpr std::uint32_t state_paused = 4u;
inline constexpr std::uint32_t mode_client = 3u;
inline constexpr std::uint32_t mode_four = 4u;
inline constexpr std::uint32_t mode_host_five = 5u;
inline constexpr std::uint32_t invalid_peer_index = 0xffffffffu;

struct SessionLifecycle {
    std::uint32_t owner_ptr;
    std::uint32_t transport_ptr;
    std::uint32_t session_mode;
    std::uint8_t pad_0c[0x0c];
    std::uint32_t lifecycle_state;
    std::uint32_t active_start_ms;
    std::uint32_t pad_20;
    std::uint8_t channels_active_flag;
    std::uint8_t secondary_active_flag;
    std::uint16_t pad_26;
    std::uint32_t pad_28;
    std::uint32_t pad_2c;
    std::uint32_t transition_count;
    std::uint32_t state_change_ms;
    std::uint32_t pad_38;
    std::uint32_t accumulated_active_ms;
    std::uint8_t pad_40[0x11c4];
    std::uint32_t transport_peer_index;
};
static_assert(offsetof(SessionLifecycle, session_mode) == 0x08u);
static_assert(offsetof(SessionLifecycle, lifecycle_state) == 0x18u);
static_assert(offsetof(SessionLifecycle, active_start_ms) == 0x1cu);
static_assert(offsetof(SessionLifecycle, channels_active_flag) == 0x24u);
static_assert(offsetof(SessionLifecycle, secondary_active_flag) == 0x25u);
static_assert(offsetof(SessionLifecycle, transition_count) == 0x30u);
static_assert(offsetof(SessionLifecycle, state_change_ms) == 0x34u);
static_assert(offsetof(SessionLifecycle, accumulated_active_ms) == 0x3cu);
static_assert(offsetof(SessionLifecycle, transport_peer_index) == 0x1204u);

namespace session_lifecycle_state_set {

enum class Access : unsigned {
    arg_new_state_read,
    channels_active_read,
    secondary_active_clear,
    session_mode_drain_read,
    channels_active_clear,
    current_state_read,
    clock_flag_state4_read,
    custom_clock_state4_read,
    state_write_state4_custom,
    timestamp_write_state4_custom,
    state_write_state4_system,
    timestamp_write_state4_system,
    session_mode_elapsed_read,
    clock_flag_state3_read,
    active_start_ms_read,
    custom_clock_state3_read,
    accumulated_ms_read,
    accumulated_ms_write,
    session_mode_teardown_read,
    transport_peer_index_read,
    transition_count_read,
    transition_count_write,
    state_write_common,
};

enum class Outcome : unsigned {
    other_state,
    from_paused_custom_clock,
    from_paused_system_clock,
    from_active_to_paused,
    from_active_elapsed_and_count,
    from_active_release_transport,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    frame.save_ebp();
    const std::uint32_t new_state = memory.load32(Access::arg_new_state_read, frame.current_esp() + 8u);
    const bool new_is_paused = frame.compare_new_state_and_save_session(new_state, state_paused);
    const std::uint32_t session = frame.session_ptr();

    if (!new_is_paused) {
        const std::uint32_t channels_active = memory.load8(Access::channels_active_read,
            session + offsetof(SessionLifecycle, channels_active_flag));
        const bool was_active = frame.test_channels_active(channels_active);
        memory.store8(Access::secondary_active_clear,
            session + offsetof(SessionLifecycle, secondary_active_flag), 0u);
        if (was_active) {
            const std::uint32_t mode = memory.load32(Access::session_mode_drain_read,
                session + offsetof(SessionLifecycle, session_mode));
            const bool is_client = frame.compare_mode_equal(mode, mode_client);
            memory.store8(Access::channels_active_clear,
                session + offsetof(SessionLifecycle, channels_active_flag), 0u);
            if (is_client) {
                frame.call_drain_channels();
            }
        }
    }

    const std::uint32_t session_mid = frame.session_ptr();
    const std::uint32_t cur_state = memory.load32(Access::current_state_read,
        session_mid + offsetof(SessionLifecycle, lifecycle_state));
    const auto state_kind = frame.classify_current_state(cur_state, state_active);

    if (state_kind == Frame::StateKind::other) {
        memory.store32(Access::state_write_common,
            session_mid + offsetof(SessionLifecycle, lifecycle_state), frame.new_state_reg());
        frame.finish_common();
        return Outcome::other_state;
    }

    if (state_kind == Frame::StateKind::paused) {
        const std::uint32_t clk_flag = memory.load8(Access::clock_flag_state4_read, custom_clock_enabled_global);
        if (frame.test_clock_flag(clk_flag)) {
            const std::uint32_t now = memory.load32(Access::custom_clock_state4_read, custom_clock_ms_global);
            memory.store32(Access::state_write_state4_custom,
                session_mid + offsetof(SessionLifecycle, lifecycle_state), frame.new_state_reg());
            memory.store32(Access::timestamp_write_state4_custom,
                session_mid + offsetof(SessionLifecycle, state_change_ms), now);
            frame.finish_state4_custom();
            return Outcome::from_paused_custom_clock;
        }
        frame.call_system_clock_state4(system_milliseconds_target);
        const std::uint32_t session_after = frame.session_ptr();
        memory.store32(Access::state_write_state4_system,
            session_after + offsetof(SessionLifecycle, lifecycle_state), frame.new_state_reg());
        memory.store32(Access::timestamp_write_state4_system,
            session_after + offsetof(SessionLifecycle, state_change_ms), frame.eax_reg());
        frame.finish_state4_system();
        return Outcome::from_paused_system_clock;
    }

    // Current state == 3 (active).
    const std::uint32_t mode = memory.load32(Access::session_mode_elapsed_read,
        session_mid + offsetof(SessionLifecycle, session_mode));
    if (!frame.compare_mode_equal(mode, mode_client) && !frame.compare_mode_equal(mode, mode_host_five)) {
        const std::uint32_t clk_flag = memory.load8(Access::clock_flag_state3_read, custom_clock_enabled_global);
        const bool use_custom = frame.test_clock_flag_and_save_esi(clk_flag);
        (void)memory.load32(Access::active_start_ms_read,
            session_mid + offsetof(SessionLifecycle, active_start_ms));
        if (use_custom) {
            (void)memory.load32(Access::custom_clock_state3_read, custom_clock_ms_global);
        } else {
            frame.call_system_clock_state3(system_milliseconds_target);
        }
        const std::uint32_t session_after = frame.session_ptr();
        const std::uint32_t accum = memory.load32(Access::accumulated_ms_read,
            session_after + offsetof(SessionLifecycle, accumulated_active_ms));
        const std::uint32_t updated = frame.accumulate_elapsed(accum);
        memory.store32(Access::accumulated_ms_write,
            session_after + offsetof(SessionLifecycle, accumulated_active_ms), updated);
        frame.restore_esi();
    }

    const std::uint32_t session_post = frame.session_ptr();
    if (frame.compare_new_state_paused(state_paused)) {
        memory.store32(Access::state_write_common,
            session_post + offsetof(SessionLifecycle, lifecycle_state), frame.new_state_reg());
        frame.finish_common();
        return Outcome::from_active_to_paused;
    }

    bool released_transport = false;
    const std::uint32_t mode2 = memory.load32(Access::session_mode_teardown_read,
        session_post + offsetof(SessionLifecycle, session_mode));
    if (frame.test_mode_nonzero(mode2)) {
        bool check_teardown = frame.compare_mode_equal(mode2, mode_client);
        if (!check_teardown) check_teardown = frame.compare_mode_equal(mode2, mode_host_five);
        if (check_teardown &&
            !frame.compare_mode_equal(mode2, mode_four) &&
            !frame.compare_mode_equal(mode2, mode_host_five)) {
            const std::uint32_t peer_idx = memory.load32(Access::transport_peer_index_read,
                session_post + offsetof(SessionLifecycle, transport_peer_index));
            if (frame.check_peer_index_valid(peer_idx, invalid_peer_index)) {
                released_transport = true;
                frame.call_release_transport();
            }
        }
    }

    const std::uint32_t session_end = frame.session_ptr();
    const std::uint32_t count = memory.load32(Access::transition_count_read,
        session_end + offsetof(SessionLifecycle, transition_count));
    const std::uint32_t next_count = frame.increment_transition_count(count);
    memory.store32(Access::transition_count_write,
        session_end + offsetof(SessionLifecycle, transition_count), next_count);
    memory.store32(Access::state_write_common,
        session_end + offsetof(SessionLifecycle, lifecycle_state), frame.new_state_reg());
    frame.finish_common();
    return released_transport ? Outcome::from_active_release_transport : Outcome::from_active_elapsed_and_count;
}

} // namespace session_lifecycle_state_set
} // namespace halo2::native_session_lifecycle_state_set
