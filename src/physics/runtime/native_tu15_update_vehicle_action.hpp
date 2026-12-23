#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {
// F68C0 selects the maneuver from the two movement axes. Negative zero,
// unordered comparisons and the rounded remainder each affect the sectors.
template<Word Entry, class State, class Route>
struct VehicleAction : Service<Entry, State, Route> {
    static_assert(Entry == 0xf68c0);
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Base::leave; using Base::object_offset;
    decltype((s.xmm)) x = s.xmm;
    decltype((s.fp)) st = s.fp;

    bool above(__m128 a, __m128 b) {
        flags.scalar_compare(a, b, false);
        return !flags.cf && !flags.zf;
    }
    bool inside(__m128 clamped) {
        flags.scalar_compare(clamped, x[0], true);
        s.set(eax, flags.bits() | 2u, 1, 8);
        flags.logic(s.reg(eax, 1, 8) & 0x44, 1);
        return !flags.pf;
    }
    bool moving() {
        struct Axes { float forward, lateral; };
        {
            const Fields axes(s.memory, g[eax] + 0x1b0, sizeof(Axes));
            const auto scalar = [&](Word pc, Word offset) {
                return _mm_set_ss(fp::f(f.field(pc, axes, offset)));
            };
            x[1] = scalar(0xf68fa, offsetof(Axes, forward));
            x[0] = _mm_setzero_ps();
            flags.scalar_compare(x[1], x[0], false);
            if (flags.cf) {
                x[1] = x[0];
                x[1] = _mm_sub_ss(x[1], scalar(0xf690f, offsetof(Axes, forward)));
            }
            x[2] = scalar(0xf6917, offsetof(Axes, lateral));
            flags.scalar_compare(x[2], x[0], false);
            x[0] = flags.cf ? _mm_sub_ss(x[0], scalar(0xf6929, offsetof(Axes, lateral))) : x[2];
        }
        return above(x[1], f.scalar(0xf6931, 0x46a13c)) ||
               above(x[0], f.scalar(0xf693a, 0x46a22c));
    }
    void angle() {
        {
            const Fields axes(s.memory, g[eax] + 0x1b0, 8);
            st.push(fp::ext(fp::f(f.field(0xf6947, axes, 4))));
            st.push(fp::ext(fp::f(f.field(0xf694d, axes, 0))));
        }
        f.position(0xf6953);
        st.st(1) = native_tu15_x87::fpatan(st.st(1), st.st(0));
        st.pop();
        f.store(0xf6955, g[esp] + 4, fp::u(fp::spill(st.st(0))));
        st.st(0) = fp::add(st.st(0), fp::ext(fp::f(f.read(0xf6959, 0x46a5f0))));
        f.position(0xf695f);
        std::array<std::byte,8> divisor;
        s.memory.read(0x46a5e8, divisor);
        if (f.trace) f.trace->events.push_back(tick::wide_event(0, 0xf695f, 0x46a5e8, 8, divisor.data()));
        st.push(static_cast<long double>(std::bit_cast<double>(divisor)));
        call(0xf6965, 0x37dc0a);
        x[3] = f.scalar(0xf696a, 0x46a5e0);
        f.position(0xf6972);
        f.store(0xf6972, g[esp] + 4, fp::u(fp::spill(st.st(0))));
        st.push(fp::ext(fp::f(f.read(0xf6976, 0x46a5e0))));
        x[0] = f.scalar(0xf697c, g[esp] + 4);
        f.position(0xf6982);
        s.compare_and_pop(st.st(1));
        st.pop();
    }
    Word exit(Word action, Word site) {
        g[eax] = action;
        f.reached(action & 3);
        return leave(site, 0, esi, ecx);
    }
    Word run() {
        f.push(0xf68c0, g[ecx]);
        f.object_table(0xf68c1);
        g[eax] = object_offset(g[eax]);
        g[eax] = f.body(0xf68d2, g[edx], g[eax]);
        s.set(ecx, f.read(0xf68d6, g[eax] + 0x348, 1), 1);
        f.push(0xf68dc, g[esi]);
        s.set(ecx, flags.right(g[ecx] & 255, 3, 1, false), 1);
        g[esi] = flags.logic(0, 4);
        if (!flags.logic(g[ecx] & 1, 1)) return exit(g[esi], 0xf69f2);
        g[ecx] = f.read(0xf68eb, g[eax] + 0x148);
        if (flags.logic((g[ecx] >> 8) & 8, 1) || !moving()) return exit(g[esi], 0xf69f2);

        angle();
        if (!flags.cf && !flags.zf) x[2] = x[3];
        else {
            x[2] = f.scalar(0xf698d, 0x46a5dc);
            if (!above(x[0], x[2])) x[2] = x[0];
        }
        if (inside(x[2])) return exit(3, 0xf69ab);
        x[1] = f.scalar(0xf69ae, 0x46a5d8);
        if (above(x[1], x[0]) || above(x[0], f.scalar(0xf69bb, 0x46a5d4))) return exit(g[esi], 0xf69f2);
        x[1] = _mm_setzero_ps();
        if (!above(x[1], x[0])) x[1] = above(x[0], x[3]) ? x[3] : x[0];
        return inside(x[1]) ? exit(1, 0xf69e5) : exit(2, 0xf69ed);
    }
};
} // namespace halo2::native_update_common::actions
