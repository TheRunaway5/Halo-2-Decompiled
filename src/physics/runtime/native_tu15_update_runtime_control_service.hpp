#pragma once
#include "physics/runtime/native_tu15_frame_stores.hpp"
#include "physics/runtime/native_tu15_update_shape_base.hpp"

namespace halo2::native_update_common::actions {
template<Word Entry, class State, class Route>
struct RuntimeControlService : ShapeCalls<Entry, State, Route> {
    using Base = ShapeCalls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Base::leave; using Base::x; using Base::indirect;

    // Keep the source save and reload around CRT calls. Each access can
    // fault separately, and the live control register can change in a child.
    Word mask_exceptions() {
        f.push(0x1ce080, g[ecx]);
        f.push(0x1ce081, 0x8001f); f.push(0x1ce086, 0x9001f);
        call(0x1ce08b, 0x32b3d6);
        f.store(0x1ce090, g[esp] + 8, _mm_getcsr());
        g[eax] = flags.logic(f.read(0x1ce095, g[esp] + 8) | 0x1f80, 4);
        f.store(0x1ce09e, g[esp] + 8, g[eax]);
        _mm_setcsr(f.read(0x1ce0a2, g[esp] + 8));
        return f.finish(0x1ce0aa, 12, 0, Fields(s.memory, g[esp] + 12, 4));
    }
    Word clear_exceptions() {
        f.push(0x1ce0b0, g[ecx]);
        f.store(0x1ce0b1, g[esp], _mm_getcsr());
        g[eax] = flags.logic(f.read(0x1ce0b5, g[esp]) & ~63u, 4);
        f.store(0x1ce0bb, g[esp], g[eax]);
        _mm_setcsr(f.read(0x1ce0be, g[esp]));
        call(0x1ce0c2, 0x32b3c5);
        f.push(0x1ce0c7, 0xfffff); f.push(0x1ce0cc, 0x9001f);
        call(0x1ce0d1, 0x32b3d6);
        return f.finish(0x1ce0d9, 12, 0, Fields(s.memory, g[esp] + 12, 4));
    }
    Word reset() {
        x[0] = _mm_setzero_ps();
        g[ecx] = flags.logic(none, 4);
        g[edx] = flags.logic(0, 4);
        static constexpr native_frame_stores::Field shell[]{
            {0x1ce6d8,0,4,none}, {0x1ce6da,4,2,none}, {0x1ce6de,6,2,none}, {0x1ce6e2,28,4,0}};
        native_frame_stores::publish(f, g[eax], shell);
        x[0] = f.scalar(0x1ce6e7, 0x46a0d0);
        const native_frame_stores::Field initial[]{
            {0x1ce6ef,16,1,0}, {0x1ce6f2,17,1,0}, {0x1ce6f5,18,2,0},
            {0x1ce6f9,24,4,fp::u(_mm_cvtss_f32(x[0]))}, {0x1ce6fe,20,2,0}, {0x1ce702,22,2,0},
            {0x1ce706,8,4,none}, {0x1ce709,12,1,none}, {0x1ce70c,13,1,none}, {0x1ce70f,14,2,none}};
        native_frame_stores::publish(f, g[eax], initial);
        return leave(0x1ce713, 0);
    }
    Word seconds() {
        bool remaining = false;
        {
            const Fields timer(s.memory, g[ecx], 4);
            s.set(eax, f.template field<1>(0x1e16e0, timer, 1), 1);
            flags.logic(g[eax], 1);
            x[0] = _mm_setzero_ps();
            if (!flags.zf) {
                remaining = flags.logic(f.template field<1>(0x1e16ea, timer, 3) & 1, 1);
                if (remaining) g[ecx] = Word(std::int8_t(f.template field<1>(0x1e16f0, timer, 0)));
                else g[eax] = Word(std::int8_t(f.template field<1>(0x1e1708, timer, 0)));
            } else return leave(0x1e171a, 0);
        }
        g[edx] = f.read(remaining ? 0x1e16f3 : 0x1e170b, 0x51df54);
        if (remaining) g[eax] = flags.minus(Word(std::int8_t(g[eax])), g[ecx], 4);
        x[0] = _mm_cvtsi32_ss(x[0], std::int32_t(g[eax]));
        x[0] = mul_ss(x[0], f.scalar(remaining ? 0x1e1702 : 0x1e1715, g[edx] + 4));
        return leave(remaining ? 0x1e1707 : 0x1e171a, 0);
    }
    Word wake() {
        f.push(0x1e1130, g[ecx]);
        g[eax] = g[esp] + 3;
        f.push(0x1e1135, g[eax]);
        g[ecx] = g[esi];
        call(0x1e1138, 0x315c90);
        if (!flags.minus(f.read(0x1e113d, g[eax], 1), 0, 1)) {
            g[eax] = f.read(0x1e1142, g[esi] + 68);
            if (flags.logic(g[eax], 4)) {
                g[ecx] = g[esi];
                call(0x1e114b, 0x315cb0);
            }
        }
        s.set(eax, f.read(0x1e1150, g[esi] + 64, 1), 1);
        if (flags.logic(g[eax], 1)) {
            g[eax] = f.read(0x1e1157, g[esi] + 8);
            if (flags.logic(g[eax], 4)) return leave(0x1e116b, 4, ecx);
        }
        g[ecx] = f.read(0x1e115e, g[esi] + 60);
        g[eax] = f.read(0x1e1161, g[esp] + 8);
        g[edx] = f.read(0x1e1165, g[ecx]);
        f.push(0x1e1167, g[eax]);
        indirect(0x1e1168, 0x1e116b, g[edx] + 76);
        return leave(0x1e116b, 4, ecx);
    }
    Word notify() {
        f.push(0x1d2ca0, g[ebp]);
        g[ebp] = g[esp];
        g[eax] = f.read(0x1d2ca3, 0x5020a8);
        g[ecx] = f.read(0x1d2ca8, g[eax] + 1, 1);
        if (flags.logic(g[ecx], 4)) {
            g[edx] = f.read(0x1d2cb0, g[ebp] + 12);
            f.push(0x1d2cb3, g[edx]);
            g[eax] = f.read(0x1d2cb4, g[ebp] + 8);
            call(0x1d2cb7, 0x208500);
        }
        return leave(0x1d2cbc, 8, ebp);
    }
    Word run() {
        if constexpr (Entry == 0x1ce080) return mask_exceptions();
        else if constexpr (Entry == 0x1ce0b0) return clear_exceptions();
        else if constexpr (Entry == 0x1ce6d0) return reset();
        else if constexpr (Entry == 0x1e16e0) return seconds();
        else if constexpr (Entry == 0x1e1130) return wake();
        else { static_assert(Entry == 0x1d2ca0); return notify(); }
    }
};
} // namespace halo2::native_update_common::actions
