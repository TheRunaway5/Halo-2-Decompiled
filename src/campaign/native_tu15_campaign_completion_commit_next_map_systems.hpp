#pragma once
// Native TU1.5 campaign completion next-map commit handler (191580).
// Copies optional next-map options struct (0x446 dwords) into 0x4F9C78,
// records pending map transition flags and timestamp, and tail-dispatches
// network session sync (5A080) when active in eligible session modes.
#include <cstddef>
#include <cstdint>

namespace halo2::native_campaign_completion_commit_next_map {

struct PendingMapOptionsLayout {
    std::uint32_t game_type;
    std::uint8_t pad0[1];
    std::uint8_t suppressed_flag;
    std::uint8_t pad1[0x264 - 0x6];
    std::uint32_t ui_destination;
};
static_assert(offsetof(PendingMapOptionsLayout, game_type) == 0x0u);
static_assert(offsetof(PendingMapOptionsLayout, suppressed_flag) == 0x5u);
static_assert(offsetof(PendingMapOptionsLayout, ui_destination) == 0x264u);

inline constexpr std::uint32_t kPendingMapDest = 0x4f9c78u;
inline constexpr std::uint32_t kPendingMapIsNullFlag = 0x4f9c6eu;
inline constexpr std::uint32_t kPendingMapReadyFlag = 0x4f9c6du;
inline constexpr std::uint32_t kPendingMapTimestamp = 0x4f9c70u;
inline constexpr std::uint32_t kSessionActiveGlobal = 0x535f00u;
inline constexpr std::uint32_t kSessionModeGlobal = 0x535f04u;
inline constexpr std::uint32_t kTimestampTarget = 0x33b590u;
inline constexpr std::uint32_t kSessionSyncTailTarget = 0x5a080u;

struct campaign_completion_commit_next_map {
    enum class Access : unsigned {
        options_copy_read,
        options_copy_write,
        is_null_flag_write,
        ready_flag_write,
        timestamp_write,
        session_active_read,
        session_mode_read,
        suppressed_flag_read,
        game_type_read,
        ui_destination_read,
    };

    enum class Outcome : unsigned {
        committed_no_sync,
        tail_dispatched_null_options,
        tail_dispatched_non_ui_or_dest,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t options = port.prolog_and_options();
        const bool non_null = port.test_options(options);
        if (non_null) {
            std::uint32_t src = 0u, dst = 0u;
            port.begin_options_copy(options, src, dst);
            const std::uint32_t step4 = port.df_set() ? 0xfffffffcu : 4u;
            for (std::uint32_t i = 0u; i < 0x446u; ++i) {
                const std::uint32_t w = memory.load32(options_copy_read, src);
                memory.store32(options_copy_write, dst, w);
                port.step_movsd(src, dst, step4);
            }
            port.end_options_copy();
        }
        const std::uint8_t is_null = port.set_is_null_al();
        memory.store8(is_null_flag_write, kPendingMapIsNullFlag, is_null);
        memory.store8(ready_flag_write, kPendingMapReadyFlag, 1u);
        const std::uint32_t ts = port.call_timestamp();
        memory.store32(timestamp_write, kPendingMapTimestamp, ts);

        const std::uint8_t active = std::uint8_t(memory.load8(session_active_read, kSessionActiveGlobal));
        if (!port.check_session_active(active)) {
            port.finish_ret();
            return Outcome::committed_no_sync;
        }
        const std::uint32_t mode = memory.load32(session_mode_read, kSessionModeGlobal);
        if (!port.check_session_mode(mode)) {
            port.finish_ret();
            return Outcome::committed_no_sync;
        }
        if (!port.test_options_again(options)) {
            port.tail_dispatch_sync();
            return Outcome::tail_dispatched_null_options;
        }
        const std::uint8_t supp = std::uint8_t(memory.load8(suppressed_flag_read, options + offsetof(PendingMapOptionsLayout, suppressed_flag)));
        if (!port.check_not_suppressed(supp)) {
            port.finish_ret();
            return Outcome::committed_no_sync;
        }
        const std::uint32_t gtype = memory.load32(game_type_read, options + offsetof(PendingMapOptionsLayout, game_type));
        if (!port.is_ui_game_type(gtype)) {
            port.tail_dispatch_sync();
            return Outcome::tail_dispatched_non_ui_or_dest;
        }
        const std::uint32_t uidest = memory.load32(ui_destination_read, options + offsetof(PendingMapOptionsLayout, ui_destination));
        if (port.ui_dest_requires_sync(uidest)) {
            port.tail_dispatch_sync();
            return Outcome::tail_dispatched_non_ui_or_dest;
        }
        port.finish_ret();
        return Outcome::committed_no_sync;
    }
};

} // namespace halo2::native_campaign_completion_commit_next_map
