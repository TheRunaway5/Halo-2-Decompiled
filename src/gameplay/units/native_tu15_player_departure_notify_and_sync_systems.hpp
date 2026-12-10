#pragma once
// Native TU1.5 player departure/join notification and sync thunk (14EAD0).
// Dispatches player state update (14EBE0), increments the active player mapping
// counter, optionally notifies the network session handler (6A8E0) when live
// and not muted, and tail-calls the game-engine player join hook (15A950).
#include <cstddef>
#include <cstdint>

namespace halo2::native_player_departure_notify_and_sync {

inline constexpr std::uint32_t kPlayerMappingPtrAddr = 0x4f54f0u;
inline constexpr std::uint32_t kNetSessionActiveAddr = 0x4dc040u;
inline constexpr std::uint32_t kNetSessionSuppressedAddr = 0x4dc04bu;
inline constexpr std::uint32_t kNetSessionContextAddr = 0x4dc04cu;

inline constexpr std::uint32_t kApplyPlayerUpdateTarget = 0x14ebe0u;
inline constexpr std::uint32_t kNotifySessionTarget = 0x6a8e0u;
inline constexpr std::uint32_t kGameEngineJoinTailTarget = 0x15a950u;

struct PlayerMappingGlobals {
    std::uint32_t active_player_count;
};
static_assert(offsetof(PlayerMappingGlobals, active_player_count) == 0x0u);

struct player_departure_notify_and_sync {
    enum class Access : unsigned {
        player_mapping_ptr_read,
        net_active_read,
        net_suppressed_read,
        net_context_read,
    };

    enum class Outcome : unsigned {
        tail_dispatched_no_net,
        tail_dispatched_net_suppressed,
        tail_dispatched_net_notified,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        abi.dispatch_player_update(kApplyPlayerUpdateTarget);
        const std::uint32_t pmap = memory.load32(Access::player_mapping_ptr_read, kPlayerMappingPtrAddr);
        abi.increment_active_count_rmw(pmap + offsetof(PlayerMappingGlobals, active_player_count));
        const std::uint8_t active = memory.load8(Access::net_active_read, kNetSessionActiveAddr);
        Outcome out = Outcome::tail_dispatched_no_net;
        if (abi.is_nonzero8(active)) {
            const std::uint8_t suppressed = memory.load8(Access::net_suppressed_read, kNetSessionSuppressedAddr);
            if (!abi.is_nonzero8(suppressed)) {
                const std::uint32_t ctx = memory.load32(Access::net_context_read, kNetSessionContextAddr);
                abi.notify_network_session(ctx, kNotifySessionTarget);
                out = Outcome::tail_dispatched_net_notified;
            } else {
                out = Outcome::tail_dispatched_net_suppressed;
            }
        }
        abi.tail_game_engine_join(kGameEngineJoinTailTarget, out);
        return out;
    }
};

} // namespace halo2::native_player_departure_notify_and_sync
