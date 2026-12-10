#pragma once
// Native TU1.5 geometry cache pressure flush pass (130F90).
// Checks cache pressure thresholds during campaign play, optionally displays a
// HUD notification string for the first local player, flushes the geometry
// cache, and updates flush cooldown/timestamp state.
#include <cstddef>
#include <cstdint>

namespace halo2::native_geom_cache_pressure_flush {

inline constexpr std::uint32_t kFeatureEnabledAddr = 0x48c754u;
inline constexpr std::uint32_t kPressurePendingAddr = 0x4f2d80u;
inline constexpr std::uint32_t kCooldownFramesAddr = 0x4f2d70u;
inline constexpr std::uint32_t kFlushCounterAddr = 0x4f2d74u;
inline constexpr std::uint32_t kLastFlushMsAddr = 0x4f2d7cu;
inline constexpr std::uint32_t kCacheTablePtrAddr = 0x4f2d6cu;
inline constexpr std::uint32_t kCinematicStatePtrAddr = 0x51df50u;
inline constexpr std::uint32_t kGameModeGlobalsPtrAddr = 0x4f3218u;
inline constexpr std::uint32_t kPlayerMappingPtrAddr = 0x4f54f0u;
inline constexpr std::uint32_t kHudGlobalsPtrAddr = 0x51df94u;
inline constexpr std::uint32_t kReclaimThresholdAddr = 0x46a140u;

inline constexpr std::uint32_t kStackFrameSize = 0x200u;
inline constexpr std::uint32_t kStringBufStackOff = 0xcu;
inline constexpr std::uint32_t kCampaignGameMode = 0x1u;
inline constexpr std::uint32_t kMinFlushIntervalMs = 0xea60u;
inline constexpr std::uint32_t kReclaimAgeWindow = 0x5u;
inline constexpr std::uint32_t kMaxLocalPlayers = 0x4u;
inline constexpr std::uint32_t kInvalidDatum = 0xffffffffu;
inline constexpr std::uint32_t kNoticeStringId = 0xf0006a3u;
inline constexpr std::uint32_t kResetCooldownFrames = 0x3u;

inline constexpr std::uint32_t kGameOptionQueryTarget = 0x13b2e0u;
inline constexpr std::uint32_t kDifficultyRangeTarget = 0x13b320u;
inline constexpr std::uint32_t kSystemMillisecondsTarget = 0x33b590u;
inline constexpr std::uint32_t kReclaimableBytesTarget = 0x140430u;
inline constexpr std::uint32_t kPreNoticeHookTarget = 0x25acb2u;
inline constexpr std::uint32_t kResolveStringTarget = 0x1a9d90u;
inline constexpr std::uint32_t kPostHudNoticeTarget = 0x25aaf1u;
inline constexpr std::uint32_t kFlushCacheTarget = 0x130bd0u;

struct CinematicState {
    std::byte pad0[0x5];
    std::uint8_t active;
};
static_assert(offsetof(CinematicState, active) == 0x5u);

struct GameModeGlobals {
    std::byte pad0[0x8];
    std::uint32_t mode;
};
static_assert(offsetof(GameModeGlobals, mode) == 0x8u);

struct GeomCacheTable {
    std::byte pad0[0x30];
    std::uint32_t total_bytes;
};
static_assert(offsetof(GeomCacheTable, total_bytes) == 0x30u);

struct PlayerMappingGlobals {
    std::byte pad0[0xc];
    std::uint32_t local_player_handles[kMaxLocalPlayers];
};
static_assert(offsetof(PlayerMappingGlobals, local_player_handles) == 0xcu);

struct HudGlobals {
    std::byte pad0[0x3fc];
    std::uint32_t string_table_handle;
};
static_assert(offsetof(HudGlobals, string_table_handle) == 0x3fcu);

struct geom_cache_pressure_flush {
    enum class Access : unsigned {
        feature_enabled_read,
        pressure_pending_read,
        cooldown_frames_read,
        cinematic_ptr_read,
        cinematic_active_read,
        game_mode_ptr_read,
        game_mode_read,
        last_flush_ms_read,
        cache_table_ptr_read,
        cache_total_bytes_read,
        reclaim_threshold_read,
        notice_mode_ptr_read,
        notice_mode_read,
        player_mapping_ptr_read,
        local_player_handle_read,
        hud_globals_ptr_read,
        string_buf_init_write,
        hud_string_table_read,
        flush_counter_write,
        cooldown_reset_write,
        last_flush_ms_write,
        clear_pressure_pending_write,
    };

    enum class Outcome : unsigned {
        feature_disabled,
        no_pressure_flag,
        cooldown_active,
        cinematic_active,
        game_option_inactive,
        not_campaign_mode,
        difficulty_blocked,
        interval_too_short,
        reclaimable_sufficient,
        flushed_without_notice,
        flushed_with_notice_no_string,
        flushed_with_notice_and_string,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        const std::uint8_t enabled = memory.load8(Access::feature_enabled_read, kFeatureEnabledAddr);
        abi.alloc_stack_frame(kStackFrameSize);
        if (!abi.is_nonzero8(enabled)) {
            abi.finish_no_clear(kStackFrameSize);
            return Outcome::feature_disabled;
        }
        const std::uint8_t pending = memory.load8(Access::pressure_pending_read, kPressurePendingAddr);
        if (!abi.is_nonzero8(pending)) {
            abi.finish_no_clear(kStackFrameSize);
            return Outcome::no_pressure_flag;
        }
        const std::uint32_t cooldown = memory.load32(Access::cooldown_frames_read, kCooldownFramesAddr);
        if (abi.is_positive32(cooldown)) {
            memory.store8(Access::clear_pressure_pending_write, kPressurePendingAddr, 0u);
            abi.finish_no_clear(kStackFrameSize);
            return Outcome::cooldown_active;
        }
        const std::uint32_t cin = memory.load32(Access::cinematic_ptr_read, kCinematicStatePtrAddr);
        if (abi.is_nonzero32(cin)) {
            const std::uint8_t cin_active = memory.load8(Access::cinematic_active_read, cin + offsetof(CinematicState, active));
            if (abi.is_nonzero8(cin_active)) {
                memory.store8(Access::clear_pressure_pending_write, kPressurePendingAddr, 0u);
                abi.finish_no_clear(kStackFrameSize);
                return Outcome::cinematic_active;
            }
        }
        if (!abi.query_game_option(kGameOptionQueryTarget)) {
            memory.store8(Access::clear_pressure_pending_write, kPressurePendingAddr, 0u);
            abi.finish_no_clear(kStackFrameSize);
            return Outcome::game_option_inactive;
        }
        const std::uint32_t gm_ptr = memory.load32(Access::game_mode_ptr_read, kGameModeGlobalsPtrAddr);
        const std::uint32_t mode = memory.load32(Access::game_mode_read, gm_ptr + offsetof(GameModeGlobals, mode));
        if (!abi.push_edi_and_is_campaign(mode, kCampaignGameMode)) {
            abi.pop_edi();
            memory.store8(Access::clear_pressure_pending_write, kPressurePendingAddr, 0u);
            abi.finish_no_clear(kStackFrameSize);
            return Outcome::not_campaign_mode;
        }
        if (abi.query_difficulty_blocked(kDifficultyRangeTarget)) {
            abi.pop_edi();
            memory.store8(Access::clear_pressure_pending_write, kPressurePendingAddr, 0u);
            abi.finish_no_clear(kStackFrameSize);
            return Outcome::difficulty_blocked;
        }
        const std::uint32_t now_ms = abi.push_ebp_and_query_ms(kSystemMillisecondsTarget);
        const std::uint32_t last_ms = memory.load32(Access::last_flush_ms_read, kLastFlushMsAddr);
        if (abi.is_nonzero32(last_ms) && abi.is_interval_short(now_ms, last_ms, kMinFlushIntervalMs)) {
            abi.pop_ebp_edi();
            memory.store8(Access::clear_pressure_pending_write, kPressurePendingAddr, 0u);
            abi.finish_no_clear(kStackFrameSize);
            return Outcome::interval_too_short;
        }
        const std::uint32_t ctable = memory.load32(Access::cache_table_ptr_read, kCacheTablePtrAddr);
        abi.push_esi();
        const std::uint32_t total_bytes = memory.load32(Access::cache_total_bytes_read, ctable + offsetof(GeomCacheTable, total_bytes));
        const std::uint32_t reclaim_bytes = abi.query_reclaimable_bytes(ctable, kReclaimAgeWindow, kReclaimableBytesTarget);
        abi.compute_reclaim_ratio(total_bytes, reclaim_bytes);
        const std::uint32_t thresh_bits = memory.load32(Access::reclaim_threshold_read, kReclaimThresholdAddr);
        if (abi.is_reclaimable_sufficient(thresh_bits)) {
            abi.pop_esi_ebp_edi();
            memory.store8(Access::clear_pressure_pending_write, kPressurePendingAddr, 0u);
            abi.finish_no_clear(kStackFrameSize);
            return Outcome::reclaimable_sufficient;
        }
        const std::uint32_t notice_gm = memory.load32(Access::notice_mode_ptr_read, kGameModeGlobalsPtrAddr);
        const std::uint32_t notice_mode = memory.load32(Access::notice_mode_read, notice_gm + offsetof(GameModeGlobals, mode));
        Outcome out = Outcome::flushed_without_notice;
        if (abi.is_mode_equal_edi(notice_mode)) {
            abi.call_pre_notice_hook(kPreNoticeHookTarget);
            const std::uint32_t pmap = memory.load32(Access::player_mapping_ptr_read, kPlayerMappingPtrAddr);
            std::uint32_t slot_ptr = abi.init_local_player_scan(pmap, offsetof(PlayerMappingGlobals, local_player_handles));
            for (;;) {
                const std::uint32_t p_handle = memory.load32(Access::local_player_handle_read, slot_ptr);
                if (!abi.is_equal32(p_handle, kInvalidDatum)) {
                    abi.select_current_local_player();
                    break;
                }
                if (!abi.advance_local_player_scan(kMaxLocalPlayers, slot_ptr)) break;
            }
            const std::uint32_t hud = memory.load32(Access::hud_globals_ptr_read, kHudGlobalsPtrAddr);
            const bool has_hud = abi.is_nonzero32(hud);
            memory.store16(Access::string_buf_init_write, abi.esp_val() + kStringBufStackOff, 0u);
            bool resolved_string = false;
            if (has_hud) {
                const std::uint32_t str_tbl = memory.load32(Access::hud_string_table_read, hud + offsetof(HudGlobals, string_table_handle));
                if (!abi.is_equal32(str_tbl, kInvalidDatum)) {
                    abi.resolve_notice_string(kStringBufStackOff, kNoticeStringId, kResolveStringTarget);
                    resolved_string = true;
                }
            }
            abi.post_hud_notice(kStringBufStackOff, kPostHudNoticeTarget);
            out = resolved_string ? Outcome::flushed_with_notice_and_string : Outcome::flushed_with_notice_no_string;
        }
        abi.flush_cache(kFlushCacheTarget);
        memory.store32(Access::flush_counter_write, kFlushCounterAddr, 0u);
        memory.store32(Access::cooldown_reset_write, kCooldownFramesAddr, kResetCooldownFrames);
        memory.store32(Access::last_flush_ms_write, kLastFlushMsAddr, now_ms);
        abi.pop_esi_ebp_edi();
        memory.store8(Access::clear_pressure_pending_write, kPressurePendingAddr, 0u);
        abi.finish_no_clear(kStackFrameSize);
        return out;
    }
};

} // namespace halo2::native_geom_cache_pressure_flush
