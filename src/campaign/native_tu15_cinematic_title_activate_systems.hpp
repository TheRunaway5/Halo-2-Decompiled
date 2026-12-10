#pragma once
// Native TU1.5 cinematic title slot activation (13ECC0).
// Scans the 4 title slots at cinematic_globals (0x51DF50) + 0x08 for the first
// empty slot (title_index == -1), writes the requested title_index (+0x00),
// converts delay_seconds * ticks_per_second (0x51DF54->+0x02) via x87 FISTP,
// and stores its negated int16 tick countdown at slot + 0x02.
#include <cstddef>
#include <cstdint>

namespace halo2::native_cinematic_title_activate {

inline constexpr std::uint32_t cinematic_globals_global = 0x51df50u;
inline constexpr std::uint32_t game_time_globals_global = 0x51df54u;
inline constexpr std::uint32_t title_slot_count = 4u;
inline constexpr std::uint32_t empty_title_word = 0xffffu;
inline constexpr std::uint32_t empty_title_dword = 0xffffffffu;

struct CinematicTitleSlotLayout {
    std::int16_t title_index;   // +0x00
    std::int16_t elapsed_ticks; // +0x02
};
static_assert(offsetof(CinematicTitleSlotLayout, title_index) == 0x00u);
static_assert(offsetof(CinematicTitleSlotLayout, elapsed_ticks) == 0x02u);
static_assert(sizeof(CinematicTitleSlotLayout) == 0x04u);

struct CinematicGlobalsLayout {
    std::byte pad_00[0x08u];
    CinematicTitleSlotLayout title_slots[title_slot_count]; // +0x08..+0x17
};
static_assert(offsetof(CinematicGlobalsLayout, title_slots) == 0x08u);

struct GameTimeGlobalsLayout {
    std::byte pad_00[0x02u];
    std::int16_t ticks_per_second; // +0x02
};
static_assert(offsetof(GameTimeGlobalsLayout, ticks_per_second) == 0x02u);

inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}
inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct cinematic_title_activate {
    enum class Access : unsigned {
        cinematic_globals_ptr,
        slot_title_check,
        title_index_arg,
        slot_title_write,
        game_time_globals_ptr,
        ticks_per_second_read,
        delay_seconds_arg,
        delay_float_spill_write,
        delay_float_spill_read,
        delay_ticks_spill_write,
        delay_ticks_spill_read,
        slot_elapsed_write,
    };

    enum class Outcome : unsigned {
        slots_full,
        activated_slot,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t cin = memory.load32(cinematic_globals_ptr, cinematic_globals_global);
        frame.setup_scan();

        std::uint32_t slot_idx = 0u;
        bool found = false;
        for (;;) {
            const std::uint32_t signed_idx = frame.widen_slot_index(slot_idx);
            const std::uint32_t cur_title = memory.load16(
                slot_title_check,
                cin + signed_idx * sizeof(CinematicTitleSlotLayout)
                    + offsetof(CinematicGlobalsLayout, title_slots)
                    + offsetof(CinematicTitleSlotLayout, title_index));
            if (frame.is_empty_slot(cur_title)) {
                found = true;
                break;
            }
            slot_idx = frame.inc_slot_index(slot_idx);
            if (!frame.more_slots(slot_idx)) {
                break;
            }
        }

        if (!found) {
            frame.finish_full();
            return Outcome::slots_full;
        }

        if (frame.check_found_slot_in_range(slot_idx)) {
            const std::uint32_t title_word = memory.load16(title_index_arg, frame.title_arg_addr());
            const std::uint32_t signed_slot = frame.commit_slot_index(slot_idx);
            memory.store16(
                slot_title_write,
                cin + signed_slot * sizeof(CinematicTitleSlotLayout)
                    + offsetof(CinematicGlobalsLayout, title_slots)
                    + offsetof(CinematicTitleSlotLayout, title_index),
                title_word);

            const std::uint32_t gt = memory.load32(game_time_globals_ptr, game_time_globals_global);
            const std::uint32_t tps = widen16(
                memory.load16(ticks_per_second_read, at(gt, offsetof(GameTimeGlobalsLayout, ticks_per_second))));
            frame.convert_ticks_per_second(tps);
            const std::uint32_t delay_bits = memory.load32(delay_seconds_arg, frame.delay_arg_addr());
            const std::uint32_t product_bits = frame.multiply_delay(delay_bits);
            memory.store32(delay_float_spill_write, frame.title_arg_addr(), product_bits);

            const std::uint32_t reloaded_float = memory.load32(delay_float_spill_read, frame.title_arg_addr());
            const std::uint32_t spilled_ticks = frame.x87_round_to_int32(reloaded_float);
            memory.store32(delay_ticks_spill_write, frame.delay_arg_addr(), spilled_ticks);

            const std::uint32_t ticks = memory.load32(delay_ticks_spill_read, frame.delay_arg_addr());
            const std::uint32_t neg_ticks = frame.negate_ticks(ticks);
            memory.store16(
                slot_elapsed_write,
                cin + signed_slot * sizeof(CinematicTitleSlotLayout)
                    + offsetof(CinematicGlobalsLayout, title_slots)
                    + offsetof(CinematicTitleSlotLayout, elapsed_ticks),
                neg_ticks & 0xffffu);
        }

        frame.finish_activated();
        return Outcome::activated_slot;
    }
};

} // namespace halo2::native_cinematic_title_activate
