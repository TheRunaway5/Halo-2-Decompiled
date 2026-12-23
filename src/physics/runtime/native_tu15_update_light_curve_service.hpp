#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {
using moves::add_ss;

template<Word Entry, class State, class Route>
struct LightCurveService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call; using Base::leave;
    decltype((s.xmm)) x = s.xmm;

    void phase() {
        if (!flags.zf) {
            g[eax] = f.read(0xc2b3d, 0x51df54);
            const Fields time(s.memory, g[eax] + 4, 8);
            x[0] = _mm_cvtsi32_ss(x[0], std::int32_t(f.field(0xc2b42, time, 4)));
            x[0] = mul_ss(x[0], _mm_set_ss(fp::f(f.field(0xc2b47, time, 0))));
        } else {
            g[ecx] = f.read(0xc2b4e, 0x51df54);
            g[eax] = f.read(0xc2b54, g[esp] + 20);
            const Fields time(s.memory, g[ecx], 12);
            g[edi] = signed_word(f.template field<2>(0xc2b58, time, 2));
            g[eax] = flags.product(g[eax], 4999);
            g[edi] = flags.product(g[edi], 60);
            g[eax] = flags.logic(g[eax] & 0x7fffffff, 4);
            g[edx] = 0;
            f.position(0xc2b6b);
            s.quotient(g[edi], true);
            g[edx] = flags.plus(g[edx], f.field(0xc2b6d, time, 8), 4);
            x[0] = _mm_cvtsi32_ss(x[0], std::int32_t(g[edx]));
            x[0] = mul_ss(x[0], _mm_set_ss(fp::f(f.field(0xc2b74, time, 4))));
        }
    }
    void intensity() {
        g[eax] = f.read(0xc2b8a, g[esp] + 20);
        g[edi] = f.read(0xc2b8e, g[ebx] + 8);
        f.push(0xc2b91, g[ebp]); f.push(0xc2b92, g[eax]);
        call(0xc2b93, 0x13de70);
        g[edi] = f.read(0xc2b98, g[edi] + 4);
        if (!flags.logic(f.read(0xc2b9b, g[edi] + 1, 1) & 0xf0, 1)) {
            x[3] = _mm_setzero_ps();
            flags.scalar_compare(x[3], x[0], false);
            {
                const Fields range(s.memory, g[edi] + 4, 8);
                x[2] = _mm_set_ss(fp::f(f.field(0xc2ba7, range, 0)));
                x[1] = _mm_set_ss(fp::f(f.field(0xc2bac, range, 4)));
            }
            if (!flags.cf && !flags.zf) x[0] = x[3];
            else {
                x[3] = f.scalar(0xc2bb3, 0x46a0d0);
                flags.scalar_compare(x[0], x[3], false);
                if (!flags.cf && !flags.zf) x[0] = x[3];
            }
            x[1] = _mm_sub_ss(x[1], x[2]);
            x[1] = mul_ss(x[1], x[0]);
            x[1] = add_ss(x[1], x[2]);
            x[0] = x[1];
        }
        g[eax] = f.read(0xc2bd2, g[esp] + 28);
        x[1] = f.scalar(0xc2bd6, g[eax]);
        x[1] = mul_ss(x[1], x[0]);
        f.write_scalar(0xc2bde, g[eax], x[1]);
    }
    // The byte extraction is unsigned, so the signed conversion fix-up
    // in the source never runs. Keep extended precision through the scale.
    void begin_channel(Word pc, Word component, Word offset) {
        s.fp.push(static_cast<long double>(std::int32_t(f.read(pc, g[esp] + 24))));
        s.fp.st(0) = fp::mul(s.fp.st(0), fp::ext(fp::f(f.read(component, g[esi] + offset))));
    }
    void normalize(Word pc) {
        s.fp.st(0) = fp::mul(s.fp.st(0), fp::ext(fp::f(f.read(pc, 0x46a0c4))));
    }
    void output(Word pc, Word offset) {
        f.store(pc, g[esi] + offset, fp::u(fp::spill(s.fp.st(0))));
        s.fp.pop();
    }
    void color() {
        g[ecx] = f.read(0xc2bed, g[esp] + 20);
        g[edi] = f.read(0xc2bf1, g[ebx] + 16);
        f.push(0xc2bf4, g[ebp]); f.push(0xc2bf5, g[ecx]);
        call(0xc2bf6, 0x13de70);
        f.push(0xc2bfb, g[ecx]);
        g[ecx] = g[edi];
        f.write_scalar(0xc2bfe, g[esp], x[0]);
        call(0xc2c03, 0x13e6e0);
        g[edx] = flags.logic((g[eax] >> 16) & 255, 4);
        f.store(0xc2c15, g[esp] + 24, g[edx]);
        begin_channel(0xc2c19, 0xc2c25, 0);
        g[ecx] = flags.logic((g[eax] >> 8) & 255, 4);
        normalize(0xc2c34);
        f.store(0xc2c3a, g[esp] + 24, g[ecx]);
        output(0xc2c3e, 0);
        begin_channel(0xc2c40, 0xc2c4c, 4);
        g[eax] = flags.logic(g[eax] & 255, 4);
        f.store(0xc2c56, g[esp] + 24, g[eax]);
        normalize(0xc2c5a);
        output(0xc2c60, 4);
        begin_channel(0xc2c63, 0xc2c6f, 8);
        normalize(0xc2c72);
        output(0xc2c78, 8);
    }
    void pair() {
        g[ebx] = f.read(0xc2c82, g[ebx] + 24);
        g[esi] = f.read(0xc2c85, g[esp] + 20);
        f.push(0xc2c89, g[ebp]); f.push(0xc2c8a, g[esi]);
        g[eax] = g[ebx];
        call(0xc2c8d, 0x13e670);
        g[edi] = f.read(0xc2c92, g[esp] + 32);
        f.push(0xc2c96, g[ebp]); f.push(0xc2c97, g[esi]);
        g[eax] = g[ebx] + 8;
        f.write_scalar(0xc2c9b, g[edi], x[0]);
        call(0xc2c9f, 0x13e670);
        f.write_scalar(0xc2ca4, g[edi] + 4, x[0]);
    }
    Word evaluate() {
        f.push(0xc2b30, g[ebx]); f.push(0xc2b31, g[ebp]); f.push(0xc2b32, g[esi]);
        g[ebx] = g[ecx]; g[esi] = g[eax];
        flags.logic(f.read(0xc2b37, g[ebx], 1) & 1, 1);
        f.push(0xc2b3a, g[edi]);
        phase();
        g[eax] = f.read(0xc2b79, g[ebx] + 4);
        flags.logic(g[eax], 4);
        g[ebp] = f.read(0xc2b7e, g[esp] + 24);
        f.write_scalar(0xc2b82, g[esp] + 20, x[0]);
        if (!flags.zf && flags.sf == flags.of) intensity();
        g[eax] = f.read(0xc2be2, g[ebx] + 12);
        flags.logic(g[eax], 4);
        if (!flags.zf && flags.sf == flags.of) color();
        g[eax] = f.read(0xc2c7b, g[ebx] + 20);
        flags.logic(g[eax], 4);
        if (!flags.zf && flags.sf == flags.of) pair();
        return leave(0xc2ca9, 16, edi, esi, ebp, ebx);
    }
    Word set_bit() {
        s.set(edx, f.read(0xc1e70, g[esp] + 4, 1), 1);
        const bool set = flags.logic(g[edx], 1);
        g[edx] = flags.shift(1, g[ecx] & 255, 4);
        if (!set) g[edx] = ~g[edx];
        const Word pc = set ? 0xc1e7f : 0xc1e89;
        const Word bits = f.read(pc, g[eax], 2);
        f.store(pc, g[eax], flags.logic(set ? bits | g[edx] : bits & g[edx], 2), 2);
        return leave(set ? 0xc1e82 : 0xc1e8c, 4);
    }
    Word eligible() {
        g[eax] = f.read(0xb1840, g[eax]);
        if (!flags.minus(g[eax], none, 4)) {
            s.set(eax, flags.logic(0, 1), 1);
            return leave(0xb1849, 0);
        }
        g[ecx] = f.read(0xb184a, 0x4f3218);
        if (flags.minus(f.read(0xb1850, g[ecx] + 12, 1), 4, 1)) {
            s.set(eax, 1, 1);
            return leave(0xb1866, 0);
        }
        s.set(edx, 1, 1);
        call(0xb1858, 0xb7f70);
        flags.minus(g[eax], none, 4);
        s.set(eax, flags.zf, 1);
        return leave(0xb1863, 0);
    }
    Word run() {
        if constexpr (Entry == 0xc2b30) return evaluate();
        else if constexpr (Entry == 0xc1e70) return set_bit();
        else { static_assert(Entry == 0xb1840); return eligible(); }
    }
};
} // namespace halo2::native_update_common::actions
