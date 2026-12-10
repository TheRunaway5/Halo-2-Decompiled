#pragma once
// Native TU1.5 script effect spawn for object (2AA360).
// Validates the effect tag datum and object datum, queries the object marker
// via 0xBAD60, and when found spawns the effect via 0x179700 with default scale
// loaded from 0x46A0D0 and secondary scale 1.0f.
#include <cstdint>

namespace halo2::native_script_effect_spawn {

inline constexpr std::uint32_t stack_frame_bytes = 0x70u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t default_scale_global = 0x46a0d0u;
inline constexpr std::uint32_t secondary_scale_one_bits = 0x3f800000u;

inline constexpr std::uint32_t marker_query_target = 0xbad60u;
inline constexpr std::uint32_t spawn_on_marker_target = 0x179700u;

struct script_effect_spawn {
    enum class Access : unsigned {
        effect_tag_arg,
        default_scale_load,
    };

    enum class Outcome : unsigned {
        invalid_effect_tag,
        invalid_object,
        marker_not_found,
        spawned,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t marker_name_id, std::uint32_t object_datum) {
        using enum Access;

        frame.open_frame_prefix();
        const std::uint32_t effect_tag = memory.load32(effect_tag_arg, frame.effect_tag_arg_addr());
        const bool tag_invalid = frame.cmp_tag_invalid_and_save_esi(effect_tag, marker_name_id);
        if (tag_invalid) {
            frame.close_frame();
            return Outcome::invalid_effect_tag;
        }
        if (frame.cmp_object_invalid(object_datum)) {
            frame.close_frame();
            return Outcome::invalid_object;
        }
        const bool found = frame.call_marker_query(marker_name_id, object_datum);
        if (!found) {
            frame.close_frame();
            return Outcome::marker_not_found;
        }
        (void)memory.load32(default_scale_load, default_scale_global);
        frame.call_spawn_on_marker(effect_tag, object_datum);
        frame.close_frame();
        return Outcome::spawned;
    }
};

} // namespace halo2::native_script_effect_spawn
