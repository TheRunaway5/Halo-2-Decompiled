#pragma once
// Native TU1.5 cinematic globals and chapter titles update (13F160).
// Advances the cinematic countdown timer (+0x18/+0x1C), fades the letterbox
// factor (+0x00) in or out clamped to [0, 1] based on +0x04, and ticks all 4
// active chapter title slots (+0x08..+0x17) against the scenario chapter-title
// table (0x4ECC20->+0x1F0/+0x1F4, stride 0x24, duration = +0x1C + +0x20).
#include <cstddef>
#include <cstdint>

namespace halo2::native_cinematic_titles_update {

inline constexpr std::uint32_t cinematic_globals_global = 0x51df50u;
inline constexpr std::uint32_t game_time_globals_global = 0x51df54u;
inline constexpr std::uint32_t scenario_ptr_global = 0x4ecc20u;
inline constexpr std::uint32_t unit_one_global = 0x46a0d0u;
inline constexpr std::uint32_t title_slot_count = 4u;
inline constexpr std::uint32_t empty_title_word = 0xffffu;

struct CinematicTitleSlotLayout {
    std::int16_t title_index;   // +0x00
    std::int16_t elapsed_ticks; // +0x02
};
static_assert(offsetof(CinematicTitleSlotLayout, title_index) == 0x00u);
static_assert(offsetof(CinematicTitleSlotLayout, elapsed_ticks) == 0x02u);
static_assert(sizeof(CinematicTitleSlotLayout) == 0x04u);

struct CinematicGlobalsLayout {
    float letterbox_amount;                                // +0x00
    std::uint8_t letterbox_showing;                        // +0x04
    std::byte pad_05[0x03u];
    CinematicTitleSlotLayout title_slots[title_slot_count]; // +0x08..+0x17
    std::uint32_t countdown_active;                        // +0x18
    float countdown_remaining;                             // +0x1C
};
static_assert(offsetof(CinematicGlobalsLayout, letterbox_amount) == 0x00u);
static_assert(offsetof(CinematicGlobalsLayout, letterbox_showing) == 0x04u);
static_assert(offsetof(CinematicGlobalsLayout, title_slots) == 0x08u);
static_assert(offsetof(CinematicGlobalsLayout, countdown_active) == 0x18u);
static_assert(offsetof(CinematicGlobalsLayout, countdown_remaining) == 0x1cu);

struct GameTimeGlobalsLayout {
    std::byte pad_00[0x04u];
    float dt_seconds; // +0x04
};
static_assert(offsetof(GameTimeGlobalsLayout, dt_seconds) == 0x04u);

struct ScenarioTitlesLayout {
    std::byte pad_00[0x1f0u];
    std::int32_t chapter_titles_count; // +0x1F0
    std::uint32_t chapter_titles_data; // +0x1F4
};
static_assert(offsetof(ScenarioTitlesLayout, chapter_titles_count) == 0x1f0u);
static_assert(offsetof(ScenarioTitlesLayout, chapter_titles_data) == 0x1f4u);

struct ChapterTitleDefLayout {
    std::byte pad_00[0x1cu];
    float up_time;       // +0x1C
    float fade_out_time; // +0x20
};
static_assert(offsetof(ChapterTitleDefLayout, up_time) == 0x1cu);
static_assert(offsetof(ChapterTitleDefLayout, fade_out_time) == 0x20u);
static_assert(sizeof(ChapterTitleDefLayout) == 0x24u);

inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}
inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct cinematic_titles_update {
    enum class Access : unsigned {
        cinematic_globals_ptr,
        countdown_active_read,
        game_time_globals_ptr,
        countdown_remaining_read,
        countdown_dt_read,
        countdown_remaining_write,
        countdown_active_clear_write,
        countdown_remaining_clear_write,
        letterbox_showing_read,
        scenario_ptr_read,
        letterbox_check_read,
        fade_in_dt_read,
        fade_in_amount_read,
        unit_one_read,
        fade_in_unclamped_write,
        fade_out_amount_read,
        fade_out_dt_read,
        fade_out_unclamped_write,
        letterbox_final_write,
        slot_title_read,
        chapter_count_read,
        chapter_data_read,
        slot_elapsed_read,
        slot_elapsed_inc_write,
        title_fade_out_read,
        title_up_time_read,
        slot_elapsed_reload,
        title_dt_read,
        slot_title_clear_write,
        slot_elapsed_clear_write,
    };

    enum class Outcome : unsigned {
        null_cinematic_globals,
        countdown_expired,
        letterbox_fade_in_clamped,
        letterbox_fade_in_partial,
        letterbox_fade_out_clamped,
        letterbox_fade_out_partial,
        title_expired,
        title_continuing,
        idle_slots,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t cin = memory.load32(cinematic_globals_ptr, cinematic_globals_global);
        const std::uint32_t cd_active = memory.load32(
            countdown_active_read, at(cin, offsetof(CinematicGlobalsLayout, countdown_active)));
        const bool has_countdown = frame.test_countdown_and_setup(cd_active);
        const std::uint32_t gt = memory.load32(game_time_globals_ptr, game_time_globals_global);

        bool cd_expired = false;
        if (has_countdown) {
            const std::uint32_t rem_bits = memory.load32(
                countdown_remaining_read, at(cin, offsetof(CinematicGlobalsLayout, countdown_remaining)));
            const std::uint32_t dt_bits = memory.load32(
                countdown_dt_read, at(gt, offsetof(GameTimeGlobalsLayout, dt_seconds)));
            const std::uint32_t next_rem = frame.sub_countdown(rem_bits, dt_bits);
            memory.store32(countdown_remaining_write,
                           at(cin, offsetof(CinematicGlobalsLayout, countdown_remaining)),
                           next_rem);
            if (frame.countdown_done()) {
                cd_expired = true;
                frame.zero_ecx();
                memory.store32(countdown_active_clear_write,
                               at(cin, offsetof(CinematicGlobalsLayout, countdown_active)),
                               0u);
                memory.store32(countdown_remaining_clear_write,
                               at(cin, offsetof(CinematicGlobalsLayout, countdown_remaining)),
                               0u);
            }
        }

        if (!frame.test_cin_nonnull(cin)) {
            frame.finish_null();
            return Outcome::null_cinematic_globals;
        }

        const std::uint32_t showing = memory.load8(
            letterbox_showing_read, at(cin, offsetof(CinematicGlobalsLayout, letterbox_showing)));
        const bool is_showing = frame.test_showing_and_save(showing);
        const std::uint32_t scenario = memory.load32(scenario_ptr_read, scenario_ptr_global);

        bool faded_in = false;
        bool faded_in_clamped = false;
        bool faded_out = false;
        bool faded_out_clamped = false;

        bool do_fade_in = is_showing;
        bool do_fade_out = false;
        if (!is_showing) {
            const std::uint32_t cur_lb = memory.load32(
                letterbox_check_read, at(cin, offsetof(CinematicGlobalsLayout, letterbox_amount)));
            if (frame.letterbox_positive(cur_lb)) {
                if (frame.retest_showing(showing)) {
                    do_fade_in = true;
                } else {
                    do_fade_out = true;
                }
            }
        }

        if (do_fade_in) {
            faded_in = true;
            const std::uint32_t dt_bits = memory.load32(
                fade_in_dt_read, at(gt, offsetof(GameTimeGlobalsLayout, dt_seconds)));
            const std::uint32_t cur_lb = memory.load32(
                fade_in_amount_read, at(cin, offsetof(CinematicGlobalsLayout, letterbox_amount)));
            const std::uint32_t one_bits = memory.load32(unit_one_read, unit_one_global);
            const std::uint32_t next_lb = frame.add_and_cmp_one(dt_bits, cur_lb, one_bits);
            memory.store32(fade_in_unclamped_write,
                           at(cin, offsetof(CinematicGlobalsLayout, letterbox_amount)),
                           next_lb);
            std::uint32_t final_lb = next_lb;
            if (frame.exceeds_one()) {
                faded_in_clamped = true;
                final_lb = frame.clamp_to_xmm1();
            }
            memory.store32(letterbox_final_write,
                           at(cin, offsetof(CinematicGlobalsLayout, letterbox_amount)),
                           final_lb);
        } else if (do_fade_out) {
            faded_out = true;
            const std::uint32_t cur_lb = memory.load32(
                fade_out_amount_read, at(cin, offsetof(CinematicGlobalsLayout, letterbox_amount)));
            const std::uint32_t dt_bits = memory.load32(
                fade_out_dt_read, at(gt, offsetof(GameTimeGlobalsLayout, dt_seconds)));
            const std::uint32_t next_lb = frame.sub_and_cmp_zero(cur_lb, dt_bits);
            memory.store32(fade_out_unclamped_write,
                           at(cin, offsetof(CinematicGlobalsLayout, letterbox_amount)),
                           next_lb);
            std::uint32_t final_lb = next_lb;
            if (frame.at_or_below_zero()) {
                faded_out_clamped = true;
                final_lb = frame.clamp_to_xmm1();
            }
            memory.store32(letterbox_final_write,
                           at(cin, offsetof(CinematicGlobalsLayout, letterbox_amount)),
                           final_lb);
        }

        std::uint32_t slot_ptr = frame.begin_title_loop(cin);
        bool any_title_expired = false;
        bool any_title_continuing = false;
        for (;;) {
            const std::uint32_t raw_title = memory.load16(
                slot_title_read, at(slot_ptr, offsetof(CinematicTitleSlotLayout, title_index)));
            std::uint32_t clamped = 0u;
            if (frame.is_negative_title(raw_title)) {
                clamped = frame.zero_edx();
            } else {
                const std::uint32_t count = memory.load32(
                    chapter_count_read, at(scenario, offsetof(ScenarioTitlesLayout, chapter_titles_count)));
                clamped = frame.clamp_upper(raw_title, count);
            }

            if (frame.title_index_valid(clamped, raw_title)) {
                const std::uint32_t idx9 = frame.compute_title_idx9(widen16(raw_title));
                const std::uint32_t table_data = memory.load32(
                    chapter_data_read, at(scenario, offsetof(ScenarioTitlesLayout, chapter_titles_data)));
                const std::uint32_t cur_elapsed = memory.load16(
                    slot_elapsed_read, at(slot_ptr, offsetof(CinematicTitleSlotLayout, elapsed_ticks)));
                const std::uint32_t next_elapsed = frame.inc_word(cur_elapsed);
                memory.store16(slot_elapsed_inc_write,
                               at(slot_ptr, offsetof(CinematicTitleSlotLayout, elapsed_ticks)),
                               next_elapsed);

                const std::uint32_t def_base = table_data + idx9 * 4u;
                const std::uint32_t fade_out_bits = memory.load32(
                    title_fade_out_read, at(def_base, offsetof(ChapterTitleDefLayout, fade_out_time)));
                const std::uint32_t up_time_bits = memory.load32(
                    title_up_time_read, at(def_base, offsetof(ChapterTitleDefLayout, up_time)));
                frame.sum_title_duration(fade_out_bits, up_time_bits, def_base);

                const std::uint32_t reloaded_elapsed = widen16(
                    memory.load16(slot_elapsed_reload,
                                  at(slot_ptr, offsetof(CinematicTitleSlotLayout, elapsed_ticks))));
                const std::uint32_t dt_bits = memory.load32(
                    title_dt_read, at(gt, offsetof(GameTimeGlobalsLayout, dt_seconds)));
                if (frame.title_time_elapsed(reloaded_elapsed, dt_bits)) {
                    any_title_expired = true;
                    memory.store16(slot_title_clear_write,
                                   at(slot_ptr, offsetof(CinematicTitleSlotLayout, title_index)),
                                   empty_title_word);
                    memory.store16(slot_elapsed_clear_write,
                                   at(slot_ptr, offsetof(CinematicTitleSlotLayout, elapsed_ticks)),
                                   empty_title_word);
                } else {
                    any_title_continuing = true;
                }
            }

            if (!frame.advance_slot(slot_ptr)) {
                break;
            }
        }

        frame.finish_full();
        if (any_title_expired) return Outcome::title_expired;
        if (any_title_continuing) return Outcome::title_continuing;
        if (cd_expired) return Outcome::countdown_expired;
        if (faded_in) return faded_in_clamped ? Outcome::letterbox_fade_in_clamped : Outcome::letterbox_fade_in_partial;
        if (faded_out) return faded_out_clamped ? Outcome::letterbox_fade_out_clamped : Outcome::letterbox_fade_out_partial;
        return Outcome::idle_slots;
    }
};

} // namespace halo2::native_cinematic_titles_update
