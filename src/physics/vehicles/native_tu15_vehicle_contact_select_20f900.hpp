#pragma once

#include "physics/vehicles/native_tu15_vehicle_wheel_stage.hpp"

namespace halo2::native_vehicle_contact_select_20f900_detail {
using namespace native_vehicle_wheel_stage_detail;

inline constexpr std::uint32_t advance_entry = 0x20b000u;
inline constexpr std::uint32_t initial_entry = 0x20b018u;
inline constexpr std::uint32_t repeated_entry = 0x20b01au;
inline constexpr std::uint32_t next_wheel = 0x20a190u;
inline constexpr std::uint32_t active_contact = 0x20b0a0u;
inline constexpr std::uint32_t next_contact = 0x20b193u;
inline constexpr std::uint32_t finish = 0x20b25bu;

inline constexpr std::uint32_t sites[]{
    0x20b000u, 0x20b004u, 0x20b008u, 0x20b00bu, 0x20b00cu, 0x20b00eu, 0x20b012u,
    0x20b018u, 0x20b01au, 0x20b021u, 0x20b024u, 0x20b027u, 0x20b02bu, 0x20b02fu,
    0x20b031u, 0x20b033u, 0x20b035u, 0x20b03bu, 0x20b03eu, 0x20b040u, 0x20b045u,
    0x20b048u, 0x20b04du, 0x20b04fu, 0x20b055u, 0x20b05au, 0x20b05du, 0x20b05fu,
    0x20b065u, 0x20b067u, 0x20b06au, 0x20b06cu, 0x20b070u, 0x20b076u, 0x20b079u,
    0x20b07bu, 0x20b081u, 0x20b084u, 0x20b087u, 0x20b08bu, 0x20b08du, 0x20b08fu,
    0x20b096u, 0x20b09au,
};

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
class ContactSelection {
    MotionState &state;
    Provider &io;
    decltype(MotionState::gp) &g;
    decltype(MotionState::flags) &flags;

    std::uint32_t stack(std::uint32_t offset) const { return g[4] + offset; }

    bool more_wheels() {
        g[0] = io.word(0x20b000u, stack(0x1cu));
        g[1] = io.word(0x20b004u, stack(0x20u));
        g[2] = io.word(0x20b008u, g[1] + 0x44u);
        io.at(0x20b00bu);
        g[0] = flags.increment(g[0], 4, false);
        io.at(0x20b00cu);
        flags.minus(g[0], g[2], 4);
        io.store_word(0x20b00eu, stack(0x1cu), g[0]);
        io.at(0x20b012u);
        return flags.sf != flags.of;
    }

    bool has_contact() {
        g[0] = io.word(0x20b01au, stack(0xccu));
        g[1] = io.word(0x20b021u, g[0] + 0x20u);
        io.at(0x20b024u);
        flags.minus(g[1], 0xffffffffu, 4);
        io.store_word(0x20b027u, stack(0x38u), g[2]);
        io.store_word(0x20b02bu, stack(0x30u), g[1]);
        io.at(0x20b02fu);
        if (flags.zf) {
            io.at(0x20b031u);
            g[0] = flags.logic(0u, 4);
            io.at(0x20b033u);
        } else {
            g[6] = io.word(0x20b035u, 0x52d690u);
            g[6] = io.word(0x20b03bu, g[6] + 0x44u);
            io.at(0x20b03eu);
            g[0] = g[1];
            io.at(0x20b040u);
            g[0] = flags.logic(g[0] & 0xffffu, 4);
            io.at(0x20b045u);
            g[0] = flags.shift(g[0], 6u, 4);
            const auto size = std::uint16_t(io.word(0x20b048u, g[0] + g[6] + 2u, 2));
            g[0] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(size)));
        }
        io.at(0x20b04du);
        flags.minus(g[2], g[0], 4);
        io.at(0x20b04fu);
        return flags.sf != flags.of;
    }

    std::uint32_t select_descriptor() {
        // Reload both managers through the provider. The earlier stack stores
        // and later store observers can affect subsequent source accesses.
        g[0] = io.word(0x20b055u, 0x52d690u);
        g[0] = io.word(0x20b05au, g[0] + 0x44u);
        io.at(0x20b05du);
        g[5] = g[1];
        io.at(0x20b05fu);
        g[5] = flags.logic(g[5] & 0xffffu, 4);
        io.at(0x20b065u);
        g[6] = g[5];
        io.at(0x20b067u);
        g[6] = flags.shift(g[6], 4u, 4);
        io.at(0x20b06au);
        g[6] = flags.plus(g[6], g[2], 4);
        g[2] = io.word(0x20b06cu, g[0] + g[6] * 4u + 4u);
        g[6] = io.word(0x20b070u, 0x52d68cu);
        g[6] = io.word(0x20b076u, g[6] + 0x44u);
        io.at(0x20b079u);
        g[7] = g[2];
        io.at(0x20b07bu);
        g[7] = flags.logic(g[7] & 0xffffu, 4);
        io.at(0x20b081u);
        g[7] *= 5u;
        io.at(0x20b084u);
        g[7] = flags.shift(g[7], 5u, 4);
        state.set(3u, io.word(0x20b087u, g[7] + g[6] + 0xeu, 1), 1);
        io.at(0x20b08bu);
        g[7] = flags.plus(g[7], g[6], 4);
        io.at(0x20b08du);
        flags.logic(state.reg(3u, 1), 1);
        io.store_word(0x20b08fu, stack(0x98u), g[0]);
        io.store_word(0x20b096u, stack(0x40u), g[2]);
        io.at(0x20b09au);
        return flags.zf ? next_contact : active_contact;
    }

public:
    ContactSelection(MotionState &live, Provider &provider) : state(live), io(provider), g(live.gp), flags(live.flags) {}

    std::uint32_t run(std::uint32_t entry) {
        if (entry == advance_entry && more_wheels()) return next_wheel;
        if (entry != repeated_entry) {
            io.at(0x20b018u);
            g[2] = flags.logic(0u, 4);
        }
        return has_contact() ? select_descriptor() : finish;
    }
};
#endif

inline std::uint32_t bridge(MotionState &state, std::uint32_t entry) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_VEHICLE_CONTACT_SELECT_20F900");
        return value && *value;
    }();
    if (!reference) return run_stage_with_exit(state, sites, [entry](MotionState &live, Provider &io) {
        return ContactSelection(live, io).run(entry);
    });
#else
    (void)state;
    (void)entry;
#endif
    return 0;
}
} // namespace halo2::native_vehicle_contact_select_20f900_detail
