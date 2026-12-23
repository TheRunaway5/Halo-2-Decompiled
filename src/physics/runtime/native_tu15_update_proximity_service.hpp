#pragma once
#include "physics/runtime/native_tu15_update_shape_base.hpp"

namespace halo2::native_update_common::actions {

// Closest point on a cluster. TU1.5 builds a sphere with a 0.05 radius,
// queries the body-specific contact table and retains the nearest sample.
template<Word Entry, class State, class Route>
struct ProximityService : ShapeCalls<Entry, State, Route> {
    static_assert(Entry == 0x186780);
    using Base = ShapeCalls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::leave;
    using Base::x; using Base::store_vector; using Base::call; using Base::indirect; using Base::aligned_frame;
    static constexpr Word limit = 0x45695c, allocator = 0x48c938, sphere = 32, hit = 15;
    static constexpr Word offset = 16, shape = 20, nearest = 24, index = 28, collector = 0xa0;
    struct Sample { float point[3], distance, normal[3], pad; Word metadata[4]; };
    static_assert(sizeof(Sample) == 0x30 && offsetof(Sample, distance) == 12);

    void setup() {
        aligned_frame(0x304);
        f.push(0x18678c, g[ebx]);
        f.push(0x18678d, g[esi]);
        g[esi] = g[eax];
        g[eax] = f.read(0x186790, 0x52be48);
        g[eax] = f.read(0x186795, g[eax] + 0xcc);
        g[edx] = f.read(0x18679b, g[eax]);
        f.store(0x18679d, g[esp] + 44, g[edx]);
        g[edx] = f.read(0x1867a1, g[eax] + 4);
        f.store(0x1867a4, g[esp] + 48, g[edx]);
        g[edx] = f.read(0x1867a8, g[eax] + 8);
        g[ecx] = flags.logic(g[ecx] & 0xffff, 4);
        f.store(0x1867b1, g[esp] + 52, g[edx]);
        g[eax] = f.read(0x1867b5, g[eax] + 12);
        g[ebx] = g[ecx]*5;
        g[ecx] = f.read(0x1867bb, 0x52be5c);
        f.store(0x1867c1, g[esp] + 56, g[eax]);
        g[eax] = f.read(0x1867c5, g[ecx] + 0x44);
        g[ebx] = flags.shift(g[ebx], 5, 4);
        g[edx] = f.read(0x1867cb, g[ebx] + g[eax] + 4);
        g[ebx] = flags.plus(g[ebx], g[eax], 4);
        s.set(eax, flags.logic(0, 1), 1);
        g[edx] = flags.right(g[edx], 5, 4, false);
        flags.logic(g[edx] & 1, 1);
        f.push(0x1867d9, g[edi]);
        f.store(0x1867da, g[esp] + hit, g[eax], 1);
    }
    void construct() {
        f.push(0x1867e4, 0x8001f);
        f.push(0x1867e9, 0x9001f);
        call(0x1867ee, 0x32b3d6);
        f.store(0x1867f3, g[esp] + 24, _mm_getcsr());
        g[eax] = f.read(0x1867f8, g[esp] + 24);
        g[eax] = flags.logic(g[eax] | 0x1f80, 4);
        g[esp] = flags.plus(g[esp], 8, 4);
        f.store(0x186804, g[esp] + 16, g[eax]);
        _mm_setcsr(f.read(0x186808, g[esp] + 16));
        f.push(0x18680d, fp::u(0.05f));
        g[ecx] = g[esp] + 36;
        call(0x186816, 0x2e8fc0);
        g[ecx] = g[esp] + 64;
        call(0x18681f, 0x315700);
        x[0] = _mm_setzero_ps();
        for (Word i = 0; i < 3; ++i) store_vector(0x186827 + i*5, g[esp] + 0x60 + i*16, x[0]);
        x[0] = f.scalar(0x186839, 0x46a0d0);
        f.write_scalar(0x186841, g[esp] + 0x60, x[0]);
        f.write_scalar(0x186847, g[esp] + 0x74, x[0]);
        f.write_scalar(0x18684d, g[esp] + 0x88, x[0]);
        x[0] = f.scalar(0x186856, g[esi]);
        f.write_scalar(0x18685a, g[esp] + 0x90, x[0]);
        x[0] = f.scalar(0x186863, g[esi] + 4);
        f.write_scalar(0x186868, g[esp] + 0x94, x[0]);
        x[0] = f.scalar(0x186871, g[esi] + 8);
        g[ecx] = g[esp] + sphere;
        g[edx] = g[esp] + 64;
        f.write_scalar(0x18687e, g[esp] + 0x98, x[0]);
        x[0] = _mm_setzero_ps();
        f.store(0x18688a, g[esp] + 0x44, g[ecx]);
        f.push(0x18688e, g[edx]);
        g[ecx] = g[esp] + 0x244;
        f.write_scalar(0x186896, g[esp] + 0xa0, x[0]);
        call(0x18689f, 0x315ba0);
        g[eax] = f.read(0x1868a4, g[esp] + 0x24c);
        x[0] = f.scalar(0x1868ab, limit);
        f.store(0x1868b3, g[esp] + shape, g[eax]);
        f.write_scalar(0x1868b7, g[esp] + 56, x[0]);
        g[ecx] = f.read(0x1868bd, g[ebx] + 0x74);
        g[eax] = flags.logic(0, 4);
        flags.minus(g[ecx], g[eax], 4);
        f.write_scalar(0x1868c4, g[esp] + nearest, x[0]);
        f.store(0x1868ca, g[esp] + index, g[eax]);
    }
    void submit() {
        g[esi] = g[edx];
        g[ecx] = g[esp] + 0xc0;
        f.store(0x1868ff, g[esp] + collector, 0x45f8b0);
        f.store(0x18690a, g[esp] + 0xb0, g[ecx]);
        f.store(0x186911, g[esp] + 0xb8, 0x80000008);
        f.store(0x18691c, g[esp] + 0xb4, 0);
        f.write_scalar(0x186927, g[esp] + 0xa4, x[0]);
        g[ecx] = f.read(0x186930, g[esi] + 12);
        g[edx] = f.read(0x186933, g[ecx]);
        g[esi] = flags.plus(g[esi], 12, 4);
        indirect(0x186938, 0x18693b, g[edx] + 20);
        g[ecx] = f.read(0x18693b, g[esp] + shape);
        g[edi] = g[eax];
        g[eax] = f.read(0x186941, g[ecx]);
        indirect(0x186943, 0x186946, g[eax] + 20);
        g[ecx] = g[esp] + collector;
        f.push(0x18694d, g[ecx]);
        g[edx] = g[esp] + 52;
        f.push(0x186952, g[edx]);
        g[edx] = f.read(0x186953, g[esp] + 56);
        g[eax] = flags.shift(g[eax], 5, 4);
        g[ecx] = g[esp] + 0x254;
        f.push(0x186961, g[esi]);
        g[eax] = flags.plus(g[eax], g[edi], 4);
        f.push(0x186964, g[ecx]);
        indirect(0x186965, 0x18696c, g[edx] + 0x218c + g[eax]*4);
        {
            const Fields array(s.memory, g[esp] + 0xc0, 8);
            g[ecx] = f.field(0x18696c, array, 4);
            g[esi] = f.field(0x186973, array, 0);
        }
        g[esp] = flags.plus(g[esp], 16, 4);
    }
    void store_hit() {
        {
            const Fields sample(s.memory, g[eax] - 12, 16);
            x[0] = _mm_set_ss(fp::f(f.field(0x18698f, sample, 12)));
            g[edi] = f.field(0x186993, sample, 0);
            x[1] = _mm_set_ss(fp::f(f.field(0x186996, sample, 4)));
        }
        g[edx] = f.read(0x18699b, g[ebp] + 8);
        f.write_scalar(0x18699e, g[esp] + nearest, x[0]);
        x[0] = f.scalar(0x1869a4, g[eax] - 4);
        f.store(0x1869a9, g[edx], g[edi]);
        f.write_scalar(0x1869ab, g[edx] + 4, x[1]);
        f.write_scalar(0x1869b0, g[edx] + 8, x[0]);
        g[edi] = f.read(0x1869b5, g[eax] + 4);
        g[edx] = f.read(0x1869b8, g[ebp] + 12);
        {
            const Fields normal(s.memory, g[eax] + 8, 8);
            x[0] = _mm_set_ss(fp::f(f.field(0x1869bb, normal, 4)));
            x[1] = _mm_set_ss(fp::f(f.field(0x1869c0, normal, 0)));
        }
        f.store(0x1869c5, g[edx], g[edi]);
        f.write_scalar(0x1869c7, g[edx] + 4, x[1]);
        f.write_scalar(0x1869cc, g[edx] + 8, x[0]);
        f.store(0x1869d1, g[esp] + hit, 1, 1);
    }

    void collect() {
        submit();
        flags.logic(g[ecx], 4);
        if (!flags.zf && flags.sf == flags.of) {
            g[eax] = g[esi] + offsetof(Sample, distance);
            do {
                x[0] = f.scalar(0x186984, g[esp] + nearest);
                flags.scalar_compare(x[0], f.scalar(0x18698a, g[eax]), false);
                if (!flags.cf && !flags.zf) {
                    f.reached(2);
                    store_hit();
                }
                g[eax] = flags.plus(g[eax], sizeof(Sample), 4);
                g[ecx] = flags.increment(g[ecx], 4, true);
            } while (!flags.zf);
        }
        g[eax] = f.read(0x1869dc, g[esp] + 0xb8);
        flags.logic(g[eax], 4);
        f.store(0x1869e5, g[esp] + collector, 0x45f8b0);
        if (!flags.sf) {
            f.reached(3);
            g[ecx] = f.read(0x1869f2, allocator);
            g[edx] = f.read(0x1869f8, g[ecx]);
            g[eax] = flags.logic(g[eax] & 0x7fffffff, 4)*3;
            f.push(0x186a02, 18);
            g[eax] = flags.shift(g[eax], 4, 4);
            f.push(0x186a07, g[eax]);
            f.push(0x186a08, g[esi]);
            indirect(0x186a09, 0x186a0c, g[edx] + 20);
        }
        x[0] = f.scalar(0x186a0c, limit);
        f.store(0x186a14, g[esp] + collector, 0x45f8c8);
    }
    void visit() {
        f.store(0x1868d4, g[esp] + offset, g[eax]);
        do {
            g[ecx] = f.read(0x1868e0, g[ebx] + 0x70);
            g[edx] = f.read(0x1868e3, g[eax] + g[ecx] + 64);
            g[eax] += g[ecx] + 64;
            s.set(ecx, f.read(0x1868eb, g[edx] + 64, 1), 1);
            if (!flags.logic(g[ecx], 1)) {
                f.reached(1);
                collect();
            }
            {
                const Fields loop(s.memory, g[esp] + offset, 16);
                g[ecx] = f.field(0x186a1f, loop, index - offset);
                g[eax] = f.field(0x186a23, loop, 0);
            }
            g[edx] = f.read(0x186a27, g[ebx] + 0x74);
            g[ecx] = flags.increment(g[ecx], 4, false);
            g[eax] = flags.plus(g[eax], 0x60, 4);
            flags.minus(g[ecx], g[edx], 4);
            f.store(0x186a30, g[esp] + index, g[ecx]);
            f.store(0x186a34, g[esp] + offset, g[eax]);
        } while (flags.sf != flags.of);
    }
    void destroy() {
        f.store(0x186a3e, g[esp] + 20, _mm_getcsr());
        g[ecx] = f.read(0x186a43, g[esp] + 20);
        g[ecx] = flags.logic(g[ecx] & 0xffffffc0, 4);
        f.store(0x186a4a, g[esp] + 20, g[ecx]);
        _mm_setcsr(f.read(0x186a4e, g[esp] + 20));
        call(0x186a53, 0x32b3c5);
        f.push(0x186a58, 0xfffff);
        f.push(0x186a5d, 0x9001f);
        call(0x186a62, 0x32b3d6);
        g[esp] = flags.plus(g[esp], 8, 4);
        g[ecx] = g[esp] + 0x240;
        call(0x186a71, 0x315be0);
        g[eax] = f.read(0x186a76, g[esp] + 0x54);
        flags.logic(g[eax], 4);
        if (!flags.sf) {
            f.reached(4);
            g[ecx] = f.read(0x186a7e, allocator);
            g[edx] = f.read(0x186a84, g[ecx]);
            g[eax] = flags.logic(g[eax] & 0x7fffffff, 4);
            f.push(0x186a8b, 18);
            g[eax] = flags.shift(g[eax], 3, 4);
            f.push(0x186a90, g[eax]);
            g[eax] = f.read(0x186a91, g[esp] + 0x54);
            f.push(0x186a95, g[eax]);
            indirect(0x186a96, 0x186a99, g[edx] + 20);
        }
        g[eax] = f.read(0x186a99, g[esp] + 36);
        flags.logic(g[eax] >> 8, 1);
        f.store(0x186a9f, g[esp] + sphere, 0x45eddc);
        if (flags.sf) {
            f.reached(5);
            f.store(0x186aa9, g[esp] + 37, flags.logic(f.read(0x186aa9, g[esp] + 37, 1) & 0x7f, 1), 1);
            f.push(0x186aae, 0);
            g[ecx] = g[esp] + 36;
            call(0x186ab4, 0x2e12a0);
        }
        s.set(eax, f.read(0x186ab9, g[esp] + hit, 1), 1);
    }
    Word run() {
        setup();
        if (!flags.zf) {
            f.reached(0);
            construct();
            if (!flags.zf && flags.sf == flags.of) visit();
            destroy();
        }
        const Fields saved(s.memory, g[esp], 12);
        g[edi] = f.pop(0x186abd, saved);
        g[esi] = f.pop(0x186abe, saved);
        g[ebx] = f.pop(0x186abf, saved);
        g[esp] = g[ebp];
        return leave(0x186ac2, 8, ebp);
    }
};
} // namespace halo2::native_update_common::actions
