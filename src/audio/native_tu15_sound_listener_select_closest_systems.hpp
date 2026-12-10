#pragma once
// Native TU1.5 closest sound listener selector (12A810).
// For non-spatial sounds ((sound[3] & 0xF) != 1), selects the first valid local
// player slot in [0x4F54F0]+0x0C with distance 0.0f. For spatial sounds, scans
// the 4 listener slots at [0x4F2C50]+0x8E (stride 0x48), evaluates squared
// distance (12A930), checks acoustic audibility (2287B0) with normalized
// distance sqrt(best_sq)/max_dist, applies range cutoff unless flags bit 8/11
// forces always-audible (with local-player fallback), writes *out_dist if
// non-null, and returns the selected listener index or -1.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_listener_select_closest {

inline constexpr std::uint32_t players_globals_ptr_global = 0x4f54f0u;
inline constexpr std::uint32_t sound_globals_ptr_global = 0x4f2c50u;
inline constexpr std::uint32_t far_distance_sentinel_global = 0x45695cu;

inline constexpr std::uint32_t local_players_offset = 0x0cu;
inline constexpr std::uint32_t max_local_players = 4u;
inline constexpr std::uint32_t listener_active_offset = 0x8eu;
inline constexpr std::uint32_t listener_stride = 0x48u;
inline constexpr std::uint32_t invalid_listener = 0xffffffffu;
inline constexpr std::uint32_t stack_cleanup_bytes = 12u;

struct SoundHeaderLayout {
    std::uint16_t flags;
    std::uint8_t pad_02;
    std::uint8_t spatial_byte;
};
static_assert(offsetof(SoundHeaderLayout, flags) == 0x00u);
static_assert(offsetof(SoundHeaderLayout, spatial_byte) == 0x03u);

struct sound_listener_select_closest {
    enum class Access : unsigned {
        arg_sound_read,
        spatial_byte_read,
        nonspatial_players_read,
        nonspatial_slot_read,
        far_dist_read,
        sound_globals_read,
        init_best_sq_write,
        listener_active_read,
        final_best_sq_write,
        best_sq_fld_read,
        best_dist_spill_write,
        max_dist_div_read,
        norm_dist_arg_write,
        sound_flags_read,
        max_dist_cutoff_read,
        fallback_players_read,
        fallback_slot_read,
        best_dist_reload,
        out_dist_ptr_read,
        out_dist_write,
    };

    enum class Outcome : unsigned {
        non_spatial_found,
        non_spatial_none,
        spatial_within_range,
        spatial_out_of_range,
        spatial_occluded_fallback,
        spatial_always_audible_kept,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.prologue_push_ebx_ebp();
        const std::uint32_t sound = memory.load32(arg_sound_read, frame.esp_off(0x0cu));
        const std::uint32_t spatial_raw = memory.load8(
            spatial_byte_read, sound + offsetof(SoundHeaderLayout, spatial_byte));

        Outcome outcome = Outcome::non_spatial_none;
        if (!frame.is_spatial_sound(spatial_raw)) {
            const std::uint32_t players = memory.load32(nonspatial_players_read, players_globals_ptr_global);
            std::uint32_t slot_ptr = frame.init_nonspatial_scan(players);
            bool found = false;
            for (std::uint32_t i = 0u; i < max_local_players; ++i) {
                const std::uint32_t slot = memory.load32(nonspatial_slot_read, slot_ptr);
                if (frame.is_valid_player_slot(slot)) {
                    frame.select_nonspatial_slot(i);
                    found = true;
                    break;
                }
                slot_ptr = frame.advance_player_scan(slot_ptr);
            }
            if (!found) {
                frame.zero_xmm0_nonspatial_none();
            }
            outcome = found ? Outcome::non_spatial_found : Outcome::non_spatial_none;
        } else {
            (void)memory.load32(far_dist_read, far_distance_sentinel_global);
            frame.push_esi_edi();
            const std::uint32_t globals = memory.load32(sound_globals_read, sound_globals_ptr_global);
            frame.init_best_dist_and_zero_esi();
            memory.store32(init_best_sq_write, frame.esp_off(0x14u), frame.xmm4_bits());
            std::uint32_t active_ptr = frame.init_listener_active_ptr(globals);

            for (std::uint32_t i = 0u; i < max_local_players; ++i) {
                const std::uint32_t active = memory.load8(listener_active_read, active_ptr);
                if (frame.is_listener_active(active)) {
                    frame.call_squared_distance(sound, i);
                    frame.update_best_if_closer(i);
                }
                active_ptr = frame.advance_listener_scan(active_ptr);
            }

            memory.store32(final_best_sq_write, frame.esp_off(0x14u), frame.xmm4_bits());
            const std::uint32_t best_sq = memory.load32(best_sq_fld_read, frame.esp_off(0x14u));
            const std::uint32_t best_dist_bits = frame.x87_sqrt_and_push_arg_slot(best_sq, sound);
            memory.store32(best_dist_spill_write, frame.esp_off(0x18u), best_dist_bits);
            const std::uint32_t max_dist_div = memory.load32(max_dist_div_read, frame.esp_off(0x1cu));
            const std::uint32_t norm_bits = frame.x87_div_spill_pop(max_dist_div);
            memory.store32(norm_dist_arg_write, frame.esp_off(0x00u), norm_bits);
            const bool occluded = frame.call_audible_check_and_pop_esi_edi();

            frame.zero_eax_before_flags();
            const std::uint32_t sflags = memory.load16(
                sound_flags_read, sound + offsetof(SoundHeaderLayout, flags));
            if (frame.requires_range_cutoff(sflags)) {
                (void)memory.load32(max_dist_cutoff_read, frame.esp_off(0x10u));
                if (frame.is_beyond_max_dist_sq()) {
                    frame.reject_beyond_range();
                    outcome = Outcome::spatial_out_of_range;
                } else {
                    (void)memory.load32(best_dist_reload, frame.esp_off(0x0cu));
                    outcome = Outcome::spatial_within_range;
                }
            } else {
                if (frame.is_best_invalid()) {
                    const std::uint32_t players = memory.load32(fallback_players_read, players_globals_ptr_global);
                    std::uint32_t slot_ptr = frame.init_fallback_scan(players);
                    for (std::uint32_t i = 0u; i < max_local_players; ++i) {
                        const std::uint32_t slot = memory.load32(fallback_slot_read, slot_ptr);
                        if (frame.is_valid_player_slot(slot)) {
                            frame.select_fallback_slot(i);
                            break;
                        }
                        slot_ptr = frame.advance_player_scan(slot_ptr);
                    }
                    outcome = Outcome::spatial_occluded_fallback;
                } else {
                    outcome = occluded ? Outcome::spatial_occluded_fallback : Outcome::spatial_always_audible_kept;
                }
                (void)memory.load32(best_dist_reload, frame.esp_off(0x0cu));
            }
        }

        const std::uint32_t out_ptr = memory.load32(out_dist_ptr_read, frame.esp_off(0x14u));
        if (frame.test_nonnull_out_ptr(out_ptr)) {
            memory.store32(out_dist_write, out_ptr, frame.xmm0_bits());
        }
        frame.finish();
        return outcome;
    }
};

} // namespace halo2::native_sound_listener_select_closest
