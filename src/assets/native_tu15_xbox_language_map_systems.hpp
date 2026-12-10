#pragma once
// Native TU1.5 Xbox language code to Halo 2 language enum mapper (11F440).
// Decrements EAX (1..9 -> 0..8); if unsigned > 8 returns 0, otherwise loads
// the switch target from jump table 0x11F47C[EAX] and maps targets 1..7 or 0.
#include <cstdint>

namespace halo2::native_xbox_language_map {

inline constexpr std::uint32_t jump_table_base = 0x11f47cu;
inline constexpr std::uint32_t max_table_index = 8u;
inline constexpr std::uint32_t case_1_pc = 0x11f44du;
inline constexpr std::uint32_t case_2_pc = 0x11f453u;
inline constexpr std::uint32_t case_3_pc = 0x11f459u;
inline constexpr std::uint32_t case_4_pc = 0x11f45fu;
inline constexpr std::uint32_t case_5_pc = 0x11f465u;
inline constexpr std::uint32_t case_6_pc = 0x11f46bu;
inline constexpr std::uint32_t case_7_pc = 0x11f471u;
inline constexpr std::uint32_t case_0_pc = 0x11f477u;

struct xbox_language_map {
    enum class Access : unsigned {
        jump_table_read,
    };

    enum class Outcome : unsigned {
        out_of_range,
        mapped_1,
        mapped_2,
        mapped_3,
        mapped_4,
        mapped_5,
        mapped_6,
        mapped_7,
        mapped_0_table,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t idx = frame.decrement_and_check_range();
        if (!frame.in_table_range()) {
            frame.finish_zero();
            return Outcome::out_of_range;
        }

        const std::uint32_t target = memory.load32(jump_table_read, jump_table_base + idx * 4u);
        switch (target) {
        case case_1_pc:
            frame.finish_value(1u, 0x11f452u);
            return Outcome::mapped_1;
        case case_2_pc:
            frame.finish_value(2u, 0x11f458u);
            return Outcome::mapped_2;
        case case_3_pc:
            frame.finish_value(3u, 0x11f45eu);
            return Outcome::mapped_3;
        case case_4_pc:
            frame.finish_value(4u, 0x11f464u);
            return Outcome::mapped_4;
        case case_5_pc:
            frame.finish_value(5u, 0x11f46au);
            return Outcome::mapped_5;
        case case_6_pc:
            frame.finish_value(6u, 0x11f470u);
            return Outcome::mapped_6;
        case case_7_pc:
            frame.finish_value(7u, 0x11f476u);
            return Outcome::mapped_7;
        case case_0_pc:
            frame.finish_zero();
            return Outcome::mapped_0_table;
        default:
            frame.unbound_target();
            return Outcome::out_of_range;
        }
    }
};

} // namespace halo2::native_xbox_language_map
