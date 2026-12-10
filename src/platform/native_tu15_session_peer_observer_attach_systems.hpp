#pragma once
// Native game logic for session peer observer attach, 6A8E0.
// Resolves the peer entry at players_globals->peer_array + (peer_datum & 0xFFFF) * 0x21C,
// reads its local user index at +0x28, selects the channel policy flags from the
// network mode jump table at 0x6A984, optionally resets the local user's director
// camera slot (158240) when user_index != -1, and initializes the peer's observer
// channel at observer_table + 0x80 + peer_index * 0x88 via 88470.
#include <cstddef>
#include <cstdint>

namespace halo2::native_session_peer_observer_attach {

inline constexpr std::uint32_t players_globals_ptr_global = 0x4f54f4u;
inline constexpr std::uint32_t game_options_ptr_global = 0x4f3218u;
inline constexpr std::uint32_t mode_jump_table_base = 0x6a984u;

inline constexpr std::uint32_t peer_entry_stride = 0x21cu;
inline constexpr std::uint32_t observer_channel_base_offset = 0x80u;
inline constexpr std::uint32_t observer_channel_stride = 0x88u;
inline constexpr std::uint32_t peer_index_mask = 0xffffu;
inline constexpr std::uint32_t invalid_local_user = 0xffffu;

inline constexpr std::uint32_t case_zero_target = 0x6a91du;
inline constexpr std::uint32_t case_mask3_target = 0x6a921u;
inline constexpr std::uint32_t case_one_or_five_target = 0x6a92eu;
inline constexpr std::uint32_t case_mask4_target = 0x6a940u;

struct PlayersGlobals {
    std::uint8_t pad_00[0x44];
    std::uint32_t peer_array_base;
};
static_assert(offsetof(PlayersGlobals, peer_array_base) == 0x44u);

struct GameOptionsHeader {
    std::uint8_t pad_00[0x0c];
    std::int8_t network_mode;
};
static_assert(offsetof(GameOptionsHeader, network_mode) == 0x0cu);

struct PeerEntry {
    std::uint32_t pad_00;
    std::uint32_t identity_words[4];
    std::uint32_t endpoint_words[5];
    std::uint16_t local_user_index;
};
static_assert(offsetof(PeerEntry, identity_words) == 0x04u);
static_assert(offsetof(PeerEntry, endpoint_words) == 0x14u);
static_assert(offsetof(PeerEntry, local_user_index) == 0x28u);

namespace session_peer_observer_attach {

enum class Access : unsigned {
    players_globals_read,
    game_options_read,
    network_mode_read,
    arg_peer_datum_read,
    peer_array_base_read,
    peer_local_user_read,
    mode_jump_table_read,
    arg_peer_datum_for_call_read,
    arg_session_table_read,
};

enum class Outcome : unsigned {
    case_zero_no_reset,
    case_zero_with_reset,
    case_mask3_no_reset,
    case_mask3_with_reset,
    case_one_or_five_no_reset,
    case_one_or_five_with_reset,
    case_mask4_no_reset,
    case_mask4_with_reset,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    const std::uint32_t players_globals = memory.load32(Access::players_globals_read, players_globals_ptr_global);
    const std::uint32_t game_options = memory.load32(Access::game_options_read, game_options_ptr_global);
    const std::uint32_t mode_byte = memory.load8(Access::network_mode_read,
        game_options + offsetof(GameOptionsHeader, network_mode));
    (void)mode_byte;

    frame.save_ebx();
    const std::uint32_t peer_datum = memory.load32(Access::arg_peer_datum_read, frame.current_esp() + 0x0cu);
    frame.save_ebp_esi();
    const std::uint32_t peer_array_base = memory.load32(Access::peer_array_base_read,
        players_globals + offsetof(PlayersGlobals, peer_array_base));

    const std::uint32_t peer_entry = frame.compute_peer_entry(peer_datum, peer_array_base, peer_index_mask, peer_entry_stride);
    const std::uint32_t local_user_word = memory.load16(Access::peer_local_user_read,
        peer_entry + offsetof(PeerEntry, local_user_index));
    const std::uint32_t table_index = frame.check_local_user_and_decrement_mode(local_user_word, invalid_local_user);

    const std::uint32_t target = memory.load32(Access::mode_jump_table_read, mode_jump_table_base + table_index * 4u);
    unsigned case_index = 0u;
    switch (target) {
    case case_zero_target:
        frame.select_policy_zero();
        case_index = 0u;
        break;
    case case_mask3_target:
        frame.select_policy_mask3();
        case_index = 1u;
        break;
    case case_one_or_five_target:
        frame.select_policy_one_or_five();
        case_index = 2u;
        break;
    case case_mask4_target:
        frame.select_policy_mask4();
        case_index = 3u;
        break;
    default:
        frame.unbound_target();
        return Outcome::case_zero_no_reset;
    }

    const bool has_local_user = frame.test_has_local_user();
    if (has_local_user) {
        frame.sign_extend_local_user_and_reset_camera();
    }

    const std::uint32_t esp_now = frame.current_esp();
    const std::uint32_t peer_datum_call = memory.load32(Access::arg_peer_datum_for_call_read, esp_now + 0x18u);
    const std::uint32_t session_table = memory.load32(Access::arg_session_table_read, esp_now + 0x14u);
    frame.call_init_observer_channel(peer_datum_call, session_table,
        observer_channel_stride,
        offsetof(PeerEntry, endpoint_words),
        offsetof(PeerEntry, identity_words),
        observer_channel_base_offset);
    frame.finish();

    return static_cast<Outcome>(case_index * 2u + (has_local_user ? 1u : 0u));
}

} // namespace session_peer_observer_attach
} // namespace halo2::native_session_peer_observer_attach
