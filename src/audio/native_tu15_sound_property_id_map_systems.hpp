#pragma once
// Native TU1.5 sound property string-id to channel property enum mapper (1974B0).
// Maps six known sound property string IDs (0x1300012D -> 0x0D, 0x14000135 -> 0x0E,
// 0x1600013C -> 0x1B, 0x1600013D -> 0x1C, 0x1600013E -> 0x1D, 0x1600013F -> 0x1E)
// and returns -1 (0xFFFFFFFF) for all other IDs.
#include <cstdint>

namespace halo2::native_sound_property_id_map {

inline constexpr std::uint32_t invalid_property = 0xffffffffu;
inline constexpr std::uint32_t string_id_0d = 0x1300012du;
inline constexpr std::uint32_t string_id_0e = 0x14000135u;
inline constexpr std::uint32_t string_id_1b = 0x1600013cu;
inline constexpr std::uint32_t string_id_1c = 0x1600013du;
inline constexpr std::uint32_t string_id_1d = 0x1600013eu;

inline constexpr std::uint32_t property_0d = 0x0du;
inline constexpr std::uint32_t property_0e = 0x0eu;
inline constexpr std::uint32_t property_1b = 0x1bu;
inline constexpr std::uint32_t property_1c = 0x1cu;
inline constexpr std::uint32_t property_1d = 0x1du;
inline constexpr std::uint32_t property_1e = 0x1eu;

struct sound_property_id_map {
    enum class Access : unsigned {
        none,
    };

    enum class Outcome : unsigned {
        mapped_0d,
        mapped_0e,
        mapped_1b,
        mapped_1c,
        mapped_1d,
        mapped_1e,
        unmapped_low,
        unmapped_high,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &, Frame &frame, std::uint32_t string_id) {
        frame.init_invalid();
        const int cmp_pivot = frame.compare_pivot(string_id);
        if (cmp_pivot > 0) {
            if (frame.sub_id_1d(string_id)) {
                frame.finish_value(property_1d, 0x197503u);
                return Outcome::mapped_1d;
            }
            if (frame.dec_check_1e()) {
                frame.finish_value(property_1e, 0x1974fdu);
                return Outcome::mapped_1e;
            }
            frame.finish_default();
            return Outcome::unmapped_high;
        }
        if (cmp_pivot == 0) {
            frame.finish_value(property_1c, 0x1974ecu);
            return Outcome::mapped_1c;
        }
        if (frame.cmp_id(string_id, string_id_0d)) {
            frame.finish_value(property_0d, 0x1974e6u);
            return Outcome::mapped_0d;
        }
        if (frame.cmp_id(string_id, string_id_0e)) {
            frame.finish_value(property_0e, 0x1974e0u);
            return Outcome::mapped_0e;
        }
        if (frame.cmp_id(string_id, string_id_1b)) {
            frame.finish_value(property_1b, 0x1974dau);
            return Outcome::mapped_1b;
        }
        frame.finish_default();
        return Outcome::unmapped_low;
    }
};

} // namespace halo2::native_sound_property_id_map
