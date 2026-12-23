#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {
using moves::add_ss;

template<Word Entry, class State, class Route>
struct PointQueryService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    struct Point { float x, y, z; };
    struct Transform { float scale; Point forward, left, up, translation; };
    static_assert(sizeof(Transform) == 52 && offsetof(Transform, translation) == 40);

    __m128 scalar(Word pc, const Fields &fields, Word offset) {
        return _mm_set_ss(fp::f(f.field(pc, fields, offset)));
    }
    // The center and point can alias or come from different adapters. No
    // view spans reads on the other adapter. TU1.5 includes the boundary.
    bool sphere() {
        auto &x = s.xmm;
        g[edi] = f.read(0x16bcd1, g[esp] + 52);
        constexpr Word center_pc[]{0x16bcd5, 0x16bcde, 0x16bce8};
        for (Word i = 0; i < 3; ++i) {
            x[i] = f.scalar(center_pc[i], g[ebp] + 64 + 4*i);
            x[i] = _mm_sub_ss(x[i], f.scalar(center_pc[i] + 5, g[edi] + 4*i));
        }
        x[3] = f.scalar(0x16bcf2, g[ebp] + 76);
        x[4] = mul_ss(x[0], x[0]);
        x[0] = mul_ss(x[1], x[1]);
        x[4] = add_ss(x[4], x[0]);
        x[0] = mul_ss(x[2], x[2]);
        x[4] = add_ss(x[4], x[0]);
        x[0] = mul_ss(x[3], x[3]);
        flags.scalar_compare(x[0], x[4], false);
        return !flags.cf;
    }
    bool candidate() {
        s.set(eax, f.read(0x16bcaa, g[esp] + 44, 1), 1);
        if (flags.logic(g[eax], 1)) {
            g[edi] = f.read(0x16bd22, g[esp] + 52);
            return true;
        }
        {
            const Fields args(s.memory, g[esp] + 48, 16);
            g[eax] = f.field(0x16bcb2, args, 12);
            g[ecx] = f.field(0x16bcb6, args, 8);
            g[edi] = f.field(0x16bcba, args, 0);
        }
        f.push(0x16bcbe, g[eax]); f.push(0x16bcbf, g[ecx]);
        g[esi] = g[ebp]; g[ecx] = g[ebx];
        call(0x16bcc4, 0x16b870);
        return flags.logic(g[eax], 1) && sphere();
    }
    bool hit() {
        f.push(0x16bd26, g[ebx]);
        g[esi] = g[esp] + 20;
        call(0x16bd2b, 0x1f7e00);
        if (flags.logic(g[eax], 1)) {
            g[edx] = g[esi];
            f.push(0x16bd36, g[edx]);
            call(0x16bd37, 0x1f8080);
            if (flags.logic(g[eax], 1)) return true;
            g[edi] = f.read(0x16bd40, g[esp] + 52);
        }
        g[ebx] = f.read(0x16bd44, g[esp] + 48);
        if (flags.logic(g[ebx] & 0x20000, 4)) return false;
        g[esi] = f.read(0x16bd50, g[ebp] + 16);
        if (!flags.minus(g[esi], none, 4)) return false;
        g[ecx] = g[esi];
        call(0x16bd5a, 0xbbd10);
        if (flags.logic(g[eax], 1)) return false;
        {
            const Fields args(s.memory, g[esp] + 56, 8);
            g[eax] = f.field(0x16bd63, args, 4);
            g[ecx] = f.field(0x16bd67, args, 0);
        }
        f.push(0x16bd6b, g[eax]); f.push(0x16bd6c, g[ecx]);
        f.push(0x16bd6d, g[edi]); f.push(0x16bd6e, g[ebx]);
        f.push(0x16bd6f, 0); f.push(0x16bd71, g[esi]);
        call(0x16bd72, 0x16bc80);
        return flags.logic(g[eax], 1);
    }
    Word objects() {
        g[esp] = flags.minus(g[esp], 20, 4);
        f.push(0x16bc83, g[ebx]);
        g[ebx] = f.read(0x16bc84, g[esp] + 28);
        f.push(0x16bc88, g[ebp]); f.push(0x16bc89, g[esi]); f.push(0x16bc8a, g[edi]);
        bool found;
        do {
            f.object_table(0x16bc90);
            g[eax] = this->object_offset(g[ebx]);
            g[ebp] = f.body(0x16bca3, g[edx], g[eax]);
            g[edx] += g[eax]*4;
            found = candidate() && hit();
            if (found) break;
            g[ebx] = f.read(0x16bd7b, g[ebp] + 12);
        } while (flags.minus(g[ebx], none, 4));
        const Word pc = found ? 0x16bd93 : 0x16bd87;
        const Fields saved(s.memory, g[esp], 40);
        g[edi] = f.pop(pc, saved); g[esi] = f.pop(pc + 1, saved); g[ebp] = f.pop(pc + 2, saved);
        s.set(eax, found ? 1 : flags.logic(0, 1), 1);
        g[ebx] = f.pop(pc + 5, saved);
        return f.finish(pc + 9, 20, 24, saved);
    }

    bool unequal(__m128 value, __m128 limit) {
        flags.scalar_compare(value, limit, true);
        s.set(eax, flags.bits() | 2, 1, 8);
        flags.logic((g[eax] >> 8) & 0x44, 1);
        return flags.pf;
    }
    void inverse() {
        auto &x = s.xmm;
        {
            const Fields point(s.memory, g[edi], sizeof(Point));
            x[1] = scalar(0x1f80e1, point, 0);
            x[2] = scalar(0x1f80e5, point, 4);
            x[3] = scalar(0x1f80ea, point, 8);
        }
        {
            const Fields m(s.memory, g[ecx], sizeof(Transform));
            for (Word i = 0; i < 3; ++i)
                x[i+1] = _mm_sub_ss(x[i+1], scalar(0x1f80ef + 5*i, m, offsetof(Transform, translation) + 4*i));
            if (unequal(x[0], x[4])) {
                x[0] = x[4];
                x[0] = _mm_div_ss(x[0], scalar(0x1f810a, m, 0));
                x[1] = mul_ss(x[0], x[1]);
                x[6] = mul_ss(x[0], x[2]);
                x[0] = mul_ss(x[0], x[3]);
                x[2] = x[6]; x[3] = x[0];
            }
            x[0] = scalar(0x1f8129, m, 12);
            x[6] = scalar(0x1f812e, m, 8);
            x[0] = mul_ss(x[0], x[3]);
            x[6] = mul_ss(x[6], x[2]);
            x[0] = add_ss(x[0], x[6]);
            x[6] = scalar(0x1f813f, m, 4);
            x[6] = mul_ss(x[6], x[1]);
            x[0] = add_ss(x[0], x[6]);
            x[6] = scalar(0x1f814c, m, 20);
        }
        // Output can alias the basis. Reacquire after each store; the
        // second axis's middle term is the one hoisted above by TU1.5.
        f.write_scalar(0x1f8151, g[esp] + 12, x[0]);
        {
            const Fields axis(s.memory, g[ecx] + offsetof(Transform, left), sizeof(Point));
            x[0] = scalar(0x1f8157, axis, 8);
            x[0] = mul_ss(x[0], x[3]);
            x[6] = mul_ss(x[6], x[2]);
            x[0] = add_ss(x[0], x[6]);
            x[6] = scalar(0x1f8168, axis, 0);
            x[6] = mul_ss(x[6], x[1]);
            x[0] = add_ss(x[0], x[6]);
        }
        f.write_scalar(0x1f8175, g[esp] + 16, x[0]);
        {
            const Fields axis(s.memory, g[ecx] + offsetof(Transform, up), sizeof(Point));
            x[0] = scalar(0x1f817b, axis, 8);
            x[0] = mul_ss(x[0], x[3]);
            x[3] = scalar(0x1f8184, axis, 4);
            x[3] = mul_ss(x[3], x[2]);
            x[2] = scalar(0x1f818d, axis, 0);
            x[0] = add_ss(x[0], x[3]);
            x[2] = mul_ss(x[2], x[1]);
            x[0] = add_ss(x[0], x[2]);
        }
        f.write_scalar(0x1f819e, g[esp] + 20, x[0]);
    }
    void transform() {
        auto &x = s.xmm;
        g[ecx] = f.read(0x1f80c0, g[esp] + 44);
        g[ecx] = flags.product(flags.logic(g[ecx] & 255, 4), sizeof(Transform));
        x[0] = f.scalar(0x1f80cd, g[ecx] + g[ebp]);
        g[ecx] = flags.plus(g[ecx], g[ebp], 4);
        if (unequal(x[0], x[5])) inverse();
        else for (Word i = 0; i < 3; ++i) f.write_scalar(0x1f81a6 + 6*i, g[esp] + 12 + 4*i, x[5]);
    }
    bool nodes() {
        auto &x = s.xmm;
        g[esi] = g[esp] + 24;
        call(0x1f80a2, 0x1f7f60);
        if (!flags.logic(g[eax], 1)) return false;
        g[ebp] = f.read(0x1f80af, g[ebp] + 16);
        x[5] = _mm_setzero_ps();
        x[4] = f.scalar(0x1f80b5, 0x46a0d0);
        do {
            transform();
            g[ecx] = f.read(0x1f81b8, g[esp] + 48);
            g[edx] = g[esp] + 12;
            g[eax] = flags.logic(0, 4);
            call(0x1f81c2, 0x14cdb0);
            if (!flags.minus(g[eax], none, 4)) return true;
            g[esi] = g[esp] + 24;
            call(0x1f81d0, 0x1f7f60);
        } while (flags.logic(g[eax], 1));
        return false;
    }
    Word model() {
        g[esp] = flags.minus(g[esp], 40, 4);
        f.push(0x1f8083, g[ebx]); f.push(0x1f8084, g[ebp]);
        g[ebp] = f.read(0x1f8085, g[esp] + 52);
        {
            const Fields args(s.memory, g[ebp] + 4, 12);
            g[eax] = f.field(0x1f8089, args, 0);
            g[ebx] = f.field(0x1f808c, args, 8);
        }
        f.push(0x1f808f, g[esi]); f.push(0x1f8090, g[eax]);
        g[eax] = f.read(0x1f8091, g[ebp] + 8);
        g[ecx] = g[esp] + 28;
        f.push(0x1f8098, g[ecx]);
        call(0x1f8099, 0x1f7e90);
        const bool found = nodes();
        const Word pc = found ? 0x1f81e8 : 0x1f81dd;
        const Fields saved(s.memory, g[esp], 56);
        g[esi] = f.pop(pc, saved); g[ebp] = f.pop(pc + 1, saved);
        s.set(eax, found ? 1 : flags.logic(0, 1), 1);
        g[ebx] = f.pop(pc + 4, saved);
        return f.finish(pc + 8, 40, 4, saved);
    }
    Word run() {
        if constexpr (Entry == 0x16bc80) return objects();
        else { static_assert(Entry == 0x1f8080); return model(); }
    }
};
} // namespace halo2::native_update_common::actions
