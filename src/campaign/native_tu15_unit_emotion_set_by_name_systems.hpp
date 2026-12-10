#pragma once
// Native TU1.5 unit emotion name lookup and apply wrapper (111080).
// Maps a string-id emotion name (ECX) against the 13-entry table at 0x44A9A4
// (short-circuiting sentinel 0x7000001 to -1) and forwards to run_1110d0.
#include <cstdint>

namespace halo2::native_unit_emotion_set_by_name {

inline constexpr std::uint32_t emotion_name_table_global = 0x44a9a4u;
inline constexpr std::uint32_t emotion_none_string_id = 0x7000001u;
inline constexpr std::uint32_t emotion_table_count = 0x0du;
inline constexpr std::uint32_t emotion_apply_target = 0x1110d0u;
inline constexpr std::uint32_t invalid_emotion_index = 0xffffffffu;

struct unit_emotion_set_by_name {
    enum class Access : unsigned {
        table_entry_read,
        miss_time_arg_read,
        miss_weight_arg_read,
        hit_time_arg_read,
        hit_weight_arg_read,
    };

    enum class Outcome : unsigned {
        sentinel_none,
        table_miss,
        table_hit,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t emotion_id) {
        using enum Access;

        const bool is_sentinel = frame.cmp_sentinel_and_push_esi(emotion_id);
        bool matched = false;
        if (!is_sentinel) {
            std::uint32_t idx = frame.zero_esi();
            do {
                const std::uint32_t entry = memory.load32(table_entry_read, emotion_name_table_global + idx * 4u);
                if (frame.cmp_emotion(emotion_id, entry)) {
                    matched = true;
                    break;
                }
                idx = frame.inc_esi(idx);
            } while (frame.cmp_below_count(idx));
        }

        if (matched) {
            const std::uint32_t blend_time = memory.load32(hit_time_arg_read, frame.time_arg_addr());
            (void)memory.load32(hit_weight_arg_read, frame.weight_arg_addr());
            frame.call_apply_hit(blend_time);
            return Outcome::table_hit;
        }

        const std::uint32_t blend_time = memory.load32(miss_time_arg_read, frame.time_arg_addr());
        (void)memory.load32(miss_weight_arg_read, frame.weight_arg_addr());
        frame.call_apply_miss(blend_time);
        return is_sentinel ? Outcome::sentinel_none : Outcome::table_miss;
    }
};

} // namespace halo2::native_unit_emotion_set_by_name
