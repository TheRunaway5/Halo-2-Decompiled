#pragma once
// Native TU1.5 observer next spectator player selector (246F30).
// Scans the players datum array (0x4F54F4) bitmap for an active player other
// than arg0 (self_player) who currently controls a valid unit ([player+0x2C] != -1)
// and (if arg2 != 0) matches arg0's team ([player+0xC0]). Picks the first
// eligible player whose low-16 datum index exceeds (arg1 & 0xFFFF), or wraps to
// the first eligible player found, or falls back to arg1 if none exist.
// Returns the chosen player datum in EAX (stdcall RET 12).
#include <cstddef>
#include <cstdint>

namespace halo2::native_observer_next_player {

inline constexpr std::uint32_t players_datum_array_global = 0x4f54f4u;
inline constexpr std::uint32_t player_record_stride = 0x21cu;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t stack_cleanup_bytes = 12u;

struct PlayersDatumArrayLayout {
    std::byte pad_00[0x24u];
    std::uint32_t datum_size;      // +0x24
    std::byte pad_28[0x10u];
    std::int32_t high_water_count; // +0x38
    std::byte pad_3c[0x08u];
    std::uint32_t data_ptr;        // +0x44
    std::uint32_t bitmap_ptr;      // +0x48
};
static_assert(offsetof(PlayersDatumArrayLayout, datum_size) == 0x24u);
static_assert(offsetof(PlayersDatumArrayLayout, high_water_count) == 0x38u);
static_assert(offsetof(PlayersDatumArrayLayout, data_ptr) == 0x44u);
static_assert(offsetof(PlayersDatumArrayLayout, bitmap_ptr) == 0x48u);

struct PlayerSpectateLayout {
    std::uint16_t salt;         // +0x00
    std::byte pad_02[0x2au];
    std::uint32_t unit_datum;   // +0x2C
    std::byte pad_30[0x90u];
    std::int8_t team_index;     // +0xC0
};
static_assert(offsetof(PlayerSpectateLayout, salt) == 0x00u);
static_assert(offsetof(PlayerSpectateLayout, unit_datum) == 0x2cu);
static_assert(offsetof(PlayerSpectateLayout, team_index) == 0xc0u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct observer_next_player {
    enum class Access : unsigned {
        arg_team_only_init_read,
        players_array_read,
        arg_self_init_read,
        players_data_init_read,
        self_team_read,
        local_team_write,
        local_team_none_write,
        high_water_read,
        bitmap_ptr_read,
        bitmap_word_read,
        datum_size_read,
        players_data_loop_read,
        cand_salt_read,
        arg_self_loop_read,
        cand_unit_read,
        arg_team_only_loop_read,
        cand_team_read,
        local_team_cmp_read,
        arg_cur_target_read,
        fallback_arg_cur_read,
    };

    enum class Outcome : unsigned {
        selected_after_current,
        selected_wrapped_first,
        fallback_none_found,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.push_ecx();
        const std::uint32_t team_only_raw = memory.load8(arg_team_only_init_read, frame.esp_off(0x10u));
        frame.push_ebx_ebp();
        const std::uint32_t arr = memory.load32(players_array_read, players_datum_array_global);
        const bool team_only = frame.setup_and_test_team_only(team_only_raw);

        if (team_only) {
            const std::uint32_t self_d = memory.load32(arg_self_init_read, frame.esp_off(0x18u));
            const std::uint32_t data0 = memory.load32(
                players_data_init_read, at(arr, offsetof(PlayersDatumArrayLayout, data_ptr)));
            const std::uint32_t self_off = frame.scale_self_datum(self_d);
            const std::uint32_t self_team_raw = memory.load8(
                self_team_read, at(self_off + data0, offsetof(PlayerSpectateLayout, team_index)));
            const std::uint32_t self_team = frame.sign_extend_self_team(self_team_raw);
            memory.store32(local_team_write, frame.esp_off(0x10u), self_team);
        } else {
            memory.store32(local_team_none_write, frame.esp_off(0x10u), invalid_datum);
        }

        frame.init_best_neg1();
        bool picked_after = false;

        for (;;) {
            if (!frame.inc_index_nonnegative()) break;
            const std::uint32_t high = memory.load32(
                high_water_read, at(arr, offsetof(PlayersDatumArrayLayout, high_water_count)));
            if (!frame.index_below_high(high)) break;
            const std::uint32_t bmp = memory.load32(
                bitmap_ptr_read, at(arr, offsetof(PlayersDatumArrayLayout, bitmap_ptr)));

            bool found_bit = false;
            for (;;) {
                const std::uint32_t word_addr = frame.prepare_bitmap_probe(bmp);
                const std::uint32_t word = memory.load32(bitmap_word_read, word_addr);
                if (frame.bitmap_bit_set(word)) {
                    found_bit = true;
                    break;
                }
                if (!frame.advance_inner_index(high)) break;
            }
            if (!found_bit || frame.index_is_invalid()) break;

            const std::uint32_t dsize = memory.load32(
                datum_size_read, at(arr, offsetof(PlayersDatumArrayLayout, datum_size)));
            const std::uint32_t data = memory.load32(
                players_data_loop_read, at(arr, offsetof(PlayersDatumArrayLayout, data_ptr)));
            const std::uint32_t entry_off = frame.mul_entry_offset(dsize);
            const std::uint32_t salt = memory.load16(
                cand_salt_read, at(entry_off + data, offsetof(PlayerSpectateLayout, salt)));
            const std::uint32_t self_d = memory.load32(arg_self_loop_read, frame.esp_off(0x18u));
            const std::uint32_t entry = frame.finalize_entry_and_datum(entry_off, data, salt);
            if (frame.datum_equals_self(self_d)) continue;

            const std::uint32_t unit_d = memory.load32(
                cand_unit_read, at(entry, offsetof(PlayerSpectateLayout, unit_datum)));
            if (frame.is_invalid_unit(unit_d)) continue;

            const std::uint32_t team_only_loop = memory.load8(arg_team_only_loop_read, frame.esp_off(0x20u));
            if (frame.test_byte_nonzero(team_only_loop)) {
                const std::uint32_t cand_team_raw = memory.load8(
                    cand_team_read, at(entry, offsetof(PlayerSpectateLayout, team_index)));
                const std::uint32_t saved_team = memory.load32(local_team_cmp_read, frame.esp_off(0x10u));
                if (!frame.cand_team_matches(cand_team_raw, saved_team)) continue;
            }

            if (frame.best_is_none()) {
                frame.set_best_to_cand();
                continue;
            }

            const std::uint32_t cur_target = memory.load32(arg_cur_target_read, frame.esp_off(0x1cu));
            if (frame.cand_index_above_current(cur_target)) {
                frame.set_best_to_cand();
                picked_after = true;
                break;
            }
        }

        const bool none_found = frame.check_best_none_and_pop_saved();
        if (none_found) {
            (void)memory.load32(fallback_arg_cur_read, frame.esp_off(0x0cu));
            frame.finish();
            return Outcome::fallback_none_found;
        }
        frame.finish();
        return picked_after ? Outcome::selected_after_current : Outcome::selected_wrapped_first;
    }
};

} // namespace halo2::native_observer_next_player
