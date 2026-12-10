#pragma once
// Native TU1.5 observer teammate existence check (246E90).
// Scans the players datum array (0x4F54F4) bitmap to determine whether any
// active player other than arg0 belongs to the same team ([player + 0xC0]).
// Returns AL = 1 if another teammate exists, else 0 (stdcall RET 4).
#include <cstddef>
#include <cstdint>

namespace halo2::native_observer_has_teammate {

inline constexpr std::uint32_t players_datum_array_global = 0x4f54f4u;
inline constexpr std::uint32_t player_record_stride = 0x21cu;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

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

struct PlayerTeamLayout {
    std::uint16_t salt;       // +0x00
    std::byte pad_02[0xbeu];
    std::int8_t team_index;   // +0xC0
};
static_assert(offsetof(PlayerTeamLayout, salt) == 0x00u);
static_assert(offsetof(PlayerTeamLayout, team_index) == 0xc0u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct observer_has_teammate {
    enum class Access : unsigned {
        arg_player_read,
        players_array_read,
        players_data_init_read,
        self_team_read,
        local_team_write,
        high_water_read,
        bitmap_ptr_read,
        bitmap_word_read,
        datum_size_read,
        players_data_loop_read,
        cand_salt_read,
        cand_team_read,
        local_team_cmp_read,
    };

    enum class Outcome : unsigned {
        teammate_found,
        no_teammate_empty,
        no_teammate_exhausted,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.prologue_push_ebx_ebp();
        const std::uint32_t self_datum = memory.load32(arg_player_read, frame.esp_off(0x0cu));
        const std::uint32_t self_off = frame.scale_self_datum_and_push_esi_edi(self_datum);
        const std::uint32_t arr = memory.load32(players_array_read, players_datum_array_global);
        const std::uint32_t data0 = memory.load32(
            players_data_init_read, at(arr, offsetof(PlayersDatumArrayLayout, data_ptr)));
        const std::uint32_t self_team_raw = memory.load8(
            self_team_read, at(self_off + data0, offsetof(PlayerTeamLayout, team_index)));
        const std::uint32_t self_team = frame.sign_extend_team_and_store_init(self_team_raw);
        memory.store32(local_team_write, frame.esp_off(0x14u), self_team);
        frame.init_index_neg1();

        bool saw_candidate = false;
        for (;;) {
            if (!frame.inc_index_nonnegative()) {
                frame.finish_not_found();
                return saw_candidate ? Outcome::no_teammate_exhausted : Outcome::no_teammate_empty;
            }
            const std::uint32_t high = memory.load32(
                high_water_read, at(arr, offsetof(PlayersDatumArrayLayout, high_water_count)));
            if (!frame.index_below_high(high)) {
                frame.finish_not_found();
                return saw_candidate ? Outcome::no_teammate_exhausted : Outcome::no_teammate_empty;
            }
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
                if (!frame.advance_inner_index(high)) {
                    break;
                }
            }
            if (!found_bit || frame.index_is_invalid()) {
                frame.finish_not_found();
                return saw_candidate ? Outcome::no_teammate_exhausted : Outcome::no_teammate_empty;
            }

            saw_candidate = true;
            const std::uint32_t dsize = memory.load32(
                datum_size_read, at(arr, offsetof(PlayersDatumArrayLayout, datum_size)));
            const std::uint32_t data = memory.load32(
                players_data_loop_read, at(arr, offsetof(PlayersDatumArrayLayout, data_ptr)));
            const std::uint32_t entry = frame.compute_entry_ptr(dsize, data);
            const std::uint32_t salt = memory.load16(
                cand_salt_read, at(entry, offsetof(PlayerTeamLayout, salt)));
            if (frame.is_same_player(salt, self_datum)) {
                continue;
            }
            const std::uint32_t cand_team_raw = memory.load8(
                cand_team_read, at(entry, offsetof(PlayerTeamLayout, team_index)));
            const std::uint32_t saved_team = memory.load32(local_team_cmp_read, frame.esp_off(0x14u));
            if (frame.team_matches(cand_team_raw, saved_team)) {
                frame.finish_found();
                return Outcome::teammate_found;
            }
        }
    }
};

} // namespace halo2::native_observer_has_teammate
