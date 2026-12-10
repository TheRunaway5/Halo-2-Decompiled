#pragma once
// Native TU1.5 network session player bitmask clearing (6A9A0).
// Resets a departing player's session slot and iterates active peers via 6A890,
// clearing the player's bit from each active peer's player bitmask.
#include <cstddef>
#include <cstdint>

namespace halo2::native_net_session_clear_player_mask {

inline constexpr std::uint32_t kStackFrameSize = 0xcu;
inline constexpr std::uint32_t kPlayerIndexMask = 0xffffu;
inline constexpr std::uint32_t kPlayerSlotStride = 0x88u;
inline constexpr std::uint32_t kPlayerSlotsOffset = 0x80u;
inline constexpr std::uint32_t kPeerIterLimit = 0x14u;
inline constexpr std::uint32_t kInvalidSlot = 0xffffffffu;
inline constexpr std::uint32_t kPeerPtrStackOff = 0x10u;
inline constexpr std::uint32_t kIterCursorStackOff = 0x18u; // before push -> esp+0x18; after push -> esp+0x18 is iter limit
inline constexpr std::uint32_t kNextPeerTarget = 0x6a890u;

struct SessionPlayerSlot {
    std::uint32_t field_00;
    std::uint32_t field_04;
    std::uint32_t field_08;
    std::byte pad0[0x14];
    std::uint32_t field_20;
};
static_assert(offsetof(SessionPlayerSlot, field_00) == 0x0u);
static_assert(offsetof(SessionPlayerSlot, field_04) == 0x4u);
static_assert(offsetof(SessionPlayerSlot, field_08) == 0x8u);
static_assert(offsetof(SessionPlayerSlot, field_20) == 0x20u);

struct SessionPeerEntry {
    std::byte pad0[0x3c];
    std::uint32_t connection_handle;
    std::byte pad1[0x35];
    std::uint8_t active;
    std::byte pad2[0x6];
    std::uint32_t player_mask;
};
static_assert(offsetof(SessionPeerEntry, connection_handle) == 0x3cu);
static_assert(offsetof(SessionPeerEntry, active) == 0x75u);
static_assert(offsetof(SessionPeerEntry, player_mask) == 0x7cu);

struct net_session_clear_player_mask {
    enum class Access : unsigned {
        slot_field20_write,
        iter_cursor_init_write,
        slot_field00_write,
        slot_field04_write,
        slot_field08_write,
        iter_limit_write,
        peer_ptr_read,
        peer_conn_read,
        peer_active_read,
        peer_mask_read,
        peer_mask_write,
    };

    enum class Outcome : unsigned {
        no_peers,
        peers_all_skipped,
        cleared_peer_masks,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        const std::uint32_t slot_ptr = abi.prologue_and_locate_slot(
            kStackFrameSize, kPlayerIndexMask, kPlayerSlotStride, kPlayerSlotsOffset);
        memory.store32(Access::slot_field20_write, slot_ptr + offsetof(SessionPlayerSlot, field_20), 0u);
        memory.store32(Access::iter_cursor_init_write, abi.esp_val() + kIterCursorStackOff, 0u);
        abi.prepare_first_peer_iter(kInvalidSlot, kPeerPtrStackOff, kIterCursorStackOff);
        memory.store32(Access::slot_field00_write, slot_ptr + offsetof(SessionPlayerSlot, field_00), kInvalidSlot);
        memory.store32(Access::slot_field04_write, slot_ptr + offsetof(SessionPlayerSlot, field_04), kInvalidSlot);
        memory.store32(Access::slot_field08_write, slot_ptr + offsetof(SessionPlayerSlot, field_08), kInvalidSlot);
        memory.store32(Access::iter_limit_write, abi.esp_val() + kIterCursorStackOff, kPeerIterLimit);

        if (!abi.next_peer_initial(kNextPeerTarget)) {
            abi.finish(kStackFrameSize);
            return Outcome::no_peers;
        }
        bool cleared_any = false;
        for (;;) {
            const std::uint32_t peer = memory.load32(Access::peer_ptr_read, abi.esp_val() + kPeerPtrStackOff);
            const std::uint32_t conn = memory.load32(Access::peer_conn_read, peer + offsetof(SessionPeerEntry, connection_handle));
            if (!abi.is_invalid_handle(conn)) {
                const std::uint8_t active = memory.load8(Access::peer_active_read, peer + offsetof(SessionPeerEntry, active));
                if (abi.is_nonzero8(active)) {
                    const std::uint32_t bit = abi.compute_player_bit();
                    const std::uint32_t cur_mask = memory.load32(Access::peer_mask_read, peer + offsetof(SessionPeerEntry, player_mask));
                    const std::uint32_t next_mask = abi.clear_mask_bit(cur_mask, bit);
                    memory.store32(Access::peer_mask_write, peer + offsetof(SessionPeerEntry, player_mask), next_mask);
                    cleared_any = true;
                }
            }
            if (!abi.next_peer_loop(kPeerPtrStackOff, kIterCursorStackOff, kNextPeerTarget)) break;
        }
        abi.finish(kStackFrameSize);
        return cleared_any ? Outcome::cleared_peer_masks : Outcome::peers_all_skipped;
    }
};

} // namespace halo2::native_net_session_clear_player_mask
