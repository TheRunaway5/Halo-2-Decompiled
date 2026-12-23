#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {
// The change-color service converts pairs of RGB values through HSV.
// Keep the original comparisons (including unordered inputs), intermediate
// stores and reloads when either triple aliases the other.
template<Word Entry, class State, class Route>
struct ColorChannels : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::s; using Base::f; using Base::g; using Base::flags; using Base::leave;
    decltype((s.xmm)) x = s.xmm;
    static constexpr Word red = 0, green = 4, blue = 8, hue = 0, saturation = 4, value = 8;
    static constexpr Word zero = 0x46a0e8, one = 0x46a0d0, sixth = 0x46a1b8, six = 0x46a10c;
    bool above(__m128 a, __m128 b) {
        flags.scalar_compare(a, b, false);
        return !flags.cf && !flags.zf;
    }
    bool different() {
        s.set(eax, flags.bits() | 2u, 1, 8);
        flags.logic((g[eax] >> 8) & 0x44, 1);
        return flags.pf;
    }
    __m128 channel(Word pc, const Fields &color, Word offset) {
        return _mm_set_ss(fp::f(f.field(pc, color, offset)));
    }
    void extrema() {
        const Fields rgb(s.memory, g[ecx], 12);
        x[0] = channel(0x1343e0, rgb, green);
        if (!above(x[0], channel(0x1343e5, rgb, blue))) x[0] = channel(0x1343ed, rgb, blue);
        x[1] = channel(0x1343f2, rgb, red);
        if (above(x[1], x[0])) x[2] = x[1];
        else {
            x[0] = channel(0x134400, rgb, green);
            x[2] = above(x[0], channel(0x134405, rgb, blue)) ? x[0] : channel(0x134410, rgb, blue);
        }
        x[0] = channel(0x134415, rgb, green);
        x[0] = above(x[0], channel(0x13441a, rgb, blue)) ? channel(0x134420, rgb, blue) :
                                                             channel(0x134427, rgb, green);
        x[1] = channel(0x13442c, rgb, red);
        if (!above(x[1], x[0])) x[0] = channel(0x13444e, rgb, red);
        else {
            x[0] = channel(0x134435, rgb, green);
            x[0] = above(x[0], channel(0x13443a, rgb, blue)) ? channel(0x134440, rgb, blue) :
                                                                 channel(0x134447, rgb, green);
        }
    }
    void hue_sector() {
        const Fields rgb(s.memory, g[ecx], 12);
        x[0] = channel(0x13448b, rgb, red);
        flags.scalar_compare(x[0], x[2], true);
        x[0] = channel(0x134492, rgb, green);
        if (!different()) {
            x[0] = _mm_sub_ss(x[0], channel(0x13449d, rgb, blue));
            x[0] = _mm_div_ss(x[0], x[1]);
            return;
        }
        flags.scalar_compare(x[0], x[2], true);
        if (!different()) {
            x[0] = channel(0x1344b1, rgb, blue);
            x[0] = _mm_sub_ss(x[0], channel(0x1344b6, rgb, red));
            x[0] = _mm_div_ss(x[0], x[1]);
            x[0] = moves::add_ss(x[0], f.scalar(0x1344be, 0x46a11c));
        } else {
            x[0] = channel(0x1344c8, rgb, red);
            x[0] = _mm_sub_ss(x[0], channel(0x1344cc, rgb, green));
            x[0] = _mm_div_ss(x[0], x[1]);
            x[0] = moves::add_ss(x[0], f.scalar(0x1344d5, 0x46a120));
        }
    }
    Word run() {
        static_assert(Entry == 0x1343e0);
        extrema();
        x[3] = _mm_setzero_ps();
        flags.scalar_compare(x[2], x[3], true);
        const bool has_value = different();
        x[1] = _mm_sub_ss(x[2], x[0]);
        f.write_scalar(0x134463, g[edx] + value, x[2]);
        x[0] = has_value ? _mm_div_ss(x[1], x[2]) : x[3];
        flags.scalar_compare(x[0], x[3], true);
        const bool colored = different();
        f.write_scalar(0x13447d, g[edx] + saturation, x[0]);
        if (!colored) {
            f.write_scalar(0x134484, g[edx] + hue, x[3]);
            g[eax] = g[edx];
            return leave(0x13448a, 0);
        }
        hue_sector();
        f.write_scalar(0x1344dd, g[edx] + hue, x[0]);
        x[0] = mul_ss(x[0], f.scalar(0x1344e1, sixth));
        const bool negative = above(x[3], x[0]);
        f.write_scalar(0x1344ec, g[edx] + hue, x[0]);
        if (negative) {
            x[0] = moves::add_ss(x[0], f.scalar(0x1344f2, one));
            f.write_scalar(0x1344fa, g[edx] + hue, x[0]);
        }
        g[eax] = g[edx];
        return leave(0x134500, 0);
    }

    // The XBE jump table is live memory. Do not assume that its entries
    // still have their original order or that the hue is normalized.
    void calculate_sector() {
        g[eax] = Word(_mm_cvttss_si32(x[0]));
        x[1] = _mm_cvtsi32_ss(x[1], fp::si(g[eax]));
        if (above(x[1], x[0])) g[eax] = flags.increment(g[eax], 4, true);
        x[4] = f.scalar(0x134552, g[edx] + saturation);
        x[1] = _mm_cvtsi32_ss(x[1], fp::si(g[eax]));
        x[0] = _mm_sub_ss(x[0], x[1]);
        x[3] = x[0];
        x[0] = f.scalar(0x134562, one);
        x[4] = mul_ss(x[4], x[3]);
        x[2] = _mm_sub_ss(x[0], x[4]);
        const Fields hsv(s.memory, g[edx], 12);
        x[2] = mul_ss(x[2], channel(0x134575, hsv, value));
        x[4] = x[0];
        x[1] = x[0];
        x[1] = _mm_sub_ss(x[1], channel(0x134580, hsv, saturation));
        x[1] = mul_ss(x[1], channel(0x134585, hsv, value));
        x[4] = _mm_sub_ss(x[4], x[3]);
        x[4] = mul_ss(x[4], channel(0x13458e, hsv, saturation));
        x[0] = _mm_sub_ss(x[0], x[4]);
        x[0] = mul_ss(x[0], channel(0x134597, hsv, value));
    }
    template<class Branch>
    Word rgb(Branch branch) {
        static_assert(Entry == 0x134510);
        x[1] = f.scalar(0x134510, g[edx] + saturation);
        flags.scalar_compare(x[1], f.scalar(0x134515, zero), true);
        x[0] = f.scalar(0x13451c, g[edx] + hue);
        x[0] = mul_ss(x[0], f.scalar(0x134520, six));
        const Word target = g[ecx];
        const auto put = [&](Word pc, Word offset, unsigned lane) {
            f.write_scalar(pc, target + offset, x[lane]);
        };
        if (!different()) {
            x[0] = f.scalar(0x13452e, g[edx] + value);
            put(0x134533, blue, 0); put(0x134538, green, 0); put(0x13453d, red, 0);
            g[eax] = target;
            return leave(0x134543, 0);
        }
        calculate_sector();
        const auto brightest = [&](Word pc, Word offset, unsigned reg) {
            g[reg] = f.read(pc, g[edx] + value);
            f.store(pc + 3, target + offset, g[reg]);
        };
        const auto sector = branch(f.read(0x13459c, 0x134610 + g[eax] * 4), s.image);
        switch (sector) {
        case 0x1345a3: brightest(0x1345a3, red, eax); put(0x1345a8, green, 0); put(0x1345ad, blue, 1); break;
        case 0x1345b5: put(0x1345b5, red, 2); brightest(0x1345b9, green, edx); put(0x1345bf, blue, 1); break;
        case 0x1345c7: put(0x1345c7, red, 1); brightest(0x1345cb, green, eax); put(0x1345d1, blue, 0); break;
        case 0x1345d9: put(0x1345d9, red, 1); put(0x1345dd, green, 2); brightest(0x1345e2, blue, edx); break;
        case 0x1345eb: put(0x1345eb, red, 0); put(0x1345ef, green, 1); brightest(0x1345f4, blue, eax); break;
        case 0x1345fd: brightest(0x1345fd, red, edx); put(0x134602, green, 1); put(0x134607, blue, 2); break;
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
        g[eax] = target;
        return leave(sector + 0x11, 0);
    }
};

template<class State, class Reference, class Route, class Branch>
Word from_hsv(State &s, Reference replay, Route route, Branch branch) {
    return execute<0x134510>(s, replay, [&](moves::Frame<State> &frame) {
        return ColorChannels<0x134510, State, Route>{{{frame, route}}}.rgb(branch);
    });
}
} // namespace halo2::native_update_common::actions
